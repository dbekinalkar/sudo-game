#include "match/match.hpp"

#include "match/random.hpp"

#include <algorithm>
#include <numeric>
#include <utility>

namespace sudo_game {

CommandStatus
MatchSession::Frame::prepare_modifiers(Seat actor,
                                       const ActionModifiers &modifiers) {
  modifier_actor = actor;
  const auto index = seat_index(actor);
  auto &hand = state.hands[index];
  auto &area = state.play_areas[index];
  const auto compiled = [&](CardId id, Effect effect) {
    return std::ranges::find(area, id) != area.end() &&
           card_by_id(id).effect->effect == effect;
  };
  if (modifiers.abstraction) {
    const auto &use = *modifiers.abstraction;
    const auto target = static_cast<std::size_t>(use.suit);
    const bool in_repo =
        state.faction_for(actor) == Faction::gnu && state.gnu &&
        std::ranges::find(state.gnu->repo, use.card) != state.gnu->repo.end();
    const bool roaming = compiled(use.effect, Effect::roaming);
    if (target >= action_suits.size() ||
        (target == static_cast<std::size_t>(ActionSuit::orbital) &&
         !state.spacex) ||
        (roaming ? in_repo
                 : state.used_abstraction[index] ||
                       !compiled(use.effect, Effect::abstraction)) ||
        (!in_repo && std::ranges::find(hand, use.card) == hand.end()))
      return CommandStatus::invalid_effect;
    const auto printed = card_by_id(use.card).face.suit;
    if (printed != card_by_id(use.effect).face.suit ||
        printed == action_suits[target])
      return CommandStatus::invalid_effect;
    abstraction = use;
  }
  if (modifiers.sudo) {
    const auto &use = *modifiers.sudo;
    if (actor != state.active || !compiled(use.effect, Effect::sudo_override) ||
        !faction_present(actor, use.node))
      return CommandStatus::invalid_effect;
    if (use.effect == use.payment) {
      std::erase(area, use.effect);
    } else {
      const auto payment = std::ranges::find(hand, use.payment);
      if (payment == hand.end())
        return CommandStatus::card_not_in_hand;
      const auto suit = action_suit(actor, *payment);
      if (suit != "Root" && !state.map.matches(use.node, suit))
        return CommandStatus::invalid_effect;
      hand.erase(payment);
    }
    sudo_node = use.node;
    events.push_back({.kind = EventKind::effect_used,
                      .actor = actor,
                      .card = use.effect,
                      .battle_node = use.node});
    discard_card(use.payment);
    events.push_back(
        {.kind = EventKind::discarded, .actor = actor, .card = use.payment});
    refill_deck();
  }
  return CommandStatus::accepted;
}

std::string_view MatchSession::Frame::action_suit(Seat actor, CardId card) {
  if (modifier_actor != actor || !abstraction || abstraction->card != card)
    return card_by_id(card).face.suit;
  if (!abstraction_used) {
    abstraction_used = true;
    if (card_by_id(abstraction->effect).effect->effect == Effect::roaming) {
      std::erase(state.play_areas[seat_index(actor)], abstraction->effect);
      discard_card(abstraction->effect);
      refill_deck();
    } else {
      state.used_abstraction[seat_index(actor)] = true;
    }
    events.push_back({.kind = EventKind::effect_used,
                      .actor = actor,
                      .card = abstraction->effect});
  }
  return action_suits[static_cast<std::size_t>(abstraction->suit)];
}

CommandStatus
MatchSession::Frame::compile_immediate_choice(Seat actor, const Card &card,
                                              const CompileChoice &choice) {
  const auto index = seat_index(actor);
  if (card.effect->effect == Effect::process_fork) {
    const auto *node = std::get_if<NodeId>(&choice);
    if (!node || !faction_present(actor, *node) || !can_place_at(actor, *node))
      return CommandStatus::invalid_effect;
    const auto count = std::min<std::size_t>(2, available_processes(actor));
    state.board[node_index(*node)].processes[index] += count;
    if (count)
      events.push_back({.kind = EventKind::processes_recruited,
                        .actor = actor,
                        .card = {},
                        .battle_node = *node,
                        .amount = count});
    discard_card(card.id);
    refill_deck();
    return CommandStatus::accepted;
  }

  const auto *trade = std::get_if<CompiledCardTrade>(&choice);
  if (!trade)
    return CommandStatus::invalid_effect;
  auto &hand = state.hands[index];
  const auto gift = std::ranges::find(hand, trade->gift);
  if (gift == hand.end())
    return CommandStatus::card_not_in_hand;
  std::optional<Seat> rival;
  for (const auto seat : state.turn_order.participating()) {
    const auto &area = state.play_areas[seat_index(seat)];
    if (seat != actor && std::ranges::find(area, trade->take) != area.end()) {
      rival = seat;
      break;
    }
  }
  if (!rival)
    return CommandStatus::invalid_effect;
  auto &other_area = state.play_areas[seat_index(*rival)];
  const auto take = std::ranges::find(other_area, trade->take);
  if (take == other_area.end())
    return CommandStatus::invalid_effect;

  state.hands[seat_index(*rival)].push_back(*gift);
  hand.erase(gift);
  hand.push_back(*take);
  other_area.erase(take);
  events.push_back(
      {.kind = EventKind::package_taken, .actor = actor, .card = trade->take});
  for (const auto viewer : {actor, *rival})
    events.push_back({EventKind::private_card, actor, trade->gift, viewer});
  events.push_back({.kind = EventKind::package_gifted,
                    .actor = actor,
                    .card = {},
                    .affected_seat = rival});
  state.deck.push_back(card.id);
  shuffle(state.deck, random);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::hijack_process(Seat actor,
                                                  const HijackProcess &command,
                                                  std::optional<Seat> victim) {
  const auto index = seat_index(actor);
  const auto &area = state.play_areas[index];
  auto &used = state.used_effects[index];
  if (node_index(command.node) >= state.board.size() ||
      std::ranges::find(area, command.effect) == area.end() ||
      card_by_id(command.effect).effect->effect != Effect::process_hijacking ||
      std::ranges::find(used, command.effect) != used.end() ||
      available_processes(actor) == 0 || !can_place_at(actor, command.node))
    return CommandStatus::invalid_effect;
  auto &processes = state.board[node_index(command.node)].processes;
  std::optional<Seat> opponent;
  for (const auto seat : state.turn_order.participating()) {
    if (seat == actor || (victim && victim != seat) ||
        !processes[seat_index(seat)])
      continue;
    if (opponent)
      return CommandStatus::invalid_target;
    opponent = seat;
  }
  if (!opponent)
    return CommandStatus::invalid_effect;
  const auto rival = seat_index(*opponent);
  auto &hand = state.hands[index];
  const auto payment = std::ranges::find(hand, command.payment);
  if (payment == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto suit = action_suit(actor, *payment);
  if (suit != "Root" && !state.map.matches(command.node, suit))
    return CommandStatus::invalid_effect;

  hand.erase(payment);
  discard_card(command.payment);
  refill_deck();
  used.push_back(command.effect);
  --processes[rival];
  ++processes[index];
  events.push_back({.kind = EventKind::process_hijacked,
                    .actor = actor,
                    .card = command.payment,
                    .battle_node = command.node});
  if (state.faction_for(*opponent) == Faction::microsoft)
    queue_restore(command.node, 1, {}, true);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::use_worker(Seat actor,
                                              const UseWorker &command,
                                              std::optional<Seat> defender) {
  const auto index = seat_index(actor);
  auto &area = state.play_areas[index];
  const auto worker = std::ranges::find(area, command.worker);
  auto &used = state.used_effects[index];
  if (worker == area.end() ||
      std::ranges::find(used, command.worker) != used.end())
    return CommandStatus::invalid_effect;
  const auto card = card_by_id(*worker);
  if (card.effect->effect != Effect::worker)
    return CommandStatus::invalid_effect;

  const auto *movement = std::get_if<MoveProcesses>(&command.action);
  const auto node =
      movement ? movement->from : std::get<StartBattle>(command.action).node;
  if (node_index(node) >= state.board.size() ||
      !state.map.matches(node, card.face.suit))
    return CommandStatus::invalid_effect;

  if (command.payment == command.worker) {
    area.erase(worker);
  } else {
    auto &hand = state.hands[index];
    const auto found = std::ranges::find(hand, command.payment);
    if (found == hand.end())
      return CommandStatus::card_not_in_hand;
    const auto suit = action_suit(actor, *found);
    if (suit != "Root" && suit != card.face.suit)
      return CommandStatus::invalid_effect;
    hand.erase(found);
  }
  used.push_back(command.worker);
  events.push_back(
      {.kind = EventKind::effect_used, .actor = actor, .card = command.worker});
  discard_card(command.payment);
  events.push_back(
      {.kind = EventKind::discarded, .actor = actor, .card = command.payment});
  refill_deck();
  return take_card_action(actor, command.action, defender);
}

CommandStatus
MatchSession::Frame::use_dynamic_linking(Seat actor,
                                         const UseDynamicLinking &command,
                                         std::optional<Seat> defender) {
  const auto index = seat_index(actor);
  const auto module = module_index(command.module);
  auto &used = state.used_effects[index];
  const auto &area = state.play_areas[index];
  if (module >= state.compiled_modules[index].size() ||
      std::ranges::find(area, command.effect) == area.end() ||
      card_by_id(command.effect).effect->effect != Effect::dynamic_linking ||
      std::ranges::find(used, command.effect) != used.end() ||
      state.exhausted_modules[index][module] >=
          state.compiled_modules[index][module])
    return CommandStatus::invalid_effect;
  ++state.exhausted_modules[index][module];
  used.push_back(command.effect);
  events.push_back({.kind = EventKind::effect_used,
                    .actor = actor,
                    .card = command.effect,
                    .module = command.module});
  return take_card_action(actor, command.action, defender);
}

CommandStatus
MatchSession::Frame::take_card_action(Seat actor, const CardAction &action,
                                      std::optional<Seat> target) {
  if (const auto *movement = std::get_if<MoveProcesses>(&action))
    return target ? CommandStatus::invalid_target
                  : move_for_effect(actor, *movement);
  if (state.faction_for(actor) == Faction::worm &&
      !exhaust_worm(Module::exploit))
    return CommandStatus::invalid_worm_action;
  return start_battle(actor, std::get<StartBattle>(action).node, target);
}

CommandStatus
MatchSession::Frame::move_for_effect(Seat actor, const MoveProcesses &command) {
  if (!state.worm || state.faction_for(actor) != Faction::worm)
    return move(actor, command);
  if (command.count != 1 || command.shuttle || !worm_at(command.from) ||
      node_index(command.to) >= state.board.size())
    return CommandStatus::invalid_worm_action;
  return move_worm(WormMove{command.to, false});
}

CommandStatus
MatchSession::Frame::continue_card_action(Seat actor, const CardAction &action,
                                          std::optional<NodeId> override_node,
                                          std::optional<Seat> target) {
  const auto previous_actor = std::exchange(modifier_actor, actor);
  const auto previous_node = std::exchange(sudo_node, override_node);
  const auto previous_use = sudo_used;
  const auto status = take_card_action(actor, action, target);
  modifier_actor = previous_actor;
  sudo_node = previous_node;
  sudo_used = previous_use;
  return status;
}

bool MatchSession::Frame::can_compile_automatically(Seat actor) const {
  const auto &hand = state.hands[seat_index(actor)];
  for (const auto id : hand) {
    const auto card = card_by_id(id);
    std::optional<CompileChoice> choice;
    if (card.effect && card.effect->effect == Effect::process_fork) {
      const auto node =
          std::ranges::find_if(state.map.nodes, [&](const CampusNode &item) {
            return faction_present(actor, item.id) &&
                   can_place_at(actor, item.id);
          });
      if (node == state.map.nodes.end())
        continue;
      choice = node->id;
    } else if (card.effect && card.effect->effect == Effect::package_theft) {
      const auto gift =
          std::ranges::find_if(hand, [id](CardId item) { return item != id; });
      const auto seats = state.turn_order.participating();
      const auto victim = std::ranges::find_if(seats, [&](Seat seat) {
        return seat != actor && !state.play_areas[seat_index(seat)].empty();
      });
      if (gift == hand.end() || victim == seats.end())
        continue;
      choice = CompiledCardTrade{*gift,
                                 state.play_areas[seat_index(*victim)].front()};
    }
    Frame probe{state, random, {}, {}};
    if (probe.compile(actor, {id, {}}, choice ? &*choice : nullptr, true) ==
        CommandStatus::accepted)
      return true;
  }
  return false;
}

void MatchSession::Frame::finish_build_automation(Seat actor) {
  auto &area = state.play_areas[seat_index(actor)];
  const auto automation = std::ranges::find_if(area, [](CardId card) {
    return card_by_id(card).effect->effect == Effect::build_automation;
  });
  events.push_back(
      {.kind = EventKind::effect_used, .actor = actor, .card = *automation});
  discard_card(*automation);
  area.erase(automation);
  refill_deck();
  if (state.winner) {
    state.turn->phase_offer.reset();
    return;
  }
  close_phase_offer();
}

void MatchSession::Frame::resolve_privilege_claim(Seat actor) {
  auto &area = state.play_areas[seat_index(actor)];
  const auto claim = std::ranges::find_if(area, [](CardId card) {
    return card_by_id(card).effect->effect == Effect::privilege_claim;
  });
  if (claim == area.end())
    return;
  events.push_back(
      {.kind = EventKind::effect_used, .actor = actor, .card = *claim});
  discard_card(*claim);
  area.erase(claim);
  refill_deck();
}

void MatchSession::Frame::collect_crash_dump(Seat owner, std::size_t count) {
  if (!count ||
      std::ranges::none_of(state.turn_order.participating(), [this](Seat seat) {
        return has_effect(seat, Effect::crash_dumps);
      }))
    return;
  state.crash_dump_processes[seat_index(owner)] += count;
  events.push_back({.kind = EventKind::crash_dump_collected,
                    .actor = owner,
                    .card = {},
                    .amount = count});
}

void MatchSession::Frame::resolve_crash_dumps(Seat actor, CardId card) {
  const auto total =
      std::accumulate(state.crash_dump_processes.begin(),
                      state.crash_dump_processes.end(), std::size_t{});
  ProcessCounts points{};
  points[seat_index(actor)] = total / 5;
  events.push_back({.kind = EventKind::effect_used,
                    .actor = actor,
                    .card = card,
                    .amount = points[seat_index(actor)]});
  state.crash_dump_processes.fill(0);
  score(points);
}

bool MatchSession::Frame::can_orchestrate(Seat actor) const {
  const auto &hand = state.hands[seat_index(actor)];
  return std::ranges::any_of(state.map.nodes, [&](const CampusNode &node) {
    if (std::ranges::none_of(
            state.turn_order.participating(),
            [&](Seat attacker) { return can_take_battle(attacker, node.id); }))
      return false;
    return std::ranges::any_of(hand, [&](CardId card) {
      const auto suit = card_by_id(card).face.suit;
      return suit == "Root" || state.map.matches(node.id, suit);
    });
  });
}

CommandStatus
MatchSession::Frame::orchestrate_battle(Seat actor,
                                        const OrchestrateBattle &command,
                                        std::optional<Seat> defender) {
  if (state.turn->phase_offer != Effect::remote_orchestration ||
      seat_index(command.attacker) >= state.turn_order.count ||
      node_index(command.node) >= state.board.size())
    return CommandStatus::invalid_effect;
  const auto index = seat_index(actor);
  auto &hand = state.hands[index];
  const auto payment = std::ranges::find(hand, command.payment);
  if (payment == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto suit = action_suit(actor, *payment);
  if (suit != "Root" && !state.map.matches(command.node, suit))
    return CommandStatus::invalid_effect;
  const auto &area = state.play_areas[index];
  const auto effect = std::ranges::find_if(area, [](CardId card) {
    return card_by_id(card).effect->effect == Effect::remote_orchestration;
  });
  state.orchestrating = *effect;
  events.push_back(
      {.kind = EventKind::effect_used, .actor = actor, .card = *effect});
  discard_card(*payment);
  events.push_back(
      {.kind = EventKind::discarded, .actor = actor, .card = *payment});
  hand.erase(payment);
  refill_deck();
  state.turn->phase_offer.reset();
  return take_card_action(command.attacker, StartBattle{command.node},
                          defender);
}

void MatchSession::Frame::finish_orchestration() {
  if (!state.winner && battle_pending())
    return;
  const auto actor = seat_index(state.active);
  const auto card = *state.orchestrating;
  std::erase(state.play_areas[actor], card);
  state.hands[actor].push_back(card);
  state.orchestrating.reset();
  if (state.winner)
    state.turn->init_effects.clear();
  else
    offer_init_effects();
}

bool MatchSession::Frame::battle_pending() const {
  return state.retry_attack || !state.movement_effects.empty() ||
         !state.suspended_before_roll.empty() || battle_responses_pending();
}

bool MatchSession::Frame::battle_responses_pending() const {
  return state.battle || state.before_roll || state.after_roll ||
         state.swarm_fault_battle || !state.scale_bounties.empty() ||
         state.bears_ability || state.bears_capture ||
         !state.bears_dispersals.empty() || state.damage || state.storage_hub ||
         state.restore || (state.aws && !state.aws->outage.empty()) ||
         !gnu_responses().empty();
}

bool MatchSession::Frame::can_take_battle(Seat attacker, NodeId node,
                                          std::optional<Seat> defender) const {
  if (std::ranges::none_of(state.turn_order.participating(), [&](Seat seat) {
        return (!defender || defender == seat) &&
               can_start_battle(attacker, node, seat);
      }))
    return false;
  return state.faction_for(attacker) != Faction::worm || !state.worm ||
         std::ranges::any_of(state.worm->view.modules,
                             [](const WormModule &module) {
                               return module.type == Module::exploit &&
                                      module.ready && !module.damaged;
                             });
}

void MatchSession::Frame::offer_retry_attack() {
  if (!state.winner && (battle_responses_pending() ||
                        (state.swarm_loot_battle && state.swarm_loot_resolved)))
    return;
  const auto candidate = *state.retry_candidate;
  state.retry_candidate.reset();
  if (!state.winner && can_take_battle(candidate.attacker, candidate.node))
    state.retry_attack = candidate;
}

CommandStatus
MatchSession::Frame::resolve_retry_attack(Seat actor,
                                          const ResolveRetryAttack &command,
                                          std::optional<Seat> defender) {
  const auto prompt = *state.retry_attack;
  state.retry_attack.reset();
  if (!command.retry)
    return defender ? CommandStatus::invalid_target : CommandStatus::accepted;
  settle_battle_card(actor, prompt.card, std::nullopt, prompt.node);
  return take_card_action(actor, StartBattle{prompt.node}, defender);
}

void MatchSession::Frame::queue_movement_effects(Seat actor,
                                                 CampusLocation destination) {
  if (actor != state.active)
    return;
  MovementEffectPrompt prompt{actor, destination, {}};
  for (const auto card : state.play_areas[seat_index(actor)]) {
    const auto effect = card_by_id(card).effect->effect;
    if (effect == Effect::pipeline ||
        (effect == Effect::follow_up_execution &&
         std::holds_alternative<NodeId>(destination)))
      prompt.cards.push_back(card);
  }
  if (!prompt.cards.empty())
    state.movement_effects.push_back({std::move(prompt), {}});
}

void MatchSession::Frame::advance_movement_effects() {
  if (state.winner) {
    state.movement_effects.clear();
    state.suspended_before_roll.clear();
    return;
  }
  while (!state.retry_attack && !battle_responses_pending()) {
    if (!state.suspended_before_roll.empty() &&
        state.movement_effects.size() ==
            state.suspended_before_roll.back().parent_depth) {
      auto suspended = std::move(state.suspended_before_roll.back());
      state.suspended_before_roll.pop_back();
      state.before_roll = std::move(suspended.window);
      state.retry_candidate = suspended.retry_candidate;
      advance_before_roll();
      if (state.retry_candidate)
        offer_retry_attack();
      continue;
    }
    if (state.movement_effects.empty())
      return;
    auto &pending = state.movement_effects.back();
    const auto actor = pending.prompt.actor;
    const auto &area = state.play_areas[seat_index(actor)];
    std::erase_if(pending.prompt.cards, [&](CardId card) {
      if (std::ranges::find(area, card) == area.end())
        return true;
      const auto effect = card_by_id(card).effect->effect;
      return effect == Effect::follow_up_execution &&
             !can_take_battle(actor,
                              std::get<NodeId>(pending.prompt.destination));
    });
    if (!pending.prompt.cards.empty())
      return;
    const auto completed = std::move(pending);
    state.movement_effects.pop_back();
    if (completed.continuation &&
        continue_card_action(
            actor, *completed.continuation, completed.sudo_node,
            completed.continuation_target) != CommandStatus::accepted) {
      const auto *move = std::get_if<MoveProcesses>(&*completed.continuation);
      events.push_back(
          {.kind = EventKind::compound_action_skipped,
           .actor = actor,
           .card = {},
           .battle_node =
               move ? move->to
                    : std::get<StartBattle>(*completed.continuation).node});
    }
    if (completed.closes_phase_offer)
      close_phase_offer();
  }
}

CommandStatus MatchSession::Frame::resolve_movement_effect(
    Seat actor, const ResolveMovementEffect &command,
    std::optional<Seat> defender) {
  auto &prompt = state.movement_effects.back().prompt;
  if (defender && (!command.card || command.move))
    return CommandStatus::invalid_target;
  if (!command.card) {
    if (command.move)
      return CommandStatus::invalid_effect;
    prompt.cards.clear();
    return CommandStatus::accepted;
  }
  const auto card = *command.card;
  const auto selected = std::ranges::find(prompt.cards, card);
  if (selected == prompt.cards.end())
    return CommandStatus::invalid_effect;
  const auto effect = card_by_id(card).effect->effect;
  if ((effect == Effect::pipeline) != command.move.has_value())
    return CommandStatus::invalid_effect;

  const auto destination = prompt.destination;
  prompt.cards.erase(selected);
  std::erase(state.play_areas[seat_index(actor)], card);
  state.hands[seat_index(actor)].push_back(card);
  events.push_back(
      {.kind = EventKind::effect_used, .actor = actor, .card = card});
  if (!command.move)
    return take_card_action(actor, StartBattle{std::get<NodeId>(destination)},
                            defender);
  if (const auto *move = std::get_if<MoveProcesses>(&*command.move)) {
    if (destination != CampusLocation{move->from} &&
        destination != CampusLocation{move->to})
      return CommandStatus::invalid_effect;
    return move_for_effect(actor, *move);
  }
  const auto &move = std::get<WormMove>(*command.move);
  if (state.faction_for(actor) != Faction::worm || !state.worm || move.hop ||
      !std::holds_alternative<NodeId>(move.to) ||
      (destination != state.worm->view.pawn && destination != move.to) ||
      node_index(std::get<NodeId>(move.to)) >= state.board.size())
    return CommandStatus::invalid_effect;
  return move_worm(move);
}

bool MatchSession::Frame::can_batch_move() const {
  if (state.worm && state.faction_for(state.active) == Faction::worm) {
    return std::ranges::any_of(state.map.nodes, [&](const CampusNode &node) {
      Frame probe{state, random, {}, {}};
      return probe.move_worm({node.id, false}) == CommandStatus::accepted;
    });
  }
  return std::ranges::any_of(state.map.nodes, [&](const CampusNode &origin) {
    return std::ranges::any_of(state.map.nodes, [&](const CampusNode &target) {
      return validate_move(state.active, {origin.id, target.id, 1}) ==
                 CommandStatus::accepted ||
             (state.map.shuttle == origin.id &&
              validate_move(state.active, {origin.id, target.id, 1, true}) ==
                  CommandStatus::accepted);
    });
  });
}

bool MatchSession::Frame::offer_batch_processing() {
  const auto &area = state.play_areas[seat_index(state.active)];
  const auto card = std::ranges::find_if(area, [](CardId id) {
    return card_by_id(id).effect->effect == Effect::batch_processing;
  });
  if (card == area.end())
    return false;
  if (!can_batch_move()) {
    discard_batch_processing(*card);
    return false;
  }
  state.turn->phase_offer = Effect::batch_processing;
  return true;
}

CommandStatus MatchSession::Frame::batch_move(const BatchMove &command,
                                              std::optional<Seat> defender) {
  if (state.turn->phase_offer != Effect::batch_processing)
    return CommandStatus::wrong_phase;
  const auto actor = state.active;
  const auto &area = state.play_areas[seat_index(actor)];
  const auto effect = std::ranges::find_if(area, [](CardId id) {
    return card_by_id(id).effect->effect == Effect::batch_processing;
  });
  events.push_back(
      {.kind = EventKind::effect_used, .actor = actor, .card = *effect});
  NodeId destination{};
  CommandStatus status{};
  if (const auto *ordinary = std::get_if<MoveProcesses>(&command.move)) {
    destination = ordinary->to;
    status = move_for_effect(actor, *ordinary);
  } else {
    const auto &worm_move = std::get<WormMove>(command.move);
    const auto *node = std::get_if<NodeId>(&worm_move.to);
    if (!state.worm || state.faction_for(actor) != Faction::worm ||
        worm_move.hop || !node || node_index(*node) >= state.board.size())
      return CommandStatus::invalid_worm_action;
    destination = *node;
    status = move_worm(worm_move);
  }
  if (status != CommandStatus::accepted)
    return status;
  if ((defender || can_take_battle(actor, destination)) &&
      !can_start_battle(actor, destination, defender))
    return CommandStatus::invalid_target;
  state.turn->phase_offer.reset();
  state.batch_processing =
      PendingBatchProcessing{*effect, destination, defender};
  return CommandStatus::accepted;
}

void MatchSession::Frame::discard_batch_processing(CardId card) {
  std::erase(state.play_areas[seat_index(state.active)], card);
  discard_card(card);
  events.push_back(
      {.kind = EventKind::discarded, .actor = state.active, .card = card});
  refill_deck();
}

void MatchSession::Frame::advance_batch_processing() {
  auto &batch = *state.batch_processing;
  if (state.winner) {
    state.batch_processing.reset();
    return;
  }
  if (battle_pending())
    return;
  if (batch.destination) {
    const auto node = *batch.destination;
    batch.destination.reset();
    if (can_start_battle(state.active, node, batch.defender) &&
        take_card_action(state.active, StartBattle{node}, batch.defender) ==
            CommandStatus::accepted)
      return;
    discard_batch_processing(batch.card);
  }
  state.batch_processing.reset();
  start_run();
}

void MatchSession::Frame::offer_init_effects() {
  auto &turn = *state.turn;
  if (turn.init_effects.size() == 1) {
    select_init_effect({turn.init_effects.front()});
  } else if (turn.init_effects.empty()) {
    finish_init_start();
  }
}

CommandStatus
MatchSession::Frame::select_init_effect(const SelectInitEffect &command) {
  auto &turn = *state.turn;
  const auto found = std::ranges::find(turn.init_effects, command.card);
  if (found == turn.init_effects.end())
    return CommandStatus::init_order_required;
  turn.init_effects.erase(found);
  const auto effect = card_by_id(command.card).effect->effect;
  if (effect == Effect::backbone_telemetry) {
    resolve_backbone_telemetry();
    offer_init_effects();
  } else if (effect == Effect::crash_dumps) {
    resolve_crash_dumps(state.active, command.card);
    if (state.winner)
      turn.init_effects.clear();
    else
      offer_init_effects();
  } else {
    turn.phase_offer = effect;
  }
  return CommandStatus::accepted;
}

void MatchSession::Frame::resolve_backbone_telemetry() {
  auto &area = state.play_areas[seat_index(state.active)];
  const auto shown = std::ranges::find_if(area, [](CardId card) {
    return card_by_id(card).effect->effect == Effect::backbone_telemetry;
  });
  if (shown == area.end())
    return;
  const auto trigger = *shown;
  events.push_back(
      {.kind = EventKind::effect_used, .actor = state.active, .card = trigger});
  for (const auto &node : state.map.nodes) {
    if (state.deck.empty())
      break;
    if (faction_present(state.active, node.id) &&
        std::ranges::any_of(state.map.backbones(), [&](CampusLink edge) {
          return edge.first == node.id || edge.second == node.id;
        }))
      draw(state.active);
  }
  area.erase(shown);
  discard_card(trigger);
  refill_deck();
}

CommandStatus MatchSession::Frame::begin_exchange(Seat actor, Seat recipient,
                                                  CardId card) {
  auto &other_hand = state.hands[seat_index(recipient)];
  if (state.turn->phase != Phase::init || other_hand.empty())
    return CommandStatus::invalid_effect;
  const auto found =
      other_hand.begin() + bounded_draw(random, other_hand.size());
  const auto received = *found;
  other_hand.erase(found);
  state.hands[seat_index(actor)].push_back(received);
  events.push_back(
      {.kind = EventKind::effect_used, .actor = actor, .card = card});
  events.push_back({.kind = EventKind::exchange_received,
                    .actor = actor,
                    .card = received,
                    .card_viewer = actor,
                    .affected_seat = recipient});
  state.used_effects[seat_index(actor)].push_back(card);
  state.exchange_giver = actor;
  state.exchange_recipient = recipient;
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::exchange_gift(Seat actor,
                                                 const ExchangeGift &gift) {
  auto &hand = state.hands[seat_index(actor)];
  const auto found = std::ranges::find(hand, gift.card);
  if (found == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto recipient = *state.exchange_recipient;
  state.hands[seat_index(recipient)].push_back(gift.card);
  hand.erase(found);
  events.push_back({.kind = EventKind::exchange_gifted,
                    .actor = actor,
                    .card = gift.card,
                    .card_viewer = actor,
                    .affected_seat = recipient});
  state.exchange_giver.reset();
  state.exchange_recipient.reset();
  return CommandStatus::accepted;
}

void MatchSession::Frame::draw_sync_cards(std::size_t draws) {
  while (!state.winner && draws && !state.deck.empty()) {
    draw(state.active);
    --draws;
  }
}

CommandStatus
MatchSession::Frame::choose_effect_cards(Seat actor,
                                         const ChooseEffectCards &command) {
  auto &area = state.play_areas[seat_index(actor)];
  const auto found = std::ranges::find(area, command.effect);
  if (found == area.end())
    return CommandStatus::invalid_effect;
  const auto effect = card_by_id(*found).effect->effect;
  if (state.turn->phase_offer != effect)
    return CommandStatus::invalid_effect;

  events.push_back(
      {.kind = EventKind::effect_used, .actor = actor, .card = *found});
  if (effect == Effect::zero_day) {
    if (command.cards.size() != 1)
      return CommandStatus::invalid_effect;
    const auto enemy =
        std::ranges::find_if(state.turn_order.participating(), [&](Seat seat) {
          const auto &compiled = state.play_areas[seat_index(seat)];
          return seat != actor &&
                 std::ranges::find(compiled, command.cards.front()) !=
                     compiled.end();
        });
    if (enemy == state.turn_order.participating().end())
      return CommandStatus::invalid_effect;
    auto &other = state.play_areas[seat_index(*enemy)];
    discard_card(command.cards.front());
    events.push_back({EventKind::discarded, *enemy, command.cards.front()});
    std::erase(other, command.cards.front());
  } else if (effect == Effect::data_broker) {
    if (command.cards.empty())
      return CommandStatus::invalid_effect;
    auto &hand = state.hands[seat_index(actor)];
    for (const auto payment : command.cards) {
      const auto card = std::ranges::find(hand, payment);
      if (card == hand.end())
        return CommandStatus::card_not_in_hand;
      hand.erase(card);
      discard_card(payment);
      events.push_back({EventKind::discarded, actor, payment});
    }
    refill_deck();
    draw_sync_cards(command.cards.size() + 1);
  } else if (effect == Effect::interrupt_handler) {
    if (command.cards.size() != 1)
      return CommandStatus::invalid_effect;
    const auto target = std::ranges::find(state.discard, command.cards.front());
    if (target == state.discard.end() || !card_by_id(*target).face.interrupt)
      return CommandStatus::invalid_effect;
    events.push_back({.kind = EventKind::interrupt_recovered,
                      .actor = actor,
                      .card = *target});
    state.hands[seat_index(actor)].push_back(*target);
    state.discard.erase(target);
    state.sync_draws_offered = 0;
    state.turn->phase_offer.reset();
    return CommandStatus::accepted;
  } else {
    return CommandStatus::invalid_effect;
  }

  discard_card(*found);
  area.erase(found);
  refill_deck();
  close_phase_offer();
  return CommandStatus::accepted;
}

}  // namespace sudo_game
