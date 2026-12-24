#include "cards.hpp"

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

// Base deck in design/DECKS.md, with the two-player Monopoly filter from
// Law 5.1.3.
constexpr std::array definitions{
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

constexpr auto deck = [] {
  std::array<Card, 50> cards{};
  CardId id = 1;
  for (const auto &definition : definitions) {
    for (int copy = 0; copy < definition.copies; ++copy) {
      cards.at(id - 1) =
          Card{id,
               {definition.name, definition.suit, definition.interrupt},
               definition.recipe,
               definition.effect};
      ++id;
    }
  }
  if (id != cards.size() + 1) {
    throw "Invalid two-player Base deck count";
  }
  return cards;
}();

}  // namespace

std::span<const Card> two_player_base_deck() {
  return deck;
}

Card base_card(CardId id) {
  return deck.at(id - 1);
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
