#pragma once

#include <cstddef>

namespace sudo_game {

enum class Seat { one, two };

constexpr std::size_t seat_index(Seat seat) {
  return static_cast<std::size_t>(seat);
}

constexpr Seat opponent(Seat seat) {
  return seat == Seat::one ? Seat::two : Seat::one;
}

}  // namespace sudo_game
