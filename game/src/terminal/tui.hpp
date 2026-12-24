#pragma once

#include "cli.hpp"

#include <functional>
#include <string>

namespace sudo_game {

std::string render_terminal(const PlayerView &view, std::string_view log,
                            bool controls_history);
void run_terminal(const std::function<std::string(std::string_view)> &request,
                  std::size_t local_seats = 0);
void run_local_terminal(MatchSession &match, const SaveMatch &save);
bool configure_terminal_match(MatchConfiguration &configuration,
                              std::optional<std::uint32_t> &seed);

}  // namespace sudo_game
