#include "match.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

std::string_view exploit_suit(Effect effect) {
  switch (effect) {
  case Effect::compute_exploit:
    return "Compute";
  case Effect::storage_exploit:
    return "Storage";
  case Effect::network_exploit:
    return "Network";
  default:
    return {};
  }
}

}  // namespace

void MatchSession::Frame::offer_battle_effects(
    const BattlePrompt &battle, std::array<std::size_t, 2> rolls) {
  BattleEffectsPrompt prompt{battle.node, rolls, {}, {}, {}};
  for (const auto seat : {Seat::one, Seat::two}) {
    const auto index = seat_index(seat);
    for (const auto card : state.play_areas[index]) {
      const auto effect = card_by_id(card).effect->effect;
      if (effect == Effect::aggressive_execution && seat == battle.attacker)
        prompt.aggressive = seat;
      if (effect == Effect::firewall ||
          (effect == Effect::brute_force && seat == battle.attacker) ||
          (effect == Effect::intrusion_prevention && seat != battle.attacker) ||
          effect == Effect::speculative_execution ||
          (state.map.matches(battle.node, exploit_suit(effect)))) {
        prompt.available[index].push_back(card);
      }
    }
  }
  const bool one =
      !prompt.available[0].empty() || prompt.aggressive == Seat::one;
  const bool two =
      !prompt.available[1].empty() || prompt.aggressive == Seat::two;
  if (!one && !two) {
    resolve_rolled_battle(battle, rolls, {});
    return;
  }
  if (one != two)
    prompt.responder = one ? Seat::one : Seat::two;
  state.after_roll = PendingBattleEffects{battle, prompt, {}};
}

CommandStatus
MatchSession::Frame::order_battle_effects(const OrderBattleEffects &command) {
  if (seat_index(command.first) >= state.hands.size())
    return CommandStatus::battle_effects_required;
  state.after_roll->prompt.responder = command.first;
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::choose_battle_effects(
    Seat actor, const ChooseBattleEffects &command,
    const std::optional<CardId> *aggressive) {
  auto &battle = *state.after_roll;
  const auto index = seat_index(actor);
  const bool must_resolve = battle.prompt.aggressive == actor;
  if (must_resolve != (aggressive != nullptr))
    return CommandStatus::battle_effects_required;
  auto options = battle.prompt.available[index];
  for (const auto card : command.cards) {
    const auto found = std::ranges::find(options, card);
    if (found == options.end())
      return CommandStatus::invalid_effect;
    options.erase(found);
  }
  auto &area = state.play_areas[index];
  if (aggressive) {
    auto &hand = state.hands[index];
    const auto card = std::ranges::find_if(area, [](CardId id) {
      return card_by_id(id).effect->effect == Effect::aggressive_execution;
    });
    if (*aggressive) {
      const auto payment = std::ranges::find(hand, **aggressive);
      if (payment == hand.end())
        return CommandStatus::card_not_in_hand;
      const auto suit = card_by_id(*payment).face.suit;
      if (suit != "Root" && !state.map.matches(battle.battle.node, suit))
        return CommandStatus::invalid_effect;
      discard_card(*payment);
      events.push_back(
          {.kind = EventKind::discarded, .actor = actor, .card = *payment});
      hand.erase(payment);
      refill_deck();
    } else {
      hand.push_back(*card);
    }
    events.push_back(
        {.kind = EventKind::effect_used, .actor = actor, .card = *card});
    if (!*aggressive)
      area.erase(card);
    ++battle.modifiers.extra_hits[index];
    battle.prompt.aggressive.reset();
  }
  for (const auto card : command.cards) {
    const auto effect = card_by_id(card).effect->effect;
    bool discard_effect =
        effect == Effect::firewall || effect == Effect::intrusion_prevention;
    events.push_back(
        {.kind = EventKind::effect_used, .actor = actor, .card = card});
    switch (effect) {
    case Effect::firewall:
      battle.modifiers.firewall[index] = true;
      break;
    case Effect::brute_force: {
      battle.modifiers.brute_force = true;
      std::array<std::size_t, 2> points{};
      points[seat_index(opponent(actor))] = 1;
      score(points);
      break;
    }
    case Effect::intrusion_prevention:
      battle.modifiers.intrusion_prevention = true;
      break;
    case Effect::speculative_execution:
      ++battle.modifiers.extra_hits[index];
      if (!state.deck.empty()) {
        const auto revealed = state.deck.back();
        state.deck.pop_back();
        discard_card(revealed);
        events.push_back({EventKind::discarded, actor, revealed});
        const auto suit = card_by_id(revealed).face.suit;
        discard_effect =
            suit != "Root" && !state.map.matches(battle.battle.node, suit);
        refill_deck();
      }
      break;
    case Effect::compute_exploit:
    case Effect::storage_exploit:
    case Effect::network_exploit: {
      ++battle.modifiers.extra_hits[index];
      std::erase_if(state.hands[index], [&](CardId discarded) {
        if (card_by_id(discarded).face.suit == exploit_suit(effect))
          return false;
        discard_card(discarded);
        events.push_back({EventKind::discarded, actor, discarded});
        return true;
      });
      refill_deck();
      break;
    }
    default:
      return CommandStatus::invalid_effect;
    }
    if (discard_effect) {
      area.erase(std::ranges::find(area, card));
      discard_card(card);
      refill_deck();
    }
  }

  if (state.winner) {
    state.after_roll.reset();
    return CommandStatus::accepted;
  }
  battle.prompt.available[index].clear();
  const auto other = opponent(actor);
  if (!battle.prompt.available[seat_index(other)].empty() ||
      battle.prompt.aggressive == other) {
    battle.prompt.responder = other;
    return CommandStatus::accepted;
  }
  const auto resolved = battle;
  state.after_roll.reset();
  resolve_rolled_battle(resolved.battle, resolved.prompt.rolls,
                        resolved.modifiers);
  return CommandStatus::accepted;
}

}  // namespace sudo_game
