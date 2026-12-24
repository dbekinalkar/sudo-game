#pragma once

#include <cstddef>
#include <cstdint>
#include <random>
#include <utility>

namespace sudo_game {

inline std::size_t bounded_draw(std::mt19937 &random, std::size_t bound) {
  constexpr auto range = std::uint64_t{1} << 32;
  const auto limit = range - range % bound;
  auto value = random();
  while (value >= limit)
    value = random();
  return value % bound;
}

template <typename Range> void shuffle(Range &items, std::mt19937 &random) {
  for (auto size = items.size(); size > 1; --size)
    std::swap(items[size - 1], items[bounded_draw(random, size)]);
}

}  // namespace sudo_game
