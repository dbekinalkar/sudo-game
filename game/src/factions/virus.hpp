#pragma once

#include "decks/cards.hpp"
#include "maps/campus.hpp"

#include <vector>

namespace sudo_game {

enum class VirusSuit { compute, storage, network };
inline constexpr std::array<std::size_t, 5> virus_host_points{0, 2, 2, 3, 4};

struct VirusSetup {
  NodeId home;
  VirusSuit target;
  bool operator==(const VirusSetup &) const = default;
};

struct VirusView {
  VirusSuit target = VirusSuit::compute;
  bool exposed = false;
  bool sync_drew = false;
  std::size_t samples = 0;
  std::size_t reserve = 25;
  std::array<std::size_t, 3> hosts{};
  std::vector<Card> log;
  std::vector<Card> revealed;
  bool operator==(const VirusView &) const = default;
};

std::optional<VirusSuit> parse_virus_suit(std::string_view name);
std::string_view virus_suit_name(VirusSuit suit);

}  // namespace sudo_game
