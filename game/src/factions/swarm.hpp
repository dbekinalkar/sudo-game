#pragma once

#include "decks/cards.hpp"
#include "maps/campus.hpp"

namespace sudo_game {

struct SwarmSetup {
  NodeId home;
  bool operator==(const SwarmSetup &) const = default;
};

enum class SwarmObjective {
  fault_tolerance,
  reorder,
  throughput,
  resource_allocation,
  chain,
  exploration,
  hardening,
  aggressive_optimization,
};

struct SwarmObjectiveRule {
  std::string_view name;
  std::optional<Module> module;
};

inline constexpr std::array<SwarmObjectiveRule, 8> swarm_objectives{{
    {"Fault Tolerance", Module::compiler},
    {"Reorder", Module::cpu},
    {"Throughput", Module::network_interface},
    {"Resource Allocation", {}},
    {"Chain", Module::ram},
    {"Exploration", Module::cache},
    {"Hardening", Module::debugger},
    {"Aggressive Optimization", Module::exploit},
}};

enum class SwarmRunStep { compile, command, advance };
enum class SwarmAdvanceStep { start, after_move, chain };

struct ChooseSwarmObjective {
  SwarmObjective objective;
};

struct SwarmFailover {
  NodeId node;
};

struct SwarmPlaceOverload {
  CardId card;
  NodeId node;
};

struct SwarmGrowOverload {
  std::optional<NodeId> node;
};

struct SwarmRollOverload {};

struct SwarmBuild {
  CardId card;
  NodeId node;
};

struct SwarmAdvanceMove {
  NodeId to;
  std::size_t processes;
};

struct SwarmBattle {
  NodeId node;
  std::optional<Seat> defender;
  bool loot = false;
};

struct SwarmFinishAdvance {};

struct SwarmRackAllocation {
  std::vector<Module> modules;
};

struct SwarmRackReplacement {
  bool command_track;
  std::optional<std::size_t> replace;
};

struct SwarmLootModule {
  Module module;
};

struct SwarmFaultTolerance {
  std::vector<NodeId> nodes;
};

using SwarmAction =
    std::variant<ChooseSwarmObjective, SwarmFailover, SwarmPlaceOverload,
                 SwarmGrowOverload, SwarmRollOverload, SwarmBuild,
                 SwarmAdvanceMove, SwarmBattle, SwarmFinishAdvance,
                 SwarmRackAllocation, SwarmRackReplacement, SwarmLootModule,
                 SwarmFaultTolerance>;

struct SwarmView {
  std::optional<NodeId> orchestrator;
  SwarmObjective objective = SwarmObjective::hardening;
  std::array<bool, campus_node_count> overloads{};
  std::vector<Module> command;
  std::vector<Module> capacity;
  SwarmRunStep step = SwarmRunStep::compile;
  SwarmAdvanceStep advance = SwarmAdvanceStep::start;
  std::optional<std::string_view> rolled_suit;
  std::vector<NodeId> growth_sites;
  std::size_t throughput_rolls = 0;
  bool init_recruited = false;
  bool choosing_objective = true;
  bool sync_drew = false;
  std::vector<Module> pending_modules;
  std::array<bool, module_index(Module::count)> host_acquired{};
  std::optional<Seat> loot;
  bool operator==(const SwarmView &) const = default;
};

std::size_t swarm_track_level(std::size_t modules);

}  // namespace sudo_game
