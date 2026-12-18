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
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gtest_wrapper.h"

#include "../src/Cordeau_benchmark.h"
#include "../src/DARP_instance.h"
#include "../src/Solution.h"
#include "../src/cost/Cost_evaluator.h"
#include "../src/cost/Leg_cost_component.h"
#include "../src/plan/VehiclePlan.h"
#include "../src/travel_time_provider/Euclidean_travel_time_provider.h"

namespace {

/**
 * Instance on a line with one second per coordinate unit: depot at 0, request A 10 -> 30 (desired at 10), request B
 * 40 -> 60 (desired at 35, so its direct ride would arrive at 55). The plan serves both requests in order without
 * waiting: legs 10 + 20 + 10 + 20 = 60 s, drop-off delays 0 + 5 = 5 s, return leg 60 s.
 */
struct Line_instance {
	std::shared_ptr<Euclidean_travel_time_provider<Cordeau_node>> travel_time_provider
		= std::make_shared<Euclidean_travel_time_provider<Cordeau_node>>(static_cast<unsigned short>(1));
	std::shared_ptr<Cordeau_node> depot = std::make_shared<Cordeau_node>(0.f, 0.f, 0u);
	std::shared_ptr<Cordeau_node> a_pickup = std::make_shared<Cordeau_node>(10.f, 0.f, 1u);
	std::shared_ptr<Cordeau_node> a_dropoff = std::make_shared<Cordeau_node>(30.f, 0.f, 2u);
	std::shared_ptr<Cordeau_node> b_pickup = std::make_shared<Cordeau_node>(40.f, 0.f, 3u);
	std::shared_ptr<Cordeau_node> b_dropoff = std::make_shared<Cordeau_node>(60.f, 0.f, 4u);

	std::unique_ptr<std::vector<Request<Cordeau_node>>> requests = std::make_unique<std::vector<Request<Cordeau_node>>>();
	std::unique_ptr<std::vector<Vehicle<Cordeau_node>>> vehicles = std::make_unique<std::vector<Vehicle<Cordeau_node>>>();

	Line_instance() {
		requests->emplace_back(0u, 0u, 1u, a_pickup, 10u, 100u, a_dropoff, 30u, 200u, static_cast<unsigned short>(20));
		requests->emplace_back(1u, 2u, 3u, b_pickup, 35u, 100u, b_dropoff, 55u, 200u, static_cast<unsigned short>(20));
		vehicles->emplace_back(0u, depot, static_cast<unsigned short>(4));
	}

	/** The plan serving A then B without waiting; its stored cost is \p stored_cost. */
	[[nodiscard]] VehiclePlan<Cordeau_node> make_plan(cost_type stored_cost, unsigned b_pickup_arrival = 40) const {
		VehiclePlan<Cordeau_node> plan{vehicles->at(0), 4};
		const auto add = [&plan](const Action<Cordeau_node>& action, unsigned arrival, unsigned departure) {
			ActionData<Cordeau_node>& action_data = plan.add_action(action);
			action_data.set_arrival_time(arrival);
			action_data.set_departure_time(departure);
		};
		add(requests->at(0).get_pickup(), 10, 10);
		add(requests->at(0).get_dropoff(), 30, 30);
		add(requests->at(1).get_pickup(), b_pickup_arrival, b_pickup_arrival);
		add(requests->at(1).get_dropoff(), b_pickup_arrival + 20, b_pickup_arrival + 20);
		plan.set_departure_time(0);
		plan.set_arrival_time(b_pickup_arrival + 20);
		plan.set_cost(stored_cost);
		return plan;
	}

	[[nodiscard]] DARP_instance<Cordeau_node> make_instance(const DARP_instance_configuration& configuration) {
		return DARP_instance<Cordeau_node>{
			std::move(requests), std::move(vehicles), travel_time_provider,
			std::make_shared<DARP_instance_configuration>(configuration)};
	}
};

/**
 * Distance component over the nodes of Line_instance with the asymmetric distance 100 * from + to: the plan legs
 * 0 -> 1 -> 2 -> 3 -> 4 have 1 + 102 + 203 + 304 = 610 m, the return leg 4 -> 0 has 400 m.
 */
std::shared_ptr<const Leg_cost_component> line_distance(double weight) {
	constexpr unsigned size = 5;
	auto matrix = std::make_unique<uint32_t[]>(size * size);
	for(unsigned from = 0; from < size; ++from) {
		for(unsigned to = 0; to < size; ++to) {
			matrix[from * size + to] = from == to ? 0 : 100 * from + to;
		}
	}
	return std::make_shared<const Matrix_leg_cost_component>("distance", weight, std::move(matrix), size);
}

DARP_instance_configuration configuration_with(Cost_weights weights, bool return_to_depot = false,
	problem_type problem = problem_type::darp) {
	return DARP_instance_configuration{0, 0, return_to_depot, false, 0, weights, problem};
}

}

TEST(Cost_evaluator_test, default_weights_equal_travel_time) {
	Line_instance instance;
	const auto configuration = configuration_with({});
	const Cost_evaluator evaluator = Cost_evaluator::from_configuration(configuration);
	const VehiclePlan<Cordeau_node> plan = instance.make_plan(0);

	const Cost_breakdown breakdown = evaluator.evaluate<Cordeau_node>(plan, *instance.travel_time_provider, configuration);

	EXPECT_DOUBLE_EQ(breakdown.travel_time, 60.0);
	EXPECT_DOUBLE_EQ(breakdown.passenger_delay, 5.0);
	EXPECT_DOUBLE_EQ(breakdown.plan_constant, 0.0);
	EXPECT_DOUBLE_EQ(breakdown.total, 60.0);
}

TEST(Cost_evaluator_test, weighted_components) {
	Line_instance instance;
	const auto configuration = configuration_with({1.0, 0.5, 10.0});
	const Cost_evaluator evaluator = Cost_evaluator::from_configuration(configuration);
	const VehiclePlan<Cordeau_node> plan = instance.make_plan(0);

	const Cost_breakdown breakdown = evaluator.evaluate<Cordeau_node>(plan, *instance.travel_time_provider, configuration);

	EXPECT_DOUBLE_EQ(breakdown.plan_constant, 10.0);
	EXPECT_DOUBLE_EQ(breakdown.total, 60.0 + 0.5 * 5.0 + 10.0);

	// the incremental hooks agree with the full evaluation
	const cost_type incremental = evaluator.plan_constant()
		+ evaluator.leg_cost(*instance.depot, *instance.a_pickup, 10)
		+ evaluator.leg_cost(*instance.a_pickup, *instance.a_dropoff, 20)
		+ evaluator.leg_cost(*instance.a_dropoff, *instance.b_pickup, 10)
		+ evaluator.leg_cost(*instance.b_pickup, *instance.b_dropoff, 20)
		+ evaluator.dropoff_cost(30, Cost_evaluator::ideal_dropoff_arrival(instance.requests->at(0)))
		+ evaluator.dropoff_cost(60, Cost_evaluator::ideal_dropoff_arrival(instance.requests->at(1)));
	EXPECT_TRUE(costs_equal(incremental, breakdown.total));
}

TEST(Cost_evaluator_test, empty_plan_has_no_cost) {
	Line_instance instance;
	const auto configuration = configuration_with({1.0, 0.5, 10.0});
	const Cost_evaluator evaluator = Cost_evaluator::from_configuration(configuration);
	const VehiclePlan<Cordeau_node> plan{instance.vehicles->at(0), 4};

	const Cost_breakdown breakdown = evaluator.evaluate<Cordeau_node>(plan, *instance.travel_time_provider, configuration);

	EXPECT_DOUBLE_EQ(breakdown.total, 0.0);
	EXPECT_DOUBLE_EQ(breakdown.plan_constant, 0.0);
}

TEST(Cost_evaluator_test, return_to_depot_leg) {
	Line_instance instance;
	const VehiclePlan<Cordeau_node> plan = instance.make_plan(0);

	const auto darp = configuration_with({}, true, problem_type::darp);
	EXPECT_DOUBLE_EQ(
		Cost_evaluator::from_configuration(darp).evaluate<Cordeau_node>(plan, *instance.travel_time_provider, darp).travel_time,
		120.0);

	// fleet sizing never prices the return leg
	const auto fleet_sizing = configuration_with({}, true, problem_type::fleet_sizing);
	EXPECT_DOUBLE_EQ(
		Cost_evaluator::from_configuration(fleet_sizing).evaluate<Cordeau_node>(plan, *instance.travel_time_provider, fleet_sizing).travel_time,
		60.0);
}

TEST(Cost_evaluator_test, time_between_actions_beyond_the_travel_time_is_not_driving) {
	Line_instance instance;
	const auto configuration = configuration_with({});
	// the vehicle reaches the pickup of B 5 s later than the direct leg takes: it stood somewhere for 5 s
	const VehiclePlan<Cordeau_node> plan = instance.make_plan(0, 45);

	const Cost_breakdown breakdown = Cost_evaluator::from_configuration(configuration)
		.evaluate<Cordeau_node>(plan, *instance.travel_time_provider, configuration);

	EXPECT_DOUBLE_EQ(breakdown.travel_time, 60.0);
	EXPECT_DOUBLE_EQ(breakdown.passenger_delay, 10.0);
}

TEST(Cost_evaluator_test, wait_and_reroute_actions_are_legs_of_the_plan) {
	Line_instance instance;
	const auto configuration = configuration_with({});
	Movement_actions<Cordeau_node> movement_actions(4u);
	// after the drop-off of A at 30, the vehicle waits there for 5 s, drives to 50, where it is re-routed, and returns
	// to the pickup of B at 40: legs 10 + 20 + 0 + 20 + 10 + 20 = 80 s
	const Cordeau_node reroute_node(50.f, 0.f, 5u);
	VehiclePlan<Cordeau_node> plan{instance.vehicles->at(0), 4};
	const auto add = [&plan](const Action<Cordeau_node>& action, unsigned arrival, unsigned departure) {
		ActionData<Cordeau_node>& action_data = plan.add_action(action);
		action_data.set_arrival_time(arrival);
		action_data.set_departure_time(departure);
	};
	add(instance.requests->at(0).get_pickup(), 10, 10);
	add(instance.requests->at(0).get_dropoff(), 30, 30);
	add(movement_actions.create(Action_type::wait, *instance.a_dropoff), 30, 35);
	add(movement_actions.create(Action_type::reroute, reroute_node), 55, 55);
	add(instance.requests->at(1).get_pickup(), 65, 65);
	add(instance.requests->at(1).get_dropoff(), 85, 85);
	plan.set_departure_time(0);
	plan.set_arrival_time(85);

	const Cost_breakdown breakdown = Cost_evaluator::from_configuration(configuration)
		.evaluate<Cordeau_node>(plan, *instance.travel_time_provider, configuration);

	EXPECT_DOUBLE_EQ(breakdown.travel_time, 80.0);
	EXPECT_DOUBLE_EQ(breakdown.passenger_delay, 30.0);
	EXPECT_EQ(plan.get_driving_time(), 80u);
	EXPECT_EQ(plan.get_service_time(), 0u);
	EXPECT_EQ(plan.get_waiting_time(), 5u);
	plan.set_cost(breakdown.total);
	EXPECT_TRUE(plan.full_check(configuration, *instance.travel_time_provider, false, false));
}

TEST(Cost_evaluator_test, full_check_compares_with_the_evaluated_cost) {
	Line_instance instance;
	const auto configuration = configuration_with({1.0, 0.5, 10.0});

	const VehiclePlan<Cordeau_node> correct = instance.make_plan(72.5);
	EXPECT_TRUE(correct.full_check(configuration, *instance.travel_time_provider, false, false));

	const VehiclePlan<Cordeau_node> wrong = instance.make_plan(60);
	try {
		wrong.full_check(configuration, *instance.travel_time_provider, false, false);
		FAIL() << "full_check accepted a wrong plan cost";
	}
	catch(const std::runtime_error& error) {
		EXPECT_NE(std::string(error.what()).find("computed 72.5"), std::string::npos) << error.what();
	}
}

TEST(Cost_evaluator_test, solution_evaluates_plan_costs) {
	Line_instance instance_data;
	std::vector<VehiclePlan<Cordeau_node>> plans;
	plans.push_back(instance_data.make_plan(12345));
	const DARP_instance<Cordeau_node> instance = instance_data.make_instance(configuration_with({1.0, 0.5, 10.0}));

	const Solution<Cordeau_node> solution{instance, std::move(plans)};

	EXPECT_DOUBLE_EQ(solution.get_plans().at(0).get_cost(), 72.5);
	EXPECT_DOUBLE_EQ(solution.get_cost(), 72.5);
	EXPECT_EQ(solution.get_dropped_request_count(), 0u);
}

TEST(Cost_evaluator_test, distance_component) {
	Line_instance instance;
	const auto configuration = configuration_with({1.0, 0.5, 10.0, {line_distance(0.01)}});
	const Cost_evaluator evaluator = Cost_evaluator::from_configuration(configuration);
	const VehiclePlan<Cordeau_node> plan = instance.make_plan(0);

	const Cost_breakdown breakdown = evaluator.evaluate<Cordeau_node>(plan, *instance.travel_time_provider, configuration);

	ASSERT_EQ(breakdown.leg_components.size(), 1u);
	EXPECT_DOUBLE_EQ(breakdown.leg_components[0], 610.0);
	EXPECT_DOUBLE_EQ(breakdown.total, 72.5 + 6.1);

	// the weighted components sum to the total
	cost_type sum = 0;
	for(const auto& [key, value]: breakdown.components(configuration.get_cost_weights())) {
		sum += value;
		if(key == "distance") {
			EXPECT_DOUBLE_EQ(value, 6.1);
		}
	}
	EXPECT_TRUE(costs_equal(sum, breakdown.total));

	// the incremental hooks agree with the full evaluation
	const cost_type incremental = evaluator.plan_constant()
		+ evaluator.leg_cost(*instance.depot, *instance.a_pickup, 10)
		+ evaluator.leg_cost(*instance.a_pickup, *instance.a_dropoff, 20)
		+ evaluator.leg_cost(*instance.a_dropoff, *instance.b_pickup, 10)
		+ evaluator.leg_cost(*instance.b_pickup, *instance.b_dropoff, 20)
		+ evaluator.dropoff_cost(30, Cost_evaluator::ideal_dropoff_arrival(instance.requests->at(0)))
		+ evaluator.dropoff_cost(60, Cost_evaluator::ideal_dropoff_arrival(instance.requests->at(1)));
	EXPECT_TRUE(costs_equal(incremental, breakdown.total));
}

TEST(Cost_evaluator_test, distance_component_on_return_leg) {
	Line_instance instance;
	const auto configuration = configuration_with({1.0, 0.0, 0.0, {line_distance(1.0)}}, true);
	const VehiclePlan<Cordeau_node> plan = instance.make_plan(0);

	const Cost_breakdown breakdown = Cost_evaluator::from_configuration(configuration)
		.evaluate<Cordeau_node>(plan, *instance.travel_time_provider, configuration);

	EXPECT_DOUBLE_EQ(breakdown.leg_components[0], 1010.0);
	EXPECT_DOUBLE_EQ(breakdown.total, 120.0 + 1010.0);
}

TEST(Cost_evaluator_test, distance_component_ignores_virtual_first_leg) {
	Line_instance instance;
	const auto configuration = configuration_with({1.0, 0.0, 0.0, {line_distance(1.0)}});
	const Cost_evaluator evaluator = Cost_evaluator::from_configuration(configuration);
	const VehiclePlan<Cordeau_node> plan = instance.make_plan(0);

	// a virtual vehicle has no position: its first leg starts at the virtual node
	const Virtual_vehicle virtual_vehicle(4, 10);
	const Cordeau_node& origin = instance.travel_time_provider->get_origin_node(virtual_vehicle);
	EXPECT_EQ(&origin, &virtual_node<Cordeau_node>());
	EXPECT_EQ(&instance.travel_time_provider->get_origin_node(instance.vehicles->at(0)), instance.depot.get());

	const Cost_breakdown breakdown = evaluator.evaluate_sequence(
		origin, 10, plan, *instance.travel_time_provider, std::nullopt);
	EXPECT_DOUBLE_EQ(breakdown.leg_components[0], 609.0);
	EXPECT_DOUBLE_EQ(evaluator.leg_cost(origin, *instance.a_pickup, 10), 10.0);
	EXPECT_DOUBLE_EQ(evaluator.leg_cost(*instance.depot, *instance.a_pickup, 10), 11.0);
}

Cost_weights plan_duration_weights(double weight) {
	Cost_weights weights;
	weights.travel_time_weight = 0.0;
	weights.plan_duration_weight = weight;
	return weights;
}

TEST(Cost_evaluator_test, plan_duration_from_departure_to_last_action) {
	Line_instance instance;
	const auto configuration = configuration_with(plan_duration_weights(2.0));
	const Cost_evaluator evaluator = Cost_evaluator::from_configuration(configuration);
	// B is picked up at 50 instead of 40: the plan departs at 0 and ends with the B drop-off at 70
	const VehiclePlan<Cordeau_node> plan = instance.make_plan(0, 50);

	const Cost_breakdown breakdown = evaluator.evaluate<Cordeau_node>(plan, *instance.travel_time_provider, configuration);

	EXPECT_DOUBLE_EQ(breakdown.plan_duration, 70.0);
	EXPECT_DOUBLE_EQ(breakdown.total, 140.0);
	EXPECT_DOUBLE_EQ(evaluator.plan_duration_cost(0, 70), 140.0);
}

TEST(Cost_evaluator_test, plan_duration_includes_return_leg) {
	Line_instance instance;
	const auto configuration = configuration_with(plan_duration_weights(1.0), true);
	const Cost_evaluator evaluator = Cost_evaluator::from_configuration(configuration);
	const VehiclePlan<Cordeau_node> plan = instance.make_plan(0);

	const Cost_breakdown breakdown = evaluator.evaluate<Cordeau_node>(plan, *instance.travel_time_provider, configuration);

	// the last action ends at 60, the return leg takes 60 s
	EXPECT_DOUBLE_EQ(breakdown.plan_duration, 120.0);
	EXPECT_DOUBLE_EQ(breakdown.total, 120.0);
}

TEST(Cost_evaluator_test, empty_plan_has_no_duration) {
	Line_instance instance;
	const auto configuration = configuration_with(plan_duration_weights(1.0));
	const Cost_evaluator evaluator = Cost_evaluator::from_configuration(configuration);
	const VehiclePlan<Cordeau_node> plan{instance.vehicles->at(0), 4};

	const Cost_breakdown breakdown = evaluator.evaluate<Cordeau_node>(plan, *instance.travel_time_provider, configuration);

	EXPECT_DOUBLE_EQ(breakdown.plan_duration, 0.0);
	EXPECT_DOUBLE_EQ(breakdown.total, 0.0);
}

TEST(Cost_evaluator_test, solution_writes_cost_components) {
	Line_instance instance_data;
	std::vector<VehiclePlan<Cordeau_node>> plans;
	plans.push_back(instance_data.make_plan(0));
	const DARP_instance<Cordeau_node> instance
		= instance_data.make_instance(configuration_with({1.0, 0.5, 10.0, {line_distance(0.01)}}));

	const Solution<Cordeau_node> solution{instance, std::move(plans)};
	const auto json = solution.JSON_serialize();
	rapidjson::Document document;
	document.Parse(json.GetString());

	EXPECT_DOUBLE_EQ(document["cost"].GetDouble(), 72.5 + 6.1);
	const auto& components = document["cost_components"];
	EXPECT_DOUBLE_EQ(components["travel_time"].GetDouble(), 60.0);
	EXPECT_DOUBLE_EQ(components["passenger_delay"].GetDouble(), 2.5);
	EXPECT_DOUBLE_EQ(components["vehicle_capital"].GetDouble(), 10.0);
	EXPECT_DOUBLE_EQ(components["distance"].GetDouble(), 6.1);
	EXPECT_DOUBLE_EQ(components["plan_duration"].GetDouble(), 0.0);
	EXPECT_DOUBLE_EQ(document["plans"][0]["cost_components"]["distance"].GetDouble(), 6.1);
}
