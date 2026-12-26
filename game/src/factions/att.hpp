#pragma once

#include "decks/cards.hpp"
#include "maps/campus.hpp"

namespace sudo_game {

enum class AttService { data, transit, lease };

inline constexpr std::array<std::string_view, 3> att_service_names{
    "Data", "Transit", "Lease"};
inline constexpr std::array<std::string_view, 3> att_exchange_suits{
    "Compute", "Storage", "Network"};

using AttPrices = std::array<std::size_t, att_service_names.size()>;

struct AttSetup {
  std::array<NodeId, 4> nodes;
  AttPrices prices;
  bool operator==(const AttSetup &) const = default;
};

struct BuyAttService {
  AttService service;
  std::optional<CardId> card;
  std::vector<std::size_t> worm_modules;
};

struct SetAttPrices {
  AttPrices prices;
};

struct AttRecruit {
  Seat payment;
  NodeId node;
};

struct OpenAttExchange {
  NodeId node;
};

struct AttState {
  AttPrices prices{1, 1, 1};
  SeatCounts payments{};
  SeatCounts balance{};
  SeatCounts committed{};
  std::array<std::vector<Seat>, att_exchange_suits.size()> allocations;
  std::array<std::size_t, att_exchange_suits.size()> exchanges_left{3, 3, 3};
  std::array<bool, campus_node_count> exchanges{};
  std::optional<std::size_t> purchases_left;
  bool transit = false;
  bool lease = false;
  bool operator==(const AttState &) const = default;
};

struct AttView : AttState {
  std::vector<Card> hand;
  bool operator==(const AttView &) const = default;
};

bool att_valid_prices(const AttPrices &prices);
bool att_touches_backbone(const BoardMap &map, NodeId node);
bool att_backbone_connects(const BoardMap &map, NodeId from, NodeId to);

}  // namespace sudo_game
