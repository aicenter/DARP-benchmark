
#include <cmath>
#include <algorithm>
#include <cstring>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <type_traits>
#include <stdexcept>
#include <functional>
#include <utility>
#include <rapidjson/istreamwrapper.h>
#include "inout.h"
#include "rapidjson/prettywriter.h"
#include "Vehicle.h"
#include "plan/VehiclePlan.h"
#include <spdlog/spdlog.h>



template <typename N, Benchmark_plan P>
Solution_iterator_wrapper<N> Solution_iterator_adapter<N, P>::get_copyable_wrapper() {
    return Solution_iterator_wrapper<N>(this);
}

template<typename N>
rapidjson::StringBuffer  Solution_interface<N>::JSON_serialize(unsigned short resolution) const {
    rapidjson::StringBuffer s;
    rapidjson::PrettyWriter writer(s);
	writer.StartObject();
	writer.Key("feasible");
	writer.Bool(feasible);
	if(feasible){
		writer.Key("cost");
		writer.Double(cost);
		write_cost_components(writer, cost_components);
		writer.Key("cost_minutes");
		writer.Uint64(static_cast<unsigned long>(std::llround(cost / resolution)));
		this->JSON_serialize_extra_fields(writer);
		writer.Key("total_passenger_delay");
		writer.Uint64(this->get_total_passenger_delay());
		writer.Key("total_passenger_ride_time");
		writer.Uint64(this->get_total_ride_time());
		writer.Key("total_driving_time");
		writer.Uint64(this->get_total_driving_time());
		writer.Key("total_service_time");
		writer.Uint64(this->get_total_service_time());
		writer.Key("total_waiting_time");
		writer.Uint64(this->get_total_waiting_time());
		writer.Key("plan_count");
		writer.Uint64(this->get_plan_count());
		writer.Key("plans");
		writer.StartArray();
		auto f = std::bind(&Benchmark_vehicle_plan::JSON_serialize, std::placeholders::_1, std::ref(writer));
		std::for_each(this->begin()->get_copyable_wrapper(), this->end()->get_copyable_wrapper(), f);
		writer.EndArray();
		writer.Key("dropped_requests");
		writer.StartArray();
		for (const Request<N>* request : dropped_requests) {
			request->JSON_serialize(writer);
		}
		writer.EndArray();
	}
    writer.EndObject();

    return s;
}

template<typename N>
void Solution_interface<N>::HDF_serialize(const std::filesystem::path& path, unsigned short resolution) const {
	Solution_tables tables;
	tables.feasible = feasible;
	if(feasible) {
		tables.cost = cost;
		tables.cost_components = cost_components;
		tables.cost_minutes = static_cast<std::uint64_t>(std::llround(cost / resolution));
		tables.total_passenger_delay = this->get_total_passenger_delay();
		tables.total_passenger_ride_time = this->get_total_ride_time();
		tables.total_driving_time = this->get_total_driving_time();
		tables.total_service_time = this->get_total_service_time();
		tables.total_waiting_time = this->get_total_waiting_time();
		tables.plan_count = this->get_plan_count();
		auto f = std::bind(
			&Benchmark_vehicle_plan::append_hdf_rows, std::placeholders::_1, std::ref(tables.plan_set));
		std::for_each(this->begin()->get_copyable_wrapper(), this->end()->get_copyable_wrapper(), f);
		this->HDF_serialize_extra_fields(tables);
		for (const Request<N>* request : dropped_requests) {
			const Service_action<N>& pickup = request->get_pickup();
			const Service_action<N>& drop_off = request->get_dropoff();
			tables.dropped_requests.push_back(Dropped_request_row{
				static_cast<std::uint32_t>(request->get_index()),
				request->get_min_travel_time(),
				pickup.get_action_id(),
				hdf_node_index(pickup.get_node()),
				pickup.get_min_time(),
				pickup.get_max_time(),
				pickup.get_service_duration(),
				drop_off.get_action_id(),
				hdf_node_index(drop_off.get_node()),
				drop_off.get_min_time(),
				drop_off.get_max_time(),
				drop_off.get_service_duration()
			});
		}
	}
	write_solution_hdf(path, tables);
}

template <typename N>
std::string Solution_interface<N>::export_simple_csv() const {
	std::ostringstream csv;
	csv << "plan,request,pickup_time,dropoff_time\n";
	if (!feasible) {
		return csv.str();
	}
	int plan_index = 0;
	auto it = this->begin();
	auto it_end = this->end();
	auto it_wrap = it->get_copyable_wrapper();
	auto it_end_wrap = it_end->get_copyable_wrapper();
	while (it_wrap != it_end_wrap) {
		const Benchmark_vehicle_plan& plan_ref = *it_wrap;
		plan_ref.append_simple_csv_rows(plan_index, csv);
		++it_wrap;
		++plan_index;
	}
	return csv.str();
}

template <typename N>
void Solution_interface<N>::JSON_serialize_extra_fields(
	[[maybe_unused]] rapidjson::PrettyWriter<rapidjson::StringBuffer>& writer
) const {
}

template <typename N>
void Solution_interface<N>::HDF_serialize_extra_fields([[maybe_unused]] Solution_tables& tables) const {
}

template <typename N>
Solution_interface<N>::Solution_interface(
	const cost_type cost,
	std::vector<const Request<N>*>&& dropped_requests,
	bool feasible
):
	cost(cost),
	dropped_requests(dropped_requests),
	feasible(feasible)
{
	assert(check());
}


template<typename N>
unsigned int Solution_interface<N>::get_dropped_request_count() const {
    return static_cast<unsigned>(this->dropped_requests.size());
}


template<typename N, Benchmark_plan P>
Solution<N,P>::Solution(
    std::vector<P>&& vehicle_plans, 
    cost_type cost, 
    std::vector<const Request<N>*>&& dropped_requests
):
	Solution_interface<N>(cost, std::move(dropped_requests), true),
    plans{std::move(vehicle_plans)}
{
	assert(check());	
}

template<typename N, Benchmark_plan P>
Solution<N,P>::Solution(
    std::vector<P>&& vehicle_plans,
    cost_type cost,
    std::vector<const Request<N>*>&& dropped_requests,
    bool is_feasible
):
	Solution_interface<N>(cost, std::move(dropped_requests), is_feasible),
	plans{std::move(vehicle_plans)}
{
	assert(check());
}

template<typename N, Benchmark_plan P>
Solution<N,P>::Solution(
	std::vector<P>&& vehicle_plans,
	cost_type cost,
	std::vector<const Request<N>*>&& dropped_requests,
	std::optional<Virtual_vehicle>&& virtual_vehicle_backing_par,
	std::optional<std::vector<Vehicle<N>>>&& fleet_sizing_vehicle_backing_par,
	std::shared_ptr<Movement_actions<N>> movement_actions_par
):
	Solution_interface<N>(cost, std::move(dropped_requests), true),
	problem{fleet_sizing_vehicle_backing_par.has_value() ? problem_type::fleet_sizing : problem_type::darp},
	fleet_sizing_vehicle_backing{std::move(fleet_sizing_vehicle_backing_par)},
	virtual_vehicle_backing{std::move(virtual_vehicle_backing_par)},
	movement_actions{std::move(movement_actions_par)},
	plans{std::move(vehicle_plans)}
{
	for (P& plan : plans) {
		if (dynamic_cast<const Virtual_vehicle*>(&plan.get_vehicle()) != nullptr) {
			if (!virtual_vehicle_backing.has_value()) {
				throw std::runtime_error("Solution: virtual plan without virtual_vehicle_backing");
			}
			if constexpr (requires {
				std::declval<P&>().set_vehicle(
					std::cref(static_cast<const Vehicle_base&>(std::declval<const Virtual_vehicle&>())));
			}) {
				plan.set_vehicle(std::cref(static_cast<const Vehicle_base&>(*virtual_vehicle_backing)));
			} else {
				throw std::runtime_error(
					"Solution: virtual vehicle in plan is incompatible with this plan type");
			}
		}
		const auto* vn = dynamic_cast<const Vehicle<N>*>(&plan.get_vehicle());
		if (vn != nullptr && fleet_sizing_vehicle_backing.has_value()) {
			const auto it = std::find_if(fleet_sizing_vehicle_backing->begin(), fleet_sizing_vehicle_backing->end(),
				[&](const Vehicle<N>& v) { return v.get_index() == vn->get_index(); });
			if (it != fleet_sizing_vehicle_backing->end()) {
				if constexpr (requires {
					std::declval<P&>().set_vehicle(std::cref(std::declval<const Vehicle<N>&>()));
				}) {
					plan.set_vehicle(std::cref(*it));
				} else if constexpr (requires {
					std::declval<P&>().set_vehicle(
						std::cref(static_cast<const Vehicle_base&>(std::declval<const Vehicle<N>&>())));
				}) {
					plan.set_vehicle(std::cref(static_cast<const Vehicle_base&>(*it)));
				}
			}
		}
	}
	assert(check());
}

template<typename N, Benchmark_plan P>
Solution<N,P>::Solution(
	std::vector<P>&& vehicle_plans,
	cost_type cost,
	std::vector<const Request<N>*>&& dropped_requests,
	std::optional<Virtual_vehicle>&& virtual_vehicle_backing_par
):
	Solution(
		std::move(vehicle_plans),
		cost,
		std::move(dropped_requests),
		std::move(virtual_vehicle_backing_par),
		std::nullopt)
{
}

template<typename N, Benchmark_plan P>
Solution<N,P>::Solution(const Solution<N,P>& other):
	Solution_interface<N>(other),
	problem(other.problem),
	fleet_sizing_vehicle_backing(other.fleet_sizing_vehicle_backing),
	virtual_vehicle_backing(other.virtual_vehicle_backing),
	movement_actions(other.movement_actions),
	plans()
{
	plans.reserve(other.plans.size());
	for (const P& p : other.plans) {
		P plan_copy = p;
		if (dynamic_cast<const Virtual_vehicle*>(&p.get_vehicle()) != nullptr) {
			if (!virtual_vehicle_backing.has_value()) {
				throw std::runtime_error("Solution copy: virtual plan without virtual_vehicle_backing");
			}
			const Virtual_vehicle& vv = *virtual_vehicle_backing;
			if constexpr (requires {
				std::declval<P&>().set_vehicle(
					std::cref(static_cast<const Vehicle_base&>(std::declval<const Virtual_vehicle&>())));
			}) {
				plan_copy.set_vehicle(std::cref(static_cast<const Vehicle_base&>(vv)));
			} else {
				throw std::runtime_error(
					"Solution copy: virtual vehicle in plan is incompatible with this plan type (use Vehicle_base plans for fleet-sizing JSON)"
				);
			}
		} else {
			const auto* vn = dynamic_cast<const Vehicle<N>*>(&p.get_vehicle());
			if (vn != nullptr && other.fleet_sizing_vehicle_backing.has_value()) {
				for (size_t i = 0; i < other.fleet_sizing_vehicle_backing->size(); ++i) {
					if (vn == &(*other.fleet_sizing_vehicle_backing)[i]) {
						if constexpr (requires {
							std::declval<P&>().set_vehicle(std::cref(std::declval<const Vehicle<N>&>()));
						}) {
							plan_copy.set_vehicle(std::cref((*fleet_sizing_vehicle_backing)[i]));
						} else if constexpr (requires {
							std::declval<P&>().set_vehicle(
								std::cref(static_cast<const Vehicle_base&>(std::declval<const Vehicle<N>&>())));
						}) {
							plan_copy.set_vehicle(
								std::cref(static_cast<const Vehicle_base&>((*fleet_sizing_vehicle_backing)[i])));
						} else {
							throw std::runtime_error(
								"Solution copy: fleet-sized materialized vehicle requires Vehicle_base plans");
						}
						break;
					}
				}
			}
		}
		plans.push_back(std::move(plan_copy));
	}
	assert(check());
}

template<typename N, Benchmark_plan P>
Solution<N,P>& Solution<N,P>::operator=(const Solution<N,P>& other) {
	if (this == &other) {
		return *this;
	}
	Solution<N,P> tmp(other);
	*this = std::move(tmp);
	return *this;
}

template<typename N, Benchmark_plan P>
Solution<N,P>::Solution(
    const DARP_instance<N>& instance, 
    std::vector<P>&& vehicle_plans
):
	Solution_interface<N>(0, std::vector<const Request<N>*>{}, true),
	problem{instance.get_problem()},
    plans{std::move(vehicle_plans)}
{

    std::unordered_set<const Request<N>*> served_requests;

	evaluate_costs(instance);

    for(const P& plan : plans) {
        for (const ActionData<N>& action_data : plan) {
    		if(is_service_action(action_data.get_action_type())){
	            const Request<N>& request = dynamic_cast<const Service_action<N>&>(action_data.get_action()).get_request();
    			if(!served_requests.contains(&request)) {
	                served_requests.insert(&request);
    			}
            }
    	}
    }

    for (const Request<N>& request : instance.get_requests()) {
        if (!served_requests.contains(&request)) {
            this->dropped_requests.push_back(&request);
        }
    }

    assert(check());
}

template<typename N, Benchmark_plan P>
Solution<N,P>::Solution(
	const DARP_instance<N>& instance,
	std::vector<P>&& vehicle_plans,
	std::unique_ptr<std::vector<Vehicle<N>>>&& fleet_sizing_vehicle_backing_par
):
	Solution_interface<N>(0, std::vector<const Request<N>*>{}, true),
	problem{instance.get_problem()},
	plans{std::move(vehicle_plans)}
{
	if (fleet_sizing_vehicle_backing_par != nullptr) {
		fleet_sizing_vehicle_backing.emplace(std::move(*fleet_sizing_vehicle_backing_par));
	}
	if (fleet_sizing_vehicle_backing.has_value()) {
		for (P& plan : plans) {
			const auto* vn = dynamic_cast<const Vehicle<N>*>(&plan.get_vehicle());
			if (vn == nullptr) {
				continue;
			}
			const auto it = std::find_if(fleet_sizing_vehicle_backing->begin(), fleet_sizing_vehicle_backing->end(),
				[&](const Vehicle<N>& v) { return v.get_index() == vn->get_index(); });
			if (it == fleet_sizing_vehicle_backing->end()) {
				continue;
			}
			if constexpr (requires {
				std::declval<P&>().set_vehicle(std::cref(std::declval<const Vehicle<N>&>()));
			}) {
				plan.set_vehicle(std::cref(*it));
			} else if constexpr (requires {
				std::declval<P&>().set_vehicle(
					std::cref(static_cast<const Vehicle_base&>(std::declval<const Vehicle<N>&>())));
			}) {
				plan.set_vehicle(std::cref(static_cast<const Vehicle_base&>(*it)));
			}
		}
	}

	std::unordered_set<const Request<N>*> served_requests;
	evaluate_costs(instance);
	for(const P& plan : plans) {
		for (const ActionData<N>& action_data : plan) {
			if(is_service_action(action_data.get_action_type())){
				const Request<N>& request = dynamic_cast<const Service_action<N>&>(action_data.get_action()).get_request();
				if(!served_requests.contains(&request)) {
					served_requests.insert(&request);
				}
			}
		}
	}
	for (const Request<N>& request : instance.get_requests()) {
		if (!served_requests.contains(&request)) {
			this->dropped_requests.push_back(&request);
		}
	}

	assert(check());
}

template <typename N>
bool Solution_interface<N>::check() {
	// duplicity check
	std::unordered_set<request_index_type> dropped_requests_check;
	for(auto req: dropped_requests) {
		assert(!dropped_requests_check.contains(req->get_index()));
		dropped_requests_check.insert(req->get_index());
	}

	return true;
}

template<typename N, Benchmark_plan P>
const std::vector<P>& Solution<N,P>::get_plans() const {
    return plans;
}

template<typename N, Benchmark_plan P>
void Solution<N,P>::evaluate_costs(const DARP_instance<N>& instance) {
	const DARP_instance_configuration& configuration = *instance.get_darp_instance_configuration();
	const Cost_evaluator evaluator = Cost_evaluator::from_configuration(configuration);
	this->cost = 0;
	this->cost_components.clear();
	for(P& plan: plans) {
		const Cost_breakdown breakdown
			= evaluator.template evaluate<N>(plan, *instance.get_travelcost_provider(), configuration);
		plan.set_cost(breakdown.total);
		Cost_components components = breakdown.components(configuration.get_cost_weights());
		// the components are listed in the same order for every plan
		if(this->cost_components.empty()) {
			this->cost_components = components;
		}
		else {
			for(size_t i = 0; i < components.size(); ++i) {
				this->cost_components[i].second += components[i].second;
			}
		}
		plan.set_cost_components(std::move(components));
		this->cost += plan.get_cost();
	}
}

template<typename N, Benchmark_plan P>
cost_type Solution<N,P>::get_cost() const {
    return this->cost;
}

template<typename N, Benchmark_plan P>
unsigned long Solution<N,P>::get_total_passenger_delay() const {
	unsigned long total = 0;
	for (const P& plan : plans) {
		total += plan.get_passenger_delay();
	}
	return total;
}

template<typename N, Benchmark_plan P>
unsigned long Solution<N,P>::get_total_ride_time() const {
	unsigned long total = 0;
	for (const P& plan : plans) {
		total += plan.get_ride_time();
	}
	return total;
}

template<typename N, Benchmark_plan P>
unsigned long Solution<N,P>::get_total_driving_time() const {
	unsigned long total = 0;
	for (const P& plan : plans) {
		total += plan.get_driving_time();
	}
	return total;
}

template<typename N, Benchmark_plan P>
unsigned long Solution<N,P>::get_total_service_time() const {
	unsigned long total = 0;
	for (const P& plan : plans) {
		total += plan.get_service_time();
	}
	return total;
}

template<typename N, Benchmark_plan P>
unsigned long Solution<N,P>::get_total_waiting_time() const {
	unsigned long total = 0;
	for (const P& plan : plans) {
		total += plan.get_waiting_time();
	}
	return total;
}

template<typename N, Benchmark_plan P>
unsigned long Solution<N,P>::get_plan_count() const {
	return static_cast<unsigned long>(plans.size());
}

template<typename N, Benchmark_plan P>
unsigned int Solution<N,P>::get_non_empty_plan_count() {

    if (non_empty_plan_count < 0) {
        for (P plan: plans) {
            if (plan.get_length() > 0) {
                non_empty_plan_count++;
            }
        }
    }

    return non_empty_plan_count;
}

template<typename N, Benchmark_plan P>
const P& Solution<N,P>::operator[](int index) const{
    return plans[index];
}

template<typename N, Benchmark_plan P>
bool Solution<N, P>::is_fleet_sizing_vehicle_backing_engaged() const noexcept {
	return fleet_sizing_vehicle_backing.has_value();
}

template<typename N, Benchmark_plan P>
void Solution<N, P>::JSON_serialize_extra_fields(
	rapidjson::PrettyWriter<rapidjson::StringBuffer>& writer
) const {
	const bool fleet_sizing =
		(problem.has_value() && *problem == problem_type::fleet_sizing)
		|| fleet_sizing_vehicle_backing.has_value();
	const Virtual_vehicle* virtual_vehicle = nullptr;
	std::vector<const Vehicle<N>*> concrete_vehicles;
	for (const P& plan : plans) {
		if (const auto* vv = dynamic_cast<const Virtual_vehicle*>(&plan.get_vehicle())) {
			virtual_vehicle = vv;
			continue;
		}
		if (const auto* vn = dynamic_cast<const Vehicle<N>*>(&plan.get_vehicle())) {
			const auto it = std::find_if(concrete_vehicles.begin(), concrete_vehicles.end(),
				[&](const Vehicle<N>* existing) { return existing->get_index() == vn->get_index(); });
			if (it == concrete_vehicles.end()) {
				concrete_vehicles.push_back(vn);
			}
		}
	}

	if (fleet_sizing || virtual_vehicle != nullptr) {
		writer.Key("problem");
		writer.String("fleet-sizing");
		writer.Key("vehicles");
		writer.StartArray();
		if (fleet_sizing_vehicle_backing.has_value()) {
			for (const Vehicle<N>& vehicle : *fleet_sizing_vehicle_backing) {
				vehicle.JSON_serialize(writer);
			}
		} else {
			for (const Vehicle<N>* vehicle : concrete_vehicles) {
				vehicle->JSON_serialize(writer);
			}
		}
		writer.EndArray();
	}

	if (virtual_vehicle != nullptr) {
		writer.Key("virtual_vehicle");
		virtual_vehicle->JSON_serialize(writer);
	}
}

template<typename N, Benchmark_plan P>
void Solution<N, P>::HDF_serialize_extra_fields(Solution_tables& tables) const {
	// the same rules as in JSON_serialize_extra_fields
	tables.fleet_sizing =
		(problem.has_value() && *problem == problem_type::fleet_sizing)
		|| fleet_sizing_vehicle_backing.has_value()
		|| tables.plan_set.virtual_vehicle.has_value();
	if (fleet_sizing_vehicle_backing.has_value()) {
		std::vector<Vehicle_row> vehicle_rows;
		vehicle_rows.reserve(fleet_sizing_vehicle_backing->size());
		for (const Vehicle<N>& vehicle : *fleet_sizing_vehicle_backing) {
			vehicle_rows.push_back(hdf_vehicle_row(vehicle));
		}
		tables.plan_set.set_vehicles(std::move(vehicle_rows));
	}
}

template <typename N, Benchmark_plan P>
bool Solution<N, P>::check() {
    Solution_interface<N>::check();


	std::unordered_set<request_index_type> served_requests;
    cost_type cost_sum = 0;
	for(const auto& plan: plans) {
        // check for request in multiple plans
		for(const auto& action: plan) {
			if(action.get_action_type() == Action_type::dropoff) {
				request_index_type request_index = action.get_request_index();
				assert(!served_requests.contains(request_index));
				served_requests.insert(request_index);
			}
		}

        cost_sum += plan.get_cost();
	}

    // check that the solution cost matches the sum of the plan costs
    assert(costs_equal(cost_sum, this->cost));

	return true;
}

template <typename N, Benchmark_plan P>
std::unique_ptr<Solution_iterator_interface<N>> Solution<N, P>::begin() const {
    return std::unique_ptr<Solution_iterator_interface<N>>(
        new Solution_iterator_adapter<N,P>(plans.begin()));
}

template <typename N, Benchmark_plan P>
std::unique_ptr<Solution_iterator_interface<N>> Solution<N, P>::end() const {
    return std::unique_ptr<Solution_iterator_interface<N>>(
        new Solution_iterator_adapter<N,P>(plans.end()));
}

template <typename N, Benchmark_plan P>
Solution<N, P> deserialize_json(std::filesystem::path path, const DARP_instance<N>& darp_instance) {
	spdlog::info("Loading computed VGA plans from: {}", path.string());

	auto ifs = get_file_stream(path.string());
	rapidjson::IStreamWrapper isw(ifs);
	rapidjson::Document d;
	d.ParseStream(isw);

	std::unordered_map<unsigned, const Request<N>&> requests_mapped_by_id;
	for (const auto& request : darp_instance.get_requests()) {
		requests_mapped_by_id.emplace(request.get_index(), request);
	}

	std::optional<Virtual_vehicle> shared_virtual_vehicle;
	if (d.HasMember("virtual_vehicle") && !d["virtual_vehicle"].IsNull()) {
		shared_virtual_vehicle.emplace(Virtual_vehicle::JSON_deserialize(d["virtual_vehicle"]));
	}

	std::optional<std::vector<Vehicle<N>>> fleet_sizing_backing;
	if (darp_instance.get_problem() == problem_type::fleet_sizing
		|| (d.HasMember("problem") && std::strcmp(d["problem"].GetString(), "fleet-sizing") == 0)) {
		if (!d.HasMember("vehicles") || !d["vehicles"].IsArray()) {
			throw std::runtime_error("deserialize_json: fleet-sizing solution JSON requires top-level vehicles array");
		}
		fleet_sizing_backing.emplace(deserialize_vehicle_list_from_json_array<N>(
			d["vehicles"],
			darp_instance.get_darp_instance_configuration()->get_start_time()));
	}

	std::vector<P> plans;
	const auto& plans_json = d["plans"];
	if (!plans_json.IsArray()) {
		throw std::runtime_error("deserialize_json: expected plans array");
	}
	const std::vector<Vehicle<N>>& vehicles_for_plan_references =
		fleet_sizing_backing.has_value() ? *fleet_sizing_backing : darp_instance.get_vehicles();
	auto movement_actions = std::make_shared<Movement_actions<N>>(darp_instance);
	deserialize_vehicle_plans_from_json_array<N, P>(
		plans_json,
		darp_instance,
		vehicles_for_plan_references,
		shared_virtual_vehicle.has_value() ? &*shared_virtual_vehicle : nullptr,
		plans,
		movement_actions.get());

	std::vector<const Request<N>*> dropped_requests;
	for (const auto& request_data : d["dropped_requests"].GetArray()) {
		dropped_requests.emplace_back(&requests_mapped_by_id.at(request_data["index"].GetUint()));
	}
	return Solution<N, P>{
		std::move(plans),
		d["cost"].GetDouble(),
		std::move(dropped_requests),
		std::move(shared_virtual_vehicle),
		std::move(fleet_sizing_backing),
		std::move(movement_actions)
	};
}

template <typename N, Benchmark_plan P>
Solution<N, P> deserialize_hdf(const std::filesystem::path& path, const DARP_instance<N>& darp_instance) {
	spdlog::info("Loading solution from: {}", path.string());

	const Solution_tables tables = read_solution_hdf(path);
	if (!tables.feasible) {
		return Solution<N, P>{};
	}

	std::optional<Virtual_vehicle> shared_virtual_vehicle;
	if (tables.plan_set.virtual_vehicle.has_value()) {
		const Virtual_vehicle_row& row = *tables.plan_set.virtual_vehicle;
		shared_virtual_vehicle.emplace(
			static_cast<unsigned short>(row.capacity), row.time_to_start, row.vehicle_count);
	}

	std::optional<std::vector<Vehicle<N>>> fleet_sizing_backing;
	if (darp_instance.get_problem() == problem_type::fleet_sizing || tables.fleet_sizing) {
		if constexpr (!std::is_constructible_v<N, unsigned>) {
			throw std::runtime_error(
				"deserialize_hdf: fleet-sized vehicle materialization is not supported for this node type");
		} else {
			const time_type operation_start = darp_instance.get_darp_instance_configuration()->get_start_time();
			fleet_sizing_backing.emplace();
			fleet_sizing_backing->reserve(tables.plan_set.vehicles.size());
			for (const Vehicle_row& row : tables.plan_set.vehicles) {
				if (row.initial_location < 0) {
					throw std::runtime_error("deserialize_hdf: a fleet-sizing vehicle requires initial_location");
				}
				fleet_sizing_backing->emplace_back(
					row.index,
					std::make_shared<N>(static_cast<unsigned>(row.initial_location)),
					static_cast<unsigned short>(row.capacity),
					operation_start);
			}
		}
	}

	const std::vector<Vehicle<N>>& vehicles_for_plan_references =
		fleet_sizing_backing.has_value() ? *fleet_sizing_backing : darp_instance.get_vehicles();
	auto movement_actions = std::make_shared<Movement_actions<N>>(darp_instance);
	std::vector<P> plans = plans_from_hdf_tables<N, P>(
		tables.plan_set,
		darp_instance,
		vehicles_for_plan_references,
		shared_virtual_vehicle.has_value() ? &*shared_virtual_vehicle : nullptr,
		movement_actions.get());

	std::unordered_map<unsigned, const Request<N>&> requests_mapped_by_id;
	for (const auto& request : darp_instance.get_requests()) {
		requests_mapped_by_id.emplace(request.get_index(), request);
	}
	std::vector<const Request<N>*> dropped_requests;
	for (const Dropped_request_row& row : tables.dropped_requests) {
		dropped_requests.emplace_back(&requests_mapped_by_id.at(row.index));
	}
	return Solution<N, P>{
		std::move(plans),
		tables.cost,
		std::move(dropped_requests),
		std::move(shared_virtual_vehicle),
		std::move(fleet_sizing_backing),
		std::move(movement_actions)
	};
}

template <typename N, Benchmark_plan P>
Solution<N, P> load_solution(const std::filesystem::path& path, const DARP_instance<N>& darp_instance) {
	if (is_hdf_path(path)) {
		return deserialize_hdf<N, P>(path, darp_instance);
	}
	return deserialize_json<N, P>(path, darp_instance);
}

template <typename N, Benchmark_plan P>
const Benchmark_vehicle_plan& Solution_iterator_adapter<N, P>::dereference() const {
	return *this->base_reference();
}
