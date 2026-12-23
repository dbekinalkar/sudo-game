#pragma once

#include <cstdint>

namespace sudo_game {

void run_server(std::uint16_t port, std::uint32_t seed);
void run_client(std::uint16_t port);

}  // namespace sudo_game
