#include "match/match.hpp"
#include "match/scoring.hpp"

#include <algorithm>

namespace sudo_game {

CommandStatus MatchSession::Frame::take_monopoly(Seat actor,
                                                 const TakeMonopoly &command) {
  auto &available = state.available_monopolies;
  const auto card = std::ranges::find(available, command.card);
  auto &hand = state.hands[seat_index(actor)];
  const auto payment = std::ranges::find(hand, command.payment);
  if (card == available.end() || payment == hand.end())
    return CommandStatus::invalid_monopoly;
  const auto suit = card_by_id(*card).face.suit;
  const auto paid = action_suit(actor, *payment);
  if (paid != suit && paid != "Root")
    return CommandStatus::invalid_monopoly;
  available.erase(card);
  hand.erase(payment);
  discard_card(command.payment);
  hand.push_back(command.card);
  events.push_back({EventKind::discarded, actor, command.payment});
  events.push_back({EventKind::monopoly_taken, actor, command.card});
  refill_deck();
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::activate_monopoly(
    Seat actor, const ActivateMonopoly &command, bool claim) {
  const auto seat = seat_index(actor);
  auto &active = state.active_monopolies[seat];
  auto &hand = state.hands[seat];
  const auto card = std::ranges::find(hand, command.card);
  if (active || card == hand.end() || !card_by_id(*card).monopoly ||
      (!claim && state.scores[seat] < 10))
    return CommandStatus::invalid_monopoly;

  if (worm_faction(state.faction_for(actor))) {
    if (claim || !command.partner)
      return CommandStatus::invalid_monopoly;
    const auto partner = *command.partner;
    SeatArray<bool> has_marker{};
    for (const auto seat : state.turn_order.participating()) {
      const auto index = seat_index(seat);
      const auto &other = state.active_monopolies[index];
      if (other && other->coalition_partner == partner)
        return CommandStatus::invalid_monopoly;
      has_marker[index] = !other || other->score_retained;
    }
    if (!eligible_coalition_partner(state.turn_order, actor, partner,
                                    state.scores, has_marker))
      return CommandStatus::invalid_monopoly;
    auto &relationship =
        state.worms[seat_index(actor)]->view.relationships[seat_index(partner)];
    if (relationship == WormTrust::hostile)
      relationship = WormTrust::neutral;
  } else if (command.partner) {
    return CommandStatus::invalid_monopoly;
  }
  active = ActiveMonopoly{command.card, claim, command.partner};
  hand.erase(card);
  events.push_back({EventKind::monopoly_activated, actor, command.card});
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::claim_monopoly(Seat actor, const ClaimMonopoly &command) {
  auto &available = state.available_monopolies;
  const auto card = std::ranges::find(available, command.card);
  if (card == available.end())
    return CommandStatus::invalid_monopoly;
  available.erase(card);
  state.hands[seat_index(actor)].push_back(command.card);
  events.push_back({EventKind::monopoly_taken, actor, command.card});
  if (command.activate) {
    const auto status = activate_monopoly(actor, {command.card, {}}, true);
    if (status != CommandStatus::accepted)
      return status;
  }
  resolve_privilege_claim(actor);
  state.turn->phase_offer.reset();
  return end_phase(false, true);
}

bool MatchSession::Frame::monopoly_wins_at_init(Seat actor) const {
  const auto &active = state.active_monopolies[seat_index(actor)];
  if (!active || active->coalition_partner)
    return false;
  const auto &card = card_by_id(active->card);
  if (card.monopoly == Monopoly::superuser) {
    return std::ranges::any_of(state.map.nodes, [&](const auto &node) {
      const auto opposite = state.map.opposite_corner(node.id);
      return opposite && ruler_at(node.id) == actor &&
             ruler_at(*opposite) == actor;
    });
  }
  if (card.monopoly == Monopoly::global_coverage)
    return std::ranges::count_if(state.map.nodes, [&](const auto &node) {
             return state.map.stations[node_index(node.id)] !=
                        GroundStation::none &&
                    state.map.touches_backbone(node.id) &&
                    rules_at(actor, node.id);
           }) >= 2;
  return std::ranges::count_if(state.map.nodes, [&](const auto &node) {
           return state.map.matches(node.id, card.face.suit) &&
                  ruler_at(node.id) == actor;
         }) >= 3;
}

}  // namespace sudo_game
