#pragma once
#include "include/SimpleMatrix.hpp"
#include <string>
#include <unordered_map>

namespace atmdist {

/**
 * Write a matrix to a file in the Arrow IPC format.
 *
 * Column j of the matrix is the column of doubles with the name j, counted from
 * 1. The metadata are kept in the schema.
 */
void write_arrow(const std::string &path,
                 const types::SimpleMatrix<double> &matrix,
                 const std::unordered_map<std::string, std::string> &metadata);

} // namespace atmdist
