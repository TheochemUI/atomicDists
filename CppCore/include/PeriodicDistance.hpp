#pragma once
#include "Distance.hpp"
#include "EuclideanDistance.hpp"
#include "LpDistance.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <minimage.hpp>
#include <utility>

namespace atmdist::distance {

namespace detail {
template <typename Norm> bool is_euclidean(const Norm &) { return false; }
template <typename T> bool is_euclidean(const EuclideanDistance<T> &) {
  return true;
}
template <typename T> bool is_euclidean(const LpDistance<T> &norm) {
  return norm.p() == 2;
}
} // namespace detail

/**
 * Distance to the nearest periodic image.
 *
 * The vectors hold x, y and z of one or more atoms. Every atom of the second
 * vector is moved to its image nearest to the same atom of the first one, which
 * minimage (https://github.com/lode-org/minimage) finds in any cell, and Norm
 * is the distance between the two vectors after that. The rows given to
 * rowwise_distances() can therefore be atoms or whole configurations.
 *
 * minimage finds the image that is nearest in the Euclidean norm. It is also
 * the nearest in the other norms when each periodic lattice vector lies along
 * x, y or z and moves only one component. Other cells are refused for these
 * norms.
 */
template <typename Norm> class PeriodicDistance : public Distance<double> {
public:
  /**
   * @param cell the three lattice vectors, one after another
   * @param periodic whether the system repeats along each lattice vector. The
   *   other vectors are not used.
   */
  PeriodicDistance(const std::array<double, 9> &cell,
                   const std::array<bool, 3> &periodic, Norm norm = Norm())
      : norm_(std::move(norm)) {
    if (!detail::is_euclidean(norm_)) {
      for (size_t i = 0; i < 3; ++i) {
        const auto vector = cell.begin() + 3 * i;
        if (periodic[i] && std::count(vector, vector + 3, 0.0) != 2) {
          throw std::invalid_argument(
              "Lattice vectors that are not along x, y or z need the Euclidean "
              "distance");
        }
      }
    }
    const std::array<uint32_t, 3> axes = {periodic[0], periodic[1],
                                          periodic[2]};
    minimage_lattice *lattice = nullptr;
    minimage::check(
        minimage_lattice_general(cell.data(), axes.data(), nullptr, &lattice),
        "The lattice vectors do not span a cell");
    lattice_.reset(lattice, minimage_lattice_free);
  }

  double operator()(const std::vector<double> &vec1,
                    const std::vector<double> &vec2) const override {
    if (vec1.size() != vec2.size() || vec1.size() % 3 != 0) {
      throw std::invalid_argument(
          "Vectors must have the same size, a multiple of 3, for distance "
          "calculation");
    }
    std::vector<double> difference(vec1.size());
    minimage::check(minimage_lattice_nearest_pairs(lattice_.get(), vec1.data(),
                                                   vec2.data(), vec1.size() / 3,
                                                   difference.data()),
                    "The nearest images were not found");
    return norm_(difference, std::vector<double>(difference.size()));
  }

private:
  // Not modified after the constructor, so copies can use it at the same time
  std::shared_ptr<minimage_lattice> lattice_;
  Norm norm_;
};

} // namespace atmdist::distance
