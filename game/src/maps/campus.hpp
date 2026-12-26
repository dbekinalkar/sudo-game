#pragma once

#include "match/seat.hpp"

#include <array>
#include <optional>
#include <random>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

namespace sudo_game {

enum class NodeId { a1, a2, a3, b1, b2, b3, b4, c1, c2, d1, d2, d3, count };
enum class RegionId { f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, count };
using CampusLocation = std::variant<NodeId, RegionId>;
enum class MapKind {
  campus,
  backbone,
  switchboard,
  firewall,
  partition,
  outage
};
enum class LandmarkKind {
  relay,
  shuttle,
  compute_hub,
  storage_hub,
  network_hub,
  black_market,
  backup_server,
  build_cluster,
  peering_hub,
  count
};
struct OutageLayout {
  int brown = 10;
  int dark_green = 6;
  int light_green = 12;
  bool valid() const;
  bool operator==(const OutageLayout &) const = default;
};

constexpr std::size_t node_index(NodeId node) {
  return static_cast<std::size_t>(node);
}

constexpr std::size_t campus_node_count = node_index(NodeId::count);
using ProcessCounts = SeatCounts;

enum class ServiceType {
  build_server,
  mainframe,
  license_generator,
  deployment_server,
  distribution,
  infected_host,
  data_center,
  billing_center,
  gpu_cluster,
  labeling_center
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
  std::optional<Seat> ruler(bool mainframe_priority = false,
                            ProcessCounts token_strength = {}) const;
  std::optional<Seat> ruler(std::optional<Seat> tie_priority,
                            ProcessCounts token_strength) const;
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
  bool initially_closed = false;
  bool operator==(const CampusLink &) const = default;
};

enum class GroundStation { none, starlink, starshield };

struct BoardMap {
  BoardMap();
  BoardMap(MapKind kind, std::mt19937 &random, OutageLayout outage = {});

  MapKind kind = MapKind::campus;
  std::array<CampusNode, campus_node_count> nodes;
  std::array<bool, 24> opened_links{};
  std::array<GroundStation, campus_node_count> stations{};
  std::optional<NodeId> relay;
  std::optional<NodeId> shuttle;
  std::array<std::optional<NodeId>,
             static_cast<std::size_t>(LandmarkKind::count)>
      landmarks{};
  std::vector<CampusLink> outage_links;
  std::array<std::array<NodeId, 6>, 7> outage_regions{};
  const CampusNode &node(NodeId id) const;
  std::optional<NodeId> find_node(std::string_view name) const;
  std::optional<NodeId> opposite_corner(NodeId id) const;
  std::span<const CampusLink> links() const;
  std::span<const CampusLink> backbones() const;
  bool touches_backbone(NodeId node) const;
  bool backbone_connects(NodeId from, NodeId to) const;
  bool link_is_open(NodeId from, NodeId to) const;
  bool open_link(NodeId from, NodeId to);
  bool shuttle_can_reach(NodeId to) const;
  std::optional<NodeId> landmark(LandmarkKind kind) const;
  bool place_landmark(LandmarkKind kind, NodeId id, bool relocate = false);
  bool matches(NodeId id, std::string_view suit) const;
  bool movement_link(NodeId from, NodeId to) const;
  bool edge(NodeId id) const;
  std::size_t region_count() const;
  std::optional<RegionId> find_region(std::string_view name) const;
  std::string_view location_name(CampusLocation location) const;
  bool adjacent(CampusLocation from, CampusLocation to) const;
  bool operator==(const BoardMap &) const = default;

private:
  std::vector<CampusLink> outage_backbones;
  void
  setup_outage(OutageLayout outage,
               const std::array<std::string_view, campus_node_count> &suits);
};

std::optional<MapKind> parse_map_kind(std::string_view name);
std::string_view map_name(MapKind kind);
std::string_view landmark_name(LandmarkKind kind);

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
