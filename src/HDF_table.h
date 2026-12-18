/*
 * MIT License
 *
 * Copyright (c) 2026 Czech Technical University in Prague
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE. */

#pragma once

#include <cassert>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <H5Cpp.h>

/**
 * Helpers for the HDF output files (solutions, plan lists, chaining connections): tables are 1-D compound datasets
 * compressed by the built-in shuffle + deflate filters. Include only from source files, as this header pulls the
 * whole HDF5 C++ API.
 */
namespace hdf {

/**
 * Version of the layout of the HDF output files, stored in the `format_version` attribute of the file. Version 2
 * added the wait and reroute action types and the `total_service_time` and `total_waiting_time` attributes of a
 * solution; files of the version 1 are still read.
 */
inline constexpr std::uint64_t format_version = 2;
/** Oldest version of the layout that is read. */
inline constexpr std::uint64_t oldest_readable_format_version = 1;

/**
 * @brief Writes \p row_count rows as the 1-D compound dataset \p name.
 * @param row_type memory layout of one row; the file stores the same members without the padding
 */
void write_table(
	H5::Group& location, const std::string& name, const H5::CompType& row_type, const void* rows, hsize_t row_count
);

template<class Row>
void write_table(
	H5::Group& location, const std::string& name, const H5::CompType& row_type, const std::vector<Row>& rows
) {
	assert(row_type.getSize() == sizeof(Row));
	write_table(location, name, row_type, rows.data(), rows.size());
}

/** Number of rows of the table \p name. */
[[nodiscard]] hsize_t get_row_count(const H5::Group& location, const std::string& name);

/**
 * @brief Reads the table \p name. Only the members of \p row_type are read, matched by name; the table in the file
 * can have more of them.
 */
template<class Row>
[[nodiscard]] std::vector<Row> read_table(
	const H5::Group& location, const std::string& name, const H5::CompType& row_type
) {
	assert(row_type.getSize() == sizeof(Row));
	std::vector<Row> rows(get_row_count(location, name));
	if(!rows.empty()) {
		location.openDataSet(name).read(rows.data(), row_type);
	}
	return rows;
}

void write_double_attribute(H5::H5Object& object, const std::string& name, double value);
void write_uint_attribute(H5::H5Object& object, const std::string& name, std::uint64_t value);
void write_bool_attribute(H5::H5Object& object, const std::string& name, bool value);
void write_string_attribute(H5::H5Object& object, const std::string& name, const std::string& value);

[[nodiscard]] double read_double_attribute(const H5::H5Object& object, const std::string& name);
[[nodiscard]] std::uint64_t read_uint_attribute(const H5::H5Object& object, const std::string& name);
[[nodiscard]] bool read_bool_attribute(const H5::H5Object& object, const std::string& name);
[[nodiscard]] std::string read_string_attribute(const H5::H5Object& object, const std::string& name);

/** Creates the file \p path (replacing an existing one) with the `format_version` attribute. */
[[nodiscard]] H5::H5File create_file(const std::filesystem::path& path);

/** Opens the file \p path for reading and checks its `format_version`. */
[[nodiscard]] H5::H5File open_file(const std::filesystem::path& path);

/**
 * @brief Runs \p operation and converts an error of the HDF5 library (not a standard exception) to
 * std::runtime_error naming \p path.
 */
template<class F>
auto guarded(const std::filesystem::path& path, F&& operation) {
	try {
		return std::forward<F>(operation)();
	}
	catch(const H5::Exception& error) {
		throw std::runtime_error("HDF5 error in file " + path.string() + ": " + error.getDetailMsg());
	}
}

}
