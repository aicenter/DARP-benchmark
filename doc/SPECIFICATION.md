<!--
MIT License

Copyright (c) 2026 Czech Technical University in Prague

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.-->
# Instances
In the context of DARP benchmark we call the input unrelated to the specific solution method as *DARP instance* or just *instance*. The instance parameter is formalized in many scientific articles, in context of this manual, we use the formalization used in TODO, which is specified below. 

In addition to the theoretical formalization, there are real data used for the simulation which need to be described. Currently, there are two formats supporded:
- the classic format from Cordeau and Laporte
- the new format specifically designed for the DARP benchmark


## Instance configuration according to formalization
Each DARP instance have the following parameters:
- **max route duration** defining the max length \[s\] for any vehicle plan (plan departure time minus plan arrival time). The default value is 0 (unlimited)
- **max ride time** defining the max length \[s\] a travel request can be serviced (request drop off time minus rquest pickup time). The default value is 0 (unlimited)
- **return to depot** which indicates whether each vehicle has to return to its initial position after serving all requests in the plan. The default value is false.
- **use virtual vehicles** indicates whether the instance uses virtual vehicles, which can arrive at any position in an equal, constant time, or real vehicles. The default value is false.
- **start time** The start time \[s\] of the instance. At this time, the vehicles can depart from theirs initial positions. The default value is 0.



## Classic format
The classicla format uses just a single instance file containing all necessary data. The instance works on Euclidean space, and the travel cost between any two points is the Euclidean distance between them. The specification of the instance file is described in [a google doc](https://docs.google.com/document/d/1twvfUdKq4savEWePCOM8vlHdmIRG_4APw-jSgLTdNio/edit#heading=h.suydp11kwfz3).


## DARP Benchmark format
Each DARP instance consists of the following files:
- **Instance configuration** (`config.yaml`) that defines the parameters of the instance
- **demand data** (`trips.di`) consisting of an entry for each travel request
Optionaly, the instance can also contain:
- **vehicle data** (`vehicles.csv`) defining the individual configuration for each vehicle.
- **Travel times** (`dm.h5`): distance matrix that determines the travel times between each pair of road graph nodes.

There are usually many other files generated during the process, but there are not needed by the DARP benchmark. 

Because the distance matrix file is very large, it is not generated for each instance, but it is shared between instances in the same area. All other map files are also shared between instances in the same area. The resulting structure is following:

**Area Folder**: 

- `experiments`: Folder for the experiments. The hierarchy can be arbitrary.
- `map`
    - `nodes.csv`: map nodes, used for trip generation and dm generation
    - `edges.csv`
    - `shapefiles`
        - `edges.shp`
        - `nodes.shp`
    - `map.xeng`
- `dm.h5`

**Experiment Folder:**
- `trips.di` demand instance file
- `vehicles.csv` vehicle configuration file
- `config.yaml` instance configuration file


### Instance configuration file
Each instance is determined by a configuration file in the YAML format. This file has two purposes
- it is used to configure the generation of the instance
- it is used to configure the DARP-benchmark program when the optimization is run

The parameters in the file can be used to configure either the generation of the instance or the optimization or even both.

The structure is following:
- `area_dir`: directory for the map files. It can be shared between multiple instances in the same area. If the path is relative, the instance is portable. Example: `../../../`
- `area_id`: id of the area used for instance both map and demand will be filtered by this area
- `demand`: object for the demand configuration
    - `dataset`: array of the demand dataset IDs (table `dataset in the database). Example:
        ```YAML
        - 2
        - 3
        - 4
        - 5
        ```
    - `filepath`: The pth to the instance file containing the trips. If the path is relative, the instance is portable. Example: `./trips.di`
    - `min_time`: The minimum datetime for demand origin. Example: `'2022-03-11 18:00:00'`
    - `max_time`: The maximum datetime for demand origin. Example: `'2022-03-11 18:05:00'`
    - `mode`: `load` for using the real demand from the database, otherwise, the demand will be generated. Currently, only the `load` mode is supported
    - `positions_set`: the id of the demand positions set (table `demand_positions_sets` in the database). Example: `1`
- `map`: the objecct for the map configuration
    - `SRID`: The SRID of the map projection. Example: `4326`
    - `SRID_plane`: The SRID of the map planar projection. Example: `32618`
- `cost`: weights of the generalized cost model, see [Cost model](#cost-model) below
- `dist_filepath`: the [distance matrix file](#distance-matrix-file-of-lengths) of the vehicle travel distances, required by a non-zero `cost.distance_weight`. A relative path is relative to the instance directory.
- `demand.relative_delay_cost`: legacy default of `cost.passenger_delay_weight`
- `max_delay`: the maximum extra time a request spends over the direct transportation from origin to destination, in seconds, including the waiting times. Either `mode: absolute` with `seconds`, or `mode: relative` with `relative` (a proportion of the minimal travel time). `max_prolongation` (plain seconds) and `max_travel_time_delay` are deprecated aliases. Example: `300`
- `max_pickup_delay`: the maximum waiting time of a request for its pickup [s]: the pickup window is `[time, time + max_pickup_delay]`, while the drop-off window stays `[time + min travel time, time + min travel time + max delay]` (a late pickup eats into the delay budget). Without it, the pickup window is as long as the drop-off window. The CSV requests file can override it per request in the column `max_pickup_delay`: an empty cell inherits the instance value, a number is the delay in seconds, `-1` or `off` disables the separate pickup delay for the request. Solvers must support it explicitly (`supports_max_pickup_delay()`); the benchmark refuses the other solvers for an instance that sets it (in the configuration or for a request). Supported by `ih`, `min_revenue_ih` and the VGA family of [darp_solvers](https://github.com/aicenter/darp_solvers), not by `halns`.
- `online_mode`: the online (dynamic) mode, see [Online mode](#online-mode) below. Keys: `on` (default `false`), `batch_period` (seconds, required when on), `allow_delay_promised_pickup` (default `false`). Solvers must support the online mode explicitly (`supports_online_mode()`); the benchmark refuses the other solvers for an online instance.
- `problem`: `DARP` (default) or `fleet-sizing` (vehicles are not loaded, the solver creates them; IH and `min_revenue_ih` create a vehicle at the pickup of the first request of its plan, at the vehicle operation start, with the capacity `vehicles.capacity`)
- `request_revenue`: the revenue of a served request, in the unit of the cost (default 0)
- `min_plan_revenue`: the minimum revenue of a non-empty plan, i.e., of the requests it serves (default 0 = no minimum). Solvers must support it explicitly (`supports_min_plan_revenue()`); the benchmark refuses the other solvers for an instance with a minimum. Only `min_revenue_ih` supports it.
- `vehicles.capital_cost`: legacy default of `cost.vehicle_capital_cost`
- `max_ride_time`: the max ride time [s] of a request, 0 (default) = unlimited
- `max_route_duration`: the max duration [s] of a vehicle plan, 0 (default) = unlimited
- `return_to_depot`: whether the vehicles return to their initial positions at the end of their plans (default `false`)
- `save_shp`: if `true` then the shapefile will be saved for map, demand, and vehicles
- `service_time`: the service time [s] of every pickup and drop-off whose request sets none (default 0). The CSV requests file can set it per request: the optional columns `pickup_service_time` and `dropoff_service_time`, otherwise `service_time` for both stops; an empty cell falls back to the next level.
- `vehicles`: configuration object for vehicles
    - `capacity`: the capacity of the vehicles created by the solver in the `fleet-sizing` problem. Example: `70`
    - `start_time`: Each vehicle will be available since this datetime. Example: `'2022-03-11 17:45:00'`
    - `vehicle_capacity`: The capacity of the vehicle. Example: `4`
    `vehicle_to_request_ratio`: The ration between vehicles and requests. Example: `0.5` (meaning 1 vehicle per 2 requests).


### Cost model
The solution cost is the weighted sum of the cost components of its plans, with the weights taken from the `cost` section of the instance configuration (the format is defined by the [DARP instances project](https://github.com/aicenter/Ridesharing_DARP_instances), section "Generalized cost model"). The benchmark evaluates the cost of every plan of the final solution itself (`Cost_evaluator`, `src/cost/Cost_evaluator.h`), so the reported cost does not depend on the solver. The components evaluated by the benchmark are:

| Key | Quantity | Default | Legacy default |
|-----|----------|---------|----------------|
| `travel_time_weight` | vehicle travel time [s]: the legs between the vehicle start, the actions and, when the instance requires the return to the depot, the depot; a leg counts the matrix travel time between its nodes, so the time a vehicle stands (inside an action or at a `wait` action) is not travel time, and the detour of a re-routed vehicle counts through its `reroute` action | 1.0 | |
| `passenger_delay_weight` | passenger delay [s]: drop-off arrival minus the arrival of the direct ride started at the desired pickup time, summed over drop-offs | 0.0 | `demand.relative_delay_cost` |
| `vehicle_capital_cost` | constant charged to every non-empty plan | 0.0 | `vehicles.capital_cost` |
| `distance_weight` | vehicle travel distance [m]: the same legs as the travel time, each with the value of the `dist_filepath` matrix (detours of re-routed vehicles do not count) | 0.0 | |
| `plan_duration_weight` | plan duration [s]: from the plan departure to the end of the last action or, when the instance requires the return to the depot, the depot return; includes the waiting and the service; 0 for empty plans | 0.0 | |

Distance is a *leg cost component*: a component priced per leg by a model loaded at startup (`Leg_cost_component`, `src/cost/Leg_cost_component.h`). Such components are loaded only for a non-zero weight and only for instances with a distance matrix (not grid instances); they need the leg's nodes:

- The first leg of a virtual vehicle (fleet sizing, the VGA batches of VGA chaining) starts at the *virtual node*, as the vehicle has no position. The leg cost components count 0 on it, as in the solution checker of the DARP instances project.
- The first leg of a vehicle on its way (rolling horizon VGA) counts the components from the next node on its path only. The remainder of its current leg is the same for every candidate plan.

The other weights of the instance format (`ride_time_weight`, `earliness_weight`, `fixed_plan_cost`) are accepted only when zero, and `accounting` only as `per_traveller`; any other value makes the instance loading fail. Unknown keys in the `cost` section are an error.

The weighted cost is a floating-point number; the plan and solution `cost` fields of the solution file are numbers, `cost_minutes` stays an integer. Every plan and the solution also have the `cost_components` object: the weighted contribution of each component (`travel_time`, `passenger_delay`, `vehicle_capital`, `plan_duration` and the leg cost components such as `distance`), summing to `cost` (format: `cost_components.schema.json` of the DARP instances project). The VGA, rolling horizon VGA, VGA chaining and fleet-sizing chaining solvers optimize the weighted cost; the other methods optimize the travel time and only their reported cost is weighted (the benchmark logs a warning in that case). The four weighted-cost solvers price the cost per leg and drop-off and cannot price the plan duration: with a non-zero `plan_duration_weight`, running them is an error.

### Demand Instance File
Each line has the following structure:
```
<index> <time> <origin index> <destination index>
```
The time in milliseconds from midnight.

### Vehicle File
The vehicle file is a CSV file with the following structure:
```
<start index> <capactity>
```

### Distance Matrix File
The distance matrix file is a HDF5 file containing the travel times in seconds stored in the 16bit integer format. 

### Distance Matrix File of Lengths
The file of `dist_filepath` has the format of the distance matrix file (HDF5 for the `.h5` extension, CSV otherwise) with the same nodes, containing integer metres in any unsigned integer format up to 32 bits. The values are the lengths of the fastest paths of the travel time matrix, generated by Road Graph Tool (`dm_generator.distance_matrix`) with the secondary distance matrix of `shortestPathsPreprocessor`.

#### Travel Time Computation
The travel time computation process has two steps:
- determine the speed on each edge
- compute the travel time on each edge and store it in the distance matrix

There are two variants of the speed computation:
- the speed is computed from the historical data (this is use in the experiments)
- Flat speed of 14 meters per second (about 50km/h).

### Online mode
In the online mode (`online_mode.on`), a request is known only from its time on (the `time` of the request is its announcement, the passenger wants to leave immediately). A solver re-plans in batches of `batch_period` seconds: the batch at time `T` plans all requests announced by `T` (not the ones announced in `(T, T + batch_period]`) from the states of the vehicles at `T`, and it may change only what happens after `T`: the actions already executed or departing by `T` are fixed. A vehicle that is idle at `T` may be sent anywhere; a vehicle driving to its next node continues there (the travel time matrix has no positions on the edges).

Once a batch assigns a pickup time to a request, that time is promised to the passenger: a later batch may serve the request earlier, but not later, unless `allow_delay_promised_pickup` is `true`, in which case any time within the request window stays allowed. The promise is kept in the latest time of the pickup action of the plans (`ActionData::get_max_time()`), so it also holds for post-processing of the plans, e.g. the chaining never delays a promised pickup.

The rolling-horizon solvers of [darp_solvers](https://github.com/aicenter/darp_solvers) support the online mode (`rolling_horizon_vga`, `rolling_horizon_vga_chaining`); their batch period is the `batch_period` of the instance. The solution checker checks only the request windows, not the promises.

## Overview Table
| Parameter | Descripton | Implementation prop. name | DARP Benchmark format | Classic format  | 
|-----------|------------|----------------|-----------------------|----------------|
| travel requests | The set of travel requests (origin, destination, min time) | `requests` |`trips.di` file, each row is a request | instance file, each row is a request |
| vehicles | The set of vehicles (start position, capacity) | `vehicles` | `vehicles.csv` file, each row is a vehicle | TODO |
| max delay | The maximum extra time a request spend over the direct transportation from origin to destination, in seconds. | `request.drop_off.max_time` | `max_delay` in `config.yaml` (`max_prolongation` deprecated) | each request has a specific max delay, it is defined in the request row in the instance file |
| max pickup delay | The maximum waiting time of a request for its pickup, in seconds; without it the pickup window is as long as the drop-off window. | `request.pickup.max_time` | `max_pickup_delay` in `config.yaml` or the request column | not present |
| online mode | Requests are known from their time on and planned in batches; a promised pickup is never delayed. | `darp_instance_configuration.online_mode` | `online_mode` in `config.yaml`, default off | not present |
| max ride time | The maximum ride time of a single request | `darp_insrtance_configuration.max_ride_time` | `max_ride_time` in `config.yaml`, default 0 (unconstrained) | TODO |
| max route time | The maximum route time of a single vehicle | `darp_insrtance_configuration.max_route_time` | `max_route_duration` in `config.yaml`, default 0 (unconstrained) | TODO |
| return to depot | Whether the vehicle has to return to depot | `darp_insrtance_configuration.return_to_depot` | `return_to_depot` in `config.yaml`, default `false` | not present, set to `true` |
| start time | The start time for vehicles. At this time, vehicles can start their trips. | `darp_insrtance_configuration.start_time` | `vehicles.start_time` in `config.yaml` | not present set to 0 |



# Experiments and Results
The result/experiment folder contains both the configuration of the experiment and the results. There should be the following files:
- `config.yaml`: the configuration of the experiment
- `*-solution.json`: the solution file; with `output_format: hdf`, the solution is written to `*-solution.h5` instead (see [Output format](#output-format))
- `*-performance.json`: the performance file

The properties in the configuration file are identical to the DARP benchmark program command line arguments (long form). 

## Output format
The solution of a large instance is hundreds of megabytes in JSON. With `output_format: hdf`, the solution is written to an HDF5 file (`*-solution.h5`) with the same fields in compressed tables, which is tens of times smaller and faster to read. The layout is defined by the [DARP instances project](https://github.com/aicenter/Ridesharing_DARP_instances), section "Solution file in the HDF format"; its solution checker and its Python loaders read both formats, and its script `convert_solution_format.py` converts between them. JSON stays the default.

Wherever the benchmark reads a solution or a list of plans (e.g. the initial solution of the worst removal method), the format is given by the file extension: `.h5`, `.hdf5` and `.hdf` mean HDF, anything else JSON (`load_solution` and `load_plans` in the code). The performance file and the simple CSV export are not affected.

The HDF format stores positions as node indices, so it is not available for instances whose nodes have no index (the Cordeau instances).

The HDF files have the format version 2 (the `format_version` attribute), which added the `wait` and `reroute` action types and the `total_service_time` and `total_waiting_time` attributes; files of the version 1 are still read.

## Plan actions and the time of a plan
Besides the pickups and the drop-offs, a plan can contain two types of actions without a request (see the solution format of the [DARP instances repository](https://github.com/aicenter/Ridesharing_DARP_instances)):

- `wait`: the vehicle stands at the node from the arrival to the departure,
- `reroute`: the vehicle passes the node where it leaves its previous route; the departure equals the arrival.

In an exported plan, the arrival at an action equals the departure from the previous action (the plan departure for the first one) plus the travel time between the nodes, so the route and the timing of the vehicle can be reconstructed from the plan. All other time lies between the arrival and the departure of an action. The duration of a plan therefore splits into three parts, which the solution reports as totals over the plans:

| Field | Meaning |
| --- | --- |
| `total_driving_time` | the plan duration without the time between the arrival and the departure of the actions |
| `total_service_time` | the service durations of the pickups and the drop-offs |
| `total_waiting_time` | the rest: the waiting inside the service actions (e.g., for the time window) and the `wait` actions |

A solver whose vehicles can stand between two actions does not record the waits itself: `close_gaps_with_waits` ([Plan_completion.h](../src/plan/Plan_completion.h)) adds them when the plan is exported, as the place of the wait follows from the schedule (the vehicle leaves an action at the latest time that still reaches the next one). Only the `reroute` actions have to be recorded by the solver. The wait and reroute actions belong to the solution, not to the instance ([Movement_actions.h](../src/plan/Movement_actions.h)); their ids continue after the ids of the service actions.

Note that as of now, the experiment configuration file is not used by the DARP benchmark program. Instead, the configuration is passed as command line arguments. If you want to use the experiment configuration file, you can use the python scripts in the `python/scripts` folder which parse the experiment configuration file and call the DARP benchmark program with the correct arguments.


# Program Arguments

| Parameter | Descripton | Exec. parameter | 
|-----------|------------|--------------------|
| instance path | path to the `config.yaml` file (DARP bench. instance) or  to the instance file (classic instance) |  `-i`, `--instance` | 
| output path | | `-o`, `--outdir` | 
| type | Type of the DARP instance (amodsim or cordeau) | `-t`, `--instype` |
| method | method for solving DARP | `-m`, `--method` |
| execution count | number of executions (for averaging) | `-c`, `tcount` |
| distance matrix path | full path to the distance matrix. Apllicable onlz to the ridesharing instances | `-d`, `--dm` |
| max number of threads | maximum number of threads to be used in paralel regions| `--tmax` |
| output format | format of the solution file and of the other large output files of the solvers: `json` (default) or `hdf`, see [Output format](#output-format) | `--output_format` |


## VGA parameters
| Parameter | Descripton | Exec. parameter |
|-----------|------------|--------------------|
| max group size | Max size of group in group generation part of the VGA method | `-g`, `--max-group` |



## VGA chaining parameters
| Parameter | Descripton | Exec. parameter |
|-----------|------------|--------------------|
| batch length | Batch length in seconds | `-b`, `--batchl` |
| time to start | Travel time estimate [s] from the (unknown) position of a vehicle to the first action of a batch plan. It is the time to start of the virtual vehicle the batch plans are computed for, so every batch plan pays it as its first leg. | `--tts` | 
| max time between plans | max time between any two plans considered for chaining, 0 = unlimited | `--mtbp` |
| chaining max gap | Max gap for VGA Chaining ILP solver | `--cmg` |
| chaining solver max batch | Max number of plans to be chained in one level of the hierarchical chaining, 0 = flat chaining | `--cbs` |
| max chaining cost | Maximum travel time [s] of a vehicle to the first plan of its route; longer vehicle assignments are not offered to the chaining. 0 = unlimited. | `--mcc` |
| max delay | Maximum delay [s] of a delayed plan variant; `-1` = 65535 | `--max_delay` |
| skip VGA plan export | If false, the batch plans are exported to `vga_plans.json` (`vga_plans.h5` with the HDF [output format](#output-format)) in the output directory and reused by the next run on the same directory | `--skip-vga-plan-export` |

### Chaining objective
The chaining connects the batch plans (VGA chaining) or the single-request plans (fleet-sizing chaining) into vehicle routes by solving a min-cost flow problem with an ILP. Its objective is the weighted cost of the final solution up to the constant cost of the plans being chained:

- the vehicle capital cost for every used vehicle,
- the weighted travel time (`travel_time_weight`) and the leg cost components (e.g., `distance_weight`) of the leg from a vehicle to the first plan of its route and of the connection legs between consecutive plans (the leg cost components count 0 on the leg from a virtual vehicle),
- the weighted delay (`passenger_delay_weight`) a delayed plan variant adds over its base plan.

The cost of every joined plan is then evaluated by the benchmark (see [Cost model](#cost-model)).
