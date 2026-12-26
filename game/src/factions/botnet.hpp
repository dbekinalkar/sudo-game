#pragma once

#include "decks/cards.hpp"
#include "maps/campus.hpp"

namespace sudo_game {

enum class BotnetPayload { ddos, lockout, blackmail, phishing };

inline constexpr std::array<std::string_view, 4> botnet_payload_names{
    "DDoS", "Lockout", "Blackmail", "Phishing"};

enum class BotnetInitStep { compile, flip, recruit };

struct BotnetSetup {
  std::array<NodeId, 3> ordinary_nodes;
  std::optional<NodeId> homeland;
  std::optional<BotnetPayload> payload;
  bool operator==(const BotnetSetup &) const = default;
};

struct PlantBotnetPayload {
  NodeId node;
  BotnetPayload payload;
};

struct FlipBotnetPayload {
  NodeId node;
};

struct SwapBotnetPayloads {
  NodeId first;
  NodeId second;
};

struct BotnetRecruit {
  CardId payment;
  std::optional<std::size_t> root_suit;
  std::vector<NodeId> sites;
};

struct BotnetOvertime {};

struct ProbeBotnet {
  NodeId node;
  BotnetPayload guess;
  CardId card;
};

using BotnetAction =
    std::variant<PlantBotnetPayload, FlipBotnetPayload, SwapBotnetPayloads,
                 BotnetRecruit, BotnetOvertime>;

struct BotnetToken {
  BotnetPayload payload;
  bool face_up = false;
  bool activated = false;
  bool operator==(const BotnetToken &) const = default;
};

struct BotnetState {
  std::array<std::optional<BotnetToken>, campus_node_count> payloads{};
  std::array<std::size_t, botnet_payload_names.size()> supply{2, 2, 2, 2};
  BotnetInitStep init = BotnetInitStep::compile;
  std::size_t planted_this_turn = 0;
  bool recruited = false;
  bool overtime = false;
  bool sync_resolved = false;
};

struct BotnetPublicToken {
  std::optional<BotnetPayload> payload;
  bool face_up = false;
  bool activated = false;
  bool operator==(const BotnetPublicToken &) const = default;
};

struct BotnetView {
  std::array<std::optional<BotnetPublicToken>, campus_node_count> payloads{};
  std::size_t supply = 0;
  std::optional<std::array<std::size_t, botnet_payload_names.size()>>
      payload_supply;
  BotnetInitStep init = BotnetInitStep::compile;
  std::size_t planted_this_turn = 0;
  bool recruited = false;
  bool overtime = false;
  bool sync_resolved = false;
  bool operator==(const BotnetView &) const = default;
};

std::optional<BotnetPayload> parse_botnet_payload(std::string_view name);

}  // namespace sudo_game
