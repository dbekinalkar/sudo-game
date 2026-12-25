#pragma once

#include "seat.hpp"

#include <optional>

namespace sudo_game {

inline void award_points(const SeatOrder &order, Seat active, SeatCounts points,
                         const SeatArray<bool> &has_marker, SeatCounts &scores,
                         std::optional<Seat> &winner) {
  constexpr std::size_t victory_score = 30;
  auto seat = active;
  for (std::size_t index = 0; index < order.count;
       ++index, seat = order.next(seat)) {
    const auto player = seat_index(seat);
    if (!has_marker[player])
      continue;
    scores[player] += points[player];
    if (!winner && scores[player] >= victory_score)
      winner = seat;
  }
}

inline bool eligible_coalition_partner(const SeatOrder &order, Seat worm,
                                       Seat partner, const SeatCounts &scores,
                                       const SeatArray<bool> &has_marker) {
  if (order.count < 4 || partner == worm ||
      seat_index(partner) >= order.count || !has_marker[seat_index(partner)])
    return false;
  for (const auto seat : order.participating()) {
    const auto index = seat_index(seat);
    if (seat != worm && has_marker[index] &&
        scores[index] < scores[seat_index(partner)])
      return false;
  }
  return true;
}

}  // namespace sudo_game
