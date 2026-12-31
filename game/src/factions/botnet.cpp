#include "match/match.hpp"
#include "match/random.hpp"

#include <algorithm>
#include <numeric>

namespace sudo_game {

std::optional<BotnetPayload> parse_botnet_payload(std::string_view name) {
  constexpr std::array<std::string_view, botnet_payload_names.size()> names{
      "ddos", "lockout", "blackmail", "phishing"};
  const auto found = std::ranges::find(names, name);
  if (found == names.end())
    return std::nullopt;
  return static_cast<BotnetPayload>(found - names.begin());
}

BotnetView MatchSession::Frame::view_botnet(Seat viewer) const {
  const auto &botnet = *state.botnet;
  const auto own = state.faction_for(viewer) == Faction::botnet;
  BotnetView view{};
  view.supply = std::accumulate(botnet.supply.begin(), botnet.supply.end(),
                                std::size_t{});
  if (own)
    view.payload_supply = botnet.supply;
  view.init = botnet.init;
  view.planted_this_turn = botnet.planted_this_turn;
  view.recruited = botnet.recruited;
  view.overtime = botnet.overtime;
  view.sync_resolved = botnet.sync_resolved;
  for (const auto &node : state.map.nodes) {
    const auto index = node_index(node.id);
    if (const auto &payload = botnet.payloads[index])
      view.payloads[index] = BotnetPublicToken{
          own || payload->face_up ? std::optional{payload->payload}
                                  : std::nullopt,
          payload->face_up, payload->activated};
  }
  return view;
}

void MatchSession::Frame::start_botnet_turn() {
  auto &botnet = *state.botnet;
  botnet.init = BotnetInitStep::compile;
  botnet.planted_this_turn = 0;
  botnet.recruited = false;
  botnet.overtime = false;
  botnet.sync_resolved = false;
  for (auto &token : botnet.payloads)
    if (token)
      token->activated = false;
}

void MatchSession::Frame::draw_botnet_hand(Seat actor) {
  const auto count =
      1 + std::ranges::count_if(state.botnet->payloads, [](const auto &token) {
        return token && token->face_up &&
               token->payload == BotnetPayload::blackmail;
      });
  for (std::ptrdiff_t draw_count = 0; draw_count < count && !state.deck.empty();
       ++draw_count)
    draw(actor);
}

bool MatchSession::Frame::botnet_lockout(Seat actor, NodeId node) const {
  if (!state.botnet || node_index(node) >= state.board.size() ||
      state.faction_for(actor) == Faction::botnet)
    return false;
  const auto &token = state.botnet->payloads[node_index(node)];
  return token && token->face_up && token->payload == BotnetPayload::lockout;
}

bool MatchSession::Frame::can_place_at(Seat actor, NodeId node) const {
  return !tamper_protected(actor, node) && !botnet_lockout(actor, node) &&
         node_index(node) < state.board.size() &&
         !state.bricked_nodes[node_index(node)] &&
         (state.faction_for(actor) == Faction::microsoft ||
          can_place_outside_hq(node));
}

CommandStatus
MatchSession::Frame::check_botnet_phase(const Command &command) const {
  const auto &botnet = *state.botnet;
  const auto &turn = *state.turn;
  const auto *action = std::get_if<BotnetAction>(&command);
  if (turn.phase == Phase::init) {
    if (botnet.init == BotnetInitStep::compile &&
        std::holds_alternative<CompileModule>(command))
      return CommandStatus::accepted;
    if (action &&
        ((botnet.init == BotnetInitStep::flip &&
          std::holds_alternative<FlipBotnetPayload>(*action)) ||
         (botnet.init == BotnetInitStep::recruit &&
          std::holds_alternative<BotnetRecruit>(*action) && !botnet.recruited)))
      return CommandStatus::accepted;
    return CommandStatus::wrong_phase;
  }
  if (turn.phase == Phase::sync) {
    if (botnet.sync_resolved)
      return std::holds_alternative<DiscardCard>(command) &&
                     state.hands[seat_index(state.active)].size() > 5
                 ? CommandStatus::accepted
                 : CommandStatus::wrong_phase;
    if (action && std::holds_alternative<BotnetOvertime>(*action))
      return botnet.overtime ? CommandStatus::invalid_botnet_action
                             : CommandStatus::accepted;
    if (!botnet.overtime)
      return CommandStatus::wrong_phase;
  }
  if (turn.actions_spent >= (botnet.overtime ? 1 : 3))
    return CommandStatus::action_limit;
  if ((action && (std::holds_alternative<PlantBotnetPayload>(*action) ||
                  std::holds_alternative<SwapBotnetPayloads>(*action))) ||
      std::holds_alternative<MoveProcesses>(command) ||
      std::holds_alternative<StartBattle>(command) ||
      std::holds_alternative<StartTargetedBattle>(command))
    return CommandStatus::accepted;
  return CommandStatus::wrong_phase;
}

void MatchSession::Frame::remove_botnet_payload(NodeId node, bool probed) {
  auto &botnet = *state.botnet;
  auto &token = botnet.payloads[node_index(node)];
  const auto payload = token->payload;
  token.reset();
  ++botnet.supply[static_cast<std::size_t>(payload)];
  if (payload != BotnetPayload::phishing || probed)
    return;
  const auto actor = state.standard->seat_for(Faction::botnet).value();
  auto reserve = available_processes(actor);
  std::size_t placed = 0;
  for (const auto &adjacent : state.map.nodes) {
    if (!reserve)
      break;
    if (!state.map.link_is_open(node, adjacent.id) ||
        !can_place_at(actor, adjacent.id))
      continue;
    ++state.board[node_index(adjacent.id)].processes[seat_index(actor)];
    --reserve;
    ++placed;
  }
  events.push_back({.kind = EventKind::botnet_phishing,
                    .actor = actor,
                    .card = {},
                    .battle_node = node,
                    .amount = placed});
}

CommandStatus MatchSession::Frame::probe_botnet(Seat actor,
                                                const ProbeBotnet &command) {
  const auto index = node_index(command.node);
  if (index >= state.board.size() ||
      static_cast<std::size_t>(command.guess) >= botnet_payload_names.size() ||
      !faction_present(actor, command.node) ||
      tamper_protected(actor, command.node))
    return CommandStatus::invalid_botnet_action;
  const auto &token = state.botnet->payloads[index];
  if (!token || token->face_up)
    return CommandStatus::invalid_botnet_action;
  auto &hand = state.hands[seat_index(actor)];
  const auto payment = std::ranges::find(hand, command.card);
  if (payment == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto suit = action_suit(actor, command.card);
  if (suit != "Root" && !state.map.matches(command.node, suit))
    return CommandStatus::invalid_botnet_action;

  const auto operator_seat = state.standard->seat_for(Faction::botnet).value();
  const bool found = token->payload == command.guess;
  events.push_back({.kind = EventKind::botnet_card_shown,
                    .actor = actor,
                    .card = command.card,
                    .card_viewer = operator_seat,
                    .battle_node = command.node,
                    .affected_seat = actor});
  events.push_back({.kind = EventKind::botnet_probe,
                    .actor = actor,
                    .card = {},
                    .card_viewer = operator_seat,
                    .battle_node = command.node,
                    .amount = found,
                    .affected_seat = actor});
  if (found) {
    remove_botnet_payload(command.node, true);
    SeatCounts points{};
    points[seat_index(actor)] = 1;
    score(points);
  } else {
    state.hands[seat_index(operator_seat)].push_back(*payment);
    hand.erase(payment);
  }
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::botnet_action(Seat actor,
                                                 const BotnetAction &command) {
  auto &botnet = *state.botnet;
  auto &turn = *state.turn;
  const auto player = seat_index(actor);
  if (std::holds_alternative<BotnetOvertime>(command)) {
    botnet.overtime = true;
    return CommandStatus::accepted;
  }
  if (const auto *plant = std::get_if<PlantBotnetPayload>(&command)) {
    const auto index = node_index(plant->node);
    const auto type = static_cast<std::size_t>(plant->payload);
    const auto cost = 1 + botnet.planted_this_turn;
    if (index >= state.board.size() || botnet.payloads[index] ||
        !can_place_at(actor, plant->node) || type >= botnet.supply.size() ||
        !botnet.supply[type] || state.board[index].processes[player] < cost)
      return CommandStatus::invalid_botnet_action;
    state.board[index].processes[player] -= cost;
    botnet.payloads[index] = BotnetToken{plant->payload};
    --botnet.supply[type];
    ++botnet.planted_this_turn;
    ++turn.actions_spent;
    events.push_back({.kind = EventKind::botnet_planted,
                      .actor = actor,
                      .card = {},
                      .battle_node = plant->node,
                      .amount = cost});
    return CommandStatus::accepted;
  }
  if (const auto *swap = std::get_if<SwapBotnetPayloads>(&command)) {
    const auto first = node_index(swap->first);
    const auto second = node_index(swap->second);
    if (first == second || first >= state.board.size() ||
        second >= state.board.size() || !botnet.payloads[first] ||
        !botnet.payloads[second] ||
        botnet.payloads[first]->face_up != botnet.payloads[second]->face_up)
      return CommandStatus::invalid_botnet_action;
    std::swap(botnet.payloads[first], botnet.payloads[second]);
    ++turn.actions_spent;
    events.push_back({.kind = EventKind::botnet_swapped,
                      .actor = actor,
                      .card = {},
                      .battle_node = swap->first,
                      .payment_sites = {swap->second}});
    return CommandStatus::accepted;
  }
  if (const auto *flip = std::get_if<FlipBotnetPayload>(&command)) {
    const auto index = node_index(flip->node);
    if (index >= state.board.size() || !botnet.payloads[index] ||
        botnet.payloads[index]->face_up ||
        !state.board[index].processes[player] ||
        tamper_protected(actor, flip->node))
      return CommandStatus::invalid_botnet_action;
    auto &token = *botnet.payloads[index];
    token.face_up = true;
    const auto type = token.payload;
    const auto amount =
        std::ranges::count_if(botnet.payloads, [](const auto &payload) {
          return payload && payload->face_up;
        });
    SeatCounts points{};
    points[player] = amount;
    events.push_back({.kind = EventKind::botnet_flipped,
                      .actor = actor,
                      .card = {},
                      .battle_node = flip->node,
                      .amount = static_cast<std::size_t>(type)});
    score(points);
    if (type == BotnetPayload::ddos) {
      remove_botnet_payload(flip->node);
      remove_enemy_node_pieces(actor, std::span{&flip->node, 1}, {});
    } else if (type == BotnetPayload::blackmail) {
      for (const auto rival : state.turn_order.participating()) {
        auto &hand = state.hands[seat_index(rival)];
        if (rival == actor || hand.empty() ||
            !faction_present(rival, flip->node))
          continue;
        const auto selected = hand.begin() + bounded_draw(random, hand.size());
        events.push_back({.kind = EventKind::botnet_card_shown,
                          .actor = rival,
                          .card = *selected,
                          .card_viewer = actor,
                          .battle_node = flip->node,
                          .affected_seat = rival});
        state.hands[player].push_back(*selected);
        hand.erase(selected);
      }
    }
    return CommandStatus::accepted;
  }

  const auto &recruit = std::get<BotnetRecruit>(command);
  auto &hand = state.hands[player];
  const auto card = std::ranges::find(hand, recruit.payment);
  if (card == hand.end())
    return CommandStatus::card_not_in_hand;
  auto suit = action_suit(actor, recruit.payment);
  if (recruit.root_suit.has_value() != (suit == "Root") ||
      (recruit.root_suit && *recruit.root_suit >= 3))
    return CommandStatus::invalid_botnet_action;
  if (recruit.root_suit)
    suit = action_suits[*recruit.root_suit];
  std::vector<NodeId> sites;
  for (const auto &node : state.map.nodes)
    if (can_place_at(actor, node.id) && state.map.matches(node.id, suit))
      sites.push_back(node.id);
  const auto reserve = available_processes(actor);
  if (reserve == 0 || sites.empty())
    return CommandStatus::invalid_botnet_action;
  if (!recruit.sites.empty()) {
    if (recruit.sites.size() != std::min(reserve, sites.size()))
      return CommandStatus::invalid_botnet_action;
    for (const auto node : recruit.sites) {
      const auto selected = std::ranges::find(sites, node);
      if (selected == sites.end())
        return CommandStatus::invalid_botnet_action;
      sites.erase(selected);
    }
    sites = recruit.sites;
  } else if (sites.size() > reserve) {
    return CommandStatus::invalid_botnet_action;
  }
  for (const auto node : sites)
    ++state.board[node_index(node)].processes[player];
  discard_card(*card);
  hand.erase(card);
  refill_deck();
  botnet.recruited = true;
  events.push_back({.kind = EventKind::botnet_recruited,
                    .actor = actor,
                    .card = recruit.payment,
                    .amount = sites.size(),
                    .payment_sites = std::move(sites)});
  return CommandStatus::accepted;
}

}  // namespace sudo_game
