#include "cards.hpp"

#include <array>

namespace sudo_game {
namespace {

struct CardDefinition {
  std::string_view name;
  std::string_view suit;
  int copies;
  bool interrupt = false;
};

// Base deck in design/DECKS.md, with the two-player Monopoly filter from
// Law 5.1.3.
constexpr std::array definitions{
    CardDefinition{"SSH", "Network", 1},
    CardDefinition{"Kernel Interrupt", "Root", 2, true},
    CardDefinition{"Compute Interrupt", "Compute", 1, true},
    CardDefinition{"Storage Interrupt", "Storage", 1, true},
    CardDefinition{"Network Interrupt", "Network", 1, true},
    CardDefinition{"GCC", "Compute", 1},
    CardDefinition{"Firewall", "Root", 2},
    CardDefinition{"Exploit Database", "Root", 1},
    CardDefinition{"Data Exchange", "Network", 1},
    CardDefinition{"Data Synchronization", "Network", 2},
    CardDefinition{"Memory Expansion", "Root", 1},
    CardDefinition{"Brute Force", "Root", 2},
    CardDefinition{"Process Migration", "Network", 2},
    CardDefinition{"Packet Sniffer", "Storage", 2},
    CardDefinition{"Cron Job", "Network", 2},
    CardDefinition{"GDB", "Root", 1},
    CardDefinition{"GDB", "Storage", 1},
    CardDefinition{"Compute Failure", "Compute", 1},
    CardDefinition{"Data Corruption", "Storage", 1},
    CardDefinition{"Network Outage", "Network", 1},
    CardDefinition{"Buffer Overflow", "Compute", 1},
    CardDefinition{"SRAM", "Compute", 1},
    CardDefinition{"Prefetching", "Storage", 1},
    CardDefinition{"DRAM", "Storage", 1},
    CardDefinition{"Ransomware", "Compute", 1},
    CardDefinition{"CPU Upgrade", "Compute", 1},
    CardDefinition{"CPU Upgrade", "Storage", 1},
    CardDefinition{"CPU Upgrade", "Network", 1},
    CardDefinition{"Root Privileges", "Root", 1},
    CardDefinition{"Intrusion Prevention System", "Root", 2},
    CardDefinition{"Sandbox", "Storage", 2},
    CardDefinition{"Virtual Memory", "Network", 1},
    CardDefinition{"Data Exfiltration", "Compute", 2},
    CardDefinition{"Shellcode", "Storage", 1},
    CardDefinition{"Garbage Collection", "Compute", 3},
    CardDefinition{"Ethernet", "Compute", 1},
    CardDefinition{"Ethernet", "Storage", 1},
    CardDefinition{"TCP/IP", "Root", 1},
};

constexpr auto deck = [] {
  std::array<Card, 50> cards{};
  CardId id = 1;
  for (const auto &definition : definitions) {
    for (int copy = 0; copy < definition.copies; ++copy) {
      cards.at(id - 1) =
          Card{id, {definition.name, definition.suit, definition.interrupt}};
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

}  // namespace sudo_game
