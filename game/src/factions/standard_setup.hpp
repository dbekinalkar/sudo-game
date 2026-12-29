#pragma once

#include "att.hpp"
#include "aws.hpp"
#include "bears.hpp"
#include "botnet.hpp"
#include "crowdstrike.hpp"
#include "maps/campus.hpp"
#include "scale.hpp"
#include "spacex.hpp"
#include "swarm.hpp"
#include "virus.hpp"
#include "worm.hpp"

namespace sudo_game {

enum class MatchMode {
  prototype,
  standard,
  microsoft_gnu,
  microsoft_worm,
  microsoft_virus
};
enum class Faction {
  microsoft,
  ibm,
  gnu,
  worm,
  virus,
  aws,
  att,
  botnet,
  swarm,
  scale,
  spacex,
  crowdstrike,
  bears,
  worm_two,
  count
};

using FactionRoster = SeatArray<std::optional<Faction>>;
FactionRoster legacy_roster(MatchMode mode);
std::string_view faction_name(Faction faction);
std::optional<Faction> parse_faction(std::string_view name);
std::size_t faction_reach(Faction faction);
bool militant_faction(Faction faction);
bool worm_faction(std::optional<Faction> faction);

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

struct GnuSetup {
  bool operator==(const GnuSetup &) const = default;
};

using SetupCommand =
    std::variant<MicrosoftSetup, IbmSetup, GnuSetup, WormSetup, VirusSetup,
                 AwsSetup, AttSetup, BotnetSetup, SwarmSetup, ScaleSetup,
                 SpaceXSetup, CrowdStrikeSetup, BearsSetup, AwsDraftSetup>;

struct StandardSetup {
  std::optional<Seat> waiting;
  FactionRoster factions;
  std::optional<MicrosoftSetup> microsoft;
  std::optional<IbmSetup> ibm;
  bool gnu = false;
  SeatArray<bool> worm_ready{};
  std::optional<VirusSetup> virus;
  std::optional<NodeId> aws_home;
  bool att = false;
  bool botnet = false;
  std::optional<NodeId> swarm_home;
  std::optional<ScaleSetup> scale;
  std::optional<NodeId> spacex_home;
  std::optional<CrowdStrikeSetup> crowdstrike;
  bool bears = false;
  std::array<std::size_t, 4> service_tracks{};
  std::array<JobColumn, 2> system_jobs{};
  std::size_t license_supply = 8;
  bool headquarters_destroyed = false;
  std::array<std::size_t, campus_node_count> licenses{};
  std::vector<NodeId> homelands;
  bool operator==(const StandardSetup &) const = default;

  std::optional<Faction> faction_for(Seat seat) const;
  std::optional<Seat> seat_for(Faction faction) const;
  bool apply(Seat actor, const SetupCommand &command, CampusBoard &board,
             const BoardMap &map, const SeatOrder &order, bool legacy_corners);
  bool apply_advanced(Seat actor, const SetupCommand &command,
                      CampusBoard &board, const BoardMap &map,
                      const SeatOrder &order, bool legacy_aws = false);
  void set_operator(IbmOperator system_operator);

private:
  bool place_botnet(Seat actor, const BotnetSetup &setup, CampusBoard &board,
                    const BoardMap &map, bool advanced);
  bool place_bears(Seat actor, const BearsSetup &setup, const BoardMap &map);
  bool place_att(Seat actor, const AttSetup &setup, CampusBoard &board,
                 const BoardMap &map);
  static bool place_service(CampusBoard &board, NodeId node, Service service,
                            const BoardMap &map);
  static constexpr std::array<ServiceType, 3> microsoft_services{
      ServiceType::license_generator, ServiceType::build_server,
      ServiceType::deployment_server};
};

std::optional<IbmOperator> parse_operator(std::string_view name);
std::string_view operator_name(IbmOperator system_operator);
std::string_view job_name(JobColumn job);
inline constexpr std::size_t microsoft_service_track_size = 6;

constexpr std::size_t microsoft_extra_draws(std::size_t deployed) {
  return (deployed >= 3) + (deployed >= 5);
}

struct MicrosoftBuildQuote {
  std::size_t licenses;
  std::size_t points;
};
std::optional<MicrosoftBuildQuote> microsoft_build_quote(ServiceType service,
                                                         std::size_t remaining);
std::size_t process_reserve(const CampusBoard &board, Seat seat,
                            Faction faction);

}  // namespace sudo_game
