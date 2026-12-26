#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace sudo_game {

using CardId = std::uint16_t;
enum class DeckKind { base, extensions, automation };
enum class Monopoly { superuser, compute, storage, network, global_coverage };

enum class Module {
  network_interface,
  ram,
  debugger,
  compiler,
  exploit,
  cpu,
  cache,
  scanner,
  count
};

constexpr std::size_t module_index(Module module) {
  return static_cast<std::size_t>(module);
}

using ModuleCounts = std::array<std::size_t, module_index(Module::count)>;

struct ModuleRecipe {
  Module module;
  std::string_view cost_suit;
  std::size_t cost;
  std::size_t points;
  bool operator==(const ModuleRecipe &) const = default;
};

enum class Effect {
  firewall,
  data_synchronization,
  brute_force,
  process_migration,
  packet_sniffer,
  cron_job,
  compute_failure,
  data_corruption,
  network_outage,
  root_privileges,
  intrusion_prevention,
  sandbox,
  data_exfiltration,
  garbage_collection,
  privilege_escalation,
  free_trial,
  optimizing_compiler,
  package_registry,
  vpn,
  overlay_network,
  compute_exploit,
  storage_exploit,
  network_exploit,
  zero_day,
  peer_exchange,
  data_broker,
  backbone_telemetry,
  interrupt_handler,
  remote_execution,
  virtual_lan,
  speculative_execution,
  process_fork,
  package_theft,
  access_control_list,
  process_hijacking,
  worker,
  build_automation,
  aggressive_execution,
  watchdog,
  rapid_deployment,
  exception_handler,
  dynamic_linking,
  privilege_claim,
  crash_dumps,
  remote_orchestration,
  batch_processing,
  retry_attack,
  follow_up_execution,
  pipeline,
  abstraction,
  sudo_override,
  spectrum_allocation,
  spectrum_dispute,
  trade_in,
  roaming,
  onboard_processing,
  beamforming,
  phased_array,
  onboard_storage,
  ground_relay,
  user_terminal,
  downlink,
};

struct EffectRecipe {
  Effect effect;
  std::array<std::string_view, 4> icons;
  bool persistent = true;
  bool operator==(const EffectRecipe &) const = default;
};

struct CardFace {
  std::string_view name;
  std::string_view suit;
  bool interrupt = false;
  bool operator==(const CardFace &) const = default;
};

struct Card {
  CardId id;
  CardFace face;
  std::optional<ModuleRecipe> recipe;
  std::optional<EffectRecipe> effect;
  std::optional<Monopoly> monopoly = std::nullopt;
  bool operator==(const Card &) const = default;
};

std::span<const Card> two_player_base_deck();
std::span<const Card> two_player_deck(DeckKind kind);
std::span<const Card> deck_for_players(DeckKind kind, std::size_t players);
std::optional<DeckKind> parse_deck_kind(std::string_view name);
std::string_view deck_name(DeckKind kind);
Card base_card(CardId id);
Card card_by_id(CardId id);
std::span<const Card> orbital_cards();
inline constexpr CardId orbital_interrupt_card = 165;
std::string_view module_name(Module module);
ModuleCounts starting_module_market();

}  // namespace sudo_game
