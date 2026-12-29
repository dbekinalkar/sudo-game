#pragma once

#include "decks/cards.hpp"
#include "maps/campus.hpp"

namespace sudo_game {

struct AwsSetup {
  NodeId home;
  bool operator==(const AwsSetup &) const = default;
};

struct AwsDraftSetup {
  AwsSetup placement;
  std::vector<NodeId> extras;
  bool operator==(const AwsDraftSetup &) const = default;
};

enum class AwsRunStep { console, services, enable };
enum class AwsCenter { data, billing };
enum class AwsService {
  cloudformation,
  security,
  transit_gateway,
  ecs,
  marketplace,
  lambda,
  direct_connect,
  billing,
  ec2,
  count,
};

struct AwsServiceCard {
  std::string_view name;
  std::size_t tier;
  std::size_t reveals;
};

inline constexpr std::array<AwsServiceCard, 9> aws_catalog{{
    {"CloudFormation", 1, 2},
    {"Security", 1, 2},
    {"Transit Gateway", 1, 2},
    {"ECS", 2, 3},
    {"AWS Marketplace", 2, 3},
    {"Lambda", 2, 3},
    {"Direct Connect", 3, 4},
    {"AWS Billing", 3, 4},
    {"EC2", 3, 4},
}};

struct AwsRecruit {};
struct AwsConnect {
  CardId card;
  NodeId node;
  std::size_t processes;
  std::optional<NodeId> replace;
};
struct AwsBuild {
  CardId card;
  NodeId node;
  AwsCenter center;
};
struct AwsCloudMove {
  NodeId node;
  std::size_t processes;
  bool toward_cloud;
};
struct AwsEnable {
  AwsService service;
  std::vector<CardId> cards;
};
using AwsAction =
    std::variant<AwsRecruit, AwsConnect, AwsBuild, AwsCloudMove, AwsEnable>;

struct ChooseAwsOutage {
  AwsService service;
};

struct AwsFollowUp {
  AwsService service;
  bool battle;
  bool operator==(const AwsFollowUp &) const = default;
};

struct AwsView {
  std::size_t cloud_processes = 0;
  std::array<bool, campus_node_count> gateways{};
  std::vector<CardId> revealed;
  std::array<bool, aws_catalog.size()> enabled{};
  std::array<bool, aws_catalog.size()> broken{};
  std::array<std::size_t, 3> quotas{3, 3, 3};
  std::array<bool, aws_catalog.size()> used{};
  std::optional<AwsFollowUp> follow_up;
  AwsRunStep step = AwsRunStep::console;
  bool sync_drew = false;
  std::vector<AwsService> outage;
  bool operator==(const AwsView &) const = default;
};

}  // namespace sudo_game
