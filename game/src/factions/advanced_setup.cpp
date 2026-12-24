#include "advanced_setup.hpp"

#include "match/random.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

bool militant(Faction faction) {
  return faction == Faction::microsoft || faction == Faction::ibm;
}

}  // namespace

std::optional<AdvancedDraft>
AdvancedDraft::deal(const SeatOrder &order, std::span<const Faction> eligible,
                    std::mt19937 &random) {
  if (order.count < 2 || order.count > max_seats)
    return std::nullopt;
  SeatArray<bool> participating{};
  for (const auto seat : order.participating()) {
    const auto index = seat_index(seat);
    if (index >= order.count || participating[index])
      return std::nullopt;
    participating[index] = true;
  }

  std::array<bool, 5> included{};
  std::vector<Faction> militants;
  std::vector<Faction> remaining;
  for (const auto faction : eligible) {
    const auto index = static_cast<std::size_t>(faction);
    if (index >= included.size() || included[index])
      return std::nullopt;
    included[index] = true;
    if (militant(faction))
      militants.push_back(faction);
    else if (order.count != 2)
      remaining.push_back(faction);
  }
  if (militants.empty() ||
      militants.size() + remaining.size() < order.count + 1)
    return std::nullopt;

  AdvancedDraft draft;
  draft.order_ = order;
  shuffle(militants, random);
  draft.pool_.push_back({militants.front(), {}});
  remaining.insert(remaining.end(), militants.begin() + 1, militants.end());
  shuffle(remaining, random);
  for (const auto faction : std::span{remaining}.first(order.count)) {
    DraftCard card{faction, {}};
    if (faction == Faction::worm) {
      constexpr std::array profiles{WormProfile::thief, WormProfile::recycler,
                                    WormProfile::ranger};
      card.worm_profile = profiles[bounded_draw(random, profiles.size())];
    }
    draft.pool_.push_back(card);
  }
  draft.pool_.back().locked = !militant(draft.pool_.back().faction);
  return draft;
}

std::optional<Seat> AdvancedDraft::next_seat() const {
  if (placed_ == order_.count)
    return std::nullopt;
  return order_.seats[order_.count - 1 - placed_];
}

bool AdvancedDraft::pick(Seat seat, Faction faction) {
  if (next_seat() != seat || pending_)
    return false;
  const auto found = std::ranges::find(pool_, faction, &DraftCard::faction);
  if (found == pool_.end() || found->locked)
    return false;
  pending_ = *found;
  pool_.erase(found);
  assignments_[seat_index(seat)] = faction;
  return true;
}

bool AdvancedDraft::finish_placement(Seat seat) {
  if (next_seat() != seat || !pending_)
    return false;
  if (militant(pending_->faction)) {
    for (auto &card : pool_)
      card.locked = false;
  }
  pending_.reset();
  ++placed_;
  return true;
}

std::vector<NodeId> preferred_homelands(const BoardMap &map,
                                        std::span<const NodeId> candidates,
                                        std::span<const NodeId> enemy_homes,
                                        std::size_t intervening) {
  // Expand outward along open links to determine the distance required by
  // A.8.3.
  std::array<std::size_t, campus_node_count> distance;
  distance.fill(campus_node_count);
  std::vector<NodeId> frontier;
  for (const auto home : enemy_homes) {
    distance[node_index(home)] = 0;
    frontier.push_back(home);
  }
  for (std::size_t index = 0; index < frontier.size(); ++index) {
    const auto from = frontier[index];
    for (const auto &node : map.nodes) {
      auto &steps = distance[node_index(node.id)];
      if (steps == campus_node_count && map.link_is_open(from, node.id)) {
        steps = distance[node_index(from)] + 1;
        frontier.push_back(node.id);
      }
    }
  }

  for (const auto minimum : {intervening + 1, std::size_t{2}, std::size_t{1}}) {
    std::vector<NodeId> preferred;
    for (const auto node : candidates) {
      if (distance[node_index(node)] >= minimum)
        preferred.push_back(node);
    }
    if (!preferred.empty())
      return preferred;
  }
  return {};
}

}  // namespace sudo_game
