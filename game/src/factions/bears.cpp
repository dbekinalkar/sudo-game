#include "match/match.hpp"

#include <algorithm>
#include <numeric>

namespace sudo_game {
namespace {

std::size_t persistence_count(const BearsView &bears) {
  return std::ranges::count(bears.persistence, true);
}

std::optional<NodeId> as_node(const std::optional<CampusLocation> &site) {
  if (site)
    if (const auto *node = std::get_if<NodeId>(&*site))
      return *node;
  return std::nullopt;
}

}  // namespace

std::optional<CellProfile> parse_cell_profile(std::string_view name) {
  constexpr std::array names{"thief",   "builder",   "ranger",     "vagrant",
                             "arbiter", "scoundrel", "adventurer", "runner",
                             "ronin",   "cheat",     "gladiator",  "shield"};
  const auto found = std::ranges::find(names, name);
  if (found == names.end())
    return std::nullopt;
  return static_cast<CellProfile>(found - names.begin());
}

void MatchSession::Frame::setup_bears(const BearsSetup &setup) {
  auto &bears = *state.bears;
  for (std::size_t i = 0; i < bears.cells.size(); ++i) {
    bears.cells[i] = {setup.profiles[i], setup.regions[i], true};
    ++bears.operators[static_cast<std::size_t>(setup.regions[i])];
    for (const auto module :
         cell_profiles[static_cast<std::size_t>(setup.profiles[i])]
             .starting_modules)
      bears.arsenal.push_back({module});
  }
}

std::size_t MatchSession::Frame::bears_cells_at(Seat actor, NodeId node) const {
  if (!state.bears || state.faction_for(actor) != Faction::bears)
    return 0;
  return std::ranges::count_if(state.bears->cells, [node](const auto &cell) {
    return cell.site == CampusLocation{node};
  });
}

std::size_t MatchSession::Frame::held_as_asset(Seat actor) const {
  if (!state.bears)
    return 0;
  return std::ranges::count(state.bears->assets, actor, &BearsAsset::owner) +
         (state.bears_capture && state.bears_capture->defender == actor
              ? state.bears_capture->count
              : 0);
}

std::vector<RegionId>
MatchSession::Frame::bears_regions(NodeId node, bool empty_assets) const {
  std::vector<RegionId> regions;
  for (std::size_t index = 0; index < state.map.region_count(); ++index) {
    const auto region = static_cast<RegionId>(index);
    if (state.map.adjacent(node, region) &&
        (!empty_assets ||
         std::ranges::find(state.bears->assets, region, &BearsAsset::region) ==
             state.bears->assets.end()))
      regions.push_back(region);
  }
  return regions;
}

BearsView MatchSession::Frame::view_bears() const {
  auto view = *state.bears;
  if (!state.bears_dispersals.empty()) {
    const auto [actor, node] = state.bears_dispersals.front();
    view.disperse_responder = actor;
    view.disperse_regions = bears_regions(node, false);
  }
  if (state.bears_capture)
    view.capture_regions = bears_regions(state.bears_capture->node, true);
  view.choosing_battle_ability = state.bears_ability.has_value();
  return view;
}

void MatchSession::Frame::start_bears_init() {
  auto &bears = *state.bears;
  bears.active.reset();
  bears.operation.reset();
  bears.activated.fill(false);
  bears.recruited.fill(false);
  bears.acquired = false;
  bears.relocated = false;
  bears.wildcard_used = false;
  bears.after_acquire_move = false;
  bears.escaped = false;
  bears.moves = 0;
  bears.sync = BearsSyncStep::recruit;
}

void MatchSession::Frame::start_bears_sync(Seat actor) {
  auto &bears = *state.bears;
  if (bears.active) {
    bears.cells[*bears.active].ready = false;
    events.push_back({.kind = EventKind::bears_retired,
                      .actor = actor,
                      .card = {},
                      .amount = *bears.active});
    bears.active.reset();
  }
  const auto points = bears.assets.size() / 2 + persistence_count(bears) / 2;
  SeatCounts awards{};
  awards[seat_index(actor)] = points;
  score(awards);
  events.push_back({.kind = EventKind::bears_score,
                    .actor = actor,
                    .card = {},
                    .amount = points});
}

bool MatchSession::Frame::advance_bears_phase() {
  auto &bears = *state.bears;
  if (state.turn->phase != Phase::sync)
    return false;
  if (bears.sync == BearsSyncStep::recruit) {
    bears.sync = BearsSyncStep::reset;
    return true;
  }
  if (bears.sync != BearsSyncStep::reset)
    return false;
  if (std::ranges::none_of(bears.cells, &BearsCell::ready)) {
    for (auto &cell : bears.cells)
      cell.ready = true;
    for (auto &module : bears.arsenal)
      module.ready = true;
    events.push_back(
        {.kind = EventKind::bears_reset, .actor = state.active, .card = {}});
    if (!bears.assets.empty()) {
      SeatCounts totals{};
      for (const auto &asset : bears.assets)
        ++totals[seat_index(asset.owner)];
      const auto most = std::ranges::max(totals);
      for (const auto enemy : state.turn_order.participating())
        if (totals[seat_index(enemy)] == most)
          bears.release_candidates.push_back(enemy);
      if (bears.release_candidates.size() == 1) {
        bears.release = bears.release_candidates.front();
        bears.release_candidates.clear();
        bears.sync = BearsSyncStep::release;
      }
      return true;
    }
  }
  if (!bears.release_candidates.empty())
    return true;
  bears.sync = BearsSyncStep::cleanup;
  if (!state.deck.empty())
    draw(state.active);
  return true;
}

bool MatchSession::Frame::place_persistence(Seat actor, NodeId node,
                                            bool in_battle) {
  auto &bears = *state.bears;
  const auto open =
      in_battle ? can_place_outside_hq(node) && !botnet_lockout(actor, node)
                : can_place_at(actor, node);
  if (!open || state.bricked_nodes[node_index(node)] ||
      bears.persistence[node_index(node)] || persistence_count(bears) >= 8)
    return false;
  bears.persistence[node_index(node)] = true;
  events.push_back({.kind = EventKind::bears_persistence,
                    .actor = actor,
                    .card = {},
                    .battle_node = node});
  if (bears.active &&
      bears.cells[*bears.active].profile == CellProfile::adventurer &&
      std::ranges::find(state.board[node_index(node)].slots,
                        ExpansionSlot{AbandonedHost{}}) !=
          state.board[node_index(node)].slots.end() &&
      !state.deck.empty())
    draw(actor);
  return true;
}

void MatchSession::Frame::remove_persistence(NodeId node, Seat remover) {
  state.bears->persistence[node_index(node)] = false;
  state.bears->activated[node_index(node)] = false;
  state.bears->recruited[node_index(node)] = false;
  const auto bears = state.standard->seat_for(Faction::bears).value();
  if (available_processes(bears) && !bears_regions(node, false).empty())
    state.bears_dispersals.emplace_back(remover, node);
}

void MatchSession::Frame::finish_bears_combat(const BattlePrompt &battle,
                                              std::size_t captured,
                                              bool lost_active_cell) {
  auto &bears = *state.bears;
  if (state.faction_for(battle.attacker) != Faction::bears || !bears.active)
    return;
  if (captured)
    state.bears_capture =
        PendingBearsCapture{battle.defender, battle.node, captured};
  if (bears.cells[*bears.active].site == CampusLocation{battle.node})
    place_persistence(battle.attacker, battle.node, true);
  if (battle.bears_operation == BearsOperation::escape && !lost_active_cell) {
    bears.escaped = true;
    bears.moves = 1;
  } else {
    bears.operation.reset();
    bears.moves = 0;
  }
}

CommandStatus
MatchSession::Frame::check_bears_phase(const Command &command) const {
  if (std::holds_alternative<BearsAction>(command))
    return CommandStatus::accepted;
  if (state.turn->phase == Phase::sync &&
      state.bears->sync == BearsSyncStep::cleanup &&
      std::holds_alternative<DiscardCard>(command) &&
      state.hands[seat_index(state.active)].size() > 5)
    return CommandStatus::accepted;
  return CommandStatus::wrong_phase;
}

CommandStatus MatchSession::Frame::bears_move(Seat actor,
                                              const BearsMove &action) {
  auto &bears = *state.bears;
  auto &turn = *state.turn;
  auto &cell = bears.cells[*bears.active];
  const auto origin = *cell.site;
  if (origin == action.destination)
    return CommandStatus::move_requires_link;
  const auto *from_node = std::get_if<NodeId>(&origin);
  const auto *to_node = std::get_if<NodeId>(&action.destination);
  const auto *from_region = std::get_if<RegionId>(&origin);
  const auto *to_region = std::get_if<RegionId>(&action.destination);
  if ((to_node && (node_index(*to_node) >= state.board.size() ||
                   state.bricked_nodes[node_index(*to_node)])) ||
      (to_region &&
       static_cast<std::size_t>(*to_region) >= state.map.region_count()))
    return CommandStatus::move_requires_link;
  const bool bonus = bears.after_acquire_move;
  const auto operation = bears.operation;
  if (operation) {
    if (!bears.moves ||
        (operation == BearsOperation::escape && !bears.escaped) ||
        (operation == BearsOperation::skirmish &&
         (!to_node ||
          (!from_region && cell.profile != CellProfile::scoundrel))) ||
        (operation == BearsOperation::assault &&
         cell.profile != CellProfile::ronin))
      return CommandStatus::invalid_bears_action;
  } else if (!bonus && turn.actions_spent >= turn.action_limit) {
    return CommandStatus::action_limit;
  }
  if (from_node && botnet_lockout(actor, *from_node))
    return CommandStatus::locked_out;
  const auto seat = seat_index(actor);
  auto &from = from_node
                   ? state.board[node_index(*from_node)].processes[seat]
                   : bears.operators[static_cast<std::size_t>(*from_region)];
  if (action.operators > from)
    return CommandStatus::invalid_process_count;
  if (from_node && to_node) {
    cell.site.reset();
    ++from;
    const auto status =
        move(actor, {*from_node, *to_node, action.operators + 1},
             operation == BearsOperation::dash ? MovementRule::ignore_control
                                               : MovementRule::normal);
    if (status != CommandStatus::accepted)
      return status;
    --state.board[node_index(*to_node)].processes[seat];
  } else {
    if (!state.map.adjacent(origin, action.destination))
      return CommandStatus::move_requires_link;
    auto &to = to_node ? state.board[node_index(*to_node)].processes[seat]
                       : bears.operators[static_cast<std::size_t>(*to_region)];
    from -= action.operators;
    to += action.operators;
    queue_movement_effects(actor, action.destination);
  }
  cell.site = action.destination;
  events.push_back({.kind = EventKind::bears_moved,
                    .actor = actor,
                    .card = {},
                    .amount = action.operators,
                    .location = action.destination});
  if (operation) {
    --bears.moves;
    if (operation == BearsOperation::skirmish)
      state.bears_moving_from_region = from_region != nullptr;
    if (!bears.moves && (operation == BearsOperation::dash ||
                         operation == BearsOperation::escape))
      bears.operation.reset();
  } else if (!bonus) {
    ++turn.actions_spent;
  }
  bears.after_acquire_move = false;
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::bears_battle(Seat actor,
                                                const BearsBattle &action) {
  auto &bears = *state.bears;
  auto &turn = *state.turn;
  const auto node = as_node(bears.cells[*bears.active].site);
  if (!node || (action.escape && bears.operation != BearsOperation::escape))
    return CommandStatus::invalid_bears_action;
  if (bears.operation) {
    if ((bears.operation == BearsOperation::skirmish && bears.moves != 0) ||
        (bears.operation == BearsOperation::escape && bears.escaped) ||
        (bears.operation != BearsOperation::assault &&
         bears.operation != BearsOperation::skirmish &&
         bears.operation != BearsOperation::escape))
      return CommandStatus::invalid_bears_action;
  } else if (turn.actions_spent >= turn.action_limit) {
    return CommandStatus::action_limit;
  }
  if (action.escape && !state.map.adjacent(*node, *action.escape))
    return CommandStatus::invalid_bears_action;
  const auto status = start_battle(actor, *node, action.defender);
  if (status != CommandStatus::accepted)
    return status;
  state.battle->prompt.bears_operation = bears.operation;
  state.battle->prompt.bears_escape = action.escape;
  state.battle->prompt.bears_skirmish_protected =
      bears.operation == BearsOperation::skirmish &&
      state.bears_moving_from_region;
  if (!bears.operation)
    ++turn.actions_spent;
  if (bears.operation == BearsOperation::assault &&
      bears.cells[*bears.active].profile == CellProfile::gladiator &&
      !state.deck.empty())
    draw(actor);
  bears.after_acquire_move = false;
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::bears_action(Seat actor,
                                                const BearsAction &action) {
  auto &bears = *state.bears;
  auto &turn = *state.turn;
  const auto bear = state.standard->seat_for(Faction::bears).value();
  const auto player = seat_index(bear);
  if (const auto *ability = std::get_if<ChooseBearsBattleAbility>(&action)) {
    auto pending = *state.bears_ability;
    state.bears_ability.reset();
    pending.battle.bears_battle_ability = ability->use;
    resolve_rolled_battle(pending.battle, pending.rolls, pending.modifiers);
    return CommandStatus::accepted;
  }
  if (const auto *disperse = std::get_if<ResolveBearsDisperse>(&action)) {
    const auto node = state.bears_dispersals.front().second;
    const auto regions = bears_regions(node, false);
    if (std::ranges::find(regions, disperse->region) == regions.end())
      return CommandStatus::invalid_bears_action;
    if (available_processes(bear))
      ++bears.operators[static_cast<std::size_t>(disperse->region)];
    events.push_back({.kind = EventKind::bears_disperse,
                      .actor = bear,
                      .card = {},
                      .battle_node = node,
                      .location = disperse->region});
    state.bears_dispersals.erase(state.bears_dispersals.begin());
    if (!available_processes(bear))
      state.bears_dispersals.clear();
    if (state.immediate_effect && !state.restore)
      advance_immediate_effect();
    return CommandStatus::accepted;
  }
  if (const auto *capture = std::get_if<ChooseBearsCapture>(&action)) {
    auto &pending = *state.bears_capture;
    const auto regions = bears_regions(pending.node, true);
    if (std::ranges::find(regions, capture->region) == regions.end())
      return CommandStatus::invalid_bears_action;
    bears.assets.push_back({pending.defender, capture->region});
    events.push_back({.kind = EventKind::bears_capture,
                      .actor = bear,
                      .card = {},
                      .battle_node = pending.node,
                      .location = capture->region,
                      .affected_seat = pending.defender});
    if (!--pending.count)
      state.bears_capture.reset();
    return CommandStatus::accepted;
  }
  if (const auto *release = std::get_if<ReleaseBearsAssets>(&action)) {
    if (release->destination) {
      const auto node = *release->destination;
      if (!can_place_at(actor, node))
        return CommandStatus::invalid_bears_action;
      const auto removed = std::erase_if(bears.assets, [&](const auto &asset) {
        return asset.owner == actor && state.map.adjacent(node, asset.region);
      });
      if (!removed)
        return CommandStatus::invalid_bears_action;
      state.board[node_index(node)].processes[seat_index(actor)] += removed;
      events.push_back({.kind = EventKind::bears_release,
                        .actor = actor,
                        .card = {},
                        .battle_node = node,
                        .amount = removed});
    }
    bears.release.reset();
    bears.sync = BearsSyncStep::cleanup;
    if (!state.deck.empty())
      draw(bear);
    return CommandStatus::accepted;
  }
  if (const auto *pick = std::get_if<ChooseAssetRelease>(&action)) {
    if (bears.sync != BearsSyncStep::reset ||
        std::ranges::find(bears.release_candidates, pick->owner) ==
            bears.release_candidates.end())
      return CommandStatus::invalid_bears_action;
    bears.release_candidates.clear();
    bears.release = pick->owner;
    bears.sync = BearsSyncStep::release;
    return CommandStatus::accepted;
  }
  if (const auto *ready = std::get_if<ReadyBearsCell>(&action)) {
    if (turn.phase != Phase::init || bears.active ||
        ready->cell >= bears.cells.size() || !bears.cells[ready->cell].ready)
      return CommandStatus::invalid_bears_action;
    auto &cell = bears.cells[ready->cell];
    if (ready->region.has_value() == cell.site.has_value() ||
        (ready->region &&
         static_cast<std::size_t>(*ready->region) >= state.map.region_count()))
      return CommandStatus::invalid_bears_action;
    if (ready->region) {
      cell.site = *ready->region;
      std::erase_if(bears.assets, [&](const auto &asset) {
        return asset.region == *ready->region ||
               state.map.adjacent(asset.region, *ready->region);
      });
      bears.relocated = true;
    }
    bears.active = ready->cell;
    turn.action_limit = bears.relocated ? 3 : 4;
    events.push_back({.kind = EventKind::bears_readied,
                      .actor = actor,
                      .card = {},
                      .amount = ready->cell,
                      .location = cell.site});
    return CommandStatus::accepted;
  }
  if (const auto *recruit = std::get_if<BearsRecruit>(&action)) {
    const auto site = node_index(recruit->node);
    if (turn.phase != Phase::sync || bears.sync != BearsSyncStep::recruit ||
        !can_place_at(actor, recruit->node) || !bears.persistence[site] ||
        bears.recruited[site] || !available_processes(bear))
      return CommandStatus::invalid_bears_action;
    auto &hand = state.hands[player];
    const auto card = std::ranges::find(hand, recruit->card);
    if (card == hand.end())
      return CommandStatus::card_not_in_hand;
    const auto suit = action_suit(actor, *card);
    if (suit != "Root" && !state.map.matches(recruit->node, suit))
      return CommandStatus::invalid_bears_action;
    discard_card(*card);
    hand.erase(card);
    refill_deck();
    bears.recruited[site] = true;
    ++state.board[site].processes[player];
    events.push_back({.kind = EventKind::processes_recruited,
                      .actor = actor,
                      .card = recruit->card,
                      .battle_node = recruit->node,
                      .amount = 1});
    return CommandStatus::accepted;
  }
  if (turn.phase != Phase::run || !bears.active ||
      !bears.cells[*bears.active].site)
    return CommandStatus::wrong_phase;
  const auto &cell = bears.cells[*bears.active];
  const auto node = as_node(cell.site);
  if (const auto *move = std::get_if<BearsMove>(&action))
    return bears_move(actor, *move);
  if (const auto *battle = std::get_if<BearsBattle>(&action))
    return bears_battle(actor, *battle);
  if (std::holds_alternative<FinishBearsOperation>(action)) {
    if (!bears.operation ||
        (bears.operation != BearsOperation::dash &&
         bears.operation != BearsOperation::bootstrap &&
         !(bears.operation == BearsOperation::escape && bears.escaped)))
      return CommandStatus::invalid_bears_action;
    if (bears.operation == BearsOperation::bootstrap &&
        cell.profile == CellProfile::builder && !state.deck.empty())
      draw(actor);
    bears.operation.reset();
    bears.moves = 0;
    bears.escaped = false;
    return CommandStatus::accepted;
  }
  if (const auto *compile_action = std::get_if<BearsCompile>(&action)) {
    const auto mode = bears.operation == BearsOperation::bootstrap
                          ? BearsCompileMode::bootstrap
                          : BearsCompileMode::acquire;
    if (mode == BearsCompileMode::acquire &&
        (bears.operation || bears.acquired ||
         turn.actions_spent >= turn.action_limit))
      return CommandStatus::invalid_bears_action;
    const auto status =
        compile(actor, compile_action->compile,
                compile_action->choice ? &*compile_action->choice : nullptr,
                false, {}, {}, mode);
    if (status == CommandStatus::accepted &&
        mode == BearsCompileMode::acquire) {
      ++turn.actions_spent;
      bears.acquired = true;
      bears.after_acquire_move = cell.profile == CellProfile::thief;
    }
    return status;
  }
  if (bears.operation || turn.actions_spent >= turn.action_limit)
    return CommandStatus::action_limit;
  bears.after_acquire_move = false;
  if (const auto *take = std::get_if<BearsAcquireModule>(&action)) {
    if (bears.acquired || !node || tamper_protected(actor, *node) ||
        seat_index(take->owner) >= state.turn_order.count ||
        take->owner == actor || !faction_present(take->owner, *node) ||
        module_index(take->module) >= module_index(Module::count))
      return CommandStatus::invalid_bears_action;
    auto &modules = state.compiled_modules[seat_index(take->owner)]
                                          [module_index(take->module)];
    if (!modules)
      return CommandStatus::module_unavailable;
    --modules;
    auto &exhausted = state.exhausted_modules[seat_index(take->owner)]
                                             [module_index(take->module)];
    exhausted = std::min(exhausted, modules);
    bears.arsenal.push_back({take->module});
    bears.acquired = true;
    bears.after_acquire_move = cell.profile == CellProfile::thief;
    ++turn.actions_spent;
    events.push_back({.kind = EventKind::bears_arsenal,
                      .actor = actor,
                      .card = {},
                      .battle_node = node,
                      .module = take->module,
                      .affected_seat = take->owner});
    return CommandStatus::accepted;
  }
  const auto *start = std::get_if<StartBearsOperation>(&action);
  constexpr std::array costs{Module::network_interface,
                             Module::exploit,
                             Module::debugger,
                             Module::ram,
                             Module::cpu,
                             Module::cache,
                             Module::compiler};
  if (!start || static_cast<std::size_t>(start->operation) >= costs.size() ||
      start->payments.empty() || start->payments.size() > 2)
    return CommandStatus::invalid_bears_action;
  const auto operation = start->operation;
  const auto index = static_cast<std::size_t>(operation);
  const auto first = start->payments.front();
  if (first >= bears.arsenal.size())
    return CommandStatus::invalid_bears_action;
  if (start->payments.size() == 2) {
    if (cell.profile != CellProfile::cheat)
      return CommandStatus::invalid_bears_action;
  } else if (bears.arsenal[first].type != costs[index]) {
    if (bears.wildcard_used ||
        !((cell.profile == CellProfile::ranger && index >= 1 && index <= 3) ||
          (cell.profile == CellProfile::vagrant && index >= 4)))
      return CommandStatus::invalid_bears_action;
    bears.wildcard_used = true;
  }
  for (const auto payment : start->payments) {
    if (payment >= bears.arsenal.size() || !bears.arsenal[payment].ready)
      return CommandStatus::invalid_bears_action;
    bears.arsenal[payment].ready = false;
  }
  ++turn.actions_spent;
  bears.escaped = false;
  if (operation == BearsOperation::mobilize ||
      operation == BearsOperation::cache ||
      operation == BearsOperation::bootstrap) {
    const bool already = node && bears.persistence[node_index(*node)];
    if (node && !already)
      place_persistence(actor, *node);
    if (operation == BearsOperation::mobilize) {
      if (!node || can_place_at(actor, *node)) {
        const auto amount =
            std::min<std::size_t>(already ? 2 : 1, available_processes(bear));
        auto &units = node ? state.board[node_index(*node)].processes[player]
                           : bears.operators[static_cast<std::size_t>(
                                 std::get<RegionId>(*cell.site))];
        units += amount;
      }
    } else if (operation == BearsOperation::cache) {
      for (int i = 0; i < (already ? 2 : 1) && !state.deck.empty(); ++i)
        draw(actor);
    } else if (already) {
      bears.operation = operation;
    } else if (cell.profile == CellProfile::builder && !state.deck.empty()) {
      draw(actor);
    }
    return CommandStatus::accepted;
  }
  if ((operation == BearsOperation::assault ||
       operation == BearsOperation::escape) &&
      !node &&
      !(operation == BearsOperation::assault &&
        cell.profile == CellProfile::ronin))
    return CommandStatus::invalid_bears_action;
  bears.operation = operation;
  if (operation == BearsOperation::dash)
    bears.moves = cell.profile == CellProfile::runner ? 3 : 2;
  else
    bears.moves = operation == BearsOperation::skirmish ||
                  (operation == BearsOperation::assault &&
                   cell.profile == CellProfile::ronin);
  return CommandStatus::accepted;
}

}  // namespace sudo_game
