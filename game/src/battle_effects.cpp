#include "match.hpp"

#include <algorithm>

namespace sudo_game {

void MatchSession::Frame::offer_battle_effects(
    const BattlePrompt &battle, std::array<std::size_t, 2> rolls) {
  BattleEffectsPrompt prompt{battle.node, rolls, {}, {}};
  for (const auto seat : {Seat::one, Seat::two}) {
    const auto index = seat_index(seat);
    for (const auto card : state.play_areas[index]) {
      const auto effect = base_card(card).effect->effect;
      if (effect == Effect::firewall ||
          (effect == Effect::brute_force && seat == battle.attacker) ||
          (effect == Effect::intrusion_prevention && seat != battle.attacker)) {
        prompt.available[index].push_back(card);
      }
    }
  }
  const bool one = !prompt.available[0].empty();
  const bool two = !prompt.available[1].empty();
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

CommandStatus
MatchSession::Frame::choose_battle_effects(Seat actor,
                                           const ChooseBattleEffects &command) {
  auto &battle = *state.after_roll;
  const auto index = seat_index(actor);
  auto options = battle.prompt.available[index];
  for (const auto card : command.cards) {
    const auto found = std::ranges::find(options, card);
    if (found == options.end())
      return CommandStatus::invalid_effect;
    options.erase(found);
  }
  auto &area = state.play_areas[index];
  for (const auto card : command.cards) {
    const auto effect = base_card(card).effect->effect;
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
    default:
      return CommandStatus::invalid_effect;
    }
    if (effect != Effect::brute_force) {
      area.erase(std::ranges::find(area, card));
      state.discard.push_back(card);
      refill_deck();
    }
  }

  if (state.winner) {
    state.after_roll.reset();
    return CommandStatus::accepted;
  }
  battle.prompt.available[index].clear();
  const auto other = opponent(actor);
  if (!battle.prompt.available[seat_index(other)].empty()) {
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
