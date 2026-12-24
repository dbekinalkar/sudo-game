#pragma once

#include "terminal/cli.hpp"

#include <cstdint>

namespace sudo_game {

using SeatCodes = std::array<std::string, 2>;

void run_server(std::uint16_t port, MatchSession &match, const SaveMatch &save,
                const std::optional<SeatCodes> &codes = {}, bool lobby = false);
void run_client(std::uint16_t port, bool terminal);

}  // namespace sudo_game
