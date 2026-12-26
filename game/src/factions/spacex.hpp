#pragma once

#include "decks/cards.hpp"
#include "maps/campus.hpp"

namespace sudo_game {

struct SpaceXSetup {
  NodeId home;
  bool operator==(const SpaceXSetup &) const = default;
};

enum class SpaceXInitStep { compile, reinforce_or_reconnect, complete };
enum class SpaceXSyncStep { retaliate, uplink, cleanup };

struct SpaceXReinforce {};
struct SpaceXReconnect {
  std::vector<NodeId> nodes;
};
struct SpaceXEscalate {
  NodeId node;
};
struct SpaceXDeploy {
  NodeId node;
};
struct SpaceXDeployMove {
  NodeId from;
  std::size_t processes;
};
enum class SpaceXDeployResult { finish, station, battle };
struct SpaceXFinishDeploy {
  SpaceXDeployResult result;
  std::optional<Seat> defender;
};
struct SpaceXRetaliate {
  NodeId node;
  std::optional<Seat> defender;
};
struct SpaceXUplink {
  CardId card;
  std::optional<std::size_t> root_suit;
};
struct OpenStarLink {
  NodeId node;
  std::optional<CardId> payment;
};
struct DrawFromConstellation {
  bool enabled;
};
struct SpectrumAllocation {
  std::size_t suit;
};
struct OrbitalForcedBattle {
  NodeId node;
  Seat defender;
};
using SpaceXAction =
    std::variant<SpaceXReinforce, SpaceXReconnect, SpaceXEscalate, SpaceXDeploy,
                 SpaceXDeployMove, SpaceXFinishDeploy, SpaceXRetaliate,
                 SpaceXUplink>;

struct SpaceXView {
  std::array<bool, campus_node_count> used_stations{};
  std::array<bool, campus_node_count> retaliation_completed{};
  std::vector<NodeId> retaliation_sites;
  std::optional<NodeId> deployment;
  std::vector<NodeId> deployed_from;
  SpaceXInitStep init = SpaceXInitStep::compile;
  SpaceXSyncStep sync = SpaceXSyncStep::retaliate;
  std::vector<CardId> constellation;
  bool uplinked = false;
  bool opened_access = false;
  bool draw_constellation = false;
  bool operator==(const SpaceXView &) const = default;
};

}  // namespace sudo_game
