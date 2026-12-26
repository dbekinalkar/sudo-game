#include "campus.hpp"

#include "match/random.hpp"

#include <algorithm>
#include <stdexcept>

namespace sudo_game {
namespace {

// Printed nodes and ordinary links from the Campus tables in
// design/game/MAPS.md.
constexpr std::array<CampusNode, campus_node_count> campus_printed_nodes{{
    {NodeId::a1, "A1", "Compute", 1},
    {NodeId::a2, "A2", "Storage", 2},
    {NodeId::a3, "A3", "Network", 1},
    {NodeId::b1, "B1", "Network", 2},
    {NodeId::b2, "B2", "Network", 2, true},
    {NodeId::b3, "B3", "Compute", 2, true},
    {NodeId::b4, "B4", "Compute", 2},
    {NodeId::c1, "C1", "Storage", 3, true},
    {NodeId::c2, "C2", "Storage", 2},
    {NodeId::d1, "D1", "Storage", 2},
    {NodeId::d2, "D2", "Compute", 2, true},
    {NodeId::d3, "D3", "Network", 1},
}};

constexpr std::array<CampusLink, 18> campus_ordinary_links{{
    {NodeId::a1, NodeId::a2},
    {NodeId::a1, NodeId::b1},
    {NodeId::a1, NodeId::b2},
    {NodeId::a2, NodeId::a3},
    {NodeId::a2, NodeId::b3},
    {NodeId::a3, NodeId::b3},
    {NodeId::a3, NodeId::b4},
    {NodeId::b1, NodeId::d1},
    {NodeId::b2, NodeId::b3},
    {NodeId::b2, NodeId::d1},
    {NodeId::b3, NodeId::c1},
    {NodeId::b3, NodeId::c2},
    {NodeId::b4, NodeId::c2},
    {NodeId::c1, NodeId::d2},
    {NodeId::c1, NodeId::d3},
    {NodeId::c2, NodeId::d3},
    {NodeId::d1, NodeId::d2},
    {NodeId::d2, NodeId::d3},
}};

constexpr std::array<std::string_view, 10> region_names{
    "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10"};
constexpr std::array<std::string_view, 15> node_numbers{
    "1", "2",  "3",  "4",  "5",  "6",  "7", "8",
    "9", "10", "11", "12", "13", "14", "15"};
using N = NodeId;

constexpr NodeId numbered(int node) {
  return static_cast<NodeId>(node - 1);
}

constexpr std::array backbone_slots{1, 1, 2, 2, 2, 2, 1, 2, 2, 1, 3, 3};
constexpr std::array backbone_hosts{8, 9, 11, 12};
constexpr std::array backbone_ordinary_links{
    CampusLink{numbered(1), numbered(5)},
    CampusLink{numbered(1), numbered(10)},
    CampusLink{numbered(1), numbered(11)},
    CampusLink{numbered(2), numbered(6)},
    CampusLink{numbered(2), numbered(7)},
    CampusLink{numbered(2), numbered(12)},
    CampusLink{numbered(3), numbered(7)},
    CampusLink{numbered(3), numbered(8)},
    CampusLink{numbered(3), numbered(12)},
    CampusLink{numbered(4), numbered(9)},
    CampusLink{numbered(4), numbered(10)},
    CampusLink{numbered(4), numbered(11)},
    CampusLink{numbered(5), numbered(6)},
    CampusLink{numbered(8), numbered(9)},
    CampusLink{numbered(8), numbered(12)},
    CampusLink{numbered(9), numbered(11)}};

constexpr std::array campus_backbones{
    CampusLink{N::b1, N::b2}, CampusLink{N::b2, N::c1},
    CampusLink{N::c1, N::c2}, CampusLink{N::a3, N::c2}};
constexpr std::array backbone_backbones{CampusLink{numbered(10), numbered(11)},
                                        CampusLink{numbered(11), numbered(12)},
                                        CampusLink{numbered(7), numbered(12)}};
constexpr std::array switchboard_backbones{
    CampusLink{numbered(1), numbered(10)},
    CampusLink{numbered(1), numbered(11)},
    CampusLink{numbered(1), numbered(12)},
    CampusLink{numbered(10), numbered(11)},
    CampusLink{numbered(10), numbered(12)},
    CampusLink{numbered(11), numbered(12)}};
constexpr std::array firewall_backbones{CampusLink{numbered(2), numbered(10)},
                                        CampusLink{numbered(4), numbered(10)}};
constexpr std::array partition_backbones{
    CampusLink{numbered(2), numbered(11)},
    CampusLink{numbered(8), numbered(11)},
    CampusLink{numbered(10), numbered(11)}};

using Boundary = std::array<NodeId, 6>;
constexpr std::array campus_boundaries{
    Boundary{N::a1, N::b1, N::d1, N::b2, N::count, N::count},
    Boundary{N::a1, N::b2, N::b3, N::a2, N::count, N::count},
    Boundary{N::a2, N::b3, N::a3, N::count, N::count, N::count},
    Boundary{N::a3, N::b3, N::c2, N::b4, N::count, N::count},
    Boundary{N::b2, N::d1, N::d2, N::c1, N::b3, N::count},
    Boundary{N::b3, N::c1, N::d3, N::c2, N::count, N::count},
    Boundary{N::c1, N::d2, N::d3, N::count, N::count, N::count}};
constexpr std::array backbone_boundaries{
    Boundary{numbered(1), numbered(10), numbered(11), N::count, N::count,
             N::count},
    Boundary{numbered(10), numbered(4), numbered(11), N::count, N::count,
             N::count},
    Boundary{numbered(4), numbered(9), numbered(11), N::count, N::count,
             N::count},
    Boundary{numbered(11), numbered(9), numbered(8), numbered(12), N::count,
             N::count},
    Boundary{numbered(12), numbered(8), numbered(3), N::count, N::count,
             N::count},
    Boundary{numbered(12), numbered(3), numbered(7), N::count, N::count,
             N::count},
    Boundary{numbered(12), numbered(7), numbered(2), N::count, N::count,
             N::count},
    Boundary{numbered(1), numbered(11), numbered(12), numbered(2), numbered(6),
             numbered(5)}};

constexpr auto partition_crossing = static_cast<NodeId>(campus_node_count + 1);

constexpr std::array switchboard_slots{2, 1, 1, 1, 3, 2, 1, 1, 1, 3, 3, 3};
constexpr std::array switchboard_hosts{5, 10, 11, 12};
constexpr std::array switchboard_ordinary_links{
    CampusLink{numbered(1), numbered(5)},
    CampusLink{numbered(1), numbered(9)},
    CampusLink{numbered(2), numbered(7)},
    CampusLink{numbered(2), numbered(8)},
    CampusLink{numbered(2), numbered(10)},
    CampusLink{numbered(3), numbered(8)},
    CampusLink{numbered(3), numbered(9)},
    CampusLink{numbered(3), numbered(12)},
    CampusLink{numbered(4), numbered(5)},
    CampusLink{numbered(4), numbered(6)},
    CampusLink{numbered(5), numbered(11)},
    CampusLink{numbered(6), numbered(7)},
    CampusLink{numbered(6), numbered(11)},
    CampusLink{numbered(7), numbered(10)},
    CampusLink{numbered(7), numbered(11)},
    CampusLink{numbered(8), numbered(10)},
    CampusLink{numbered(9), numbered(12)},
};
constexpr std::array switchboard_boundaries{
    Boundary{numbered(5), numbered(1), numbered(11), N::count, N::count,
             N::count},
    Boundary{numbered(1), numbered(9), numbered(12), N::count, N::count,
             N::count},
    Boundary{numbered(2), numbered(7), numbered(10), N::count, N::count,
             N::count},
    Boundary{numbered(8), numbered(2), numbered(10), N::count, N::count,
             N::count},
    Boundary{numbered(3), numbered(8), numbered(10), numbered(12), N::count,
             N::count},
    Boundary{numbered(9), numbered(3), numbered(12), N::count, N::count,
             N::count},
    Boundary{numbered(4), numbered(5), numbered(11), numbered(6), N::count,
             N::count},
    Boundary{numbered(7), numbered(6), numbered(11), N::count, N::count,
             N::count},
    Boundary{numbered(10), numbered(7), numbered(11), N::count, N::count,
             N::count},
};

constexpr std::array firewall_slots{2, 2, 2, 2, 1, 1, 1, 1, 3, 2, 3, 3};
constexpr std::array firewall_hosts{9, 10, 11, 12};
constexpr std::array firewall_ordinary_links{
    CampusLink{numbered(1), numbered(8)},
    CampusLink{numbered(1), numbered(9)},
    CampusLink{numbered(2), numbered(6)},
    CampusLink{numbered(2), numbered(11)},
    CampusLink{numbered(3), numbered(6)},
    CampusLink{numbered(3), numbered(11)},
    CampusLink{numbered(4), numbered(8)},
    CampusLink{numbered(4), numbered(12)},
    CampusLink{numbered(5), numbered(10)},
    CampusLink{numbered(5), numbered(11)},
    CampusLink{numbered(7), numbered(12)},
    CampusLink{numbered(9), numbered(10)},
    CampusLink{numbered(9), numbered(12)},
    CampusLink{numbered(10), numbered(11)},
    CampusLink{numbered(10), numbered(12)},
    CampusLink{numbered(2), numbered(5), true},
    CampusLink{numbered(3), numbered(7), true},
    CampusLink{numbered(5), numbered(9), true},
    CampusLink{numbered(6), numbered(11), true},
    CampusLink{numbered(8), numbered(9), true},
    CampusLink{numbered(11), numbered(12), true},
};
constexpr std::array firewall_boundaries{
    Boundary{numbered(8), numbered(1), numbered(9), N::count, N::count,
             N::count},
    Boundary{numbered(2), numbered(6), numbered(11), N::count, N::count,
             N::count},
    Boundary{numbered(2), numbered(11), numbered(5), N::count, N::count,
             N::count},
    Boundary{numbered(6), numbered(3), numbered(11), N::count, N::count,
             N::count},
    Boundary{numbered(11), numbered(3), numbered(7), numbered(12), N::count,
             N::count},
    Boundary{numbered(4), numbered(8), numbered(9), numbered(12), N::count,
             N::count},
    Boundary{numbered(5), numbered(10), numbered(9), N::count, N::count,
             N::count},
    Boundary{numbered(10), numbered(5), numbered(11), N::count, N::count,
             N::count},
    Boundary{numbered(9), numbered(10), numbered(12), N::count, N::count,
             N::count},
    Boundary{numbered(10), numbered(11), numbered(12), N::count, N::count,
             N::count},
};

constexpr std::array partition_slots{1, 2, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3};
constexpr std::array partition_hosts{6, 9, 11, 12};
constexpr std::array partition_ordinary_links{
    CampusLink{numbered(1), numbered(5)},
    CampusLink{numbered(1), numbered(10)},
    CampusLink{numbered(1), numbered(11)},
    CampusLink{numbered(2), numbered(5)},
    CampusLink{numbered(2), numbered(6)},
    CampusLink{numbered(3), numbered(7)},
    CampusLink{numbered(3), numbered(8)},
    CampusLink{numbered(3), numbered(12)},
    CampusLink{numbered(4), numbered(8)},
    CampusLink{numbered(4), numbered(9)},
    CampusLink{numbered(5), numbered(6)},
    CampusLink{numbered(5), numbered(11)},
    CampusLink{numbered(6), numbered(7)},
    CampusLink{numbered(8), numbered(9)},
    CampusLink{numbered(8), numbered(12)},
    CampusLink{numbered(9), numbered(10)},
    CampusLink{numbered(11), numbered(12)},
    CampusLink{numbered(6), numbered(10)},
    CampusLink{numbered(7), numbered(9)},
};
constexpr std::array partition_boundaries{
    Boundary{numbered(1), numbered(5), numbered(11), N::count, N::count,
             N::count},
    Boundary{numbered(10), numbered(1), numbered(11), partition_crossing,
             N::count, N::count},
    Boundary{numbered(5), numbered(2), numbered(6), N::count, N::count,
             N::count},
    Boundary{numbered(7), numbered(3), numbered(12), partition_crossing,
             numbered(6), N::count},
    Boundary{numbered(3), numbered(8), numbered(12), N::count, N::count,
             N::count},
    Boundary{numbered(8), numbered(4), numbered(9), N::count, N::count,
             N::count},
    Boundary{numbered(5), numbered(6), partition_crossing, numbered(11),
             N::count, N::count},
    Boundary{numbered(8), numbered(9), numbered(10), partition_crossing,
             numbered(12), N::count},
};
std::span<const Boundary> boundaries(MapKind kind) {
  switch (kind) {
  case MapKind::backbone:
    return backbone_boundaries;
  case MapKind::switchboard:
    return switchboard_boundaries;
  case MapKind::firewall:
    return firewall_boundaries;
  case MapKind::partition:
    return partition_boundaries;
  case MapKind::campus:
    return campus_boundaries;
  case MapKind::outage:
    return {};
  }
  return {};
}

std::span<const NodeId> boundary(std::span<const Boundary> regions,
                                 RegionId region) {
  const auto index = static_cast<std::size_t>(region);
  if (index >= regions.size())
    return {};
  const auto &nodes = regions[index];
  return {nodes.begin(), std::ranges::find(nodes, NodeId::count)};
}

bool same_link(CampusLink link, NodeId from, NodeId to) {
  return (link.first == from && link.second == to) ||
         (link.first == to && link.second == from);
}

}  // namespace

BoardMap::BoardMap() : nodes(campus_printed_nodes) {
}

BoardMap::BoardMap(MapKind selected, std::mt19937 &random, OutageLayout outage)
    : BoardMap() {
  kind = selected;
  if (kind == MapKind::campus)
    return;
  std::array<std::string_view, campus_node_count> suits{
      "Compute", "Compute", "Compute", "Compute", "Storage", "Storage",
      "Storage", "Storage", "Network", "Network", "Network", "Network"};
  shuffle(suits, random);
  if (kind == MapKind::outage) {
    setup_outage(outage, suits);
    return;
  }
  std::span<const int> slots = backbone_slots;
  std::span<const int> hosts = backbone_hosts;
  if (kind == MapKind::switchboard) {
    slots = switchboard_slots;
    hosts = switchboard_hosts;
    shuttle = numbered(1);
  } else if (kind == MapKind::firewall) {
    slots = firewall_slots;
    hosts = firewall_hosts;
    relay = numbered(10);
  } else if (kind == MapKind::partition) {
    slots = partition_slots;
    hosts = partition_hosts;
  }
  for (std::size_t index = 0; index < nodes.size(); ++index) {
    const auto number = static_cast<int>(index + 1);
    nodes[index] = {numbered(number), node_numbers[index], suits[index],
                    static_cast<std::size_t>(slots[index]),
                    std::ranges::find(hosts, number) != hosts.end()};
  }
}

bool OutageLayout::valid() const {
  return (brown == 10 || brown == 11) && (dark_green == 6 || dark_green == 8) &&
         (light_green == 12 || light_green == 13);
}

void BoardMap::setup_outage(
    OutageLayout outage,
    const std::array<std::string_view, campus_node_count> &suits) {
  if (!outage.valid())
    throw std::invalid_argument(
        "Choose an eligible site for each Outage overlay.");
  constexpr std::array<std::size_t, 15> slots{1, 2, 1, 2, 1, 2, 1, 2,
                                              2, 1, 1, 2, 2, 3, 3};
  constexpr std::array<std::array<int, 2>, 21> links{{
      {1, 5},  {1, 10},  {1, 11},  {2, 6},   {2, 7},   {2, 12},  {3, 7},
      {3, 8},  {3, 13},  {4, 9},   {4, 10},  {5, 6},   {5, 15},  {8, 9},
      {9, 14}, {10, 14}, {11, 14}, {11, 15}, {12, 13}, {12, 15}, {13, 14},
  }};
  constexpr std::array<std::array<int, 6>, 7> regions{{
      {1, 5, 15, 11},
      {10, 1, 11, 14},
      {6, 2, 12, 15, 5},
      {2, 7, 3, 13, 12},
      {3, 8, 9, 14, 13},
      {9, 4, 10, 14},
      {14, 11, 15, 12, 13},
  }};
  const auto covered = [&](int n) {
    return n == outage.brown || n == outage.dark_green ||
           n == outage.light_green;
  };
  const auto hosts = std::array{14, 15, outage.dark_green == 6 ? 8 : 6,
                                outage.light_green == 12 ? 13 : 12};
  std::array<NodeId, 16> internal{};
  std::array<int, campus_node_count> number_by_node{};
  std::size_t index = 0;
  for (int number = 1; number <= 15; ++number) {
    if (covered(number)) {
      internal[number] = static_cast<NodeId>(campus_node_count + number);
      continue;
    }
    const auto id = static_cast<NodeId>(index);
    internal[number] = id;
    number_by_node[index] = number;
    nodes[index] = {id, node_numbers[number - 1], suits[index],
                    slots[number - 1],
                    std::ranges::find(hosts, number) != hosts.end()};
    ++index;
  }
  for (std::size_t face = 0; face < regions.size(); ++face) {
    for (std::size_t i = 0; i < regions[face].size(); ++i) {
      const auto n = regions[face][i];
      outage_regions[face][i] = n == 0 ? NodeId::count : internal[n];
    }
  }
  constexpr std::array<std::array<int, 2>, 4> backbones{
      {{4, 14}, {6, 15}, {8, 14}, {14, 15}}};
  for (const auto &[left, right] : backbones) {
    if (!covered(left) && !covered(right))
      outage_backbones.push_back({internal[left], internal[right]});
  }
  for (const auto &node : nodes) {
    const auto origin = number_by_node[node_index(node.id)];
    std::array<bool, 16> visited{};
    std::vector<int> frontier{origin};
    visited[origin] = true;
    for (std::size_t step = 0; step < frontier.size(); ++step) {
      const auto current = frontier[step];
      for (const auto &[left, right] : links) {
        if ((outage.brown == 10 && left == 10 && right == 14) ||
            (outage.brown == 11 && left == 11 && right == 15))
          continue;
        const auto other = left == current    ? right
                           : right == current ? left
                                              : 0;
        if (other == 0 || visited[other])
          continue;
        visited[other] = true;
        if (covered(other))
          frontier.push_back(other);
        else if (other > origin)
          outage_links.push_back({node.id, internal[other]});
      }
    }
  }
}

const CampusNode &BoardMap::node(NodeId id) const {
  return nodes.at(node_index(id));
}

std::optional<NodeId> BoardMap::find_node(std::string_view name) const {
  const auto found = std::ranges::find(nodes, name, &CampusNode::name);
  return found == nodes.end() ? std::nullopt : std::optional{found->id};
}

std::optional<NodeId> BoardMap::opposite_corner(NodeId id) const {
  constexpr std::array campus{N::a1, N::a3, N::d3, N::d1};
  constexpr std::array other{numbered(1), numbered(2), numbered(3),
                             numbered(4)};
  constexpr std::array switchboard{numbered(1), numbered(3), numbered(2),
                                   numbered(4)};
  const auto &corners = kind == MapKind::campus        ? campus
                        : kind == MapKind::switchboard ? switchboard
                                                       : other;
  const auto found = std::ranges::find(corners, id);
  if (found == corners.end())
    return std::nullopt;
  return corners[(found - corners.begin() + 2) % corners.size()];
}

std::span<const CampusLink> BoardMap::links() const {
  switch (kind) {
  case MapKind::backbone:
    return backbone_ordinary_links;
  case MapKind::switchboard:
    return switchboard_ordinary_links;
  case MapKind::firewall:
    return firewall_ordinary_links;
  case MapKind::partition:
    return partition_ordinary_links;
  case MapKind::campus:
    return campus_ordinary_links;
  case MapKind::outage:
    return outage_links;
  }
  return {};
}

std::span<const CampusLink> BoardMap::backbones() const {
  switch (kind) {
  case MapKind::campus:
    return campus_backbones;
  case MapKind::backbone:
    return backbone_backbones;
  case MapKind::switchboard:
    return switchboard_backbones;
  case MapKind::firewall:
    return firewall_backbones;
  case MapKind::partition:
    return partition_backbones;
  case MapKind::outage:
    return outage_backbones;
  }
  return {};
}

bool BoardMap::touches_backbone(NodeId node) const {
  return std::ranges::any_of(backbones(), [node](CampusLink segment) {
    return segment.first == node || segment.second == node;
  });
}

bool BoardMap::backbone_connects(NodeId from, NodeId to) const {
  if (from == to || node_index(from) >= nodes.size() ||
      node_index(to) >= nodes.size())
    return false;
  std::vector<NodeId> pending{from};
  std::array<bool, campus_node_count> visited{};
  visited[node_index(from)] = true;
  for (std::size_t index = 0; index < pending.size(); ++index) {
    const auto here = pending[index];
    for (const auto &segment : backbones()) {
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

bool BoardMap::link_is_open(NodeId from, NodeId to) const {
  const auto all = links();
  const auto found = std::ranges::find_if(
      all, [from, to](CampusLink link) { return same_link(link, from, to); });
  return found != all.end() &&
         (!found->initially_closed || opened_links[found - all.begin()]);
}

bool BoardMap::open_link(NodeId from, NodeId to) {
  const auto all = links();
  const auto found = std::ranges::find_if(all, [from, to](CampusLink link) {
    return link.initially_closed && same_link(link, from, to);
  });
  if (found == all.end() || link_is_open(from, to))
    return false;
  opened_links[found - all.begin()] = true;
  return true;
}

bool BoardMap::shuttle_can_reach(NodeId to) const {
  if (!shuttle || *shuttle == to)
    return false;
  if (kind == MapKind::switchboard) {
    constexpr std::array perimeter{numbered(10), numbered(11), numbered(1),
                                   numbered(12)};
    return std::ranges::find(perimeter, to) != perimeter.end();
  }
  return std::ranges::any_of(backbones(), [&](CampusLink link) {
    return same_link(link, *shuttle, to);
  });
}

bool BoardMap::edge(NodeId id) const {
  if (node_index(id) >= nodes.size())
    return false;
  constexpr std::array<std::string_view, 9> campus_edge{
      "A1", "A2", "A3", "B1", "B4", "C2", "D1", "D2", "D3"};
  constexpr std::array<std::string_view, 10> backbone_edge{
      "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};
  constexpr std::array<std::string_view, 9> switchboard_edge{
      "1", "2", "3", "4", "5", "6", "7", "8", "9"};
  constexpr std::array<std::string_view, 10> firewall_edge{
      "1", "2", "3", "4", "5", "6", "7", "8", "9", "12"};
  constexpr std::array<std::string_view, 10> partition_edge{
      "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};
  constexpr std::array<std::string_view, 10> outage_edge{
      "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};
  std::span<const std::string_view> edges;
  switch (kind) {
  case MapKind::campus:
    edges = campus_edge;
    break;
  case MapKind::backbone:
    edges = backbone_edge;
    break;
  case MapKind::switchboard:
    edges = switchboard_edge;
    break;
  case MapKind::firewall:
    edges = firewall_edge;
    break;
  case MapKind::partition:
    edges = partition_edge;
    break;
  case MapKind::outage:
    edges = outage_edge;
    break;
  }
  return std::ranges::find(edges, node(id).name) != edges.end();
}

std::optional<NodeId> BoardMap::landmark(LandmarkKind kind) const {
  if (kind == LandmarkKind::relay)
    return relay;
  if (kind == LandmarkKind::shuttle)
    return shuttle;
  return landmarks.at(static_cast<std::size_t>(kind));
}

bool BoardMap::place_landmark(LandmarkKind kind, NodeId id, bool relocate) {
  const bool can_relocate = relocate && (kind == LandmarkKind::relay ||
                                         kind == LandmarkKind::shuttle);
  if (static_cast<std::size_t>(kind) >= landmarks.size() ||
      (landmark(kind) && !can_relocate) || node_index(id) >= nodes.size() ||
      relay == id || shuttle == id ||
      std::ranges::find(landmarks, std::optional{id}) != landmarks.end())
    return false;
  const auto neighbors = [&] {
    return std::ranges::count_if(nodes, [&](const CampusNode &other) {
      return link_is_open(id, other.id);
    });
  };
  switch (kind) {
  case LandmarkKind::relay:
    if (neighbors() < 3)
      return false;
    relay = id;
    break;
  case LandmarkKind::shuttle:
    if (std::ranges::none_of(backbones(), [id](CampusLink link) {
          return link.first == id || link.second == id;
        }))
      return false;
    shuttle = id;
    break;
  case LandmarkKind::backup_server:
  case LandmarkKind::black_market:
    if (!edge(id))
      return false;
    break;
  case LandmarkKind::peering_hub:
    if (neighbors() < 3)
      return false;
    break;
  case LandmarkKind::build_cluster:
    if (node(id).expansion_slots < 2)
      return false;
    break;
  case LandmarkKind::compute_hub:
  case LandmarkKind::storage_hub:
  case LandmarkKind::network_hub:
    break;
  default:
    return false;
  }
  if (kind != LandmarkKind::shuttle)
    landmarks[static_cast<std::size_t>(kind)] = id;
  return true;
}

bool BoardMap::matches(NodeId id, std::string_view suit) const {
  const auto index = node_index(id);
  if (index >= nodes.size())
    return false;
  const auto station = stations[index];
  if (suit == "Orbital")
    return station != GroundStation::none;
  if (station == GroundStation::starshield)
    return false;
  return node(id).suit == suit ||
         (suit == "Compute" && landmark(LandmarkKind::compute_hub) == id) ||
         (suit == "Storage" && landmark(LandmarkKind::storage_hub) == id) ||
         (suit == "Network" && landmark(LandmarkKind::network_hub) == id);
}

bool BoardMap::movement_link(NodeId from, NodeId to) const {
  const auto hub = landmark(LandmarkKind::compute_hub);
  return link_is_open(from, to) ||
         (hub && ((hub == from && matches(to, "Compute")) ||
                  (hub == to && matches(from, "Compute"))));
}

std::string_view landmark_name(LandmarkKind kind) {
  constexpr std::array<std::string_view, 10> names{
      "Relay Tower",   "Shuttle",       "Compute Hub",
      "Storage Hub",   "Network Hub",   "Black Market",
      "Backup Server", "Build Cluster", "Peering Hub"};
  return names.at(static_cast<std::size_t>(kind));
}

std::size_t BoardMap::region_count() const {
  return kind == MapKind::outage ? outage_regions.size()
                                 : boundaries(kind).size();
}

std::optional<RegionId> BoardMap::find_region(std::string_view name) const {
  const auto names = std::span(region_names).first(region_count());
  const auto found = std::ranges::find(names, name);
  return found == names.end()
             ? std::nullopt
             : std::optional{static_cast<RegionId>(found - names.begin())};
}

std::string_view BoardMap::location_name(CampusLocation location) const {
  if (const auto *id = std::get_if<NodeId>(&location))
    return node(*id).name;
  return region_names.at(
      static_cast<std::size_t>(std::get<RegionId>(location)));
}

bool BoardMap::adjacent(CampusLocation from, CampusLocation to) const {
  if (from == to)
    return false;
  const auto *left = std::get_if<NodeId>(&from);
  const auto *right = std::get_if<NodeId>(&to);
  const auto regions = kind == MapKind::outage
                           ? std::span<const Boundary>(outage_regions)
                           : boundaries(kind);
  if ((left && node_index(*left) >= nodes.size()) ||
      (right && node_index(*right) >= nodes.size()))
    return false;
  if (left && right)
    return link_is_open(*left, *right);
  if (right)
    return adjacent(to, from);
  const auto right_boundary = boundary(regions, std::get<RegionId>(to));
  if (left)
    return std::ranges::find(right_boundary, *left) != right_boundary.end();
  if (kind == MapKind::switchboard) {
    constexpr std::array shoreline{RegionId::f9, RegionId::f1, RegionId::f2,
                                   RegionId::f5};
    for (std::size_t index = 0; index < shoreline.size(); ++index) {
      const auto first = CampusLocation{shoreline[index]};
      const auto second =
          CampusLocation{shoreline[(index + 1) % shoreline.size()]};
      if ((first == from && second == to) || (first == to && second == from))
        return true;
    }
  }
  const auto left_boundary = boundary(regions, std::get<RegionId>(from));
  for (std::size_t a = 0; a < left_boundary.size(); ++a) {
    const CampusLink edge{left_boundary[a],
                          left_boundary[(a + 1) % left_boundary.size()]};
    for (std::size_t b = 0; b < right_boundary.size(); ++b) {
      if (same_link(edge, right_boundary[b],
                    right_boundary[(b + 1) % right_boundary.size()]))
        return true;
    }
  }
  return false;
}

std::optional<MapKind> parse_map_kind(std::string_view name) {
  if (name == "campus")
    return MapKind::campus;
  if (name == "backbone")
    return MapKind::backbone;
  if (name == "switchboard")
    return MapKind::switchboard;
  if (name == "firewall")
    return MapKind::firewall;
  if (name == "partition")
    return MapKind::partition;
  if (name == "outage")
    return MapKind::outage;
  return std::nullopt;
}

std::string_view map_name(MapKind kind) {
  constexpr std::array<std::string_view, 8> names{
      "Campus", "Backbone", "Switchboard", "Firewall", "Partition", "Outage"};
  return names.at(static_cast<std::size_t>(kind));
}

bool campus_locations_are_adjacent(CampusLocation from, CampusLocation to) {
  return BoardMap{}.adjacent(from, to);
}

std::optional<RegionId> find_campus_region(std::string_view name) {
  return BoardMap{}.find_region(name);
}

std::string_view campus_location_name(CampusLocation location) {
  return BoardMap{}.location_name(location);
}

std::optional<Seat> NodeState::ruler(bool mainframe_priority,
                                     ProcessCounts token_strength) const {
  return ruler(mainframe_priority ? std::optional{Seat::two} : std::nullopt,
               token_strength);
}

std::optional<Seat> NodeState::ruler(std::optional<Seat> tie_priority,
                                     ProcessCounts token_strength) const {
  auto counts = processes;
  for (std::size_t seat = 0; seat < counts.size(); ++seat)
    counts[seat] += token_strength[seat];
  for (const auto &slot : slots) {
    if (const auto *service = std::get_if<Service>(&slot)) {
      if (service->type == ServiceType::infected_host)
        return service->owner;
      ++counts[seat_index(service->owner)];
    }
  }
  const auto max = std::ranges::max_element(counts);
  if (*max == 0)
    return std::nullopt;
  if (tie_priority && counts[seat_index(*tie_priority)] == *max)
    return tie_priority;
  if (std::ranges::count(counts, *max) > 1)
    return std::nullopt;
  return static_cast<Seat>(max - counts.begin());
}

bool NodeState::occupied_by(Seat seat) const {
  return processes[seat_index(seat)] != 0 ||
         std::ranges::any_of(slots, [seat](const ExpansionSlot &slot) {
           const auto *service = std::get_if<Service>(&slot);
           return service && service->owner == seat;
         });
}

std::span<const CampusNode, campus_node_count> campus_nodes() {
  return campus_printed_nodes;
}

const CampusNode &campus_node(NodeId node) {
  return campus_printed_nodes.at(node_index(node));
}

std::span<const CampusLink> campus_links() {
  return campus_ordinary_links;
}

std::optional<NodeId> find_campus_node(std::string_view name) {
  return BoardMap{}.find_node(name);
}

bool campus_link_is_open(NodeId from, NodeId to) {
  return BoardMap{}.link_is_open(from, to);
}

std::string_view service_name(ServiceType type) {
  constexpr std::array<std::string_view, 10> names{
      "Build Server",      "Mainframe",      "License Generator",
      "Deployment Server", "Distribution",   "Infected Host",
      "Data Center",       "Billing Center", "GPU Cluster",
      "Labeling Center"};
  return names.at(static_cast<std::size_t>(type));
}

CampusBoard starting_campus(bool with_services, bool with_prototype_pieces) {
  return starting_board(BoardMap{}, with_services, with_prototype_pieces);
}

CampusBoard starting_board(const BoardMap &map, bool with_services,
                           bool with_prototype_pieces) {
  CampusBoard board{};
  const auto first_id = map.nodes.front().id;
  const auto second_id = *map.opposite_corner(first_id);
  auto &first = board[node_index(first_id)];
  auto &second = board[node_index(second_id)];
  if (with_prototype_pieces) {
    first.processes[0] = 3;
    second.processes[1] = 3;
  }
  if (with_services) {
    for (const auto &node : map.nodes) {
      if (node.abandoned_host) {
        board[node_index(node.id)].slots[0] = AbandonedHost{};
      }
    }
    if (with_prototype_pieces) {
      first.slots[0] = Service{Seat::one, ServiceType::build_server};
      second.slots[0] = Service{Seat::two, ServiceType::mainframe};
    }
  }
  return board;
}

}  // namespace sudo_game
