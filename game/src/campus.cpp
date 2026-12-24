#include "campus.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

// Printed nodes and ordinary links from the Campus tables in design/MAPS.md.
constexpr std::array<CampusNode, campus_node_count> nodes{{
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

constexpr std::array<CampusLink, 18> links{{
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

constexpr std::array<std::string_view, 7> region_names{"F1", "F2", "F3", "F4",
                                                       "F5", "F6", "F7"};
using N = NodeId;
constexpr std::array boundaries{
    std::array{N::a1, N::b1, N::d1, N::b2, N::count},
    std::array{N::a1, N::b2, N::b3, N::a2, N::count},
    std::array{N::a2, N::b3, N::a3, N::count, N::count},
    std::array{N::a3, N::b3, N::c2, N::b4, N::count},
    std::array{N::b2, N::d1, N::d2, N::c1, N::b3},
    std::array{N::b3, N::c1, N::d3, N::c2, N::count},
    std::array{N::c1, N::d2, N::d3, N::count, N::count}};

bool adjacent_to_region(NodeId node, RegionId region) {
  const auto index = static_cast<std::size_t>(region);
  return node_index(node) < campus_node_count && index < boundaries.size() &&
         std::ranges::find(boundaries[index], node) != boundaries[index].end();
}

bool boundary_uses(RegionId region, CampusLink link) {
  const auto index = static_cast<std::size_t>(region);
  if (index >= boundaries.size())
    return false;
  const auto &nodes = boundaries[index];
  const auto end = std::ranges::find(nodes, NodeId::count);
  const auto size = static_cast<std::size_t>(end - nodes.begin());
  for (std::size_t i = 0; i < size; ++i) {
    const auto first = nodes[i];
    const auto second = nodes[(i + 1) % size];
    if ((first == link.first && second == link.second) ||
        (first == link.second && second == link.first))
      return true;
  }
  return false;
}

}  // namespace

bool campus_locations_are_adjacent(CampusLocation from, CampusLocation to) {
  if (from == to)
    return false;
  const auto *left = std::get_if<NodeId>(&from);
  const auto *right = std::get_if<NodeId>(&to);
  if (left && right)
    return campus_link_is_open(*left, *right);
  if (left)
    return adjacent_to_region(*left, std::get<RegionId>(to));
  if (right)
    return adjacent_to_region(*right, std::get<RegionId>(from));
  return std::ranges::any_of(campus_links(), [&](CampusLink link) {
    return boundary_uses(std::get<RegionId>(from), link) &&
           boundary_uses(std::get<RegionId>(to), link);
  });
}

std::optional<RegionId> find_campus_region(std::string_view name) {
  const auto found = std::ranges::find(region_names, name);
  if (found == region_names.end())
    return std::nullopt;
  return static_cast<RegionId>(found - region_names.begin());
}

std::string_view campus_location_name(CampusLocation location) {
  if (const auto *node = std::get_if<NodeId>(&location))
    return campus_node(*node).name;
  return region_names.at(
      static_cast<std::size_t>(std::get<RegionId>(location)));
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
  return nodes;
}

const CampusNode &campus_node(NodeId node) {
  return nodes.at(node_index(node));
}

std::span<const CampusLink> campus_links() {
  return links;
}

std::optional<NodeId> find_campus_node(std::string_view name) {
  const auto node = std::ranges::find(nodes, name, &CampusNode::name);
  if (node == nodes.end()) {
    return std::nullopt;
  }
  return node->id;
}

bool campus_link_is_open(NodeId from, NodeId to) {
  return std::ranges::any_of(links, [from, to](const CampusLink &link) {
    return (link.first == from && link.second == to) ||
           (link.first == to && link.second == from);
  });
}

std::string_view service_name(ServiceType type) {
  constexpr std::array<std::string_view, 6> names{
      "Build Server",   "Mainframe",    "License Server",
      "Windows Update", "Distribution", "Infected Host"};
  return names.at(static_cast<std::size_t>(type));
}

CampusBoard starting_campus(bool with_services, bool with_prototype_pieces) {
  CampusBoard board{};
  auto &first = board[node_index(NodeId::a1)];
  auto &second = board[node_index(NodeId::d3)];
  if (with_prototype_pieces) {
    first.processes[0] = 3;
    second.processes[1] = 3;
  }
  if (with_services) {
    for (const auto &node : nodes) {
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
