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

#include "Plan_hdf.h"

#include <cstddef>
#include <cstring>
#include <stdexcept>

#include "../Action.h"
#include "../HDF_table.h"

namespace {

H5::EnumType action_type_type() {
	H5::EnumType type(H5::PredType::NATIVE_INT8);
	for(const Action_type action_type: {
		Action_type::pickup, Action_type::dropoff, Action_type::depot, Action_type::wait, Action_type::reroute
	}) {
		auto value = static_cast<std::int8_t>(action_type);
		type.insert(action_type_to_string(action_type), &value);
	}
	return type;
}

/** Inserts the members of Plan_row that every plan table has. */
void insert_plan_row_members(H5::CompType& type) {
	type.insertMember("cost", HOFFSET(Plan_row, cost), H5::PredType::NATIVE_DOUBLE);
	type.insertMember("vehicle_index", HOFFSET(Plan_row, vehicle_index), H5::PredType::NATIVE_INT32);
	type.insertMember("departure_time", HOFFSET(Plan_row, departure_time), H5::PredType::NATIVE_UINT32);
	type.insertMember("arrival_time", HOFFSET(Plan_row, arrival_time), H5::PredType::NATIVE_UINT32);
	type.insertMember("action_count", HOFFSET(Plan_row, action_count), H5::PredType::NATIVE_UINT32);
}

H5::CompType action_row_type() {
	H5::CompType type(sizeof(Action_row));
	type.insertMember("arrival_time", HOFFSET(Action_row, arrival_time), H5::PredType::NATIVE_UINT32);
	type.insertMember("departure_time", HOFFSET(Action_row, departure_time), H5::PredType::NATIVE_INT32);
	type.insertMember("id", HOFFSET(Action_row, id), H5::PredType::NATIVE_UINT32);
	type.insertMember("request_index", HOFFSET(Action_row, request_index), H5::PredType::NATIVE_INT32);
	type.insertMember("type", HOFFSET(Action_row, type), action_type_type());
	type.insertMember("position", HOFFSET(Action_row, position), H5::PredType::NATIVE_UINT32);
	type.insertMember("min_time", HOFFSET(Action_row, min_time), H5::PredType::NATIVE_UINT32);
	type.insertMember("max_time", HOFFSET(Action_row, max_time), H5::PredType::NATIVE_UINT32);
	type.insertMember("service_duration", HOFFSET(Action_row, service_duration), H5::PredType::NATIVE_UINT16);
	return type;
}

H5::CompType vehicle_row_type() {
	H5::CompType type(sizeof(Vehicle_row));
	type.insertMember("index", HOFFSET(Vehicle_row, index), H5::PredType::NATIVE_UINT32);
	type.insertMember("capacity", HOFFSET(Vehicle_row, capacity), H5::PredType::NATIVE_UINT32);
	type.insertMember("initial_location", HOFFSET(Vehicle_row, initial_location), H5::PredType::NATIVE_INT64);
	return type;
}

/** The plan table has one more column per cost component, so its rows are assembled in a buffer. */
void write_plan_table(H5::Group& location, const Plan_set_tables& tables) {
	const std::size_t component_count = tables.cost_component_names.size();
	const std::size_t row_size = sizeof(Plan_row) + component_count * sizeof(double);
	H5::CompType type(row_size);
	insert_plan_row_members(type);
	for(std::size_t i = 0; i < component_count; ++i) {
		type.insertMember(
			"cost_component_" + tables.cost_component_names[i],
			sizeof(Plan_row) + i * sizeof(double),
			H5::PredType::NATIVE_DOUBLE);
	}

	std::vector<std::byte> rows(tables.plans.size() * row_size);
	for(std::size_t i = 0; i < tables.plans.size(); ++i) {
		std::byte* row = rows.data() + i * row_size;
		std::memcpy(row, &tables.plans[i], sizeof(Plan_row));
		if(component_count > 0) {
			std::memcpy(
				row + sizeof(Plan_row),
				&tables.plan_cost_components[i * component_count],
				component_count * sizeof(double));
		}
	}
	hdf::write_table(location, "plans", type, rows.data(), tables.plans.size());
}

}

void Plan_set_tables::add_plan(
	const Plan_row& plan, const std::vector<std::pair<std::string, double>>& cost_components
) {
	if(plans.empty()) {
		for(const auto& [name, value]: cost_components) {
			cost_component_names.push_back(name);
		}
	}
	if(cost_components.size() != cost_component_names.size()) {
		throw std::runtime_error("HDF export: the plans do not have the same cost components");
	}
	for(std::size_t i = 0; i < cost_components.size(); ++i) {
		if(cost_components[i].first != cost_component_names[i]) {
			throw std::runtime_error("HDF export: the plans do not have the same cost components");
		}
		plan_cost_components.push_back(cost_components[i].second);
	}
	plans.push_back(plan);
}

void Plan_set_tables::add_vehicle(const Vehicle_row& vehicle) {
	if(vehicle_indices.insert(vehicle.index).second) {
		vehicles.push_back(vehicle);
	}
}

void Plan_set_tables::set_vehicles(std::vector<Vehicle_row>&& new_vehicles) {
	vehicles = std::move(new_vehicles);
	vehicle_indices.clear();
	for(const Vehicle_row& vehicle: vehicles) {
		vehicle_indices.insert(vehicle.index);
	}
}

void write_plan_set_tables(H5::Group& location, const Plan_set_tables& tables) {
	write_plan_table(location, tables);
	hdf::write_table(location, "actions", action_row_type(), tables.actions);
	hdf::write_table(location, "vehicles", vehicle_row_type(), tables.vehicles);
	if(tables.virtual_vehicle.has_value()) {
		H5::Group group = location.createGroup("virtual_vehicle");
		hdf::write_uint_attribute(group, "capacity", tables.virtual_vehicle->capacity);
		hdf::write_uint_attribute(group, "time_to_start", tables.virtual_vehicle->time_to_start);
		hdf::write_uint_attribute(group, "vehicle_count", tables.virtual_vehicle->vehicle_count);
	}
}

Plan_set_tables read_plan_set_tables(const H5::Group& location) {
	Plan_set_tables tables;
	H5::CompType plan_type(sizeof(Plan_row));
	insert_plan_row_members(plan_type);
	tables.plans = hdf::read_table<Plan_row>(location, "plans", plan_type);
	tables.actions = hdf::read_table<Action_row>(location, "actions", action_row_type());
	tables.set_vehicles(hdf::read_table<Vehicle_row>(location, "vehicles", vehicle_row_type()));
	if(location.nameExists("virtual_vehicle")) {
		const H5::Group group = location.openGroup("virtual_vehicle");
		tables.virtual_vehicle = Virtual_vehicle_row{
			static_cast<std::uint32_t>(hdf::read_uint_attribute(group, "capacity")),
			static_cast<std::uint32_t>(hdf::read_uint_attribute(group, "time_to_start")),
			static_cast<std::uint32_t>(hdf::read_uint_attribute(group, "vehicle_count"))
		};
	}

	std::uint64_t action_count = 0;
	for(const Plan_row& plan: tables.plans) {
		action_count += plan.action_count;
	}
	if(action_count != tables.actions.size()) {
		throw std::runtime_error("The action counts of the plans do not match the size of the action table");
	}
	return tables;
}

void write_plans_hdf(const std::filesystem::path& path, const Plan_set_tables& tables) {
	hdf::guarded(path, [&] {
		H5::H5File file = hdf::create_file(path);
		write_plan_set_tables(file, tables);
	});
}

Plan_set_tables read_plans_hdf(const std::filesystem::path& path) {
	return hdf::guarded(path, [&] {
		const H5::H5File file = hdf::open_file(path);
		return read_plan_set_tables(file);
	});
}
