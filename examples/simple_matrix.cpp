// The rows and columns of a SimpleMatrix, and the distances between its rows.
//
// With the headers installed:
//   c++ -std=c++17 $(pkg-config --cflags atmdist) simple_matrix.cpp

#include <DistOps.hpp>
#include <EuclideanDistance.hpp>
#include <SimpleMatrix.hpp>
#include <iostream>

using namespace atmdist::types;

int main() {
  SimpleMatrix<int> mat = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
  std::cout << "Cols: " << mat.cols() << "\nRows: " << mat.rows()
            << "\nMatrix:\n"
            << mat << "Last column: ";
  for (int x : mat.column(2)) {
    std::cout << x << ' ';
  }
  std::cout << "\nLast row: ";
  for (int x : mat.row(2)) {
    std::cout << x << ' ';
  }

  SimpleMatrix<double> mat2 = {
      {1.0, 2.0, 3.0}, {4.0, 5.0, 6.0}, {7.0, 8.0, 9.0}};
  auto result = atmdist::rowwise_distances(
      mat2, atmdist::distance::EuclideanDistance<double>());
  std::cout << "\nDistances between the rows:\n" << result;
}
