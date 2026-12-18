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

#include "HDF_table.h"

#include <algorithm>
#include <fmt/format.h>

#include "inout.h"

namespace hdf {

namespace {

/** Rows per chunk of a compressed table. */
constexpr hsize_t max_chunk_rows = 65536;

constexpr unsigned deflate_level = 4;

/** Boolean as the enumeration used by h5py, so that Python reads it as a boolean. */
H5::EnumType bool_type() {
	H5::EnumType type(H5::PredType::NATIVE_INT8);
	std::int8_t value = 0;
	type.insert("FALSE", &value);
	value = 1;
	type.insert("TRUE", &value);
	return type;
}

H5::StrType string_type() {
	H5::StrType type(H5::PredType::C_S1, H5T_VARIABLE);
	type.setCset(H5T_CSET_UTF8);
	return type;
}

}

void write_table(
	H5::Group& location, const std::string& name, const H5::CompType& row_type, const void* rows, hsize_t row_count
) {
	H5::CompType file_type;
	file_type.copy(row_type);
	file_type.pack();

	H5::DSetCreatPropList properties;
	// an empty dataset cannot be chunked
	if(row_count > 0) {
		const hsize_t chunk_rows = std::min(row_count, max_chunk_rows);
		properties.setChunk(1, &chunk_rows);
		properties.setShuffle();
		properties.setDeflate(deflate_level);
	}
	const H5::DataSpace space(1, &row_count);
	const H5::DataSet dataset = location.createDataSet(name, file_type, space, properties);
	if(row_count > 0) {
		dataset.write(rows, row_type);
	}
}

hsize_t get_row_count(const H5::Group& location, const std::string& name) {
	hsize_t row_count = 0;
	location.openDataSet(name).getSpace().getSimpleExtentDims(&row_count);
	return row_count;
}

void write_double_attribute(H5::H5Object& object, const std::string& name, double value) {
	object.createAttribute(name, H5::PredType::NATIVE_DOUBLE, H5::DataSpace(H5S_SCALAR))
		.write(H5::PredType::NATIVE_DOUBLE, &value);
}

void write_uint_attribute(H5::H5Object& object, const std::string& name, std::uint64_t value) {
	object.createAttribute(name, H5::PredType::NATIVE_UINT64, H5::DataSpace(H5S_SCALAR))
		.write(H5::PredType::NATIVE_UINT64, &value);
}

void write_bool_attribute(H5::H5Object& object, const std::string& name, bool value) {
	const H5::EnumType type = bool_type();
	const std::int8_t stored_value = value ? 1 : 0;
	object.createAttribute(name, type, H5::DataSpace(H5S_SCALAR)).write(type, &stored_value);
}

void write_string_attribute(H5::H5Object& object, const std::string& name, const std::string& value) {
	const H5::StrType type = string_type();
	object.createAttribute(name, type, H5::DataSpace(H5S_SCALAR)).write(type, value);
}

double read_double_attribute(const H5::H5Object& object, const std::string& name) {
	double value = 0;
	object.openAttribute(name).read(H5::PredType::NATIVE_DOUBLE, &value);
	return value;
}

std::uint64_t read_uint_attribute(const H5::H5Object& object, const std::string& name) {
	std::uint64_t value = 0;
	object.openAttribute(name).read(H5::PredType::NATIVE_UINT64, &value);
	return value;
}

bool read_bool_attribute(const H5::H5Object& object, const std::string& name) {
	std::int8_t value = 0;
	object.openAttribute(name).read(bool_type(), &value);
	return value != 0;
}

std::string read_string_attribute(const H5::H5Object& object, const std::string& name) {
	std::string value;
	object.openAttribute(name).read(string_type(), value);
	return value;
}

H5::H5File create_file(const std::filesystem::path& path) {
	H5::H5File file(path.string(), H5F_ACC_TRUNC);
	write_uint_attribute(file, "format_version", format_version);
	return file;
}

H5::H5File open_file(const std::filesystem::path& path) {
	H5::H5File file(check_path(path.string()).string(), H5F_ACC_RDONLY);
	const std::uint64_t file_version = read_uint_attribute(file, "format_version");
	if(file_version < oldest_readable_format_version || file_version > format_version) {
		throw std::runtime_error(fmt::format(
			"HDF file {} has the format version {}, this program reads the versions {} to {}",
			path.string(), file_version, oldest_readable_format_version, format_version));
	}
	return file;
}

}
