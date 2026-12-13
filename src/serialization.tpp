//
// Created by david on 2023-10-17.
//

#pragma once

#include <concepts>
#include <stdexcept>

template<typename N>
void serialize_node(rapidjson::PrettyWriter<rapidjson::StringBuffer>& writer, const N& node) {
	node.JSON_serialize(writer);
}

template<typename N>
unsigned hdf_node_index(const N& node) {
	if constexpr (std::unsigned_integral<N>) {
		return node;
	}
	else if constexpr (requires { node.get_index(); }) {
		return node.get_index();
	}
	else {
		throw std::runtime_error(
			"The HDF output format stores node indices, but the nodes of this instance have none; use the JSON format");
	}
}
