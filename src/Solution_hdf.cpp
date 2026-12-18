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

#include "Solution_hdf.h"

#include "HDF_table.h"

namespace {

const std::string fleet_sizing_problem = "fleet-sizing";

H5::CompType dropped_request_row_type() {
	H5::CompType type(sizeof(Dropped_request_row));
	type.insertMember("index", HOFFSET(Dropped_request_row, index), H5::PredType::NATIVE_UINT32);
	type.insertMember(
		"min_travel_time", HOFFSET(Dropped_request_row, min_travel_time), H5::PredType::NATIVE_UINT32);
	type.insertMember("pickup_id", HOFFSET(Dropped_request_row, pickup_id), H5::PredType::NATIVE_UINT32);
	type.insertMember(
		"pickup_position", HOFFSET(Dropped_request_row, pickup_position), H5::PredType::NATIVE_UINT32);
	type.insertMember(
		"pickup_min_time", HOFFSET(Dropped_request_row, pickup_min_time), H5::PredType::NATIVE_UINT32);
	type.insertMember(
		"pickup_max_time", HOFFSET(Dropped_request_row, pickup_max_time), H5::PredType::NATIVE_UINT32);
	type.insertMember(
		"pickup_service_duration",
		HOFFSET(Dropped_request_row, pickup_service_duration),
		H5::PredType::NATIVE_UINT16);
	type.insertMember("drop_off_id", HOFFSET(Dropped_request_row, drop_off_id), H5::PredType::NATIVE_UINT32);
	type.insertMember(
		"drop_off_position", HOFFSET(Dropped_request_row, drop_off_position), H5::PredType::NATIVE_UINT32);
	type.insertMember(
		"drop_off_min_time", HOFFSET(Dropped_request_row, drop_off_min_time), H5::PredType::NATIVE_UINT32);
	type.insertMember(
		"drop_off_max_time", HOFFSET(Dropped_request_row, drop_off_max_time), H5::PredType::NATIVE_UINT32);
	type.insertMember(
		"drop_off_service_duration",
		HOFFSET(Dropped_request_row, drop_off_service_duration),
		H5::PredType::NATIVE_UINT16);
	return type;
}

}

void write_solution_hdf(const std::filesystem::path& path, const Solution_tables& solution) {
	hdf::guarded(path, [&] {
		H5::H5File file = hdf::create_file(path);
		hdf::write_bool_attribute(file, "feasible", solution.feasible);
		if(!solution.feasible) {
			return;
		}
		hdf::write_double_attribute(file, "cost", solution.cost);
		for(const auto& [name, value]: solution.cost_components) {
			hdf::write_double_attribute(file, "cost_component_" + name, value);
		}
		hdf::write_uint_attribute(file, "cost_minutes", solution.cost_minutes);
		if(solution.fleet_sizing) {
			hdf::write_string_attribute(file, "problem", fleet_sizing_problem);
		}
		hdf::write_uint_attribute(file, "total_passenger_delay", solution.total_passenger_delay);
		hdf::write_uint_attribute(file, "total_passenger_ride_time", solution.total_passenger_ride_time);
		hdf::write_uint_attribute(file, "total_driving_time", solution.total_driving_time);
		hdf::write_uint_attribute(file, "total_service_time", solution.total_service_time);
		hdf::write_uint_attribute(file, "total_waiting_time", solution.total_waiting_time);
		hdf::write_uint_attribute(file, "plan_count", solution.plan_count);
		write_plan_set_tables(file, solution.plan_set);
		hdf::write_table(file, "dropped_requests", dropped_request_row_type(), solution.dropped_requests);
	});
}

Solution_tables read_solution_hdf(const std::filesystem::path& path) {
	return hdf::guarded(path, [&] {
		const H5::H5File file = hdf::open_file(path);
		Solution_tables solution;
		solution.feasible = hdf::read_bool_attribute(file, "feasible");
		if(!solution.feasible) {
			return solution;
		}
		solution.cost = hdf::read_double_attribute(file, "cost");
		solution.cost_minutes = hdf::read_uint_attribute(file, "cost_minutes");
		solution.fleet_sizing = file.attrExists("problem")
			&& hdf::read_string_attribute(file, "problem") == fleet_sizing_problem;
		solution.total_passenger_delay = hdf::read_uint_attribute(file, "total_passenger_delay");
		solution.total_passenger_ride_time = hdf::read_uint_attribute(file, "total_passenger_ride_time");
		solution.total_driving_time = hdf::read_uint_attribute(file, "total_driving_time");
		if(hdf::read_uint_attribute(file, "format_version") >= 2) {
			solution.total_service_time = hdf::read_uint_attribute(file, "total_service_time");
			solution.total_waiting_time = hdf::read_uint_attribute(file, "total_waiting_time");
		}
		solution.plan_count = hdf::read_uint_attribute(file, "plan_count");
		solution.plan_set = read_plan_set_tables(file);
		solution.dropped_requests = hdf::read_table<Dropped_request_row>(
			file, "dropped_requests", dropped_request_row_type());
		return solution;
	});
}
