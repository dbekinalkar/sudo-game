#include "match.hpp"

#include <algorithm>

namespace sudo_game {

void MatchSession::Frame::draw_source() {
  if (state.deck.empty())
    return;
  const auto card = state.deck.back();
  state.deck.pop_back();
  add_source(card, Seat::two);
  refill_deck();
}

void MatchSession::Frame::add_source(CardId card, Seat actor) {
  auto &repo = state.gnu->repo;
  if (repo.size() == 5) {
    state.discard.push_back(card);
    events.push_back({EventKind::discarded, Seat::two, card});
  } else {
    repo.push_back(card);
    events.push_back({EventKind::source_added, actor, card, Seat::two});
  }
  refill_deck();
}

CommandStatus MatchSession::Frame::commit_code(const CommitCode &command) {
  auto &hand = state.hands[seat_index(Seat::two)];
  const auto found = std::ranges::find(hand, command.card);
  if (found == hand.end())
    return CommandStatus::card_not_in_hand;
  hand.erase(found);
  add_source(command.card, Seat::two);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::distribute(const Distribute &command) {
  constexpr std::array<std::size_t, 10> costs{1, 1, 1, 2, 2, 2, 3, 3, 3, 3};
  constexpr std::array<std::size_t, 10> points{0, 1, 1, 1, 2, 2, 3, 4, 4, 4};
  auto &gnu = *state.gnu;
  const auto node = node_index(command.node);
  const auto placed =
      static_cast<std::size_t>(std::ranges::count(gnu.adopted, true));
  if (node >= state.board.size() || gnu.adopted[node] || placed >= costs.size())
    return CommandStatus::invalid_adoption;
  if (placed &&
      std::ranges::none_of(campus_nodes(), [&](const auto &candidate) {
        return gnu.adopted[node_index(candidate.id)] &&
               campus_link_is_open(candidate.id, command.node);
      }))
    return CommandStatus::invalid_adoption;

  const auto surcharge = state.board[node].processes[0] >= 3 ? 1 : 0;
  if (command.sources.size() != costs[placed] + surcharge)
    return CommandStatus::invalid_source;
  auto &repo = state.gnu->repo;
  const auto suit = campus_node(command.node).suit;
  for (const auto card : command.sources) {
    const auto found = std::ranges::find(repo, card);
    if (found == repo.end())
      return CommandStatus::invalid_source;
    const auto face = base_card(card).face.suit;
    if (face != "Root" && face != suit)
      return CommandStatus::invalid_source;
    repo.erase(found);
    state.discard.push_back(card);
    events.push_back({EventKind::discarded, Seat::two, card});
  }
  refill_deck();

  gnu.adopted[node] = true;
  events.push_back({.kind = EventKind::adoption_placed,
                    .actor = Seat::two,
                    .card = {},
                    .battle_node = command.node,
                    .amount = points[placed]});
  score({0, points[placed]});
  return CommandStatus::accepted;
}

GnuView MatchSession::Frame::view_gnu(Seat viewer) const {
  const auto &gnu = *state.gnu;
  GnuView view{gnu.repo.size(), {}, gnu.adopted};
  if (viewer == Seat::two) {
    for (const auto card : gnu.repo)
      view.sources.push_back(base_card(card));
  }
  return view;
}

}  // namespace sudo_game
