#pragma once

#include "cli.hpp"

#include <functional>
#include <string>

namespace sudo_game {

std::string render_terminal(const PlayerView &view, std::string_view log,
                            bool controls_history);
void run_terminal(const std::function<std::string(std::string_view)> &request,
                  bool local);
void run_local_terminal(MatchSession &match, const SaveMatch &save);

}  // namespace sudo_game
