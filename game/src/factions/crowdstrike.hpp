#pragma once

#include "decks/cards.hpp"
#include "maps/campus.hpp"

namespace sudo_game {

struct CrowdStrikeSetup {
  NodeId home;
  NodeId post;
  bool operator==(const CrowdStrikeSetup &) const = default;
};

enum class EndpointMode { none, detection, prevention };
enum class CrowdSyncStep { review, compile_or_draw, secure, cleanup };

struct CrowdRecruit {
  CardId card;
  NodeId node;
};
struct CrowdInstall {
  CardId card;
  NodeId node;
  std::size_t reserves;
};
struct CrowdBattle {
  CardId card;
  NodeId node;
  std::optional<Seat> defender;
};
enum class CrowdReviewMode { return_card, evict, enforce, release };
struct CrowdReview {
  CardId card;
  CrowdReviewMode mode;
  std::optional<NodeId> node;
  std::optional<NodeId> destination;
  std::optional<Seat> defender;
  bool reserve_released = false;
};
struct CrowdSecure {
  std::vector<NodeId> remove;
};
struct CrowdException {
  NodeId node;
};
struct CrowdRespondException {
  std::size_t deploy;
  bool store;
};
struct CrowdReleaseReserves {
  std::size_t count;
};
struct ChooseDefenseSupport {
  std::size_t crowdstrike;
  std::size_t orbital;
};

struct DefenseSupportPrompt {
  Seat defender;
  NodeId node;
  std::size_t hits;
  std::size_t crowdstrike;
  std::size_t orbital;
  bool operator==(const DefenseSupportPrompt &) const = default;
};

struct CrowdStrikeView {
  std::array<EndpointMode, campus_node_count> endpoints{};
  std::array<bool, campus_node_count> activated{};
  std::size_t reserves = 0;
  std::vector<CardId> revealed;
  CrowdSyncStep sync = CrowdSyncStep::review;
  bool compiled = false;
  std::optional<NodeId> exception;
  bool operator==(const CrowdStrikeView &) const = default;
};

}  // namespace sudo_game
