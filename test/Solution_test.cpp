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
#include "gtest_wrapper.h"

#include <filesystem>
#include <algorithm>
#include <cmath>
#include <sstream>

namespace fs = std::filesystem;

#include <future-config/configuration.h>

#include "common.h"
#include "../src/Solution.h"
#include "../src/inout.h"
#include "../src/Cordeau_benchmark.h"
#include "../src/solver/IH/Insertion_heuristic_solver.h"
#include "../src/DARP_benchmark_reader.h"
#include "../src/DARP_benchmark_node.h"
#include "../src/config/DARP-benchmark_config.h"

namespace {

TEST(Solution_test, export_simple_csv_infeasible_returns_header_only) {
	Solution<Amodsim_node> infeasible_solution;
	ASSERT_FALSE(infeasible_solution.is_feasible());

	std::string csv = infeasible_solution.export_simple_csv();

	EXPECT_EQ(csv, "plan,request,pickup_time,dropoff_time\n");
}

TEST(Solution_test, export_simple_csv_from_deserialized_solution) {
	fs::path instance_path = get_test_resource_path(fs::path("Chyse") / "config.yaml");
	fs::path solution_path = get_test_resource_path(fs::path("Chyse") / "expected" / "solution.json");
	ASSERT_TRUE(fs::exists(instance_path)) << "Instance path: " << fs::absolute(instance_path);
	ASSERT_TRUE(fs::exists(solution_path)) << "Solution path: " << fs::absolute(solution_path);

	const auto abs_instance_path = fs::absolute(instance_path);
	const auto abs_solution_path = fs::absolute(solution_path);

	DARP_benchmark_reader reader;
	DARP_instance<Amodsim_node> darp_instance = reader.read(abs_instance_path);
	Solution<Amodsim_node> solution = deserialize_json<Amodsim_node>(abs_solution_path, darp_instance);

	ASSERT_TRUE(solution.is_feasible());
	std::string csv = solution.export_simple_csv();

	EXPECT_TRUE(csv.starts_with("plan,request,pickup_time,dropoff_time"));

	// Verify each data line has 4 comma-separated values
	size_t data_line_count = 0;
	std::istringstream iss(csv);
	std::string line;
	std::getline(iss, line);
	while (std::getline(iss, line)) {
		if (!line.empty()) {
			++data_line_count;
			size_t comma_count = 0;
			for (char c : line) {
				if (c == ',') ++comma_count;
			}
			EXPECT_EQ(comma_count, 3u) << "Line: " << line;
		}
	}
	EXPECT_GT(data_line_count, 0u);
}

/** Loads the Chyse instance and its expected solution. */
struct Chyse_solution {
	DARP_instance<Amodsim_node> darp_instance;
	Solution<Amodsim_node> solution;

	Chyse_solution():
		darp_instance(DARP_benchmark_reader().read(
			fs::absolute(get_test_resource_path(fs::path("Chyse") / "config.yaml")))),
		solution(deserialize_json<Amodsim_node>(
			fs::absolute(get_test_resource_path(fs::path("Chyse") / "expected" / "solution.json")), darp_instance))
	{}
};

/** Path of a file for the current test in the temporary directory. */
fs::path test_output_path(const std::string& extension) {
	const auto* test_info = ::testing::UnitTest::GetInstance()->current_test_info();
	const fs::path directory = fs::temp_directory_path() / "DARP_benchmark_solution_test";
	fs::create_directories(directory);
	return directory / (std::string(test_info->name()) + extension);
}

TEST(Solution_test, hdf_round_trip_gives_the_same_solution) {
	const Chyse_solution chyse;
	const fs::path hdf_path = test_output_path(".h5");

	chyse.solution.HDF_serialize(hdf_path, 60);
	const Solution<Amodsim_node> loaded_solution = load_solution<Amodsim_node>(hdf_path, chyse.darp_instance);

	ASSERT_TRUE(loaded_solution.is_feasible());
	ASSERT_GT(loaded_solution.get_plans().size(), 0u);
	EXPECT_STREQ(loaded_solution.JSON_serialize(60).GetString(), chyse.solution.JSON_serialize(60).GetString());
}

TEST(Solution_test, hdf_tables_have_the_fields_of_the_json_format) {
	const Chyse_solution chyse;
	const fs::path hdf_path = test_output_path(".h5");

	chyse.solution.HDF_serialize(hdf_path, 60);
	const Solution_tables tables = read_solution_hdf(hdf_path);

	EXPECT_TRUE(tables.feasible);
	EXPECT_DOUBLE_EQ(tables.cost, chyse.solution.get_cost());
	EXPECT_EQ(tables.cost_minutes, static_cast<std::uint64_t>(std::llround(chyse.solution.get_cost() / 60)));
	EXPECT_FALSE(tables.fleet_sizing);
	EXPECT_EQ(tables.total_driving_time, chyse.solution.get_total_driving_time());
	EXPECT_EQ(tables.total_passenger_ride_time, chyse.solution.get_total_ride_time());
	EXPECT_EQ(tables.total_passenger_delay, chyse.solution.get_total_passenger_delay());
	ASSERT_EQ(tables.plan_count, chyse.solution.get_plans().size());
	ASSERT_EQ(tables.plan_set.plans.size(), chyse.solution.get_plans().size());
	EXPECT_FALSE(tables.plan_set.virtual_vehicle.has_value());

	// the first plan with its vehicle and its first action
	const VehiclePlan<Amodsim_node>& plan = chyse.solution.get_plans().front();
	const Plan_row& plan_row = tables.plan_set.plans.front();
	EXPECT_DOUBLE_EQ(plan_row.cost, plan.get_cost());
	EXPECT_EQ(plan_row.vehicle_index, static_cast<std::int32_t>(plan.get_vehicle().get_index()));
	EXPECT_EQ(plan_row.departure_time, plan.get_departure_time());
	EXPECT_EQ(plan_row.arrival_time, plan.get_arrival_time());
	ASSERT_EQ(plan_row.action_count, plan.get_actions().size());
	ASSERT_GT(plan_row.action_count, 0u);

	const auto vehicle_row = std::ranges::find(
		tables.plan_set.vehicles, plan.get_vehicle().get_index(), &Vehicle_row::index);
	ASSERT_NE(vehicle_row, tables.plan_set.vehicles.end());
	EXPECT_EQ(vehicle_row->capacity, plan.get_vehicle().get_capacity());
	EXPECT_EQ(vehicle_row->initial_location, plan.get_vehicle().get_init_position().get_index());

	const ActionData<Amodsim_node>& action_data = plan.get_actions().front();
	const Action_row& action_row = tables.plan_set.actions.front();
	EXPECT_EQ(action_row.arrival_time, action_data.get_arrival_time());
	EXPECT_EQ(action_row.departure_time, action_data.get_departure_time());
	EXPECT_EQ(action_row.id, action_data.get_action_id());
	EXPECT_EQ(action_row.request_index, static_cast<std::int32_t>(action_data.get_request_index()));
	EXPECT_EQ(action_row.type, static_cast<std::int8_t>(action_data.get_action_type()));
	EXPECT_EQ(action_row.position, action_data.get_node().get_index());
	EXPECT_EQ(action_row.min_time, action_data.get_action().get_min_time());
	EXPECT_EQ(action_row.max_time, action_data.get_action().get_max_time());
	EXPECT_EQ(action_row.service_duration, action_data.get_service_duration());
}

TEST(Solution_test, hdf_round_trip_of_infeasible_solution) {
	const Chyse_solution chyse;
	const fs::path hdf_path = test_output_path(".h5");

	Solution<Amodsim_node>().HDF_serialize(hdf_path, 60);
	const Solution<Amodsim_node> loaded_solution = load_solution<Amodsim_node>(hdf_path, chyse.darp_instance);

	EXPECT_FALSE(loaded_solution.is_feasible());
}

TEST(Solution_test, hdf_round_trip_of_solution_without_plans_keeps_dropped_requests) {
	const Chyse_solution chyse;
	const fs::path hdf_path = test_output_path(".h5");
	const std::vector<Request<Amodsim_node>>& requests = chyse.darp_instance.get_requests();
	ASSERT_GE(requests.size(), 2u);
	const Solution<Amodsim_node> solution({}, 0, {&requests[0], &requests[1]});

	solution.HDF_serialize(hdf_path, 60);
	const Solution<Amodsim_node> loaded_solution = load_solution<Amodsim_node>(hdf_path, chyse.darp_instance);

	ASSERT_TRUE(loaded_solution.is_feasible());
	EXPECT_TRUE(loaded_solution.get_plans().empty());
	EXPECT_EQ(loaded_solution.get_dropped_requests(), solution.get_dropped_requests());
	EXPECT_STREQ(loaded_solution.JSON_serialize(60).GetString(), solution.JSON_serialize(60).GetString());

	const Solution_tables tables = read_solution_hdf(hdf_path);
	ASSERT_EQ(tables.dropped_requests.size(), 2u);
	const Dropped_request_row& row = tables.dropped_requests[1];
	EXPECT_EQ(row.index, requests[1].get_index());
	EXPECT_EQ(row.min_travel_time, requests[1].get_min_travel_time());
	EXPECT_EQ(row.pickup_id, requests[1].get_pickup().get_action_id());
	EXPECT_EQ(row.pickup_position, requests[1].get_pickup().get_node().get_index());
	EXPECT_EQ(row.pickup_min_time, requests[1].get_pickup().get_min_time());
	EXPECT_EQ(row.drop_off_max_time, requests[1].get_dropoff().get_max_time());
}

TEST(Solution_test, plan_list_round_trip_in_both_formats) {
	const Chyse_solution chyse;
	const std::vector<VehiclePlan<Amodsim_node>>& plans = chyse.solution.get_plans();

	for (const std::string extension : {".json", ".h5"}) {
		const fs::path plans_path = test_output_path(extension);
		export_plans(plans, plans_path);
		const std::vector<VehiclePlan<Amodsim_node>> loaded_plans = load_plans<Amodsim_node, VehiclePlan<Amodsim_node>>(
			plans_path, chyse.darp_instance, chyse.darp_instance.get_vehicles(), nullptr);

		ASSERT_EQ(loaded_plans.size(), plans.size()) << extension;
		for (std::size_t i = 0; i < plans.size(); ++i) {
			EXPECT_EQ(&loaded_plans[i].get_vehicle(), &plans[i].get_vehicle()) << extension;
			EXPECT_DOUBLE_EQ(loaded_plans[i].get_cost(), plans[i].get_cost()) << extension;
			EXPECT_EQ(loaded_plans[i].get_departure_time(), plans[i].get_departure_time()) << extension;
			EXPECT_EQ(loaded_plans[i].get_arrival_time(), plans[i].get_arrival_time()) << extension;
			EXPECT_EQ(loaded_plans[i].get_actions(), plans[i].get_actions()) << extension;
		}
	}
}

TEST(Solution_test, output_format_parsing) {
	EXPECT_EQ(parse_output_format("json"), Output_format::json);
	EXPECT_EQ(parse_output_format("hdf"), Output_format::hdf);
	EXPECT_THROW((void) parse_output_format("h5"), std::runtime_error);
	EXPECT_TRUE(is_hdf_path("a/solution.h5"));
	EXPECT_TRUE(is_hdf_path("solution.hdf5"));
	EXPECT_TRUE(is_hdf_path("solution.hdf"));
	EXPECT_FALSE(is_hdf_path("config.yaml-solution.json"));
}

TEST(Solution_test, export_simple_csv_from_ih_solver) {
	std::shared_ptr<Travel_time_provider<Cordeau_node>> travel_time_provider
		= std::make_shared<Euclidean_travel_time_provider<Cordeau_node>>((unsigned short)60);

	auto vehicles = std::make_unique<std::vector<Vehicle<Cordeau_node>>>();
	auto requests = std::make_unique<std::vector<Request<Cordeau_node>>>();
	std::shared_ptr<Cordeau_node> vehicle_init_position{new Cordeau_node{0, 0}};
	Vehicle<Cordeau_node> vehicle{0, vehicle_init_position, 1};
	vehicles->push_back(vehicle);
	std::shared_ptr<Cordeau_node> from{new Cordeau_node{0, 0}};
	std::shared_ptr<Cordeau_node> to{new Cordeau_node{1, 0}};
	requests->emplace_back(
		0u, 1u, 0u, from, 0u, 5u, to, 0u,
		75u, (unsigned short)60u, (unsigned short)5u, (unsigned short)10u
	);

	auto config = std::make_shared<DARP_instance_configuration>(135, 135, true);
	auto instance = std::make_shared<DARP_instance<Cordeau_node>>(
		std::move(requests),
		std::move(vehicles),
		travel_time_provider,
		config
	);
	auto solver_config = fc::load<DARP_benchmark_config>();
	Insertion_heuristic_solver<Cordeau_node> solver(*instance, solver_config, fs::path{});
	std::unique_ptr<Solution<Cordeau_node>> solution = solver.solve();

	ASSERT_TRUE(solution->is_feasible());
	std::string csv = solution->export_simple_csv();

	EXPECT_TRUE(csv.starts_with("plan,request,pickup_time,dropoff_time"));

	VehiclePlan<Cordeau_node> plan = (*solution)[0];
	unsigned int expected_pickup_time = plan[0].get_service_start_time();
	unsigned int expected_dropoff_time = plan[1].get_service_start_time();
	std::string expected_row = "0,0," + std::to_string(expected_pickup_time) + "," +
	                          std::to_string(expected_dropoff_time) + "\n";
	EXPECT_TRUE(csv.find(expected_row) != std::string::npos);
}

}  // namespace
