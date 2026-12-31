#include "match.hpp"

#include "random.hpp"
#include "scoring.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace sudo_game {
namespace {

constexpr std::uint32_t card_only_record_version = 1;
constexpr std::uint32_t movement_record_version = 2;
constexpr std::uint32_t battle_record_version = 3;
constexpr std::uint32_t infrastructure_record_version = 4;
constexpr std::uint32_t standard_setup_record_version = 5;
constexpr std::uint32_t phase_record_version = 6;
constexpr std::uint32_t microsoft_record_version = 7;
constexpr std::uint32_t license_record_version = 8;
constexpr std::uint32_t casualty_record_version = 9;
constexpr std::uint32_t ibm_record_version = 10;
constexpr std::uint32_t persistent_record_version = 11;
constexpr std::uint32_t timed_record_version = 12;
constexpr std::uint32_t battle_effect_record_version = 13;
constexpr std::uint32_t immediate_record_version = 14;
constexpr std::uint32_t gnu_repo_record_version = 15;
constexpr std::uint32_t gnu_distribution_record_version = 16;
constexpr std::uint32_t gnu_copyleft_record_version = 17;
constexpr std::uint32_t worm_setup_record_version = 18;
constexpr std::uint32_t worm_combat_record_version = 19;
constexpr std::uint32_t worm_action_record_version = 20;
constexpr std::uint32_t virus_record_version = 21;
constexpr std::uint32_t backbone_record_version = 22;
constexpr std::uint32_t fixed_maps_record_version = 23;
constexpr std::uint32_t outage_record_version = 24;
constexpr std::uint32_t advanced_record_version = 25;
constexpr std::uint32_t deck_record_version = 26;
constexpr std::uint32_t landmark_record_version = 27;
constexpr std::uint32_t alternate_effect_record_version = 28;
constexpr std::uint32_t movement_effect_record_version = 29;
constexpr std::uint32_t immediate_choice_record_version = 30;
constexpr std::uint32_t control_effect_record_version = 31;
constexpr std::uint32_t worker_record_version = 32;
constexpr std::uint32_t build_automation_record_version = 33;
constexpr std::uint32_t aggressive_record_version = 34;
constexpr std::uint32_t before_roll_record_version = 35;
constexpr std::uint32_t exception_handler_record_version = 36;
constexpr std::uint32_t dynamic_linking_record_version = 37;
constexpr std::uint32_t privilege_claim_record_version = 38;
constexpr std::uint32_t crash_dumps_record_version = 39;
constexpr std::uint32_t orchestration_record_version = 40;
constexpr std::uint32_t batch_record_version = 41;
constexpr std::uint32_t retry_record_version = 42;
constexpr std::uint32_t movement_follow_up_record_version = 43;
constexpr std::uint32_t action_modifiers_record_version = 44;
constexpr std::uint32_t targeted_battle_record_version = 45;
constexpr std::uint32_t roster_record_version = 46;
constexpr std::uint32_t monopoly_record_version = 47;
constexpr std::uint32_t draft_record_version = 48;
constexpr std::uint32_t faction_target_record_version = 49;
constexpr std::uint32_t deck_target_record_version = 50;
constexpr std::uint32_t landmark_relocation_record_version = 51;
constexpr std::uint32_t aws_record_version = 52;
constexpr std::uint32_t att_record_version = 53;
constexpr std::uint32_t botnet_record_version = 54;
constexpr std::uint32_t swarm_record_version = 55;
constexpr std::uint32_t scale_record_version = 56;
constexpr std::uint32_t spacex_record_version = 57;
constexpr std::uint32_t crowd_record_version = 58;
constexpr std::uint32_t bears_record_version = 59;
constexpr std::uint32_t worm_pack_record_version = 60;
constexpr std::uint32_t aws_distribution_record_version = 61;
constexpr std::uint32_t spacex_uplink_record_version = 62;
constexpr std::uint32_t record_version = spacex_uplink_record_version;
constexpr std::size_t starting_hand = 3;
constexpr std::size_t hand_limit = 5;

std::size_t roster_size(const FactionRoster &roster, WormPack pack) {
  std::array<bool, static_cast<std::size_t>(Faction::count)> used{};
  std::size_t count = 0;
  for (const auto faction : roster) {
    if (!faction)
      continue;
    const auto index = static_cast<std::size_t>(*faction);
    if (index >= used.size() || used[index] || roster[count] != faction)
      return 0;
    used[index] = true;
    ++count;
  }
  const auto first = used[static_cast<std::size_t>(Faction::worm)];
  const auto second = used[static_cast<std::size_t>(Faction::worm_two)];
  if ((second && (!first || !worm_pack_allows_two(pack))) ||
      (first && used[static_cast<std::size_t>(Faction::bears)]))
    return 0;
  return count;
}

bool valid_draft(const AdvancedSeats &draft, WormPack pack) {
  SeatOrder order;
  order.count = draft.players;
  std::mt19937 validation_random{};
  return AdvancedDraft::deal(order, draft.eligible, validation_random, pack)
      .has_value();
}

struct Losses {
  std::size_t processes;
  std::size_t services = 0;
};

Losses apply_hits(NodeState &node, Seat target, std::size_t hits,
                  StandardSetup *tracks) {
  auto &processes = node.processes[seat_index(target)];
  Losses losses{std::min(processes, hits)};
  processes -= losses.processes;
  for (auto &slot : node.slots) {
    const auto *service = std::get_if<Service>(&slot);
    if (losses.processes + losses.services < hits && service &&
        service->owner == target) {
      if (tracks && static_cast<std::size_t>(service->type) <
                        tracks->service_tracks.size())
        ++tracks->service_tracks[static_cast<std::size_t>(service->type)];
      slot = std::monostate{};
      ++losses.services;
    }
  }
  return losses;
}

}  // namespace

void MatchSession::Frame::refill_deck() {
  if (!state.deck.empty())
    return;
  if (state.spacex && !state.spacex->constellation.empty()) {
    auto &cards = state.spacex->constellation;
    state.discard.insert(state.discard.end(), cards.begin(), cards.end());
    cards.clear();
  }
  if (state.discard.empty())
    return;
  state.deck.swap(state.discard);
  shuffle(state.deck, random);
  events.push_back({EventKind::reshuffled, {}, {}});
}

void MatchSession::Frame::draw(Seat actor) {
  const auto index = seat_index(actor);
  const bool from_constellation = state.spacex &&
                                  !state.spacex->constellation.empty() &&
                                  state.orbital_draw_preference[index];
  auto &source = from_constellation ? state.spacex->constellation : state.deck;
  const auto card = source.back();
  source.pop_back();
  state.orbital_draw_preference[index] = false;
  state.hands[index].push_back(card);
  events.push_back(
      {from_constellation ? EventKind::orbit_drawn : EventKind::drew, actor,
       card,
       (from_constellation || state.faction_for(actor) == Faction::att)
           ? std::nullopt
           : std::optional{actor}});
  refill_deck();
}

CommandStatus
MatchSession::Frame::keep_starting_hand(Seat actor,
                                        const KeepStartingHand &command) {
  const auto index = seat_index(actor);
  auto &hand = state.hands[index];
  std::vector<CardId> kept;
  std::vector<CardId> returned;
  for (const auto card : hand) {
    if (std::ranges::find(command.cards, card) != command.cards.end())
      kept.push_back(card);
    else
      returned.push_back(card);
  }
  if (kept.size() != command.cards.size())
    return CommandStatus::invalid_starting_hand;
  hand = std::move(kept);
  auto &choices = *state.starting_hands;
  choices[index] = std::move(returned);
  events.push_back(
      {.kind = EventKind::starting_hand_kept, .actor = actor, .card = {}});
  const auto participating = std::span{choices}.first(state.turn_order.count);
  if (std::ranges::all_of(
          participating, [](const auto &cards) { return cards.has_value(); })) {
    for (const auto &cards : participating)
      state.deck.insert(state.deck.end(), cards->begin(), cards->end());
    shuffle(state.deck, random);
    state.starting_hands.reset();
    start_turn();
  }
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::validate_move(Seat actor,
                                                 const MoveProcesses &command,
                                                 MovementRule rule) const {
  if (command.from == command.to ||
      node_index(command.from) >= state.board.size() ||
      node_index(command.to) >= state.board.size() ||
      state.bricked_nodes[node_index(command.to)])
    return CommandStatus::move_requires_link;
  if (botnet_lockout(actor, command.from))
    return CommandStatus::locked_out;
  const bool linked = command.shuttle
                          ? !state.used_shuttle &&
                                state.map.shuttle == command.from &&
                                state.map.shuttle_can_reach(command.to)
                          : state.map.movement_link(command.from, command.to);
  const auto edge_matches = [&](CampusLink edge) {
    return (edge.first == command.from && edge.second == command.to) ||
           (edge.first == command.to && edge.second == command.from);
  };
  const bool long_lines = !command.shuttle &&
                          (state.faction_for(actor) == Faction::att ||
                           state.faction_for(actor) == Faction::spacex) &&
                          state.map.backbone_connects(command.from, command.to);
  const bool transit = state.att && state.att->transit &&
                       actor == state.active &&
                       std::ranges::any_of(state.map.backbones(), edge_matches);
  const bool vpn = has_effect(actor, Effect::vpn) &&
                   std::ranges::any_of(state.map.backbones(), edge_matches);
  const bool overlay = has_effect(actor, Effect::overlay_network) &&
                       compilation_piece_at(actor, command.from) &&
                       compilation_piece_at(actor, command.to);
  const auto shares_suit = [&] {
    for (const auto suit : {"Compute", "Storage", "Network", "Orbital"}) {
      if (state.map.matches(command.from, suit) &&
          state.map.matches(command.to, suit))
        return true;
    }
    return false;
  };
  if (rule == MovementRule::same_suit
          ? !shares_suit()
          : (!linked && (command.shuttle ||
                         (!vpn && !overlay && !long_lines && !transit)))) {
    return CommandStatus::move_requires_link;
  }
  const auto player = seat_index(actor);
  auto &origin = state.board[node_index(command.from)];
  if (command.count == 0 || command.count > origin.processes[player]) {
    return CommandStatus::invalid_process_count;
  }
  const bool must_rule =
      (command.shuttle &&
       state.record_version >= landmark_relocation_record_version) ||
      (rule == MovementRule::normal && !long_lines &&
       state.faction_for(actor) != Faction::botnet &&
       !has_effect(actor, Effect::privilege_escalation));
  if (must_rule && !rules_at(actor, command.from) &&
      !rules_at(actor, command.to)) {
    return CommandStatus::move_requires_rule;
  }
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::move(Seat actor,
                                        const MoveProcesses &command,
                                        MovementRule rule) {
  const auto status = validate_move(actor, command, rule);
  if (status != CommandStatus::accepted)
    return status;
  const auto player = seat_index(actor);
  auto &origin = state.board[node_index(command.from)];
  auto &destination = state.board[node_index(command.to)];
  origin.processes[player] -= command.count;
  destination.processes[player] += command.count;
  events.push_back({EventKind::moved, actor, {}, {}, command});
  if (command.shuttle) {
    state.map.shuttle = command.to;
    state.used_shuttle = true;
    if (!state.deck.empty())
      draw(actor);
  }
  if (state.gnu_copyleft && state.gnu &&
      state.faction_for(actor) != Faction::gnu &&
      state.gnu->adopted[node_index(command.to)])
    queue_copyleft(actor, command.to);
  queue_movement_effects(actor, command.to);
  return CommandStatus::accepted;
}

bool MatchSession::Frame::can_start_battle(Seat actor, NodeId node,
                                           std::optional<Seat> chosen) const {
  return battle_defender(actor, node, chosen).has_value();
}

std::optional<Seat>
MatchSession::Frame::battle_defender(Seat actor, NodeId node,
                                     std::optional<Seat> chosen) const {
  const auto index = node_index(node);
  if (index >= state.board.size())
    return std::nullopt;

  std::optional<Seat> defender;
  for (const auto seat : state.turn_order.participating()) {
    if (seat == actor || (chosen && chosen != seat) ||
        (battle_processes(actor, seat, node) == 0 && !(worm_at(actor, node))))
      continue;
    const auto faction = state.faction_for(seat);
    const bool tokens_targetable =
        (faction == Faction::microsoft && state.manual_casualties) ||
        (faction == Faction::gnu && state.gnu_copyleft) ||
        worm_faction(faction) || faction == Faction::aws ||
        faction == Faction::att || faction == Faction::botnet ||
        faction == Faction::swarm || faction == Faction::scale ||
        faction == Faction::spacex || faction == Faction::crowdstrike ||
        faction == Faction::bears;
    if (!state.board[index].occupied_by(seat) &&
        !(tokens_targetable && faction_present(seat, node)))
      continue;
    if (defender)
      return std::nullopt;
    defender = seat;
  }
  return defender;
}

CommandStatus MatchSession::Frame::open_link(Seat actor,
                                             const OpenLink &command) {
  if (state.opened_link_this_turn ||
      !state.map.open_link(command.from, command.to))
    return CommandStatus::invalid_open_link;
  const auto present = [&](NodeId node) {
    return faction_present(actor, node);
  };
  if (!present(command.from) && !present(command.to))
    return CommandStatus::invalid_open_link;
  auto &hand = state.hands[seat_index(actor)];
  const auto card = std::ranges::find(hand, command.card);
  if (card == hand.end())
    return CommandStatus::card_not_in_hand;
  discard_card(*card);
  events.push_back({.kind = EventKind::link_opened,
                    .actor = actor,
                    .card = *card,
                    .move = MoveProcesses{command.from, command.to, 0}});
  hand.erase(card);
  refill_deck();
  state.opened_link_this_turn = true;
  SeatCounts points{};
  points[seat_index(actor)] = 1;
  score(points);
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::start_battle(Seat actor, NodeId node,
                                  std::optional<Seat> chosen,
                                  std::optional<Seat> instigator) {
  const auto defender = battle_defender(actor, node, chosen);
  if (!defender) {
    return CommandStatus::battle_requires_two_sides;
  }
  state.battle = PendingBattle{{.node = node,
                                .attacker = actor,
                                .window = BattleWindow::defender_interrupt,
                                .exception_handler_available = has_effect(
                                    *defender, Effect::exception_handler),
                                .defender = *defender,
                                .instigator = instigator},
                               {}};
  const auto &area = state.play_areas[seat_index(actor)];
  const auto retry = std::ranges::find_if(area, [](CardId card) {
    return card_by_id(card).effect->effect == Effect::retry_attack;
  });
  if (retry != area.end())
    state.retry_candidate = RetryAttackPrompt{actor, node, *retry};
  events.push_back({.kind = EventKind::battle_started,
                    .actor = actor,
                    .card = {},
                    .battle_node = node,
                    .battle_defender = defender});
  return CommandStatus::accepted;
}

void MatchSession::Frame::roll_battle(const BattlePrompt &prompt) {
  const auto first = bounded_draw(random, 4);
  const auto second = bounded_draw(random, 4);
  const auto [defense_roll, attack_roll] = std::minmax(first, second);
  const auto rolls = state.gnu_copyleft && state.gnu &&
                             state.faction_for(prompt.defender) == Faction::gnu
                         ? std::array{defense_roll, attack_roll}
                         : std::array{attack_roll, defense_roll};
  if (state.persistent_battle_effects)
    offer_battle_effects(prompt, rolls);
  else
    resolve_rolled_battle(prompt, rolls, {});
}

void MatchSession::Frame::resolve_rolled_battle(
    const BattlePrompt &prompt, std::array<std::size_t, 2> rolls,
    const BattleModifiers &modifiers) {
  if (offer_swift_strike(prompt, rolls, modifiers))
    return;
  auto &node = state.board[node_index(prompt.node)];
  const auto bears_profile =
      state.bears && state.bears->active &&
              state.faction_for(prompt.attacker) == Faction::bears
          ? std::optional{state.bears->cells[*state.bears->active].profile}
          : std::nullopt;
  const bool arbiter = bears_profile == CellProfile::arbiter &&
                       prompt.bears_operation == BearsOperation::assault;
  const bool shield = bears_profile == CellProfile::shield &&
                      prompt.bears_operation == BearsOperation::escape;
  if ((arbiter || shield) && !prompt.bears_battle_ability) {
    state.bears_ability = PendingBearsAbility{prompt, rolls, modifiers};
    return;
  }
  const auto exchange_hits = prompt.bears_battle_ability.value_or(false);
  const auto attacker_index = seat_index(prompt.attacker);
  const auto defender_index = seat_index(prompt.defender);
  const bool worm_attacker = worm_faction(state.faction_for(prompt.attacker)) &&
                             worm_at(prompt.attacker, prompt.node);
  const bool worm_defender = worm_faction(state.faction_for(prompt.defender)) &&
                             worm_at(prompt.defender, prompt.node);
  const auto attacker =
      worm_attacker
          ? worm_exploits(prompt.attacker)
          : battle_processes(prompt.attacker, prompt.defender, prompt.node);
  const auto supporter = orbital_defense(prompt);
  const auto responder = crowd_intervention(prompt);
  const auto allied_attacker = crowd_worm_support(prompt);
  auto supported = supporter ? node.processes[seat_index(*supporter)] : 0;
  if (responder && responder != supporter)
    supported += node.processes[seat_index(*responder)];
  const auto allied_hits =
      allied_attacker ? node.processes[seat_index(*allied_attacker)] : 0;
  const auto defender =
      worm_defender
          ? worm_exploits(prompt.defender)
          : battle_processes(prompt.defender, prompt.attacker, prompt.node) +
                supported;
  const auto protection =
      prompt.protector ? worm_exploits(*prompt.protector) : 0;
  const bool strike =
      state.ibm_queue && state.faction_for(prompt.attacker) == Faction::ibm &&
      state.standard->ibm->system_operator == IbmOperator::strike;
  const bool loot = state.swarm_loot_battle &&
                    state.swarm_loot_battle->node == prompt.node &&
                    state.swarm_loot_battle->attacker == prompt.attacker &&
                    state.swarm_loot_battle->defender == prompt.defender;
  const bool aggressive =
      swarm_at(prompt.attacker, prompt.node) &&
      state.swarm->objective == SwarmObjective::aggressive_optimization;
  auto attack_hits =
      (loot || modifiers.firewall[defender_index]
           ? 0
           : std::min(rolls[0], attacker + allied_hits)) +
      (defender == 0) + strike + aggressive + modifiers.brute_force +
      modifiers.extra_hits[attacker_index] + prompt.swift_hits[attacker_index];
  const auto &payload = state.botnet
                            ? state.botnet->payloads[node_index(prompt.node)]
                            : std::optional<BotnetToken>{};
  const bool backdoor = state.faction_for(prompt.defender) == Faction::botnet &&
                        payload && !payload->face_up;
  if (arbiter && exchange_hits)
    ++attack_hits;
  if (shield && exchange_hits && attack_hits)
    --attack_hits;
  auto rolled_defense = prompt.evict_to || modifiers.firewall[attacker_index]
                            ? 0
                            : std::min(rolls[1], defender + protection);
  if (shield && exchange_hits && rolled_defense)
    --rolled_defense;
  const auto defend_hits = rolled_defense + modifiers.intrusion_prevention +
                           modifiers.extra_hits[defender_index] + backdoor +
                           prompt.swift_hits[defender_index] +
                           (arbiter && exchange_hits);
  if (state.manual_casualties) {
    SeatCounts hits{};
    hits[seat_index(prompt.attacker)] = defend_hits;
    hits[defender_index] = attack_hits;
    begin_damage(prompt, rolls, hits);
    return;
  }
  auto *tracks = state.faction_actions ? &*state.standard : nullptr;
  const auto attacker_losses =
      apply_hits(node, prompt.attacker, defend_hits, tracks);
  const auto defender_losses =
      apply_hits(node, prompt.defender, attack_hits, tracks);
  events.push_back({.kind = EventKind::battle_result,
                    .actor = prompt.attacker,
                    .card = {},
                    .battle_result = BattleResult{
                        prompt.node, rolls, attacker_losses.processes,
                        defender_losses.processes, attacker_losses.services,
                        defender_losses.services}});
  SeatCounts points{};
  points[seat_index(prompt.attacker)] = defender_losses.services;
  points[defender_index] = attacker_losses.services;
  score(points);
  queue_restore(prompt.node, prompt.attacker == Seat::one
                                 ? attacker_losses.processes
                                 : defender_losses.processes);
}

void MatchSession::Frame::finish_interrupt(
    const InterruptContinuation &continuation) {
  if (state.gnu_copyleft && (state.copyleft || repo_trim_count())) {
    state.gnu_interrupt = continuation;
    return;
  }
  discard_interrupt(continuation.interrupt);
  refill_deck();
  const auto &prompt = continuation.battle;
  if (!state.winner &&
      (battle_processes(prompt.attacker, prompt.defender, prompt.node) != 0 ||
       (worm_faction(state.faction_for(prompt.attacker)) &&
        worm_at(prompt.attacker, prompt.node)))) {
    offer_before_roll(prompt);
  } else if (state.faction_for(prompt.defender) == Faction::spacex &&
             state.map.stations[node_index(prompt.node)] ==
                 GroundStation::starlink) {
    disrupt_starlinks(prompt.attacker);
  } else if (state.bears &&
             state.faction_for(prompt.attacker) == Faction::bears) {
    finish_bears_combat(prompt, 0, true);
  }
}

CommandStatus
MatchSession::Frame::respond_to_battle(Seat actor,
                                       const BattleResponse &response) {
  const auto pending = *state.battle;
  const auto &prompt = pending.prompt;
  if (response.interrupt) {
    auto &hand = state.hands[seat_index(actor)];
    const auto card = std::ranges::find(hand, *response.interrupt);
    if (card == hand.end()) {
      return CommandStatus::invalid_interrupt;
    }
    const auto suit = action_suit(actor, *card);
    if (!card_by_id(*card).face.interrupt ||
        (suit != "Root" && !state.map.matches(prompt.node, suit))) {
      return CommandStatus::invalid_interrupt;
    }
    events.push_back({.kind = EventKind::interrupt_played,
                      .actor = actor,
                      .card = *card,
                      .battle_node = prompt.node});
    hand.erase(card);
  }

  if (prompt.window == BattleWindow::defender_interrupt && response.interrupt) {
    state.battle->prompt.window = BattleWindow::attacker_counter;
    state.battle->prompt.exception_handler_available = false;
    state.battle->defender_interrupt = response.interrupt;
    return CommandStatus::accepted;
  }

  state.battle.reset();
  if (!pending.defender_interrupt) {
    offer_before_roll(prompt);
    return CommandStatus::accepted;
  }
  if (response.interrupt) {
    discard_interrupt(*pending.defender_interrupt);
    discard_interrupt(*response.interrupt);
    refill_deck();
    offer_before_roll(prompt);
    return CommandStatus::accepted;
  }

  auto &node = state.board[node_index(prompt.node)];
  const InterruptContinuation continuation{prompt, *pending.defender_interrupt};
  const bool sandbox =
      state.base_effects &&
      std::ranges::any_of(
          state.play_areas[seat_index(prompt.attacker)], [](CardId card) {
            return card_by_id(card).effect->effect == Effect::sandbox;
          });
  if (sandbox) {
    finish_interrupt(continuation);
    return CommandStatus::accepted;
  }
  if (state.manual_casualties) {
    SeatCounts hits{};
    hits[seat_index(prompt.attacker)] = pending.interrupt_hits;
    begin_damage(prompt, {}, hits, continuation);
    return CommandStatus::accepted;
  }
  auto *tracks = state.faction_actions ? &*state.standard : nullptr;
  const auto losses =
      apply_hits(node, prompt.attacker, pending.interrupt_hits, tracks);
  events.push_back(
      {.kind = EventKind::battle_result,
       .actor = prompt.attacker,
       .card = {},
       .battle_result = BattleResult{
           prompt.node, {}, losses.processes, 0, losses.services}});
  SeatCounts points{};
  points[seat_index(prompt.defender)] = losses.services;
  score(points);
  if (prompt.attacker != Seat::one ||
      !queue_restore(prompt.node, losses.processes, continuation))
    finish_interrupt(continuation);
  return CommandStatus::accepted;
}

void MatchSession::Frame::score(SeatCounts points) {
  for (const auto seat : state.turn_order.participating()) {
    auto &worm = state.worms[seat_index(seat)];
    if (!worm || !worm->coercion_used)
      continue;
    const auto index = seat_index(seat);
    const auto &monopoly = state.active_monopolies[index];
    if (points[index] && (!monopoly || monopoly->score_retained)) {
      --points[index];
      worm->coercion_used = false;
    } else {
      settle_worm_coercion(seat);
    }
  }
  SeatArray<bool> has_marker{};
  for (const auto seat : state.turn_order.participating()) {
    const auto player = seat_index(seat);
    const auto &monopoly = state.active_monopolies[player];
    has_marker[player] = !monopoly || monopoly->score_retained;
  }
  award_points(state.turn_order, state.active, points, has_marker, state.scores,
               state.winner);
}

void MatchSession::Frame::refresh_services(Seat actor) {
  for (auto &node : state.board) {
    for (auto &slot : node.slots) {
      auto *service = std::get_if<Service>(&slot);
      if (service && service->owner == actor) {
        service->activated = false;
      }
    }
  }
}

void MatchSession::Frame::start_turn() {
  state.opened_link_this_turn = false;
  state.used_shuttle = false;
  state.used_landmarks.fill(false);
  if (state.spacex)
    state.spacex->opened_access = false;
  state.turn = StandardTurn{};
  state.used_effects[seat_index(state.active)].clear();
  state.used_abstraction.fill(false);
  if (auto &worm = state.worms[seat_index(state.active)]) {
    worm->used_special = false;
    worm->coercion.reset();
  }
  refresh_services(state.active);
  if (state.gnu && state.faction_for(state.active) == Faction::gnu) {
    state.gnu->activated.fill(false);
    state.gnu->sync_drew = false;
    state.gnu->distributed_this_init = false;
  }
  events.push_back(
      {.kind = EventKind::turn_started, .actor = state.active, .card = {}});
  events.push_back({.kind = EventKind::phase_started,
                    .actor = state.active,
                    .card = {},
                    .phase = Phase::init});
  if (monopoly_wins_at_init(state.active)) {
    state.winner = state.active;
    return;
  }
  if (state.record_version < movement_effect_record_version) {
    resolve_backbone_telemetry();
    for (const auto effect : {Effect::data_synchronization, Effect::zero_day,
                              Effect::data_broker}) {
      if (has_effect(state.active, effect)) {
        state.turn->phase_offer = effect;
        return;
      }
    }
    finish_init_start();
    return;
  }
  for (const auto card : state.play_areas[seat_index(state.active)]) {
    const auto effect = card_by_id(card).effect->effect;
    if (effect == Effect::data_synchronization || effect == Effect::zero_day ||
        effect == Effect::data_broker || effect == Effect::virtual_lan ||
        effect == Effect::backbone_telemetry ||
        effect == Effect::build_automation || effect == Effect::crash_dumps ||
        effect == Effect::remote_orchestration ||
        effect == Effect::spectrum_allocation)
      state.turn->init_effects.push_back(card);
  }
  if (state.att)
    offer_att_services();
  if (!state.att || !state.att->purchases_left)
    offer_init_effects();
}

bool MatchSession::Frame::has_effect(Seat actor, Effect effect) const {
  return std::ranges::any_of(state.play_areas[seat_index(actor)],
                             [effect](CardId card) {
                               return card_by_id(card).effect->effect == effect;
                             });
}

std::optional<Seat> MatchSession::Frame::ruler_at(NodeId node) const {
  const auto index = node_index(node);
  if (!state.standard)
    return state.board[index].ruler();

  const auto &standard = *state.standard;
  ProcessCounts token_strength{};
  const auto microsoft = standard.seat_for(Faction::microsoft);
  if (microsoft && has_effect(*microsoft, Effect::access_control_list)) {
    const bool owns_hq = standard.microsoft &&
                         !standard.headquarters_destroyed &&
                         standard.microsoft->headquarters == node;
    token_strength[seat_index(*microsoft)] =
        2 * (standard.licenses[index] + owns_hq);
  }
  const auto gnu = standard.seat_for(Faction::gnu);
  if (gnu && state.gnu && state.gnu->adopted[index] &&
      has_effect(*gnu, Effect::access_control_list))
    token_strength[seat_index(*gnu)] = 2;
  const auto priority =
      state.ibm_queue ? standard.seat_for(Faction::ibm) : std::nullopt;
  auto position = state.board[index];
  if (state.bears) {
    const auto seat = state.standard->seat_for(Faction::bears).value();
    position.processes[seat_index(seat)] += bears_cells_at(seat, node);
  }
  if (state.swarm && state.swarm->orchestrator == node)
    ++position.processes[seat_index(*standard.seat_for(Faction::swarm))];
  if (att_buyer_has_lease(state.active)) {
    const auto provider = state.standard->seat_for(Faction::att).value();
    auto &processes = position.processes[seat_index(provider)];
    position.processes[seat_index(state.active)] += processes;
    processes = 0;
  }
  return position.ruler(priority, token_strength);
}

bool MatchSession::Frame::compilation_piece_at(Seat actor, NodeId node) const {
  const auto index = node_index(node);
  if (index >= state.board.size())
    return false;
  if (state.faction_for(actor) == Faction::gnu && state.gnu)
    return state.gnu->adopted[index];
  if (state.faction_for(actor) == Faction::spacex && state.spacex)
    return state.map.stations[index] != GroundStation::none;
  if (state.faction_for(actor) == Faction::crowdstrike && state.crowdstrike)
    return state.crowdstrike->endpoints[index] != EndpointMode::none;
  if (state.faction_for(actor) == Faction::botnet && state.botnet)
    return state.botnet->payloads[index].has_value();
  return std::ranges::any_of(state.board[index].slots, [&](const auto &slot) {
    const auto *service = std::get_if<Service>(&slot);
    return service && service->owner == actor &&
           (service->type == ServiceType::labeling_center ||
            service->type == ServiceType::gpu_cluster ||
            service->type == ServiceType::build_server ||
            service->type == ServiceType::mainframe ||
            service->type == ServiceType::data_center ||
            service->type == ServiceType::billing_center ||
            (service->type == ServiceType::infected_host &&
             state.map.node(node).suit ==
                 virus_suit_name(state.virus->target)));
  });
}

bool MatchSession::Frame::rules_at(Seat actor, NodeId node) const {
  if (modifier_actor == actor && sudo_node == node) {
    sudo_used = true;
    return true;
  }
  return ruler_at(node) == actor;
}

void MatchSession::Frame::finish_init_start() {
  const auto faction = state.faction_for(state.active);
  if (faction == Faction::bears) {
    start_bears_init();
    return;
  }
  if (faction == Faction::crowdstrike) {
    start_crowd_init();
    return;
  }
  if (faction == Faction::spacex) {
    start_spacex_init();
    return;
  }
  if (faction == Faction::scale) {
    start_scale_init();
    return;
  }
  if (faction == Faction::swarm) {
    start_swarm_init(state.active);
    return;
  }
  if (faction == Faction::botnet) {
    start_botnet_turn();
    return;
  }
  if (faction == Faction::att) {
    start_att_turn(state.active);
    return;
  }
  if (faction == Faction::aws) {
    constexpr std::array recruitment{1U, 2U, 4U, 6U};
    recruit_aws_cloud(
        state.active,
        recruitment[aws_centers(state.active, ServiceType::data_center)]);
    return;
  }
  if (faction != Faction::microsoft) {
    if (faction == Faction::virus) {
      start_virus_init();
      return;
    }
    if (worm_faction(faction)) {
      start_worm_init();
      return;
    }
    if (faction == Faction::ibm && state.ibm_queue)
      reset_ibm_turn();
    if (faction != Faction::gnu &&
        state.hands[seat_index(state.active)].empty() && !state.deck.empty())
      draw(state.active);
    return;
  }
  if (state.interactive_licenses) {
    state.turn->awaiting_licenses = !place_init_licenses(PlaceInitLicenses{});
    return;
  }

  auto &standard = *state.standard;
  for (std::size_t index = 0; index < state.board.size(); ++index) {
    for (const auto &slot : state.board[index].slots) {
      const auto *service = std::get_if<Service>(&slot);
      if (service && service->type == ServiceType::license_generator &&
          standard.license_supply > 0) {
        --standard.license_supply;
        ++standard.licenses[index];
      }
    }
  }
}

bool MatchSession::Frame::before_turn_cleanup() const {
  if (state.turn->phase != Phase::sync)
    return true;
  switch (state.faction_for(state.active).value()) {
  case Faction::aws:
    return !state.aws->sync_drew;
  case Faction::gnu:
    return !state.gnu->sync_drew;
  case Faction::virus:
    return !state.virus->sync_drew;
  case Faction::botnet:
    return !state.botnet->sync_resolved;
  case Faction::swarm:
    return !state.swarm->sync_drew;
  case Faction::scale:
    return !state.scale->sync_drew;
  case Faction::spacex:
    return state.spacex->sync != SpaceXSyncStep::cleanup;
  case Faction::crowdstrike:
    return state.crowdstrike->sync != CrowdSyncStep::cleanup;
  case Faction::bears:
    return state.bears->sync != BearsSyncStep::cleanup;
  case Faction::att:
    return state.hands[seat_index(state.active)].size() > hand_limit;
  default:
    return false;
  }
}

CommandStatus MatchSession::Frame::check_phase(const Command &command) const {
  if (state.downlink_card) {
    const auto *compile = std::get_if<CompileModule>(&command);
    return compile && compile->card == state.downlink_card &&
                   compile->nodes.empty()
               ? CommandStatus::accepted
               : CommandStatus::spacex_choice_required;
  }
  if (std::holds_alternative<DrawFromConstellation>(command))
    return state.spacex ? CommandStatus::accepted : CommandStatus::wrong_phase;
  if (state.turn->phase_offer == Effect::spectrum_allocation)
    return std::holds_alternative<SpectrumAllocation>(command)
               ? CommandStatus::accepted
               : CommandStatus::spacex_choice_required;
  if (std::holds_alternative<SpectrumAllocation>(command))
    return CommandStatus::wrong_phase;
  if (!state.onboard_free_suits.empty() && !state.turn->phase_offer)
    return std::holds_alternative<OrbitalSyncCompile>(command) ||
                   std::holds_alternative<EndTurn>(command)
               ? CommandStatus::accepted
               : CommandStatus::spacex_choice_required;
  if (std::holds_alternative<OrbitalSyncCompile>(command))
    return CommandStatus::wrong_phase;
  if (state.att && state.att->purchases_left)
    return (std::holds_alternative<WormAction>(command) &&
            std::holds_alternative<WormCoerce>(
                std::get<WormAction>(command))) ||
                   std::holds_alternative<BuyAttService>(command) ||
                   std::holds_alternative<EndTurn>(command)
               ? CommandStatus::accepted
               : CommandStatus::att_purchase_pending;
  if (std::holds_alternative<BuyAttService>(command))
    return CommandStatus::wrong_phase;
  if (state.swarm && state.faction_for(state.active) == Faction::swarm &&
      (state.swarm->loot || !state.swarm->pending_modules.empty() ||
       !state.swarm->growth_sites.empty()))
    return check_swarm_phase(command);
  const auto claim = std::holds_alternative<ClaimMonopoly>(command);
  if (state.turn->phase_offer == Effect::privilege_claim || claim)
    return state.turn->phase_offer == Effect::privilege_claim && claim
               ? CommandStatus::accepted
               : CommandStatus::invalid_monopoly;
  if (std::holds_alternative<SelectInitEffect>(command))
    return state.turn->phase_offer || state.turn->init_effects.size() < 2
               ? CommandStatus::wrong_phase
               : CommandStatus::accepted;
  if (!state.turn->phase_offer && !state.turn->init_effects.empty())
    return CommandStatus::init_order_required;
  if (state.turn->phase_offer == Effect::build_automation)
    return std::holds_alternative<CompileModule>(command) ||
                   std::holds_alternative<EndTurn>(command)
               ? CommandStatus::accepted
               : CommandStatus::wrong_phase;
  if (state.turn->phase_offer == Effect::remote_orchestration)
    return std::holds_alternative<OrchestrateBattle>(command) ||
                   std::holds_alternative<EndTurn>(command)
               ? CommandStatus::accepted
               : CommandStatus::wrong_phase;
  if (state.turn->phase_offer == Effect::batch_processing)
    return std::holds_alternative<BatchMove>(command)
               ? CommandStatus::accepted
               : CommandStatus::batch_move_required;
  if (state.turn->phase_offer)
    return std::holds_alternative<UseEffect>(command) ||
                   std::holds_alternative<ChooseEffectCards>(command) ||
                   std::holds_alternative<EndTurn>(command)
               ? CommandStatus::accepted
               : CommandStatus::wrong_phase;
  const bool giving_licenses =
      std::holds_alternative<PlaceInitLicenses>(command);
  if (state.turn->awaiting_licenses)
    return giving_licenses ? CommandStatus::accepted
                           : CommandStatus::choose_init_licenses;
  if (giving_licenses)
    return CommandStatus::wrong_phase;
  if (std::holds_alternative<TakeMonopoly>(command) ||
      std::holds_alternative<ActivateMonopoly>(command))
    return state.turn->phase == Phase::run ? CommandStatus::accepted
                                           : CommandStatus::wrong_phase;
  if (std::holds_alternative<UseEffect>(command))
    return CommandStatus::accepted;
  if (std::holds_alternative<HijackProcess>(command) ||
      std::holds_alternative<UseWorker>(command) ||
      std::holds_alternative<UseDynamicLinking>(command))
    return state.turn->phase == Phase::run ? CommandStatus::accepted
                                           : CommandStatus::wrong_phase;
  if (std::holds_alternative<EndTurn>(command) ||
      std::holds_alternative<BattleResponse>(command) ||
      std::holds_alternative<PlayExceptionHandler>(command) ||
      std::holds_alternative<RestoreResponse>(command) ||
      std::holds_alternative<ChooseCasualties>(command) ||
      std::holds_alternative<OrderBattleEffects>(command) ||
      std::holds_alternative<ChooseBattleEffects>(command) ||
      std::holds_alternative<ChooseRestoreNode>(command)) {
    return CommandStatus::accepted;
  }
  const auto &turn = *state.turn;
  if (std::holds_alternative<OpenLink>(command) ||
      std::holds_alternative<UseLandmark>(command))
    return turn.phase == Phase::run ? CommandStatus::accepted
                                    : CommandStatus::wrong_phase;
  if (std::holds_alternative<ProbeBotnet>(command))
    return state.botnet && state.faction_for(state.active) != Faction::botnet &&
                   before_turn_cleanup()
               ? CommandStatus::accepted
               : CommandStatus::wrong_phase;
  if (std::holds_alternative<CrowdException>(command))
    return state.crowdstrike &&
                   state.faction_for(state.active) != Faction::crowdstrike &&
                   state.faction_for(state.active) != Faction::bears &&
                   before_turn_cleanup()
               ? CommandStatus::accepted
               : CommandStatus::wrong_phase;
  if (state.faction_for(state.active) == Faction::bears)
    return check_bears_phase(command);
  if (std::holds_alternative<BearsAction>(command))
    return CommandStatus::wrong_phase;
  if (state.faction_for(state.active) == Faction::crowdstrike)
    return check_crowd_phase(command);
  if (std::holds_alternative<CrowdAction>(command))
    return CommandStatus::wrong_phase;
  if (std::holds_alternative<OpenStarLink>(command))
    return state.spacex && state.faction_for(state.active) != Faction::spacex &&
                   before_turn_cleanup()
               ? CommandStatus::accepted
               : CommandStatus::wrong_phase;
  if (state.faction_for(state.active) == Faction::spacex)
    return check_spacex_phase(command);
  if (std::holds_alternative<SpaceXAction>(command))
    return CommandStatus::wrong_phase;
  if (state.faction_for(state.active) == Faction::scale)
    return check_scale_phase(command);
  if (std::holds_alternative<ScaleAction>(command))
    return CommandStatus::wrong_phase;
  if (state.faction_for(state.active) == Faction::swarm)
    return check_swarm_phase(command);
  if (std::holds_alternative<SwarmAction>(command) ||
      std::holds_alternative<SwarmCompile>(command))
    return CommandStatus::wrong_phase;
  if (state.faction_for(state.active) == Faction::botnet)
    return check_botnet_phase(command);
  if (std::holds_alternative<BotnetAction>(command))
    return CommandStatus::wrong_phase;
  if (state.faction_for(state.active) == Faction::att) {
    if (std::holds_alternative<AttAction>(command))
      return CommandStatus::accepted;
    if (turn.phase == Phase::sync &&
        state.hands[seat_index(state.active)].size() > hand_limit &&
        std::holds_alternative<DiscardCard>(command))
      return CommandStatus::accepted;
    return CommandStatus::wrong_phase;
  }
  if (std::holds_alternative<AttAction>(command))
    return CommandStatus::wrong_phase;
  if (state.faction_for(state.active) == Faction::aws) {
    if (turn.phase == Phase::sync) {
      if (std::holds_alternative<CompileModule>(command))
        return state.aws->sync_drew ? CommandStatus::wrong_phase
                                    : CommandStatus::accepted;
      if (std::holds_alternative<DiscardCard>(command))
        return state.aws->sync_drew &&
                       state.hands[seat_index(state.active)].size() > hand_limit
                   ? CommandStatus::accepted
                   : CommandStatus::wrong_phase;
      return CommandStatus::wrong_phase;
    }
    if (turn.phase != Phase::run)
      return CommandStatus::wrong_phase;
    if (std::holds_alternative<AwsAction>(command) ||
        std::holds_alternative<UseAwsService>(command))
      return CommandStatus::accepted;
    if (state.aws->step != AwsRunStep::console ||
        (!std::holds_alternative<MoveProcesses>(command) &&
         !std::holds_alternative<StartBattle>(command) &&
         !std::holds_alternative<StartTargetedBattle>(command)))
      return CommandStatus::wrong_phase;
    return turn.actions_spent < turn.action_limit ? CommandStatus::accepted
                                                  : CommandStatus::action_limit;
  }
  if (std::holds_alternative<AwsAction>(command) ||
      std::holds_alternative<UseAwsService>(command))
    return CommandStatus::wrong_phase;
  if (state.gnu && state.faction_for(state.active) == Faction::gnu)
    return check_gnu_phase(command);
  if (state.worms[seat_index(state.active)])
    return check_worm_phase(command);
  if (state.virus && state.faction_for(state.active) == Faction::virus)
    return check_virus_phase(command);
  if (state.ibm_queue && state.faction_for(state.active) == Faction::ibm) {
    const auto &queue = *state.ibm_queue;
    if (std::holds_alternative<SubmitIbmJob>(command))
      return turn.phase == Phase::init ? CommandStatus::accepted
                                       : CommandStatus::wrong_phase;
    if (std::holds_alternative<ColdStart>(command))
      return turn.phase == Phase::init &&
                     (queue.submitted != 0 ||
                      state.hands[seat_index(state.active)].empty())
                 ? CommandStatus::accepted
                 : CommandStatus::wrong_phase;
    if (std::holds_alternative<ChooseIbmOperator>(command))
      return queue.choosing_operator ? CommandStatus::accepted
                                     : CommandStatus::wrong_phase;
    if (queue.choosing_operator)
      return CommandStatus::operator_required;
    if (std::holds_alternative<RunIbmJob>(command))
      return turn.phase == Phase::run && queue.running
                 ? CommandStatus::accepted
                 : CommandStatus::wrong_phase;
    if (std::holds_alternative<MoveProcesses>(command) ||
        std::holds_alternative<StartBattle>(command) ||
        (queue.running && std::holds_alternative<CompileModule>(command)))
      return CommandStatus::run_job_required;
  }
  if (std::holds_alternative<DiscardCard>(command)) {
    return turn.phase == Phase::sync &&
                   state.hands[seat_index(state.active)].size() > hand_limit
               ? CommandStatus::accepted
               : CommandStatus::wrong_phase;
  }
  if (turn.phase != Phase::run || std::holds_alternative<DrawCard>(command)) {
    return CommandStatus::wrong_phase;
  }
  if (std::holds_alternative<CompileModule>(command)) {
    return turn.actions_spent == 0 && turn.action_limit == 3
               ? CommandStatus::accepted
               : CommandStatus::wrong_phase;
  }
  if (std::holds_alternative<RunAsAdministrator>(command))
    return CommandStatus::accepted;
  return state.faction_for(state.active) == Faction::microsoft &&
                 turn.actions_spent >= turn.action_limit
             ? CommandStatus::action_limit
             : CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::end_phase(bool abended, bool claimed) {
  if (state.att && state.att->purchases_left) {
    state.att->purchases_left.reset();
    offer_init_effects();
    return CommandStatus::accepted;
  }
  auto &turn = *state.turn;
  if (turn.phase_offer) {
    if (turn.phase_offer == Effect::remote_orchestration &&
        can_orchestrate(state.active))
      return CommandStatus::orchestration_required;
    if (turn.phase_offer == Effect::build_automation) {
      if (can_compile_automatically(state.active))
        return CommandStatus::compile_required;
      events.push_back({.kind = EventKind::hand_revealed,
                        .actor = state.active,
                        .card = {}});
      for (const auto card : state.hands[seat_index(state.active)])
        events.push_back({.kind = EventKind::hand_revealed,
                          .actor = state.active,
                          .card = card});
    }
    close_phase_offer();
    return CommandStatus::accepted;
  }
  if (state.worms[seat_index(state.active)] && turn.phase == Phase::init &&
      state.worms[seat_index(state.active)]->view.refresh_pending)
    return CommandStatus::worm_refresh_required;
  if (state.ibm_queue && state.faction_for(state.active) == Faction::ibm &&
      !abended) {
    auto &queue = *state.ibm_queue;
    if (turn.phase == Phase::init) {
      if (queue.submitted == 0 &&
          !state.hands[seat_index(state.active)].empty())
        return CommandStatus::submit_job_required;
      if (!cold_start_nodes().empty())
        return CommandStatus::cold_start_required;
    } else if (turn.phase == Phase::run) {
      if (queue.choosing_operator)
        return CommandStatus::operator_required;
      if (!queue.running) {
        queue.running = true;
        return CommandStatus::accepted;
      }
      if (next_job_column())
        return CommandStatus::run_job_required;
    }
  }
  if (state.faction_for(state.active) == Faction::aws) {
    auto &aws = *state.aws;
    if (turn.phase == Phase::run && aws.step != AwsRunStep::enable) {
      aws.step = aws.step == AwsRunStep::console ? AwsRunStep::services
                                                 : AwsRunStep::enable;
      turn.actions_spent = 0;
      aws.follow_up.reset();
      return CommandStatus::accepted;
    }
    if (turn.phase == Phase::sync && !aws.sync_drew) {
      aws.sync_drew = true;
      finish_sync_start();
      return CommandStatus::accepted;
    }
  }
  if (!state.onboard_free_suits.empty()) {
    state.onboard_free_suits.clear();
    if (state.faction_for(state.active) != Faction::spacex &&
        state.faction_for(state.active) != Faction::swarm &&
        state.faction_for(state.active) != Faction::botnet &&
        state.faction_for(state.active) != Faction::scale &&
        state.faction_for(state.active) != Faction::att &&
        state.faction_for(state.active) != Faction::aws &&
        state.faction_for(state.active) != Faction::virus &&
        state.faction_for(state.active) != Faction::gnu)
      finish_sync_start();
    return CommandStatus::accepted;
  }
  if (state.faction_for(state.active) == Faction::bears) {
    if ((turn.phase == Phase::init && !state.bears->active) ||
        state.bears->operation ||
        (turn.phase == Phase::sync &&
         state.bears->sync == BearsSyncStep::release))
      return CommandStatus::bears_choice_required;
    if (advance_bears_phase())
      return CommandStatus::accepted;
  }
  if (state.faction_for(state.active) == Faction::crowdstrike) {
    if (turn.phase == Phase::sync &&
        state.crowdstrike->sync == CrowdSyncStep::review &&
        !state.crowdstrike->revealed.empty())
      return CommandStatus::crowd_response_required;
    if (advance_crowd_phase())
      return CommandStatus::accepted;
  }
  if (state.faction_for(state.active) == Faction::spacex) {
    const auto &spacex = *state.spacex;
    if ((turn.phase == Phase::init &&
         spacex.init == SpaceXInitStep::reinforce_or_reconnect) ||
        spacex.deployment ||
        (turn.phase == Phase::sync &&
         spacex.sync == SpaceXSyncStep::retaliate &&
         !view_spacex(state.active).retaliation_sites.empty()))
      return CommandStatus::spacex_choice_required;
    if (advance_spacex_phase())
      return CommandStatus::accepted;
  }
  if (state.faction_for(state.active) == Faction::scale &&
      advance_scale_phase())
    return CommandStatus::accepted;
  if (state.faction_for(state.active) == Faction::swarm) {
    if (state.swarm->choosing_objective || !state.swarm->init_recruited ||
        !state.swarm->growth_sites.empty() ||
        !state.swarm->pending_modules.empty())
      return CommandStatus::swarm_choice_required;
    if (advance_swarm_phase())
      return CommandStatus::accepted;
  }
  if (state.faction_for(state.active) == Faction::botnet) {
    auto &botnet = *state.botnet;
    if (turn.phase == Phase::init && botnet.init != BotnetInitStep::recruit) {
      botnet.init = botnet.init == BotnetInitStep::compile
                        ? BotnetInitStep::flip
                        : BotnetInitStep::recruit;
      return CommandStatus::accepted;
    }
    if (turn.phase == Phase::sync && !botnet.sync_resolved) {
      botnet.sync_resolved = true;
      if (!botnet.overtime)
        draw_botnet_hand(state.active);
      return CommandStatus::accepted;
    }
  }
  if (turn.phase == Phase::sync) {
    if (state.virus && state.faction_for(state.active) == Faction::virus &&
        !state.virus->sync_drew) {
      state.virus->sync_drew = true;
      finish_sync_start();
      return CommandStatus::accepted;
    }
    if (state.worm_actions && worm_faction(state.faction_for(state.active)) &&
        state.hands[seat_index(state.active)].size() <= hand_limit &&
        worm_trim_count(state.active))
      return CommandStatus::worm_trim_required;
    if (state.gnu_distributions && state.gnu &&
        state.faction_for(state.active) == Faction::gnu &&
        !state.gnu->sync_drew) {
      state.gnu->sync_drew = true;
      finish_sync_start();
      return CommandStatus::accepted;
    }
    if (!claimed && state.hands[seat_index(state.active)].size() > hand_limit)
      return CommandStatus::hand_limit;
    if (state.record_version >= monopoly_record_version &&
        !state.available_monopolies.empty() &&
        has_effect(state.active, Effect::privilege_claim)) {
      turn.phase_offer = Effect::privilege_claim;
      return CommandStatus::accepted;
    }
    resolve_privilege_claim(state.active);
    if (state.map.relay && rules_at(state.active, *state.map.relay)) {
      SeatCounts points{};
      points[seat_index(state.active)] = 1;
      events.push_back({.kind = EventKind::relay_scored,
                        .actor = state.active,
                        .card = {},
                        .battle_node = state.map.relay,
                        .amount = 1});
      score(points);
      if (state.winner)
        return CommandStatus::accepted;
    }
    const auto backup = state.map.landmark(LandmarkKind::backup_server);
    if (backup && state.hands[seat_index(state.active)].size() <= 1 &&
        !state.deck.empty() && rules_at(state.active, *backup))
      draw(state.active);
    state.active = state.turn_order.next(state.active);
    start_turn();
    return CommandStatus::accepted;
  }

  if (turn.phase == Phase::init) {
    if (!offer_batch_processing())
      start_run();
    return CommandStatus::accepted;
  }
  turn.phase = Phase::sync;
  if (state.faction_for(state.active) == Faction::bears)
    start_bears_sync(state.active);
  if (state.faction_for(state.active) == Faction::scale)
    start_scale_sync();
  if (state.faction_for(state.active) == Faction::botnet)
    turn.actions_spent = 0;
  events.push_back({.kind = EventKind::phase_started,
                    .actor = state.active,
                    .card = {},
                    .phase = turn.phase});
  if (state.virus && state.faction_for(state.active) == Faction::virus)
    return_virus_reveals();
  if (state.faction_for(state.active) == Faction::aws)
    return_aws_reveals(state.active);
  if (state.spacex) {
    state.onboard_used.fill(false);
    constexpr std::array effects{Effect::onboard_processing,
                                 Effect::onboard_storage, Effect::ground_relay};
    for (std::size_t i = 0; i < effects.size(); ++i)
      if (has_effect(state.active, effects[i]))
        state.onboard_free_suits.push_back(action_suits[i]);
  }
  if (state.timed_effects &&
      has_effect(state.active, Effect::process_migration))
    turn.phase_offer = Effect::process_migration;
  else if (has_effect(state.active, Effect::free_trial))
    turn.phase_offer = Effect::free_trial;
  else if (state.faction_for(state.active) != Faction::virus &&
           state.faction_for(state.active) != Faction::aws &&
           state.faction_for(state.active) != Faction::att &&
           state.faction_for(state.active) != Faction::botnet &&
           state.faction_for(state.active) != Faction::swarm &&
           state.faction_for(state.active) != Faction::scale &&
           state.faction_for(state.active) != Faction::spacex &&
           state.faction_for(state.active) != Faction::crowdstrike &&
           state.faction_for(state.active) != Faction::bears &&
           state.onboard_free_suits.empty() &&
           (!state.gnu_distributions ||
            state.faction_for(state.active) != Faction::gnu))
    finish_sync_start();
  return CommandStatus::accepted;
}

void MatchSession::Frame::start_run() {
  state.turn->phase = Phase::run;
  if (state.faction_for(state.active) == Faction::crowdstrike)
    stand_down_endpoints(state.active);
  if (state.faction_for(state.active) == Faction::aws) {
    state.aws->step = AwsRunStep::console;
    state.aws->used.fill(false);
    state.aws->follow_up.reset();
    state.aws->sync_drew = false;
    state.turn->action_limit = 2;
  }
  events.push_back({.kind = EventKind::phase_started,
                    .actor = state.active,
                    .card = {},
                    .phase = Phase::run});
  if (state.timed_effects && has_effect(state.active, Effect::cron_job))
    state.turn->phase_offer = Effect::cron_job;
}

void MatchSession::Frame::close_phase_offer() {
  const auto phase = state.turn->phase;
  const auto effect = state.turn->phase_offer;
  state.turn->phase_offer.reset();
  if (effect == Effect::interrupt_handler) {
    draw_sync_cards(std::exchange(state.sync_draws_offered, 0));
    return;
  }
  if (phase == Phase::init)
    offer_init_effects();
  if (phase == Phase::sync && state.onboard_free_suits.empty() &&
      state.faction_for(state.active) != Faction::virus &&
      state.faction_for(state.active) != Faction::aws &&
      (!state.gnu_distributions ||
       state.faction_for(state.active) != Faction::gnu))
    finish_sync_start();
}

void MatchSession::Frame::finish_sync_start() {
  const auto &tracks = state.standard->service_tracks;
  std::size_t draws = 1;
  if (state.faction_for(state.active) == Faction::att ||
      state.faction_for(state.active) == Faction::botnet ||
      state.faction_for(state.active) == Faction::swarm ||
      state.faction_for(state.active) == Faction::scale ||
      state.faction_for(state.active) == Faction::spacex ||
      state.faction_for(state.active) == Faction::crowdstrike ||
      state.faction_for(state.active) == Faction::bears)
    return;
  if (state.faction_for(state.active) == Faction::aws) {
    draws += aws_centers(state.active, ServiceType::billing_center);
  } else if (state.faction_for(state.active) == Faction::virus && state.virus) {
    for (const auto hosts : virus_hosts())
      draws += hosts >= 2;
  } else if (state.worms[seat_index(state.active)]) {
    auto &worm = state.worms[seat_index(state.active)]->view;
    if (std::holds_alternative<RegionId>(*worm.pawn)) {
      for (auto &module : worm.modules) {
        if (module.damaged) {
          module.damaged = false;
          module.ready = true;
        }
      }
    }
    draws += worm_ready_track(state.active, Module::cache);
  } else if (state.faction_for(state.active) == Faction::gnu && state.gnu) {
    draws += gnu_distributions_on_board();
  } else if (state.faction_for(state.active) == Faction::ibm) {
    constexpr std::array<std::size_t, 7> points{0, 1, 2, 3, 4, 4, 5};
    const auto uncovered =
        points.size() -
        tracks[static_cast<std::size_t>(ServiceType::mainframe)];
    if (uncovered > 0) {
      SeatCounts awards{};
      awards[seat_index(state.active)] = points[uncovered - 1];
      score(awards);
    }
    draws += (uncovered > 2) + (uncovered > 5);
  } else if (state.faction_for(state.active) == Faction::microsoft) {
    const auto uncovered =
        microsoft_service_track_size -
        tracks[static_cast<std::size_t>(ServiceType::deployment_server)];
    draws += microsoft_extra_draws(uncovered);
  }
  if (!state.winner && !state.deck.empty() &&
      has_effect(state.active, Effect::interrupt_handler) &&
      std::ranges::any_of(state.discard, [](CardId card) {
        return card_by_id(card).face.interrupt;
      })) {
    state.sync_draws_offered = draws;
    state.turn->phase_offer = Effect::interrupt_handler;
    return;
  }
  draw_sync_cards(draws);
}

CommandStatus
MatchSession::Frame::compile(Seat actor, const CompileModule &command,
                             const CompileChoice *choice, bool free,
                             std::optional<bool> swarm_keep,
                             std::optional<std::string_view> orbital_site_suit,
                             std::optional<BearsCompileMode> bears_compile) {
  auto &hand = state.hands[seat_index(actor)];
  auto card = std::ranges::find(hand, command.card);
  if (card == hand.end()) {
    return CommandStatus::card_not_in_hand;
  }
  const auto definition = card_by_id(*card);
  const auto recipe = definition.recipe;
  const bool requires_choice =
      definition.effect &&
      (definition.effect->effect == Effect::process_fork ||
       (definition.effect->effect == Effect::package_theft ||
        definition.effect->effect == Effect::phased_array ||
        definition.effect->effect == Effect::trade_in ||
        definition.effect->effect == Effect::user_terminal ||
        definition.effect->effect == Effect::spectrum_dispute));
  if (requires_choice != (choice != nullptr))
    return CommandStatus::invalid_effect;
  std::array<std::string_view, 4> icons{};
  if (recipe) {
    if (state.module_market[module_index(recipe->module)] == 0)
      return CommandStatus::module_unavailable;
    std::fill_n(icons.begin(), recipe->cost, recipe->cost_suit);
  } else {
    if (!state.base_effects || !definition.effect)
      return CommandStatus::invalid_module;
    switch (definition.effect->effect) {
    case Effect::packet_sniffer:
    case Effect::root_privileges:
    case Effect::sandbox:
    case Effect::data_exfiltration:
    case Effect::garbage_collection:
    case Effect::privilege_escalation:
    case Effect::free_trial:
    case Effect::optimizing_compiler:
    case Effect::package_registry:
    case Effect::vpn:
    case Effect::overlay_network:
    case Effect::compute_exploit:
    case Effect::storage_exploit:
    case Effect::network_exploit:
      break;
    case Effect::remote_execution:
    case Effect::virtual_lan:
    case Effect::speculative_execution:
      if (state.record_version < movement_effect_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::process_fork:
    case Effect::package_theft:
      if (state.record_version < immediate_choice_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::access_control_list:
    case Effect::process_hijacking:
      if (state.record_version < control_effect_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::worker:
      if (state.record_version < worker_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::build_automation:
      if (state.record_version < build_automation_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::aggressive_execution:
      if (state.record_version < aggressive_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::watchdog:
    case Effect::rapid_deployment:
      if (state.record_version < before_roll_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::exception_handler:
      if (state.record_version < exception_handler_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::dynamic_linking:
      if (state.record_version < dynamic_linking_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::privilege_claim:
      if (state.record_version < privilege_claim_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::crash_dumps:
      if (state.record_version < crash_dumps_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::remote_orchestration:
      if (state.record_version < orchestration_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::batch_processing:
      if (state.record_version < batch_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::retry_attack:
      if (state.record_version < retry_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::follow_up_execution:
    case Effect::pipeline:
      if (state.record_version < movement_follow_up_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::abstraction:
      if (has_effect(actor, Effect::abstraction))
        return CommandStatus::invalid_effect;
      [[fallthrough]];
    case Effect::sudo_override:
      if (state.record_version < action_modifiers_record_version)
        return CommandStatus::invalid_effect;
      break;
    case Effect::zero_day:
    case Effect::data_broker:
    case Effect::peer_exchange:
    case Effect::backbone_telemetry:
    case Effect::interrupt_handler:
      if (!state.additional_deck_effects)
        return CommandStatus::invalid_effect;
      break;
    case Effect::data_synchronization:
    case Effect::process_migration:
    case Effect::cron_job:
      if (!state.timed_effects)
        return CommandStatus::invalid_effect;
      break;
    case Effect::brute_force:
    case Effect::firewall:
    case Effect::intrusion_prevention:
      if (!state.persistent_battle_effects)
        return CommandStatus::invalid_effect;
      break;
    case Effect::compute_failure:
    case Effect::data_corruption:
    case Effect::network_outage:
      if (!state.immediate_effects)
        return CommandStatus::invalid_effect;
      break;
    case Effect::spectrum_allocation:
    case Effect::spectrum_dispute:
    case Effect::trade_in:
    case Effect::roaming:
    case Effect::onboard_processing:
    case Effect::beamforming:
    case Effect::phased_array:
    case Effect::onboard_storage:
    case Effect::ground_relay:
    case Effect::user_terminal:
    case Effect::downlink:
      if (!state.spacex)
        return CommandStatus::invalid_effect;
      break;
    default:
      return CommandStatus::invalid_effect;
    }
    const auto &zone = state.play_areas[seat_index(actor)];
    if (definition.effect->persistent &&
        std::ranges::any_of(zone, [&](CardId id) {
          return card_by_id(id).face.name == definition.face.name;
        }))
      return CommandStatus::invalid_effect;
    icons = definition.effect->icons;
  }
  const auto cost = free ? 0 : std::ranges::count_if(icons, [](auto icon) {
    return !icon.empty();
  });
  if (command.nodes.size() != static_cast<std::size_t>(cost)) {
    return CommandStatus::invalid_compilation_pieces;
  }
  if (std::ranges::any_of(command.nodes, [&](NodeId node) {
        return node_index(node) >= state.board.size() ||
               tamper_protected(actor, node);
      }))
    return CommandStatus::invalid_compilation_pieces;
  const auto first_icon = icons.begin();
  const auto last_icon = first_icon + cost;
  std::sort(first_icon, last_icon);
  bool matches = false;
  do {
    matches = true;
    for (std::size_t index = 0; index < command.nodes.size(); ++index) {
      if (icons[index] != "Any" && icons[index] != "Orbital" &&
          !state.map.matches(command.nodes[index], icons[index])) {
        matches = false;
        break;
      }
    }
  } while (!matches && std::next_permutation(first_icon, last_icon));
  if (!matches)
    return CommandStatus::invalid_compilation_pieces;

  std::vector<Service *> selected;
  std::vector<NodeId> adoptions;
  std::vector<BotnetToken *> payloads;
  std::vector<NodeId> stations;
  std::vector<NodeId> endpoints;
  std::vector<NodeId> persistence;
  const bool gnu = state.gnu && state.faction_for(actor) == Faction::gnu;
  const bool worm = state.worms[seat_index(actor)].has_value();
  const bool virus = state.virus && state.faction_for(actor) == Faction::virus;
  for (const auto node : command.nodes) {
    if (bears_compile) {
      auto &bears = *state.bears;
      const auto destination = bears.cells[*bears.active].site;
      const auto *at =
          destination ? std::get_if<NodeId>(&*destination) : nullptr;
      const auto index = node_index(node);
      if (!at)
        return CommandStatus::invalid_compilation_pieces;
      if (*bears_compile == BearsCompileMode::acquire) {
        if (*at != node || command.nodes.size() != 1)
          return CommandStatus::invalid_compilation_pieces;
      } else {
        const auto shares = std::ranges::any_of(action_suits, [&](auto suit) {
          return state.map.matches(node, suit) && state.map.matches(*at, suit);
        });
        if (!bears.persistence[index] || !shares || bears.activated[index] ||
            std::ranges::find(persistence, node) != persistence.end())
          return CommandStatus::invalid_compilation_pieces;
        persistence.push_back(node);
      }
      continue;
    }
    if (!orbital_site_suit &&
        state.faction_for(actor) == Faction::crowdstrike) {
      const auto index = node_index(node);
      if (state.crowdstrike->endpoints[index] == EndpointMode::none ||
          state.crowdstrike->activated[index] ||
          std::ranges::find(endpoints, node) != endpoints.end())
        return CommandStatus::invalid_compilation_pieces;
      endpoints.push_back(node);
      continue;
    }
    if (orbital_site_suit || state.faction_for(actor) == Faction::spacex) {
      const auto index = node_index(node);
      const auto station = state.map.stations[index];
      if (station == GroundStation::none ||
          std::ranges::find(stations, node) != stations.end() ||
          (orbital_site_suit
               ? station != GroundStation::starlink ||
                     state.map.node(node).suit != *orbital_site_suit ||
                     state.onboard_used[index]
               : state.spacex->used_stations[index]))
        return CommandStatus::invalid_compilation_pieces;
      stations.push_back(node);
      continue;
    }
    if (state.faction_for(actor) == Faction::botnet) {
      auto &payload = state.botnet->payloads[node_index(node)];
      if (!payload || payload->activated ||
          std::ranges::find(payloads, &*payload) != payloads.end())
        return CommandStatus::invalid_compilation_pieces;
      payloads.push_back(&*payload);
      continue;
    }
    if (worm) {
      if (!worm_at(actor, node) || !exhaust_worm(actor, Module::compiler))
        return CommandStatus::invalid_compilation_pieces;
      continue;
    }
    if (gnu) {
      const auto index = node_index(node);
      if (!state.gnu->adopted[index] || state.gnu->activated[index] ||
          std::ranges::find(adoptions, node) != adoptions.end())
        return CommandStatus::invalid_compilation_pieces;
      adoptions.push_back(node);
      continue;
    }
    auto &slots = state.board[node_index(node)].slots;
    auto slot = std::ranges::find_if(slots, [&](ExpansionSlot &candidate) {
      auto *service = std::get_if<Service>(&candidate);
      const auto eligible =
          service &&
          (virus ? service->type == ServiceType::infected_host &&
                       state.map.node(node).suit ==
                           virus_suit_name(state.virus->target)
                 : service->type == ServiceType::build_server ||
                       service->type == ServiceType::mainframe ||
                       service->type == ServiceType::data_center ||
                       service->type == ServiceType::billing_center ||
                       service->type == ServiceType::gpu_cluster ||
                       service->type == ServiceType::labeling_center);
      return eligible && service->owner == actor && !service->activated &&
             std::ranges::find(selected, service) == selected.end();
    });
    if (slot == slots.end()) {
      return CommandStatus::invalid_compilation_pieces;
    }
    selected.push_back(&std::get<Service>(*slot));
  }

  if (worm) {
    card = std::ranges::find(hand, command.card);
    if (card == hand.end())
      return CommandStatus::invalid_compilation_pieces;
  }
  for (auto *service : selected) {
    service->activated = true;
  }
  for (const auto node : adoptions)
    state.gnu->activated[node_index(node)] = true;
  for (auto *payload : payloads)
    payload->activated = true;
  for (const auto node : persistence)
    state.bears->activated[node_index(node)] = true;
  for (const auto node : endpoints)
    state.crowdstrike->activated[node_index(node)] = true;
  if (state.faction_for(actor) == Faction::crowdstrike &&
      state.turn->phase == Phase::sync)
    state.crowdstrike->compiled = true;
  for (const auto node : stations)
    (orbital_site_suit ? state.onboard_used
                       : state.spacex->used_stations)[node_index(node)] = true;
  if (!recipe) {
    const auto id = *card;
    events.push_back(
        {.kind = EventKind::effect_compiled,
         .actor = actor,
         .card = id,
         .payment_sites = free ? std::vector<NodeId>{} : command.nodes});
    hand.erase(card);
    if (definition.face.suit == "Orbital" && !definition.effect->persistent)
      return compile_orbital_effect(actor, definition, choice);
    if (choice)
      return compile_immediate_choice(actor, definition, *choice);
    if (definition.effect->persistent)
      state.play_areas[seat_index(actor)].push_back(id);
    else
      resolve_node_failure(actor, id, definition.face.suit);
    return CommandStatus::accepted;
  }
  --state.module_market[module_index(recipe->module)];
  const auto swarm = state.faction_for(actor) == Faction::swarm;
  if (swarm) {
    if (swarm_keep.value_or(true))
      gain_swarm_module(actor, recipe->module);
  } else if (state.faction_for(actor) == Faction::bears)
    state.bears->arsenal.push_back({recipe->module});
  else if (worm)
    state.worms[seat_index(actor)]->view.modules.push_back({recipe->module});
  else
    ++state.compiled_modules[seat_index(actor)][module_index(recipe->module)];
  const bool compiler_operator =
      state.standard && state.standard->ibm &&
      state.standard->ibm->system_operator == IbmOperator::compiler;
  const bool ibm = free ? state.faction_for(actor) == Faction::ibm &&
                              state.ibm_queue.has_value()
                        : !selected.empty() &&
                              selected.front()->type == ServiceType::mainframe;
  const auto base_points = (swarm && swarm_keep.value_or(true)) ||
                                   bears_compile == BearsCompileMode::acquire
                               ? 0
                           : ibm && !compiler_operator ? 1
                                                       : recipe->points;
  const auto cluster = state.map.landmark(LandmarkKind::build_cluster);
  auto &cluster_used = state.used_landmarks[static_cast<std::size_t>(
      LandmarkKind::build_cluster)];
  const bool cluster_bonus =
      cluster && !cluster_used &&
      std::ranges::find(command.nodes, *cluster) != command.nodes.end();
  cluster_used |= cluster_bonus;
  const auto points = base_points +
                      has_effect(actor, Effect::optimizing_compiler) +
                      cluster_bonus;
  SeatCounts awards{};
  awards[seat_index(actor)] = points;
  score(awards);
  events.push_back(
      {.kind = EventKind::module_compiled,
       .actor = actor,
       .card = *card,
       .compilation = CompilationResult{recipe->module, points},
       .payment_sites = free ? std::vector<NodeId>{} : command.nodes});
  discard_card(*card);
  hand.erase(card);
  refill_deck();
  for (const auto seat : state.turn_order.participating()) {
    if (seat != actor && !state.winner && !state.deck.empty() &&
        has_effect(seat, Effect::package_registry))
      draw(seat);
  }
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::use_effect(Seat actor,
                                              const UseEffect &command,
                                              std::optional<Seat> chosen) {
  const auto seat = seat_index(actor);
  auto &play_area = state.play_areas[seat];
  const auto card = std::ranges::find(play_area, command.card);
  auto &used = state.used_effects[seat];
  if (card == play_area.end() ||
      std::ranges::find(used, command.card) != used.end())
    return CommandStatus::invalid_effect;
  const auto effect = card_by_id(*card).effect->effect;
  if ((state.turn->phase_offer && state.turn->phase_offer != effect) ||
      (command.move && effect != Effect::process_migration &&
       effect != Effect::remote_execution && effect != Effect::virtual_lan))
    return CommandStatus::invalid_effect;
  const bool needs_opponent =
      effect == Effect::remote_execution || effect == Effect::peer_exchange ||
      effect == Effect::data_synchronization || effect == Effect::free_trial ||
      effect == Effect::packet_sniffer || effect == Effect::data_exfiltration;
  const auto rival = chosen_opponent(actor, chosen);
  if ((needs_opponent && !rival) ||
      (chosen && !needs_opponent && effect != Effect::cron_job))
    return CommandStatus::invalid_target;
  const auto announce = [&] {
    events.push_back(
        {.kind = EventKind::effect_used, .actor = actor, .card = *card});
  };
  const auto privately_show = [&](Seat viewer, CardId shown) {
    events.push_back({EventKind::private_card, actor, shown, viewer});
  };
  switch (effect) {
  case Effect::remote_execution: {
    if (state.turn->phase != Phase::init || command.node || !command.move ||
        command.move->shuttle ||
        node_index(command.move->from) >= state.board.size())
      return CommandStatus::invalid_effect;
    const auto target = *rival;
    const auto processes = state.board[node_index(command.move->from)]
                               .processes[seat_index(*rival)];
    if (command.move->count != (processes + 1) / 2 ||
        validate_move(target, *command.move, MovementRule::ignore_control) !=
            CommandStatus::accepted)
      return CommandStatus::invalid_effect;
    announce();
    move(target, *command.move, MovementRule::ignore_control);
    discard_card(*card);
    play_area.erase(card);
    refill_deck();
    return CommandStatus::accepted;
  }
  case Effect::virtual_lan:
    if (state.turn->phase_offer != effect || command.node || !command.move ||
        command.move->shuttle ||
        validate_move(actor, *command.move, MovementRule::same_suit) !=
            CommandStatus::accepted)
      return CommandStatus::invalid_effect;
    announce();
    move(actor, *command.move, MovementRule::same_suit);
    state.hands[seat].push_back(*card);
    play_area.erase(card);
    if (!state.movement_effects.empty())
      state.movement_effects.back().closes_phase_offer = true;
    else if (state.copyleft)
      state.copyleft->closes_phase_offer = true;
    else
      close_phase_offer();
    return CommandStatus::accepted;
  case Effect::peer_exchange:
    if (command.node || command.move)
      return CommandStatus::invalid_effect;
    return begin_exchange(actor, *rival, *card);
  case Effect::data_synchronization:
    if (state.turn->phase_offer != effect || command.node || state.deck.empty())
      return CommandStatus::invalid_effect;
    announce();
    draw(actor);
    if (!state.deck.empty())
      draw(*rival);
    close_phase_offer();
    return CommandStatus::accepted;
  case Effect::free_trial: {
    if (state.turn->phase_offer != effect || command.node || state.deck.empty())
      return CommandStatus::invalid_effect;
    announce();
    draw(actor);
    SeatCounts points{};
    points[seat_index(*rival)] = 1;
    score(points);
    close_phase_offer();
    return CommandStatus::accepted;
  }
  case Effect::process_migration:
    if (state.turn->phase_offer != effect || command.node || !command.move ||
        validate_move(actor, *command.move) != CommandStatus::accepted)
      return CommandStatus::invalid_effect;
    announce();
    move(actor, *command.move);
    if (state.copyleft)
      state.copyleft->closes_phase_offer = true;
    else
      close_phase_offer();
    return CommandStatus::accepted;
  case Effect::cron_job:
    if (state.turn->phase_offer != effect || !command.node ||
        !can_start_battle(actor, *command.node, chosen))
      return CommandStatus::invalid_effect;
    announce();
    start_battle(actor, *command.node, chosen);
    close_phase_offer();
    return CommandStatus::accepted;
  case Effect::packet_sniffer:
    if (state.turn->phase != Phase::run || command.node)
      return CommandStatus::invalid_effect;
    announce();
    for (const auto shown : state.hands[seat_index(*rival)])
      privately_show(actor, shown);
    used.push_back(*card);
    return CommandStatus::accepted;
  case Effect::root_privileges: {
    if (state.turn->phase != Phase::init || command.node)
      return CommandStatus::invalid_effect;
    announce();
    SeatCounts points{};
    points[seat] =
        std::ranges::count_if(state.map.nodes, [&](const auto &node) {
          return rules_at(actor, node.id);
        });
    score(points);
    discard_card(*card);
    play_area.erase(card);
    refill_deck();
    return CommandStatus::accepted;
  }
  case Effect::data_exfiltration: {
    auto &other_hand = state.hands[seat_index(*rival)];
    if (state.turn->phase != Phase::init || command.node || other_hand.empty())
      return CommandStatus::invalid_effect;
    announce();
    const auto index = bounded_draw(random, other_hand.size());
    const auto taken = other_hand[index];
    state.hands[seat].push_back(taken);
    other_hand.erase(other_hand.begin() + index);
    privately_show(actor, taken);
    privately_show(*rival, taken);
    SeatCounts points{};
    points[seat_index(*rival)] = 1;
    score(points);
    used.push_back(*card);
    return CommandStatus::accepted;
  }
  case Effect::garbage_collection: {
    if (state.turn->phase != Phase::run || !command.node ||
        state.deck.empty() || node_index(*command.node) >= state.board.size() ||
        tamper_protected(actor, *command.node))
      return CommandStatus::invalid_effect;
    auto &processes = state.board[node_index(*command.node)].processes[seat];
    if (processes == 0)
      return CommandStatus::invalid_effect;
    announce();
    --processes;
    draw(actor);
    if (state.faction_for(actor) == Faction::microsoft)
      queue_restore(*command.node, 1);
    used.push_back(*card);
    return CommandStatus::accepted;
  }
  default:
    return CommandStatus::invalid_effect;
  }
}

MatchSession::MatchSession(std::uint32_t seed, MatchMode mode, MapKind map,
                           OutageLayout outage)
    : MatchSession(seed, MatchConfiguration{mode, map, outage}) {
}

MatchSession::MatchSession(std::uint32_t seed, MatchConfiguration configuration)
    : MatchSession(seed, record_version, configuration) {
}

MatchSession::MatchSession(std::uint32_t seed, std::uint32_t version,
                           MatchConfiguration configuration)
    : version_(version), seed_(seed), configuration_(configuration) {
  const auto &[mode, map, outage, advanced, deck, landmarks, factions, draft,
               relocate, pack] = configuration;
  if (factions &&
      (mode != MatchMode::standard || roster_size(*factions, pack) < 2))
    throw std::invalid_argument(
        "Choose two to four distinct Standard factions.");
  if (draft && (factions || !advanced || mode != MatchMode::standard ||
                !valid_draft(*draft, pack)))
    throw std::invalid_argument("Choose an eligible Advanced draft pool.");
  if (landmarks > 2 || (landmarks && !advanced))
    throw std::invalid_argument(
        "Choose one or two landmarks in Advanced Setup.");
  if (relocate &&
      (!landmarks || (map != MapKind::firewall && map != MapKind::switchboard)))
    throw std::invalid_argument(
        "Relocation requires landmarks on Firewall or Switchboard.");
  if (advanced && mode == MatchMode::prototype)
    throw std::invalid_argument("Advanced Setup needs a faction matchup.");
  Frame initial{{}, std::mt19937{seed}, {}, {}};
  initial.state.record_version = version;
  initial.state.worm_pack = pack;
  const bool with_services = version >= infrastructure_record_version;
  initial.state.map = BoardMap(map, initial.random, outage);
  initial.state.board = starting_board(initial.state.map, with_services,
                                       mode == MatchMode::prototype);
  if (with_services) {
    initial.state.module_market = starting_module_market();
  }
  if (factions || draft) {
    auto &order = initial.state.turn_order;
    order.count = draft ? draft->players : roster_size(*factions, pack);
    auto seats = std::span{order.seats}.first(order.count);
    shuffle(seats, initial.random);
    initial.state.active = seats.front();
  } else {
    initial.state.active =
        bounded_draw(initial.random, 2) == 0 ? Seat::one : Seat::two;
  }
  if (advanced)
    initial.state.starting_hands.emplace();
  initial.state.draft_configuration = draft;
  if (landmarks)
    initial.draft_landmarks(landmarks, relocate);
  if (mode != MatchMode::prototype) {
    initial.state.standard.emplace().waiting = initial.state.active;
    if (!draft) {
      initial.state.standard->factions = factions.value_or(legacy_roster(mode));
      for (const auto faction : initial.state.standard->factions) {
        if (faction)
          initial.initialize_faction(*faction);
      }
    }
    initial.state.faction_actions = version >= microsoft_record_version;
    initial.state.interactive_licenses = version >= license_record_version;
    initial.state.manual_casualties = version >= casualty_record_version;
    initial.state.gnu_distributions =
        version >= gnu_distribution_record_version;
    initial.state.gnu_copyleft = version >= gnu_copyleft_record_version;
    initial.state.base_effects = version >= persistent_record_version;
    initial.state.timed_effects = version >= timed_record_version;
    initial.state.persistent_battle_effects =
        version >= battle_effect_record_version;
    initial.state.immediate_effects = version >= immediate_record_version;
    initial.state.additional_deck_effects =
        version >= alternate_effect_record_version;
  }
  for (const auto &card :
       deck_for_players(deck, initial.state.turn_order.count)) {
    initial.state.deck.push_back(card.id);
  }
  if (initial.state.spacex)
    initial.add_orbital_cards();
  else
    shuffle(initial.state.deck, initial.random);
  if (!landmarks) {
    initial.deal_starting_cards(advanced ? 5 : starting_hand);
    initial.begin_faction_draft();
  }
  if (mode == MatchMode::prototype) {
    initial.events.push_back(
        {EventKind::turn_started, initial.state.active, {}});
  }
  frames_.push_back(std::move(initial));
}

void MatchSession::Frame::initialize_faction(Faction faction) {
  switch (faction) {
  case Faction::microsoft:
    break;
  case Faction::ibm:
    if (state.record_version >= ibm_record_version)
      state.ibm_queue.emplace();
    break;
  case Faction::gnu:
    state.gnu.emplace();
    break;
  case Faction::worm:
  case Faction::worm_two:
    state.worms[seat_index(*state.standard->seat_for(faction))].emplace();
    state.worm_battles = state.record_version >= worm_combat_record_version;
    state.worm_actions = state.record_version >= worm_action_record_version;
    break;
  case Faction::virus:
    state.virus.emplace();
    break;
  case Faction::bears:
    state.bears.emplace();
    break;
  case Faction::crowdstrike:
    state.crowdstrike.emplace();
    break;
  case Faction::spacex:
    state.spacex.emplace();
    break;
  case Faction::scale:
    state.scale.emplace();
    break;
  case Faction::swarm:
    state.swarm.emplace();
    break;
  case Faction::botnet:
    state.botnet.emplace();
    break;
  case Faction::att:
    state.att.emplace();
    break;
  case Faction::aws:
    state.aws.emplace();
    break;
  case Faction::count:
    break;
  }
}

void MatchSession::Frame::begin_faction_draft() {
  if (!state.draft_configuration)
    return;
  state.draft =
      AdvancedDraft::deal(state.turn_order, state.draft_configuration->eligible,
                          random, state.worm_pack);
  state.standard->waiting = state.draft->next_seat();
  state.draft_configuration.reset();
}

CommandStatus MatchSession::Frame::draft_faction(Seat actor,
                                                 const DraftFaction &command) {
  if (!state.draft->pick(actor, command.faction))
    return CommandStatus::invalid_setup;
  state.standard->factions = state.draft->assignments();
  initialize_faction(command.faction);
  if (worm_faction(command.faction) && worm_count() == 2 &&
      state.hosts_stocked && !state.hosts_double_stocked)
    restock_second_worm();
  if (command.faction == Faction::spacex)
    add_orbital_cards();
  events.push_back({.kind = EventKind::faction_drafted,
                    .actor = actor,
                    .card = {},
                    .drafted_faction = command.faction});
  return CommandStatus::accepted;
}

const BoardMap &MatchSession::board_map() const {
  return frames_[cursor_].state.map;
}

PlayerView MatchSession::view_for(Seat viewer) const {
  const auto &state = frames_[cursor_].state;
  SeatCounts hand_sizes{};
  std::optional<SeatArray<bool>> starting_hands_ready;
  if (state.starting_hands && state.standard && !state.standard->waiting)
    starting_hands_ready.emplace();
  for (const auto seat : state.turn_order.participating()) {
    const auto index = seat_index(seat);
    hand_sizes[index] = state.hands[index].size();
    if (starting_hands_ready)
      (*starting_hands_ready)[index] =
          (*state.starting_hands)[index].has_value();
  }
  PlayerView view{
      revision_,
      viewer,
      state.active,
      hand_sizes,
      state.deck.size(),
      state.discard.size(),
      {},
      {},
      state.board,
      state.map,
      state.landmark_setup
          ? std::optional{std::pair{state.landmark_setup->placer,
                                    state.landmark_setup->pending.back()}}
          : std::nullopt,
      state.battle ? std::optional{state.battle->prompt} : std::nullopt,
      state.restore ? std::optional{state.restore->prompt} : std::nullopt,
      state.storage_hub ? std::optional{state.storage_hub->prompt}
                        : std::nullopt,
      state.immediate_effect ? state.immediate_effect->restores
                             : std::vector<RestorePrompt>{},
      state.damage ? state.damage->prompt : std::nullopt,
      state.after_roll ? std::optional{state.after_roll->prompt} : std::nullopt,
      state.exchange_giver,
      state.scores,
      state.winner,
      state.module_market,
      state.compiled_modules,
      state.standard,
      starting_hands_ready,
      state.turn,
      state.ibm_queue ? std::optional{frames_[cursor_].view_ibm_queue()}
                      : std::nullopt,
      state.gnu ? std::optional{frames_[cursor_].view_gnu(viewer)}
                : std::nullopt,
      {},
      state.virus ? std::optional{frames_[cursor_].view_virus()} : std::nullopt,
      {},
      {},
      !state.turn && (!state.standard || !state.standard->waiting) &&
          !state.winner && !state.battle && viewer == state.active &&
          !state.drew_this_turn && !state.deck.empty(),
      cursor_ > 0,
      cursor_ + 1 < frames_.size(),
      {},
      state.before_roll ? std::optional{state.before_roll->prompt}
                        : std::nullopt,
      state.exhausted_modules,
      state.crash_dump_processes,
      state.retry_attack,
      !state.movement_effects.empty() && !state.retry_attack &&
              !frames_[cursor_].battle_responses_pending()
          ? std::optional{state.movement_effects.back().prompt}
          : std::nullopt,
      state.used_abstraction[seat_index(viewer)],
      state.turn_order,
      {},
      state.active_monopolies,
      {},
      {},
  };
  view.aws = state.aws;
  view.swarm = state.swarm;
  view.crowdstrike = state.crowdstrike;
  if (state.bears)
    view.bears = frames_[cursor_].view_bears();
  if (state.damage)
    view.defense_support = state.damage->defense_support;
  if (state.spacex) {
    view.spacex = frames_[cursor_].view_spacex(viewer);
    view.onboard_suits = state.onboard_free_suits;
    if (viewer == state.active)
      view.downlink_card = state.downlink_card;
  }
  if (state.scale)
    view.scale = frames_[cursor_].view_scale();
  if (state.swarm_fault_battle)
    view.swarm_fault_responder = state.standard->seat_for(Faction::swarm);
  if (state.botnet)
    view.botnet = frames_[cursor_].view_botnet(viewer);
  if (state.att) {
    view.att = AttView{*state.att, {}};
    const auto carrier = state.standard->seat_for(Faction::att).value();
    if (!state.starting_hands || viewer == carrier)
      for (const auto id : state.hands[seat_index(carrier)])
        view.att->hand.push_back(card_by_id(id));
  }
  if (state.draft && state.draft->next_seat()) {
    const auto pool = state.draft->pool();
    view.draft = DraftView{*state.draft->next_seat(),
                           {pool.begin(), pool.end()},
                           state.draft->pending_placement()};
  }
  for (const auto card : state.available_monopolies)
    view.available_monopolies.push_back(card_by_id(card));
  if (state.winner) {
    for (const auto seat : state.turn_order.participating()) {
      const auto &active = state.active_monopolies[seat_index(seat)];
      if (active && active->coalition_partner == state.winner)
        view.coalition_winner = seat;
    }
  }
  for (const auto &node : state.map.nodes)
    view.rulers[node_index(node.id)] = frames_[cursor_].ruler_at(node.id);
  view.worm_pack = state.worm_pack;
  view.bricked_nodes = state.bricked_nodes;
  if (state.worm_battle)
    view.worm_battle = state.worm_battle->choice;
  if (state.host_choice) {
    view.host_module = state.host_choice;
    if (viewer != state.host_choice->responder)
      view.host_module->options.clear();
  }
  view.worm_damage_responder = frames_[cursor_].worm_damage_seat();
  for (const auto seat : state.turn_order.participating()) {
    const auto index = seat_index(seat);
    if (!state.worms[index])
      continue;
    auto &worm = view.worms[index].emplace(state.worms[index]->view);
    worm.market = state.worm_market;
    if (const auto microsoft = state.standard->seat_for(Faction::microsoft))
      worm.trust = worm.relationships[seat_index(*microsoft)];
    if (viewer == seat && seat == state.active && state.turn &&
        state.turn->phase == Phase::sync)
      worm.trim_required = frames_[cursor_].worm_trim_count(seat);
    if (!view.worm)
      view.worm = worm;
  }
  if (const auto &preferred =
          view.worms[seat_index(view.worm_damage_responder.value_or(
              view.worms[seat_index(viewer)] ? viewer : state.active))])
    view.worm = preferred;
  if (!state.discard.empty()) {
    view.top_discard = card_by_id(state.discard.back()).face;
  }
  if ((view.worm && view.worm->setup &&
       view.worm->setup->profile == WormProfile::recycler) ||
      (view.turn && view.turn->phase_offer == Effect::interrupt_handler)) {
    for (const auto card : state.discard)
      view.public_discards.push_back(card_by_id(card));
  }
  for (const auto card : state.hands.at(seat_index(viewer))) {
    view.hand.push_back(card_by_id(card));
  }
  for (std::size_t seat = 0; seat < state.play_areas.size(); ++seat) {
    for (const auto card : state.play_areas[seat])
      view.play_areas[seat].push_back(card_by_id(card));
  }
  return view;
}

std::vector<LogEntry> MatchSession::log_for(Seat viewer) const {
  std::vector<LogEntry> log;
  for (std::size_t index = 0; index <= cursor_; ++index) {
    for (const auto &event : frames_[index].events) {
      if ((event.kind == EventKind::private_card &&
           event.card_viewer != viewer) ||
          ((event.kind == EventKind::botnet_card_shown ||
            event.kind == EventKind::botnet_probe) &&
           event.card_viewer != viewer && event.affected_seat != viewer))
        continue;
      LogEntry entry{event.kind,
                     event.actor,
                     {},
                     event.move,
                     event.battle_node,
                     event.battle_result,
                     event.compilation,
                     event.setup,
                     event.phase,
                     event.service,
                     event.amount,
                     event.job_column,
                     event.system_operator,
                     event.location,
                     event.module,
                     event.subroutine,
                     event.target,
                     event.landmark,
                     event.battle_defender,
                     event.drafted_faction,
                     event.affected_seat,
                     index,
                     event.payment_sites};
      if (entry.setup && event.actor != viewer)
        if (auto *setup = std::get_if<BotnetSetup>(&*entry.setup))
          setup->payload.reset();
      if (event.card && (!event.card_viewer || event.card_viewer == viewer ||
                         event.affected_seat == viewer)) {
        entry.card = card_by_id(*event.card).face;
        if (event.shown_suit)
          entry.card->suit = *event.shown_suit;
      }
      log.push_back(entry);
    }
  }
  return log;
}

bool MatchSession::valid_move_route(Seat actor,
                                    const MoveProcesses &move) const {
  const auto &frame = frames_[cursor_];
  return seat_index(actor) < player_count() &&
         frame.validate_move(actor, move) == CommandStatus::accepted;
}

bool MatchSession::valid_battle_target(Seat actor, NodeId node,
                                       Seat defender) const {
  return seat_index(actor) < player_count() &&
         seat_index(defender) < player_count() &&
         frames_[cursor_].can_start_battle(actor, node, defender);
}

bool MatchSession::valid_setup(Seat actor, const SetupCommand &command) const {
  const auto &state = frames_[cursor_].state;
  if (!state.standard || state.standard->waiting != actor)
    return false;
  auto setup = *state.standard;
  auto board = state.board;
  if (state.draft) {
    const auto pending = state.draft->pending_placement();
    if (!pending)
      return false;
    if (const auto *worm = std::get_if<WormSetup>(&command);
        worm && pending->worm_profile != worm->profile)
      return false;
    return setup.apply_advanced(actor, command, board, state.map,
                                state.turn_order,
                                version_ < aws_distribution_record_version);
  }
  return setup.apply(actor, command, board, state.map, state.turn_order,
                     !configuration_.factions);
}

CommandStatus MatchSession::submit(Seat actor, Revision expected,
                                   Command command, ActionModifiers modifiers,
                                   bool preview) {
  const auto &current = frames_[cursor_];
  if (seat_index(actor) >= current.state.turn_order.count)
    return CommandStatus::wrong_turn;
  if (expected != revision_) {
    return CommandStatus::stale_revision;
  }
  if (current.state.winner) {
    return CommandStatus::match_finished;
  }
  const auto *scoped = std::get_if<TargetedAction>(&command);
  std::optional<Command> selected;
  std::optional<Seat> target;
  if (scoped) {
    target = scoped->target;
    if (version_ < faction_target_record_version ||
        (version_ < deck_target_record_version &&
         scoped->action.index() >= 3) ||
        (*target == actor &&
         !std::holds_alternative<OrchestrateBattle>(scoped->action)) ||
        seat_index(*target) >= current.state.turn_order.count)
      return CommandStatus::invalid_target;
    selected = std::visit([](const auto &action) -> Command { return action; },
                          scoped->action);
  }
  const auto &action = selected ? *selected : command;
  const auto *targeted = std::get_if<StartTargetedBattle>(&action);
  const auto *battle = std::get_if<StartBattle>(&action);
  const auto *take_monopoly = std::get_if<TakeMonopoly>(&action);
  const auto *activate_monopoly = std::get_if<ActivateMonopoly>(&action);
  const auto *claim_monopoly = std::get_if<ClaimMonopoly>(&action);
  if ((take_monopoly || activate_monopoly || claim_monopoly) &&
      (version_ < monopoly_record_version ||
       current.state.turn_order.count < 3 || !current.state.turn))
    return CommandStatus::invalid_monopoly;
  if (targeted && version_ < targeted_battle_record_version)
    return CommandStatus::wrong_phase;
  const auto *setup = std::get_if<SetupCommand>(&action);
  const auto *pick = std::get_if<DraftFaction>(&action);
  const auto *keep = std::get_if<KeepStartingHand>(&action);
  const auto *open_link = std::get_if<OpenLink>(&action);
  const auto *landmark = std::get_if<PlaceLandmark>(&action);
  const auto *use_landmark = std::get_if<UseLandmark>(&action);
  const auto *storage_hub = std::get_if<ChooseStorageHub>(&action);
  const auto *storage_order = std::get_if<OrderStorageHub>(&action);
  const auto *admin = std::get_if<RunAsAdministrator>(&action);
  const auto *march = std::get_if<March>(&action);
  const auto *discard = std::get_if<DiscardCard>(&action);
  const auto *build = std::get_if<BuildService>(&action);
  const auto *issue = std::get_if<IssueLicense>(&action);
  const auto *roll_out = std::get_if<RollOut>(&action);
  const auto *licenses = std::get_if<PlaceInitLicenses>(&action);
  const auto *submit_job = std::get_if<SubmitIbmJob>(&action);
  const auto *run_job = std::get_if<RunIbmJob>(&action);
  const auto *cold_start = std::get_if<ColdStart>(&action);
  const auto *ibm_operator = std::get_if<ChooseIbmOperator>(&action);
  const auto *use_effect = std::get_if<UseEffect>(&action);
  const auto *effect_cards = std::get_if<ChooseEffectCards>(&action);
  const auto *gift = std::get_if<ExchangeGift>(&action);
  const auto *init_order = std::get_if<SelectInitEffect>(&action);
  const auto *orchestrate = std::get_if<OrchestrateBattle>(&action);
  const auto *batch = std::get_if<BatchMove>(&action);
  const auto *retry = std::get_if<ResolveRetryAttack>(&action);
  const auto *movement_effect = std::get_if<ResolveMovementEffect>(&action);
  const auto *hijack = std::get_if<HijackProcess>(&action);
  const auto *worker = std::get_if<UseWorker>(&action);
  const auto *linking = std::get_if<UseDynamicLinking>(&action);
  const auto *before_order = std::get_if<SelectBeforeRoll>(&action);
  const auto *watchdog = std::get_if<ResolveWatchdog>(&action);
  const auto *deploy = std::get_if<ResolveDeployment>(&action);
  const bool before_response = before_order || watchdog || deploy;
  const auto *compile_choice = std::get_if<CompileWithChoice>(&action);
  const auto *compile = compile_choice ? &compile_choice->compile
                                       : std::get_if<CompileModule>(&action);
  const auto *commit = std::get_if<CommitCode>(&action);
  const auto *distribute = std::get_if<Distribute>(&action);
  const auto *install = std::get_if<CleanInstall>(&action);
  const auto *train = std::get_if<TrainMaintainer>(&action);
  const auto *gnu_sync = std::get_if<GnuSyncAction>(&action);
  const auto *worm_refresh = std::get_if<WormRefresh>(&action);
  const auto *worm_move = std::get_if<WormMove>(&action);
  const auto *worm_scan = std::get_if<WormScan>(&action);
  const auto *subroutine = std::get_if<RunSubroutine>(&action);
  const auto *worm_damage = std::get_if<ChooseWormDamage>(&action);
  const auto *worm_action = std::get_if<WormAction>(&action);
  const auto *worm_battle_response =
      worm_action ? std::get_if<WormBattleResponse>(worm_action) : nullptr;
  const auto *host_choice =
      worm_action ? std::get_if<ChooseHostModule>(worm_action) : nullptr;
  if (worm_action && worm_action->index() >= 7 &&
      version_ < worm_pack_record_version)
    return CommandStatus::wrong_phase;
  const auto *virus_action = std::get_if<VirusAction>(&action);
  const auto *copyleft = std::get_if<CopyleftResponse>(&action);
  const auto *trim_repo = std::get_if<TrimRepo>(&action);
  const auto *gnu_order = std::get_if<OrderGnuResponses>(&action);
  const auto *bears_action = std::get_if<BearsAction>(&action);
  const bool bears_reaction =
      bears_action &&
      (std::holds_alternative<ResolveBearsDisperse>(*bears_action) ||
       std::holds_alternative<ChooseBearsCapture>(*bears_action) ||
       std::holds_alternative<ReleaseBearsAssets>(*bears_action) ||
       std::holds_alternative<ChooseBearsBattleAbility>(*bears_action));
  const auto *crowd_action = std::get_if<CrowdAction>(&action);
  const auto *crowd_answer = std::get_if<CrowdRespondException>(&action);
  const auto *defense_support = std::get_if<ChooseDefenseSupport>(&action);
  const bool free_reserves =
      crowd_action &&
      std::holds_alternative<CrowdReleaseReserves>(*crowd_action);
  const auto *scale_action = std::get_if<ScaleAction>(&action);
  const bool scale_bounty =
      scale_action && std::holds_alternative<ScaleReturnSample>(*scale_action);
  const auto *swarm_action = std::get_if<SwarmAction>(&action);
  const auto *swarm_compile = std::get_if<SwarmCompile>(&action);
  const auto *swarm_fault =
      swarm_action ? std::get_if<SwarmFaultTolerance>(swarm_action) : nullptr;
  const auto *aws_outage = std::get_if<ChooseAwsOutage>(&action);
  const auto gnu_responses = current.gnu_responses();
  const auto waiting =
      current.state.standard ? current.state.standard->waiting : std::nullopt;
  if (current.state.landmark_setup && !landmark)
    return CommandStatus::landmark_setup_required;
  if (landmark && !current.state.landmark_setup)
    return CommandStatus::wrong_phase;
  const bool choosing_faction = current.state.draft && waiting &&
                                !current.state.draft->pending_placement();
  if (choosing_faction && !pick)
    return CommandStatus::draft_pick_required;
  if (pick && !choosing_faction)
    return CommandStatus::wrong_phase;
  if (waiting && !setup && !landmark && !pick)
    return CommandStatus::setup_required;
  const bool choosing_hands = current.state.starting_hands && !waiting;
  if (choosing_hands && !keep)
    return CommandStatus::starting_hand_required;
  if (keep && !choosing_hands)
    return CommandStatus::wrong_phase;
  if ((open_link || use_landmark) && !current.state.turn)
    return CommandStatus::wrong_phase;
  if (setup && !waiting)
    return CommandStatus::invalid_setup;
  if (setup && !configuration_.factions && !configuration_.draft &&
      !std::holds_alternative<MicrosoftSetup>(*setup)) {
    const bool correct_faction =
        current.state.gnu ? std::holds_alternative<GnuSetup>(*setup)
        : current.state.worms[seat_index(actor)]
            ? std::holds_alternative<WormSetup>(*setup)
        : current.state.virus ? std::holds_alternative<VirusSetup>(*setup)
                              : std::holds_alternative<IbmSetup>(*setup);
    if (!correct_faction)
      return CommandStatus::invalid_setup;
  }
  if (virus_action && (!current.state.virus || !current.state.turn ||
                       current.state.faction_for(actor) != Faction::virus))
    return CommandStatus::wrong_phase;
  if ((worm_refresh || worm_move || worm_scan || subroutine ||
       (worm_action && !worm_battle_response && !host_choice)) &&
      (!current.state.worms[seat_index(actor)] || !current.state.turn))
    return CommandStatus::wrong_phase;
  if ((commit || distribute || install || train || gnu_sync) &&
      (!current.state.gnu || !current.state.turn ||
       current.state.faction_for(actor) != Faction::gnu))
    return CommandStatus::wrong_phase;
  if (licenses && !current.state.turn)
    return CommandStatus::wrong_phase;
  if ((use_effect || effect_cards || init_order || hijack || worker ||
       linking || orchestrate || batch) &&
      (!current.state.turn || !current.state.base_effects))
    return CommandStatus::invalid_effect;
  if (compile_choice && version_ < immediate_choice_record_version)
    return CommandStatus::invalid_effect;
  if ((submit_job || run_job || cold_start || ibm_operator) &&
      (!current.state.turn || !current.state.ibm_queue ||
       current.state.faction_for(actor) != Faction::ibm))
    return CommandStatus::wrong_phase;
  if ((admin || march) &&
      (!current.state.turn ||
       current.state.faction_for(actor) != Faction::microsoft))
    return CommandStatus::wrong_phase;
  if ((build || issue || roll_out) &&
      (!current.state.turn || !current.state.faction_actions ||
       current.state.faction_for(actor) != Faction::microsoft))
    return CommandStatus::wrong_phase;
  const auto *response = std::get_if<BattleResponse>(&action);
  const auto *handler = std::get_if<PlayExceptionHandler>(&action);
  const auto *restore = std::get_if<RestoreResponse>(&action);
  const auto *restore_node = std::get_if<ChooseRestoreNode>(&action);
  const auto *casualties = std::get_if<ChooseCasualties>(&action);
  const auto *aggressive = std::get_if<ChooseAggressiveExecution>(&action);
  const auto *effects = aggressive ? &aggressive->effects
                                   : std::get_if<ChooseBattleEffects>(&action);
  const auto *effect_order = std::get_if<OrderBattleEffects>(&action);
  if (current.state.bears_ability) {
    if (!bears_action ||
        !std::holds_alternative<ChooseBearsBattleAbility>(*bears_action) ||
        current.state.faction_for(actor) != Faction::bears)
      return CommandStatus::bears_choice_required;
  } else if (!current.state.bears_dispersals.empty()) {
    if (!bears_action ||
        !std::holds_alternative<ResolveBearsDisperse>(*bears_action) ||
        current.state.bears_dispersals.front().first != actor)
      return CommandStatus::bears_choice_required;
  } else if (current.state.bears_capture) {
    if (!bears_action ||
        !std::holds_alternative<ChooseBearsCapture>(*bears_action) ||
        current.state.faction_for(actor) != Faction::bears)
      return CommandStatus::bears_choice_required;
  } else if (current.state.bears && current.state.bears->release) {
    if (!bears_action ||
        !std::holds_alternative<ReleaseBearsAssets>(*bears_action) ||
        current.state.bears->release != actor)
      return CommandStatus::bears_choice_required;
  } else if (bears_reaction) {
    return CommandStatus::wrong_phase;
  } else if (free_reserves) {
    if (current.state.faction_for(actor) != Faction::crowdstrike)
      return CommandStatus::wrong_turn;
  } else if (current.state.crowdstrike &&
             current.state.crowdstrike->exception) {
    if (!crowd_answer ||
        current.state.faction_for(actor) != Faction::crowdstrike)
      return CommandStatus::crowd_response_required;
  } else if (crowd_answer) {
    return CommandStatus::wrong_phase;
  } else if (current.state.damage && current.state.damage->defense_support) {
    if (!defense_support ||
        current.state.damage->defense_support->defender != actor)
      return CommandStatus::defense_support_required;
  } else if (defense_support) {
    return CommandStatus::wrong_phase;
  } else if (!current.state.scale_bounties.empty()) {
    if (!scale_bounty || actor != current.state.scale_bounties.front().second)
      return CommandStatus::scale_bounty_required;
  } else if (scale_bounty) {
    return CommandStatus::wrong_phase;
  } else if (current.state.swarm_fault_battle) {
    if (!swarm_fault || current.state.faction_for(actor) != Faction::swarm)
      return CommandStatus::swarm_choice_required;
  } else if (swarm_fault) {
    return CommandStatus::wrong_phase;
  } else if (current.state.aws && !current.state.aws->outage.empty()) {
    if (!aws_outage || current.state.faction_for(actor) != Faction::aws)
      return CommandStatus::aws_outage_required;
  } else if (aws_outage) {
    return CommandStatus::wrong_phase;
  } else if (landmark) {
    if (actor != current.state.landmark_setup->placer)
      return CommandStatus::wrong_turn;
  } else if (waiting) {
    if (actor != *waiting)
      return CommandStatus::wrong_turn;
  } else if (choosing_hands) {
    if ((*current.state.starting_hands)[seat_index(actor)])
      return CommandStatus::invalid_starting_hand;
  } else if (current.state.worm_battle) {
    if (!worm_battle_response ||
        current.state.worm_battle->choice.responder != actor)
      return CommandStatus::battle_response_required;
  } else if (worm_battle_response) {
    return CommandStatus::wrong_phase;
  } else if (current.worm_damage_seat()) {
    if (!worm_damage || current.worm_damage_seat() != actor)
      return CommandStatus::worm_damage_required;
  } else if (worm_damage) {
    return CommandStatus::wrong_phase;
  } else if (current.state.exchange_giver) {
    if (!gift || actor != current.state.exchange_giver)
      return CommandStatus::exchange_gift_required;
  } else if (gift) {
    return CommandStatus::wrong_phase;
  } else if (current.state.storage_hub) {
    const auto responder = current.state.storage_hub->prompt.responder;
    if (responder ? (!storage_hub || *responder != actor)
                  : (!storage_order || current.state.active != actor))
      return CommandStatus::storage_hub_required;
  } else if (storage_hub || storage_order) {
    return CommandStatus::wrong_phase;
  } else if (gnu_responses.size() > 1) {
    if (!gnu_order || actor != current.state.active ||
        std::ranges::find(gnu_responses, gnu_order->first) ==
            gnu_responses.end())
      return CommandStatus::gnu_order_required;
  } else if (gnu_order) {
    return CommandStatus::wrong_phase;
  } else if (!gnu_responses.empty() &&
             gnu_responses.front() == GnuResponse::repo) {
    if (!trim_repo || current.state.faction_for(actor) != Faction::gnu)
      return CommandStatus::trim_repo_required;
  } else if (trim_repo) {
    return CommandStatus::wrong_phase;
  } else if (!gnu_responses.empty() &&
             gnu_responses.front() == GnuResponse::copyleft) {
    if (!copyleft || actor != current.state.copyleft->actor)
      return CommandStatus::copyleft_required;
  } else if (copyleft) {
    return CommandStatus::invalid_copyleft;
  } else if (current.state.before_roll) {
    const auto &prompt = current.state.before_roll->prompt;
    if (prompt.selected
            ? actor != prompt.selected->owner || (!watchdog && !deploy)
            : actor != current.state.active || !before_order)
      return CommandStatus::before_roll_required;
  } else if (before_response) {
    return CommandStatus::wrong_phase;
  } else if (current.state.after_roll) {
    const auto responder = current.state.after_roll->prompt.responder;
    if (responder ? !effects || *responder != actor
                  : !effect_order || current.state.active != actor)
      return CommandStatus::battle_effects_required;
  } else if (effects || effect_order) {
    return CommandStatus::wrong_phase;
  } else if (current.state.damage) {
    if (!casualties || actor != current.state.damage->prompt->victim)
      return CommandStatus::choose_casualties;
  } else if (casualties) {
    return CommandStatus::wrong_phase;
  } else if (current.state.restore) {
    if (!restore || current.state.faction_for(actor) != Faction::microsoft)
      return CommandStatus::restore_response_required;
  } else if (current.state.immediate_effect) {
    if (!restore_node || actor != current.state.active)
      return CommandStatus::restore_order_required;
  } else if (restore_node) {
    return CommandStatus::invalid_restore;
  } else if (restore) {
    return CommandStatus::invalid_restore;
  } else if (current.state.battle) {
    if ((!response && !handler) ||
        actor != current.state.battle->prompt.responder()) {
      return CommandStatus::battle_response_required;
    }
  } else if (response || handler) {
    return CommandStatus::no_battle_response;
  } else if (current.state.host_choice) {
    if (!host_choice || current.state.host_choice->responder != actor)
      return CommandStatus::invalid_worm_action;
  } else if (host_choice) {
    return CommandStatus::wrong_phase;
  } else if (current.state.retry_attack) {
    if (!retry || actor != current.state.retry_attack->attacker)
      return CommandStatus::retry_attack_required;
  } else if (retry) {
    return CommandStatus::wrong_phase;
  } else if (!current.state.movement_effects.empty()) {
    if (!movement_effect ||
        actor != current.state.movement_effects.back().prompt.actor)
      return CommandStatus::movement_effect_required;
  } else if (movement_effect) {
    return CommandStatus::wrong_phase;
  } else if (actor != current.state.active) {
    return CommandStatus::wrong_turn;
  }
  if (current.state.turn && !bears_reaction && !free_reserves &&
      !crowd_answer && !defense_support && !scale_bounty && !swarm_fault &&
      !aws_outage && !gift && !storage_hub && !storage_order && !copyleft &&
      !trim_repo && !gnu_order && !worm_damage && !worm_battle_response &&
      !host_choice && !before_response && !retry &&
      !current.state.orchestrating && !current.state.batch_processing &&
      current.state.movement_effects.empty()) {
    const auto status = targeted
                            ? current.check_phase(StartBattle{targeted->node})
                        : compile_choice ? current.check_phase(*compile)
                        : aggressive     ? current.check_phase(*effects)
                                         : current.check_phase(action);
    if (status != CommandStatus::accepted)
      return status;
  }
  Frame next{current.state,
             current.random,
             PlayedCommand{actor, command, modifiers},
             {}};
  if (modifiers.abstraction || modifiers.sudo) {
    if (version_ < action_modifiers_record_version)
      return CommandStatus::invalid_effect;
    const auto status = next.prepare_modifiers(actor, modifiers);
    if (status != CommandStatus::accepted)
      return status;
  }
  auto &state = next.state;
  state.gnu_response.reset();
  auto &hand = state.hands[seat_index(actor)];
  if (landmark || use_landmark) {
    const auto status = landmark
                            ? next.place_landmark(*landmark)
                            : next.use_landmark(actor, *use_landmark, target);
    if (status != CommandStatus::accepted)
      return status;
  } else if (pick) {
    const auto status = next.draft_faction(actor, *pick);
    if (status != CommandStatus::accepted)
      return status;
  } else if (setup) {
    if (const auto *profile = std::get_if<WormSetup>(setup)) {
      const auto available = worm_profiles(state.worm_pack);
      if (std::ranges::find(available, profile->profile) == available.end() ||
          std::ranges::any_of(state.worms, [&](const auto &other) {
            return other && other->view.setup &&
                   other->view.setup->profile == profile->profile;
          }))
        return CommandStatus::invalid_setup;
    }
    if (state.draft) {
      const auto pending = state.draft->pending_placement();
      if (const auto *worm_setup = std::get_if<WormSetup>(setup);
          worm_setup && pending->worm_profile != worm_setup->profile)
        return CommandStatus::invalid_setup;
      if (!state.standard->apply_advanced(
              actor, *setup, state.board, state.map, state.turn_order,
              version_ < aws_distribution_record_version))
        return CommandStatus::invalid_setup;
      if (const auto *bears = std::get_if<BearsSetup>(setup))
        if (std::ranges::any_of(bears->profiles, [&](auto profile) {
              return std::ranges::find(pending->cells, profile) ==
                     pending->cells.end();
            }))
          return CommandStatus::invalid_setup;
      state.draft->finish_placement(actor);
      state.standard->waiting = state.draft->next_seat();
    } else if (!state.standard->apply(actor, *setup, state.board, state.map,
                                      state.turn_order,
                                      !configuration_.factions)) {
      return CommandStatus::invalid_setup;
    }
    if (state.ibm_queue && std::holds_alternative<IbmSetup>(*setup)) {
      next.add_system_jobs();
    }
    next.events.push_back({.kind = EventKind::faction_set_up,
                           .actor = actor,
                           .card = {},
                           .setup = *setup});
    if (const auto *profile = std::get_if<WormSetup>(setup))
      next.setup_worm(actor, *profile);
    if (const auto *infection = std::get_if<VirusSetup>(setup)) {
      state.virus->target = infection->target;
      if (state.draft)
        state.virus->samples = 2;
    }
    if (const auto *botnet = std::get_if<BotnetSetup>(setup);
        botnet && botnet->homeland) {
      state.botnet->payloads[node_index(*botnet->homeland)] =
          BotnetToken{*botnet->payload};
      --state.botnet->supply[static_cast<std::size_t>(*botnet->payload)];
    }
    if (const auto *att_setup = std::get_if<AttSetup>(setup)) {
      state.att->prices = att_setup->prices;
      state.att->payments[seat_index(actor)] = 3;
    }
    if (const auto *bears_setup = std::get_if<BearsSetup>(setup))
      next.setup_bears(*bears_setup);
    if (const auto *space_setup = std::get_if<SpaceXSetup>(setup))
      state.map.stations[node_index(space_setup->home)] =
          GroundStation::starlink;
    if (const auto *scale_setup = std::get_if<ScaleSetup>(setup))
      next.setup_scale(*scale_setup);
    if (const auto *swarm_setup = std::get_if<SwarmSetup>(setup)) {
      state.swarm->orchestrator = swarm_setup->home;
      next.stock_abandoned_hosts(next.worm_count() == 2);
    }
    if (const auto *aws_setup = std::get_if<AwsSetup>(setup))
      state.aws->gateways[node_index(aws_setup->home)] = true;
    if (const auto *aws_setup = std::get_if<AwsDraftSetup>(setup))
      state.aws->gateways[node_index(aws_setup->placement.home)] = true;
    if (std::holds_alternative<GnuSetup>(*setup)) {
      for (int source = 0; source < 3; ++source)
        next.draw_source();
    }
    if (!state.standard->waiting && !state.starting_hands &&
        version_ >= phase_record_version) {
      next.start_turn();
    } else if (!state.standard->waiting && !state.starting_hands) {
      next.events.push_back({EventKind::turn_started, state.active, {}});
    }
  } else if (take_monopoly || activate_monopoly || claim_monopoly) {
    const auto status =
        take_monopoly       ? next.take_monopoly(actor, *take_monopoly)
        : activate_monopoly ? next.activate_monopoly(actor, *activate_monopoly)
                            : next.claim_monopoly(actor, *claim_monopoly);
    if (status != CommandStatus::accepted)
      return status;
  } else if (storage_hub || storage_order) {
    const auto status = storage_hub
                            ? next.choose_storage_hub(actor, *storage_hub)
                            : next.order_storage_hub(*storage_order);
    if (status != CommandStatus::accepted)
      return status;
  } else if (keep) {
    const auto status = next.keep_starting_hand(actor, *keep);
    if (status != CommandStatus::accepted)
      return status;
  } else if (open_link) {
    const auto status = next.open_link(actor, *open_link);
    if (status != CommandStatus::accepted)
      return status;
  } else if (bears_action) {
    const auto status = next.bears_action(actor, *bears_action);
    if (status != CommandStatus::accepted)
      return status;
  } else if (crowd_action || crowd_answer || defense_support) {
    const auto status = crowd_action ? next.crowd_action(actor, *crowd_action)
                        : crowd_answer
                            ? next.respond_crowd_exception(actor, *crowd_answer)
                            : next.choose_defense_support(*defense_support);
    if (status != CommandStatus::accepted)
      return status;
  } else if (const auto *exception = std::get_if<CrowdException>(&action)) {
    const auto status = next.apply_crowd_exception(actor, *exception);
    if (status != CommandStatus::accepted)
      return status;
  } else if (const auto *space = std::get_if<SpaceXAction>(&action)) {
    const auto status = next.spacex_action(actor, *space);
    if (status != CommandStatus::accepted)
      return status;
  } else if (const auto *access = std::get_if<OpenStarLink>(&action)) {
    const auto status = next.open_starlink(actor, *access);
    if (status != CommandStatus::accepted)
      return status;
  } else if (const auto *source = std::get_if<DrawFromConstellation>(&action)) {
    state.orbital_draw_preference[seat_index(actor)] = source->enabled;
  } else if (const auto *spectrum = std::get_if<SpectrumAllocation>(&action)) {
    const auto status = next.allocate_spectrum(actor, *spectrum);
    if (status != CommandStatus::accepted)
      return status;
  } else if (const auto *onboard = std::get_if<OrbitalSyncCompile>(&action)) {
    const auto status = next.onboard_compile(actor, *onboard);
    if (status != CommandStatus::accepted)
      return status;
  } else if (scale_action) {
    const auto status = next.scale_action(actor, *scale_action);
    if (status != CommandStatus::accepted)
      return status;
  } else if (swarm_fault || swarm_action || swarm_compile) {
    const auto status =
        swarm_fault ? next.resolve_swarm_fault(actor, *swarm_fault)
        : swarm_action
            ? next.swarm_action(actor, *swarm_action)
            : next.compile(actor, swarm_compile->compile,
                           swarm_compile->choice ? &*swarm_compile->choice
                                                 : nullptr,
                           false, swarm_compile->keep);
    if (status != CommandStatus::accepted)
      return status;
  } else if (const auto *probe = std::get_if<ProbeBotnet>(&action)) {
    const auto status = next.probe_botnet(actor, *probe);
    if (status != CommandStatus::accepted)
      return status;
  } else if (const auto *botnet = std::get_if<BotnetAction>(&action)) {
    const auto status = next.botnet_action(actor, *botnet);
    if (status != CommandStatus::accepted)
      return status;
  } else if (const auto *purchase = std::get_if<BuyAttService>(&action)) {
    const auto status = next.buy_att_service(actor, *purchase);
    if (status != CommandStatus::accepted)
      return status;
  } else if (const auto *carrier = std::get_if<AttAction>(&action)) {
    const auto status = next.att_action(actor, *carrier);
    if (status != CommandStatus::accepted)
      return status;
  } else if (aws_outage) {
    const auto status = next.choose_aws_outage(actor, *aws_outage);
    if (status != CommandStatus::accepted)
      return status;
    if (state.immediate_effect && !state.restore)
      next.advance_immediate_effect();
  } else if (const auto *service = std::get_if<UseAwsService>(&action)) {
    const auto status = next.use_aws_service(actor, *service);
    if (status != CommandStatus::accepted)
      return status;
  } else if (const auto *aws = std::get_if<AwsAction>(&action)) {
    const auto status = next.aws_action(actor, *aws);
    if (status != CommandStatus::accepted)
      return status;
  } else if (worm_battle_response || host_choice) {
    const auto status = worm_battle_response
                            ? next.respond_to_worm_battle(*worm_battle_response)
                            : next.choose_host_module(actor, *host_choice);
    if (status != CommandStatus::accepted)
      return status;
  } else if (worm_action || virus_action) {
    const auto status = worm_action ? next.worm_action(*worm_action, target)
                                    : next.virus_action(*virus_action, target);
    if (status != CommandStatus::accepted)
      return status;
  } else if (worm_damage) {
    const auto status = next.choose_worm_damage(actor, *worm_damage);
    if (status != CommandStatus::accepted)
      return status;
  } else if (worm_refresh || worm_move || worm_scan || subroutine) {
    const auto status = worm_refresh ? next.refresh_worm(*worm_refresh)
                        : worm_move  ? next.move_worm(actor, *worm_move)
                        : worm_scan  ? next.scan_worm()
                                     : next.run_subroutine(*subroutine);
    if (status != CommandStatus::accepted)
      return status;
  } else if (gnu_order) {
    state.gnu_response = gnu_order->first;
  } else if (copyleft || trim_repo) {
    const auto status = copyleft ? next.respond_to_copyleft(*copyleft)
                                 : next.trim_repo(*trim_repo);
    if (status != CommandStatus::accepted)
      return status;
  } else if (commit || distribute || install || train || gnu_sync) {
    const auto status = commit       ? next.commit_code(*commit)
                        : distribute ? next.distribute(*distribute)
                        : install    ? next.clean_install(*install)
                        : train      ? next.train_maintainer(*train)
                                     : next.gnu_sync_action(*gnu_sync);
    if (status != CommandStatus::accepted)
      return status;
  } else if (effects || effect_order) {
    const auto status =
        effects
            ? next.choose_battle_effects(
                  actor, *effects, aggressive ? &aggressive->payment : nullptr)
            : next.order_battle_effects(*effect_order);
    if (status != CommandStatus::accepted)
      return status;
  } else if (before_response) {
    const auto status = before_order ? next.select_before_roll(*before_order)
                        : watchdog   ? next.respond_watchdog(actor, *watchdog)
                                     : next.respond_deployment(actor, *deploy);
    if (status != CommandStatus::accepted)
      return status;
  } else if (init_order) {
    const auto status = next.select_init_effect(*init_order);
    if (status != CommandStatus::accepted)
      return status;
  } else if (orchestrate) {
    const auto status = next.orchestrate_battle(actor, *orchestrate, target);
    if (status != CommandStatus::accepted)
      return status;
  } else if (batch) {
    const auto status = next.batch_move(*batch, target);
    if (status != CommandStatus::accepted)
      return status;
  } else if (retry) {
    const auto status = next.resolve_retry_attack(actor, *retry, target);
    if (status != CommandStatus::accepted)
      return status;
  } else if (movement_effect) {
    const auto status =
        next.resolve_movement_effect(actor, *movement_effect, target);
    if (status != CommandStatus::accepted)
      return status;
  } else if (hijack) {
    const auto status = next.hijack_process(actor, *hijack, target);
    if (status != CommandStatus::accepted)
      return status;
  } else if (worker) {
    const auto status = next.use_worker(actor, *worker, target);
    if (status != CommandStatus::accepted)
      return status;
  } else if (linking) {
    const auto status = next.use_dynamic_linking(actor, *linking, target);
    if (status != CommandStatus::accepted)
      return status;
  } else if (use_effect || effect_cards || gift) {
    const auto status = use_effect ? next.use_effect(actor, *use_effect, target)
                        : effect_cards
                            ? next.choose_effect_cards(actor, *effect_cards)
                            : next.exchange_gift(actor, *gift);
    if (status != CommandStatus::accepted)
      return status;
  } else if (casualties) {
    const auto status = next.choose_casualties(*casualties);
    if (status != CommandStatus::accepted)
      return status;
  } else if (submit_job || run_job || cold_start || ibm_operator) {
    const auto status = submit_job   ? next.submit_job(*submit_job)
                        : run_job    ? next.run_job(*run_job, target)
                        : cold_start ? next.cold_start(*cold_start)
                                     : next.choose_operator(*ibm_operator);
    if (status != CommandStatus::accepted)
      return status;
  } else if (licenses) {
    if (!next.place_init_licenses(*licenses))
      return CommandStatus::choose_init_licenses;
  } else if (restore) {
    const auto status = next.restore(*restore);
    if (status != CommandStatus::accepted)
      return status;
  } else if (restore_node) {
    const auto status = next.choose_restore_node(*restore_node);
    if (status != CommandStatus::accepted)
      return status;
  } else if (response || handler) {
    const auto status = response ? next.respond_to_battle(actor, *response)
                                 : next.play_exception_handler(actor, *handler);
    if (status != CommandStatus::accepted) {
      return status;
    }
  } else if (battle || targeted) {
    if (state.worms[seat_index(actor)].has_value() &&
        !next.exhaust_worm(actor, Module::exploit))
      return CommandStatus::invalid_worm_action;
    const auto status =
        targeted ? next.start_battle(actor, targeted->node, targeted->defender)
                 : next.start_battle(actor, battle->node);
    if (status != CommandStatus::accepted) {
      return status;
    }
    if (state.turn)
      ++state.turn->actions_spent;
  } else if (std::holds_alternative<DrawCard>(action)) {
    if (state.drew_this_turn) {
      return CommandStatus::already_drew;
    }
    if (state.deck.empty()) {
      return CommandStatus::empty_deck;
    }
    next.draw(actor);
    state.drew_this_turn = true;
  } else if (discard || admin) {
    const auto card =
        std::ranges::find(hand, discard ? discard->card : admin->card);
    if (card == hand.end()) {
      return CommandStatus::card_not_in_hand;
    }
    if (admin) {
      if (next.action_suit(actor, *card) != "Root")
        return CommandStatus::root_card_required;
      ++state.turn->action_limit;
    }
    next.discard_card(*card);
    next.events.push_back({EventKind::discarded, actor, *card});
    hand.erase(card);
    next.refill_deck();
  } else if (march) {
    auto status = next.move(actor, march->first);
    if (status == CommandStatus::accepted && march->second) {
      if (!state.movement_effects.empty()) {
        status = next.validate_move(actor, *march->second);
        state.movement_effects.back().continuation = *march->second;
        state.movement_effects.back().sudo_node = next.sudo_node;
      } else if (state.copyleft) {
        status = next.validate_move(actor, *march->second);
        state.copyleft->next_move = march->second;
        state.copyleft->sudo_node = next.sudo_node;
      } else {
        status = next.move(actor, *march->second);
      }
    }
    if (status != CommandStatus::accepted)
      return status;
    ++state.turn->actions_spent;
  } else if (const auto *move = std::get_if<MoveProcesses>(&action)) {
    const auto status = next.move(actor, *move);
    if (status != CommandStatus::accepted) {
      return status;
    }
    if (state.turn)
      ++state.turn->actions_spent;
  } else if (compile) {
    const bool automated =
        state.turn && state.turn->phase_offer == Effect::build_automation;
    const bool downlinked = state.downlink_card == compile->card;
    if (downlinked)
      state.downlink_card.reset();
    const auto status = next.compile(
        actor, *compile, compile_choice ? &compile_choice->choice : nullptr,
        automated || downlinked);
    if (status != CommandStatus::accepted) {
      return status;
    }
    if (automated)
      next.finish_build_automation(actor);
  } else if (build || issue || roll_out) {
    const auto status = build   ? next.build(actor, *build)
                        : issue ? next.issue_license(actor, *issue)
                                : next.roll_out(actor, *roll_out);
    if (status != CommandStatus::accepted)
      return status;
    ++state.turn->actions_spent;
  } else if (state.turn) {
    const auto status = next.end_phase();
    if (status != CommandStatus::accepted)
      return status;
  } else {
    if (hand.size() > hand_limit) {
      return CommandStatus::hand_limit;
    }
    state.active = state.turn_order.next(actor);
    state.drew_this_turn = false;
    state.used_shuttle = false;
    next.refresh_services(state.active);
    next.events.push_back({EventKind::turn_started, state.active, {}});
  }

  if ((modifiers.abstraction && !next.abstraction_used) ||
      (modifiers.sudo && !next.sudo_used))
    return CommandStatus::invalid_effect;
  if (modifiers.abstraction) {
    for (auto &event : next.events) {
      if (event.actor == actor && event.card == modifiers.abstraction->card)
        event.shown_suit =
            action_suits[static_cast<std::size_t>(modifiers.abstraction->suit)];
    }
  }
  next.modifier_actor.reset();
  next.abstraction.reset();
  next.sudo_node.reset();
  if (state.before_roll)
    next.advance_before_roll();
  if (state.retry_candidate)
    next.offer_retry_attack();
  next.advance_movement_effects();
  if (state.orchestrating)
    next.finish_orchestration();
  if (state.batch_processing)
    next.advance_batch_processing();
  if (state.swarm) {
    next.advance_swarm_loot();
    if (state.faction_for(state.active) == Faction::swarm)
      next.advance_swarm_init(state.active);
  }
  if (state.scale) {
    next.reconcile_scale_centers();
    next.finish_scale_extraction();
  }
  if (state.active != current.state.active &&
      state.worms[seat_index(current.state.active)])
    state.worms[seat_index(current.state.active)]->coercion.reset();
  next.settle_worm_coercion(actor);
  // Keep existing records' explicit EndTurn between Retaliate and Uplink.
  if (state.record_version >= spacex_uplink_record_version && !state.winner &&
      state.spacex && state.faction_for(state.active) == Faction::spacex &&
      state.turn && state.turn->phase == Phase::sync &&
      state.spacex->sync == SpaceXSyncStep::retaliate &&
      !state.turn->phase_offer && state.onboard_free_suits.empty() &&
      !state.downlink_card && !state.immediate_effect && !state.host_choice &&
      !next.battle_pending() &&
      next.view_spacex(state.active).retaliation_sites.empty())
    state.spacex->sync = SpaceXSyncStep::uplink;
  if (preview)
    return CommandStatus::accepted;
  if (cursor_ + 1 == frames_.size()) {
    frames_.push_back(std::move(next));
  } else {
    frames_[cursor_ + 1] = std::move(next);
    frames_.erase(frames_.begin() + cursor_ + 2, frames_.end());
  }
  ++cursor_;
  ++revision_;
  return CommandStatus::accepted;
}

CommandStatus MatchSession::undo(Revision expected) {
  if (expected != revision_) {
    return CommandStatus::stale_revision;
  }
  if (cursor_ == 0) {
    return CommandStatus::no_undo;
  }
  --cursor_;
  ++revision_;
  return CommandStatus::accepted;
}

CommandStatus MatchSession::redo(Revision expected) {
  if (expected != revision_) {
    return CommandStatus::stale_revision;
  }
  if (cursor_ + 1 == frames_.size()) {
    return CommandStatus::no_redo;
  }
  ++cursor_;
  ++revision_;
  return CommandStatus::accepted;
}

MatchRecord MatchSession::record() const {
  const auto &[mode, map, outage, advanced, deck, landmarks, factions, draft,
               relocate, pack] = configuration_;
  MatchRecord result{version_,  seed_,    {},       cursor_,  mode,
                     map,       outage,   advanced, deck,     revision_,
                     landmarks, factions, draft,    relocate, pack};
  for (std::size_t index = 1; index < frames_.size(); ++index) {
    result.commands.push_back(*frames_[index].play);
  }
  return result;
}

std::optional<MatchSession> MatchSession::replay(const MatchRecord &record) {
  const bool card_only = record.version == card_only_record_version;
  const bool pre_battle =
      card_only || record.version == movement_record_version;
  if ((!pre_battle && record.version != battle_record_version &&
       record.version != infrastructure_record_version &&
       record.version != standard_setup_record_version &&
       record.version != phase_record_version &&
       record.version != microsoft_record_version &&
       record.version != license_record_version &&
       record.version != casualty_record_version &&
       record.version != ibm_record_version &&
       record.version != persistent_record_version &&
       record.version != timed_record_version &&
       record.version != battle_effect_record_version &&
       record.version != immediate_record_version &&
       record.version != gnu_repo_record_version &&
       record.version != gnu_distribution_record_version &&
       record.version != gnu_copyleft_record_version &&
       record.version != worm_setup_record_version &&
       record.version != worm_combat_record_version &&
       record.version != worm_action_record_version &&
       record.version != virus_record_version &&
       record.version != backbone_record_version &&
       record.version != fixed_maps_record_version &&
       record.version != outage_record_version &&
       record.version != advanced_record_version &&
       record.version != deck_record_version &&
       record.version != landmark_record_version &&
       record.version != alternate_effect_record_version &&
       record.version != movement_effect_record_version &&
       record.version != immediate_choice_record_version &&
       record.version != control_effect_record_version &&
       record.version != worker_record_version &&
       record.version != build_automation_record_version &&
       record.version != aggressive_record_version &&
       record.version != before_roll_record_version &&
       record.version != exception_handler_record_version &&
       record.version != dynamic_linking_record_version &&
       record.version != privilege_claim_record_version &&
       record.version != crash_dumps_record_version &&
       record.version != orchestration_record_version &&
       record.version != batch_record_version &&
       record.version != retry_record_version &&
       record.version != movement_follow_up_record_version &&
       record.version != action_modifiers_record_version &&
       record.version != targeted_battle_record_version &&
       record.version != roster_record_version &&
       record.version != monopoly_record_version &&
       record.version != draft_record_version &&
       record.version != faction_target_record_version &&
       record.version != deck_target_record_version &&
       record.version != landmark_relocation_record_version &&
       record.version != aws_record_version &&
       record.version != att_record_version &&
       record.version != botnet_record_version &&
       record.version != swarm_record_version &&
       record.version != scale_record_version &&
       record.version != spacex_record_version &&
       record.version != crowd_record_version &&
       record.version != bears_record_version &&
       record.version != worm_pack_record_version &&
       record.version != aws_distribution_record_version &&
       record.version != record_version) ||
      (record.worm_pack != WormPack::base &&
       record.version < worm_pack_record_version) ||
      record.worm_pack > WormPack::all ||
      (record.factions &&
       (record.version < roster_record_version ||
        record.mode != MatchMode::standard ||
        roster_size(*record.factions, record.worm_pack) < 2)) ||
      (record.draft &&
       (record.version < draft_record_version || record.factions ||
        record.mode != MatchMode::standard || !record.advanced ||
        !valid_draft(*record.draft, record.worm_pack))) ||
      (record.mode == MatchMode::standard &&
       record.version < standard_setup_record_version) ||
      (record.mode == MatchMode::microsoft_gnu &&
       record.version < gnu_repo_record_version) ||
      (record.mode == MatchMode::microsoft_worm &&
       record.version < worm_setup_record_version) ||
      (record.mode == MatchMode::microsoft_virus &&
       record.version < virus_record_version) ||
      (record.mode != MatchMode::prototype &&
       record.mode != MatchMode::standard &&
       record.mode != MatchMode::microsoft_gnu &&
       record.mode != MatchMode::microsoft_worm &&
       record.mode != MatchMode::microsoft_virus) ||
      (record.map == MapKind::backbone &&
       record.version < backbone_record_version) ||
      (record.map != MapKind::campus && record.map != MapKind::backbone &&
       record.version < fixed_maps_record_version) ||
      (record.map == MapKind::outage &&
       (record.version < outage_record_version || !record.outage.valid())) ||
      static_cast<std::size_t>(record.map) >
          static_cast<std::size_t>(MapKind::outage) ||
      (record.advanced && (record.version < advanced_record_version ||
                           record.mode == MatchMode::prototype)) ||
      (record.deck != DeckKind::base &&
       (record.version < deck_record_version ||
        static_cast<std::size_t>(record.deck) >
            static_cast<std::size_t>(DeckKind::automation))) ||
      (record.landmarks && (record.version < landmark_record_version ||
                            !record.advanced || record.landmarks > 2)) ||
      (record.relocate_preplaced_landmark &&
       (record.version < landmark_relocation_record_version ||
        !record.landmarks ||
        (record.map != MapKind::firewall &&
         record.map != MapKind::switchboard))) ||
      (record.version < aws_record_version &&
       ((record.factions && std::ranges::find(*record.factions, Faction::aws) !=
                                record.factions->end()) ||
        (record.draft &&
         std::ranges::find(record.draft->eligible, Faction::aws) !=
             record.draft->eligible.end()))) ||
      (record.version < att_record_version &&
       ((record.factions && std::ranges::find(*record.factions, Faction::att) !=
                                record.factions->end()) ||
        (record.draft &&
         std::ranges::find(record.draft->eligible, Faction::att) !=
             record.draft->eligible.end()))) ||
      (record.version < botnet_record_version &&
       ((record.factions &&
         std::ranges::find(*record.factions, Faction::botnet) !=
             record.factions->end()) ||
        (record.draft &&
         std::ranges::find(record.draft->eligible, Faction::botnet) !=
             record.draft->eligible.end()))) ||
      (record.version < swarm_record_version &&
       ((record.factions &&
         std::ranges::find(*record.factions, Faction::swarm) !=
             record.factions->end()) ||
        (record.draft &&
         std::ranges::find(record.draft->eligible, Faction::swarm) !=
             record.draft->eligible.end()))) ||
      (record.version < scale_record_version &&
       ((record.factions &&
         std::ranges::find(*record.factions, Faction::scale) !=
             record.factions->end()) ||
        (record.draft &&
         std::ranges::find(record.draft->eligible, Faction::scale) !=
             record.draft->eligible.end()))) ||
      (record.version < spacex_record_version &&
       ((record.factions &&
         std::ranges::find(*record.factions, Faction::spacex) !=
             record.factions->end()) ||
        (record.draft &&
         std::ranges::find(record.draft->eligible, Faction::spacex) !=
             record.draft->eligible.end()))) ||
      (record.version < crowd_record_version &&
       ((record.factions &&
         std::ranges::find(*record.factions, Faction::crowdstrike) !=
             record.factions->end()) ||
        (record.draft &&
         std::ranges::find(record.draft->eligible, Faction::crowdstrike) !=
             record.draft->eligible.end()))) ||
      (record.version < bears_record_version &&
       ((record.factions &&
         std::ranges::find(*record.factions, Faction::bears) !=
             record.factions->end()) ||
        (record.draft &&
         std::ranges::find(record.draft->eligible, Faction::bears) !=
             record.draft->eligible.end()))) ||
      record.cursor > record.commands.size()) {
    return std::nullopt;
  }
  MatchSession session{
      record.seed, record.version,
      MatchConfiguration{record.mode, record.map, record.outage,
                         record.advanced, record.deck, record.landmarks,
                         record.factions, record.draft,
                         record.relocate_preplaced_landmark, record.worm_pack}};
  for (const auto &play : record.commands) {
    if ((card_only && std::holds_alternative<MoveProcesses>(play.command)) ||
        (pre_battle &&
         (std::holds_alternative<StartBattle>(play.command) ||
          std::holds_alternative<BattleResponse>(play.command))) ||
        (record.version < infrastructure_record_version &&
         std::holds_alternative<CompileModule>(play.command)) ||
        session.submit(play.actor, session.revision(), play.command,
                       play.modifiers) != CommandStatus::accepted) {
      return std::nullopt;
    }
  }
  session.cursor_ = record.cursor;
  session.revision_ = std::max(session.revision_, record.revision);
  return session;
}

}  // namespace sudo_game
