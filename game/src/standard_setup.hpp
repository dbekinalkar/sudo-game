#pragma once

#include "campus.hpp"

namespace sudo_game {

enum class MatchMode { prototype, standard };
enum class IbmOperator { compiler, provisioning, strike, salvage };
enum class JobColumn { recruit, move, battle, build };

struct MicrosoftSetup {
  NodeId headquarters;
  std::array<NodeId, 3> services;
  bool operator==(const MicrosoftSetup &) const = default;
};

struct IbmSetup {
  NodeId home;
  IbmOperator system_operator;
  bool operator==(const IbmSetup &) const = default;
};

using SetupCommand = std::variant<MicrosoftSetup, IbmSetup>;

struct StandardSetup {
  std::optional<Seat> waiting;
  std::optional<MicrosoftSetup> microsoft;
  std::optional<IbmSetup> ibm;
  std::array<std::size_t, 4> service_tracks{};
  std::array<JobColumn, 2> system_jobs{};
  std::size_t license_supply = 8;
  bool headquarters_destroyed = false;
  std::array<std::size_t, campus_node_count> licenses{};
  bool operator==(const StandardSetup &) const = default;

  bool apply(Seat actor, const SetupCommand &command, CampusBoard &board);
  void set_operator(IbmOperator system_operator);
};

std::optional<IbmOperator> parse_operator(std::string_view name);
std::string_view operator_name(IbmOperator system_operator);
std::string_view job_name(JobColumn job);
std::size_t process_reserve(const CampusBoard &board, Seat seat);

}  // namespace sudo_game
