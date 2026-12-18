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
#include <span>
#include <stdexcept>
#include <vector>

#include "gtest_wrapper.h"

#include "../src/Cordeau_benchmark.h"
#include "../src/plan/Movement_actions.h"
#include "../src/plan/Plan_completion.h"
#include "../src/travel_time_provider/Euclidean_travel_time_provider.h"

namespace {

/**
 * Requests on a line with one second per coordinate unit: the vehicle starts at 0, request A goes 10 -> 30, request B
 * 40 -> 60. The ids of the service actions are 0 to 3.
 */
struct Line {
	Euclidean_travel_time_provider<Cordeau_node> travel_time_provider{static_cast<unsigned short>(1)};
	Cordeau_node origin{0.f, 0.f, 0u};
	std::vector<Request<Cordeau_node>> requests;
	Movement_actions<Cordeau_node> movement_actions{4u};
	std::vector<ActionData<Cordeau_node>> actions;

	Line() {
		requests.reserve(2);
		requests.emplace_back(
			0u, 0u, 1u, std::make_shared<Cordeau_node>(10.f, 0.f, 1u), 0u, 1000u,
			std::make_shared<Cordeau_node>(30.f, 0.f, 2u), 0u, 1000u, static_cast<unsigned short>(20));
		requests.emplace_back(
			1u, 2u, 3u, std::make_shared<Cordeau_node>(40.f, 0.f, 3u), 0u, 1000u,
			std::make_shared<Cordeau_node>(60.f, 0.f, 4u), 0u, 1000u, static_cast<unsigned short>(20));
	}

	void add(const Action<Cordeau_node>& action, unsigned arrival, int departure) {
		actions.emplace_back(
			action, arrival, departure, static_cast<index_in_plan>(actions.size()), static_cast<index_in_plan>(-1));
	}

	const Action<Cordeau_node>& reroute_at(float x) {
		return movement_actions.create(Action_type::reroute, Cordeau_node(x, 0.f, 100u));
	}

	[[nodiscard]] std::vector<ActionData<Cordeau_node>> complete() {
		return close_gaps_with_waits<Cordeau_node>(actions, &origin, travel_time_provider, movement_actions);
	}
};

TEST(Movement_actions_test, ids_continue_after_the_first_id) {
	Movement_actions<Cordeau_node> movement_actions(4u);
	const Cordeau_node node(5.f, 0.f, 7u);

	const Action<Cordeau_node>& wait = movement_actions.create(Action_type::wait, node);
	const Action<Cordeau_node>& loaded = movement_actions.create(Action_type::reroute, node, 10u);
	const Action<Cordeau_node>& reroute = movement_actions.create(Action_type::reroute, node);

	EXPECT_EQ(wait.get_action_id(), 4u);
	EXPECT_EQ(wait.get_action_type(), Action_type::wait);
	EXPECT_EQ(wait.get_node().get_index(), 7u);
	EXPECT_EQ(loaded.get_action_id(), 10u);
	EXPECT_EQ(reroute.get_action_id(), 11u);
	// the actions keep their addresses when the owner grows
	EXPECT_EQ(wait.get_action_id(), 4u);
	EXPECT_EQ(movement_actions.size(), 3u);
	EXPECT_THROW((void) movement_actions.create(Action_type::pickup, node), std::invalid_argument);
}

TEST(Plan_completion_test, plan_without_gaps_is_kept) {
	Line line;
	line.add(line.requests[0].get_pickup(), 10, 10);
	line.add(line.requests[0].get_dropoff(), 30, 30);

	const auto completed = line.complete();

	ASSERT_EQ(completed.size(), 2u);
	EXPECT_EQ(completed[0].get_other_action_data_index(), 1);
	EXPECT_EQ(completed[1].get_other_action_data_index(), 0);
	EXPECT_EQ(line.movement_actions.size(), 0u);
}

TEST(Plan_completion_test, gap_after_a_service_action_becomes_a_wait_at_its_node) {
	Line line;
	line.add(line.requests[0].get_pickup(), 10, 10);
	line.add(line.requests[0].get_dropoff(), 30, 30);
	// 10 s of travel from the drop-off of A, but the vehicle arrives 100 s after it
	line.add(line.requests[1].get_pickup(), 130, 130);
	line.add(line.requests[1].get_dropoff(), 150, 150);

	const auto completed = line.complete();

	ASSERT_EQ(completed.size(), 5u);
	const ActionData<Cordeau_node>& wait = completed[2];
	EXPECT_EQ(wait.get_action_type(), Action_type::wait);
	EXPECT_EQ(wait.get_action_id(), 4u);
	EXPECT_EQ(wait.get_node().get_index(), 2u);
	EXPECT_EQ(wait.get_arrival_time(), 30u);
	EXPECT_EQ(wait.get_departure_time(), 120);
	EXPECT_EQ(completed[1].get_departure_time(), 30);
	// positions and links follow the new rows
	for(index_in_plan i = 0; i < 5; ++i) {
		EXPECT_EQ(completed[i].get_position_in_plan(), i);
	}
	EXPECT_EQ(completed[3].get_other_action_data_index(), 4);
	EXPECT_EQ(completed[4].get_other_action_data_index(), 3);
	EXPECT_EQ(completed[2].get_other_action_data_index(), static_cast<index_in_plan>(-1));
}

TEST(Plan_completion_test, reroute_on_the_shortest_path_is_removed) {
	Line line;
	line.add(line.reroute_at(5), 5, 5);
	line.add(line.requests[0].get_pickup(), 10, 10);
	line.add(line.reroute_at(20), 20, 20);
	line.add(line.requests[0].get_dropoff(), 30, 30);

	const auto completed = line.complete();

	ASSERT_EQ(completed.size(), 2u);
	EXPECT_EQ(completed[0].get_action_type(), Action_type::pickup);
	EXPECT_EQ(completed[1].get_action_type(), Action_type::dropoff);
}

TEST(Plan_completion_test, reroute_off_the_shortest_path_is_kept) {
	Line line;
	line.add(line.requests[0].get_pickup(), 10, 10);
	line.add(line.requests[0].get_dropoff(), 30, 30);
	// the vehicle drove towards 50 before it was sent back to the pickup of B at 40
	line.add(line.reroute_at(50), 50, 50);
	line.add(line.requests[1].get_pickup(), 60, 60);

	const auto completed = line.complete();

	ASSERT_EQ(completed.size(), 4u);
	EXPECT_EQ(completed[2].get_action_type(), Action_type::reroute);
	EXPECT_EQ(completed[2].get_arrival_time(), 50u);
	EXPECT_EQ(completed[2].get_departure_time(), 50);
}

TEST(Plan_completion_test, vehicle_standing_at_a_reroute_node_waits_there) {
	Line line;
	line.add(line.requests[0].get_pickup(), 10, 10);
	// the node is on the shortest path, but the vehicle stands there for 15 s
	line.add(line.reroute_at(20), 20, 20);
	line.add(line.requests[0].get_dropoff(), 45, 45);

	const auto completed = line.complete();

	ASSERT_EQ(completed.size(), 3u);
	EXPECT_EQ(completed[1].get_action_type(), Action_type::wait);
	EXPECT_EQ(completed[1].get_arrival_time(), 20u);
	EXPECT_EQ(completed[1].get_departure_time(), 35);
	EXPECT_EQ(completed[0].get_other_action_data_index(), 2);
}

TEST(Plan_completion_test, action_reached_sooner_than_the_travel_time_allows_is_refused) {
	Line line;
	line.add(line.requests[0].get_pickup(), 10, 10);
	line.add(line.requests[0].get_dropoff(), 25, 25);

	EXPECT_THROW((void) line.complete(), std::runtime_error);
}

}
