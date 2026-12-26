#pragma once

#include "standard_setup.hpp"

#include <random>
#include <vector>

namespace sudo_game {

struct DraftCard {
  Faction faction;
  std::optional<WormProfile> worm_profile;
  bool locked = false;
  std::vector<CellProfile> cells;
  bool operator==(const DraftCard &) const = default;
};

struct AdvancedSeats {
  std::size_t players;
  std::vector<Faction> eligible;
  bool operator==(const AdvancedSeats &) const = default;
};

class AdvancedDraft {
public:
  static std::optional<AdvancedDraft> deal(const SeatOrder &order,
                                           std::span<const Faction> eligible,
                                           std::mt19937 &random,
                                           WormPack pack = WormPack::base);

  std::span<const DraftCard> pool() const {
    return pool_;
  }
  const FactionRoster &assignments() const {
    return assignments_;
  }
  std::optional<Seat> next_seat() const;
  std::optional<DraftCard> pending_placement() const {
    return pending_;
  }
  bool pick(Seat seat, Faction faction);
  bool finish_placement(Seat seat);

private:
  SeatOrder order_;
  std::vector<DraftCard> pool_;
  FactionRoster assignments_{};
  std::optional<DraftCard> pending_;
  std::size_t placed_ = 0;
};

// Candidates must already satisfy the faction's board and placement rules.
std::vector<NodeId> preferred_homelands(const BoardMap &map,
                                        std::span<const NodeId> candidates,
                                        std::span<const NodeId> enemy_homes,
                                        std::size_t intervening);

}  // namespace sudo_game
