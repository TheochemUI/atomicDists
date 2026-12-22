#include "arrow_file.hpp"
#include <arrow/api.h>
#include <arrow/io/file.h>
#include <arrow/ipc/writer.h>
#include <stdexcept>

namespace {

arrow::Status
write(const std::string &path,
      const atmdist::types::SimpleMatrix<double> &matrix,
      const std::unordered_map<std::string, std::string> &metadata) {
  arrow::FieldVector fields;
  arrow::ArrayVector columns;
  for (size_t j = 0; j < matrix.cols(); ++j) {
    arrow::DoubleBuilder builder;
    ARROW_RETURN_NOT_OK(builder.Reserve(matrix.rows()));
    for (size_t i = 0; i < matrix.rows(); ++i) {
      builder.UnsafeAppend(matrix(i, j));
    }
    ARROW_ASSIGN_OR_RAISE(auto column, builder.Finish());
    columns.push_back(column);
    fields.push_back(
        arrow::field(std::to_string(j + 1), arrow::float64(), false));
  }
  const auto schema =
      arrow::schema(fields, arrow::key_value_metadata(metadata));
  const auto batch = arrow::RecordBatch::Make(schema, matrix.rows(), columns);

  ARROW_ASSIGN_OR_RAISE(auto file, arrow::io::FileOutputStream::Open(path));
  ARROW_ASSIGN_OR_RAISE(auto writer, arrow::ipc::MakeFileWriter(file, schema));
  ARROW_RETURN_NOT_OK(writer->WriteRecordBatch(*batch));
  ARROW_RETURN_NOT_OK(writer->Close());
  return file->Close();
}

} // namespace

void atmdist::write_arrow(
    const std::string &path, const types::SimpleMatrix<double> &matrix,
    const std::unordered_map<std::string, std::string> &metadata) {
  const arrow::Status status = write(path, matrix, metadata);
  if (!status.ok()) {
    throw std::runtime_error(status.ToString());
  }
}
