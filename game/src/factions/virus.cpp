#include "match/match.hpp"

#include "match/random.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

constexpr std::array<std::string_view, 3> suits{"Compute", "Storage",
                                                "Network"};
constexpr std::array<std::size_t, 5> host_points{0, 2, 2, 3, 4};

bool is_infected(const ExpansionSlot &slot) {
  const auto *service = std::get_if<Service>(&slot);
  return service && service->type == ServiceType::infected_host;
}

}  // namespace

std::optional<VirusSuit> parse_virus_suit(std::string_view name) {
  const auto found = std::ranges::find(suits, name);
  if (found == suits.end())
    return std::nullopt;
  return static_cast<VirusSuit>(found - suits.begin());
}

std::string_view virus_suit_name(VirusSuit suit) {
  return suits.at(static_cast<std::size_t>(suit));
}

void MatchSession::Frame::discard_card(CardId card) {
  if (const auto effect = card_by_id(card).effect;
      effect && effect->effect == Effect::crash_dumps)
    state.crash_dump_processes.fill(0);
  if (state.spacex && card_by_id(card).face.suit == "Orbital") {
    if (card_by_id(card).monopoly)
      state.available_monopolies.push_back(card);
    else
      state.spacex->constellation.push_back(card);
    return;
  }
  if (state.virus)
    state.virus->log.push_back(card);
  else
    discard_to_board(card);
}

void MatchSession::Frame::discard_to_board(CardId card) {
  if (card_by_id(card).monopoly)
    state.available_monopolies.push_back(card);
  else
    state.discard.push_back(card);
}

void MatchSession::Frame::start_virus_init() {
  const auto virus_seat = state.standard->seat_for(Faction::virus).value();
  auto &virus = *state.virus;
  virus.scored.fill(false);
  virus.sync_drew = false;
  std::array<std::size_t, suits.size()> counts{};
  for (const auto card : virus.log) {
    if (const auto suit = parse_virus_suit(card_by_id(card).face.suit))
      ++counts[static_cast<std::size_t>(*suit)];
  }
  const auto highest = std::ranges::max_element(counts);
  const auto target = static_cast<VirusSuit>(highest - counts.begin());
  virus.exposed =
      std::ranges::count(counts, *highest) != 1 || target == virus.target;
  if (!virus.exposed)
    virus.target = target;
  events.push_back({.kind = EventKind::virus_targeted,
                    .actor = virus_seat,
                    .card = {},
                    .amount = virus.exposed,
                    .target = virus.target});
  for (const auto card : virus.log)
    discard_to_board(card);
  virus.log.clear();
  refill_deck();
}

void MatchSession::Frame::return_virus_reveals() {
  const auto virus_seat = state.standard->seat_for(Faction::virus).value();
  auto &revealed = state.virus->revealed;
  auto &hand = state.hands[seat_index(virus_seat)];
  hand.insert(hand.end(), revealed.begin(), revealed.end());
  revealed.clear();
}

std::size_t MatchSession::Frame::virus_reserve() const {
  const auto virus_seat = state.standard->seat_for(Faction::virus).value();
  auto reserve = std::size_t{25} - state.virus->samples -
                 state.crash_dump_processes[seat_index(virus_seat)] -
                 att_reserved(virus_seat) - held_as_asset(virus_seat);
  for (const auto &node : state.board)
    reserve -= node.processes[seat_index(virus_seat)];
  return reserve;
}

std::array<std::size_t, 3> MatchSession::Frame::virus_hosts() const {
  std::array<std::size_t, 3> result{};
  for (const auto &node : state.map.nodes) {
    const auto suit = *parse_virus_suit(node.suit);
    result[static_cast<std::size_t>(suit)] += std::ranges::count_if(
        state.board[node_index(node.id)].slots, is_infected);
  }
  return result;
}

VirusView MatchSession::Frame::view_virus() const {
  const auto &virus = *state.virus;
  VirusView view{.target = virus.target,
                 .exposed = virus.exposed,
                 .sync_drew = virus.sync_drew,
                 .samples = virus.samples,
                 .reserve = virus_reserve(),
                 .hosts = virus_hosts(),
                 .log = {},
                 .revealed = {}};
  for (const auto card : virus.log)
    view.log.push_back(card_by_id(card));
  for (const auto card : virus.revealed)
    view.revealed.push_back(card_by_id(card));
  return view;
}

bool MatchSession::Frame::place_virus_host(NodeId node) {
  const auto virus_seat = state.standard->seat_for(Faction::virus).value();
  const auto suit = *parse_virus_suit(state.map.node(node).suit);
  if (!can_place_at(virus_seat, node) ||
      virus_hosts()[static_cast<std::size_t>(suit)] >= host_points.size())
    return false;
  const auto slots = std::span(state.board[node_index(node)].slots)
                         .first(state.map.node(node).expansion_slots);
  const auto free = std::ranges::find(slots, ExpansionSlot{std::monostate{}});
  if (free == slots.end())
    return false;
  *free = Service{virus_seat, ServiceType::infected_host};
  events.push_back({.kind = EventKind::service_built,
                    .actor = virus_seat,
                    .card = {},
                    .battle_node = node,
                    .service = ServiceType::infected_host});
  return true;
}

void MatchSession::Frame::lose_virus_host() {
  const auto virus_seat = state.standard->seat_for(Faction::virus).value();
  auto &hand = state.hands[seat_index(virus_seat)];
  if (hand.empty())
    return;
  const auto found = hand.begin() + bounded_draw(random, hand.size());
  discard_card(*found);
  events.push_back({EventKind::discarded, virus_seat, *found});
  hand.erase(found);
  refill_deck();
}

CommandStatus
MatchSession::Frame::check_virus_phase(const Command &command) const {
  const auto &virus = *state.virus;
  const auto phase = state.turn->phase;
  if (const auto *action = std::get_if<VirusAction>(&command)) {
    return phase == (std::holds_alternative<VirusRun>(*action) ? Phase::run
                                                               : Phase::init)
               ? CommandStatus::accepted
               : CommandStatus::wrong_phase;
  }
  if (phase != Phase::sync)
    return CommandStatus::wrong_phase;
  if (!virus.sync_drew && std::holds_alternative<CompileModule>(command))
    return CommandStatus::accepted;
  if (virus.sync_drew && std::holds_alternative<DiscardCard>(command) &&
      state.hands[seat_index(state.active)].size() > 5)
    return CommandStatus::accepted;
  return CommandStatus::wrong_phase;
}

CommandStatus MatchSession::Frame::virus_action(const VirusAction &command,
                                                std::optional<Seat> target) {
  if (const auto *raid = std::get_if<VirusRaid>(&command))
    return virus_raid(*raid, target);
  if (const auto *convert = std::get_if<VirusConvert>(&command))
    return virus_convert(*convert, target);
  if (target)
    return CommandStatus::invalid_target;
  if (const auto *action = std::get_if<VirusRun>(&command))
    return virus_run(*action);
  return virus_replace(std::get<VirusReplace>(command));
}

CommandStatus MatchSession::Frame::virus_run(const VirusRun &command) {
  const auto virus_seat = state.standard->seat_for(Faction::virus).value();
  auto &virus = *state.virus;
  auto &hand = state.hands[seat_index(virus_seat)];
  const auto card = std::ranges::find(hand, command.card);
  if (card == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto face = action_suit(virus_seat, *card);
  const auto suit = parse_virus_suit(face);
  if (command.kind == VirusRunKind::store) {
    if (command.node || face != "Root" || virus_reserve() == 0)
      return CommandStatus::invalid_virus_action;
    ++virus.samples;
    events.push_back({.kind = EventKind::virus_sampled,
                      .actor = virus_seat,
                      .card = {},
                      .amount = 1});
  } else if (command.kind == VirusRunKind::score) {
    if (!suit)
      return CommandStatus::invalid_virus_action;
    const auto index = static_cast<std::size_t>(*suit);
    const auto hosts = virus_hosts()[index];
    if (command.node || hosts == 0 || virus.scored[index])
      return CommandStatus::invalid_virus_action;
    virus.scored[index] = true;
    SeatCounts points{};
    points[seat_index(virus_seat)] = host_points[hosts - 1];
    score(points);
  } else {
    if (!command.node || node_index(*command.node) >= state.board.size() ||
        !state.map.matches(*command.node, face) ||
        !can_place_at(virus_seat, *command.node))
      return CommandStatus::invalid_virus_action;
    auto &node = state.board[node_index(*command.node)];
    if (command.kind == VirusRunKind::infect) {
      if (!rules_at(virus_seat, *command.node) ||
          !place_virus_host(*command.node))
        return CommandStatus::invalid_virus_action;
    } else if (command.kind == VirusRunKind::replicate &&
               virus_reserve() != 0) {
      ++node.processes[seat_index(virus_seat)];
      events.push_back({.kind = EventKind::processes_recruited,
                        .actor = virus_seat,
                        .card = {},
                        .battle_node = *command.node,
                        .amount = 1});
    } else {
      return CommandStatus::invalid_virus_action;
    }
  }
  events.push_back({EventKind::virus_revealed, virus_seat, *card});
  if (command.kind == VirusRunKind::score)
    discard_card(*card);
  else
    virus.revealed.push_back(*card);
  hand.erase(card);
  refill_deck();
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::virus_raid(const VirusRaid &command,
                                              std::optional<Seat> defender) {
  const auto virus_seat = state.standard->seat_for(Faction::virus).value();
  auto &virus = *state.virus;
  const auto cost = virus.exposed ? 1U : 2U;
  if (node_index(command.source) >= state.board.size() ||
      state.map.node(command.source).suit != virus_suit_name(virus.target) ||
      virus.samples < cost || (!command.move && !command.battle) ||
      (defender && !command.battle))
    return CommandStatus::invalid_virus_action;
  auto target = command.source;
  if (command.move) {
    if (command.move->from != command.source ||
        move(virus_seat, *command.move) != CommandStatus::accepted)
      return CommandStatus::invalid_virus_action;
    target = command.move->to;
  }
  if (command.battle) {
    if (!can_start_battle(virus_seat, target, defender))
      return CommandStatus::invalid_virus_action;
    if (!state.movement_effects.empty()) {
      state.movement_effects.back().continuation = StartBattle{target};
      state.movement_effects.back().continuation_target = defender;
    } else {
      start_battle(virus_seat, target, defender);
    }
  }
  virus.samples -= cost;
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::virus_convert(const VirusConvert &command,
                                                 std::optional<Seat> target) {
  const auto virus_seat = state.standard->seat_for(Faction::virus).value();
  auto &virus = *state.virus;
  const auto cost = virus.exposed ? 1U : 2U;
  if (node_index(command.node) >= state.board.size() ||
      state.map.node(command.node).suit != virus_suit_name(virus.target) ||
      virus.samples < cost || !can_place_at(virus_seat, command.node))
    return CommandStatus::invalid_virus_action;
  auto &node = state.board[node_index(command.node)];
  std::optional<Seat> victim;
  for (const auto seat : state.turn_order.participating()) {
    if (seat == virus_seat || (target && target != seat) ||
        node.processes[seat_index(seat)] == 0)
      continue;
    if (victim)
      return CommandStatus::invalid_virus_action;
    victim = seat;
  }
  if (!victim)
    return CommandStatus::invalid_virus_action;
  virus.samples -= cost;
  --node.processes[seat_index(*victim)];
  ++node.processes[seat_index(virus_seat)];
  events.push_back({.kind = EventKind::processes_recruited,
                    .actor = virus_seat,
                    .card = {},
                    .battle_node = command.node,
                    .amount = 1});
  if (state.faction_for(*victim) == Faction::microsoft)
    queue_restore(command.node, 1, {}, true);
  return CommandStatus::accepted;
}

}  // namespace sudo_game
