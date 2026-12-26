#include "match/match.hpp"
#include "match/random.hpp"

#include <algorithm>
#include <ranges>

namespace sudo_game {
namespace {

bool on_command_track(Module module) {
  return module == Module::network_interface || module == Module::ram ||
         module == Module::cache;
}

std::size_t overload_count(const SwarmView &state) {
  return std::ranges::count(state.overloads, true);
}

bool objective_eligible(const SwarmView &state, SwarmObjective objective) {
  const auto index = static_cast<std::size_t>(objective);
  if (index >= swarm_objectives.size() || objective == state.objective)
    return false;
  const auto module = swarm_objectives[index].module;
  if (!module)
    return true;
  const auto &track =
      on_command_track(*module) ? state.command : state.capacity;
  return std::ranges::find(track, *module) == track.end();
}

}  // namespace

std::size_t swarm_track_level(std::size_t modules) {
  constexpr std::array<std::size_t, 5> levels{1, 2, 2, 3, 4};
  return levels.at(modules);
}

bool MatchSession::Frame::swarm_at(Seat actor, NodeId node) const {
  return state.swarm && state.swarm->orchestrator == node &&
         state.faction_for(actor) == Faction::swarm;
}

void MatchSession::Frame::gain_swarm_module(Seat actor, Module module) {
  auto &swarm = *state.swarm;
  auto &track = on_command_track(module) ? swarm.command : swarm.capacity;
  if (track.size() == 4) {
    swarm.pending_modules.push_back(module);
    return;
  }
  track.push_back(module);
  events.push_back({.kind = EventKind::swarm_module_gained,
                    .actor = actor,
                    .card = {},
                    .module = module});
}

void MatchSession::Frame::roll_swarm_overload(Seat actor) {
  auto &swarm = *state.swarm;
  const auto rolled = bounded_draw(random, 3);
  swarm.rolled_suit = action_suits[rolled];
  swarm.growth_sites.clear();
  events.push_back({.kind = EventKind::swarm_roll,
                    .actor = actor,
                    .card = {},
                    .amount = rolled});
  if (overload_count(swarm) >= 5)
    return;
  for (const auto &destination : state.map.nodes) {
    if (swarm.overloads[node_index(destination.id)] ||
        !state.map.matches(destination.id, *swarm.rolled_suit) ||
        !can_place_at(actor, destination.id))
      continue;
    for (const auto &origin : state.map.nodes) {
      if (swarm.overloads[node_index(origin.id)] &&
          state.map.link_is_open(origin.id, destination.id)) {
        swarm.growth_sites.push_back(destination.id);
        break;
      }
    }
  }
}

void MatchSession::Frame::start_swarm_init(Seat actor) {
  auto &swarm = *state.swarm;
  swarm.step = SwarmRunStep::compile;
  swarm.advance = SwarmAdvanceStep::start;
  swarm.throughput_rolls = 0;
  swarm.choosing_objective = true;
  swarm.init_recruited = false;
  swarm.sync_drew = false;
  swarm.loot.reset();
  std::vector<NodeId> cascade;
  for (const auto &node : state.map.nodes) {
    if (!swarm.overloads[node_index(node.id)])
      continue;
    cascade.push_back(node.id);
    if (tamper_protected(actor, node.id))
      continue;
    if (state.hosts_double_stocked)
      state.swarm_host_choices.push_back(node.id);
    else if (const auto module = take_host_module(node.id))
      gain_swarm_module(actor, *module);
  }
  if (!cascade.empty())
    remove_enemy_node_pieces(actor, cascade, {}, true);
  offer_swarm_host(actor);
  if (!state.host_choice)
    roll_swarm_overload(actor);
  advance_swarm_init(actor);
}

void MatchSession::Frame::advance_swarm_init(Seat actor) {
  auto &swarm = *state.swarm;
  if (!state.turn || state.turn->phase != Phase::init || swarm.init_recruited ||
      state.host_choice || !swarm.pending_modules.empty() ||
      !swarm.growth_sites.empty() || state.immediate_effect || state.winner)
    return;
  const auto recruit = [&](NodeId site, std::size_t wanted) {
    if (!can_place_at(actor, site))
      return;
    const auto count = std::min(available_processes(actor), wanted);
    if (!count)
      return;
    state.board[node_index(site)].processes[seat_index(actor)] += count;
    events.push_back({.kind = EventKind::processes_recruited,
                      .actor = actor,
                      .card = {},
                      .battle_node = site,
                      .amount = count});
  };
  if (swarm.orchestrator)
    recruit(*swarm.orchestrator, swarm_track_level(swarm.capacity.size()));
  for (const auto &site : state.map.nodes) {
    const auto &node = state.board[node_index(site.id)];
    const auto clusters =
        std::ranges::count_if(node.slots, [&](const auto &slot) {
          const auto *service = std::get_if<Service>(&slot);
          return service && service->type == ServiceType::gpu_cluster &&
                 service->owner == actor;
        });
    if (clusters)
      recruit(site.id, clusters);
  }
  swarm.init_recruited = true;
  if (swarm.objective == SwarmObjective::resource_allocation &&
      std::ranges::none_of(
          std::views::iota(std::size_t{0}, swarm_objectives.size()),
          [&](auto index) {
            return objective_eligible(swarm,
                                      static_cast<SwarmObjective>(index));
          }))
    swarm.choosing_objective = false;
}

bool MatchSession::Frame::advance_swarm_phase() {
  auto &swarm = *state.swarm;
  auto &turn = *state.turn;
  if (turn.phase == Phase::run) {
    const auto reorder = swarm.objective == SwarmObjective::reorder;
    if (swarm.step == SwarmRunStep::compile) {
      swarm.step = reorder ? SwarmRunStep::advance : SwarmRunStep::command;
    } else if ((swarm.step == SwarmRunStep::command && !reorder) ||
               (swarm.step == SwarmRunStep::advance && reorder)) {
      swarm.step = reorder ? SwarmRunStep::command : SwarmRunStep::advance;
    } else {
      swarm.advance = SwarmAdvanceStep::start;
      return false;
    }
    turn.actions_spent = 0;
    swarm.advance = SwarmAdvanceStep::start;
    return true;
  }
  if (turn.phase != Phase::sync || swarm.sync_drew)
    return false;
  const auto actor = state.active;
  std::size_t nodes = 0;
  for (const auto &site : state.map.nodes) {
    if (!faction_present(actor, site.id) || !rules_at(actor, site.id))
      continue;
    if (std::ranges::none_of(state.turn_order.participating(), [&](Seat rival) {
          return actor != rival && faction_present(rival, site.id);
        }))
      ++nodes;
  }
  const auto points = nodes < 5 ? (nodes + 1) / 2 : nodes == 5 ? 3 : 4;
  if (points) {
    SeatCounts awards{};
    awards[seat_index(actor)] = points;
    events.push_back({.kind = EventKind::swarm_footprint,
                      .actor = actor,
                      .card = {},
                      .amount = points});
    score(awards);
  }
  std::size_t draws = 1;
  if (swarm.objective == SwarmObjective::exploration) {
    std::size_t enemies = 0;
    if (swarm.orchestrator) {
      const auto index = node_index(*swarm.orchestrator);
      for (const auto rival : state.turn_order.participating()) {
        if (rival != actor && faction_present(rival, *swarm.orchestrator)) {
          enemies += state.board[index].processes[seat_index(rival)];
          enemies += std::ranges::count_if(
              state.board[index].slots, [&](const auto &slot) {
                const auto *service = std::get_if<Service>(&slot);
                return service && service->owner == rival;
              });
          const auto faction = state.standard->faction_for(rival);
          if (faction == Faction::microsoft) {
            enemies += state.standard->licenses[index];
            enemies +=
                state.standard->microsoft &&
                !state.standard->headquarters_destroyed &&
                state.standard->microsoft->headquarters == *swarm.orchestrator;
          } else if (faction == Faction::att) {
            enemies += state.att->exchanges[index];
          } else if (faction == Faction::aws) {
            enemies += state.aws->gateways[index];
          } else if (faction == Faction::botnet) {
            enemies += state.botnet->payloads[index].has_value();
          } else if (faction == Faction::gnu) {
            enemies += state.gnu->adopted[index];
          } else if (worm_faction(faction)) {
            enemies += worm_at(rival, *swarm.orchestrator);
          }
        }
      }
    }
    draws += enemies >= 3 ? 2 : 1;
  }
  for (std::size_t i = 0; i < draws && !state.winner && !state.deck.empty();
       ++i)
    draw(actor);
  swarm.sync_drew = true;
  return true;
}

CommandStatus
MatchSession::Frame::check_swarm_phase(const Command &command) const {
  const auto &swarm = *state.swarm;
  const auto &turn = *state.turn;
  const auto *swarm_action = std::get_if<SwarmAction>(&command);
  if (swarm.loot)
    return swarm_action &&
                   std::holds_alternative<SwarmLootModule>(*swarm_action)
               ? CommandStatus::accepted
               : CommandStatus::swarm_choice_required;
  if (!swarm.pending_modules.empty())
    return swarm_action &&
                   std::holds_alternative<SwarmRackReplacement>(*swarm_action)
               ? CommandStatus::accepted
               : CommandStatus::swarm_choice_required;
  if (!swarm.growth_sites.empty())
    return swarm_action &&
                   std::holds_alternative<SwarmGrowOverload>(*swarm_action)
               ? CommandStatus::accepted
               : CommandStatus::swarm_choice_required;
  if (swarm_action)
    return CommandStatus::accepted;
  if (turn.phase == Phase::run) {
    if (swarm.step == SwarmRunStep::compile &&
        (std::holds_alternative<SwarmCompile>(command) ||
         std::holds_alternative<CompileModule>(command)))
      return CommandStatus::accepted;
    if (swarm.step == SwarmRunStep::command &&
        (std::holds_alternative<MoveProcesses>(command) ||
         std::holds_alternative<StartBattle>(command) ||
         std::holds_alternative<StartTargetedBattle>(command))) {
      return turn.actions_spent < swarm_track_level(swarm.command.size())
                 ? CommandStatus::accepted
                 : CommandStatus::action_limit;
    }
  }
  if (turn.phase == Phase::sync && swarm.sync_drew &&
      std::holds_alternative<DiscardCard>(command) &&
      state.hands[seat_index(state.active)].size() > 5)
    return CommandStatus::accepted;
  return CommandStatus::wrong_phase;
}

CommandStatus MatchSession::Frame::swarm_battle(Seat actor,
                                                const SwarmBattle &action) {
  auto &swarm = *state.swarm;
  auto &turn = *state.turn;
  if (turn.phase != Phase::run || swarm.step == SwarmRunStep::compile)
    return CommandStatus::wrong_phase;
  if (swarm.step == SwarmRunStep::command) {
    if (turn.actions_spent >= swarm_track_level(swarm.command.size()))
      return CommandStatus::action_limit;
  } else if (!swarm_at(actor, action.node) ||
             (swarm.advance == SwarmAdvanceStep::start &&
              turn.actions_spent >= swarm_track_level(swarm.capacity.size()))) {
    return CommandStatus::invalid_swarm_action;
  }
  const auto defender = battle_defender(actor, action.node, action.defender);
  if (!defender)
    return CommandStatus::battle_requires_two_sides;
  if (action.loot &&
      std::ranges::all_of(state.compiled_modules[seat_index(*defender)],
                          [](auto count) { return count == 0; }))
    return CommandStatus::invalid_swarm_action;
  const auto status = start_battle(actor, action.node, defender);
  if (status != CommandStatus::accepted)
    return status;
  if (action.loot)
    state.swarm_loot_battle = state.battle->prompt;
  if (swarm.step == SwarmRunStep::command ||
      swarm.advance == SwarmAdvanceStep::start)
    ++turn.actions_spent;
  swarm.advance = swarm.advance == SwarmAdvanceStep::after_move &&
                          swarm.objective == SwarmObjective::chain
                      ? SwarmAdvanceStep::chain
                      : SwarmAdvanceStep::start;
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::swarm_move_orchestrator(Seat actor,
                                             const SwarmAdvanceMove &command) {
  auto &swarm = *state.swarm;
  auto &turn = *state.turn;
  if (!swarm.orchestrator || turn.phase != Phase::run ||
      swarm.step != SwarmRunStep::advance ||
      swarm.advance == SwarmAdvanceStep::after_move)
    return CommandStatus::invalid_swarm_action;
  if (swarm.advance == SwarmAdvanceStep::start &&
      turn.actions_spent >= swarm_track_level(swarm.capacity.size()))
    return CommandStatus::action_limit;
  const auto from = *swarm.orchestrator;
  const auto player = seat_index(actor);
  if (command.processes > state.board[node_index(from)].processes[player])
    return CommandStatus::invalid_process_count;
  swarm.orchestrator.reset();
  ++state.board[node_index(from)].processes[player];
  const auto status = move(actor, {from, command.to, command.processes + 1});
  if (status != CommandStatus::accepted)
    return status;
  --state.board[node_index(command.to)].processes[player];
  swarm.orchestrator = command.to;
  if (swarm.advance == SwarmAdvanceStep::start) {
    ++turn.actions_spent;
    swarm.advance = SwarmAdvanceStep::after_move;
  } else {
    swarm.advance = SwarmAdvanceStep::start;
  }
  return CommandStatus::accepted;
}

void MatchSession::Frame::advance_swarm_loot() {
  auto &swarm = *state.swarm;
  if (!state.swarm_loot_battle || swarm.loot || battle_responses_pending() ||
      state.retry_attack)
    return;
  const auto battle = *state.swarm_loot_battle;
  if (state.swarm_loot_resolved && !state.winner &&
      rules_at(battle.attacker, battle.node) &&
      std::ranges::any_of(state.compiled_modules[seat_index(battle.defender)],
                          [](auto count) { return count != 0; })) {
    swarm.loot = battle.defender;
    return;
  }
  state.swarm_loot_battle.reset();
  state.swarm_loot_resolved = false;
}

CommandStatus
MatchSession::Frame::resolve_swarm_fault(Seat actor,
                                         const SwarmFaultTolerance &action) {
  const auto battle = *state.swarm_fault_battle;
  auto &swarm = *state.swarm;
  for (const auto node : action.nodes) {
    const auto index = node_index(node);
    if (index >= state.board.size() || !swarm.overloads[index] ||
        (node != battle.node && !state.map.link_is_open(node, battle.node)))
      return CommandStatus::invalid_swarm_action;
    swarm.overloads[index] = false;
  }
  const auto added =
      can_place_at(actor, battle.node)
          ? std::min(available_processes(actor), action.nodes.size())
          : 0;
  state.board[node_index(battle.node)].processes[seat_index(actor)] += added;
  if (added)
    events.push_back({.kind = EventKind::processes_recruited,
                      .actor = actor,
                      .card = {},
                      .battle_node = battle.node,
                      .amount = added});
  state.swarm_fault_battle.reset();
  offer_before_roll(battle);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::swarm_action(Seat actor,
                                                const SwarmAction &action) {
  auto &swarm = *state.swarm;
  auto &turn = *state.turn;
  const auto player = seat_index(actor);
  if (const auto *loot = std::get_if<SwarmLootModule>(&action)) {
    if (!swarm.loot ||
        module_index(loot->module) >= module_index(Module::count))
      return CommandStatus::invalid_swarm_action;
    auto &stock = state.compiled_modules[seat_index(*swarm.loot)]
                                        [module_index(loot->module)];
    if (!stock)
      return CommandStatus::invalid_swarm_action;
    --stock;
    auto &exhausted = state.exhausted_modules[seat_index(*swarm.loot)]
                                             [module_index(loot->module)];
    exhausted = std::min(exhausted, stock);
    events.push_back({.kind = EventKind::swarm_loot,
                      .actor = actor,
                      .card = {},
                      .module = loot->module,
                      .affected_seat = swarm.loot});
    swarm.loot.reset();
    state.swarm_loot_battle.reset();
    state.swarm_loot_resolved = false;
    gain_swarm_module(actor, loot->module);
    return CommandStatus::accepted;
  }
  if (const auto *replace = std::get_if<SwarmRackReplacement>(&action)) {
    if (swarm.pending_modules.empty())
      return CommandStatus::invalid_swarm_action;
    const auto module = swarm.pending_modules.front();
    auto &track = on_command_track(module) ? swarm.command : swarm.capacity;
    if (replace->command_track != on_command_track(module) ||
        (replace->replace && *replace->replace >= track.size()))
      return CommandStatus::invalid_swarm_action;
    auto removed = module;
    if (replace->replace) {
      removed = track[*replace->replace];
      track.erase(track.begin() + *replace->replace);
      track.push_back(module);
    }
    swarm.pending_modules.erase(swarm.pending_modules.begin());
    events.push_back({.kind = EventKind::swarm_module_removed,
                      .actor = actor,
                      .card = {},
                      .module = removed});
    SeatCounts points{};
    points[player] = 1;
    score(points);
    advance_swarm_init(actor);
    return CommandStatus::accepted;
  }
  if (const auto *grow = std::get_if<SwarmGrowOverload>(&action)) {
    if (!grow->node || std::ranges::find(swarm.growth_sites, *grow->node) ==
                           swarm.growth_sites.end())
      return CommandStatus::invalid_swarm_action;
    swarm.overloads[node_index(*grow->node)] = true;
    events.push_back({.kind = EventKind::swarm_overload,
                      .actor = actor,
                      .card = {},
                      .battle_node = *grow->node});
    swarm.growth_sites.clear();
    advance_swarm_init(actor);
    return CommandStatus::accepted;
  }
  if (const auto *battle = std::get_if<SwarmBattle>(&action))
    return swarm_battle(actor, *battle);
  if (const auto *move = std::get_if<SwarmAdvanceMove>(&action))
    return swarm_move_orchestrator(actor, *move);
  if (std::holds_alternative<SwarmFinishAdvance>(action)) {
    if (turn.phase != Phase::run || swarm.step != SwarmRunStep::advance ||
        swarm.advance == SwarmAdvanceStep::start)
      return CommandStatus::invalid_swarm_action;
    swarm.advance = SwarmAdvanceStep::start;
    return CommandStatus::accepted;
  }
  if (turn.phase == Phase::init && swarm.init_recruited) {
    if (const auto *fail = std::get_if<SwarmFailover>(&action)) {
      if (swarm.orchestrator || !can_place_at(actor, fail->node))
        return CommandStatus::invalid_swarm_action;
      auto &processes = state.board[node_index(fail->node)].processes[player];
      if (!processes &&
          std::ranges::any_of(state.map.nodes, [&](const auto &node) {
            return can_place_at(actor, node.id) &&
                   state.board[node_index(node.id)].processes[player] != 0;
          }))
        return CommandStatus::invalid_swarm_action;
      if (processes)
        --processes;
      swarm.orchestrator = fail->node;
      events.push_back({.kind = EventKind::swarm_failover,
                        .actor = actor,
                        .card = {},
                        .battle_node = fail->node});
    } else if (const auto *choose =
                   std::get_if<ChooseSwarmObjective>(&action)) {
      if (!swarm.orchestrator || !swarm.choosing_objective ||
          !objective_eligible(swarm, choose->objective))
        return CommandStatus::invalid_swarm_action;
      swarm.objective = choose->objective;
      swarm.choosing_objective = false;
      events.push_back({.kind = EventKind::swarm_objective,
                        .actor = actor,
                        .card = {},
                        .amount = static_cast<std::size_t>(choose->objective)});
    } else if (const auto *allocate =
                   std::get_if<SwarmRackAllocation>(&action)) {
      if (swarm.choosing_objective || !swarm.orchestrator ||
          swarm.objective != SwarmObjective::resource_allocation ||
          !can_place_at(actor, *swarm.orchestrator) ||
          allocate->modules.empty())
        return CommandStatus::invalid_swarm_action;
      for (const auto module : allocate->modules) {
        auto &track = on_command_track(module) ? swarm.command : swarm.capacity;
        const auto selected = std::ranges::find(track, module);
        if (selected == track.end())
          return CommandStatus::invalid_swarm_action;
        track.erase(selected);
        events.push_back({.kind = EventKind::swarm_module_removed,
                          .actor = actor,
                          .card = {},
                          .module = module});
      }
      state.board[node_index(*swarm.orchestrator)].processes[player] +=
          std::min(available_processes(actor), 2 * allocate->modules.size());
    } else {
      return CommandStatus::invalid_swarm_action;
    }
    return CommandStatus::accepted;
  }
  if (turn.phase == Phase::sync && !swarm.sync_drew &&
      std::holds_alternative<SwarmRollOverload>(action)) {
    if (!swarm.throughput_rolls || overload_count(swarm) >= 5)
      return CommandStatus::invalid_swarm_action;
    --swarm.throughput_rolls;
    roll_swarm_overload(actor);
    return CommandStatus::accepted;
  }

  const auto *build = std::get_if<SwarmBuild>(&action);
  const auto *overload = std::get_if<SwarmPlaceOverload>(&action);
  if ((!build && !overload) ||
      (overload && (turn.phase != Phase::sync || swarm.sync_drew)) ||
      (build &&
       (turn.phase != Phase::run || swarm.step != SwarmRunStep::command ||
        turn.actions_spent >= swarm_track_level(swarm.command.size()))))
    return CommandStatus::wrong_phase;
  const auto site = build ? build->node : overload->node;
  const auto card = build ? build->card : overload->card;
  if (!can_place_at(actor, site))
    return CommandStatus::invalid_swarm_action;
  auto &hand = state.hands[player];
  const auto found = std::ranges::find(hand, card);
  if (found == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto suit = action_suit(actor, card);
  if (suit != "Root" && !state.map.matches(site, suit))
    return CommandStatus::invalid_swarm_action;
  const auto index = node_index(site);
  if (build) {
    if (!rules_at(actor, site))
      return CommandStatus::invalid_swarm_action;
    std::size_t deployed = 0;
    for (const auto &node : state.board)
      deployed += std::ranges::count_if(node.slots, [](const auto &slot) {
        const auto *service = std::get_if<Service>(&slot);
        return service && service->type == ServiceType::gpu_cluster;
      });
    auto slots = std::span(state.board[index].slots)
                     .first(state.map.node(site).expansion_slots);
    const auto empty =
        std::ranges::find(slots, ExpansionSlot{std::monostate{}});
    if (deployed >= 6 || empty == slots.end())
      return CommandStatus::invalid_swarm_action;
    *empty = Service{actor, ServiceType::gpu_cluster};
    ++turn.actions_spent;
    events.push_back({.kind = EventKind::service_built,
                      .actor = actor,
                      .card = {},
                      .battle_node = site,
                      .service = ServiceType::gpu_cluster});
  } else {
    if (swarm.overloads[index] || overload_count(swarm) >= 5 ||
        (!state.board[index].processes[player] && !swarm_at(actor, site)))
      return CommandStatus::invalid_swarm_action;
    swarm.overloads[index] = true;
    if (swarm.objective == SwarmObjective::throughput && swarm_at(actor, site))
      swarm.throughput_rolls = 4;
    events.push_back({.kind = EventKind::swarm_overload,
                      .actor = actor,
                      .card = {},
                      .battle_node = site});
  }
  discard_card(card);
  hand.erase(found);
  refill_deck();
  return CommandStatus::accepted;
}

}  // namespace sudo_game
