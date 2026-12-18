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

#include <span>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include <fmt/format.h>

#include "../ActionData.h"
#include "../travel_time_provider/Travel_time_provider.h"
#include "Movement_actions.h"

/**
 * @brief Completes the executed actions of a vehicle to the actions of an output plan, in which the arrival at an
 * action equals the departure from the previous action plus the travel time between their nodes.
 *
 * A solver that lets a vehicle stand between two actions does not have to record where: the place follows from the
 * schedule. The time between two actions that exceeds the travel time is spent at the first of them, so that the
 * vehicle leaves at the latest time that still reaches the second one on schedule:
 *  - after a service action, a wait action at its node is added, from its departure to the time the vehicle leaves;
 *  - a reroute or wait action is turned into a wait that lasts until the vehicle leaves.
 *
 * A reroute action records the node where a vehicle left its previous route. If the vehicle did not stop there and
 * the node lies on a shortest path between the actions around it, the reroute changes nothing and it is removed.
 *
 * The positions of the actions and the links between the pickups and the drop-offs are set for the returned list.
 *
 * @param actions executed actions of one vehicle in the order of execution, without depot actions
 * @param origin node where the vehicle starts, used to remove a leading reroute on the shortest path to the first
 * other action; nullptr if the vehicle has no start node (a virtual vehicle)
 * @param movement_actions owner of the created wait actions
 * @throws std::runtime_error if an action is reached sooner than the travel time allows
 */
template<typename N>
[[nodiscard]] std::vector<ActionData<N>> close_gaps_with_waits(
	std::span<const ActionData<N>> actions,
	const N* origin,
	const Travel_time_provider<N>& travel_time_provider,
	Movement_actions<N>& movement_actions
) {
	// reroutes that change nothing are left out
	std::vector<const ActionData<N>*> kept;
	kept.reserve(actions.size());
	for(std::size_t i = 0; i < actions.size(); ++i) {
		const ActionData<N>& action = actions[i];
		if(action.get_action_type() == Action_type::reroute && i + 1 < actions.size()) {
			const N* previous_node = kept.empty() ? origin : &kept.back()->get_node();
			const ActionData<N>& next = actions[i + 1];
			const auto to_next = travel_time_provider.get_travel_time(action.get_node(), next.get_node());
			const bool leaves_at_once
				= static_cast<time_type>(action.get_departure_time()) + to_next == next.get_arrival_time();
			if(previous_node != nullptr && leaves_at_once) {
				const auto direct = travel_time_provider.get_travel_time(*previous_node, next.get_node());
				if(travel_time_provider.get_travel_time(*previous_node, action.get_node()) + to_next == direct) {
					continue;
				}
			}
		}
		kept.push_back(&action);
	}

	std::vector<ActionData<N>> completed;
	completed.reserve(kept.size());
	const auto no_other_action = static_cast<index_in_plan>(-1);
	for(std::size_t i = 0; i < kept.size(); ++i) {
		const ActionData<N>& action = *kept[i];
		const auto departure = static_cast<time_type>(action.get_departure_time());
		time_type leaves_at = departure;
		if(i + 1 < kept.size()) {
			const ActionData<N>& next = *kept[i + 1];
			const auto travel_time = travel_time_provider.get_travel_time(action.get_node(), next.get_node());
			if(departure + travel_time > next.get_arrival_time()) {
				throw std::runtime_error(fmt::format(
					"close_gaps_with_waits: the action {} is reached at {}, but the vehicle leaves the action {} at {} "
					"and the travel time is {}",
					next.get_action().get_action_id(), next.get_arrival_time(), action.get_action().get_action_id(),
					departure, travel_time));
			}
			leaves_at = next.get_arrival_time() - travel_time;
		}

		const auto position = static_cast<index_in_plan>(completed.size());
		if(leaves_at == departure || is_service_action(action.get_action_type())) {
			// a copy keeps what the solver set for the action in this plan (e.g., a tightened max time)
			ActionData<N>& copy = completed.emplace_back(action);
			copy.set_position_in_plan(position);
			copy.set_other_action_data_index(no_other_action);
		}
		if(leaves_at == departure) {
			continue;
		}
		if(is_service_action(action.get_action_type())) {
			const Action<N>& wait = movement_actions.create(Action_type::wait, action.get_node());
			completed.emplace_back(
				wait, departure, static_cast<int>(leaves_at), static_cast<index_in_plan>(position + 1), no_other_action);
		}
		else {
			// the vehicle stands at the node of a reroute or a wait
			const Action<N>& wait = action.get_action_type() == Action_type::wait
				? action.get_action()
				: movement_actions.create(Action_type::wait, action.get_node());
			completed.emplace_back(
				wait, action.get_arrival_time(), static_cast<int>(leaves_at), position, no_other_action);
		}
	}

	// links between the pickups and the drop-offs; a drop-off of a request picked up elsewhere keeps no link
	std::unordered_map<const Action<N>*, index_in_plan> pickups;
	for(index_in_plan i = 0; i < static_cast<index_in_plan>(completed.size()); ++i) {
		const Action<N>& action = completed[i].get_action();
		if(action.get_action_type() == Action_type::pickup) {
			pickups.emplace(&static_cast<const Service_action<N>&>(action).get_request().get_pickup(), i);
		}
		else if(action.get_action_type() == Action_type::dropoff) {
			const auto pickup_it
				= pickups.find(&static_cast<const Service_action<N>&>(action).get_request().get_pickup());
			if(pickup_it != pickups.end()) {
				completed[i].set_other_action_data_index(pickup_it->second);
				completed[pickup_it->second].set_other_action_data_index(i);
			}
		}
	}
	return completed;
}
