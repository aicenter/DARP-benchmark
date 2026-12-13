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
#include <optional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace H5 {
class Group;
}

// Rows of the tables of the HDF output files. The layout is documented in the DARP instances project
// (https://github.com/aicenter/Ridesharing_DARP_instances), which defines the solution format.

/** Value of Plan_row::vehicle_index of a plan assigned to the virtual vehicle. */
inline constexpr std::int32_t virtual_vehicle_index = -1;

/** One plan; its actions are the next \c action_count rows of the action table. */
struct Plan_row {
	double cost;
	std::int32_t vehicle_index;
	std::uint32_t departure_time;
	std::uint32_t arrival_time;
	std::uint32_t action_count;
};

/** One action of a plan: the action data and the action itself (the `action` object of the JSON format). */
struct Action_row {
	std::uint32_t arrival_time;
	std::int32_t departure_time;
	std::uint32_t id;
	/** -1 for an action without a request. */
	std::int32_t request_index;
	/** Action_type as its underlying value; an enumeration with the names of the JSON format in the file. */
	std::int8_t type;
	std::uint32_t position;
	std::uint32_t min_time;
	std::uint32_t max_time;
	std::uint16_t service_duration;
};

struct Vehicle_row {
	std::uint32_t index;
	std::uint32_t capacity;
	/** Node index, -1 for a vehicle without an initial position. */
	std::int64_t initial_location;
};

struct Virtual_vehicle_row {
	std::uint32_t capacity;
	std::uint32_t time_to_start;
	std::uint32_t vehicle_count;
};

/**
 * @brief Content of a list of plans in the HDF format: the plan and action tables and the vehicles of the plans.
 * Filled by Benchmark_vehicle_plan::append_hdf_rows.
 */
struct Plan_set_tables {
	/** Names of the cost components of the plans, empty when the plans have no cost breakdown. */
	std::vector<std::string> cost_component_names;
	std::vector<Plan_row> plans;
	/** Cost components of the plans, row by row: plans.size() x cost_component_names.size() values. */
	std::vector<double> plan_cost_components;
	std::vector<Action_row> actions;
	/** The virtual vehicle shared by the plans with Plan_row::vehicle_index == virtual_vehicle_index. */
	std::optional<Virtual_vehicle_row> virtual_vehicle;
	std::vector<Vehicle_row> vehicles;

	/**
	 * @brief Adds a plan row. All plans of the set must have the same cost components (or none).
	 */
	void add_plan(const Plan_row& plan, const std::vector<std::pair<std::string, double>>& cost_components);

	/** Adds the vehicle unless a vehicle with its index is already present. */
	void add_vehicle(const Vehicle_row& vehicle);

	/** Replaces the vehicles. */
	void set_vehicles(std::vector<Vehicle_row>&& new_vehicles);

private:
	std::unordered_set<std::uint32_t> vehicle_indices;
};

/** Writes the tables `plans`, `actions`, `vehicles` and the group `virtual_vehicle` to \p location. */
void write_plan_set_tables(H5::Group& location, const Plan_set_tables& tables);

/**
 * @brief Reads what write_plan_set_tables wrote, except the cost components of the plans: a loaded plan has no cost
 * breakdown, as with the JSON format.
 */
[[nodiscard]] Plan_set_tables read_plan_set_tables(const H5::Group& location);

/** Writes a list of plans (e.g. the trips of the pooling) to an HDF file. */
void write_plans_hdf(const std::filesystem::path& path, const Plan_set_tables& tables);

[[nodiscard]] Plan_set_tables read_plans_hdf(const std::filesystem::path& path);
