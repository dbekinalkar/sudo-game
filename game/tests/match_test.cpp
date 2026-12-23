#include "match.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace sudo_game;

TEST_CASE("Base deck setup is seeded and gives each seat a private hand") {
  const MatchSession match(42);
  const MatchSession repeated(42);
  const auto first = match.view_for(Seat::one);
  const auto second = match.view_for(Seat::two);

  CHECK(first == repeated.view_for(Seat::one));
  CHECK(second == repeated.view_for(Seat::two));
  CHECK(first.active == Seat::one);
  CHECK(first.deck_size == 44);
  CHECK(first.hand_sizes == std::array<std::size_t, 2>{3, 3});
  REQUIRE(first.hand.size() == 3);
  REQUIRE(second.hand.size() == 3);
  CHECK(first.hand.front().id == 18);
  CHECK(second.hand.front().id == 8);
  CHECK(first.hand != second.hand);
}

TEST_CASE("The log reveals drawn cards privately and discards publicly") {
  MatchSession match(42);
  REQUIRE(match.submit(Seat::one, 0, DrawCard{}) == CommandStatus::accepted);

  const auto hand = match.view_for(Seat::one).hand;
  const auto private_log = match.log_for(Seat::one);
  const auto public_log = match.log_for(Seat::two);
  CHECK(private_log.back().kind == EventKind::drew);
  CHECK(private_log.back().card == hand.back().face);
  CHECK(public_log.back().actor == Seat::one);
  CHECK_FALSE(public_log.back().card);
  CHECK(match.view_for(Seat::two).hand_sizes[0] == 4);

  REQUIRE(match.submit(Seat::one, 1, DiscardCard{hand.back().id}) ==
          CommandStatus::accepted);
  CHECK(match.log_for(Seat::one).back() == match.log_for(Seat::two).back());
  CHECK(match.log_for(Seat::two).back().card == hand.back().face);
  CHECK(match.view_for(Seat::two).top_discard == hand.back().face);
}

TEST_CASE("Undo, redo, and a new branch update the visible log") {
  MatchSession match(42);
  const auto original = match.log_for(Seat::one);
  REQUIRE(match.submit(Seat::one, 0, DrawCard{}) == CommandStatus::accepted);
  const auto draw_log = match.log_for(Seat::one);

  REQUIRE(match.undo(1) == CommandStatus::accepted);
  CHECK(match.log_for(Seat::one) == original);
  CHECK(match.view_for(Seat::one).can_redo);
  CHECK(match.submit(Seat::one, 1, EndTurn{}) == CommandStatus::stale_revision);
  CHECK(match.submit(Seat::two, 2, DrawCard{}) == CommandStatus::wrong_turn);
  CHECK(match.submit(Seat::one, 2, DiscardCard{999}) ==
        CommandStatus::card_not_in_hand);
  CHECK(match.revision() == 2);
  CHECK(match.log_for(Seat::one) == original);

  REQUIRE(match.redo(2) == CommandStatus::accepted);
  CHECK(match.log_for(Seat::one) == draw_log);
  REQUIRE(match.undo(3) == CommandStatus::accepted);
  REQUIRE(match.submit(Seat::one, 4, EndTurn{}) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).active == Seat::two);
  CHECK(match.redo(5) == CommandStatus::no_redo);
  CHECK(match.log_for(Seat::one).back().kind == EventKind::turn_started);
}

TEST_CASE("A match record restores the cursor and redo outcomes") {
  MatchSession original(42);
  REQUIRE(original.submit(Seat::one, 0, DrawCard{}) == CommandStatus::accepted);
  const auto drawn = original.view_for(Seat::one).hand.back();
  REQUIRE(original.undo(1) == CommandStatus::accepted);

  auto record = original.record();
  auto restored = MatchSession::replay(record);
  REQUIRE(restored);
  CHECK(restored->log_for(Seat::one) == original.log_for(Seat::one));
  REQUIRE(restored->redo(restored->revision()) == CommandStatus::accepted);
  CHECK(restored->view_for(Seat::one).hand.back() == drawn);
  CHECK_FALSE(restored->log_for(Seat::two).back().card);

  record.commands.front().actor = Seat::two;
  CHECK_FALSE(MatchSession::replay(record));
}

TEST_CASE("A draw can reshuffle in one reversible frame") {
  MatchSession match(42);
  for (int turn = 0; turn < 43; ++turn) {
    const auto actor = match.view_for(Seat::one).active;
    REQUIRE(match.submit(actor, match.revision(), DrawCard{}) ==
            CommandStatus::accepted);
    REQUIRE(match.submit(actor, match.revision(),
                         DiscardCard{match.view_for(actor).hand.back().id}) ==
            CommandStatus::accepted);
    REQUIRE(match.submit(actor, match.revision(), EndTurn{}) ==
            CommandStatus::accepted);
  }

  const auto actor = match.view_for(Seat::one).active;
  REQUIRE(match.submit(actor, match.revision(), DrawCard{}) ==
          CommandStatus::accepted);
  CHECK(match.view_for(actor).deck_size == 43);
  CHECK(match.view_for(actor).discard_size == 0);
  CHECK(match.log_for(actor).back().kind == EventKind::reshuffled);
  const auto reshuffled_log = match.log_for(actor);

  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  CHECK(match.view_for(actor).deck_size == 1);
  CHECK(match.view_for(actor).discard_size == 43);
  REQUIRE(match.redo(match.revision()) == CommandStatus::accepted);
  CHECK(match.log_for(actor) == reshuffled_log);

  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  REQUIRE(match.submit(actor, match.revision(), DrawCard{}) ==
          CommandStatus::accepted);
  CHECK(match.log_for(actor) == reshuffled_log);
  CHECK_FALSE(match.view_for(actor).can_redo);
}
