#pragma once

#include "match/match.hpp"

#include <functional>
#include <string>

namespace sudo_game {

using SaveMatch = std::function<void(const MatchRecord &)>;

std::string handle_request(MatchSession &match, Seat viewer, Revision expected,
                           bool controls_history, std::string_view input,
                           const SaveMatch &save = {});
std::string_view cli_help();
void run_local(MatchSession &match, std::uint32_t seed, const SaveMatch &save);

}  // namespace sudo_game
