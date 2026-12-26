#include "match/match.hpp"

#include <algorithm>
#include <numeric>

namespace sudo_game {
namespace {

std::size_t count_service(const NodeState &node, ServiceType type) {
  return std::ranges::count_if(node.slots, [type](const auto &slot) {
    const auto *service = std::get_if<Service>(&slot);
    return service && service->type == type;
  });
}

template <typename CanPlace>
std::optional<std::array<std::size_t, campus_node_count>>
placement_plan(const CampusBoard &board, ServiceType service,
               std::size_t reserve, const std::vector<NodeId> &chosen,
               CanPlace can_place) {
  std::array<std::size_t, campus_node_count> capacity{};
  for (std::size_t index = 0; index < board.size(); ++index) {
    if (can_place(static_cast<NodeId>(index)))
      capacity[index] = count_service(board[index], service);
  }
  const auto total =
      std::accumulate(capacity.begin(), capacity.end(), std::size_t{});
  if (chosen.empty() && total <= reserve)
    return capacity;
  if (chosen.size() != std::min(total, reserve))
    return std::nullopt;
  std::array<std::size_t, campus_node_count> plan{};
  for (const auto node : chosen) {
    const auto index = node_index(node);
    if (index >= board.size() || ++plan[index] > capacity[index])
      return std::nullopt;
  }
  return plan;
}

}  // namespace

std::optional<MicrosoftBuildQuote>
microsoft_build_quote(ServiceType service, std::size_t remaining) {
  constexpr std::array<std::size_t, microsoft_service_track_size> costs{
      0, 1, 2, 3, 3, 4};
  constexpr std::array<std::array<std::size_t, microsoft_service_track_size>, 4>
      points{{
          {0, 2, 2, 3, 4, 5},
          {},
          {0, 1, 2, 3, 4, 5},
          {0, 1, 2, 3, 3, 4},
      }};
  const auto type = static_cast<std::size_t>(service);
  if (type >= points.size() || service == ServiceType::mainframe ||
      remaining == 0 || remaining > costs.size())
    return std::nullopt;
  const auto index = costs.size() - remaining;
  return MicrosoftBuildQuote{costs[index], points[type][index]};
}

std::array<bool, campus_node_count>
MatchSession::Frame::ruled_network(NodeId origin, Seat actor) const {
  std::array<bool, campus_node_count> reachable{};
  std::vector<NodeId> frontier{origin};
  reachable[node_index(origin)] = true;
  for (std::size_t index = 0; index < frontier.size(); ++index) {
    const auto current = frontier[index];
    for (const auto &node : state.map.nodes) {
      if (!reachable[node_index(node.id)] &&
          state.map.link_is_open(current, node.id) &&
          rules_at(actor, node.id)) {
        reachable[node_index(node.id)] = true;
        frontier.push_back(node.id);
      }
    }
  }
  return reachable;
}

CommandStatus MatchSession::Frame::build(Seat actor,
                                         const BuildService &command) {
  const auto type = static_cast<std::size_t>(command.service);
  const auto index = node_index(command.node);
  auto &standard = *state.standard;
  if (type >= standard.service_tracks.size() || index >= state.board.size())
    return CommandStatus::invalid_build;

  auto &node = state.board[index];
  auto &pieces = standard.service_tracks[type];
  const auto quote = microsoft_build_quote(command.service, pieces);
  if (!quote || !can_place_at(actor, command.node) ||
      !rules_at(actor, command.node))
    return CommandStatus::invalid_build;

  const auto slots =
      std::span(node.slots).first(state.map.node(command.node).expansion_slots);
  const auto free = std::ranges::find_if(slots, [](const auto &slot) {
    return std::holds_alternative<std::monostate>(slot);
  });
  if (free == slots.end() || command.payments.size() != quote->licenses)
    return CommandStatus::invalid_build;

  const auto reachable = ruled_network(command.node, actor);
  auto licenses = standard.licenses;
  for (const auto payment : command.payments) {
    const auto node_index_value = node_index(payment);
    if (node_index_value >= reachable.size() || !reachable[node_index_value] ||
        licenses[node_index_value] == 0)
      return CommandStatus::invalid_build;
    --licenses[node_index_value];
  }
  standard.licenses = licenses;
  standard.license_supply += command.payments.size();
  *free = Service{actor, command.service};
  --pieces;
  const auto earned = quote->points;
  SeatCounts awards{};
  awards[seat_index(actor)] = earned;
  score(awards);
  events.push_back({.kind = EventKind::service_built,
                    .actor = actor,
                    .card = {},
                    .battle_node = command.node,
                    .service = command.service,
                    .amount = earned,
                    .payment_sites = command.payments});
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::issue_license(Seat actor,
                                                 const IssueLicense &command) {
  auto &standard = *state.standard;
  const auto index = node_index(command.node);
  if (!can_place_at(actor, command.node) || standard.license_supply == 0 ||
      count_service(state.board[index], ServiceType::license_generator) == 0)
    return CommandStatus::invalid_license;

  auto &hand = state.hands[seat_index(actor)];
  const auto card = std::ranges::find(hand, command.card);
  if (card == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto suit = action_suit(actor, *card);
  if (suit != "Root" && !state.map.matches(command.node, suit))
    return CommandStatus::invalid_license;

  --standard.license_supply;
  ++standard.licenses[index];
  discard_card(*card);
  events.push_back({.kind = EventKind::license_issued,
                    .actor = actor,
                    .card = *card,
                    .battle_node = command.node});
  hand.erase(card);
  refill_deck();
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::roll_out(Seat actor,
                                            const RollOut &command) {
  if (state.turn->rolled_out)
    return CommandStatus::invalid_roll_out;
  const auto plan = placement_plan(
      state.board, ServiceType::deployment_server, available_processes(actor),
      command.nodes, [&](NodeId node) { return can_place_at(actor, node); });
  if (!plan)
    return CommandStatus::invalid_roll_out;
  for (std::size_t index = 0; index < plan->size(); ++index) {
    state.board[index].processes[seat_index(actor)] += (*plan)[index];
    if ((*plan)[index] != 0) {
      events.push_back({.kind = EventKind::processes_recruited,
                        .actor = actor,
                        .card = {},
                        .battle_node = static_cast<NodeId>(index),
                        .amount = (*plan)[index]});
    }
  }
  state.turn->rolled_out = true;
  return CommandStatus::accepted;
}

bool MatchSession::Frame::place_init_licenses(
    const PlaceInitLicenses &command) {
  auto &standard = *state.standard;
  const auto plan =
      placement_plan(state.board, ServiceType::license_generator,
                     standard.license_supply, command.nodes, [&](NodeId node) {
                       return can_place_at(state.active, node);
                     });
  if (!plan)
    return false;
  for (std::size_t index = 0; index < plan->size(); ++index) {
    const auto count = (*plan)[index];
    if (count == 0)
      continue;
    standard.licenses[index] += count;
    standard.license_supply -= count;
    events.push_back({.kind = EventKind::init_licenses_placed,
                      .actor = state.active,
                      .card = {},
                      .battle_node = static_cast<NodeId>(index),
                      .amount = count});
  }
  state.turn->awaiting_licenses = false;
  return true;
}

bool MatchSession::Frame::queue_restore(
    NodeId node, std::size_t count,
    std::optional<InterruptContinuation> continuation, bool was_replaced) {
  const auto microsoft = state.standard
                             ? state.standard->seat_for(Faction::microsoft)
                             : std::nullopt;
  if (!state.faction_actions || state.winner || count == 0 ||
      !state.standard->microsoft || state.standard->headquarters_destroyed ||
      botnet_lockout(*microsoft, state.standard->microsoft->headquarters)) {
    if (!was_replaced && microsoft)
      collect_crash_dump(*microsoft, count);
    return false;
  }
  state.restore = PendingRestore{{node, count}, continuation, was_replaced};
  return true;
}

CommandStatus MatchSession::Frame::restore(const RestoreResponse &response) {
  const auto pending = *state.restore;
  const auto microsoft = state.standard->seat_for(Faction::microsoft).value();
  const auto seat = seat_index(microsoft);
  if (response.card) {
    auto &hand = state.hands[seat];
    const auto card = std::ranges::find(hand, *response.card);
    if (card == hand.end())
      return CommandStatus::card_not_in_hand;
    const auto suit = action_suit(microsoft, *card);
    if (suit != "Root" && !state.map.matches(pending.prompt.from, suit))
      return CommandStatus::invalid_restore;

    const auto hq = state.standard->microsoft->headquarters;
    state.board[node_index(hq)].processes[seat] += pending.prompt.count;
    discard_card(*card);
    events.push_back({.kind = EventKind::processes_restored,
                      .actor = microsoft,
                      .card = *card,
                      .battle_node = hq,
                      .amount = pending.prompt.count});
    hand.erase(card);
    refill_deck();
  } else if (!pending.was_replaced)
    collect_crash_dump(microsoft, pending.prompt.count);
  state.restore.reset();
  if (pending.continuation)
    finish_interrupt(*pending.continuation);
  if (state.immediate_effect)
    advance_immediate_effect();
  return CommandStatus::accepted;
}

}  // namespace sudo_game
