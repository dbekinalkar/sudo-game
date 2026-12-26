#include "match/match.hpp"

#include "match/random.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

constexpr std::array<std::string_view, 3> profiles{"thief", "recycler",
                                                   "ranger"};
using M = Module;
constexpr std::array starting_modules{
    std::array{M::network_interface, M::scanner, M::cpu, M::exploit},
    std::array{M::network_interface, M::scanner, M::ram, M::compiler},
    std::array{M::network_interface, M::scanner, M::debugger, M::exploit}};
constexpr std::array<Subroutine, 15> subroutines{{
    {"Dispatch a Job", "Compute", {M::cpu, M::network_interface}},
    {"Raise Credits", "Compute", {M::cpu, M::cache}},
    {"Broadcast a Message", "Compute", {M::scanner, M::cpu}},
    {"Deliver a Payload", "Compute", {M::network_interface, M::ram}},
    {"Repair a Server", "Compute", {M::scanner, M::compiler}},
    {"Escort a Transfer",
     "Storage",
     {M::network_interface, M::network_interface}},
    {"Purge Intruders", "Storage", {M::exploit, M::exploit}},
    {"Defend a Host", "Storage", {M::scanner, M::debugger}},
    {"Guard a Node", "Storage", {M::scanner, M::exploit}},
    {"Deliver a Payload", "Storage", {M::network_interface, M::ram}},
    {"Dispatch a Job", "Network", {M::cpu, M::network_interface}},
    {"Purge Intruders", "Network", {M::exploit, M::exploit}},
    {"Defend a Host", "Network", {M::scanner, M::debugger}},
    {"Broadcast a Message", "Network", {M::scanner, M::cpu}},
    {"Guard a Node", "Network", {M::scanner, M::exploit}},
}};

bool exhausted(const WormModule &module) {
  return !module.ready && !module.damaged;
}

}  // namespace

std::optional<WormProfile> parse_worm_profile(std::string_view name) {
  const auto found = std::ranges::find(profiles, name);
  if (found == profiles.end())
    return std::nullopt;
  return static_cast<WormProfile>(found - profiles.begin());
}

std::string_view worm_profile_name(WormProfile profile) {
  return profiles.at(static_cast<std::size_t>(profile));
}

void MatchSession::Frame::setup_worm(const WormSetup &setup) {
  auto &worm = *state.worm;
  worm.view.setup = setup;
  worm.view.pawn = setup.region;
  for (const auto type :
       starting_modules[static_cast<std::size_t>(setup.profile)])
    worm.view.modules.push_back({type});
  worm.deck.assign(subroutines.begin(), subroutines.end());
  shuffle(worm.deck, random);
  for (int count = 0; count < 3; ++count) {
    worm.view.market.push_back(worm.deck.back());
    worm.deck.pop_back();
  }

  stock_abandoned_hosts();
}

void MatchSession::Frame::stock_abandoned_hosts() {
  if (state.hosts_stocked)
    return;
  std::array modules{M::ram, M::network_interface, M::compiler, M::exploit};
  shuffle(modules, random);
  std::size_t next = 0;
  for (const auto &node : state.map.nodes)
    if (node.abandoned_host)
      state.host_modules[node_index(node.id)].push_back(modules.at(next++));
  state.hosts_stocked = true;
}

std::optional<Module> MatchSession::Frame::take_host_module(NodeId node) {
  auto &modules = state.host_modules[node_index(node)];
  auto &slots = state.board[node_index(node)].slots;
  const auto host = std::ranges::find(slots, ExpansionSlot{AbandonedHost{}});
  if (modules.empty() || host == slots.end())
    return std::nullopt;
  const auto payload = modules.back();
  modules.pop_back();
  if (modules.empty())
    *host = std::monostate{};
  return payload;
}

void MatchSession::Frame::start_worm_init() {
  auto &view = state.worm->view;
  view.hopped = false;
  state.worm->aids.fill(0);
  view.refresh_pending = std::ranges::any_of(view.modules, exhausted);
}

std::size_t MatchSession::Frame::worm_ready_track(Module type) const {
  return std::min<std::size_t>(
      3, std::ranges::count_if(
             state.worm->view.modules, [type](const WormModule &module) {
               return module.type == type && module.ready && !module.damaged;
             }));
}

bool MatchSession::Frame::exhaust_worm(Module type) {
  auto &modules = state.worm->view.modules;
  const auto found =
      std::ranges::find_if(modules, [type](const WormModule &module) {
        return module.type == type && module.ready && !module.damaged;
      });
  if (found == modules.end())
    return false;
  found->ready = false;
  return true;
}

CommandStatus
MatchSession::Frame::check_worm_phase(const Command &command) const {
  const auto &worm = state.worm->view;
  const auto phase = state.turn->phase;
  if (phase == Phase::init && worm.refresh_pending)
    return std::holds_alternative<WormRefresh>(command)
               ? CommandStatus::accepted
               : CommandStatus::worm_refresh_required;
  if (const auto *move = std::get_if<WormMove>(&command))
    return (move->hop ? phase == Phase::init && !worm.hopped
                      : phase == Phase::run)
               ? CommandStatus::accepted
               : CommandStatus::wrong_phase;
  if (const auto *action = std::get_if<WormAction>(&command)) {
    const bool trim = std::holds_alternative<WormTrim>(*action);
    if (state.worm_actions &&
        (trim ? phase == Phase::sync &&
                    state.hands[seat_index(state.active)].size() <= 5
              : phase == Phase::run))
      return CommandStatus::accepted;
    return CommandStatus::wrong_phase;
  }
  if (phase == Phase::run &&
      (std::holds_alternative<WormScan>(command) ||
       std::holds_alternative<RunSubroutine>(command) ||
       (state.worm_battles && std::holds_alternative<StartBattle>(command)) ||
       (state.worm_actions && std::holds_alternative<CompileModule>(command))))
    return CommandStatus::accepted;
  if (phase == Phase::sync && std::holds_alternative<DiscardCard>(command) &&
      state.hands[seat_index(state.active)].size() > 5)
    return CommandStatus::accepted;
  return CommandStatus::wrong_phase;
}

CommandStatus MatchSession::Frame::refresh_worm(const WormRefresh &command) {
  auto &view = state.worm->view;
  const auto required =
      std::min<std::size_t>(3 + 2 * worm_ready_track(M::cpu),
                            std::ranges::count_if(view.modules, exhausted));
  if (command.modules.size() != required)
    return CommandStatus::worm_refresh_required;
  for (const auto index : command.modules) {
    if (index >= view.modules.size() || !exhausted(view.modules[index]))
      return CommandStatus::worm_refresh_required;
    view.modules[index].ready = true;
  }
  view.refresh_pending = false;
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::move_worm(const WormMove &command) {
  const auto worm_seat = state.standard->seat_for(Faction::worm).value();
  auto &view = state.worm->view;
  if (!state.map.adjacent(*view.pawn, command.to))
    return CommandStatus::move_requires_link;
  if (command.hop) {
    view.hopped = true;
  } else if (const auto *origin = std::get_if<NodeId>(&*view.pawn);
             origin && botnet_lockout(worm_seat, *origin)) {
    return CommandStatus::locked_out;
  } else if (!std::holds_alternative<NodeId>(command.to) ||
             !exhaust_worm(M::network_interface)) {
    return CommandStatus::invalid_worm_action;
  }
  if (!command.hop) {
    const auto &node = state.board[node_index(std::get<NodeId>(command.to))];
    const bool hostile =
        std::ranges::any_of(state.turn_order.participating(), [&](Seat seat) {
          const auto index = seat_index(seat);
          return view.relationships[index] == WormTrust::hostile &&
                 node.processes[index] != 0;
        });
    if (hostile && !exhaust_worm(M::network_interface))
      return CommandStatus::invalid_worm_action;
  }
  view.pawn = command.to;
  events.push_back({.kind = EventKind::worm_moved,
                    .actor = worm_seat,
                    .card = {},
                    .location = command.to});
  queue_movement_effects(worm_seat, command.to);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::scan_worm() {
  const auto worm_seat = state.standard->seat_for(Faction::worm).value();
  auto &worm = *state.worm;
  const auto *node = std::get_if<NodeId>(&*worm.view.pawn);
  if (!node || tamper_protected(worm_seat, *node))
    return CommandStatus::invalid_worm_action;
  const auto module = take_host_module(*node);
  if (!module || !exhaust_worm(M::scanner))
    return CommandStatus::invalid_worm_action;
  worm.view.modules.push_back({*module});
  events.push_back({.kind = EventKind::worm_scanned,
                    .actor = worm_seat,
                    .card = {},
                    .location = *node,
                    .module = *module});
  SeatCounts points{};
  points[seat_index(worm_seat)] = 1;
  score(points);
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::run_subroutine(const RunSubroutine &command) {
  const auto worm_seat = state.standard->seat_for(Faction::worm).value();
  auto &worm = *state.worm;
  const auto *node = std::get_if<NodeId>(&*worm.view.pawn);
  if (!node || command.index >= worm.view.market.size())
    return CommandStatus::invalid_worm_action;
  const auto card = worm.view.market[command.index];
  if (card.suit != state.map.node(*node).suit || !exhaust_worm(card.cost[0]) ||
      !exhaust_worm(card.cost[1]))
    return CommandStatus::invalid_worm_action;
  worm.view.completed.push_back(card);
  events.push_back({.kind = EventKind::subroutine_completed,
                    .actor = worm_seat,
                    .card = {},
                    .subroutine = card});
  if (worm.deck.empty()) {
    worm.view.market.erase(worm.view.market.begin() + command.index);
  } else {
    worm.view.market[command.index] = worm.deck.back();
    worm.deck.pop_back();
  }
  if (command.draw) {
    for (int drawn = 0; drawn < 2 && !state.deck.empty(); ++drawn)
      draw(worm_seat);
  } else {
    SeatCounts points{};
    points[seat_index(worm_seat)] =
        std::ranges::count(worm.view.completed, card.suit, &Subroutine::suit);
    score(points);
  }
  return CommandStatus::accepted;
}

bool MatchSession::Frame::worm_at(NodeId node) const {
  return state.worm_battles && state.worm &&
         state.worm->view.pawn == CampusLocation{node};
}

std::size_t MatchSession::Frame::worm_exploits() const {
  return std::ranges::count_if(
      state.worm->view.modules, [](const WormModule &module) {
        return module.type == M::exploit && !module.damaged;
      });
}

std::vector<std::size_t> MatchSession::Frame::undamaged_worm_modules() const {
  std::vector<std::size_t> indices;
  const auto &modules = state.worm->view.modules;
  for (std::size_t index = 0; index < modules.size(); ++index) {
    if (!modules[index].damaged)
      indices.push_back(index);
  }
  return indices;
}

void MatchSession::Frame::damage_worm_modules(
    const std::vector<std::size_t> &modules) {
  const auto worm_seat = state.standard->seat_for(Faction::worm).value();
  for (const auto index : modules) {
    auto &module = state.worm->view.modules[index];
    module.damaged = true;
    events.push_back({.kind = EventKind::worm_module_damaged,
                      .actor = worm_seat,
                      .card = {},
                      .module = module.type});
  }
}

CommandStatus
MatchSession::Frame::choose_worm_damage(const ChooseWormDamage &command) {
  auto &view = state.worm->view;
  if (command.modules.size() != view.damage_required)
    return CommandStatus::worm_damage_required;
  auto choices = undamaged_worm_modules();
  for (const auto index : command.modules) {
    const auto found = std::ranges::find(choices, index);
    if (found == choices.end())
      return CommandStatus::worm_damage_required;
    choices.erase(found);
  }
  view.damage_required = 0;
  if (state.damage) {
    state.damage->worm_modules = command.modules;
    advance_damage();
  } else {
    damage_worm_modules(command.modules);
    if (state.immediate_effect)
      advance_immediate_effect();
  }
  return CommandStatus::accepted;
}

std::size_t MatchSession::Frame::worm_notoriety(Seat victim,
                                                std::size_t processes,
                                                std::size_t other_pieces,
                                                bool in_battle) {
  auto &trust = state.worm->view.relationships[seat_index(victim)];
  const bool already_hostile = trust == WormTrust::hostile;
  if (processes)
    trust = WormTrust::hostile;
  if (!in_battle || state.faction_for(state.active) != Faction::worm ||
      trust != WormTrust::hostile)
    return 0;
  return processes + other_pieces - !already_hostile;
}

bool MatchSession::Frame::microsoft_present(NodeId node) const {
  const auto index = node_index(node);
  const auto &setup = *state.standard;
  const auto microsoft = setup.seat_for(Faction::microsoft);
  return microsoft && (state.board[index].occupied_by(*microsoft) ||
                       setup.licenses[index] != 0 ||
                       (setup.microsoft && !setup.headquarters_destroyed &&
                        setup.microsoft->headquarters == node));
}

CommandStatus MatchSession::Frame::worm_action(const WormAction &command,
                                               std::optional<Seat> target) {
  if (const auto *aid = std::get_if<WormAid>(&command))
    return aid_worm(*aid, target);
  if (std::holds_alternative<WormSteal>(command))
    return steal_worm(target);
  if (const auto *terminate = std::get_if<WormTerminate>(&command))
    return terminate_worm(*terminate, target);
  if (target)
    return CommandStatus::invalid_target;
  if (const auto *repair = std::get_if<WormRepair>(&command))
    return repair_worm(*repair);
  if (const auto *salvage = std::get_if<WormSalvage>(&command))
    return salvage_worm(*salvage);
  if (const auto *hideout = std::get_if<WormHideout>(&command))
    return hideout_worm(*hideout);
  return trim_worm(std::get<WormTrim>(command));
}

CommandStatus MatchSession::Frame::aid_worm(const WormAid &command,
                                            std::optional<Seat> target) {
  const auto worm_seat = state.standard->seat_for(Faction::worm).value();
  auto &worm = *state.worm;
  auto &view = worm.view;
  const auto *node = std::get_if<NodeId>(&*view.pawn);
  auto &hand = state.hands[seat_index(worm_seat)];
  const auto card = std::ranges::find(hand, command.card);
  const auto recipient =
      node ? nearby_opponent(worm_seat, *node, target) : std::nullopt;
  if (!recipient || card == hand.end() ||
      command.payment >= view.modules.size())
    return CommandStatus::invalid_worm_action;
  const auto suit = card_by_id(*card).face.suit;
  auto &payment = view.modules[command.payment];
  if ((suit != "Root" && suit != state.map.node(*node).suit) ||
      !payment.ready || payment.damaged)
    return CommandStatus::invalid_worm_action;
  payment.ready = false;
  hand.erase(card);
  const auto recipient_index = seat_index(*recipient);
  state.hands[recipient_index].push_back(command.card);
  if (command.take) {
    const auto index = module_index(*command.take);
    auto &owned = state.compiled_modules[recipient_index];
    if (index >= owned.size() || owned[index] == 0)
      return CommandStatus::invalid_worm_action;
    auto &exhausted = state.exhausted_modules[recipient_index][index];
    if (exhausted == owned[index])
      --exhausted;
    --owned[index];
    view.modules.push_back({*command.take});
  }
  events.push_back({.kind = EventKind::worm_aided,
                    .actor = worm_seat,
                    .card = command.card,
                    .card_viewer = worm_seat,
                    .module = command.take,
                    .affected_seat = recipient});
  auto &trust = view.relationships[recipient_index];
  SeatCounts earned{};
  if (trust == WormTrust::hostile)
    return CommandStatus::accepted;
  if (trust == WormTrust::allied) {
    earned[seat_index(worm_seat)] = 2;
  } else {
    constexpr std::array<std::size_t, 3> points{1, 2, 2};
    const auto level = static_cast<std::size_t>(trust);
    auto &aids = worm.aids[recipient_index];
    if (++aids == level + 1) {
      trust = static_cast<WormTrust>(level + 1);
      aids = 0;
      earned[seat_index(worm_seat)] = points[level];
    }
  }
  score(earned);
  return CommandStatus::accepted;
}

void MatchSession::Frame::repair_worm_module(std::size_t index) {
  const auto worm_seat = state.standard->seat_for(Faction::worm).value();
  auto &module = state.worm->view.modules[index];
  module.damaged = false;
  events.push_back({.kind = EventKind::worm_module_repaired,
                    .actor = worm_seat,
                    .card = {},
                    .module = module.type});
}

CommandStatus MatchSession::Frame::repair_worm(const WormRepair &command) {
  const auto &modules = state.worm->view.modules;
  if (command.module >= modules.size() || !modules[command.module].damaged ||
      !exhaust_worm(M::compiler))
    return CommandStatus::invalid_worm_action;
  repair_worm_module(command.module);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::steal_worm(std::optional<Seat> target) {
  const auto worm_seat = state.standard->seat_for(Faction::worm).value();
  const auto &view = state.worm->view;
  const auto *node = std::get_if<NodeId>(&*view.pawn);
  const auto victim =
      node ? nearby_opponent(worm_seat, *node, target) : std::nullopt;
  if (view.setup->profile != WormProfile::thief || !victim ||
      !exhaust_worm(M::scanner))
    return CommandStatus::invalid_worm_action;
  auto &source = state.hands[seat_index(*victim)];
  if (source.empty())
    return CommandStatus::invalid_worm_action;
  const auto found = source.begin() + bounded_draw(random, source.size());
  const auto card = *found;
  source.erase(found);
  state.hands[seat_index(worm_seat)].push_back(card);
  events.push_back({.kind = EventKind::worm_stole,
                    .actor = worm_seat,
                    .card = card,
                    .card_viewer = worm_seat,
                    .affected_seat = victim});
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::salvage_worm(const WormSalvage &command) {
  const auto worm_seat = state.standard->seat_for(Faction::worm).value();
  const auto &view = state.worm->view;
  const auto *node = std::get_if<NodeId>(&*view.pawn);
  const auto found = std::ranges::find(state.discard, command.card);
  if (view.setup->profile != WormProfile::recycler || !node ||
      found == state.discard.end())
    return CommandStatus::invalid_worm_action;
  const auto suit = card_by_id(*found).face.suit;
  if ((suit != "Root" && suit != state.map.node(*node).suit) ||
      !exhaust_worm(M::scanner))
    return CommandStatus::invalid_worm_action;
  state.discard.erase(found);
  state.hands[seat_index(worm_seat)].push_back(command.card);
  events.push_back({EventKind::worm_salvaged, worm_seat, command.card});
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::hideout_worm(const WormHideout &command) {
  const auto &view = state.worm->view;
  const auto count =
      std::ranges::count(view.modules, true, &WormModule::damaged);
  if (view.setup->profile != WormProfile::ranger ||
      command.modules.size() != std::min<std::size_t>(3, count) ||
      !exhaust_worm(M::scanner))
    return CommandStatus::invalid_worm_action;
  for (const auto index : command.modules) {
    if (index >= view.modules.size() || !view.modules[index].damaged)
      return CommandStatus::invalid_worm_action;
    repair_worm_module(index);
  }
  return end_phase();
}

bool MatchSession::Frame::worm_module_on_track(std::size_t index) const {
  const auto &modules = state.worm->view.modules;
  const auto &module = modules[index];
  if (module.damaged || !module.ready ||
      (module.type != M::cpu && module.type != M::cache &&
       module.type != M::ram))
    return false;
  return std::ranges::count_if(std::span(modules).first(index),
                               [&](const WormModule &prior) {
                                 return prior.type == module.type &&
                                        prior.ready && !prior.damaged;
                               }) < 3;
}

std::size_t MatchSession::Frame::worm_trim_count() const {
  if (!state.worm_actions || !state.worm)
    return 0;
  const auto tracks = worm_ready_track(M::cpu) + worm_ready_track(M::ram) +
                      worm_ready_track(M::cache);
  const auto inventory = state.worm->view.modules.size() - tracks;
  const auto capacity = 6 + 2 * worm_ready_track(M::ram);
  return inventory > capacity ? inventory - capacity : 0;
}

CommandStatus MatchSession::Frame::trim_worm(const WormTrim &command) {
  const auto worm_seat = state.standard->seat_for(Faction::worm).value();
  const auto excess = worm_trim_count();
  if (excess == 0 || command.modules.size() != excess)
    return CommandStatus::worm_trim_required;
  auto indices = command.modules;
  std::ranges::sort(indices, std::greater{});
  auto &modules = state.worm->view.modules;
  if (std::ranges::adjacent_find(indices) != indices.end() ||
      std::ranges::any_of(indices, [&](std::size_t index) {
        return index >= modules.size() || worm_module_on_track(index);
      }))
    return CommandStatus::worm_trim_required;
  for (const auto index : indices) {
    events.push_back({.kind = EventKind::worm_module_removed,
                      .actor = worm_seat,
                      .card = {},
                      .module = modules[index].type});
    modules.erase(modules.begin() + index);
  }
  return CommandStatus::accepted;
}

}  // namespace sudo_game
