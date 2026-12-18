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

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "plan/Plan_hdf.h"

/** A dropped request with its pickup and drop-off actions (the request object of the JSON format). */
struct Dropped_request_row {
	std::uint32_t index;
	std::uint32_t min_travel_time;
	std::uint32_t pickup_id;
	std::uint32_t pickup_position;
	std::uint32_t pickup_min_time;
	std::uint32_t pickup_max_time;
	std::uint16_t pickup_service_duration;
	std::uint32_t drop_off_id;
	std::uint32_t drop_off_position;
	std::uint32_t drop_off_min_time;
	std::uint32_t drop_off_max_time;
	std::uint16_t drop_off_service_duration;
};

/** Content of a solution in the HDF format; the members are the fields of the JSON format. */
struct Solution_tables {
	bool feasible{true};
	double cost{0};
	std::uint64_t cost_minutes{0};
	std::vector<std::pair<std::string, double>> cost_components;
	/** Fleet-sizing solution: the attribute `problem` with the value `fleet-sizing`. */
	bool fleet_sizing{false};
	std::uint64_t total_passenger_delay{0};
	std::uint64_t total_passenger_ride_time{0};
	std::uint64_t total_driving_time{0};
	/** Not in files of the format version 1: zero when read from them. */
	std::uint64_t total_service_time{0};
	/** Not in files of the format version 1: zero when read from them. */
	std::uint64_t total_waiting_time{0};
	std::uint64_t plan_count{0};
	Plan_set_tables plan_set;
	std::vector<Dropped_request_row> dropped_requests;
};

/** Writes the solution to an HDF file. Of an infeasible solution, only the `feasible` attribute is written. */
void write_solution_hdf(const std::filesystem::path& path, const Solution_tables& solution);

/** Reads what write_solution_hdf wrote, except the cost components (see read_plan_set_tables). */
[[nodiscard]] Solution_tables read_solution_hdf(const std::filesystem::path& path);
