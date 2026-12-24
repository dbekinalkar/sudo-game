#include "campus.hpp"

#include "random.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

// Printed nodes and ordinary links from the Campus tables in design/MAPS.md.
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
constexpr std::array<std::string_view, 12> node_numbers{
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12"};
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

std::span<const Boundary> boundaries(MapKind kind) {
  if (kind == MapKind::backbone)
    return backbone_boundaries;
  return campus_boundaries;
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

BoardMap::BoardMap(MapKind selected, std::mt19937 &random) : BoardMap() {
  kind = selected;
  if (kind == MapKind::campus)
    return;
  std::array<std::string_view, campus_node_count> suits{
      "Compute", "Compute", "Compute", "Compute", "Storage", "Storage",
      "Storage", "Storage", "Network", "Network", "Network", "Network"};
  shuffle(suits, random);
  for (std::size_t index = 0; index < nodes.size(); ++index) {
    const auto number = static_cast<int>(index + 1);
    nodes[index] = {numbered(number), node_numbers[index], suits[index],
                    static_cast<std::size_t>(backbone_slots[index]),
                    std::ranges::find(backbone_hosts, number) !=
                        backbone_hosts.end()};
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
  const auto &corners = kind == MapKind::campus ? campus : other;
  const auto found = std::ranges::find(corners, id);
  if (found == corners.end())
    return std::nullopt;
  return corners[(found - corners.begin() + 2) % corners.size()];
}

std::span<const CampusLink> BoardMap::links() const {
  if (kind == MapKind::backbone)
    return backbone_ordinary_links;
  return campus_ordinary_links;
}

bool BoardMap::link_is_open(NodeId from, NodeId to) const {
  return std::ranges::any_of(links(), [from, to](CampusLink link) {
    return same_link(link, from, to);
  });
}

std::optional<RegionId> BoardMap::find_region(std::string_view name) const {
  const auto names = std::span(region_names).first(boundaries(kind).size());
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
  const auto regions = boundaries(kind);
  if (left && right)
    return link_is_open(*left, *right);
  if (right)
    return adjacent(to, from);
  const auto right_boundary = boundary(regions, std::get<RegionId>(to));
  if (left)
    return std::ranges::find(right_boundary, *left) != right_boundary.end();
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
  return std::nullopt;
}

std::string_view map_name(MapKind kind) {
  return kind == MapKind::campus ? "Campus" : "Backbone";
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

std::optional<Seat> NodeState::ruler(bool mainframe_priority) const {
  auto counts = processes;
  for (const auto &slot : slots) {
    if (const auto *service = std::get_if<Service>(&slot)) {
      if (service->type == ServiceType::infected_host)
        return service->owner;
      ++counts[seat_index(service->owner)];
    }
  }
  if (counts[0] == counts[1]) {
    if (mainframe_priority && counts[1] != 0)
      return Seat::two;
    return std::nullopt;
  }
  return counts[0] > counts[1] ? Seat::one : Seat::two;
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
  constexpr std::array<std::string_view, 6> names{
      "Build Server",   "Mainframe",    "License Server",
      "Windows Update", "Distribution", "Infected Host"};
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
