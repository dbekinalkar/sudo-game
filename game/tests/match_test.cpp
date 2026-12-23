#include "match.hpp"

#include <algorithm>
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

  record.version = 1;
  auto legacy = MatchSession::replay(record);
  REQUIRE(legacy);
  CHECK(legacy->log_for(Seat::one) == original.log_for(Seat::one));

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
  auto original = match;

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

  // Observe the shuffled deck through ordinary commands on both branches.
  for (int turn = 0; turn < 43; ++turn) {
    const auto take_next = [](MatchSession &session) {
      const auto current = session.view_for(Seat::one).active;
      REQUIRE(session.submit(current, session.revision(), EndTurn{}) ==
              CommandStatus::accepted);
      const auto next = opponent(current);
      REQUIRE(session.submit(next, session.revision(), DrawCard{}) ==
              CommandStatus::accepted);
      const auto card = session.view_for(next).hand.back();
      REQUIRE(session.submit(next, session.revision(), DiscardCard{card.id}) ==
              CommandStatus::accepted);
      return card;
    };
    CHECK(take_next(match) == take_next(original));
  }
}

TEST_CASE("A Campus move is public and reversible") {
  MatchSession match(42);
  const auto initial = match.view_for(Seat::one).board;
  const auto initial_log = match.log_for(Seat::two);
  const MoveProcesses move{NodeId::a1, NodeId::a2, 1};
  REQUIRE(match.submit(Seat::one, 0, move) == CommandStatus::accepted);

  const auto board = match.view_for(Seat::one).board;
  CHECK(board[node_index(NodeId::a1)] == ProcessCounts{2, 0});
  CHECK(board[node_index(NodeId::a2)] == ProcessCounts{1, 0});
  CHECK(board == match.view_for(Seat::two).board);
  const auto log = match.log_for(Seat::two);
  CHECK(log.back() == match.log_for(Seat::one).back());
  CHECK(log.back().kind == EventKind::moved);
  CHECK(log.back().move == move);

  REQUIRE(match.undo(1) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).board == initial);
  CHECK(match.log_for(Seat::two) == initial_log);

  auto restored = MatchSession::replay(match.record());
  REQUIRE(restored);
  CHECK(restored->view_for(Seat::one).board == initial);
  REQUIRE(restored->redo(restored->revision()) == CommandStatus::accepted);
  CHECK(restored->view_for(Seat::one).board == board);
  CHECK(restored->log_for(Seat::two) == log);

  auto legacy = match.record();
  legacy.version = 1;
  CHECK_FALSE(MatchSession::replay(legacy));

  REQUIRE(match.redo(2) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).board == board);
  CHECK(match.log_for(Seat::two) == log);
}

TEST_CASE("Campus rejects invalid movement without changing the match") {
  MatchSession match(42);
  const auto initial = match.view_for(Seat::one);
  const auto log = match.log_for(Seat::two);
  CHECK(match.submit(Seat::two, 0, MoveProcesses{NodeId::d3, NodeId::c1, 1}) ==
        CommandStatus::wrong_turn);
  CHECK(match.submit(Seat::one, 1, MoveProcesses{NodeId::a1, NodeId::a2, 1}) ==
        CommandStatus::stale_revision);
  CHECK(match.submit(Seat::one, 0, MoveProcesses{NodeId::a1, NodeId::a3, 1}) ==
        CommandStatus::move_requires_link);
  CHECK(match.submit(Seat::one, 0, MoveProcesses{NodeId::b2, NodeId::c1, 1}) ==
        CommandStatus::move_requires_link);
  CHECK(match.submit(Seat::one, 0, MoveProcesses{NodeId::a1, NodeId::a2, 0}) ==
        CommandStatus::invalid_process_count);
  CHECK(match.submit(Seat::one, 0, MoveProcesses{NodeId::a1, NodeId::a2, 4}) ==
        CommandStatus::invalid_process_count);
  CHECK(match.view_for(Seat::one) == initial);
  CHECK(match.log_for(Seat::two) == log);
}

TEST_CASE("A Campus move can use control at either end of an ordinary link") {
  MatchSession match(42);
  const auto move = [&](NodeId from, NodeId to, std::size_t count) {
    return match.submit(Seat::one, match.revision(),
                        MoveProcesses{from, to, count});
  };

  REQUIRE(move(NodeId::a1, NodeId::b2, 3) == CommandStatus::accepted);
  REQUIRE(move(NodeId::b2, NodeId::b3, 3) == CommandStatus::accepted);
  REQUIRE(move(NodeId::b3, NodeId::c1, 3) == CommandStatus::accepted);
  REQUIRE(move(NodeId::c1, NodeId::d3, 1) == CommandStatus::accepted);
  CHECK(move(NodeId::d3, NodeId::d2, 1) == CommandStatus::move_requires_rule);
  REQUIRE(move(NodeId::d3, NodeId::c1, 1) == CommandStatus::accepted);
  REQUIRE(move(NodeId::c1, NodeId::d3, 3) == CommandStatus::accepted);
  CHECK(move(NodeId::d3, NodeId::c1, 1) == CommandStatus::move_requires_rule);
  CHECK(match.view_for(Seat::two).board[node_index(NodeId::d3)] ==
        ProcessCounts{3, 3});
}

namespace {

void move_to_c1(MatchSession &match, std::size_t count) {
  for (const auto &step : {MoveProcesses{NodeId::a1, NodeId::b2, count},
                           MoveProcesses{NodeId::b2, NodeId::b3, count},
                           MoveProcesses{NodeId::b3, NodeId::c1, count}}) {
    REQUIRE(match.submit(Seat::one, match.revision(), step) ==
            CommandStatus::accepted);
  }
}

}  // namespace

TEST_CASE("A battle always waits for the defender and repeating a pass repeats "
          "the roll") {
  MatchSession match(42);
  move_to_c1(match, 3);
  REQUIRE(match.submit(Seat::one, match.revision(), EndTurn{}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::two, match.revision(),
                       MoveProcesses{NodeId::d3, NodeId::c1, 1}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::two, match.revision(), EndTurn{}) ==
          CommandStatus::accepted);

  const auto before = match.view_for(Seat::one).board;
  const auto defender = match.view_for(Seat::two);
  CHECK(std::ranges::none_of(defender.hand, [](const Card &card) {
    return card.face.interrupt &&
           (card.face.suit == "Root" || card.face.suit == "Storage");
  }));
  REQUIRE(match.submit(Seat::one, match.revision(), StartBattle{NodeId::c1}) ==
          CommandStatus::accepted);

  const auto waiting = match.view_for(Seat::one);
  REQUIRE(waiting.battle);
  CHECK(waiting.battle == match.view_for(Seat::two).battle);
  CHECK(waiting.battle->responder() == Seat::two);
  CHECK(waiting.battle->window == BattleWindow::defender_interrupt);
  CHECK(waiting.board == before);
  CHECK(match.log_for(Seat::two).back().kind == EventKind::battle_started);
  CHECK(match.submit(Seat::one, match.revision(), BattleResponse{}) ==
        CommandStatus::battle_response_required);
  CHECK(match.submit(Seat::two, match.revision(), BattleResponse{6}) ==
        CommandStatus::invalid_interrupt);
  CHECK(match.view_for(Seat::one) == waiting);

  REQUIRE(match.submit(Seat::two, match.revision(), BattleResponse{}) ==
          CommandStatus::accepted);
  const auto original = match.log_for(Seat::one).back();
  CHECK(original == match.log_for(Seat::two).back());
  REQUIRE(original.battle_result);
  REQUIRE(original.battle_result->rolls);
  const auto [high, low] = *original.battle_result->rolls;
  CHECK(high >= low);
  CHECK(high <= 3);
  CHECK(original.battle_result->attacker_losses ==
        std::min(low, std::size_t{1}));
  CHECK(original.battle_result->defender_losses ==
        std::min(high, std::size_t{1}));
  const auto after = match.view_for(Seat::one).board;

  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).battle == waiting.battle);
  CHECK(match.view_for(Seat::one).board == before);
  REQUIRE(match.redo(match.revision()) == CommandStatus::accepted);
  CHECK(match.log_for(Seat::one).back() == original);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  REQUIRE(match.submit(Seat::two, match.revision(), BattleResponse{}) ==
          CommandStatus::accepted);
  CHECK_FALSE(match.view_for(Seat::one).can_redo);
  CHECK(match.log_for(Seat::one).back() == original);
  CHECK(match.view_for(Seat::one).board == after);
}

TEST_CASE("An Interrupt always opens a counter prompt and can end battle "
          "before dice") {
  MatchSession match(42);
  move_to_c1(match, 2);
  REQUIRE(match.submit(Seat::one, match.revision(),
                       MoveProcesses{NodeId::c1, NodeId::d3, 2}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::one, match.revision(), StartBattle{NodeId::d3}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::two, match.revision(), BattleResponse{6}) ==
          CommandStatus::accepted);

  const auto waiting = match.view_for(Seat::one);
  REQUIRE(waiting.battle);
  CHECK(waiting.battle == match.view_for(Seat::two).battle);
  CHECK(waiting.battle->window == BattleWindow::attacker_counter);
  CHECK(waiting.battle->responder() == Seat::one);
  CHECK(waiting.board[node_index(NodeId::d3)] == ProcessCounts{2, 3});
  CHECK(match.log_for(Seat::one).back().card == base_card(6).face);

  REQUIRE(match.submit(Seat::one, match.revision(), BattleResponse{}) ==
          CommandStatus::accepted);
  const auto result = match.log_for(Seat::two).back().battle_result;
  REQUIRE(result);
  CHECK_FALSE(result->rolls);
  CHECK(result->attacker_losses == 2);
  CHECK(match.view_for(Seat::two).board[node_index(NodeId::d3)] ==
        ProcessCounts{0, 3});
  CHECK(match.view_for(Seat::two).top_discard == base_card(6).face);

  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).battle == waiting.battle);
  REQUIRE(match.submit(Seat::one, match.revision(), BattleResponse{}) ==
          CommandStatus::accepted);
  CHECK(match.log_for(Seat::two).back().battle_result == result);
}

TEST_CASE("A matching counter cancels immediate Interrupt hits") {
  MatchSession match(24);
  move_to_c1(match, 2);
  REQUIRE(match.submit(Seat::one, match.revision(),
                       MoveProcesses{NodeId::c1, NodeId::d3, 2}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::one, match.revision(), StartBattle{NodeId::d3}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::two, match.revision(), BattleResponse{2}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::one, match.revision(), BattleResponse{6}) ==
          CommandStatus::accepted);

  const auto log = match.log_for(Seat::one);
  REQUIRE(log.back().battle_result);
  CHECK(log.back().battle_result->rolls.has_value());
  CHECK(log[log.size() - 2].kind == EventKind::interrupt_played);
  CHECK(match.view_for(Seat::one).discard_size == 2);
  CHECK_FALSE(match.view_for(Seat::one).battle);
}
