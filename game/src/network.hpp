#pragma once

#include <cstdint>

namespace sudo_game {

enum class MatchMode;
enum class MapKind;
struct OutageLayout;

void run_server(std::uint16_t port, std::uint32_t seed, MatchMode mode,
                MapKind map, OutageLayout outage);
void run_client(std::uint16_t port, bool terminal);

}  // namespace sudo_game
