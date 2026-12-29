#pragma once

#include "decks/cards.hpp"
#include "maps/campus.hpp"

#include <span>
#include <vector>

namespace sudo_game {

enum class WormProfile {
  thief,
  recycler,
  ranger,
  vagrant,
  arbiter,
  saboteur,
  adventurer,
  jumper,
  ronin,
  cheat,
  gladiator,
  jailor,
};
enum class WormPack { base, att, worm, frontiers, all };
std::optional<WormPack> parse_worm_pack(std::string_view name);
std::string_view worm_pack_name(WormPack pack);
std::vector<WormProfile> worm_profiles(WormPack pack);
bool worm_pack_allows_two(WormPack pack);
enum class WormTrust { neutral, first, second, allied, hostile };

struct WormSetup {
  WormProfile profile;
  RegionId region;
  bool operator==(const WormSetup &) const = default;
};

struct WormModule {
  Module type;
  bool ready = true;
  bool damaged = false;
  bool host_module = false;
  bool starting_module = false;
  bool operator==(const WormModule &) const = default;
};

struct Subroutine {
  std::string_view name;
  std::string_view suit;
  std::array<Module, 2> cost;
  bool operator==(const Subroutine &) const = default;
};

struct WormView {
  std::optional<WormSetup> setup;
  std::optional<CampusLocation> pawn;
  std::vector<WormModule> modules;
  std::vector<Subroutine> market;
  std::vector<Subroutine> completed;
  bool refresh_pending;
  bool hopped;
  WormTrust trust = WormTrust::neutral;
  SeatArray<WormTrust> relationships{};
  std::size_t damage_required = 0;
  std::size_t trim_required = 0;
  bool operator==(const WormView &) const = default;
};

std::optional<WormProfile> parse_worm_profile(std::string_view name);
std::string_view worm_profile_name(WormProfile profile);
std::span<const Module> worm_starting_modules(WormProfile profile);

}  // namespace sudo_game
