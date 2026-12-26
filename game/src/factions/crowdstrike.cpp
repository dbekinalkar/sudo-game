#include "match/match.hpp"
#include "match/random.hpp"

#include <algorithm>
#include <type_traits>

namespace sudo_game {

bool MatchSession::Frame::tamper_protected(Seat actor, NodeId node) const {
  return state.crowdstrike && node_index(node) < state.board.size() &&
         state.crowdstrike->endpoints[node_index(node)] ==
             EndpointMode::prevention &&
         state.faction_for(actor) != Faction::crowdstrike;
}

void MatchSession::Frame::remove_endpoint(NodeId node, bool enemy) {
  auto &crowd = *state.crowdstrike;
  crowd.endpoints[node_index(node)] = EndpointMode::none;
  crowd.activated[node_index(node)] = false;
  if (enemy && crowd.reserves)
    --crowd.reserves;
}

void MatchSession::Frame::start_crowd_init() {
  auto &crowd = *state.crowdstrike;
  crowd.activated.fill(false);
  crowd.sync = CrowdSyncStep::review;
  crowd.compiled = false;
}

void MatchSession::Frame::stand_down_endpoints(Seat actor) {
  auto &crowd = *state.crowdstrike;
  for (const auto &node : state.map.nodes) {
    auto &endpoint = crowd.endpoints[node_index(node.id)];
    if (endpoint != EndpointMode::prevention)
      continue;
    const auto ruler = ruler_at(node.id);
    if (ruler && ruler != actor) {
      endpoint = EndpointMode::detection;
      events.push_back({.kind = EventKind::crowd_endpoint,
                        .actor = actor,
                        .card = {},
                        .battle_node = node.id,
                        .amount = static_cast<std::size_t>(endpoint)});
    }
  }
}

std::optional<Seat>
MatchSession::Frame::crowd_worm_support(const BattlePrompt &battle) const {
  if (!state.crowdstrike || !worm_faction(state.faction_for(battle.attacker)))
    return std::nullopt;
  const auto seat = state.standard->seat_for(Faction::crowdstrike).value();
  if (seat == battle.defender ||
      state.worms[seat_index(battle.attacker)]
              ->view.relationships[seat_index(seat)] != WormTrust::allied ||
      !state.board[node_index(battle.node)].processes[seat_index(seat)])
    return std::nullopt;
  return seat;
}

std::optional<Seat>
MatchSession::Frame::crowd_intervention(const BattlePrompt &battle) const {
  if (!state.crowdstrike ||
      state.crowdstrike->endpoints[node_index(battle.node)] ==
          EndpointMode::none ||
      worm_faction(state.faction_for(battle.defender)))
    return std::nullopt;
  const auto seat = state.standard->seat_for(Faction::crowdstrike).value();
  if (seat == battle.attacker || seat == battle.defender ||
      crowd_worm_support(battle) == seat ||
      !state.board[node_index(battle.node)].processes[seat_index(seat)])
    return std::nullopt;
  return seat;
}

CommandStatus MatchSession::Frame::choose_defense_support(
    const ChooseDefenseSupport &action) {
  auto &damage = *state.damage;
  const auto prompt = *damage.defense_support;
  if (action.crowdstrike > prompt.crowdstrike ||
      action.orbital > prompt.orbital ||
      action.crowdstrike + action.orbital != prompt.hits)
    return CommandStatus::defense_support_required;
  damage.support_losses = action;
  damage.defense_support.reset();
  advance_damage();
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::apply_crowd_exception(Seat actor,
                                           const CrowdException &action) {
  const auto index = node_index(action.node);
  auto &crowd = *state.crowdstrike;
  if (index >= state.board.size() ||
      crowd.endpoints[index] != EndpointMode::prevention)
    return CommandStatus::invalid_crowd_action;
  crowd.endpoints[index] = EndpointMode::detection;
  crowd.exception = action.node;
  events.push_back(
      {.kind = EventKind::crowd_endpoint,
       .actor = actor,
       .card = {},
       .battle_node = action.node,
       .amount = static_cast<std::size_t>(EndpointMode::detection)});
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::respond_crowd_exception(
    Seat actor, const CrowdRespondException &action) {
  auto &crowd = *state.crowdstrike;
  const auto node = *crowd.exception;
  if ((action.store &&
       (action.deploy || crowd.reserves >= 4 || !available_processes(actor))) ||
      action.deploy > crowd.reserves ||
      (action.deploy && !can_place_at(actor, node)))
    return CommandStatus::invalid_crowd_action;
  crowd.reserves += action.store;
  crowd.reserves -= action.deploy;
  state.board[node_index(node)].processes[seat_index(actor)] += action.deploy;
  crowd.exception.reset();
  events.push_back({.kind = EventKind::crowd_reserves,
                    .actor = actor,
                    .card = {},
                    .battle_node = node,
                    .amount = crowd.reserves});
  return CommandStatus::accepted;
}

bool MatchSession::Frame::advance_crowd_phase() {
  auto &crowd = *state.crowdstrike;
  if (state.turn->phase != Phase::sync)
    return false;
  if (crowd.sync == CrowdSyncStep::review) {
    crowd.sync = CrowdSyncStep::compile_or_draw;
    return true;
  }
  if (crowd.sync == CrowdSyncStep::compile_or_draw) {
    if (!crowd.compiled) {
      const auto endpoints =
          state.map.nodes.size() -
          std::ranges::count(crowd.endpoints, EndpointMode::none);
      for (std::size_t i = 0; i < endpoints / 2 && !state.deck.empty(); ++i)
        draw(state.active);
    }
    crowd.sync = CrowdSyncStep::secure;
    return true;
  }
  if (crowd.sync == CrowdSyncStep::secure) {
    crowd_action(state.active, CrowdAction{CrowdSecure{}});
    return true;
  }
  return false;
}

CommandStatus
MatchSession::Frame::check_crowd_phase(const Command &command) const {
  const auto &crowd = *state.crowdstrike;
  const auto &turn = *state.turn;
  if (std::holds_alternative<CrowdAction>(command))
    return CommandStatus::accepted;
  if (turn.phase == Phase::sync &&
      crowd.sync == CrowdSyncStep::compile_or_draw &&
      std::holds_alternative<CompileModule>(command))
    return CommandStatus::accepted;
  if (turn.phase == Phase::sync && crowd.sync == CrowdSyncStep::cleanup &&
      std::holds_alternative<DiscardCard>(command) &&
      state.hands[seat_index(state.active)].size() > 5)
    return CommandStatus::accepted;
  return CommandStatus::wrong_phase;
}

CommandStatus MatchSession::Frame::crowd_action(Seat actor,
                                                const CrowdAction &action) {
  auto &crowd = *state.crowdstrike;
  const auto index = seat_index(actor);
  const auto reserve = [&]() {
    if (crowd.reserves < 4 && available_processes(actor))
      ++crowd.reserves;
  };
  if (const auto *drop = std::get_if<CrowdReleaseReserves>(&action)) {
    if (!drop->count || drop->count > crowd.reserves)
      return CommandStatus::invalid_crowd_action;
    crowd.reserves -= drop->count;
    events.push_back({.kind = EventKind::crowd_reserves,
                      .actor = actor,
                      .card = {},
                      .amount = crowd.reserves});
    return CommandStatus::accepted;
  }
  if (state.turn->phase == Phase::sync) {
    if (const auto *secure = std::get_if<CrowdSecure>(&action)) {
      if (crowd.sync != CrowdSyncStep::secure)
        return CommandStatus::wrong_phase;
      for (const auto station : secure->remove) {
        const auto site = node_index(station);
        if (site >= state.board.size() ||
            crowd.endpoints[site] == EndpointMode::none)
          return CommandStatus::invalid_crowd_action;
        remove_endpoint(station, false);
        events.push_back(
            {.kind = EventKind::crowd_endpoint,
             .actor = actor,
             .card = {},
             .battle_node = station,
             .amount = static_cast<std::size_t>(EndpointMode::none)});
      }
      std::size_t audited = 0;
      for (const auto &node : state.map.nodes) {
        auto &endpoint = crowd.endpoints[node_index(node.id)];
        if (endpoint == EndpointMode::none)
          continue;
        if (endpoint == EndpointMode::detection && rules_at(actor, node.id)) {
          endpoint = EndpointMode::prevention;
          events.push_back({.kind = EventKind::crowd_endpoint,
                            .actor = actor,
                            .card = {},
                            .battle_node = node.id,
                            .amount = static_cast<std::size_t>(endpoint)});
        }
        if (endpoint == EndpointMode::prevention &&
            std::ranges::any_of(
                state.turn_order.participating(), [&](Seat enemy) {
                  return enemy != actor &&
                         !casualty_targets(node.id, enemy).empty();
                }))
          ++audited;
      }
      constexpr std::array<std::size_t, 7> audit{0, 1, 2, 2, 3, 4, 4};
      SeatCounts points{};
      points[index] = audit.at(audited);
      events.push_back({.kind = EventKind::crowd_audit,
                        .actor = actor,
                        .card = {},
                        .amount = points[index]});
      score(points);
      if (!state.winner && !state.deck.empty())
        draw(actor);
      crowd.sync = CrowdSyncStep::cleanup;
      return CommandStatus::accepted;
    }
    const auto *review = std::get_if<CrowdReview>(&action);
    if (!review || crowd.sync != CrowdSyncStep::review)
      return CommandStatus::wrong_phase;
    const auto pending = std::ranges::find(crowd.revealed, review->card);
    if (pending == crowd.revealed.end())
      return CommandStatus::invalid_crowd_action;
    const auto suit = card_by_id(review->card).face.suit;
    if (review->mode == CrowdReviewMode::return_card) {
      if (review->node || review->destination || review->defender ||
          review->reserve_released)
        return CommandStatus::invalid_crowd_action;
    } else if (!review->node ||
               node_index(*review->node) >= state.board.size() ||
               crowd.endpoints[node_index(*review->node)] ==
                   EndpointMode::none ||
               (review->mode == CrowdReviewMode::release
                    ? suit != "Root"
                    : suit == "Root" ||
                          !state.map.matches(*review->node, suit))) {
      return CommandStatus::invalid_crowd_action;
    }
    crowd.revealed.erase(pending);
    auto &hand = state.hands[index];
    if (review->mode != CrowdReviewMode::enforce)
      hand.push_back(review->card);
    if (review->mode == CrowdReviewMode::enforce) {
      if (review->destination || review->defender || review->reserve_released)
        return CommandStatus::invalid_crowd_action;
      reserve();
      crowd.endpoints[node_index(*review->node)] = EndpointMode::prevention;
      discard_card(review->card);
      events.push_back(
          {.kind = EventKind::crowd_endpoint,
           .actor = actor,
           .card = review->card,
           .battle_node = *review->node,
           .amount = static_cast<std::size_t>(EndpointMode::prevention)});
      refill_deck();
    } else if (review->mode == CrowdReviewMode::release) {
      if (review->destination || review->defender)
        return CommandStatus::invalid_crowd_action;
      auto &processes = state.board[node_index(*review->node)].processes[index];
      const auto removed = std::min(processes, bounded_draw(random, 4));
      processes -= removed;
      if (review->reserve_released)
        crowd.reserves += std::min(removed, 4 - crowd.reserves);
      else if (rules_at(actor, *review->node)) {
        SeatCounts points{};
        points[index] = 1;
        score(points);
      }
      events.push_back({.kind = EventKind::crowd_reserves,
                        .actor = actor,
                        .card = review->card,
                        .battle_node = *review->node,
                        .amount = crowd.reserves});
    } else if (review->mode == CrowdReviewMode::evict) {
      if (!review->destination || review->reserve_released ||
          !state.map.movement_link(*review->node, *review->destination))
        return CommandStatus::invalid_crowd_action;
      const auto status = start_battle(actor, *review->node, review->defender);
      if (status != CommandStatus::accepted)
        return status;
      state.battle->prompt.evict_to = review->destination;
    } else if (review->mode != CrowdReviewMode::return_card) {
      return CommandStatus::invalid_crowd_action;
    }
    return CommandStatus::accepted;
  }
  if (state.turn->phase != Phase::init)
    return CommandStatus::wrong_phase;
  const auto *moving = std::get_if<CrowdMove>(&action);
  const auto *fight = std::get_if<CrowdBattle>(&action);
  const auto *install = std::get_if<CrowdInstall>(&action);
  const auto *recruit = std::get_if<CrowdRecruit>(&action);
  if (!moving && !fight && !install && !recruit)
    return CommandStatus::invalid_crowd_action;
  const auto node = moving    ? moving->move.from
                    : fight   ? fight->node
                    : install ? install->node
                              : recruit->node;
  const auto payment = moving    ? moving->card
                       : fight   ? fight->card
                       : install ? install->card
                                 : recruit->card;
  const auto site = node_index(node);
  if (site >= state.board.size())
    return CommandStatus::invalid_crowd_action;
  auto &hand = state.hands[index];
  const auto card = std::ranges::find(hand, payment);
  if (card == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto suit = action_suit(actor, payment);
  if (suit != "Root" && !state.map.matches(node, suit))
    return CommandStatus::invalid_crowd_action;
  hand.erase(card);
  events.push_back({.kind = EventKind::crowd_revealed,
                    .actor = actor,
                    .card = payment,
                    .battle_node = node});
  bool discard = false;
  if (moving) {
    const auto status = move(actor, moving->move);
    if (status != CommandStatus::accepted)
      return status;
  } else if (fight) {
    const auto status = start_battle(actor, node, fight->defender);
    if (status != CommandStatus::accepted)
      return status;
    discard = crowd.endpoints[site] != EndpointMode::none;
  } else if (install) {
    if (!can_place_at(actor, node) ||
        crowd.endpoints[site] != EndpointMode::none ||
        std::ranges::count(crowd.endpoints, EndpointMode::none) <=
            static_cast<std::ptrdiff_t>(state.board.size() - 6) ||
        install->reserves > crowd.reserves)
      return CommandStatus::invalid_crowd_action;
    crowd.endpoints[site] = EndpointMode::detection;
    crowd.reserves -= install->reserves;
    state.board[site].processes[index] += install->reserves;
    discard = !rules_at(actor, node);
    events.push_back(
        {.kind = EventKind::crowd_endpoint,
         .actor = actor,
         .card = {},
         .battle_node = node,
         .amount = static_cast<std::size_t>(EndpointMode::detection)});
  } else {
    if (!can_place_at(actor, node) || !available_processes(actor))
      return CommandStatus::invalid_crowd_action;
    ++state.board[site].processes[index];
    events.push_back({.kind = EventKind::processes_recruited,
                      .actor = actor,
                      .card = {},
                      .battle_node = node,
                      .amount = 1});
  }
  if (discard) {
    discard_card(payment);
    events.push_back({EventKind::discarded, actor, payment});
    refill_deck();
  } else {
    crowd.revealed.push_back(payment);
  }
  return CommandStatus::accepted;
}

}  // namespace sudo_game
