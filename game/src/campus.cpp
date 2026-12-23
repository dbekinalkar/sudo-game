#include "campus.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

// Printed nodes and ordinary links from the Campus tables in design/MAPS.md.
constexpr std::array<CampusNode, campus_node_count> nodes{{
    {NodeId::a1, "A1", "Compute"},
    {NodeId::a2, "A2", "Storage"},
    {NodeId::a3, "A3", "Network"},
    {NodeId::b1, "B1", "Network"},
    {NodeId::b2, "B2", "Network"},
    {NodeId::b3, "B3", "Compute"},
    {NodeId::b4, "B4", "Compute"},
    {NodeId::c1, "C1", "Storage"},
    {NodeId::c2, "C2", "Storage"},
    {NodeId::d1, "D1", "Storage"},
    {NodeId::d2, "D2", "Compute"},
    {NodeId::d3, "D3", "Network"},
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

}  // namespace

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

}  // namespace sudo_game
