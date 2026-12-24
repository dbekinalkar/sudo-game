#include "standard_setup.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

constexpr std::array<ServiceType, 3> microsoft_services{
    ServiceType::license_server, ServiceType::build_server,
    ServiceType::windows_update};

constexpr std::array<std::string_view, 4> operator_names{
    "compiler", "provisioning", "strike", "salvage"};

constexpr std::array<std::array<JobColumn, 2>, 4> operator_jobs{{
    {JobColumn::recruit, JobColumn::move},
    {JobColumn::recruit, JobColumn::battle},
    {JobColumn::move, JobColumn::battle},
    {JobColumn::move, JobColumn::build},
}};

std::optional<NodeId> opposite_corner(NodeId node) {
  switch (node) {
  case NodeId::a1:
    return NodeId::d3;
  case NodeId::d3:
    return NodeId::a1;
  case NodeId::d1:
    return NodeId::a3;
  case NodeId::a3:
    return NodeId::d1;
  default:
    return std::nullopt;
  }
}

bool place_service(CampusBoard &board, NodeId node, Service service) {
  auto &slots = board[node_index(node)].slots;
  const auto legal_slots =
      std::span(slots).first(campus_node(node).expansion_slots);
  const auto open = std::ranges::find_if(legal_slots, [](const auto &slot) {
    return std::holds_alternative<std::monostate>(slot);
  });
  if (open == legal_slots.end())
    return false;
  *open = service;
  return true;
}

}  // namespace

bool StandardSetup::apply(Seat actor, const SetupCommand &command,
                          CampusBoard &board) {
  if (waiting != actor)
    return false;
  auto candidate = board;
  if (const auto *choice = std::get_if<MicrosoftSetup>(&command)) {
    const auto opposite = opposite_corner(choice->headquarters);
    if (actor != Seat::one || microsoft || !opposite ||
        (virus && virus->home != opposite))
      return false;
    for (std::size_t index = 0; index < microsoft_services.size(); ++index) {
      const auto node = choice->services[index];
      if ((node != choice->headquarters &&
           !campus_link_is_open(choice->headquarters, node)) ||
          !place_service(candidate, node, {actor, microsoft_services[index]})) {
        return false;
      }
    }
    for (const auto &node : campus_nodes()) {
      if (node.id != *opposite)
        ++candidate[node_index(node.id)].processes[0];
    }
    microsoft = *choice;
    for (const auto service : microsoft_services) {
      service_tracks[static_cast<std::size_t>(service)] = 5;
    }
  } else if (const auto *ibm_choice = std::get_if<IbmSetup>(&command)) {
    const auto index = static_cast<std::size_t>(ibm_choice->system_operator);
    if (actor != Seat::two || ibm || gnu || worm || virus ||
        index >= operator_jobs.size() || !opposite_corner(ibm_choice->home) ||
        (microsoft &&
         opposite_corner(microsoft->headquarters) != ibm_choice->home) ||
        !place_service(candidate, ibm_choice->home,
                       {actor, ServiceType::mainframe})) {
      return false;
    }
    candidate[node_index(ibm_choice->home)].processes[1] = 6;
    ibm = *ibm_choice;
    set_operator(ibm_choice->system_operator);
    service_tracks[static_cast<std::size_t>(ServiceType::mainframe)] = 6;
  } else if (const auto *choice = std::get_if<WormSetup>(&command)) {
    if (actor != Seat::two || ibm || gnu || worm || virus ||
        static_cast<std::size_t>(choice->profile) >
            static_cast<std::size_t>(WormProfile::ranger) ||
        static_cast<std::size_t>(choice->region) >=
            static_cast<std::size_t>(RegionId::count))
      return false;
    worm = true;
  } else if (const auto *choice = std::get_if<VirusSetup>(&command)) {
    if (actor != Seat::two || ibm || gnu || worm || virus ||
        !opposite_corner(choice->home) ||
        static_cast<std::size_t>(choice->target) >
            static_cast<std::size_t>(VirusSuit::network) ||
        (microsoft &&
         opposite_corner(microsoft->headquarters) != choice->home) ||
        !place_service(candidate, choice->home,
                       {actor, ServiceType::infected_host}))
      return false;
    candidate[node_index(choice->home)].processes[1] = 4;
    for (const auto &node : campus_nodes()) {
      if (campus_link_is_open(choice->home, node.id))
        candidate[node_index(node.id)].processes[1] = 1;
    }
    virus = *choice;
  } else {
    if (actor != Seat::two || ibm || gnu || worm || virus)
      return false;
    gnu = true;
  }
  board = candidate;
  waiting = microsoft && (ibm || gnu || worm || virus)
                ? std::nullopt
                : std::optional{opponent(actor)};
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

std::size_t process_reserve(const CampusBoard &board, Seat seat) {
  const auto index = seat_index(seat);
  std::size_t reserve = seat == Seat::one ? 25 : 20;
  for (const auto &node : board)
    reserve -= node.processes[index];
  return reserve;
}

}  // namespace sudo_game
