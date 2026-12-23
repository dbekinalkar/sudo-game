#pragma once

#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace sudo_game {

enum class NodeId { a1, a2, a3, b1, b2, b3, b4, c1, c2, d1, d2, d3, count };

constexpr std::size_t node_index(NodeId node) {
  return static_cast<std::size_t>(node);
}

constexpr std::size_t campus_node_count = node_index(NodeId::count);
using ProcessCounts = std::array<std::size_t, 2>;
using CampusBoard = std::array<ProcessCounts, campus_node_count>;

struct CampusNode {
  NodeId id;
  std::string_view name;
  std::string_view suit;
};

struct CampusLink {
  NodeId first;
  NodeId second;
};

std::span<const CampusNode, campus_node_count> campus_nodes();
const CampusNode &campus_node(NodeId node);
std::span<const CampusLink> campus_links();
std::optional<NodeId> find_campus_node(std::string_view name);
bool campus_link_is_open(NodeId from, NodeId to);

}  // namespace sudo_game
