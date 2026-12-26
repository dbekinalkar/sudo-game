#include "cards.hpp"

#include <algorithm>
#include <array>

namespace sudo_game {
namespace {

struct CardDefinition {
  std::string_view name;
  std::string_view suit;
  int copies;
  bool interrupt = false;
  std::optional<ModuleRecipe> recipe = std::nullopt;
  std::optional<EffectRecipe> effect = std::nullopt;
};

// Base deck in design/game/DECKS.md, with the two-player Monopoly filter from
// Law 5.1.3.
constexpr std::array base_definitions{
    CardDefinition{"SSH", "Network", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
    CardDefinition{"Kernel Interrupt", "Root", 2, true},
    CardDefinition{"Compute Interrupt", "Compute", 1, true},
    CardDefinition{"Storage Interrupt", "Storage", 1, true},
    CardDefinition{"Network Interrupt", "Network", 1, true},
    CardDefinition{"GCC", "Compute", 1, false,
                   ModuleRecipe{Module::compiler, "Compute", 1, 2}},
    CardDefinition{"Firewall",
                   "Root",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::firewall, {"Compute"}}},
    CardDefinition{"Exploit Database", "Root", 1, false,
                   ModuleRecipe{Module::exploit, "Compute", 2, 2}},
    CardDefinition{"Data Exchange", "Network", 1, false,
                   ModuleRecipe{Module::cache, "Network", 2, 3}},
    CardDefinition{
        "Data Synchronization",
        "Network",
        2,
        false,
        {},
        EffectRecipe{Effect::data_synchronization, {"Network", "Network"}}},
    CardDefinition{"Memory Expansion", "Root", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{"Brute Force",
                   "Root",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::brute_force, {"Compute", "Compute"}}},
    CardDefinition{
        "Process Migration",
        "Network",
        2,
        false,
        {},
        EffectRecipe{Effect::process_migration, {"Network", "Network"}}},
    CardDefinition{"Packet Sniffer",
                   "Storage",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::packet_sniffer, {"Storage"}}},
    CardDefinition{"Cron Job",
                   "Network",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::cron_job, {"Network", "Network"}}},
    CardDefinition{"GDB", "Root", 1, false,
                   ModuleRecipe{Module::debugger, "Compute", 1, 1}},
    CardDefinition{"GDB", "Storage", 1, false,
                   ModuleRecipe{Module::debugger, "Compute", 1, 1}},
    CardDefinition{"Compute Failure",
                   "Compute",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::compute_failure,
                                {"Compute", "Compute", "Compute"},
                                false}},
    CardDefinition{"Data Corruption",
                   "Storage",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::data_corruption,
                                {"Storage", "Storage", "Storage"},
                                false}},
    CardDefinition{"Network Outage",
                   "Network",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::network_outage,
                                {"Network", "Network", "Network"},
                                false}},
    CardDefinition{"Buffer Overflow", "Compute", 1, false,
                   ModuleRecipe{Module::exploit, "Compute", 2, 2}},
    CardDefinition{"SRAM", "Compute", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{"Prefetching", "Storage", 1, false,
                   ModuleRecipe{Module::cache, "Network", 2, 3}},
    CardDefinition{"DRAM", "Storage", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{"Ransomware", "Compute", 1, false,
                   ModuleRecipe{Module::cache, "Network", 2, 3}},
    CardDefinition{"CPU Upgrade", "Compute", 1, false,
                   ModuleRecipe{Module::cpu, "Storage", 1, 2}},
    CardDefinition{"CPU Upgrade", "Storage", 1, false,
                   ModuleRecipe{Module::cpu, "Storage", 1, 2}},
    CardDefinition{"CPU Upgrade", "Network", 1, false,
                   ModuleRecipe{Module::cpu, "Storage", 1, 2}},
    CardDefinition{
        "Root Privileges",
        "Root",
        1,
        false,
        {},
        EffectRecipe{Effect::root_privileges, {"Any", "Any", "Any", "Any"}}},
    CardDefinition{"Intrusion Prevention System",
                   "Root",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::intrusion_prevention, {"Storage"}}},
    CardDefinition{"Sandbox",
                   "Storage",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::sandbox, {"Storage", "Storage"}}},
    CardDefinition{"Virtual Memory", "Network", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{"Data Exfiltration",
                   "Compute",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::data_exfiltration,
                                {"Storage", "Storage", "Storage"}}},
    CardDefinition{"Shellcode", "Storage", 1, false,
                   ModuleRecipe{Module::exploit, "Compute", 2, 2}},
    CardDefinition{"Garbage Collection",
                   "Compute",
                   3,
                   false,
                   {},
                   EffectRecipe{Effect::garbage_collection,
                                {"Compute", "Storage", "Network"}}},
    CardDefinition{"Ethernet", "Compute", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
    CardDefinition{"Ethernet", "Storage", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
    CardDefinition{"TCP/IP", "Root", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
};

constexpr std::array extensions_definitions{
    CardDefinition{"SSH", "Network", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
    CardDefinition{"Kernel Interrupt", "Root", 2, true},
    CardDefinition{"Compute Interrupt", "Compute", 1, true},
    CardDefinition{"Storage Interrupt", "Storage", 1, true},
    CardDefinition{"Network Interrupt", "Network", 1, true},
    CardDefinition{"GCC", "Compute", 1, false,
                   ModuleRecipe{Module::compiler, "Compute", 1, 2}},
    CardDefinition{"Exploit Database", "Root", 1, false,
                   ModuleRecipe{Module::exploit, "Compute", 2, 2}},
    CardDefinition{"Data Exchange", "Network", 1, false,
                   ModuleRecipe{Module::cache, "Network", 2, 3}},
    CardDefinition{"Memory Expansion", "Root", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{
        "VPN", "Root", 1, false, {}, EffectRecipe{Effect::vpn, {"Any", "Any"}}},
    CardDefinition{"Free Trial",
                   "Network",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::free_trial, {"Network"}}},
    CardDefinition{"Crash Dumps",
                   "Network",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::crash_dumps, {"Network", "Network"}}},
    CardDefinition{"Privilege Escalation",
                   "Root",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::privilege_escalation, {"Any", "Any"}}},
    CardDefinition{"GDB", "Root", 1, false,
                   ModuleRecipe{Module::debugger, "Compute", 1, 1}},
    CardDefinition{"GDB", "Storage", 1, false,
                   ModuleRecipe{Module::debugger, "Compute", 1, 1}},
    CardDefinition{
        "Batch Processing",
        "Root",
        1,
        false,
        {},
        EffectRecipe{Effect::batch_processing, {"Compute", "Compute"}}},
    CardDefinition{"Remote Code Execution",
                   "Compute",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::remote_execution, {"Compute"}}},
    CardDefinition{"CPU Exploit",
                   "Compute",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::compute_exploit, {"Compute"}}},
    CardDefinition{"Buffer Overflow", "Compute", 1, false,
                   ModuleRecipe{Module::exploit, "Compute", 2, 2}},
    CardDefinition{"SRAM", "Compute", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{
        "Interrupt Handler",
        "Compute",
        2,
        false,
        {},
        EffectRecipe{Effect::interrupt_handler, {"Compute", "Compute"}}},
    CardDefinition{"Prefetching", "Storage", 1, false,
                   ModuleRecipe{Module::cache, "Network", 2, 3}},
    CardDefinition{"Dynamic Linking",
                   "Storage",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::dynamic_linking, {"Storage"}}},
    CardDefinition{
        "Optimizing Compiler",
        "Storage",
        1,
        false,
        {},
        EffectRecipe{Effect::optimizing_compiler, {"Storage", "Storage"}}},
    CardDefinition{"Memory Exploit",
                   "Storage",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::storage_exploit, {"Storage"}}},
    CardDefinition{"DRAM", "Storage", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{
        "Package Registry",
        "Storage",
        1,
        false,
        {},
        EffectRecipe{Effect::package_registry, {"Storage", "Storage"}}},
    CardDefinition{
        "Process Hijacking",
        "Compute",
        1,
        false,
        {},
        EffectRecipe{Effect::process_hijacking, {"Any", "Any", "Any"}}},
    CardDefinition{"Ransomware", "Compute", 1, false,
                   ModuleRecipe{Module::cache, "Network", 2, 3}},
    CardDefinition{"Protocol Exploit",
                   "Network",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::network_exploit, {"Network"}}},
    CardDefinition{"CPU Upgrade", "Compute", 1, false,
                   ModuleRecipe{Module::cpu, "Storage", 1, 2}},
    CardDefinition{"CPU Upgrade", "Storage", 1, false,
                   ModuleRecipe{Module::cpu, "Storage", 1, 2}},
    CardDefinition{"CPU Upgrade", "Network", 1, false,
                   ModuleRecipe{Module::cpu, "Storage", 1, 2}},
    CardDefinition{"Zero-Day Exploit",
                   "Root",
                   3,
                   false,
                   {},
                   EffectRecipe{Effect::zero_day, {"Any"}}},
    CardDefinition{"Virtual Memory", "Network", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{"Access Control List",
                   "Root",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::access_control_list,
                                {"Compute", "Storage", "Network"}}},
    CardDefinition{"Peer-to-Peer Exchange",
                   "Network",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::peer_exchange, {"Network"}}},
    CardDefinition{"Shellcode", "Storage", 1, false,
                   ModuleRecipe{Module::exploit, "Compute", 2, 2}},
    CardDefinition{"Ethernet", "Compute", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
    CardDefinition{"Ethernet", "Storage", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
    CardDefinition{"Overlay Network",
                   "Network",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::overlay_network, {"Network"}}},
    CardDefinition{"TCP/IP", "Root", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
};

constexpr std::array automation_definitions{
    CardDefinition{"SSH", "Network", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
    CardDefinition{"Kernel Interrupt", "Root", 2, true},
    CardDefinition{"Compute Interrupt", "Compute", 1, true},
    CardDefinition{"Storage Interrupt", "Storage", 1, true},
    CardDefinition{"Network Interrupt", "Network", 1, true},
    CardDefinition{"GCC", "Compute", 1, false,
                   ModuleRecipe{Module::compiler, "Compute", 1, 2}},
    CardDefinition{"Build Automation",
                   "Compute",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::build_automation, {"Compute"}}},
    CardDefinition{"Exploit Database", "Root", 1, false,
                   ModuleRecipe{Module::exploit, "Compute", 2, 2}},
    CardDefinition{"Data Exchange", "Network", 1, false,
                   ModuleRecipe{Module::cache, "Network", 2, 3}},
    CardDefinition{"Memory Expansion", "Root", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{"Aggressive Execution",
                   "Compute",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::aggressive_execution, {"Compute"}}},
    CardDefinition{"Privilege Claim",
                   "Storage",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::privilege_claim, {"Storage"}}},
    CardDefinition{"GDB", "Root", 1, false,
                   ModuleRecipe{Module::debugger, "Compute", 1, 1}},
    CardDefinition{"GDB", "Storage", 1, false,
                   ModuleRecipe{Module::debugger, "Compute", 1, 1}},
    CardDefinition{"Process Fork",
                   "Root",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::process_fork, {"Any", "Any"}, false}},
    CardDefinition{"Compute Worker",
                   "Compute",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::worker, {"Compute"}}},
    CardDefinition{"Buffer Overflow", "Compute", 1, false,
                   ModuleRecipe{Module::exploit, "Compute", 2, 2}},
    CardDefinition{"Compute Abstraction",
                   "Compute",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::abstraction, {"Compute", "Any"}}},
    CardDefinition{"Storage Abstraction",
                   "Storage",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::abstraction, {"Storage", "Any"}}},
    CardDefinition{"Network Abstraction",
                   "Network",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::abstraction, {"Network", "Any"}}},
    CardDefinition{"SRAM", "Compute", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{"Virtual LAN",
                   "Network",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::virtual_lan, {"Network", "Any"}}},
    CardDefinition{"Prefetching", "Storage", 1, false,
                   ModuleRecipe{Module::cache, "Network", 2, 3}},
    CardDefinition{"Watchdog",
                   "Network",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::watchdog, {"Network", "Any"}}},
    CardDefinition{"Exception Handler",
                   "Storage",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::exception_handler, {"Storage"}}},
    CardDefinition{"Storage Worker",
                   "Storage",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::worker, {"Storage"}}},
    CardDefinition{"DRAM", "Storage", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{"Ransomware", "Compute", 1, false,
                   ModuleRecipe{Module::cache, "Network", 2, 3}},
    CardDefinition{"Network Worker",
                   "Network",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::worker, {"Network"}}},
    CardDefinition{"Follow-up Execution",
                   "Storage",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::follow_up_execution, {"Storage"}}},
    CardDefinition{
        "Backbone Telemetry",
        "Network",
        1,
        false,
        {},
        EffectRecipe{Effect::backbone_telemetry, {"Network", "Any"}}},
    CardDefinition{"CPU Upgrade", "Compute", 1, false,
                   ModuleRecipe{Module::cpu, "Storage", 1, 2}},
    CardDefinition{"CPU Upgrade", "Storage", 1, false,
                   ModuleRecipe{Module::cpu, "Storage", 1, 2}},
    CardDefinition{"CPU Upgrade", "Network", 1, false,
                   ModuleRecipe{Module::cpu, "Storage", 1, 2}},
    CardDefinition{"Remote Orchestration",
                   "Root",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::remote_orchestration, {"Any", "Any"}}},
    CardDefinition{"sudo",
                   "Root",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::sudo_override, {"Any", "Any"}}},
    CardDefinition{"Data Broker",
                   "Root",
                   2,
                   false,
                   {},
                   EffectRecipe{Effect::data_broker, {"Any"}}},
    CardDefinition{"Virtual Memory", "Network", 1, false,
                   ModuleRecipe{Module::ram, "Storage", 1, 1}},
    CardDefinition{"Package Theft",
                   "Root",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::package_theft, {"Any"}, false}},
    CardDefinition{"Retry Attack",
                   "Network",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::retry_attack, {"Network"}}},
    CardDefinition{"Pipeline",
                   "Compute",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::pipeline, {"Compute"}}},
    CardDefinition{"Shellcode", "Storage", 1, false,
                   ModuleRecipe{Module::exploit, "Compute", 2, 2}},
    CardDefinition{"Rapid Deployment",
                   "Compute",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::rapid_deployment, {"Compute", "Any"}}},
    CardDefinition{"Speculative Execution",
                   "Network",
                   1,
                   false,
                   {},
                   EffectRecipe{Effect::speculative_execution, {"Network"}}},
    CardDefinition{"Ethernet", "Compute", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
    CardDefinition{"Ethernet", "Storage", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
    CardDefinition{"TCP/IP", "Root", 1, false,
                   ModuleRecipe{Module::network_interface, "Network", 1, 1}},
};
template <typename Definitions>
constexpr std::array<Card, 50> make_deck(const Definitions &definitions,
                                         CardId first) {
  std::array<Card, 50> cards{};
  CardId id = first;
  for (const auto &definition : definitions) {
    for (int copy = 0; copy < definition.copies; ++copy) {
      cards.at(id - first) =
          Card{id,
               {definition.name, definition.suit, definition.interrupt},
               definition.recipe,
               definition.effect};
      ++id;
    }
  }
  if (id != first + cards.size())
    throw "Invalid two-player deck count";
  return cards;
}

constexpr auto base = make_deck(base_definitions, 1);
constexpr auto extensions = make_deck(extensions_definitions, 51);
constexpr auto automation = make_deck(automation_definitions, 101);
constexpr CardId first_monopoly = 151;
constexpr std::size_t monopoly_count = 4;

constexpr std::array<Card, 54>
with_monopolies(const std::array<Card, 50> &cards, CardId first) {
  std::array<Card, 54> result{};
  std::ranges::copy(cards, result.begin());
  result[50] = Card{first, {"Superuser", "Root"}, {}, {}, Monopoly::superuser};
  result[51] = Card{static_cast<CardId>(first + 1),
                    {"Compute Monopoly", "Compute"},
                    {},
                    {},
                    Monopoly::compute};
  result[52] = Card{static_cast<CardId>(first + 2),
                    {"Storage Monopoly", "Storage"},
                    {},
                    {},
                    Monopoly::storage};
  result[53] = Card{static_cast<CardId>(first + 3),
                    {"Network Monopoly", "Network"},
                    {},
                    {},
                    Monopoly::network};
  return result;
}

constexpr std::array full_decks{
    with_monopolies(base, first_monopoly),
    with_monopolies(extensions, first_monopoly + monopoly_count),
    with_monopolies(automation, first_monopoly + 2 * monopoly_count),
};
constexpr std::array<std::string_view, 3> deck_names{"base", "extensions",
                                                     "automation"};

constexpr CardId first_orbital = first_monopoly + 3 * monopoly_count;

constexpr Card orbit(CardId id, std::string_view name, Effect effect,
                     std::array<std::string_view, 4> icons,
                     bool persistent = true) {
  return {id, {name, "Orbital"}, {}, EffectRecipe{effect, icons, persistent}};
}

constexpr std::array orbital{
    orbit(first_orbital, "Spectrum Allocation", Effect::spectrum_allocation,
          {"Orbital", "Any"}),
    orbit(first_orbital + 1, "Spectrum Dispute", Effect::spectrum_dispute,
          {"Orbital"}, false),
    Card{
        orbital_interrupt_card, {"Orbital Interrupt", "Orbital", true}, {}, {}},
    orbit(first_orbital + 3, "Trade-In", Effect::trade_in, {"Any", "Any"},
          false),
    orbit(first_orbital + 4, "Roaming", Effect::roaming, {"Orbital", "Any"}),
    Card{first_orbital + 5,
         {"Global Coverage", "Orbital"},
         {},
         {},
         Monopoly::global_coverage},
    orbit(first_orbital + 6, "Onboard Processing", Effect::onboard_processing,
          {"Compute"}),
    orbit(first_orbital + 7, "Beamforming", Effect::beamforming, {"Orbital"}),
    orbit(first_orbital + 8, "Phased Array", Effect::phased_array, {"Orbital"},
          false),
    orbit(first_orbital + 9, "Phased Array", Effect::phased_array, {"Orbital"},
          false),
    orbit(first_orbital + 10, "Onboard Storage", Effect::onboard_storage,
          {"Storage"}),
    orbit(first_orbital + 11, "Ground Relay", Effect::ground_relay,
          {"Network"}),
    orbit(first_orbital + 12, "User Terminal", Effect::user_terminal,
          {"Orbital"}, false),
    orbit(first_orbital + 13, "Downlink", Effect::downlink, {"Any"}, false),
};

}  // namespace

std::optional<DeckKind> parse_deck_kind(std::string_view name) {
  for (std::size_t index = 0; index < deck_names.size(); ++index) {
    if (name == deck_names[index])
      return static_cast<DeckKind>(index);
  }
  return std::nullopt;
}

std::string_view deck_name(DeckKind kind) {
  return deck_names.at(static_cast<std::size_t>(kind));
}

std::span<const Card> two_player_base_deck() {
  return base;
}

std::span<const Card> two_player_deck(DeckKind kind) {
  switch (kind) {
  case DeckKind::base:
    return base;
  case DeckKind::extensions:
    return extensions;
  case DeckKind::automation:
    return automation;
  }
  return {};
}

std::span<const Card> deck_for_players(DeckKind kind, std::size_t players) {
  if (players <= 2)
    return two_player_deck(kind);
  return full_decks.at(static_cast<std::size_t>(kind));
}

Card base_card(CardId id) {
  return base.at(id - 1);
}

Card card_by_id(CardId id) {
  if (id <= 50)
    return base_card(id);
  if (id <= 100)
    return extensions.at(id - 51);
  if (id < first_monopoly)
    return automation.at(id - 101);
  if (id >= first_orbital)
    return orbital.at(id - first_orbital);
  const auto offset = id - first_monopoly;
  return full_decks.at(offset / monopoly_count)
      .at(automation.size() + offset % monopoly_count);
}

std::span<const Card> orbital_cards() {
  return orbital;
}

std::string_view module_name(Module module) {
  constexpr std::array<std::string_view, module_index(Module::count)> names{
      "Network Interface", "RAM", "Debugger",   "Compiler",
      "Exploit",           "CPU", "Data Cache", "Scanner"};
  return names.at(module_index(module));
}

ModuleCounts starting_module_market() {
  return {2, 2, 1, 1, 2, 2, 2};
}

}  // namespace sudo_game
