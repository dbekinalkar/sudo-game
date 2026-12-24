#pragma once

#include <cstdint>

namespace sudo_game {

enum class MatchMode;

void run_server(std::uint16_t port, std::uint32_t seed, MatchMode mode);
void run_client(std::uint16_t port, bool terminal);

}  // namespace sudo_game
