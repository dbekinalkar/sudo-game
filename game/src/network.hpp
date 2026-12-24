#pragma once

#include <cstdint>

namespace sudo_game {

enum class MatchMode;
enum class MapKind;

void run_server(std::uint16_t port, std::uint32_t seed, MatchMode mode,
                MapKind map);
void run_client(std::uint16_t port, bool terminal);

}  // namespace sudo_game
