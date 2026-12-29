#include "match/match.hpp"
#include "match/random.hpp"

#include <algorithm>
#include <numeric>

namespace sudo_game {

std::size_t MatchSession::Frame::aws_centers(Seat actor,
                                             ServiceType type) const {
  std::size_t count = 0;
  for (const auto &node : state.board) {
    count += std::ranges::count_if(node.slots, [&](const auto &slot) {
      const auto *service = std::get_if<Service>(&slot);
      return service && service->owner == actor && service->type == type;
    });
  }
  return count;
}

std::size_t MatchSession::Frame::aws_reserve(Seat actor) const {
  const auto index = seat_index(actor);
  const auto deployed = std::accumulate(
      state.board.begin(), state.board.end(), state.aws->cloud_processes,
      [index](std::size_t total, const NodeState &node) {
        return total + node.processes[index];
      });
  return 20 - deployed - state.crash_dump_processes[index] -
         att_reserved(actor) - held_as_asset(actor);
}

void MatchSession::Frame::recruit_aws_cloud(Seat actor, std::size_t count) {
  const auto placed = std::min(count, aws_reserve(actor));
  state.aws->cloud_processes += placed;
  if (placed)
    events.push_back({.kind = EventKind::aws_cloud_recruited,
                      .actor = actor,
                      .card = {},
                      .amount = placed});
}

void MatchSession::Frame::return_aws_reveals(Seat actor) {
  auto &hand = state.hands[seat_index(actor)];
  for (const auto card : state.aws->revealed) {
    if (card_by_id(card).face.suit == "Root") {
      discard_card(card);
      events.push_back({EventKind::discarded, actor, card});
    } else {
      hand.push_back(card);
    }
  }
  state.aws->revealed.clear();
  refill_deck();
}

void MatchSession::Frame::discard_aws_outage_card(Seat actor) {
  auto &hand = state.hands[seat_index(actor)];
  if (hand.empty())
    return;
  const auto lost = hand.begin() + bounded_draw(random, hand.size());
  discard_card(*lost);
  events.push_back({EventKind::discarded, actor, *lost});
  hand.erase(lost);
  refill_deck();
}

void MatchSession::Frame::begin_aws_outage() {
  auto &aws = *state.aws;
  const auto actor = state.standard->seat_for(Faction::aws).value();
  for (const auto tier : {3U, 2U, 1U}) {
    for (std::size_t i = 0; i < aws_catalog.size(); ++i) {
      if (aws.enabled[i] && aws_catalog[i].tier == tier)
        aws.outage.push_back(static_cast<AwsService>(i));
    }
    if (!aws.outage.empty())
      break;
  }
  if (aws.outage.size() == 1) {
    choose_aws_outage(actor, {aws.outage.front()});
  } else if (aws.outage.empty()) {
    discard_aws_outage_card(actor);
  }
}

CommandStatus
MatchSession::Frame::choose_aws_outage(Seat actor,
                                       const ChooseAwsOutage &choice) {
  auto &aws = *state.aws;
  if (std::ranges::find(aws.outage, choice.service) == aws.outage.end())
    return CommandStatus::aws_outage_required;
  const auto index = static_cast<std::size_t>(choice.service);
  aws.enabled[index] = false;
  aws.broken[index] = true;
  aws.outage.clear();
  events.push_back({.kind = EventKind::aws_outage,
                    .actor = actor,
                    .card = {},
                    .amount = index});
  discard_aws_outage_card(actor);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::build_aws(Seat actor, const AwsBuild &build,
                                             bool any_suit) {
  auto &hand = state.hands[seat_index(actor)];
  const auto index = node_index(build.node);
  if (index >= state.board.size() || !can_place_at(actor, build.node) ||
      !rules_at(actor, build.node) ||
      (build.center != AwsCenter::data && build.center != AwsCenter::billing))
    return CommandStatus::invalid_aws_action;
  if (std::ranges::find(hand, build.card) == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto type = build.center == AwsCenter::data
                        ? ServiceType::data_center
                        : ServiceType::billing_center;
  auto slots = std::span(state.board[index].slots)
                   .first(state.map.node(build.node).expansion_slots);
  const auto free = std::ranges::find(slots, ExpansionSlot{std::monostate{}});
  if (free == slots.end() || aws_centers(actor, type) >= 3 ||
      (!any_suit && action_suit(actor, build.card) != "Root" &&
       !state.map.matches(build.node, action_suit(actor, build.card))))
    return CommandStatus::invalid_aws_action;
  hand.erase(std::ranges::find(hand, build.card));
  state.aws->revealed.push_back(build.card);
  events.push_back({EventKind::hand_revealed, actor, build.card});
  *free = Service{actor, type};
  events.push_back({.kind = EventKind::service_built,
                    .actor = actor,
                    .card = {},
                    .battle_node = build.node,
                    .service = type});
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::move_aws_cloud(Seat actor, const AwsCloudMove &movement) {
  auto &aws = *state.aws;
  const auto index = node_index(movement.node);
  if (index >= state.board.size() || !aws.gateways[index] ||
      (movement.toward_cloud ? botnet_lockout(actor, movement.node)
                             : !can_place_at(actor, movement.node)) ||
      !movement.processes)
    return CommandStatus::invalid_aws_action;
  auto &local = state.board[index].processes[seat_index(actor)];
  auto &from = movement.toward_cloud ? local : aws.cloud_processes;
  auto &to = movement.toward_cloud ? aws.cloud_processes : local;
  if (movement.processes > from)
    return CommandStatus::invalid_process_count;
  from -= movement.processes;
  to += movement.processes;
  events.push_back({.kind = movement.toward_cloud
                                ? EventKind::aws_cloud_arrival
                                : EventKind::aws_cloud_departure,
                    .actor = actor,
                    .card = {},
                    .battle_node = movement.node,
                    .amount = movement.processes});
  if (!movement.toward_cloud) {
    if (state.gnu && state.gnu_copyleft && state.gnu->adopted[index])
      queue_copyleft(actor, movement.node);
    queue_movement_effects(actor, movement.node);
  }
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::use_aws_service(Seat actor, const UseAwsService &command) {
  if (!state.aws || state.aws->step != AwsRunStep::services)
    return CommandStatus::wrong_phase;
  auto &aws = *state.aws;
  const auto index = static_cast<std::size_t>(command.service);
  if (index >= aws.enabled.size() || !aws.enabled[index])
    return CommandStatus::invalid_aws_action;

  auto service = command.service;
  if (service == AwsService::lambda) {
    if (!command.copy || *command.copy >= AwsService::lambda ||
        !aws.enabled[static_cast<std::size_t>(*command.copy)])
      return CommandStatus::invalid_aws_action;
    service = *command.copy;
  } else if (command.copy) {
    return CommandStatus::invalid_aws_action;
  }

  const bool battle = std::holds_alternative<StartBattle>(command.step) ||
                      std::holds_alternative<StartTargetedBattle>(command.step);
  if (command.follow_up) {
    if (service != AwsService::ecs ||
        aws.follow_up != AwsFollowUp{command.service, battle})
      return CommandStatus::invalid_aws_action;
  } else if (aws.used[index]) {
    return CommandStatus::invalid_aws_action;
  }

  auto status = CommandStatus::invalid_aws_action;
  switch (service) {
  case AwsService::cloudformation:
    if (const auto *build = std::get_if<AwsBuild>(&command.step))
      status = build_aws(actor, *build, true);
    break;
  case AwsService::security:
  case AwsService::transit_gateway:
  case AwsService::ecs:
    if (service != AwsService::transit_gateway) {
      if (const auto *fight = std::get_if<StartBattle>(&command.step))
        status = start_battle(actor, fight->node);
      if (const auto *fight = std::get_if<StartTargetedBattle>(&command.step))
        status = start_battle(actor, fight->node, fight->defender);
    }
    if (service != AwsService::security) {
      if (const auto *movement = std::get_if<MoveProcesses>(&command.step))
        status = move(actor, *movement);
      if (const auto *movement = std::get_if<AwsCloudMove>(&command.step))
        status = move_aws_cloud(actor, *movement);
    }
    break;
  case AwsService::marketplace: {
    const auto *cards = std::get_if<std::vector<CardId>>(&command.step);
    if (!cards || cards->empty())
      break;
    auto &hand = state.hands[seat_index(actor)];
    auto remaining = hand;
    for (const auto card : *cards) {
      const auto found = std::ranges::find(remaining, card);
      if (found == remaining.end())
        return CommandStatus::card_not_in_hand;
      if (action_suit(actor, card) != action_suit(actor, cards->front()))
        return CommandStatus::invalid_aws_action;
      remaining.erase(found);
    }
    hand = std::move(remaining);
    for (const auto card : *cards) {
      discard_card(card);
      events.push_back({EventKind::discarded, actor, card});
    }
    refill_deck();
    SeatCounts points{};
    points[seat_index(actor)] = cards->size();
    score(points);
    status = CommandStatus::accepted;
    break;
  }
  case AwsService::direct_connect:
  case AwsService::billing:
  case AwsService::ec2: {
    if (!std::holds_alternative<std::monostate>(command.step))
      break;
    SeatCounts points{};
    points[seat_index(actor)] =
        service == AwsService::direct_connect
            ? (std::ranges::count(aws.gateways, true) == 3 ? 2 : 0)
            : aws_centers(actor, service == AwsService::billing
                                     ? ServiceType::billing_center
                                     : ServiceType::data_center);
    if (points[seat_index(actor)])
      score(points);
    status = CommandStatus::accepted;
    break;
  }
  case AwsService::lambda:
  case AwsService::count:
    break;
  }
  if (status != CommandStatus::accepted)
    return status;
  events.push_back({.kind = EventKind::aws_service_used,
                    .actor = actor,
                    .card = {},
                    .amount = index});
  aws.used[index] = true;
  aws.follow_up.reset();
  if (service == AwsService::ecs && !command.follow_up)
    aws.follow_up = AwsFollowUp{command.service, battle};
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::aws_action(Seat actor,
                                              const AwsAction &command) {
  if (!state.turn || state.turn->phase != Phase::run ||
      state.faction_for(actor) != Faction::aws)
    return CommandStatus::wrong_phase;
  auto &aws = *state.aws;
  auto &turn = *state.turn;
  auto &hand = state.hands[seat_index(actor)];
  const auto reveal = [&](CardId card) {
    hand.erase(std::ranges::find(hand, card));
    aws.revealed.push_back(card);
    events.push_back({EventKind::hand_revealed, actor, card});
  };
  const auto matches = [&](NodeId node, CardId card) {
    const auto suit = action_suit(actor, card);
    return suit == "Root" || state.map.matches(node, suit);
  };
  if (const auto *enable = std::get_if<AwsEnable>(&command)) {
    const auto service = static_cast<std::size_t>(enable->service);
    if (aws.step != AwsRunStep::enable || service >= aws_catalog.size() ||
        aws.enabled[service] || turn.actions_spent != 0)
      return CommandStatus::wrong_phase;
    const auto &entry = aws_catalog[service];
    if (!aws.quotas[entry.tier - 1] || enable->cards.size() != entry.reveals)
      return CommandStatus::invalid_aws_action;

    std::vector<CardId> checked;
    for (const auto card : enable->cards) {
      if (std::ranges::find(hand, card) == hand.end() ||
          std::ranges::find(checked, card) != checked.end())
        return CommandStatus::card_not_in_hand;
      checked.push_back(card);
    }
    std::array<bool, campus_node_count> used{};
    const auto assign = [&](auto self, std::size_t index) -> bool {
      if (index == checked.size())
        return true;
      for (const auto &node : state.map.nodes) {
        auto &taken = used[node_index(node.id)];
        if (taken || !matches(node.id, checked[index]) ||
            !faction_present(actor, node.id))
          continue;
        taken = true;
        if (self(self, index + 1))
          return true;
        taken = false;
      }
      return false;
    };
    if (!assign(assign, 0))
      return CommandStatus::invalid_aws_action;
    for (const auto card : checked)
      reveal(card);
    --aws.quotas[entry.tier - 1];
    aws.enabled[service] = true;
    aws.broken[service] = false;
    ++turn.actions_spent;
    SeatCounts points{};
    points[seat_index(actor)] = entry.tier;
    events.push_back({.kind = EventKind::aws_enabled,
                      .actor = actor,
                      .card = {},
                      .amount = service});
    score(points);
    return CommandStatus::accepted;
  }

  if (aws.step != AwsRunStep::console)
    return CommandStatus::wrong_phase;
  if (turn.actions_spent >= turn.action_limit)
    return CommandStatus::action_limit;
  if (std::holds_alternative<AwsRecruit>(command)) {
    if (!aws_reserve(actor))
      return CommandStatus::invalid_aws_action;
    recruit_aws_cloud(actor, 1);
  } else if (const auto *build = std::get_if<AwsBuild>(&command)) {
    const auto status = build_aws(actor, *build, false);
    if (status != CommandStatus::accepted)
      return status;
  } else if (const auto *connect = std::get_if<AwsConnect>(&command)) {
    const auto index = node_index(connect->node);
    if (index >= state.board.size() || aws.gateways[index] ||
        !can_place_at(actor, connect->node) || !connect->processes ||
        connect->processes > 4 || connect->processes > aws.cloud_processes)
      return CommandStatus::invalid_aws_action;
    if (std::ranges::find(hand, connect->card) == hand.end())
      return CommandStatus::card_not_in_hand;
    const bool max_gateways = std::ranges::count(aws.gateways, true) == 3;
    if (!matches(connect->node, connect->card) ||
        max_gateways != connect->replace.has_value() ||
        (connect->replace &&
         (node_index(*connect->replace) >= aws.gateways.size() ||
          !aws.gateways[node_index(*connect->replace)])))
      return CommandStatus::invalid_aws_action;
    if (connect->replace)
      aws.gateways[node_index(*connect->replace)] = false;
    hand.erase(std::ranges::find(hand, connect->card));
    discard_card(connect->card);
    events.push_back({EventKind::discarded, actor, connect->card});
    refill_deck();
    aws.cloud_processes -= connect->processes;
    aws.gateways[index] = true;
    state.board[index].processes[seat_index(actor)] += connect->processes;
    events.push_back({.kind = EventKind::aws_connected,
                      .actor = actor,
                      .card = {},
                      .battle_node = connect->node,
                      .amount = connect->processes});
    if (state.gnu && state.gnu_copyleft && state.gnu->adopted[index])
      queue_copyleft(actor, connect->node);
    queue_movement_effects(actor, connect->node);
  } else if (const auto *movement = std::get_if<AwsCloudMove>(&command)) {
    const auto status = move_aws_cloud(actor, *movement);
    if (status != CommandStatus::accepted)
      return status;
  }
  ++turn.actions_spent;
  return CommandStatus::accepted;
}

}  // namespace sudo_game
