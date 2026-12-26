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

CommandStatus MatchSession::Frame::play_exception_handler(
    Seat actor, const PlayExceptionHandler &command) {
  auto &pending = *state.battle;
  auto &area = state.play_areas[seat_index(actor)];
  const auto handler = std::ranges::find_if(area, [](CardId card) {
    return card_by_id(card).effect->effect == Effect::exception_handler;
  });
  if (pending.prompt.window != BattleWindow::defender_interrupt ||
      handler == area.end())
    return CommandStatus::invalid_interrupt;
  const auto effect = *handler;
  const auto payment = command.payment.value_or(effect);
  if (command.payment) {
    auto &hand = state.hands[seat_index(actor)];
    const auto found = std::ranges::find(hand, payment);
    if (found == hand.end())
      return CommandStatus::card_not_in_hand;
    const auto suit = action_suit(actor, payment);
    if (suit != "Root" && !state.map.matches(pending.prompt.node, suit))
      return CommandStatus::invalid_interrupt;
    hand.erase(found);
  } else {
    area.erase(handler);
  }
  events.push_back({.kind = EventKind::effect_used,
                    .actor = actor,
                    .card = effect,
                    .battle_node = pending.prompt.node});
  if (command.payment)
    events.push_back({.kind = EventKind::interrupt_played,
                      .actor = actor,
                      .card = payment,
                      .battle_node = pending.prompt.node});
  pending.prompt.window = BattleWindow::attacker_counter;
  pending.prompt.exception_handler_available = false;
  pending.defender_interrupt = payment;
  pending.interrupt_hits = 1;
  return CommandStatus::accepted;
}

void MatchSession::Frame::offer_before_roll(const BattlePrompt &battle) {
  if (offer_protector(battle))
    return;
  if (state.swarm && !battle.swarm_fault_offered &&
      state.swarm->objective == SwarmObjective::fault_tolerance &&
      (swarm_at(battle.attacker, battle.node) ||
       swarm_at(battle.defender, battle.node)) &&
      std::ranges::any_of(state.map.nodes, [&](const auto &node) {
        return state.swarm->overloads[node_index(node.id)] &&
               (node.id == battle.node ||
                state.map.link_is_open(node.id, battle.node));
      })) {
    state.swarm_fault_battle = battle;
    state.swarm_fault_battle->swarm_fault_offered = true;
    return;
  }
  BeforeRollPrompt prompt{battle.node, {}, {}};
  for (const auto seat : {std::min(battle.attacker, battle.defender),
                          std::max(battle.attacker, battle.defender)}) {
    for (const auto card : state.play_areas[seat_index(seat)]) {
      const auto effect = card_by_id(card).effect->effect;
      if (effect == Effect::rapid_deployment ||
          (effect == Effect::watchdog && seat != battle.attacker))
        prompt.pending.push_back({card, seat});
    }
  }
  if (prompt.pending.empty()) {
    roll_battle(battle);
    return;
  }
  state.before_roll = PendingBeforeRoll{battle, std::move(prompt)};
}

void MatchSession::Frame::advance_before_roll() {
  auto &pending = *state.before_roll;
  if (state.restore || !gnu_responses().empty() || pending.prompt.selected)
    return;
  if (pending.prompt.pending.size() == 1) {
    select_before_roll({pending.prompt.pending.front().card});
  } else if (pending.prompt.pending.empty()) {
    const auto battle = pending.battle;
    state.before_roll.reset();
    roll_battle(battle);
  }
}

CommandStatus
MatchSession::Frame::select_before_roll(const SelectBeforeRoll &command) {
  auto &prompt = state.before_roll->prompt;
  const auto effect =
      std::ranges::find(prompt.pending, command.card, &BeforeRollEffect::card);
  if (effect == prompt.pending.end())
    return CommandStatus::before_roll_required;
  prompt.selected = *effect;
  prompt.pending.erase(effect);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::settle_battle_card(
    Seat actor, CardId effect, std::optional<CardId> payment, NodeId node) {
  auto &hand = state.hands[seat_index(actor)];
  if (payment) {
    const auto found = std::ranges::find(hand, *payment);
    if (found == hand.end())
      return CommandStatus::card_not_in_hand;
    const auto suit = action_suit(actor, *found);
    if (suit != "Root" && !state.map.matches(node, suit))
      return CommandStatus::invalid_effect;
    hand.erase(found);
    discard_card(*payment);
    events.push_back(
        {.kind = EventKind::discarded, .actor = actor, .card = *payment});
    refill_deck();
  } else {
    hand.push_back(effect);
    std::erase(state.play_areas[seat_index(actor)], effect);
  }
  events.push_back(
      {.kind = EventKind::effect_used, .actor = actor, .card = effect});
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::respond_watchdog(Seat actor,
                                      const ResolveWatchdog &command) {
  auto &prompt = state.before_roll->prompt;
  const auto card = prompt.selected->card;
  if (card_by_id(card).effect->effect != Effect::watchdog)
    return CommandStatus::before_roll_required;
  if (can_place_at(actor, prompt.node) && available_processes(actor) != 0) {
    ++state.board[node_index(prompt.node)].processes[seat_index(actor)];
    events.push_back({.kind = EventKind::processes_recruited,
                      .actor = actor,
                      .card = {},
                      .battle_node = prompt.node,
                      .amount = 1});
  }
  const auto status =
      settle_battle_card(actor, card, command.payment, prompt.node);
  if (status == CommandStatus::accepted)
    prompt.selected.reset();
  return status;
}

CommandStatus
MatchSession::Frame::respond_deployment(Seat actor,
                                        const ResolveDeployment &command) {
  auto &prompt = state.before_roll->prompt;
  const auto card = prompt.selected->card;
  if (card_by_id(card).effect->effect != Effect::rapid_deployment)
    return CommandStatus::before_roll_required;
  const auto depth = state.movement_effects.size();
  if (command.move) {
    if (command.move->to != prompt.node)
      return CommandStatus::invalid_effect;
    const auto status = move_for_effect(actor, *command.move);
    if (status != CommandStatus::accepted)
      return status;
    settle_battle_card(actor, card, std::nullopt, prompt.node);
  }
  prompt.selected.reset();
  if (state.movement_effects.size() > depth) {
    state.suspended_before_roll.push_back(
        {depth, std::move(*state.before_roll), state.retry_candidate});
    state.before_roll.reset();
    state.retry_candidate.reset();
  }
  return CommandStatus::accepted;
}

void MatchSession::Frame::offer_battle_effects(
    const BattlePrompt &battle, std::array<std::size_t, 2> rolls) {
  BattleEffectsPrompt prompt{battle.node, rolls, {}, {}, {}};
  for (const auto seat : {battle.attacker, battle.defender}) {
    const auto index = seat_index(seat);
    for (const auto card : state.play_areas[index]) {
      const auto effect = card_by_id(card).effect->effect;
      if (effect == Effect::aggressive_execution && seat == battle.attacker)
        prompt.aggressive = seat;
      if (effect == Effect::firewall ||
          (effect == Effect::brute_force && seat == battle.attacker) ||
          (effect == Effect::intrusion_prevention && seat != battle.attacker) ||
          effect == Effect::speculative_execution ||
          (effect == Effect::beamforming &&
           state.map.matches(battle.node, "Orbital")) ||
          (state.map.matches(battle.node, exploit_suit(effect)))) {
        prompt.available[index].push_back(card);
      }
    }
  }
  const auto has_effects = [&](Seat seat) {
    return !prompt.available[seat_index(seat)].empty() ||
           prompt.aggressive == seat;
  };
  const bool attacker_has_effects = has_effects(battle.attacker);
  const bool defender_has_effects = has_effects(battle.defender);
  if (!attacker_has_effects && !defender_has_effects) {
    resolve_rolled_battle(battle, rolls, {});
    return;
  }
  if (attacker_has_effects != defender_has_effects)
    prompt.responder = attacker_has_effects ? battle.attacker : battle.defender;
  state.after_roll = PendingBattleEffects{battle, prompt, {}};
}

CommandStatus
MatchSession::Frame::order_battle_effects(const OrderBattleEffects &command) {
  const auto &battle = state.after_roll->battle;
  if (command.first != battle.attacker && command.first != battle.defender)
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
    const auto card = std::ranges::find_if(area, [](CardId id) {
      return card_by_id(id).effect->effect == Effect::aggressive_execution;
    });
    const auto status =
        settle_battle_card(actor, *card, *aggressive, battle.battle.node);
    if (status != CommandStatus::accepted)
      return status;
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
      SeatCounts points{};
      const auto other = actor == battle.battle.attacker
                             ? battle.battle.defender
                             : battle.battle.attacker;
      points[seat_index(other)] = 1;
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
    case Effect::beamforming:
    case Effect::compute_exploit:
    case Effect::storage_exploit:
    case Effect::network_exploit: {
      ++battle.modifiers.extra_hits[index];
      std::erase_if(state.hands[index], [&](CardId discarded) {
        if (card_by_id(discarded).face.suit ==
            (effect == Effect::beamforming ? "Orbital" : exploit_suit(effect)))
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
  const auto other = actor == battle.battle.attacker ? battle.battle.defender
                                                     : battle.battle.attacker;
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
