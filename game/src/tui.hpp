#pragma once

#include "match.hpp"

#include <functional>
#include <string>

namespace sudo_game {

std::string render_terminal(const PlayerView &view, std::string_view log,
                            bool controls_history);
void run_terminal(const std::function<std::string(std::string_view)> &request,
                  bool local);
void run_local_terminal(std::uint32_t seed, MatchMode mode, MapKind map,
                        OutageLayout outage);

}  // namespace sudo_game
