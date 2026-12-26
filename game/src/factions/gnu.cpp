#include "match/match.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

constexpr std::array<std::size_t, 10> adoption_points{0, 1, 1, 1, 2,
                                                      2, 3, 4, 4, 4};

bool has_distribution(const NodeState &node) {
  return std::ranges::any_of(node.slots, [](const ExpansionSlot &slot) {
    const auto *service = std::get_if<Service>(&slot);
    return service && service->type == ServiceType::distribution;
  });
}

}  // namespace

CommandStatus
MatchSession::Frame::check_gnu_phase(const Command &command) const {
  switch (state.turn->phase) {
  case Phase::init:
    if (std::holds_alternative<Distribute>(command) ||
        (state.gnu_distributions && !state.gnu->distributed_this_init &&
         std::holds_alternative<CleanInstall>(command)))
      return CommandStatus::accepted;
    break;
  case Phase::run:
    if (std::holds_alternative<CommitCode>(command) ||
        (state.gnu_distributions &&
         (std::holds_alternative<TrainMaintainer>(command) ||
          std::holds_alternative<CompileModule>(command))))
      return CommandStatus::accepted;
    break;
  case Phase::sync:
    if (state.gnu_distributions && !state.gnu->sync_drew) {
      if (std::holds_alternative<MoveProcesses>(command) ||
          std::holds_alternative<StartBattle>(command) ||
          std::holds_alternative<GnuSyncAction>(command))
        return state.turn->actions_spent < state.gnu->maintainers
                   ? CommandStatus::accepted
                   : CommandStatus::action_limit;
    } else if (std::holds_alternative<DiscardCard>(command) &&
               state.hands[seat_index(state.active)].size() > 5) {
      return CommandStatus::accepted;
    }
    break;
  }
  return CommandStatus::wrong_phase;
}

std::size_t MatchSession::Frame::gnu_distributions_on_board() const {
  return std::ranges::count_if(state.board, has_distribution);
}

std::size_t MatchSession::Frame::gnu_reserve() const {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  constexpr std::size_t gnu_supply = 10;
  auto reserve = gnu_supply - state.gnu->maintainers -
                 state.crash_dump_processes[seat_index(gnu_seat)] -
                 att_reserved(gnu_seat) - held_as_asset(gnu_seat);
  for (const auto &node : state.board)
    reserve -= node.processes[seat_index(gnu_seat)];
  return reserve;
}

void MatchSession::Frame::add_maintainer() {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  if (gnu_reserve() == 0)
    return;
  ++state.gnu->maintainers;
  events.push_back(
      {.kind = EventKind::maintainer_trained, .actor = gnu_seat, .card = {}});
}

void MatchSession::Frame::lose_distribution(NodeId node) {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  auto &gnu = *state.gnu;
  gnu.maintainers /= 2;
  std::erase_if(gnu.repo, [&](CardId card) {
    const auto face = card_by_id(card).face.suit;
    if (face != "Root" && !state.map.matches(node, face))
      return false;
    discard_card(card);
    events.push_back({EventKind::discarded, gnu_seat, card});
    return true;
  });
  refill_deck();
}

void MatchSession::Frame::draw_source() {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  if (state.deck.empty())
    return;
  const auto card = state.deck.back();
  state.deck.pop_back();
  add_source(card, gnu_seat);
  refill_deck();
}

void MatchSession::Frame::add_source(CardId card, Seat actor) {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  auto &repo = state.gnu->repo;
  if (repo.size() >= 5 && gnu_distributions_on_board() == 0) {
    discard_card(card);
    events.push_back({EventKind::discarded, gnu_seat, card});
  } else {
    repo.push_back(card);
    events.push_back({EventKind::source_added, actor, card, gnu_seat});
  }
  refill_deck();
}

CommandStatus MatchSession::Frame::commit_code(const CommitCode &command) {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  auto &hand = state.hands[seat_index(gnu_seat)];
  const auto found = std::ranges::find(hand, command.card);
  if (found == hand.end())
    return CommandStatus::card_not_in_hand;
  hand.erase(found);
  add_source(command.card, gnu_seat);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::distribute(const Distribute &command) {
  constexpr std::array<std::size_t, 10> costs{1, 1, 1, 2, 2, 2, 3, 3, 3, 3};
  auto &gnu = *state.gnu;
  const auto node = node_index(command.node);
  if (tamper_protected(state.standard->seat_for(Faction::gnu).value(),
                       command.node))
    return CommandStatus::invalid_adoption;
  const auto placed =
      static_cast<std::size_t>(std::ranges::count(gnu.adopted, true));
  if (node >= state.board.size() || gnu.adopted[node] ||
      placed >= costs.size() ||
      botnet_lockout(state.standard->seat_for(Faction::gnu).value(),
                     command.node))
    return CommandStatus::invalid_adoption;
  if (placed &&
      std::ranges::none_of(state.map.nodes, [&](const auto &candidate) {
        return gnu.adopted[node_index(candidate.id)] &&
               state.map.link_is_open(candidate.id, command.node);
      }))
    return CommandStatus::invalid_adoption;

  const auto surcharge =
      std::ranges::any_of(state.turn_order.participating(), [&](Seat seat) {
        return state.faction_for(seat) != Faction::gnu &&
               state.board[node].processes[seat_index(seat)] >= 3;
      });
  if (command.sources.size() != costs[placed] + surcharge ||
      !spend_sources(command.node, command.sources))
    return CommandStatus::invalid_source;
  gnu.distributed_this_init = true;
  place_adoption(command.node);
  return CommandStatus::accepted;
}

bool MatchSession::Frame::spend_sources(NodeId node,
                                        const std::vector<CardId> &sources) {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  auto &repo = state.gnu->repo;
  for (const auto card : sources) {
    const auto found = std::ranges::find(repo, card);
    if (found == repo.end())
      return false;
    const auto face = action_suit(gnu_seat, card);
    if (face != "Root" && !state.map.matches(node, face))
      return false;
    repo.erase(found);
    discard_card(card);
    events.push_back({EventKind::discarded, gnu_seat, card});
  }
  refill_deck();

  return true;
}

void MatchSession::Frame::place_adoption(NodeId node) {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  auto &adopted = state.gnu->adopted;
  const auto placed =
      static_cast<std::size_t>(std::ranges::count(adopted, true));
  adopted[node_index(node)] = true;
  events.push_back({.kind = EventKind::adoption_placed,
                    .actor = gnu_seat,
                    .card = {},
                    .battle_node = node,
                    .amount = adoption_points[placed]});
  SeatCounts points{};
  points[seat_index(gnu_seat)] = adoption_points[placed];
  score(points);
}

CommandStatus
MatchSession::Frame::train_maintainer(const TrainMaintainer &command) {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  if (gnu_reserve() == 0)
    return CommandStatus::invalid_distribution;
  auto &hand = state.hands[seat_index(gnu_seat)];
  const auto card = std::ranges::find(hand, command.card);
  if (card == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto suit = action_suit(gnu_seat, *card);
  if (std::ranges::none_of(state.map.nodes, [&](const CampusNode &printed) {
        return (suit == "Root" || suit == printed.suit) &&
               has_distribution(state.board[node_index(printed.id)]);
      }))
    return CommandStatus::invalid_distribution;
  discard_card(*card);
  events.push_back({EventKind::discarded, gnu_seat, *card});
  hand.erase(card);
  refill_deck();
  add_maintainer();
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::gnu_sync_action(const GnuSyncAction &command) {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  const auto index = node_index(command.node);
  if (index >= state.board.size() || botnet_lockout(gnu_seat, command.node) ||
      tamper_protected(gnu_seat, command.node))
    return CommandStatus::invalid_distribution;
  auto &node = state.board[index];
  if (command.kind == GnuSyncKind::recruit) {
    if (!has_distribution(node) || gnu_reserve() == 0)
      return CommandStatus::invalid_distribution;
    ++node.processes[seat_index(gnu_seat)];
    events.push_back({.kind = EventKind::processes_recruited,
                      .actor = gnu_seat,
                      .card = {},
                      .battle_node = command.node,
                      .amount = 1});
  } else if (command.kind == GnuSyncKind::organize) {
    if (!node.processes[seat_index(gnu_seat)] || state.gnu->adopted[index] ||
        std::ranges::count(state.gnu->adopted, true) >= adoption_points.size())
      return CommandStatus::invalid_adoption;
    --node.processes[seat_index(gnu_seat)];
    place_adoption(command.node);
  } else {
    return CommandStatus::invalid_distribution;
  }
  ++state.turn->actions_spent;
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::respond_to_copyleft(const CopyleftResponse &response) {
  auto pending = *state.copyleft;
  const auto actor = pending.actor;
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  auto &hand = state.hands[seat_index(actor)];
  const auto matches = [&](CardId card) {
    const auto face = card_by_id(card).face.suit;
    return face == "Root" || state.map.matches(pending.node, face);
  };
  if (response.card) {
    const auto found = std::ranges::find(hand, *response.card);
    if (found == hand.end() || !matches(*found))
      return CommandStatus::invalid_copyleft;
    hand.erase(found);
    add_source(*response.card, actor);
  } else {
    if (std::ranges::any_of(hand, matches))
      return CommandStatus::invalid_copyleft;
    for (const auto card : hand)
      events.push_back({EventKind::private_card, actor, card, gnu_seat});
    draw_source();
  }
  if (!pending.remaining.empty()) {
    pending.node = pending.remaining.front();
    pending.remaining.erase(pending.remaining.begin());
    state.copyleft = std::move(pending);
    return CommandStatus::accepted;
  }
  state.copyleft.reset();
  if (pending.next_move)
    return continue_card_action(actor, *pending.next_move, pending.sudo_node);
  if (pending.closes_phase_offer)
    close_phase_offer();
  resume_gnu_interrupt();
  return CommandStatus::accepted;
}

void MatchSession::Frame::queue_copyleft(Seat actor, NodeId node) {
  if (state.copyleft)
    state.copyleft->remaining.push_back(node);
  else
    state.copyleft = PendingCopyleft{actor, node, {}, false, {}};
}

std::size_t MatchSession::Frame::repo_trim_count() const {
  if (!state.gnu_copyleft || !state.gnu || state.gnu->repo.size() <= 5 ||
      state.winner || gnu_distributions_on_board() != 0)
    return 0;
  return state.gnu->repo.size() - 5;
}

std::vector<GnuResponse> MatchSession::Frame::gnu_responses() const {
  if (!state.gnu || !state.gnu_copyleft || state.winner)
    return {};
  if (state.gnu_response)
    return {*state.gnu_response};
  std::vector<GnuResponse> result;
  if (state.restore)
    result.push_back(GnuResponse::restore);
  if (state.copyleft)
    result.push_back(GnuResponse::copyleft);
  if (repo_trim_count())
    result.push_back(GnuResponse::repo);
  return result;
}

CommandStatus MatchSession::Frame::trim_repo(const TrimRepo &command) {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  if (command.cards.size() != repo_trim_count())
    return CommandStatus::trim_repo_required;
  auto &repo = state.gnu->repo;
  for (const auto card : command.cards) {
    const auto found = std::ranges::find(repo, card);
    if (found == repo.end())
      return CommandStatus::invalid_source;
    repo.erase(found);
    discard_card(card);
    events.push_back({EventKind::discarded, gnu_seat, card});
  }
  refill_deck();
  resume_gnu_interrupt();
  return CommandStatus::accepted;
}

void MatchSession::Frame::resume_gnu_interrupt() {
  if (state.copyleft || repo_trim_count())
    return;
  if (state.immediate_effect && !state.restore)
    advance_immediate_effect();
  if (state.gnu_interrupt) {
    const auto interrupt = *state.gnu_interrupt;
    state.gnu_interrupt.reset();
    finish_interrupt(interrupt);
  }
}

GnuView MatchSession::Frame::view_gnu(Seat viewer) const {
  const auto gnu_seat = state.standard->seat_for(Faction::gnu).value();
  const auto &gnu = *state.gnu;
  GnuView view{
      gnu.repo.size(),
      {},
      gnu.adopted,
      gnu.activated,
      gnu.maintainers,
      gnu_reserve(),
      gnu.sync_drew,
      state.copyleft && !state.winner ? std::optional{state.copyleft->node}
                                      : std::nullopt,
      repo_trim_count(),
      gnu_responses(),
      state.copyleft && !state.winner ? std::optional{state.copyleft->actor}
                                      : std::nullopt};
  if (viewer == gnu_seat) {
    for (const auto card : gnu.repo)
      view.sources.push_back(card_by_id(card));
  }
  return view;
}

}  // namespace sudo_game
