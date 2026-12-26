#include "match/match.hpp"
#include <numeric>

#include "match/random.hpp"

#include <algorithm>

namespace sudo_game {

void MatchSession::Frame::deal_starting_cards(std::size_t count) {
  auto seat = state.active;
  for (std::size_t player = 0; player < state.turn_order.count; ++player) {
    for (std::size_t index = 0; index < count; ++index)
      draw(seat);
    seat = state.turn_order.next(seat);
  }
}

void MatchSession::Frame::draft_landmarks(std::size_t count, bool relocate) {
  std::vector<LandmarkKind> available;
  for (std::size_t i = 0; i < static_cast<std::size_t>(LandmarkKind::count);
       ++i) {
    const auto kind = static_cast<LandmarkKind>(i);
    if (!state.map.landmark(kind) || relocate)
      available.push_back(kind);
  }
  shuffle(available, random);
  available.resize(count);
  state.landmark_setup = LandmarkSetup{state.turn_order.previous(state.active),
                                       std::move(available)};
}

CommandStatus
MatchSession::Frame::place_landmark(const PlaceLandmark &command) {
  auto &setup = *state.landmark_setup;
  const auto kind = setup.pending.back();
  if (!state.map.place_landmark(kind, command.node,
                                state.map.landmark(kind).has_value()))
    return CommandStatus::invalid_landmark;
  events.push_back({.kind = EventKind::landmark_placed,
                    .actor = setup.placer,
                    .card = {},
                    .battle_node = command.node,
                    .landmark = kind});
  setup.pending.pop_back();
  setup.placer = state.turn_order.previous(setup.placer);
  if (setup.pending.empty()) {
    state.landmark_setup.reset();
    deal_starting_cards(5);
    begin_faction_draft();
  }
  return CommandStatus::accepted;
}

bool MatchSession::Frame::faction_present(Seat actor, NodeId node) const {
  const auto index = node_index(node);
  if (index >= state.board.size())
    return false;
  const auto faction = state.faction_for(actor);
  if (faction == Faction::microsoft)
    return microsoft_present(node);
  if (worm_faction(faction) && worm_at(actor, node))
    return true;
  if (faction == Faction::bears &&
      (bears_cells_at(actor, node) || state.bears->persistence[index]))
    return true;
  if (faction == Faction::crowdstrike && state.crowdstrike &&
      state.crowdstrike->endpoints[index] != EndpointMode::none)
    return true;
  if (faction == Faction::spacex &&
      state.map.stations[index] != GroundStation::none)
    return true;
  if (faction == Faction::scale && scale_samples_at(node))
    return true;
  if (swarm_at(actor, node) || (faction == Faction::swarm && state.swarm &&
                                state.swarm->overloads[index]))
    return true;
  if (faction == Faction::botnet && state.botnet &&
      state.botnet->payloads[index])
    return true;
  if (faction == Faction::att && state.att && state.att->exchanges[index])
    return true;
  if (faction == Faction::aws && state.aws && state.aws->gateways[index])
    return true;
  if (faction == Faction::gnu && state.gnu && state.gnu->adopted[index])
    return true;
  return state.board[index].occupied_by(actor);
}

std::optional<Seat>
MatchSession::Frame::nearby_opponent(Seat actor, NodeId node,
                                     std::optional<Seat> chosen) const {
  std::optional<Seat> result;
  for (const auto seat : state.turn_order.participating()) {
    if (seat == actor || (chosen && chosen != seat) ||
        !faction_present(seat, node))
      continue;
    if (result)
      return std::nullopt;
    result = seat;
  }
  return result;
}

std::optional<Seat>
MatchSession::Frame::chosen_opponent(Seat actor,
                                     std::optional<Seat> chosen) const {
  if (chosen)
    return chosen;
  if (state.turn_order.count == 2)
    return state.turn_order.next(actor);
  return std::nullopt;
}

std::size_t MatchSession::Frame::available_processes(Seat actor) const {
  const auto faction = state.faction_for(actor).value_or(
      actor == Seat::one ? Faction::microsoft : Faction::ibm);
  if (faction == Faction::gnu)
    return gnu_reserve();
  if (faction == Faction::aws)
    return aws_reserve(actor);
  if (worm_faction(faction))
    return 0;
  if (faction == Faction::virus)
    return virus_reserve();
  return process_reserve(state.board, actor, faction) -
         state.crash_dump_processes[seat_index(actor)] - att_reserved(actor) -
         (faction == Faction::crowdstrike ? state.crowdstrike->reserves : 0) -
         held_as_asset(actor) -
         (faction == Faction::bears
              ? std::accumulate(state.bears->operators.begin(),
                                state.bears->operators.end(), std::size_t{})
              : 0);
}

CommandStatus MatchSession::Frame::use_landmark(Seat actor,
                                                const UseLandmark &command,
                                                std::optional<Seat> defender) {
  const auto kind = command.kind;
  if (defender && kind != LandmarkKind::network_hub)
    return CommandStatus::invalid_target;
  if (kind != LandmarkKind::black_market && kind != LandmarkKind::network_hub &&
      kind != LandmarkKind::peering_hub)
    return CommandStatus::invalid_landmark;
  const auto site = state.map.landmark(kind);
  auto &used = state.used_landmarks[static_cast<std::size_t>(kind)];
  if (!site || used)
    return CommandStatus::invalid_landmark;
  if (kind == LandmarkKind::black_market) {
    if (!faction_present(actor, *site) || command.cards.size() != 2 ||
        command.target)
      return CommandStatus::invalid_landmark;
  } else if (kind == LandmarkKind::network_hub) {
    if (command.cards.size() != 1 || command.target ||
        !can_place_at(actor, *site))
      return CommandStatus::invalid_landmark;
  } else {
    if (command.cards.size() != 1 || !command.target ||
        !state.map.link_is_open(*site, *command.target) ||
        !rules_at(actor, *site) || !can_place_at(actor, *command.target))
      return CommandStatus::invalid_landmark;
  }
  if (kind != LandmarkKind::black_market && available_processes(actor) == 0)
    return CommandStatus::invalid_landmark;

  auto &hand = state.hands[seat_index(actor)];
  for (const auto card : command.cards) {
    const auto found = std::ranges::find(hand, card);
    if (found == hand.end())
      return CommandStatus::card_not_in_hand;
    const auto suit = action_suit(actor, card);
    const auto target = command.target.value_or(*site);
    if (suit != "Root" && !state.map.matches(target, suit))
      return CommandStatus::invalid_landmark;
    hand.erase(found);
    discard_card(card);
    events.push_back({EventKind::discarded, actor, card});
  }
  refill_deck();
  used = true;
  events.push_back({.kind = EventKind::landmark_used,
                    .actor = actor,
                    .card = {},
                    .battle_node = site,
                    .landmark = kind});
  if (kind == LandmarkKind::black_market) {
    for (int count = 0; count < 2 && !state.deck.empty(); ++count)
      draw(actor);
  } else if (kind == LandmarkKind::peering_hub) {
    ++state.board[node_index(*command.target)].processes[seat_index(actor)];
  } else {
    const auto count =
        std::ranges::count_if(state.map.nodes, [&](const CampusNode &node) {
          return node.id != *site && state.map.matches(node.id, "Network") &&
                 faction_present(actor, node.id);
        });
    auto &node = state.board[node_index(*site)];
    node.processes[seat_index(actor)] +=
        std::min(available_processes(actor), static_cast<std::size_t>(count));
    if (defender || can_take_battle(actor, *site)) {
      const auto status = take_card_action(actor, StartBattle{*site}, defender);
      if (status != CommandStatus::accepted)
        return status;
    }
  }
  return CommandStatus::accepted;
}

}  // namespace sudo_game
