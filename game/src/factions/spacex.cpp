#include "match/match.hpp"
#include "match/random.hpp"

#include <algorithm>

namespace sudo_game {

void MatchSession::Frame::add_orbital_cards() {
  for (const auto &card : orbital_cards())
    if (state.turn_order.count > 2 ||
        card.monopoly != Monopoly::global_coverage)
      state.deck.push_back(card.id);
  shuffle(state.deck, random);
}

SpaceXView MatchSession::Frame::view_spacex(Seat viewer) const {
  auto view = *state.spacex;
  view.draw_constellation = state.orbital_draw_preference[seat_index(viewer)];
  const auto owner = state.standard->seat_for(Faction::spacex).value();
  if (state.active == owner && state.turn && state.turn->phase == Phase::sync &&
      view.sync == SpaceXSyncStep::retaliate) {
    for (const auto &node : state.map.nodes) {
      const auto index = node_index(node.id);
      if (state.map.stations[index] != GroundStation::starshield ||
          view.retaliation_completed[index])
        continue;
      if (std::ranges::any_of(state.turn_order.participating(),
                              [&](Seat rival) {
                                return can_start_battle(owner, node.id, rival);
                              }))
        view.retaliation_sites.push_back(node.id);
    }
  }
  return view;
}

void MatchSession::Frame::start_spacex_init() {
  auto &spacex = *state.spacex;
  spacex.used_stations.fill(false);
  spacex.retaliation_completed.fill(false);
  spacex.uplinked = false;
  spacex.init = SpaceXInitStep::compile;
  spacex.sync = SpaceXSyncStep::retaliate;
}

bool MatchSession::Frame::advance_spacex_phase() {
  auto &spacex = *state.spacex;
  const auto &turn = *state.turn;
  if (turn.phase == Phase::init && spacex.init == SpaceXInitStep::compile) {
    spacex.init = SpaceXInitStep::reinforce_or_reconnect;
    return true;
  }
  if (turn.phase != Phase::sync)
    return false;
  if (spacex.sync == SpaceXSyncStep::retaliate) {
    spacex.sync = SpaceXSyncStep::uplink;
    return true;
  }
  if (spacex.sync == SpaceXSyncStep::uplink) {
    const auto stations =
        std::ranges::count(state.map.stations, GroundStation::starlink);
    const auto draws = 1 + (stations >= 2) + (stations >= 4) + (stations >= 8);
    for (int i = 0; i < draws && !state.deck.empty(); ++i)
      draw(state.active);
    spacex.sync = SpaceXSyncStep::cleanup;
    return true;
  }
  return false;
}

CommandStatus
MatchSession::Frame::check_spacex_phase(const Command &command) const {
  const auto &spacex = *state.spacex;
  const auto &turn = *state.turn;
  if (std::holds_alternative<SpaceXAction>(command))
    return CommandStatus::accepted;
  if (turn.phase == Phase::init && spacex.init == SpaceXInitStep::compile &&
      std::holds_alternative<CompileModule>(command))
    return CommandStatus::accepted;
  if (turn.phase == Phase::sync && spacex.sync == SpaceXSyncStep::cleanup &&
      std::holds_alternative<DiscardCard>(command) &&
      state.hands[seat_index(state.active)].size() > 5)
    return CommandStatus::accepted;
  return CommandStatus::wrong_phase;
}

void MatchSession::Frame::reinforce_stations(Seat actor) {
  const auto player = seat_index(actor);
  auto reserve = available_processes(actor);
  for (const auto &node : state.map.nodes) {
    const auto index = node_index(node.id);
    if (!reserve)
      break;
    if (state.map.stations[index] != GroundStation::starshield ||
        !can_place_at(actor, node.id))
      continue;
    ++state.board[index].processes[player];
    --reserve;
    events.push_back({.kind = EventKind::orbit_reinforced,
                      .actor = actor,
                      .card = {},
                      .battle_node = node.id,
                      .amount = 1});
  }
}

void MatchSession::Frame::disrupt_starlinks(Seat enemy) {
  const auto owner = state.standard->seat_for(Faction::spacex).value();
  for (const auto &node : state.map.nodes) {
    const auto index = node_index(node.id);
    if (state.map.stations[index] != GroundStation::starlink ||
        !faction_present(enemy, node.id) || tamper_protected(owner, node.id))
      continue;
    state.map.stations[index] = GroundStation::starshield;
    if (available_processes(owner) && can_place_at(owner, node.id))
      ++state.board[index].processes[seat_index(owner)];
    events.push_back({.kind = EventKind::orbit_disrupted,
                      .actor = owner,
                      .card = {},
                      .battle_node = node.id,
                      .affected_seat = enemy});
  }
}

void MatchSession::Frame::remove_ground_station(NodeId node, Seat remover,
                                                bool in_battle) {
  const auto index = node_index(node);
  const bool link = state.map.stations[index] == GroundStation::starlink;
  state.map.stations[index] = GroundStation::none;
  state.spacex->used_stations[index] = false;
  if (link && !in_battle)
    disrupt_starlinks(remover);
}

std::optional<Seat>
MatchSession::Frame::orbital_defense(const BattlePrompt &battle) const {
  if (!state.spacex || state.faction_for(battle.defender) != Faction::spacex ||
      state.map.stations[node_index(battle.node)] == GroundStation::none)
    return std::nullopt;
  for (const auto seat : state.turn_order.participating()) {
    const auto &monopoly = state.active_monopolies[seat_index(seat)];
    if (seat != battle.attacker && seat != battle.defender && monopoly &&
        att_lessor(battle.defender, battle.attacker) != seat &&
        card_by_id(monopoly->card).monopoly == Monopoly::global_coverage)
      return seat;
  }
  return std::nullopt;
}

void MatchSession::Frame::discard_interrupt(CardId card) {
  if (state.spacex && card == orbital_interrupt_card)
    state.spacex->constellation.insert(state.spacex->constellation.begin(),
                                       card);
  else
    discard_card(card);
}

CommandStatus MatchSession::Frame::open_starlink(Seat actor,
                                                 const OpenStarLink &action) {
  auto &spacex = *state.spacex;
  const auto index = node_index(action.node);
  if (spacex.opened_access || index >= state.board.size() ||
      !faction_present(actor, action.node) ||
      tamper_protected(actor, action.node) ||
      state.map.stations[index] != GroundStation::starshield)
    return CommandStatus::invalid_spacex_action;
  const auto ruler = ruler_at(action.node);
  if (action.payment.has_value() != (ruler && *ruler != actor))
    return CommandStatus::invalid_spacex_action;
  if (action.payment) {
    auto &hand = state.hands[seat_index(actor)];
    const auto found = std::ranges::find(hand, *action.payment);
    if (found == hand.end())
      return CommandStatus::card_not_in_hand;
    state.hands[seat_index(*ruler)].push_back(*found);
    events.push_back({.kind = EventKind::exchange_gifted,
                      .actor = actor,
                      .card = *found,
                      .card_viewer = actor,
                      .affected_seat = ruler});
    hand.erase(found);
  }
  state.map.stations[index] = GroundStation::starlink;
  events.push_back({.kind = EventKind::orbit_station,
                    .actor = actor,
                    .card = {},
                    .battle_node = action.node});
  spacex.opened_access = true;
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::allocate_spectrum(Seat actor,
                                       const SpectrumAllocation &action) {
  if (action.suit >= 3)
    return CommandStatus::invalid_spacex_action;
  const auto suit = action_suits[action.suit];
  const auto amount =
      std::ranges::count_if(state.map.nodes, [&](const auto &node) {
        return state.map.stations[node_index(node.id)] ==
                   GroundStation::starlink &&
               state.map.matches(node.id, suit) && rules_at(actor, node.id);
      });
  auto &area = state.play_areas[seat_index(actor)];
  const auto effect = std::ranges::find_if(area, [](auto id) {
    return card_by_id(id).effect->effect == Effect::spectrum_allocation;
  });
  discard_card(*effect);
  area.erase(effect);
  refill_deck();
  SeatCounts points{};
  points[seat_index(actor)] = amount;
  events.push_back({.kind = EventKind::orbit_spectrum,
                    .actor = actor,
                    .card = {},
                    .amount = action.suit});
  score(points);
  close_phase_offer();
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::onboard_compile(Seat actor,
                                     const OrbitalSyncCompile &action) {
  if (action.nodes.empty())
    return CommandStatus::invalid_compilation_pieces;
  for (const auto suit : state.onboard_free_suits) {
    if (std::ranges::all_of(action.nodes, [&](auto node) {
          return node_index(node) < state.board.size() &&
                 state.map.node(node).suit == suit;
        }))
      return compile(actor, {action.card, action.nodes},
                     action.choice ? &*action.choice : nullptr, false, {},
                     suit);
  }
  return CommandStatus::invalid_compilation_pieces;
}

CommandStatus
MatchSession::Frame::compile_orbital_effect(Seat actor, const Card &card,
                                            const CompileChoice *choice) {
  const auto owner = state.standard->seat_for(Faction::spacex).value();
  const auto effect = card.effect->effect;
  if (effect == Effect::downlink) {
    auto &pile = state.spacex->constellation;
    if (pile.empty())
      return CommandStatus::empty_deck;
    const auto drawn = pile.back();
    pile.pop_back();
    state.hands[seat_index(actor)].push_back(drawn);
    events.push_back({EventKind::orbit_drawn, actor, drawn});
    const auto next = card_by_id(drawn);
    if (next.effect || next.recipe)
      state.downlink_card = drawn;
  } else if (effect == Effect::spectrum_dispute) {
    const auto *action = std::get_if<OrbitalForcedBattle>(choice);
    if (!action)
      return CommandStatus::invalid_effect;
    const auto status = start_battle(owner, action->node, action->defender);
    if (status != CommandStatus::accepted)
      return status;
  } else if (effect == Effect::user_terminal) {
    const auto *action = std::get_if<MoveProcesses>(choice);
    if (!action)
      return CommandStatus::invalid_effect;
    const auto status = move(owner, *action);
    if (status != CommandStatus::accepted)
      return status;
  } else {
    const auto *node = std::get_if<NodeId>(choice);
    if (!node || node_index(*node) >= state.board.size())
      return CommandStatus::invalid_effect;
    auto &station = state.map.stations[node_index(*node)];
    if (effect == Effect::trade_in) {
      if (station != GroundStation::starlink || !rules_at(actor, *node) ||
          tamper_protected(actor, *node))
        return CommandStatus::invalid_effect;
      station = GroundStation::none;
      if (!state.deck.empty())
        draw(actor);
      if (!state.deck.empty())
        draw(owner);
    } else if (effect == Effect::phased_array) {
      if (station == GroundStation::starshield ||
          tamper_protected(actor, *node) ||
          (station == GroundStation::none && !can_place_at(owner, *node)))
        return CommandStatus::invalid_effect;
      station = GroundStation::starshield;
      events.push_back({.kind = EventKind::orbit_escalated,
                        .actor = owner,
                        .card = {},
                        .battle_node = *node});
    } else {
      return CommandStatus::invalid_effect;
    }
  }
  discard_card(card.id);
  refill_deck();
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::spacex_action(Seat actor,
                                                 const SpaceXAction &action) {
  auto &spacex = *state.spacex;
  auto &turn = *state.turn;
  if (turn.phase == Phase::init &&
      spacex.init == SpaceXInitStep::reinforce_or_reconnect) {
    if (std::holds_alternative<SpaceXReinforce>(action)) {
      reinforce_stations(actor);
    } else if (const auto *reconnect = std::get_if<SpaceXReconnect>(&action)) {
      for (const auto id : reconnect->nodes) {
        const auto index = node_index(id);
        if (index >= state.board.size() || tamper_protected(actor, id) ||
            state.map.stations[index] != GroundStation::starshield)
          return CommandStatus::invalid_spacex_action;
        state.map.stations[index] = GroundStation::starlink;
        if (const auto ruler = ruler_at(id); ruler && !state.deck.empty())
          draw(*ruler);
        events.push_back({.kind = EventKind::orbit_station,
                          .actor = actor,
                          .card = {},
                          .battle_node = id});
      }
    } else {
      return CommandStatus::invalid_spacex_action;
    }
    spacex.init = SpaceXInitStep::complete;
    return CommandStatus::accepted;
  }
  if (turn.phase == Phase::sync) {
    if (const auto *battle = std::get_if<SpaceXRetaliate>(&action)) {
      const auto sites = view_spacex(actor).retaliation_sites;
      if (std::ranges::find(sites, battle->node) == sites.end())
        return CommandStatus::invalid_spacex_action;
      const auto status = start_battle(actor, battle->node, battle->defender);
      if (status == CommandStatus::accepted)
        spacex.retaliation_completed[node_index(battle->node)] = true;
      return status;
    }
    const auto *uplink = std::get_if<SpaceXUplink>(&action);
    if (!uplink || spacex.sync != SpaceXSyncStep::uplink || spacex.uplinked)
      return CommandStatus::invalid_spacex_action;
    auto &hand = state.hands[seat_index(actor)];
    const auto card = std::ranges::find(hand, uplink->card);
    if (card == hand.end())
      return CommandStatus::card_not_in_hand;
    auto suit = action_suit(actor, uplink->card);
    if (uplink->root_suit.has_value() != (suit == "Root") ||
        suit == "Orbital" || (uplink->root_suit && *uplink->root_suit >= 3))
      return CommandStatus::invalid_spacex_action;
    if (uplink->root_suit)
      suit = action_suits[*uplink->root_suit];
    const auto amount =
        std::ranges::count_if(state.map.nodes, [&](const auto &node) {
          return state.map.stations[node_index(node.id)] ==
                     GroundStation::starlink &&
                 state.map.matches(node.id, suit);
        });
    SeatCounts points{};
    points[seat_index(actor)] = amount;
    discard_card(*card);
    hand.erase(card);
    refill_deck();
    spacex.uplinked = true;
    events.push_back({.kind = EventKind::orbit_uplink,
                      .actor = actor,
                      .card = uplink->card,
                      .amount = static_cast<std::size_t>(amount)});
    score(points);
    return CommandStatus::accepted;
  }
  if (turn.phase != Phase::run)
    return CommandStatus::wrong_phase;
  if (spacex.deployment) {
    const auto destination = *spacex.deployment;
    if (const auto *moving = std::get_if<SpaceXDeployMove>(&action)) {
      if ((!state.map.movement_link(moving->from, destination) &&
           !state.map.backbone_connects(moving->from, destination)) ||
          std::ranges::find(spacex.deployed_from, moving->from) !=
              spacex.deployed_from.end())
        return CommandStatus::invalid_spacex_action;
      const auto status =
          move(actor, {moving->from, destination, moving->processes});
      if (status == CommandStatus::accepted)
        spacex.deployed_from.push_back(moving->from);
      return status;
    }
    const auto *finish = std::get_if<SpaceXFinishDeploy>(&action);
    if (!finish ||
        (finish->defender && finish->result != SpaceXDeployResult::battle))
      return CommandStatus::invalid_spacex_action;
    if (finish->result == SpaceXDeployResult::station) {
      auto &station = state.map.stations[node_index(destination)];
      if (station != GroundStation::none || !rules_at(actor, destination) ||
          !can_place_at(actor, destination))
        return CommandStatus::invalid_spacex_action;
      station = GroundStation::starlink;
      events.push_back({.kind = EventKind::orbit_station,
                        .actor = actor,
                        .card = {},
                        .battle_node = destination});
    } else if (finish->result == SpaceXDeployResult::battle) {
      const auto status = start_battle(actor, destination, finish->defender);
      if (status != CommandStatus::accepted)
        return status;
    } else if (finish->result != SpaceXDeployResult::finish) {
      return CommandStatus::invalid_spacex_action;
    }
    spacex.deployment.reset();
    spacex.deployed_from.clear();
    return CommandStatus::accepted;
  }
  if (turn.actions_spent >= 3)
    return CommandStatus::action_limit;
  if (const auto *deploy = std::get_if<SpaceXDeploy>(&action)) {
    if (node_index(deploy->node) >= state.board.size())
      return CommandStatus::invalid_spacex_action;
    spacex.deployment = deploy->node;
    events.push_back({.kind = EventKind::orbit_deployed,
                      .actor = actor,
                      .card = {},
                      .battle_node = deploy->node});
  } else if (const auto *escalate = std::get_if<SpaceXEscalate>(&action)) {
    const auto index = node_index(escalate->node);
    if (index >= state.board.size())
      return CommandStatus::invalid_spacex_action;
    auto &station = state.map.stations[index];
    if (station == GroundStation::starshield ||
        tamper_protected(actor, escalate->node) ||
        (station == GroundStation::none &&
         (!can_place_at(actor, escalate->node) ||
          (!state.map.touches_backbone(escalate->node) &&
           !state.board[index].processes[seat_index(actor)]))))
      return CommandStatus::invalid_spacex_action;
    station = GroundStation::starshield;
    events.push_back({.kind = EventKind::orbit_escalated,
                      .actor = actor,
                      .card = {},
                      .battle_node = escalate->node});
    reinforce_stations(actor);
    auto &hand = state.hands[seat_index(actor)];
    if (!hand.empty()) {
      const auto selected = hand.begin() + bounded_draw(random, hand.size());
      discard_card(*selected);
      events.push_back({EventKind::discarded, actor, *selected});
      hand.erase(selected);
      refill_deck();
    }
  } else {
    return CommandStatus::invalid_spacex_action;
  }
  ++turn.actions_spent;
  return CommandStatus::accepted;
}

}  // namespace sudo_game
