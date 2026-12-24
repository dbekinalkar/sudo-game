#include "factions/advanced_setup.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>

using namespace sudo_game;

namespace {

constexpr std::array all_factions{Faction::microsoft, Faction::ibm,
                                  Faction::gnu, Faction::worm, Faction::virus};

}  // namespace

TEST_CASE("The seeded four-player draft has an extra card and a Worm profile") {
  const SeatOrder order{{Seat::three, Seat::four, Seat::one, Seat::two}, 4};
  std::mt19937 random(73);
  auto repeated_random = random;
  const auto draft = AdvancedDraft::deal(order, all_factions, random);
  const auto repeated =
      AdvancedDraft::deal(order, all_factions, repeated_random);
  REQUIRE(draft);
  REQUIRE(repeated);
  REQUIRE(draft->pool().size() == 5);
  CHECK(std::ranges::equal(draft->pool(), repeated->pool()));
  CHECK((draft->pool().front().faction == Faction::microsoft ||
         draft->pool().front().faction == Faction::ibm));
  for (const auto &card : draft->pool())
    CHECK(card.worm_profile.has_value() == (card.faction == Faction::worm));
  CHECK(draft->next_seat() == Seat::two);
}

TEST_CASE("The three-player draft requires placement before the next pick") {
  const SeatOrder order{{Seat::three, Seat::one, Seat::two, Seat::four}, 3};
  constexpr std::array eligible{Faction::ibm, Faction::gnu, Faction::worm,
                                Faction::virus};
  std::mt19937 random(31);
  auto draft = AdvancedDraft::deal(order, eligible, random);
  REQUIRE(draft);
  const auto locked = draft->pool().back().faction;
  CHECK(draft->pool().back().locked);
  CHECK_FALSE(draft->pick(Seat::two, locked));
  CHECK_FALSE(draft->pick(Seat::one, Faction::ibm));
  REQUIRE(draft->pick(Seat::two, Faction::ibm));
  CHECK(draft->next_seat() == Seat::two);
  CHECK(draft->pending_placement()->faction == Faction::ibm);
  CHECK_FALSE(draft->pick(Seat::one, locked));
  CHECK_FALSE(draft->finish_placement(Seat::one));
  REQUIRE(draft->finish_placement(Seat::two));
  REQUIRE(draft->pick(Seat::one, locked));
  REQUIRE(draft->finish_placement(Seat::one));
  REQUIRE(draft->pick(Seat::three, draft->pool().front().faction));
  REQUIRE(draft->finish_placement(Seat::three));
  CHECK(draft->assignments()[0] == locked);
  CHECK(draft->pool().size() == 1);
  CHECK_FALSE(draft->next_seat());
}

TEST_CASE("Invalid draft pools leave the random stream untouched") {
  const SeatOrder three{{Seat::one, Seat::two, Seat::three, Seat::four}, 3};
  constexpr std::array no_militants{Faction::gnu, Faction::worm,
                                    Faction::virus};
  constexpr std::array duplicates{Faction::microsoft, Faction::microsoft,
                                  Faction::gnu, Faction::worm};
  const SeatOrder duplicate_seats{
      {Seat::one, Seat::one, Seat::three, Seat::four}, 3};
  std::mt19937 random(17);
  const auto original = random;
  CHECK_FALSE(AdvancedDraft::deal(SeatOrder{}, all_factions, random));
  CHECK_FALSE(AdvancedDraft::deal(three, no_militants, random));
  CHECK_FALSE(AdvancedDraft::deal(three, duplicates, random));
  CHECK_FALSE(AdvancedDraft::deal(duplicate_seats, all_factions, random));
  CHECK(random == original);
}

TEST_CASE("Advanced homelands fall back to the best available distance") {
  const BoardMap map;
  constexpr std::array homes{NodeId::a1};
  constexpr std::array candidates{NodeId::a1, NodeId::a2, NodeId::a3,
                                  NodeId::d3};
  CHECK(preferred_homelands(map, candidates, homes, 2) ==
        std::vector{NodeId::d3});
  CHECK(preferred_homelands(map, std::span{candidates}.first(3), homes, 2) ==
        std::vector{NodeId::a3});
  CHECK(preferred_homelands(map, std::span{candidates}.first(2), homes, 2) ==
        std::vector{NodeId::a2});
  CHECK(preferred_homelands(map, homes, homes, 0).empty());
}

TEST_CASE("Multiplayer decks append one Monopoly of each suit") {
  for (const auto kind :
       {DeckKind::base, DeckKind::extensions, DeckKind::automation}) {
    const auto two = deck_for_players(kind, 2);
    const auto three = deck_for_players(kind, 3);
    const auto four = deck_for_players(kind, 4);
    REQUIRE(two.size() == 50);
    REQUIRE(three.size() == 54);
    CHECK(std::ranges::equal(three.first(50), two));
    CHECK(std::ranges::equal(three, four));
    const auto monopolies = three.last(4);
    CHECK(monopolies[0].face.suit == "Root");
    CHECK(monopolies[1].face.suit == "Compute");
    CHECK(monopolies[2].face.suit == "Storage");
    CHECK(monopolies[3].face.suit == "Network");
    for (const auto &card : monopolies) {
      REQUIRE(card.monopoly);
      CHECK(card == card_by_id(card.id));
    }
  }
}
