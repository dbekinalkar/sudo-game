#pragma once

#include "seat.hpp"

#include <array>
#include <optional>
#include <random>
#include <span>
#include <string_view>
#include <variant>

namespace sudo_game {

enum class NodeId { a1, a2, a3, b1, b2, b3, b4, c1, c2, d1, d2, d3, count };
enum class RegionId { f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, count };
using CampusLocation = std::variant<NodeId, RegionId>;
enum class MapKind { campus, backbone };

constexpr std::size_t node_index(NodeId node) {
  return static_cast<std::size_t>(node);
}

constexpr std::size_t campus_node_count = node_index(NodeId::count);
using ProcessCounts = std::array<std::size_t, 2>;

enum class ServiceType {
  build_server,
  mainframe,
  license_server,
  windows_update,
  distribution,
  infected_host
};

struct Service {
  Seat owner;
  ServiceType type;
  bool activated = false;
  bool operator==(const Service &) const = default;
};

struct AbandonedHost {
  bool operator==(const AbandonedHost &) const = default;
};

using ExpansionSlot = std::variant<std::monostate, AbandonedHost, Service>;

struct NodeState {
  ProcessCounts processes{};
  std::array<ExpansionSlot, 3> slots{};
  std::optional<Seat> ruler(bool mainframe_priority = false) const;
  bool occupied_by(Seat seat) const;
  bool operator==(const NodeState &) const = default;
};

using CampusBoard = std::array<NodeState, campus_node_count>;

struct CampusNode {
  NodeId id;
  std::string_view name;
  std::string_view suit;
  std::size_t expansion_slots;
  bool abandoned_host = false;
  bool operator==(const CampusNode &) const = default;
};

struct CampusLink {
  NodeId first;
  NodeId second;
};

struct BoardMap {
  BoardMap();
  BoardMap(MapKind kind, std::mt19937 &random);

  MapKind kind = MapKind::campus;
  std::array<CampusNode, campus_node_count> nodes;
  const CampusNode &node(NodeId id) const;
  std::optional<NodeId> find_node(std::string_view name) const;
  std::optional<NodeId> opposite_corner(NodeId id) const;
  std::span<const CampusLink> links() const;
  bool link_is_open(NodeId from, NodeId to) const;
  std::optional<RegionId> find_region(std::string_view name) const;
  std::string_view location_name(CampusLocation location) const;
  bool adjacent(CampusLocation from, CampusLocation to) const;
  bool operator==(const BoardMap &) const = default;
};

std::optional<MapKind> parse_map_kind(std::string_view name);
std::string_view map_name(MapKind kind);

std::span<const CampusNode, campus_node_count> campus_nodes();
const CampusNode &campus_node(NodeId node);
std::span<const CampusLink> campus_links();
std::optional<NodeId> find_campus_node(std::string_view name);
bool campus_link_is_open(NodeId from, NodeId to);
bool campus_locations_are_adjacent(CampusLocation from, CampusLocation to);
std::optional<RegionId> find_campus_region(std::string_view name);
std::string_view campus_location_name(CampusLocation location);
std::string_view service_name(ServiceType type);
CampusBoard starting_campus(bool with_services, bool with_prototype_pieces);
CampusBoard starting_board(const BoardMap &map, bool with_services,
                           bool with_prototype_pieces);

}  // namespace sudo_game
