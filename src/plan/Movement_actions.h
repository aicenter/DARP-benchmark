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

#include <algorithm>
#include <concepts>
#include <deque>
#include <limits>
#include <memory>
#include <stdexcept>

#include "../Action.h"
#include "../DARP_instance.h"

/**
 * @brief Owner of the movement actions of a set of plans: the waits and the reroutes (see Action_type).
 *
 * The service actions of a plan belong to the requests of the instance. The movement actions belong to no request:
 * they are created when a plan is completed for the output (see close_gaps_with_waits), by a solver that changes the
 * route of a vehicle, or when plans are loaded from a file. A plan only refers to its actions, so the owner has to
 * outlive the plans and their copies: a Solution keeps the one of its plans, and the caller of load_plans keeps the
 * one it passes in. The actions keep their addresses when new ones are added.
 *
 * The ids continue after the ids of the service actions of the instance, so they are unique among all actions.
 * @tparam N node type
 */
template<typename N>
class Movement_actions {
public:
	/** @param first_id id of the first created action */
	explicit Movement_actions(unsigned first_id): next_id(first_id) {}

	/** Owner whose ids start after the largest service action id of \p instance. */
	explicit Movement_actions(const DARP_instance<N>& instance): next_id(0) {
		for(const Request<N>& request: instance.get_requests()) {
			next_id = std::max({next_id, request.get_pickup().get_action_id() + 1, request.get_dropoff().get_action_id() + 1});
		}
	}

	Movement_actions(const Movement_actions&) = delete;
	Movement_actions& operator=(const Movement_actions&) = delete;

	/** Creates a wait or a reroute at \p node with the next free id. */
	const Action<N>& create(Action_type type, const N& node) {
		return create(type, node, next_id);
	}

	/** Creates a wait or a reroute at \p node with a given id (an action loaded from a file). */
	const Action<N>& create(Action_type type, const N& node, unsigned id) {
		if(!is_movement_action(type)) {
			throw std::invalid_argument("Movement_actions: only wait and reroute actions can be created");
		}
		next_id = std::max(next_id, id + 1);
		// no time window: any time is allowed
		return actions.emplace_back(
			std::make_shared<N>(node), id, 0u, std::numeric_limits<unsigned>::max(), type, static_cast<unsigned short>(0));
	}

	/**
	 * Creates a wait or a reroute at the node with the index \p node_index (an action loaded from a file, which
	 * stores node indices). Not available for node types that cannot be built from their index.
	 */
	const Action<N>& create_at_index(Action_type type, unsigned node_index, unsigned id) {
		if constexpr(std::constructible_from<N, unsigned>) {
			return create(type, N(node_index), id);
		}
		else {
			throw std::runtime_error(
				"Wait and reroute actions cannot be loaded for this node type: its nodes are not defined by an index");
		}
	}

	[[nodiscard]] std::size_t size() const noexcept {
		return actions.size();
	}

private:
	// a deque keeps the addresses of its elements when it grows
	std::deque<Action<N>> actions;
	unsigned next_id;
};
