#include "standard_setup.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

constexpr std::array<std::string_view, 4> operator_names{
    "compiler", "provisioning", "strike", "salvage"};

constexpr std::array<std::array<JobColumn, 2>, 4> operator_jobs{{
    {JobColumn::recruit, JobColumn::move},
    {JobColumn::recruit, JobColumn::battle},
    {JobColumn::move, JobColumn::battle},
    {JobColumn::move, JobColumn::build},
}};

}  // namespace

bool StandardSetup::place_service(CampusBoard &board, NodeId node,
                                  Service service, const BoardMap &map) {
  auto &slots = board[node_index(node)].slots;
  const auto legal_slots =
      std::span(slots).first(map.node(node).expansion_slots);
  const auto open = std::ranges::find_if(legal_slots, [](const auto &slot) {
    return std::holds_alternative<std::monostate>(slot);
  });
  if (open == legal_slots.end())
    return false;
  *open = service;
  return true;
}

bool StandardSetup::place_att(Seat actor, const AttSetup &setup,
                              CampusBoard &board, const BoardMap &map) {
  if (faction_for(actor) != Faction::att || att ||
      !att_valid_prices(setup.prices))
    return false;
  for (const auto node : setup.nodes) {
    if (!map.touches_backbone(node) || (microsoft && !headquarters_destroyed &&
                                        microsoft->headquarters == node))
      return false;
  }
  for (const auto node : setup.nodes)
    ++board[node_index(node)].processes[seat_index(actor)];
  att = true;
  return true;
}

bool StandardSetup::place_botnet(Seat actor, const BotnetSetup &setup,
                                 CampusBoard &board, const BoardMap &map,
                                 bool advanced) {
  if (faction_for(actor) != Faction::botnet || botnet ||
      advanced != setup.homeland.has_value() ||
      advanced != setup.payload.has_value())
    return false;
  const auto site_available = [&](NodeId node) {
    return node_index(node) < map.nodes.size() &&
           (!microsoft || headquarters_destroyed ||
            microsoft->headquarters != node);
  };
  if (setup.homeland &&
      (!site_available(*setup.homeland) ||
       std::ranges::find(homelands, *setup.homeland) != homelands.end() ||
       static_cast<std::size_t>(*setup.payload) >= botnet_payload_names.size()))
    return false;
  constexpr std::array<std::string_view, 3> suits{"Compute", "Storage",
                                                  "Network"};
  for (std::size_t index = 0; index < suits.size(); ++index) {
    const auto node = setup.ordinary_nodes[index];
    if (!site_available(node) || map.node(node).suit != suits[index])
      return false;
  }
  const auto player = seat_index(actor);
  for (const auto node : setup.ordinary_nodes)
    ++board[node_index(node)].processes[player];
  if (setup.homeland) {
    ++board[node_index(*setup.homeland)].processes[player];
    homelands.push_back(*setup.homeland);
  }
  botnet = true;
  return true;
}

bool StandardSetup::place_bears(Seat actor, const BearsSetup &setup,
                                const BoardMap &map) {
  if (faction_for(actor) != Faction::bears || bears)
    return false;
  std::array<bool, cell_profiles.size()> profiles{};
  std::array<bool, static_cast<std::size_t>(RegionId::count)> regions{};
  for (std::size_t i = 0; i < setup.profiles.size(); ++i) {
    const auto profile = static_cast<std::size_t>(setup.profiles[i]);
    const auto region = static_cast<std::size_t>(setup.regions[i]);
    if (profile >= profiles.size() || region >= map.region_count() ||
        profiles[profile] || regions[region])
      return false;
    profiles[profile] = true;
    regions[region] = true;
  }
  bears = true;
  return true;
}

FactionRoster legacy_roster(MatchMode mode) {
  switch (mode) {
  case MatchMode::prototype:
    return {};
  case MatchMode::standard:
    return {Faction::microsoft, Faction::ibm};
  case MatchMode::microsoft_gnu:
    return {Faction::microsoft, Faction::gnu};
  case MatchMode::microsoft_worm:
    return {Faction::microsoft, Faction::worm};
  case MatchMode::microsoft_virus:
    return {Faction::microsoft, Faction::virus};
  }
  return {};
}

std::string_view faction_name(Faction faction) {
  constexpr std::array names{
      "Microsoft", "IBM",         "GNU",           "Worm",     "Virus",
      "AWS",       "AT&T",        "Botnet",        "AI Swarm", "Scale AI",
      "SpaceX",    "CrowdStrike", "Dancing Bears", "Worm 2"};
  return names.at(static_cast<std::size_t>(faction));
}

std::optional<Faction> parse_faction(std::string_view name) {
  constexpr std::array<std::string_view, 14> names{
      "microsoft", "ibm",         "gnu",    "worm",    "virus",
      "aws",       "att",         "botnet", "swarm",   "scale",
      "spacex",    "crowdstrike", "bears",  "worm-two"};
  const auto found = std::ranges::find(names, name);
  if (found == names.end())
    return std::nullopt;
  return static_cast<Faction>(found - names.begin());
}

std::size_t faction_reach(Faction faction) {
  constexpr std::array<std::size_t, 14> reach{10, 7, 3, 5, 2, 8, 5,
                                              3,  9, 8, 7, 4, 4, 2};
  return reach.at(static_cast<std::size_t>(faction));
}

std::optional<Faction> StandardSetup::faction_for(Seat seat) const {
  return factions.at(seat_index(seat));
}

bool militant_faction(Faction faction) {
  return faction == Faction::microsoft || faction == Faction::ibm ||
         faction == Faction::aws || faction == Faction::swarm ||
         faction == Faction::scale || faction == Faction::spacex;
}

bool worm_faction(std::optional<Faction> faction) {
  return faction == Faction::worm || faction == Faction::worm_two;
}

std::optional<Seat> StandardSetup::seat_for(Faction faction) const {
  const auto seat = std::ranges::find(factions, faction);
  if (seat == factions.end())
    return std::nullopt;
  return static_cast<Seat>(seat - factions.begin());
}

bool StandardSetup::apply(Seat actor, const SetupCommand &command,
                          CampusBoard &board, const BoardMap &map,
                          const SeatOrder &order, bool legacy_corners) {
  if (waiting != actor)
    return false;
  const auto faction = faction_for(actor);
  const auto player = seat_index(actor);
  std::array homes{
      microsoft ? std::optional{microsoft->headquarters} : std::nullopt,
      ibm ? std::optional{ibm->home} : std::nullopt,
      virus ? std::optional{virus->home} : std::nullopt,
      aws_home,
      swarm_home,
      scale ? std::optional{scale->home} : std::nullopt,
      spacex_home,
      crowdstrike ? std::optional{crowdstrike->home} : std::nullopt};
  const auto open_corner = [&](NodeId node) {
    return map.opposite_corner(node).has_value() &&
           std::ranges::find(homes, node) == homes.end();
  };
  const auto preferred_corner = [&](NodeId node) {
    if (!open_corner(node))
      return false;
    bool has_preferred = false;
    for (const auto home : homes) {
      if (home) {
        const auto opposite = map.opposite_corner(*home);
        if (opposite && open_corner(*opposite)) {
          if (node == opposite)
            return true;
          has_preferred = true;
        }
      }
    }
    return !has_preferred;
  };
  auto candidate = board;
  if (const auto *choice = std::get_if<MicrosoftSetup>(&command)) {
    const auto opposite = map.opposite_corner(choice->headquarters);
    if (faction != Faction::microsoft || microsoft || !opposite ||
        (legacy_corners ? virus && virus->home != opposite
                        : !open_corner(choice->headquarters)))
      return false;
    for (std::size_t index = 0; index < microsoft_services.size(); ++index) {
      const auto node = choice->services[index];
      if ((node != choice->headquarters &&
           !map.link_is_open(choice->headquarters, node)) ||
          !place_service(candidate, node, {actor, microsoft_services[index]},
                         map)) {
        return false;
      }
    }
    for (const auto &node : map.nodes) {
      if (node.id != *opposite)
        ++candidate[node_index(node.id)].processes[player];
    }
    microsoft = *choice;
    for (const auto service : microsoft_services) {
      service_tracks[static_cast<std::size_t>(service)] = 5;
    }
  } else if (const auto *ibm_choice = std::get_if<IbmSetup>(&command)) {
    const auto index = static_cast<std::size_t>(ibm_choice->system_operator);
    if (faction != Faction::ibm || ibm || index >= operator_jobs.size() ||
        !map.opposite_corner(ibm_choice->home) ||
        (legacy_corners
             ? microsoft && map.opposite_corner(microsoft->headquarters) !=
                                ibm_choice->home
             : !preferred_corner(ibm_choice->home)) ||
        !place_service(candidate, ibm_choice->home,
                       {actor, ServiceType::mainframe}, map)) {
      return false;
    }
    candidate[node_index(ibm_choice->home)].processes[player] = 6;
    ibm = *ibm_choice;
    set_operator(ibm_choice->system_operator);
    service_tracks[static_cast<std::size_t>(ServiceType::mainframe)] = 6;
  } else if (const auto *choice = std::get_if<WormSetup>(&command)) {
    if (!worm_faction(faction) || worm_ready[player] ||
        static_cast<std::size_t>(choice->profile) >
            static_cast<std::size_t>(WormProfile::jailor) ||
        static_cast<std::size_t>(choice->region) >=
            static_cast<std::size_t>(RegionId::count) ||
        !map.find_region(map.location_name(choice->region)))
      return false;
    worm_ready[player] = true;
  } else if (const auto *choice = std::get_if<VirusSetup>(&command)) {
    if (faction != Faction::virus || virus ||
        !map.opposite_corner(choice->home) ||
        static_cast<std::size_t>(choice->target) >
            static_cast<std::size_t>(VirusSuit::network) ||
        (legacy_corners
             ? microsoft &&
                   map.opposite_corner(microsoft->headquarters) != choice->home
             : !preferred_corner(choice->home)) ||
        !place_service(candidate, choice->home,
                       {actor, ServiceType::infected_host}, map))
      return false;
    candidate[node_index(choice->home)].processes[player] = 4;
    for (const auto &node : map.nodes) {
      if (map.link_is_open(choice->home, node.id))
        candidate[node_index(node.id)].processes[player] = 1;
    }
    virus = *choice;
  } else if (const auto *choice = std::get_if<AwsSetup>(&command)) {
    if (faction != Faction::aws || aws_home || !preferred_corner(choice->home))
      return false;
    for (const auto &node : map.nodes) {
      if (node.id == choice->home || map.link_is_open(choice->home, node.id))
        candidate[node_index(node.id)].processes[player] = 2;
    }
    aws_home = choice->home;
  } else if (const auto *choice = std::get_if<BearsSetup>(&command)) {
    if (!place_bears(actor, *choice, map))
      return false;
  } else if (const auto *choice = std::get_if<CrowdStrikeSetup>(&command)) {
    if (faction != Faction::crowdstrike || crowdstrike ||
        !map.opposite_corner(choice->home) || choice->home == choice->post ||
        node_index(choice->post) >= map.nodes.size() ||
        (microsoft && (microsoft->headquarters == choice->home ||
                       microsoft->headquarters == choice->post)))
      return false;
    candidate[node_index(choice->home)].processes[player] = 4;
    candidate[node_index(choice->post)].processes[player] = 2;
    crowdstrike = *choice;
  } else if (const auto *choice = std::get_if<SpaceXSetup>(&command)) {
    if (faction != Faction::spacex || spacex_home ||
        !map.touches_backbone(choice->home) ||
        (microsoft && microsoft->headquarters == choice->home))
      return false;
    candidate[node_index(choice->home)].processes[player] = 5;
    spacex_home = choice->home;
  } else if (const auto *choice = std::get_if<ScaleSetup>(&command)) {
    if (faction != Faction::scale || scale || !preferred_corner(choice->home) ||
        !map.edge(choice->site) ||
        !map.link_is_open(choice->home, choice->site) ||
        (microsoft && microsoft->headquarters == choice->site))
      return false;
    candidate[node_index(choice->home)].processes[player] = 4;
    candidate[node_index(choice->site)].processes[player] = 4;
    scale = *choice;
  } else if (const auto *choice = std::get_if<SwarmSetup>(&command)) {
    if (faction != Faction::swarm || swarm_home ||
        !preferred_corner(choice->home) ||
        !place_service(candidate, choice->home,
                       {actor, ServiceType::gpu_cluster}, map))
      return false;
    candidate[node_index(choice->home)].processes[player] = 4;
    swarm_home = choice->home;
  } else if (const auto *choice = std::get_if<BotnetSetup>(&command)) {
    if (!place_botnet(actor, *choice, candidate, map, false))
      return false;
  } else if (const auto *choice = std::get_if<AttSetup>(&command)) {
    if (!place_att(actor, *choice, candidate, map))
      return false;
  } else {
    if (!std::holds_alternative<GnuSetup>(command) || faction != Faction::gnu ||
        gnu)
      return false;
    gnu = true;
  }
  board = candidate;
  const auto ready = [&](Seat seat) {
    const auto assigned = faction_for(seat);
    return (assigned == Faction::microsoft && microsoft) ||
           (assigned == Faction::ibm && ibm) ||
           (assigned == Faction::gnu && gnu) ||
           (worm_faction(assigned) && worm_ready[seat_index(seat)]) ||
           (assigned == Faction::virus && virus) ||
           (assigned == Faction::aws && aws_home) ||
           (assigned == Faction::att && att) ||
           (assigned == Faction::botnet && botnet) ||
           (assigned == Faction::swarm && swarm_home) ||
           (assigned == Faction::scale && scale) ||
           (assigned == Faction::spacex && spacex_home) ||
           (assigned == Faction::crowdstrike && crowdstrike) ||
           (assigned == Faction::bears && bears);
  };
  waiting = std::ranges::all_of(order.participating(), ready)
                ? std::nullopt
                : std::optional{order.next(actor)};
  return true;
}

void StandardSetup::set_operator(IbmOperator system_operator) {
  ibm->system_operator = system_operator;
  system_jobs = operator_jobs.at(static_cast<std::size_t>(system_operator));
}

std::optional<IbmOperator> parse_operator(std::string_view name) {
  const auto found = std::ranges::find(operator_names, name);
  if (found == operator_names.end())
    return std::nullopt;
  return static_cast<IbmOperator>(found - operator_names.begin());
}

std::string_view operator_name(IbmOperator system_operator) {
  return operator_names.at(static_cast<std::size_t>(system_operator));
}

std::string_view job_name(JobColumn job) {
  constexpr std::array<std::string_view, 4> names{"Recruit", "Move", "Battle",
                                                  "Build"};
  return names.at(static_cast<std::size_t>(job));
}

std::size_t process_reserve(const CampusBoard &board, Seat seat,
                            Faction faction) {
  const auto index = seat_index(seat);
  std::size_t reserve =
      faction == Faction::microsoft ? 25
      : (faction == Faction::att || faction == Faction::botnet ||
         faction == Faction::scale)
          ? 15
          : 20;
  if (faction == Faction::bears)
    reserve = 10;
  for (const auto &node : board)
    reserve -= node.processes[index];
  return reserve;
}

}  // namespace sudo_game
