#include "advanced_setup.hpp"

#include "match/random.hpp"

#include <algorithm>

namespace sudo_game {
std::optional<AdvancedDraft>
AdvancedDraft::deal(const SeatOrder &order, std::span<const Faction> eligible,
                    std::mt19937 &random, WormPack pack) {
  if (order.count < 2 || order.count > max_seats)
    return std::nullopt;
  SeatArray<bool> participating{};
  for (const auto seat : order.participating()) {
    const auto index = seat_index(seat);
    if (index >= order.count || participating[index])
      return std::nullopt;
    participating[index] = true;
  }

  std::array<bool, static_cast<std::size_t>(Faction::count)> included{};
  std::vector<Faction> militants;
  std::vector<Faction> remaining;
  for (const auto faction : eligible) {
    const auto index = static_cast<std::size_t>(faction);
    if (index >= included.size() || included[index])
      return std::nullopt;
    included[index] = true;
    if (militant_faction(faction))
      militants.push_back(faction);
    else if (order.count != 2)
      remaining.push_back(faction);
  }
  const auto worms = included[static_cast<std::size_t>(Faction::worm)];
  const auto second_worm =
      included[static_cast<std::size_t>(Faction::worm_two)];
  const auto bears = included[static_cast<std::size_t>(Faction::bears)];
  if ((second_worm && !worms) ||
      (!worm_pack_allows_two(pack) && (second_worm || (bears && worms))))
    return std::nullopt;
  if (militants.empty() ||
      militants.size() + remaining.size() < order.count + 1)
    return std::nullopt;

  AdvancedDraft draft;
  draft.order_ = order;
  shuffle(militants, random);
  draft.pool_.push_back({militants.front(), {}});
  remaining.insert(remaining.end(), militants.begin() + 1, militants.end());
  shuffle(remaining, random);
  auto profiles = worm_profiles(pack);
  for (const auto faction : std::span{remaining}.first(order.count)) {
    DraftCard card{faction, {}};
    if (worm_faction(faction)) {
      const auto index = bounded_draw(random, profiles.size());
      card.worm_profile = profiles[index];
      profiles.erase(profiles.begin() + index);
    }
    if (faction == Faction::bears) {
      std::array<CellProfile, cell_profiles.size()> options{};
      for (std::size_t index = 0; index < options.size(); ++index)
        options[index] = static_cast<CellProfile>(index);
      shuffle(options, random);
      card.cells.assign(options.begin(), options.begin() + 4);
    }
    draft.pool_.push_back(card);
  }
  draft.pool_.back().locked = !militant_faction(draft.pool_.back().faction);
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
  if (militant_faction(pending_->faction)) {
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

bool StandardSetup::apply_advanced(Seat actor, const SetupCommand &command,
                                   CampusBoard &board, const BoardMap &map,
                                   const SeatOrder &order, bool legacy_aws) {
  if (waiting != actor)
    return false;
  const auto faction = faction_for(actor);
  const auto seat = seat_index(actor);
  const auto usable = [&](NodeId id) {
    if (node_index(id) >= board.size() ||
        std::ranges::find(homelands, id) != homelands.end())
      return false;
    const auto &slots = board[node_index(id)].slots;
    return std::ranges::any_of(
        std::span(slots).first(map.node(id).expansion_slots),
        [](const auto &slot) {
          return std::holds_alternative<std::monostate>(slot);
        });
  };
  const auto can_avoid_enemy = [&](NodeId id) {
    return std::ranges::none_of(
        homelands, [&](NodeId enemy) { return map.link_is_open(id, enemy); });
  };
  std::vector<NodeId> candidates;
  for (const auto &node : map.nodes) {
    if (usable(node.id))
      candidates.push_back(node.id);
  }

  if (const auto *choice = std::get_if<MicrosoftSetup>(&command)) {
    if (faction != Faction::microsoft || microsoft ||
        std::ranges::find(choice->services, choice->headquarters) ==
            choice->services.end())
      return false;
    const auto connected = [&](const std::array<NodeId, 3> &homes) {
      const auto [a, b, c] = homes;
      if (a == b || a == c || b == c || !std::ranges::all_of(homes, usable))
        return false;
      const auto links = map.link_is_open(a, b) + map.link_is_open(a, c) +
                         map.link_is_open(b, c);
      return links >= 2;
    };
    if (!connected(choice->services))
      return false;
    if (std::ranges::any_of(choice->services, can_avoid_enemy) &&
        !can_avoid_enemy(choice->headquarters))
      return false;
    for (std::size_t index = 0; index < microsoft_services.size(); ++index) {
      place_service(board, choice->services[index],
                    {actor, microsoft_services[index]}, map);
      service_tracks[static_cast<std::size_t>(microsoft_services[index])] = 5;
    }
    for (const auto &node : map.nodes)
      ++board[node_index(node.id)].processes[seat];
    for (const auto home : choice->services)
      ++board[node_index(home)].processes[seat];
    microsoft = *choice;
    homelands.insert(homelands.end(), choice->services.begin(),
                     choice->services.end());
    return true;
  }
  if (const auto *choice = std::get_if<IbmSetup>(&command)) {
    if (faction != Faction::ibm || ibm ||
        static_cast<std::size_t>(choice->system_operator) >
            static_cast<std::size_t>(IbmOperator::salvage))
      return false;
    std::erase_if(candidates, [&](NodeId node) { return !map.edge(node); });
    const auto allowed = preferred_homelands(map, candidates, homelands, 2);
    if (std::ranges::find(allowed, choice->home) == allowed.end())
      return false;
    place_service(board, choice->home, {actor, ServiceType::mainframe}, map);
    board[node_index(choice->home)].processes[seat] = 6;
    ibm = *choice;
    set_operator(choice->system_operator);
    service_tracks[static_cast<std::size_t>(ServiceType::mainframe)] = 6;
    homelands.push_back(choice->home);
    return true;
  }
  if (const auto *choice = std::get_if<VirusSetup>(&command)) {
    if (faction != Faction::virus || virus ||
        static_cast<std::size_t>(choice->target) >
            static_cast<std::size_t>(VirusSuit::network))
      return false;
    const auto neighbors = [&](NodeId home) {
      std::vector<NodeId> result;
      for (const auto &node : map.nodes) {
        if (map.link_is_open(home, node.id) &&
            (!microsoft || node.id != microsoft->headquarters))
          result.push_back(node.id);
      }
      return result;
    };
    std::erase_if(candidates,
                  [&](NodeId node) { return neighbors(node).empty(); });
    const auto allowed = preferred_homelands(map, candidates, homelands, 1);
    if (std::ranges::find(allowed, choice->home) == allowed.end())
      return false;
    const auto adjoining = neighbors(choice->home);
    place_service(board, choice->home, {actor, ServiceType::infected_host},
                  map);
    board[node_index(choice->home)].processes[seat] = 4;
    for (std::size_t process = 0; process < 3; ++process)
      ++board[node_index(adjoining[process % adjoining.size()])]
            .processes[seat];
    virus = *choice;
    homelands.push_back(choice->home);
    return true;
  }
  if (const auto *choice = std::get_if<BearsSetup>(&command))
    return place_bears(actor, *choice, map);
  if (const auto *choice = std::get_if<CrowdStrikeSetup>(&command)) {
    if (faction != Faction::crowdstrike || crowdstrike ||
        choice->home == choice->post ||
        node_index(choice->home) >= map.nodes.size() ||
        node_index(choice->post) >= map.nodes.size() ||
        std::ranges::find(homelands, choice->home) != homelands.end() ||
        (microsoft && microsoft->headquarters == choice->post))
      return false;
    board[node_index(choice->home)].processes[seat] = 4;
    board[node_index(choice->post)].processes[seat] = 2;
    homelands.push_back(choice->home);
    crowdstrike = *choice;
    return true;
  }
  if (const auto *choice = std::get_if<SpaceXSetup>(&command)) {
    if (faction != Faction::spacex || spacex_home)
      return false;
    candidates.clear();
    for (const auto &node : map.nodes)
      if (std::ranges::find(homelands, node.id) == homelands.end() &&
          map.touches_backbone(node.id))
        candidates.push_back(node.id);
    if (candidates.empty())
      for (const auto &node : map.nodes)
        if (std::ranges::find(homelands, node.id) == homelands.end() &&
            std::ranges::any_of(map.nodes, [&](const auto &backbone) {
              return map.touches_backbone(backbone.id) &&
                     map.link_is_open(node.id, backbone.id);
            }))
          candidates.push_back(node.id);
    if (std::ranges::find(candidates, choice->home) == candidates.end())
      return false;
    board[node_index(choice->home)].processes[seat] = 5;
    spacex_home = choice->home;
    homelands.push_back(choice->home);
    return true;
  }
  if (const auto *choice = std::get_if<ScaleSetup>(&command)) {
    if (faction != Faction::scale || scale)
      return false;
    const auto available = [&](NodeId node) {
      return map.edge(node) &&
             std::ranges::find(homelands, node) == homelands.end();
    };
    candidates.clear();
    for (const auto &node : map.nodes)
      if (available(node.id) &&
          std::ranges::any_of(map.nodes, [&](const auto &other) {
            return available(other.id) && map.link_is_open(node.id, other.id);
          }))
        candidates.push_back(node.id);
    const auto allowed = preferred_homelands(map, candidates, homelands, 2);
    if (std::ranges::find(allowed, choice->home) == allowed.end())
      return false;
    candidates.clear();
    for (const auto &node : map.nodes)
      if (available(node.id) && map.link_is_open(choice->home, node.id))
        candidates.push_back(node.id);
    const auto second = preferred_homelands(map, candidates, homelands, 2);
    if (std::ranges::find(second, choice->site) == second.end())
      return false;
    board[node_index(choice->home)].processes[seat] = 4;
    board[node_index(choice->site)].processes[seat] = 4;
    homelands.insert(homelands.end(), {choice->home, choice->site});
    scale = *choice;
    return true;
  }
  if (const auto *choice = std::get_if<SwarmSetup>(&command)) {
    if (faction != Faction::swarm || swarm_home)
      return false;
    candidates.clear();
    for (const auto &node : map.nodes) {
      if (map.edge(node.id) &&
          std::ranges::find(homelands, node.id) == homelands.end() &&
          std::ranges::any_of(std::span(board[node_index(node.id)].slots)
                                  .first(node.expansion_slots),
                              [](const auto &slot) {
                                return std::holds_alternative<std::monostate>(
                                    slot);
                              }))
        candidates.push_back(node.id);
    }
    const auto allowed = preferred_homelands(map, candidates, homelands, 2);
    if (std::ranges::find(allowed, choice->home) == allowed.end() ||
        !place_service(board, choice->home, {actor, ServiceType::gpu_cluster},
                       map))
      return false;
    board[node_index(choice->home)].processes[seat] = 4;
    swarm_home = choice->home;
    homelands.push_back(choice->home);
    return true;
  }
  if (const auto *choice = std::get_if<BotnetSetup>(&command))
    return place_botnet(actor, *choice, board, map, true);
  if (const auto *choice = std::get_if<AttSetup>(&command))
    return place_att(actor, *choice, board, map);
  const auto *distribution = std::get_if<AwsDraftSetup>(&command);
  const auto *aws =
      distribution ? &distribution->placement : std::get_if<AwsSetup>(&command);
  if (aws) {
    if (faction != Faction::aws || aws_home)
      return false;
    const auto neighbors = [&](NodeId home) {
      std::vector<NodeId> result;
      for (const auto &node : map.nodes) {
        if (map.link_is_open(home, node.id) &&
            (!microsoft || node.id != microsoft->headquarters))
          result.push_back(node.id);
      }
      return result;
    };
    candidates.clear();
    for (const auto &node : map.nodes) {
      if (std::ranges::find(homelands, node.id) == homelands.end() &&
          !neighbors(node.id).empty())
        candidates.push_back(node.id);
    }
    const auto allowed = preferred_homelands(map, candidates, homelands, 1);
    if (std::ranges::find(allowed, aws->home) == allowed.end())
      return false;
    const auto adjacent = neighbors(aws->home);
    constexpr std::size_t extra_processes = 5;
    const auto remainder = extra_processes % adjacent.size();
    std::vector<NodeId> extras;
    if (distribution) {
      extras = distribution->extras;
      if (extras.size() != remainder)
        return false;
      std::ranges::sort(extras);
      if (std::ranges::adjacent_find(extras) != extras.end() ||
          std::ranges::any_of(extras, [&](NodeId node) {
            return std::ranges::find(adjacent, node) == adjacent.end();
          }))
        return false;
    } else if (legacy_aws) {
      extras.assign(adjacent.begin(), adjacent.begin() + remainder);
    } else if (remainder) {
      return false;
    }
    board[node_index(aws->home)].processes[seat] = 2;
    for (const auto node : adjacent)
      board[node_index(node)].processes[seat] +=
          extra_processes / adjacent.size();
    for (const auto node : extras)
      ++board[node_index(node)].processes[seat];
    aws_home = aws->home;
    homelands.push_back(aws->home);
    return true;
  }
  return apply(actor, command, board, map, order, false);
}

}  // namespace sudo_game
