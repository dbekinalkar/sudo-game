#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace sudo_game {

using CardId = std::uint16_t;

struct CardFace {
  std::string_view name;
  std::string_view suit;
  bool interrupt = false;
  bool operator==(const CardFace &) const = default;
};

struct Card {
  CardId id;
  CardFace face;
  bool operator==(const Card &) const = default;
};

std::span<const Card> two_player_base_deck();
Card base_card(CardId id);

}  // namespace sudo_game
