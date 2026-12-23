# Changelog

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and the versions follow [Semantic Versioning](https://semver.org/).

## [0.1.0] - 2026-12-22

The first tagged version, compared with the untagged 0.0.1.

### Added

- The program `atmdist` prints the distances between the frames of a `con` file,
  or between the atoms of one frame with `--atoms`. `--norm` takes `euclidean`,
  `manhattan` or a number p, and `--open` ignores the periodic boundaries.
- `atmdist --arrow=OUT` writes the matrix to an Arrow file. It needs
  `-Dwith_apache_arrow=true`, which had no effect before.
- `PeriodicDistance.hpp` has the distance to the nearest periodic image in any
  cell. Norms other than the Euclidean one need periodic lattice vectors along
  x, y or z; other cells are refused.
- The headers are installed, with a `pkg-config` file, and Meson finds them with
  `dependency('atmdist')`.
- `-Dwith_examples=true` builds the examples, and `-Dwith_cli=disabled` leaves
  out the program.

### Changed

- The library consists of headers only. There is no `libatmdist` to link any
  more, which had no symbols.

### Removed

- The program `tiny_cli`, which did not compile.
- The option `with_fmt` and the dependency on fmt.

### Fixed

- `LpDistance` returned infinity or 0 for a large p, because the powers of the
  differences overflowed or vanished.
- `LpDistance` accepted NaN and infinity as p. It now throws
  `std::invalid_argument`.
- `SimpleMatrix.hpp` includes all headers that it uses.

[0.1.0]: https://github.com/TheochemUI/atomicDists/releases/tag/v0.1.0
