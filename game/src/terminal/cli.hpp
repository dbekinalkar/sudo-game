#pragma once

#include "match/match.hpp"

#include <functional>
#include <string>

namespace sudo_game {

using SaveMatch = std::function<void(const MatchRecord &)>;

std::string handle_request(MatchSession &match, Seat viewer, Revision expected,
                           bool controls_history, std::string_view input,
                           const SaveMatch &save = {});
bool valid_request(MatchSession &match, Seat viewer, Revision expected,
                   std::string_view input);
std::string_view cli_help();
std::optional<Seat> parse_seat_number(std::string_view number,
                                      std::size_t players);
void run_local(MatchSession &match, std::uint32_t seed, const SaveMatch &save);

}  // namespace sudo_game
