#pragma once

#include <array>
#include <cstddef>
#include <span>

namespace sudo_game {

enum class Seat { one, two, three, four };
constexpr std::size_t max_seats = 4;
template <typename T> using SeatArray = std::array<T, max_seats>;
using SeatCounts = SeatArray<std::size_t>;

constexpr std::size_t seat_index(Seat seat) {
  return static_cast<std::size_t>(seat);
}

constexpr Seat opponent(Seat seat) {
  return seat == Seat::one ? Seat::two : Seat::one;
}

struct SeatOrder {
  SeatArray<Seat> seats{Seat::one, Seat::two, Seat::three, Seat::four};
  std::size_t count = 2;

  std::span<const Seat> participating() const {
    return std::span{seats}.first(count);
  }

  Seat next(Seat current) const {
    for (std::size_t index = 0; index < count; ++index) {
      if (seats[index] == current)
        return seats[(index + 1) % count];
    }
    return seats[0];
  }

  Seat previous(Seat current) const {
    for (std::size_t index = 0; index < count; ++index) {
      if (seats[index] == current)
        return seats[(index + count - 1) % count];
    }
    return seats[0];
  }

  bool operator==(const SeatOrder &) const = default;
};

}  // namespace sudo_game
