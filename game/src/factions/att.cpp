#include "match/match.hpp"

#include <algorithm>
#include <numeric>

namespace sudo_game {
namespace {

std::size_t total(const SeatCounts &counts) {
  return std::accumulate(counts.begin(), counts.end(), std::size_t{});
}

}  // namespace

bool att_valid_prices(const AttPrices &prices) {
  return std::ranges::all_of(
      prices, [](auto price) { return price >= 1 && price <= 4; });
}

bool att_touches_backbone(const BoardMap &map, NodeId node) {
  return std::ranges::any_of(map.backbones(), [node](CampusLink segment) {
    return segment.first == node || segment.second == node;
  });
}

bool att_backbone_connects(const BoardMap &map, NodeId from, NodeId to) {
  std::vector<NodeId> pending{from};
  std::array<bool, campus_node_count> visited{};
  visited[node_index(from)] = true;
  for (std::size_t index = 0; index < pending.size(); ++index) {
    const auto here = pending[index];
    for (const auto &segment : map.backbones()) {
      const auto next = segment.first == here    ? segment.second
                        : segment.second == here ? segment.first
                                                 : NodeId::count;
      if (next == to)
        return true;
      if (next != NodeId::count && !visited[node_index(next)]) {
        visited[node_index(next)] = true;
        pending.push_back(next);
      }
    }
  }
  return false;
}

std::size_t MatchSession::Frame::att_reserved(Seat actor) const {
  if (!state.att)
    return 0;
  const auto &carrier = *state.att;
  const auto index = seat_index(actor);
  auto reserved = carrier.payments[index] + carrier.balance[index] +
                  carrier.committed[index];
  for (const auto &track : carrier.allocations)
    reserved += std::ranges::count(track, actor);
  return reserved;
}

void MatchSession::Frame::start_att_turn(Seat actor) {
  auto &carrier = *state.att;
  if (total(carrier.payments) == 0)
    carrier.payments[seat_index(actor)] =
        std::min<std::size_t>(2, available_processes(actor));
  if (std::ranges::find(carrier.exchanges, true) != carrier.exchanges.end()) {
    const auto amount = total(carrier.balance) / 2;
    if (amount) {
      SeatCounts points{};
      points[seat_index(actor)] = amount;
      events.push_back({.kind = EventKind::att_revenue,
                        .actor = actor,
                        .card = {},
                        .amount = amount});
      score(points);
    }
  }
  for (const auto owner : state.turn_order.participating()) {
    const auto index = seat_index(owner);
    carrier.balance[index] +=
        carrier.payments[index] + carrier.committed[index];
  }
  carrier.payments.fill(0);
  carrier.committed.fill(0);
  for (auto &track : carrier.allocations) {
    for (const auto owner : track)
      ++carrier.balance[seat_index(owner)];
    track.clear();
  }
}

void MatchSession::Frame::offer_att_services() {
  auto &carrier = *state.att;
  const auto provider = state.standard->seat_for(Faction::att).value();
  const auto buyer = state.active;
  carrier.purchases_left.reset();
  carrier.transit = false;
  carrier.lease = false;
  if (buyer == provider)
    return;
  const bool worm = state.faction_for(buyer) == Faction::worm;
  const auto funds =
      worm ? std::min(available_processes(provider),
                      static_cast<std::size_t>(std::ranges::count_if(
                          state.worm->view.modules,
                          [](const auto &part) {
                            return part.ready && !part.damaged;
                          })))
           : available_processes(buyer);
  if (funds < carrier.prices[1] &&
      (funds < carrier.prices[0] ||
       state.hands[seat_index(provider)].empty()) &&
      (worm || funds < carrier.prices[2]))
    return;
  carrier.purchases_left = 1;
  for (const auto &node : state.map.nodes)
    if (carrier.exchanges[node_index(node.id)] &&
        faction_present(buyer, node.id))
      ++*carrier.purchases_left;
}

CommandStatus
MatchSession::Frame::buy_att_service(Seat actor,
                                     const BuyAttService &purchase) {
  auto &carrier = *state.att;
  const auto provider = state.standard->seat_for(Faction::att).value();
  const auto service = static_cast<std::size_t>(purchase.service);
  if (service >= carrier.prices.size() ||
      purchase.card.has_value() != (purchase.service == AttService::data) ||
      (carrier.transit && purchase.service == AttService::transit) ||
      (carrier.lease && purchase.service == AttService::lease))
    return CommandStatus::invalid_att_action;

  const auto price = carrier.prices[service];
  const auto worm = state.faction_for(actor) == Faction::worm;
  auto &public_hand = state.hands[seat_index(provider)];
  const auto sold_card = purchase.card
                             ? std::ranges::find(public_hand, *purchase.card)
                             : public_hand.end();
  if (purchase.card && sold_card == public_hand.end())
    return CommandStatus::invalid_att_action;
  if (worm) {
    if (purchase.service == AttService::lease ||
        purchase.worm_modules.size() != price ||
        available_processes(provider) < price)
      return CommandStatus::invalid_att_action;
    auto &modules = state.worm->view.modules;
    for (const auto index : purchase.worm_modules) {
      if (index >= modules.size() || modules[index].damaged ||
          !modules[index].ready)
        return CommandStatus::invalid_att_action;
      modules[index].ready = false;
    }
  } else if (!purchase.worm_modules.empty() ||
             available_processes(actor) < price) {
    return CommandStatus::invalid_att_action;
  }

  carrier.payments[seat_index(worm ? provider : actor)] += price;
  if (sold_card != public_hand.end()) {
    state.hands[seat_index(actor)].push_back(*sold_card);
    public_hand.erase(sold_card);
  } else if (purchase.service == AttService::transit) {
    carrier.transit = true;
  } else {
    carrier.lease = true;
  }
  events.push_back({.kind = EventKind::att_service_bought,
                    .actor = actor,
                    .card = purchase.card,
                    .amount = service});
  if (--*carrier.purchases_left == 0) {
    carrier.purchases_left.reset();
    offer_init_effects();
  }
  return CommandStatus::accepted;
}

bool MatchSession::Frame::att_buyer_has_lease(Seat actor) const {
  return state.att && state.att->lease && actor == state.active && state.turn &&
         state.turn->phase != Phase::init;
}

std::optional<Seat> MatchSession::Frame::att_lessor(Seat actor,
                                                    Seat rival) const {
  if (!att_buyer_has_lease(actor))
    return std::nullopt;
  const auto carrier = state.standard->seat_for(Faction::att).value();
  return carrier == rival ? std::nullopt : std::optional{carrier};
}

std::size_t MatchSession::Frame::battle_processes(Seat participant, Seat rival,
                                                  NodeId node) const {
  const auto &processes = state.board[node_index(node)].processes;
  const auto carrier = att_lessor(participant, rival);
  return processes[seat_index(participant)] + swarm_at(participant, node) +
         (carrier ? processes[seat_index(*carrier)] : 0);
}

std::size_t MatchSession::Frame::leased_losses(Seat victim, Seat rival,
                                               NodeId node,
                                               std::size_t hits) const {
  const auto carrier = att_lessor(victim, rival);
  if (!carrier)
    return 0;
  const auto &processes = state.board[node_index(node)].processes;
  const auto own = processes[seat_index(victim)];
  return std::min(processes[seat_index(*carrier)],
                  std::max(hits / 2, hits - std::min(hits, own)));
}

void MatchSession::Frame::lose_att_exchange(NodeId node) {
  auto &carrier = *state.att;
  carrier.exchanges[node_index(node)] = false;
  auto remaining = (total(carrier.balance) + 1) / 2;
  const auto owner = state.standard->seat_for(Faction::att).value();
  auto source = owner;
  for (std::size_t index = 0; index < state.turn_order.count; ++index) {
    auto &credits = carrier.balance[seat_index(source)];
    const auto lost = std::min(credits, remaining);
    credits -= lost;
    remaining -= lost;
    source = state.turn_order.next(source);
  }
  events.push_back({.kind = EventKind::att_exchange_lost,
                    .actor = owner,
                    .card = {},
                    .battle_node = node});
}

CommandStatus MatchSession::Frame::att_action(Seat actor,
                                              const AttAction &command) {
  auto &carrier = *state.att;
  if (const auto *pricing = std::get_if<SetAttPrices>(&command)) {
    if (state.turn->phase != Phase::sync ||
        state.hands[seat_index(actor)].size() > 5 ||
        !att_valid_prices(pricing->prices))
      return CommandStatus::invalid_att_action;
    carrier.prices = pricing->prices;
    events.push_back(
        {.kind = EventKind::att_prices_updated, .actor = actor, .card = {}});
    return CommandStatus::accepted;
  }
  if (state.turn->phase != Phase::run)
    return CommandStatus::wrong_phase;
  if (const auto *commit = std::get_if<CommitAttCredit>(&command)) {
    const auto index = seat_index(commit->payment);
    if (index >= state.turn_order.count || !carrier.balance[index])
      return CommandStatus::invalid_att_action;
    const auto status = std::visit(
        [&](const auto &action) -> CommandStatus {
          using T = std::decay_t<decltype(action)>;
          if constexpr (std::is_same_v<T, MoveProcesses>) {
            return move(actor, action);
          } else if constexpr (std::is_same_v<T, StartBattle>) {
            return start_battle(actor, action.node);
          } else if constexpr (std::is_same_v<T, StartTargetedBattle>) {
            return start_battle(actor, action.node, action.defender);
          } else {
            if (state.deck.empty())
              return CommandStatus::empty_deck;
            draw(actor);
            return CommandStatus::accepted;
          }
        },
        commit->action);
    if (status == CommandStatus::accepted) {
      --carrier.balance[index];
      ++carrier.committed[index];
    }
    return status;
  }
  if (const auto *recruit = std::get_if<AttRecruit>(&command)) {
    const auto index = seat_index(recruit->payment);
    if (index >= state.turn_order.count || !carrier.balance[index] ||
        !att_touches_backbone(state.map, recruit->node) ||
        !can_place_at(actor, recruit->node))
      return CommandStatus::invalid_att_action;
    --carrier.balance[index];
    if (!available_processes(actor))
      return CommandStatus::invalid_att_action;
    ++state.board[node_index(recruit->node)].processes[seat_index(actor)];
    events.push_back({.kind = EventKind::att_recruited,
                      .actor = actor,
                      .card = {},
                      .battle_node = recruit->node});
    return CommandStatus::accepted;
  }
  if (const auto *exchange = std::get_if<OpenAttExchange>(&command)) {
    const auto index = node_index(exchange->node);
    if (index >= state.board.size() || carrier.exchanges[index] ||
        !can_place_at(actor, exchange->node))
      return CommandStatus::invalid_att_action;
    const auto controller = ruler_at(exchange->node);
    if (!controller || carrier.balance[seat_index(*controller)] < 2)
      return CommandStatus::invalid_att_action;
    const auto found = std::ranges::find(att_exchange_suits,
                                         state.map.node(exchange->node).suit);
    if (found == att_exchange_suits.end())
      return CommandStatus::invalid_att_action;
    auto &stock = carrier.exchanges_left[found - att_exchange_suits.begin()];
    if (!stock)
      return CommandStatus::invalid_att_action;
    carrier.balance[seat_index(*controller)] -= 2;
    if (!available_processes(actor))
      return CommandStatus::invalid_att_action;
    --stock;
    carrier.exchanges[index] = true;
    ++state.board[index].processes[seat_index(actor)];
    events.push_back({.kind = EventKind::att_exchange_opened,
                      .actor = actor,
                      .card = {},
                      .battle_node = exchange->node});
    SeatCounts points{};
    points[seat_index(actor)] = 2;
    score(points);
    return CommandStatus::accepted;
  }
  return compile_att(actor, std::get<AttCompile>(command));
}

CommandStatus MatchSession::Frame::compile_att(Seat actor,
                                               const AttCompile &command) {
  auto &hand = state.hands[seat_index(actor)];
  const auto found = std::ranges::find(hand, command.card);
  if (found == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto card = card_by_id(*found);
  std::array<std::string_view, 4> icons{};
  if (card.recipe)
    std::fill_n(icons.begin(), card.recipe->cost, card.recipe->cost_suit);
  else if (card.effect)
    icons = card.effect->icons;
  else
    return CommandStatus::invalid_module;
  const auto cost =
      std::ranges::count_if(icons, [](auto suit) { return !suit.empty(); });
  if (command.payments.size() != static_cast<std::size_t>(cost) ||
      (command.sell && command.choice))
    return CommandStatus::invalid_att_action;
  auto &carrier = *state.att;
  for (const auto &[owner, track] : command.payments) {
    const auto index = seat_index(owner);
    if (index >= state.turn_order.count || !carrier.balance[index] ||
        track >= carrier.allocations.size() ||
        carrier.allocations[track].size() >= 3 - carrier.exchanges_left[track])
      return CommandStatus::invalid_att_action;
    auto icon = std::ranges::find(icons, att_exchange_suits[track]);
    if (icon == icons.end())
      icon = std::ranges::find(icons, "Any");
    if (icon == icons.end())
      return CommandStatus::invalid_att_action;
    *icon = {};
    --carrier.balance[index];
    carrier.allocations[track].push_back(owner);
  }
  if (!command.sell)
    return compile(actor, {command.card, {}},
                   command.choice ? &*command.choice : nullptr, true);
  discard_card(command.card);
  hand.erase(found);
  refill_deck();
  if (available_processes(actor))
    ++carrier.payments[seat_index(actor)];
  events.push_back(
      {.kind = EventKind::att_sold, .actor = actor, .card = command.card});
  return CommandStatus::accepted;
}

}  // namespace sudo_game
