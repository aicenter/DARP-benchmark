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

#include <filesystem>
#include <fstream>
#include <string>
#include <rapidjson/document.h>

std::ifstream get_file_stream(std::string filepath);

rapidjson::Document load_json_to_dom(std::string path);

std::filesystem::path check_path(std::string path);

/**
 * @brief Whether the file is an HDF file according to its extension (`.h5`, `.hdf5`, `.hdf`). The output files that
 * exist in both a text and an HDF format (solution, plans) are read in the format given by their extension.
 */
[[nodiscard]] bool is_hdf_path(const std::filesystem::path& path);

/** Format of the output files that exist in both a text and an HDF format (the `output_format` configuration key). */
enum class Output_format { json, hdf };

/** Parses the value of the `output_format` configuration key: `json` or `hdf`. */
[[nodiscard]] Output_format parse_output_format(const std::string& output_format);
