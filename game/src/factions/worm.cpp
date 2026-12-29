#include "match/match.hpp"

#include "match/random.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

constexpr std::array<std::string_view, 12> profiles{
    "thief",      "recycler", "ranger", "vagrant", "arbiter",   "saboteur",
    "adventurer", "jumper",   "ronin",  "cheat",   "gladiator", "jailor"};
constexpr std::array<std::string_view, 5> packs{"base", "att", "worm",
                                                "frontiers", "all"};
using M = Module;
constexpr std::array<std::array<M, 4>, profiles.size()> starting_modules{{
    {M::network_interface, M::scanner, M::cpu, M::exploit},
    {M::network_interface, M::scanner, M::ram, M::compiler},
    {M::network_interface, M::scanner, M::debugger, M::exploit},
    {M::cache, M::scanner, M::network_interface, M::count},
    {M::network_interface, M::scanner, M::exploit, M::exploit},
    {M::network_interface, M::network_interface, M::scanner, M::debugger},
    {M::network_interface, M::scanner, M::compiler, M::count},
    {M::cache, M::scanner, M::exploit, M::debugger},
    {M::network_interface, M::network_interface, M::scanner, M::exploit},
    {M::network_interface, M::cpu, M::debugger, M::scanner},
    {M::network_interface, M::scanner, M::compiler, M::count},
    {M::network_interface, M::debugger, M::scanner, M::count},
}};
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

std::span<const Module> worm_starting_modules(WormProfile profile) {
  const auto &modules = starting_modules.at(static_cast<std::size_t>(profile));
  const auto end = std::ranges::find(modules, M::count);
  return std::span{modules}.first(
      static_cast<std::size_t>(end - modules.begin()));
}

std::optional<WormPack> parse_worm_pack(std::string_view name) {
  const auto position = std::ranges::find(packs, name);
  if (position == packs.end())
    return std::nullopt;
  return static_cast<WormPack>(position - packs.begin());
}

std::string_view worm_pack_name(WormPack pack) {
  return packs.at(static_cast<std::size_t>(pack));
}

std::vector<WormProfile> worm_profiles(WormPack pack) {
  std::vector<WormProfile> result{WormProfile::thief, WormProfile::recycler,
                                  WormProfile::ranger};
  const auto first = static_cast<std::size_t>(pack) * 3;
  if (pack == WormPack::all) {
    for (std::size_t index = 3; index < profiles.size(); ++index)
      result.push_back(static_cast<WormProfile>(index));
  } else if (pack != WormPack::base && first < profiles.size()) {
    for (std::size_t index = first; index < first + 3; ++index)
      result.push_back(static_cast<WormProfile>(index));
  }
  return result;
}

bool worm_pack_allows_two(WormPack pack) {
  return pack == WormPack::att || pack == WormPack::all;
}

std::size_t MatchSession::Frame::worm_count() const {
  return std::ranges::count_if(
      state.worms, [](const auto &worm) { return worm.has_value(); });
}

std::optional<Seat> MatchSession::Frame::worm_damage_seat() const {
  for (const auto seat : state.turn_order.participating())
    if (const auto &worm = state.worms[seat_index(seat)];
        worm && worm->view.damage_required)
      return seat;
  return std::nullopt;
}

void MatchSession::Frame::setup_worm(Seat actor, const WormSetup &setup) {
  auto &worm = *state.worms[seat_index(actor)];
  worm.view.setup = setup;
  worm.view.pawn = setup.region;
  for (const auto type : worm_starting_modules(setup.profile))
    worm.view.modules.push_back({.type = type, .starting_module = true});
  if (state.worm_market.empty() &&
      std::ranges::count_if(state.worms, [](const auto &other) {
        return other && other->view.setup;
      }) == 1) {
    state.worm_deck.assign(subroutines.begin(), subroutines.end());
    shuffle(state.worm_deck, random);
    for (int count = 0; count < 3; ++count) {
      state.worm_market.push_back(state.worm_deck.back());
      state.worm_deck.pop_back();
    }
  }
  if (!state.hosts_stocked)
    stock_abandoned_hosts(worm_count() == 2);
  else if (worm_count() == 2 && !state.hosts_double_stocked)
    restock_second_worm();
}

void MatchSession::Frame::stock_abandoned_hosts(bool doubled) {
  if (state.hosts_stocked)
    return;
  std::vector modules{M::ram, M::network_interface, M::compiler, M::exploit};
  if (doubled)
    modules.insert(modules.end(),
                   {M::ram, M::network_interface, M::compiler, M::exploit});
  shuffle(modules, random);
  std::size_t next = 0;
  for (const auto &node : state.map.nodes)
    if (node.abandoned_host)
      for (int count = 0; count < (doubled ? 2 : 1); ++count)
        state.host_modules[node_index(node.id)].push_back(modules.at(next++));
  state.hosts_stocked = true;
  state.hosts_double_stocked = doubled;
}

void MatchSession::Frame::restock_second_worm() {
  std::vector modules{M::ram, M::network_interface, M::compiler, M::exploit};
  for (auto &placed : state.host_modules) {
    modules.insert(modules.end(), placed.begin(), placed.end());
    placed.clear();
  }
  shuffle(modules, random);
  for (const auto &node : state.map.nodes)
    if (node.abandoned_host)
      for (int count = 0; count < 2 && !modules.empty(); ++count) {
        state.host_modules[node_index(node.id)].push_back(modules.back());
        modules.pop_back();
      }
  state.hosts_double_stocked = true;
}

std::optional<Module>
MatchSession::Frame::take_host_module(NodeId node,
                                      std::optional<Module> choice) {
  auto &modules = state.host_modules[node_index(node)];
  auto &slots = state.board[node_index(node)].slots;
  const auto host = std::ranges::find(slots, ExpansionSlot{AbandonedHost{}});
  if (modules.empty() || host == slots.end())
    return std::nullopt;
  const auto selected =
      choice ? std::ranges::find(modules, *choice) : std::prev(modules.end());
  if (selected == modules.end())
    return std::nullopt;
  const auto payload = *selected;
  modules.erase(selected);
  if (modules.empty())
    *host = std::monostate{};
  return payload;
}

void MatchSession::Frame::start_worm_init() {
  auto &view = state.worms[seat_index(state.active)]->view;
  view.hopped = false;
  state.worms[seat_index(state.active)]->aids.fill(0);
  view.refresh_pending = std::ranges::any_of(view.modules, exhausted);
}

std::size_t MatchSession::Frame::worm_ready_track(Seat worm_seat,
                                                  Module type) const {
  return std::min<std::size_t>(
      3, std::ranges::count_if(state.worms[seat_index(worm_seat)]->view.modules,
                               [type](const WormModule &module) {
                                 return module.type == type && module.ready &&
                                        !module.damaged;
                               }));
}

bool MatchSession::Frame::exhaust_worm(Seat worm_seat, Module type) {
  auto &modules = state.worms[seat_index(worm_seat)]->view.modules;
  const auto found =
      std::ranges::find_if(modules, [type](const WormModule &module) {
        return module.type == type && module.ready && !module.damaged;
      });
  if (exhaust_coerced(worm_seat, type))
    return true;
  if (found == modules.end())
    return false;
  found->ready = false;
  return true;
}

CommandStatus
MatchSession::Frame::check_worm_phase(const Command &command) const {
  const auto &worm = state.worms[seat_index(state.active)]->view;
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
  auto &view = state.worms[seat_index(state.active)]->view;
  const auto required =
      std::min<std::size_t>(3 + 2 * worm_ready_track(state.active, M::cpu),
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

CommandStatus MatchSession::Frame::move_worm(Seat worm_seat,
                                             const WormMove &command) {
  auto &view = state.worms[seat_index(worm_seat)]->view;
  if (const auto *node = std::get_if<NodeId>(&command.to);
      node && (node_index(*node) >= state.board.size() ||
               state.bricked_nodes[node_index(*node)]))
    return CommandStatus::move_requires_link;
  if (!state.map.adjacent(*view.pawn, command.to))
    return CommandStatus::move_requires_link;
  if (command.hop) {
    view.hopped = true;
  } else if (const auto *origin = std::get_if<NodeId>(&*view.pawn);
             origin && botnet_lockout(worm_seat, *origin)) {
    return CommandStatus::locked_out;
  } else if (!std::holds_alternative<NodeId>(command.to) ||
             !exhaust_worm(worm_seat, M::network_interface)) {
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
    if (hostile && !exhaust_worm(worm_seat, M::network_interface))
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

CommandStatus MatchSession::Frame::scan_worm(std::optional<Module> choice) {
  const auto worm_seat = state.active;
  auto &worm = *state.worms[seat_index(state.active)];
  const auto *node = std::get_if<NodeId>(&*worm.view.pawn);
  if (!node || tamper_protected(worm_seat, *node))
    return CommandStatus::invalid_worm_action;
  if (state.hosts_double_stocked && !choice) {
    const auto &slots = state.board[node_index(*node)].slots;
    if (std::ranges::find(slots, ExpansionSlot{AbandonedHost{}}) == slots.end())
      return CommandStatus::invalid_worm_action;
    if (!worm_ready(worm_seat, M::scanner))
      return CommandStatus::invalid_worm_action;
    auto options = state.host_modules[node_index(*node)];
    std::erase_if(options, [&](Module type) {
      return std::ranges::any_of(worm.view.modules, [type](const auto &module) {
        return module.host_module && module.type == type;
      });
    });
    if (options.empty())
      return exhaust_worm(worm_seat, M::scanner)
                 ? CommandStatus::accepted
                 : CommandStatus::invalid_worm_action;
    std::ranges::sort(options);
    options.erase(std::unique(options.begin(), options.end()), options.end());
    state.host_choice = HostModulePrompt{*node, worm_seat, std::move(options)};
    return CommandStatus::accepted;
  }
  const auto module = take_host_module(*node, choice);
  if (!module || !exhaust_worm(state.active, M::scanner))
    return CommandStatus::invalid_worm_action;
  worm.view.modules.push_back({.type = *module, .host_module = true});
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
MatchSession::Frame::run_subroutine(const RunSubroutine &command,
                                    const WormImprovise *improvise,
                                    const WormCon *con) {
  const auto worm_seat = state.active;
  auto &worm = *state.worms[seat_index(state.active)];
  const auto *node = std::get_if<NodeId>(&*worm.view.pawn);
  if (!node || command.index >= state.worm_market.size())
    return CommandStatus::invalid_worm_action;
  const auto card = state.worm_market[command.index];
  if (card.suit != state.map.node(*node).suit ||
      ((improvise || con) && worm.used_special))
    return CommandStatus::invalid_worm_action;
  if (improvise) {
    if (worm.view.setup->profile != WormProfile::adventurer ||
        improvise->cost_slot > 1 ||
        improvise->module >= worm.view.modules.size() ||
        !pay_worm_module(worm_seat, improvise->module) ||
        !exhaust_worm(worm_seat, card.cost[1 - improvise->cost_slot]))
      return CommandStatus::invalid_worm_action;
    damage_worm_modules(worm_seat, {improvise->module});
  } else if (con) {
    if (worm.view.setup->profile != WormProfile::cheat ||
        con->modules[0] >= worm.view.modules.size() ||
        con->modules[1] >= worm.view.modules.size() ||
        !pay_worm_module(worm_seat, con->modules[0]) ||
        !pay_worm_module(worm_seat, con->modules[1]))
      return CommandStatus::invalid_worm_action;
  } else if (!exhaust_worm(worm_seat, card.cost[0]) ||
             !exhaust_worm(worm_seat, card.cost[1])) {
    return CommandStatus::invalid_worm_action;
  }
  if (improvise || con)
    worm.used_special = true;
  worm.view.completed.push_back(card);
  events.push_back({.kind = EventKind::subroutine_completed,
                    .actor = worm_seat,
                    .card = {},
                    .subroutine = card});
  if (state.worm_deck.empty()) {
    state.worm_market.erase(state.worm_market.begin() + command.index);
  } else {
    state.worm_market[command.index] = state.worm_deck.back();
    state.worm_deck.pop_back();
  }
  if (con) {
    state.worm_deck.push_back(card);
    shuffle(state.worm_deck, random);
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
  if (con)
    worm.view.completed.pop_back();
  return CommandStatus::accepted;
}

bool MatchSession::Frame::worm_at(Seat worm_seat, NodeId node) const {
  return state.worm_battles && state.worms[seat_index(worm_seat)] &&
         state.worms[seat_index(worm_seat)]->view.pawn == CampusLocation{node};
}

std::size_t MatchSession::Frame::worm_exploits(Seat worm_seat) const {
  return std::ranges::count_if(state.worms[seat_index(worm_seat)]->view.modules,
                               [](const WormModule &module) {
                                 return module.type == M::exploit &&
                                        !module.damaged;
                               });
}

std::vector<std::size_t>
MatchSession::Frame::undamaged_worm_modules(Seat worm_seat) const {
  std::vector<std::size_t> indices;
  const auto &modules = state.worms[seat_index(worm_seat)]->view.modules;
  for (std::size_t index = 0; index < modules.size(); ++index) {
    if (!modules[index].damaged)
      indices.push_back(index);
  }
  return indices;
}

void MatchSession::Frame::damage_worm_modules(
    Seat worm_seat, const std::vector<std::size_t> &modules) {
  for (const auto index : modules) {
    auto &module = state.worms[seat_index(worm_seat)]->view.modules[index];
    module.damaged = true;
    events.push_back({.kind = EventKind::worm_module_damaged,
                      .actor = worm_seat,
                      .card = {},
                      .module = module.type});
  }
}

CommandStatus
MatchSession::Frame::choose_worm_damage(Seat worm_seat,
                                        const ChooseWormDamage &command) {
  auto &view = state.worms[seat_index(worm_seat)]->view;
  if (command.modules.size() != view.damage_required)
    return CommandStatus::worm_damage_required;
  auto choices = undamaged_worm_modules(worm_seat);
  for (const auto index : command.modules) {
    const auto found = std::ranges::find(choices, index);
    if (found == choices.end())
      return CommandStatus::worm_damage_required;
    choices.erase(found);
  }
  view.damage_required = 0;
  if (state.damage) {
    state.damage->worm_modules[seat_index(worm_seat)] = command.modules;
    advance_damage();
  } else {
    damage_worm_modules(worm_seat, command.modules);
    if (state.immediate_effect)
      advance_immediate_effect();
  }
  return CommandStatus::accepted;
}

std::size_t MatchSession::Frame::worm_notoriety(Seat worm_seat, Seat victim,
                                                std::size_t processes,
                                                std::size_t other_pieces,
                                                bool in_battle) {
  auto &trust = state.worms[seat_index(worm_seat)]
                    ->view.relationships[seat_index(victim)];
  const bool already_hostile = trust == WormTrust::hostile;
  if (processes)
    trust = WormTrust::hostile;
  if (!in_battle || state.active != worm_seat || trust != WormTrust::hostile)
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
  if (const auto *trim = std::get_if<WormTrim>(&command))
    return trim_worm(*trim);
  return worm_profile_action(command);
}

CommandStatus MatchSession::Frame::aid_worm(const WormAid &command,
                                            std::optional<Seat> target) {
  const auto worm_seat = state.active;
  auto &worm = *state.worms[seat_index(state.active)];
  auto &view = worm.view;
  const auto *node = std::get_if<NodeId>(&*view.pawn);
  auto &hand = state.hands[seat_index(worm_seat)];
  const auto card = std::ranges::find(hand, command.card);
  const auto recipient =
      node ? nearby_opponent(worm_seat, *node, target) : std::nullopt;
  if (!recipient || card == hand.end())
    return CommandStatus::invalid_worm_action;
  const auto suit = card_by_id(*card).face.suit;
  if ((suit != "Root" && suit != state.map.node(*node).suit) ||
      (command.payment == coerced_worm_payment && worm.coercion &&
       worm.coercion->card == command.card) ||
      !pay_worm_module(worm_seat, command.payment))
    return CommandStatus::invalid_worm_action;
  hand.erase(std::ranges::find(hand, command.card));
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
  const auto worm_seat = state.active;
  auto &module = state.worms[seat_index(state.active)]->view.modules[index];
  module.damaged = false;
  events.push_back({.kind = EventKind::worm_module_repaired,
                    .actor = worm_seat,
                    .card = {},
                    .module = module.type});
}

CommandStatus MatchSession::Frame::repair_worm(const WormRepair &command) {
  const auto &modules = state.worms[seat_index(state.active)]->view.modules;
  if (command.module >= modules.size() || !modules[command.module].damaged ||
      !exhaust_worm(state.active, M::compiler))
    return CommandStatus::invalid_worm_action;
  repair_worm_module(command.module);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::steal_worm(std::optional<Seat> target) {
  const auto worm_seat = state.active;
  const auto &view = state.worms[seat_index(state.active)]->view;
  const auto *node = std::get_if<NodeId>(&*view.pawn);
  const auto victim =
      node ? nearby_opponent(worm_seat, *node, target) : std::nullopt;
  if (view.setup->profile != WormProfile::thief || !victim ||
      !exhaust_worm(state.active, M::scanner))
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
  const auto worm_seat = state.active;
  const auto &view = state.worms[seat_index(state.active)]->view;
  const auto *node = std::get_if<NodeId>(&*view.pawn);
  const auto found = std::ranges::find(state.discard, command.card);
  if (view.setup->profile != WormProfile::recycler || !node ||
      found == state.discard.end())
    return CommandStatus::invalid_worm_action;
  const auto suit = card_by_id(*found).face.suit;
  if ((suit != "Root" && suit != state.map.node(*node).suit) ||
      !exhaust_worm(state.active, M::scanner))
    return CommandStatus::invalid_worm_action;
  state.discard.erase(found);
  state.hands[seat_index(worm_seat)].push_back(command.card);
  events.push_back({EventKind::worm_salvaged, worm_seat, command.card});
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::hideout_worm(const WormHideout &command) {
  const auto &view = state.worms[seat_index(state.active)]->view;
  const auto count =
      std::ranges::count(view.modules, true, &WormModule::damaged);
  if (view.setup->profile != WormProfile::ranger ||
      command.modules.size() != std::min<std::size_t>(3, count) ||
      !exhaust_worm(state.active, M::scanner))
    return CommandStatus::invalid_worm_action;
  for (const auto index : command.modules) {
    if (index >= view.modules.size() || !view.modules[index].damaged)
      return CommandStatus::invalid_worm_action;
    repair_worm_module(index);
  }
  return end_phase();
}

bool MatchSession::Frame::worm_module_on_track(Seat worm_seat,
                                               std::size_t index) const {
  const auto &modules = state.worms[seat_index(worm_seat)]->view.modules;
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

std::size_t MatchSession::Frame::worm_trim_count(Seat worm_seat) const {
  if (!state.worm_actions || !state.worms[seat_index(worm_seat)])
    return 0;
  const auto tracks = worm_ready_track(worm_seat, M::cpu) +
                      worm_ready_track(worm_seat, M::ram) +
                      worm_ready_track(worm_seat, M::cache);
  const auto inventory =
      state.worms[seat_index(worm_seat)]->view.modules.size() - tracks;
  const auto capacity = 6 + 2 * worm_ready_track(worm_seat, M::ram);
  return inventory > capacity ? inventory - capacity : 0;
}

CommandStatus MatchSession::Frame::trim_worm(const WormTrim &command) {
  const auto worm_seat = state.active;
  const auto excess = worm_trim_count(state.active);
  if (excess == 0 || command.modules.size() != excess)
    return CommandStatus::worm_trim_required;
  auto indices = command.modules;
  std::ranges::sort(indices, std::greater{});
  auto &modules = state.worms[seat_index(state.active)]->view.modules;
  if (std::ranges::adjacent_find(indices) != indices.end() ||
      std::ranges::any_of(indices, [&](std::size_t index) {
        return index >= modules.size() ||
               worm_module_on_track(state.active, index);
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

bool MatchSession::Frame::worm_ready(Seat actor, Module type) const {
  const auto &worm = state.worms[seat_index(actor)];
  return worm &&
         ((worm->coercion && worm->coercion->type == type) ||
          std::ranges::any_of(worm->view.modules, [type](const auto &part) {
            return part.type == type && part.ready && !part.damaged;
          }));
}

bool MatchSession::Frame::exhaust_coerced(Seat actor,
                                          std::optional<Module> required) {
  auto &worm = *state.worms[seat_index(actor)];
  const auto *node = std::get_if<NodeId>(&*worm.view.pawn);
  if (!worm.coercion || (required && worm.coercion->type != required) || !node)
    return false;
  const auto suit = card_by_id(worm.coercion->card).face.suit;
  if (suit != "Root" && !state.map.matches(*node, suit))
    return false;
  auto &hand = state.hands[seat_index(actor)];
  const auto card = std::ranges::find(hand, worm.coercion->card);
  if (card == hand.end())
    return false;
  discard_card(*card);
  hand.erase(card);
  worm.coercion.reset();
  worm.coercion_used = true;
  worm.used_special = true;
  return true;
}

void MatchSession::Frame::settle_worm_coercion(Seat actor) {
  auto &worm = state.worms[seat_index(actor)];
  if (!worm || !worm->coercion_used)
    return;
  auto &points = state.scores[seat_index(actor)];
  if (points)
    --points;
  if (state.winner == actor && points < 30)
    state.winner.reset();
  worm->coercion_used = false;
}

bool MatchSession::Frame::pay_worm_module(Seat actor, std::size_t index) {
  if (index == coerced_worm_payment)
    return exhaust_coerced(actor);
  auto &modules = state.worms[seat_index(actor)]->view.modules;
  if (index >= modules.size() || !modules[index].ready ||
      modules[index].damaged)
    return false;
  modules[index].ready = false;
  return true;
}

CommandStatus
MatchSession::Frame::worm_profile_action(const WormAction &command) {
  const auto actor = state.active;
  auto &worm = *state.worms[seat_index(actor)];
  auto &view = worm.view;
  const auto profile = view.setup->profile;
  auto *node = std::get_if<NodeId>(&*view.pawn);
  const auto *jump = std::get_if<WormJump>(&command);
  if (!node && !jump)
    return CommandStatus::invalid_worm_action;
  if (const auto *instigate = std::get_if<WormInstigate>(&command)) {
    if (profile != WormProfile::vagrant ||
        seat_index(instigate->attacker) >= state.turn_order.count ||
        seat_index(instigate->defender) >= state.turn_order.count ||
        !can_take_battle(instigate->attacker, *node, instigate->defender) ||
        !exhaust_worm(actor, M::scanner))
      return CommandStatus::invalid_worm_action;
    if (state.worms[seat_index(instigate->attacker)] &&
        !exhaust_worm(instigate->attacker, M::exploit))
      return CommandStatus::invalid_worm_action;
    return start_battle(instigate->attacker, *node, instigate->defender, actor);
  }
  if (std::holds_alternative<WormBrick>(command)) {
    if (profile != WormProfile::saboteur ||
        state.bricked_nodes[node_index(*node)] ||
        tamper_protected(actor, *node))
      return CommandStatus::invalid_worm_action;
    const auto scanner =
        std::ranges::find_if(view.modules, [](const auto &part) {
          return part.type == M::scanner && part.ready && !part.damaged;
        });
    if (scanner == view.modules.end())
      return CommandStatus::invalid_worm_action;
    view.modules.erase(scanner);
    state.bricked_nodes.set(node_index(*node));
    remove_enemy_node_pieces(actor, std::span{node, 1}, {});
    return CommandStatus::accepted;
  }
  if (const auto *improvise = std::get_if<WormImprovise>(&command))
    return run_subroutine({improvise->subroutine, improvise->draw}, improvise);
  if (const auto *con = std::get_if<WormCon>(&command))
    return run_subroutine({con->subroutine, con->draw}, nullptr, con);
  if (jump) {
    const auto index = node_index(jump->to);
    if (profile != WormProfile::jumper || index >= state.board.size() ||
        (node && jump->to == *node) || state.bricked_nodes[index] ||
        (node && botnet_lockout(actor, *node)) ||
        !exhaust_worm(actor, M::scanner))
      return CommandStatus::invalid_worm_action;
    view.pawn = jump->to;
    events.push_back({.kind = EventKind::worm_moved,
                      .actor = actor,
                      .card = {},
                      .location = jump->to});
    queue_movement_effects(actor, jump->to);
    return CommandStatus::accepted;
  }
  if (const auto *duel = std::get_if<WormDuel>(&command)) {
    if (profile != WormProfile::gladiator || duel->victim == actor ||
        seat_index(duel->victim) >= state.turn_order.count ||
        tamper_protected(actor, *node) || duel->module >= view.modules.size())
      return CommandStatus::invalid_worm_action;
    const auto site = *node;
    auto &count =
        state.board[node_index(site)].processes[seat_index(duel->victim)];
    if (!count || !pay_worm_module(actor, duel->module))
      return CommandStatus::invalid_worm_action;
    damage_worm_modules(actor, {duel->module});
    --count;
    events.push_back({.kind = EventKind::pieces_removed,
                      .actor = duel->victim,
                      .card = {},
                      .battle_node = site,
                      .amount = 1});
    if (!state.deck.empty())
      draw(actor);
    if (state.faction_for(duel->victim) == Faction::microsoft)
      queue_restore(site, 1);
    else
      collect_crash_dump(duel->victim, 1);
    return CommandStatus::accepted;
  }
  if (const auto *coerce = std::get_if<WormCoerce>(&command)) {
    const auto &hand = state.hands[seat_index(actor)];
    if (profile != WormProfile::jailor || worm.used_special || worm.coercion ||
        coerce->type >= M::count ||
        std::ranges::find(hand, coerce->card) == hand.end())
      return CommandStatus::invalid_worm_action;
    const auto suit = card_by_id(coerce->card).face.suit;
    if (suit != "Root" && !state.map.matches(*node, suit))
      return CommandStatus::invalid_worm_action;
    worm.coercion = *coerce;
    return CommandStatus::accepted;
  }
  return CommandStatus::invalid_worm_action;
}

bool MatchSession::Frame::offer_protector(const BattlePrompt &battle) {
  if (battle.protector_offered)
    return false;
  for (const auto seat : state.turn_order.participating()) {
    if (seat == battle.attacker || seat == battle.defender ||
        !worm_at(seat, battle.node) ||
        state.worms[seat_index(seat)]->view.setup->profile !=
            WormProfile::arbiter)
      continue;
    state.worm_battle = PendingWormBattle{
        {WormBattleAbility::protector, battle.defender, seat}, battle};
    return true;
  }
  return false;
}

bool MatchSession::Frame::offer_swift_strike(const BattlePrompt &battle,
                                             std::array<std::size_t, 2> rolls,
                                             const BattleModifiers &modifiers) {
  for (const auto seat : {battle.attacker, battle.defender}) {
    if (battle.swift_offered[seat_index(seat)] || !worm_at(seat, battle.node) ||
        state.worms[seat_index(seat)]->view.setup->profile !=
            WormProfile::ronin ||
        !worm_ready(seat, M::exploit))
      continue;
    state.worm_battle =
        PendingWormBattle{{WormBattleAbility::swift_strike, seat, seat, rolls},
                          battle,
                          rolls,
                          modifiers};
    return true;
  }
  return false;
}

CommandStatus MatchSession::Frame::respond_to_worm_battle(
    const WormBattleResponse &response) {
  auto pending = *state.worm_battle;
  state.worm_battle.reset();
  auto &battle = pending.battle;
  const auto seat = pending.choice.worm;
  if (pending.choice.ability == WormBattleAbility::protector) {
    battle.protector_offered = true;
    if (response.accept) {
      battle.protector = seat;
      SeatCounts points{};
      points[seat_index(seat)] = 1;
      score(points);
      if (state.winner)
        return CommandStatus::accepted;
    }
    offer_before_roll(battle);
  } else {
    battle.swift_offered[seat_index(seat)] = true;
    if (response.accept) {
      if (!exhaust_worm(seat, M::exploit))
        return CommandStatus::invalid_worm_action;
      battle.swift_hits[seat_index(seat)] = true;
    }
    resolve_rolled_battle(battle, pending.rolls, pending.modifiers);
  }
  return CommandStatus::accepted;
}

void MatchSession::Frame::offer_swarm_host(Seat actor) {
  while (!state.swarm_host_choices.empty()) {
    const auto node = state.swarm_host_choices.front();
    auto options = state.host_modules[node_index(node)];
    if (std::ranges::find(state.board[node_index(node)].slots,
                          ExpansionSlot{AbandonedHost{}}) ==
        state.board[node_index(node)].slots.end())
      options.clear();
    std::erase_if(options, [&](Module type) {
      const auto &swarm = *state.swarm;
      return (swarm.host_acquired[module_index(type)] &&
              (std::ranges::find(swarm.command, type) != swarm.command.end() ||
               std::ranges::find(swarm.capacity, type) !=
                   swarm.capacity.end())) ||
             std::ranges::find(swarm.pending_modules, type) !=
                 swarm.pending_modules.end();
    });
    if (!options.empty()) {
      std::ranges::sort(options);
      options.erase(std::unique(options.begin(), options.end()), options.end());
      state.host_choice = HostModulePrompt{node, actor, std::move(options)};
      return;
    }
    state.swarm_host_choices.erase(state.swarm_host_choices.begin());
  }
}

CommandStatus
MatchSession::Frame::choose_host_module(Seat actor,
                                        const ChooseHostModule &choice) {
  const auto prompt = *state.host_choice;
  if (choice.type != M::count &&
      std::ranges::find(prompt.options, choice.type) == prompt.options.end())
    return CommandStatus::invalid_worm_action;
  state.host_choice.reset();
  if (state.worms[seat_index(actor)]) {
    if (choice.type == M::count)
      return exhaust_worm(actor, M::scanner)
                 ? CommandStatus::accepted
                 : CommandStatus::invalid_worm_action;
    return scan_worm(choice.type);
  }
  if (choice.type != M::count) {
    const auto module = take_host_module(prompt.node, choice.type);
    if (!module)
      return CommandStatus::invalid_worm_action;
    state.swarm->host_acquired[module_index(*module)] = true;
    gain_swarm_module(actor, *module);
  }
  state.swarm_host_choices.erase(state.swarm_host_choices.begin());
  offer_swarm_host(actor);
  if (!state.host_choice && !state.winner)
    roll_swarm_overload(actor);
  return CommandStatus::accepted;
}

}  // namespace sudo_game
