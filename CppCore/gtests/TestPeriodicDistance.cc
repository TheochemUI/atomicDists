#include "../include/DistOps.hpp"
#include "../include/ManhattanDistance.hpp"
#include "../include/PeriodicDistance.hpp"
#include "../include/SimpleMatrix.hpp"
#include <gtest/gtest.h>
#include <limits>
#include <random>
using namespace atmdist::types;
using namespace atmdist::distance;
using atmdist::rowwise_distances;

namespace {

using Vector = std::array<double, 3>;
using Cell = std::array<double, 9>;
using Periodic = std::array<bool, 3>;
using PeriodicEuclidean = PeriodicDistance<EuclideanDistance<double>>;
using PeriodicManhattan = PeriodicDistance<ManhattanDistance<double>>;
using PeriodicLp = PeriodicDistance<LpDistance<double>>;

constexpr Periodic everywhere = {true, true, true};
constexpr Cell cube = {10, 0, 0, 0, 10, 0, 0, 0, 10};
constexpr Cell sheared = {10, 0, 0, 8, 4, 0, 0, 0, 10};

double dot(const Vector &a, const Vector &b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

Vector cross(const Vector &a, const Vector &b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
          a[0] * b[1] - a[1] * b[0]};
}

double norm(const Vector &a) { return std::sqrt(dot(a, a)); }

// The length of the shortest of all images of a difference in a cell that is
// periodic along each vector.
//
// The image with fractional coordinates between -1/2 and 1/2 is no longer than
// R = (|a| + |b| + |c|) / 2. The shortest image is not longer than that one, so
// its fractional coordinate i is at most R |d_i|, where d_i is the dual vector
// of lattice vector i. It is enough to try the shifts that lead there.
double shortest_image(const Cell &cell, const Vector &difference) {
  const Vector a = {cell[0], cell[1], cell[2]};
  const Vector b = {cell[3], cell[4], cell[5]};
  const Vector c = {cell[6], cell[7], cell[8]};
  const double volume = dot(a, cross(b, c));
  const double radius = (norm(a) + norm(b) + norm(c)) / 2;
  std::array<int, 3> first{};
  std::array<int, 3> last{};
  const std::array<Vector, 3> normals = {cross(b, c), cross(c, a), cross(a, b)};
  for (size_t i = 0; i < 3; ++i) {
    const double fractional = dot(difference, normals[i]) / volume;
    const double reach = radius * norm(normals[i]) / std::abs(volume);
    first[i] = static_cast<int>(std::floor(fractional - reach));
    last[i] = static_cast<int>(std::ceil(fractional + reach));
  }
  double shortest = std::numeric_limits<double>::infinity();
  for (int i = first[0]; i <= last[0]; ++i) {
    for (int j = first[1]; j <= last[1]; ++j) {
      for (int k = first[2]; k <= last[2]; ++k) {
        Vector image = difference;
        for (size_t axis = 0; axis < 3; ++axis) {
          image[axis] -= i * a[axis] + j * b[axis] + k * c[axis];
        }
        shortest = std::min(shortest, norm(image));
      }
    }
  }
  return shortest;
}

} // namespace

TEST(PeriodicDistance, CrossesTheBoundary) {
  PeriodicEuclidean distance(cube, everywhere);
  EXPECT_DOUBLE_EQ(distance({0.5, 1, 1}, {9.5, 1, 1}), 1);
  EXPECT_DOUBLE_EQ(distance({0.5, 1, 1}, {39.5, 1, -19}), 1);
  EXPECT_DOUBLE_EQ(distance({0.5, 1, 1}, {3.5, 1, 5}), 5);
}

TEST(PeriodicDistance, ShearedCell) {
  // The difference is 0.4 a + 0.4 b, so rounding the fractional coordinates
  // leaves it as it is. The image shifted by -b is shorter.
  PeriodicEuclidean distance(sheared, everywhere);
  EXPECT_DOUBLE_EQ(distance({0, 0, 0}, {7.2, 1.6, 0}), std::sqrt(6.4));
}

TEST(PeriodicDistance, ShortestOfAllImages) {
  const std::vector<Cell> cells = {
      cube,
      {6, 0, 0, 0, 9, 0, 0, 0, 14},
      {8, 0, 0, -4, 4 * std::sqrt(3.0), 0, 0, 0, 12},
      {9, 0, 0, 3.5, 7, 0, -2.5, 4, 8},
      {10, 0, 0, 9, 3, 0, 8, -4, 5},
      {1, 9, 2, 7, -1, 3, 2, 2, -8},
  };
  std::mt19937 generator(1);
  std::uniform_real_distribution<double> coordinate(-20, 20);
  for (const Cell &cell : cells) {
    PeriodicEuclidean distance(cell, everywhere);
    for (int pair = 0; pair < 200; ++pair) {
      const std::vector<double> x = {
          coordinate(generator), coordinate(generator), coordinate(generator)};
      const std::vector<double> y = {
          coordinate(generator), coordinate(generator), coordinate(generator)};
      const double expected =
          shortest_image(cell, {y[0] - x[0], y[1] - x[1], y[2] - x[2]});
      // Each coordinate of an image is a sum of 4 terms, of which the largest
      // is below 1000. The rounding of 3 such sums on both sides stays below
      // this.
      EXPECT_NEAR(distance(x, y), expected,
                  24 * 1000 * std::numeric_limits<double>::epsilon());
    }
  }
}

TEST(PeriodicDistance, OpenAxes) {
  // Nothing repeats along the second vector, which is therefore not used
  PeriodicEuclidean slab({10, 0, 0, 3, 4, 5, 0, 0, 10}, {true, false, true});
  EXPECT_DOUBLE_EQ(slab({0.5, 0, 0.5}, {9.5, 20, 9.5}), std::sqrt(402.0));
  PeriodicEuclidean cluster({}, {false, false, false});
  EXPECT_DOUBLE_EQ(cluster({0, 0, 0}, {30, 40, 0}), 50);
}

TEST(PeriodicDistance, OtherNorms) {
  PeriodicManhattan manhattan(cube, everywhere);
  EXPECT_DOUBLE_EQ(manhattan({0.5, 0.5, 5}, {9.5, 8.5, 7}), 1 + 2 + 2);
  PeriodicLp cubic_norm(cube, everywhere, LpDistance<double>(3));
  EXPECT_DOUBLE_EQ(cubic_norm({0.5, 0.5, 5}, {9.5, 8.5, 7}),
                   std::cbrt(1 + 8 + 8));
}

TEST(PeriodicDistance, OtherNormsNeedVectorsAlongTheAxes) {
  EXPECT_THROW(PeriodicManhattan(sheared, everywhere), std::invalid_argument);
  EXPECT_THROW(PeriodicLp(sheared, everywhere, LpDistance<double>(3)),
               std::invalid_argument);
  EXPECT_NO_THROW(PeriodicLp(sheared, everywhere, LpDistance<double>(2)));
  EXPECT_NO_THROW(PeriodicManhattan(sheared, {true, false, true}));
}

TEST(PeriodicDistance, RowsAreAtoms) {
  SimpleMatrix<double> atoms = {{0.5, 0, 0}, {9.5, 0, 0}, {5, 0, 0}};
  auto result = rowwise_distances(atoms, PeriodicEuclidean(cube, everywhere));
  EXPECT_DOUBLE_EQ(result(0, 1), 1);
  EXPECT_DOUBLE_EQ(result(2, 0), 4.5);
  EXPECT_DOUBLE_EQ(result(1, 2), 4.5);
  EXPECT_DOUBLE_EQ(result(2, 2), 0);
}

TEST(PeriodicDistance, RowsAreConfigurations) {
  // The first atom moves by 3 through the boundary and the second one by 4
  SimpleMatrix<double> configurations = {{1, 0, 0, 5, 5, 5},
                                         {8, 0, 0, 5, 9, 5}};
  auto result =
      rowwise_distances(configurations, PeriodicEuclidean(cube, everywhere));
  EXPECT_DOUBLE_EQ(result(0, 1), 5);
}

TEST(PeriodicDistance, InvalidInput) {
  EXPECT_THROW(PeriodicEuclidean({1, 0, 0, 2, 0, 0, 0, 0, 1}, everywhere),
               minimage::Error);
  PeriodicEuclidean distance(cube, everywhere);
  EXPECT_THROW(distance({0, 0, 0}, {0, 0, 0, 0, 0, 0}), std::invalid_argument);
  EXPECT_THROW(distance({0, 0}, {0, 0}), std::invalid_argument);
}
