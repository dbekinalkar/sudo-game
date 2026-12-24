#pragma once

#include "match.hpp"

#include <string>

namespace sudo_game {

std::string handle_request(MatchSession &match, Seat viewer, Revision expected,
                           bool controls_history, std::string_view input);
std::string_view cli_help();
void run_local(std::uint32_t seed, MatchMode mode, MapKind map,
               OutageLayout outage);

}  // namespace sudo_game
