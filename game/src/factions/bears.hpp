#pragma once

#include "decks/cards.hpp"
#include "maps/campus.hpp"

namespace sudo_game {

enum class CellProfile {
  thief,
  builder,
  ranger,
  vagrant,
  arbiter,
  scoundrel,
  adventurer,
  runner,
  ronin,
  cheat,
  gladiator,
  shield,
};

struct CellProfileRule {
  std::string_view name;
  std::array<Module, 2> starting_modules;
  std::string_view ability;
};

inline constexpr std::array<CellProfileRule, 12> cell_profiles{{
    {"Thief", {Module::network_interface, Module::ram}, "Move after Acquire."},
    {"Builder", {Module::ram, Module::compiler}, "Draw after Bootstrap."},
    {"Ranger",
     {Module::exploit, Module::debugger},
     "Use any module once per turn for Assault, Skirmish, or Escape."},
    {"Vagrant",
     {Module::cpu, Module::cache},
     "Use any module once per turn for Mobilize, Cache, or Bootstrap."},
    {"Arbiter",
     {Module::exploit, Module::cache},
     "During Assault, take an extra hit to deal an extra hit."},
    {"Scoundrel",
     {Module::debugger, Module::cpu},
     "Skirmish from a node without ignoring a hit."},
    {"Adventurer",
     {Module::compiler, Module::cache},
     "Draw when you place Persistence at an abandoned host."},
    {"Runner",
     {Module::network_interface, Module::debugger},
     "Dash up to three times."},
    {"Ronin",
     {Module::network_interface, Module::exploit},
     "Move before an Assault."},
    {"Cheat",
     {Module::network_interface, Module::cpu},
     "Flip two modules for any module action."},
    {"Gladiator",
     {Module::exploit, Module::compiler},
     "Draw at the start of Assault."},
    {"Shield",
     {Module::debugger, Module::ram},
     "During Escape, deal one less hit to ignore one rolled hit."},
}};

struct BearsSetup {
  std::array<CellProfile, 3> profiles;
  std::array<RegionId, 3> regions;
  bool operator==(const BearsSetup &) const = default;
};

enum class BearsOperation {
  dash,
  assault,
  skirmish,
  escape,
  mobilize,
  cache,
  bootstrap
};
enum class BearsSyncStep { recruit, reset, release, cleanup };

struct ReadyBearsCell {
  std::size_t cell;
  std::optional<RegionId> region;
};

struct BearsMove {
  CampusLocation destination;
  std::size_t operators;
};

struct BearsBattle {
  std::optional<Seat> defender;
  std::optional<RegionId> escape;
};

struct BearsAcquireModule {
  Seat owner;
  Module module;
};

struct StartBearsOperation {
  BearsOperation operation;
  std::vector<std::size_t> payments;
};

struct FinishBearsOperation {};

struct BearsRecruit {
  NodeId node;
  CardId card;
};

struct ChooseAssetRelease {
  Seat owner;
};

struct ReleaseBearsAssets {
  std::optional<NodeId> destination;
};

struct ResolveBearsDisperse {
  RegionId region;
};

struct ChooseBearsCapture {
  RegionId region;
};

struct ChooseBearsBattleAbility {
  bool use;
};

struct BearsCell {
  CellProfile profile;
  std::optional<CampusLocation> site;
  bool ready = true;
  bool operator==(const BearsCell &) const = default;
};

struct ArsenalModule {
  Module type;
  bool ready = true;
  bool operator==(const ArsenalModule &) const = default;
};

struct BearsAsset {
  Seat owner;
  RegionId region;
  bool operator==(const BearsAsset &) const = default;
};

struct BearsView {
  std::array<BearsCell, 3> cells{};
  std::optional<std::size_t> active;
  std::array<std::size_t, static_cast<std::size_t>(RegionId::count)>
      operators{};
  std::array<bool, campus_node_count> persistence{};
  std::array<bool, campus_node_count> activated{};
  std::array<bool, campus_node_count> recruited{};
  std::vector<ArsenalModule> arsenal;
  std::vector<BearsAsset> assets;
  std::optional<BearsOperation> operation;
  std::size_t moves = 0;
  bool acquired = false;
  bool relocated = false;
  bool wildcard_used = false;
  bool after_acquire_move = false;
  bool escaped = false;
  BearsSyncStep sync = BearsSyncStep::recruit;
  std::optional<Seat> release;
  std::vector<Seat> release_candidates;
  std::optional<Seat> disperse_responder;
  std::vector<RegionId> disperse_regions;
  std::vector<RegionId> capture_regions;
  bool choosing_battle_ability = false;
  bool operator==(const BearsView &) const = default;
};

std::optional<CellProfile> parse_cell_profile(std::string_view name);

}  // namespace sudo_game
