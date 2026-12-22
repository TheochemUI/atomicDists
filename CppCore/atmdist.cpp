// Distances between the frames of a con file or between the atoms of a frame.
// readcon-core reads the file and minimage finds the nearest periodic images.

#include "include/DistOps.hpp"
#include "include/EuclideanDistance.hpp"
#include "include/LpDistance.hpp"
#include "include/ManhattanDistance.hpp"
#include "include/PeriodicDistance.hpp"
#include "include/SimpleMatrix.hpp"

#ifdef WITH_APACHE_ARROW
#include "arrow_file.hpp"
#endif

#include <charconv>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <nlohmann/json.hpp>
#include <optional>
#include <readcon-core.hpp>
#include <sstream>
#include <string>

using namespace atmdist::distance;
using atmdist::types::SimpleMatrix;

namespace {

constexpr const char *usage =
    "Usage: atmdist [OPTION]... FILE\n"
    "Print the matrix of distances between the frames of a con file.\n"
    "\n"
    "  --atoms[=FRAME]  distances between the atoms of a frame instead; the\n"
    "                   first frame, unless its number (from 1) is given\n"
    "  --norm=NORM      euclidean (the default), manhattan, or a number p for\n"
    "                   the Lp norm\n"
    "  --open           ignore the periodic boundaries\n"
#ifdef WITH_APACHE_ARROW
    "  --arrow=OUT      write the matrix to the Arrow file OUT\n"
#endif
    "  --help           print this text\n";

struct Options {
  std::string file;
  std::string norm = "euclidean";
  std::optional<size_t> frame; // compare the atoms of this frame
  bool open = false;
  std::optional<std::string> arrow;
};

size_t frame_number(const std::string &text) {
  size_t number = 0;
  const char *end = text.data() + text.size();
  const auto result = std::from_chars(text.data(), end, number);
  if (result.ec != std::errc() || result.ptr != end || number == 0) {
    throw std::invalid_argument("'" + text +
                                "' is not the number of a frame, from 1");
  }
  return number;
}

Options parse(int argc, char *argv[]) {
  Options options;
  for (int i = 1; i < argc; ++i) {
    const std::string argument = argv[i];
    const size_t equals = argument.find('=');
    const std::string name = argument.substr(0, equals);
    const bool has_value = equals != std::string::npos;
    const std::string value = has_value ? argument.substr(equals + 1) : "";
    if (argument.rfind("--", 0) != 0) {
      if (!options.file.empty()) {
        throw std::invalid_argument("more than one file given");
      }
      options.file = argument;
    } else if (name == "--atoms") {
      options.frame = has_value ? frame_number(value) : 1;
    } else if (name == "--norm" && has_value) {
      options.norm = value;
    } else if (argument == "--open") {
      options.open = true;
#ifdef WITH_APACHE_ARROW
    } else if (name == "--arrow" && has_value) {
      options.arrow = value;
#endif
    } else {
      throw std::invalid_argument("'" + argument +
                                  "' is not an option, see atmdist --help");
    }
  }
  if (options.file.empty()) {
    throw std::invalid_argument("no file given, see atmdist --help");
  }
  return options;
}

struct Geometry {
  std::array<double, 9> cell{}; // the lattice vectors, one after another
  std::array<bool, 3> periodic{};
  std::string length_unit;

  bool operator==(const Geometry &other) const {
    return cell == other.cell && periodic == other.periodic &&
           length_unit == other.length_unit;
  }
};

// The defaults for keys that are not in the metadata are those of the format.
Geometry geometry(const readcon::ConFrame &frame, bool open) {
  const auto metadata = nlohmann::json::parse(frame.metadata_json());
  Geometry result;
  result.length_unit = metadata.value(
      nlohmann::json::json_pointer("/units/length"), std::string("angstrom"));
  if (open) {
    return result;
  }
  result.periodic =
      metadata.value("pbc", std::array<bool, 3>{true, true, true});
  if (metadata.contains("lattice_vectors")) {
    const auto rows = metadata.at("lattice_vectors")
                          .get<std::array<std::array<double, 3>, 3>>();
    for (size_t i = 0; i < 9; ++i) {
      result.cell[i] = rows[i / 3][i % 3];
    }
  } else {
    mi_cell box;
    minimage::check(minimage_cell_from_con_box_exact(
                        frame.cell().data(), frame.angles().data(), &box),
                    "The lengths and angles do not give a cell");
    result.cell = {box.ax, box.ay, box.az, box.bx, box.by,
                   box.bz, box.cx, box.cy, box.cz};
  }
  return result;
}

// The rows to compare and what they have in common.
struct Input {
  SimpleMatrix<double> rows;
  Geometry geometry;
};

Input read_atoms(const Options &options) {
  const size_t count = readcon::count_frames(options.file);
  if (*options.frame > count) {
    throw std::invalid_argument("there is no frame " +
                                std::to_string(*options.frame) +
                                ", the last one is " + std::to_string(count));
  }
  const auto frame = readcon::read_nth_frame(options.file, *options.frame - 1);
  const auto &atoms = frame.atoms();
  SimpleMatrix<double> rows(atoms.size(), 3);
  for (size_t i = 0; i < atoms.size(); ++i) {
    rows.row(i) = {atoms[i].x, atoms[i].y, atoms[i].z};
  }
  return {rows, geometry(frame, options.open)};
}

Input read_frames(const Options &options) {
  const auto frames = readcon::read_all_frames(options.file);
  if (frames.empty()) {
    throw std::runtime_error("the file has no frames");
  }
  const auto &first = frames.front();
  const Geometry shared = geometry(first, options.open);
  SimpleMatrix<double> rows(frames.size(), 3 * first.atoms().size());
  for (size_t i = 0; i < frames.size(); ++i) {
    if (!(geometry(frames[i], options.open) == shared)) {
      throw std::runtime_error("frame " + std::to_string(i + 1) +
                               " has another cell or unit than frame 1");
    }
    // Atoms are grouped by element in the file and matched by their ids
    const auto ordered = first.reorder_like(frames[i], false);
    size_t column = 0;
    for (const readcon::Atom &atom : ordered.atoms()) {
      for (const double coordinate : {atom.x, atom.y, atom.z}) {
        rows(i, column++) = coordinate;
      }
    }
  }
  return {rows, shared};
}

template <typename Norm>
SimpleMatrix<double> distances(const Input &input, Norm norm) {
  return atmdist::rowwise_distances(
      input.rows, PeriodicDistance<Norm>(input.geometry.cell,
                                         input.geometry.periodic, norm));
}

SimpleMatrix<double> distances(const Input &input, const std::string &norm) {
  if (norm == "euclidean") {
    return distances(input, EuclideanDistance<double>());
  }
  if (norm == "manhattan") {
    return distances(input, ManhattanDistance<double>());
  }
  std::istringstream stream(norm);
  double p = 0;
  if (!(stream >> p) || !stream.eof()) {
    throw std::invalid_argument(
        "'" + norm + "' is not a norm: use euclidean, manhattan or a number");
  }
  return distances(input, LpDistance<double>(p));
}

void run(const Options &options) {
  const Input input =
      options.frame ? read_atoms(options) : read_frames(options);
  const SimpleMatrix<double> result = distances(input, options.norm);
  const std::string between =
      options.frame ? "atoms of frame " + std::to_string(*options.frame)
                    : "frames";
#ifdef WITH_APACHE_ARROW
  if (options.arrow) {
    atmdist::write_arrow(*options.arrow, result,
                         {{"between", between},
                          {"norm", options.norm},
                          {"unit", input.geometry.length_unit}});
    return;
  }
#endif
  std::cout << "# distances between the " << between
            << ", norm: " << options.norm
            << ", unit: " << input.geometry.length_unit << '\n'
            << std::setprecision(std::numeric_limits<double>::max_digits10)
            << result << std::flush;
  if (!std::cout) {
    throw std::runtime_error("the output could not be written");
  }
}

} // namespace

int main(int argc, char *argv[]) {
  if (argc == 2 && std::string(argv[1]) == "--help") {
    std::cout << usage;
    return EXIT_SUCCESS;
  }
  try {
    run(parse(argc, argv));
  } catch (const std::exception &error) {
    std::cerr << "atmdist: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
