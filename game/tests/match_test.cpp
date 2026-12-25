#include "match/match.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <sstream>

using namespace sudo_game;

TEST_CASE("Turn order follows configured seats and wraps") {
  const SeatOrder order{{Seat::three, Seat::one, Seat::four, Seat::two}, 4};
  CHECK(order.next(Seat::three) == Seat::one);
  CHECK(order.next(Seat::one) == Seat::four);
  CHECK(order.next(Seat::four) == Seat::two);
  CHECK(order.next(Seat::two) == Seat::three);
}

TEST_CASE("Node control considers every seat and honors faction priorities") {
  NodeState node{};
  const std::optional<Seat> priority{Seat::three};
  CHECK_FALSE(node.ruler(priority, {}));
  node.processes = {1, 0, 2, 3};
  CHECK(node.ruler(priority, {}) == Seat::four);
  CHECK_FALSE(node.ruler(std::nullopt, {0, 0, 1, 0}));
  CHECK(node.ruler(priority, {0, 0, 1, 0}) == Seat::three);
  node.slots[0] = Service{Seat::two, ServiceType::infected_host};
  CHECK(node.ruler(priority, {}) == Seat::two);
}

TEST_CASE("Standard placement follows the assigned factions and seat order") {
  const BoardMap map;
  CampusBoard board{};
  const SeatOrder order{{Seat::two, Seat::four, Seat::one, Seat::three}, 4};
  StandardSetup setup;
  setup.factions = {Faction::ibm, Faction::microsoft, Faction::gnu,
                    Faction::virus};
  setup.waiting = order.seats.front();
  const auto place = [&](Seat seat, SetupCommand command) {
    return setup.apply(seat, command, board, map, order, false);
  };
  const auto microsoft =
      MicrosoftSetup{NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}};
  const auto opposite = map.opposite_corner(microsoft.headquarters);
  REQUIRE(opposite);
  const auto other_corner = NodeId::a3;
  REQUIRE((map.opposite_corner(other_corner) && other_corner != *opposite));

  CHECK_FALSE(place(Seat::one, microsoft));
  CHECK_FALSE(place(Seat::two, GnuSetup{}));
  REQUIRE(place(Seat::two, microsoft));
  CHECK(setup.seat_for(Faction::microsoft) == Seat::two);
  CHECK(board[node_index(microsoft.headquarters)].processes[1] == 1);
  CHECK(board[node_index(*opposite)].processes[1] == 0);
  CHECK(setup.waiting == Seat::four);
  CHECK_FALSE(place(Seat::four, VirusSetup{other_corner, VirusSuit::compute}));
  REQUIRE(place(Seat::four, VirusSetup{*opposite, VirusSuit::compute}));
  CHECK(board[node_index(*opposite)].processes[3] == 4);
  CHECK_FALSE(place(Seat::one, IbmSetup{*opposite, IbmOperator::salvage}));
  REQUIRE(place(Seat::one, IbmSetup{other_corner, IbmOperator::salvage}));
  CHECK(board[node_index(other_corner)].processes[0] == 6);
  CHECK(setup.waiting == Seat::three);
  REQUIRE(place(Seat::three, GnuSetup{}));
  CHECK_FALSE(setup.waiting);
}

TEST_CASE("Base deck setup is seeded and gives each seat a private hand") {
  const MatchSession match(42);
  const MatchSession repeated(42);
  const auto first = match.view_for(Seat::one);
  const auto second = match.view_for(Seat::two);

  CHECK(first == repeated.view_for(Seat::one));
  CHECK(second == repeated.view_for(Seat::two));
  CHECK(first.active == Seat::one);
  CHECK(first.deck_size == 44);
  CHECK(first.hand_sizes == SeatCounts{3, 3});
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
  CHECK(board[node_index(NodeId::a1)].processes == ProcessCounts{2, 0});
  CHECK(board[node_index(NodeId::a2)].processes == ProcessCounts{1, 0});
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
  CHECK(match.view_for(Seat::two).board[node_index(NodeId::d3)].processes ==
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
  CHECK(match.submit(Seat::one, match.revision(),
                     StartTargetedBattle{NodeId::d3, Seat::one}) ==
        CommandStatus::battle_requires_two_sides);
  REQUIRE(match.submit(Seat::one, match.revision(),
                       StartTargetedBattle{NodeId::d3, Seat::two}) ==
          CommandStatus::accepted);
  REQUIRE(match.view_for(Seat::one).battle);
  CHECK(match.view_for(Seat::one).battle->defender == Seat::two);
  REQUIRE(match.submit(Seat::two, match.revision(), BattleResponse{6}) ==
          CommandStatus::accepted);

  const auto waiting = match.view_for(Seat::one);
  REQUIRE(waiting.battle);
  CHECK(waiting.battle == match.view_for(Seat::two).battle);
  CHECK(waiting.battle->defender == Seat::two);
  CHECK(waiting.battle->window == BattleWindow::attacker_counter);
  CHECK(waiting.battle->responder() == Seat::one);
  CHECK(waiting.board[node_index(NodeId::d3)].processes == ProcessCounts{2, 3});
  CHECK(match.log_for(Seat::one).back().card == base_card(6).face);

  REQUIRE(match.submit(Seat::one, match.revision(), BattleResponse{}) ==
          CommandStatus::accepted);
  const auto result = match.log_for(Seat::two).back().battle_result;
  REQUIRE(result);
  CHECK_FALSE(result->rolls);
  CHECK(result->attacker_losses == 2);
  CHECK(match.view_for(Seat::two).board[node_index(NodeId::d3)].processes ==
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

TEST_CASE("Campus services control nodes and award points when lost") {
  MatchSession match(42);
  const auto setup = match.view_for(Seat::one);
  CHECK(setup.board[node_index(NodeId::a1)].ruler() == Seat::one);
  CHECK(std::holds_alternative<AbandonedHost>(
      setup.board[node_index(NodeId::b2)].slots[0]));

  REQUIRE(match.submit(Seat::one, match.revision(),
                       MoveProcesses{NodeId::a1, NodeId::b2, 3}) ==
          CommandStatus::accepted);
  const auto empty_of_processes = match.view_for(Seat::two);
  CHECK(empty_of_processes.board[node_index(NodeId::a1)].processes[0] == 0);
  CHECK(empty_of_processes.board[node_index(NodeId::a1)].ruler() == Seat::one);

  REQUIRE(match.submit(Seat::one, match.revision(), EndTurn{}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::two, match.revision(),
                       MoveProcesses{NodeId::d3, NodeId::c1, 3}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::two, match.revision(), EndTurn{}) ==
          CommandStatus::accepted);
  for (const auto &move : {MoveProcesses{NodeId::b2, NodeId::b3, 1},
                           MoveProcesses{NodeId::b3, NodeId::c2, 1},
                           MoveProcesses{NodeId::c2, NodeId::d3, 1}}) {
    REQUIRE(match.submit(Seat::one, match.revision(), move) ==
            CommandStatus::accepted);
  }

  REQUIRE(match.submit(Seat::one, match.revision(), StartBattle{NodeId::d3}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::two, match.revision(), BattleResponse{}) ==
          CommandStatus::accepted);
  const auto scored = match.view_for(Seat::two);
  const auto result = match.log_for(Seat::two).back();
  REQUIRE(result.battle_result);
  CHECK(result.battle_result->defender_services_lost == 1);
  CHECK(result.battle_result->defender_losses == 0);
  CHECK(scored.scores == SeatCounts{1, 0});
  CHECK(std::holds_alternative<std::monostate>(
      scored.board[node_index(NodeId::d3)].slots[0]));

  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).scores[0] == 0);
  CHECK(std::holds_alternative<Service>(
      match.view_for(Seat::two).board[node_index(NodeId::d3)].slots[0]));
  REQUIRE(match.submit(Seat::two, match.revision(), BattleResponse{}) ==
          CommandStatus::accepted);
  CHECK(match.log_for(Seat::two).back() == result);
  CHECK(match.view_for(Seat::two).scores == scored.scores);
}

TEST_CASE("Compiling a module changes service readiness, supply, score, and "
          "public log together") {
  MatchSession match(74);
  const auto initial = match.view_for(Seat::one);
  CHECK(match.submit(Seat::one, 0, CompileModule{7, {NodeId::d3}}) ==
        CommandStatus::invalid_compilation_pieces);
  CHECK(match.view_for(Seat::one) == initial);

  const CompileModule compile{7, {NodeId::a1}};
  REQUIRE(match.submit(Seat::one, 0, compile) == CommandStatus::accepted);
  const auto compiled = match.view_for(Seat::two);
  const auto result = match.log_for(Seat::two).back();
  CHECK(compiled.scores == SeatCounts{2, 0});
  CHECK(compiled.module_market[module_index(Module::compiler)] == 0);
  CHECK(compiled.compiled_modules[0][module_index(Module::compiler)] == 1);
  CHECK(compiled.top_discard == base_card(7).face);
  CHECK(std::get<Service>(compiled.board[node_index(NodeId::a1)].slots[0])
            .activated);
  CHECK(result.compilation == CompilationResult{Module::compiler, 2});

  REQUIRE(match.undo(1) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).module_market == initial.module_market);
  CHECK(match.view_for(Seat::one).board == initial.board);
  CHECK(match.view_for(Seat::one).hand == initial.hand);
  REQUIRE(match.submit(Seat::one, 2, compile) == CommandStatus::accepted);
  CHECK(match.log_for(Seat::two).back() == result);
  CHECK(match.view_for(Seat::two).scores == compiled.scores);

  REQUIRE(match.submit(Seat::one, 3, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(match.submit(Seat::two, 4, CompileModule{1, {NodeId::d3}}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::two, 5, EndTurn{}) == CommandStatus::accepted);
  CHECK_FALSE(
      std::get<Service>(
          match.view_for(Seat::one).board[node_index(NodeId::a1)].slots[0])
          .activated);
  const auto restored = MatchSession::replay(match.record());
  REQUIRE(restored);
  CHECK(restored->view_for(Seat::one).scores ==
        match.view_for(Seat::one).scores);
  CHECK(restored->view_for(Seat::one).board == match.view_for(Seat::one).board);
}

TEST_CASE("Compilation respects service readiness and finite module supply") {
  SECTION("An activated service can compile again on its next turn") {
    MatchSession match(428);
    REQUIRE(match.submit(Seat::one, 0, CompileModule{24, {NodeId::a1}}) ==
            CommandStatus::accepted);
    const auto before = match.view_for(Seat::one);
    CHECK(match.submit(Seat::one, 1, CompileModule{7, {NodeId::a1}}) ==
          CommandStatus::invalid_compilation_pieces);
    CHECK(match.view_for(Seat::one) == before);
    REQUIRE(match.submit(Seat::one, 1, EndTurn{}) == CommandStatus::accepted);
    REQUIRE(match.submit(Seat::two, 2, EndTurn{}) == CommandStatus::accepted);
    REQUIRE(match.submit(Seat::one, 3, CompileModule{7, {NodeId::a1}}) ==
            CommandStatus::accepted);
    CHECK(match.view_for(Seat::one).scores[0] == 3);
  }

  SECTION("A depleted module leaves the second card in hand") {
    MatchSession match(767);
    REQUIRE(match.submit(Seat::one, 0, CompileModule{24, {NodeId::a1}}) ==
            CommandStatus::accepted);
    REQUIRE(match.submit(Seat::one, 1, EndTurn{}) == CommandStatus::accepted);
    REQUIRE(match.submit(Seat::two, 2, EndTurn{}) == CommandStatus::accepted);
    const auto before = match.view_for(Seat::one);
    CHECK(match.submit(Seat::one, 3, CompileModule{23, {NodeId::a1}}) ==
          CommandStatus::module_unavailable);
    CHECK(match.view_for(Seat::one) == before);
  }
}

TEST_CASE("Standard Setup commits faction choices, pieces, and Root jobs") {
  MatchSession match(42, MatchMode::standard);
  const auto initial = match.view_for(Seat::one);
  REQUIRE(initial.standard);
  CHECK(initial.standard->waiting == Seat::one);
  CHECK(match.submit(Seat::one, 0, DrawCard{}) ==
        CommandStatus::setup_required);
  CHECK(match.submit(Seat::two, 0,
                     SetupCommand{IbmSetup{NodeId::d3, IbmOperator::strike}}) ==
        CommandStatus::wrong_turn);
  CHECK(match.submit(Seat::one, 0,
                     SetupCommand{MicrosoftSetup{
                         NodeId::a1, {NodeId::a1, NodeId::a1, NodeId::b1}}}) ==
        CommandStatus::invalid_setup);
  CHECK(match.view_for(Seat::one) == initial);

  REQUIRE(
      match.submit(Seat::one, 0,
                   SetupCommand{MicrosoftSetup{
                       NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}}) ==
      CommandStatus::accepted);
  const auto first = match.view_for(Seat::two);
  CHECK(first.standard->waiting == Seat::two);
  CHECK(first.board[node_index(NodeId::d3)].processes[0] == 0);
  CHECK(process_reserve(first.board, Seat::one, Faction::microsoft) == 14);
  CHECK(first.standard->license_supply == 8);
  CHECK(first.standard->service_tracks ==
        std::array<std::size_t, 4>{5, 0, 5, 5});
  CHECK(match.submit(Seat::two, 1,
                     SetupCommand{IbmSetup{NodeId::d1, IbmOperator::strike}}) ==
        CommandStatus::invalid_setup);

  REQUIRE(
      match.submit(Seat::two, 1,
                   SetupCommand{IbmSetup{NodeId::d3, IbmOperator::strike}}) ==
      CommandStatus::accepted);
  const auto ready = match.view_for(Seat::two);
  CHECK_FALSE(ready.standard->waiting);
  CHECK((ready.standard->system_jobs ==
         std::array{JobColumn::move, JobColumn::battle}));
  CHECK(ready.standard->service_tracks[static_cast<std::size_t>(
            ServiceType::mainframe)] == 6);
  CHECK(ready.board[node_index(NodeId::d3)].processes[1] == 6);
  CHECK(process_reserve(ready.board, Seat::two, Faction::ibm) == 14);
  CHECK(
      std::ranges::any_of(match.log_for(Seat::one), [](const LogEntry &entry) {
        return entry.phase == Phase::init;
      }));

  REQUIRE(match.undo(2) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).standard == first.standard);
  auto restored = MatchSession::replay(match.record());
  REQUIRE(restored);
  REQUIRE(restored->redo(restored->revision()) == CommandStatus::accepted);
  CHECK(restored->view_for(Seat::two).standard == ready.standard);
  CHECK(restored->view_for(Seat::two).board == ready.board);
}

TEST_CASE("Standard Setup can start with IBM") {
  MatchSession match(1, MatchMode::standard);
  REQUIRE(match.view_for(Seat::two).standard->waiting == Seat::two);
  REQUIRE(
      match.submit(Seat::two, 0,
                   SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}}) ==
      CommandStatus::accepted);
  REQUIRE(
      match.submit(Seat::one, 1,
                   SetupCommand{MicrosoftSetup{
                       NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}}) ==
      CommandStatus::accepted);
  const auto ready = match.view_for(Seat::one);
  CHECK(ready.active == Seat::two);
  CHECK_FALSE(ready.standard->waiting);
  CHECK((ready.standard->system_jobs ==
         std::array{JobColumn::recruit, JobColumn::move}));
}

namespace {

MatchSession ready_standard_session(std::uint32_t seed,
                                    bool pre_queue = false) {
  auto match =
      pre_queue
          ? MatchSession::replay({9, seed, {}, 0, MatchMode::standard}).value()
          : MatchSession(seed, MatchMode::standard);
  REQUIRE(
      match.submit(Seat::one, 0,
                   SetupCommand{MicrosoftSetup{
                       NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}}) ==
      CommandStatus::accepted);
  REQUIRE(
      match.submit(Seat::two, 1,
                   SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}}) ==
      CommandStatus::accepted);
  return match;
}

}  // namespace

TEST_CASE("Standard turns advance through phases with bounded Run actions and "
          "private Sync draws") {
  auto match = ready_standard_session(74);
  const auto initial = match.view_for(Seat::one);
  REQUIRE(initial.turn);
  CHECK(initial.turn->phase == Phase::init);
  CHECK(initial.standard->licenses[node_index(NodeId::a2)] == 1);
  const MoveProcesses move{NodeId::a1, NodeId::a2, 1};
  CHECK(match.submit(Seat::one, 2, move) == CommandStatus::wrong_phase);
  REQUIRE(match.submit(Seat::one, 2, EndTurn{}) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).turn->phase == Phase::run);
  CHECK(match.submit(Seat::one, 3, DrawCard{}) == CommandStatus::wrong_phase);
  REQUIRE(match.submit(Seat::one, 3, CompileModule{7, {NodeId::a1}}) ==
          CommandStatus::accepted);

  const March march{move, MoveProcesses{NodeId::a2, NodeId::a3, 1}};
  REQUIRE(match.submit(Seat::one, 4, march) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).turn->actions_spent == 1);
  CHECK(match.view_for(Seat::one).board[node_index(NodeId::a3)].processes[0] ==
        2);
  REQUIRE(
      match.submit(Seat::one, 5, MoveProcesses{NodeId::a3, NodeId::b4, 1}) ==
      CommandStatus::accepted);
  REQUIRE(
      match.submit(Seat::one, 6, MoveProcesses{NodeId::b4, NodeId::c2, 1}) ==
      CommandStatus::accepted);
  CHECK(match.submit(Seat::one, 7, MoveProcesses{NodeId::c2, NodeId::b3, 1}) ==
        CommandStatus::action_limit);
  REQUIRE(match.submit(Seat::one, 7, RunAsAdministrator{2}) ==
          CommandStatus::accepted);
  REQUIRE(
      match.submit(Seat::one, 8, MoveProcesses{NodeId::c2, NodeId::b3, 1}) ==
      CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).turn->actions_spent == 4);

  REQUIRE(match.submit(Seat::one, 9, EndTurn{}) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).turn->phase == Phase::sync);
  const auto drawn = match.log_for(Seat::one).back();
  CHECK(drawn.kind == EventKind::drew);
  CHECK(drawn.card.has_value());
  CHECK_FALSE(match.log_for(Seat::two).back().card);
  REQUIRE(match.undo(10) == CommandStatus::accepted);
  REQUIRE(match.submit(Seat::one, 11, EndTurn{}) == CommandStatus::accepted);
  CHECK(match.log_for(Seat::one).back() == drawn);
  REQUIRE(match.submit(Seat::one, 12, EndTurn{}) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).active == Seat::two);
  CHECK(match.view_for(Seat::two).turn->phase == Phase::init);
}

TEST_CASE("Microsoft spends connected licenses to build and recruits from "
          "Deployment Server") {
  auto match = ready_standard_session(74);
  REQUIRE(match.submit(Seat::one, 2, EndTurn{}) == CommandStatus::accepted);
  const auto initial = match.view_for(Seat::one);
  CHECK(
      match.submit(
          Seat::one, 3,
          BuildService{ServiceType::build_server, NodeId::b2, {NodeId::d3}}) ==
      CommandStatus::invalid_build);
  CHECK(match.view_for(Seat::one) == initial);

  REQUIRE(match.submit(Seat::one, 3, IssueLicense{26, NodeId::a2}) ==
          CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).standard->licenses[node_index(NodeId::a2)] ==
        2);
  const BuildService build{ServiceType::build_server, NodeId::b2, {NodeId::a2}};
  REQUIRE(match.submit(Seat::one, 4, build) == CommandStatus::accepted);
  const auto constructed = match.view_for(Seat::two);
  CHECK(constructed.scores[0] == 2);
  CHECK(constructed.standard->licenses[node_index(NodeId::a2)] == 1);
  CHECK(std::holds_alternative<AbandonedHost>(
      constructed.board[node_index(NodeId::b2)].slots[0]));
  CHECK(std::get<Service>(constructed.board[node_index(NodeId::b2)].slots[1])
            .type == ServiceType::build_server);
  REQUIRE(match.submit(Seat::one, 5, RollOut{}) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).board[node_index(NodeId::b1)].processes[0] ==
        2);
  REQUIRE(match.submit(Seat::one, 6, RunAsAdministrator{2}) ==
          CommandStatus::accepted);
  CHECK(match.submit(Seat::one, 7, RollOut{}) ==
        CommandStatus::invalid_roll_out);
  CHECK(match.log_for(Seat::two).back().kind == EventKind::discarded);
}

TEST_CASE("System Restore pauses after Interrupt losses and can be repeated "
          "after undo") {
  auto match = ready_standard_session(42);
  REQUIRE(match.submit(Seat::one, 2, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(
      match.submit(Seat::one, 3, MoveProcesses{NodeId::c1, NodeId::d3, 1}) ==
      CommandStatus::accepted);
  REQUIRE(match.submit(Seat::one, 4, StartBattle{NodeId::d3}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::two, 5, BattleResponse{6}) ==
          CommandStatus::accepted);
  REQUIRE(match.submit(Seat::one, 6, BattleResponse{}) ==
          CommandStatus::accepted);

  const auto waiting = match.view_for(Seat::two);
  REQUIRE(waiting.restore);
  CHECK(waiting.restore == RestorePrompt{NodeId::d3, 1});
  CHECK(waiting.restore == match.view_for(Seat::one).restore);
  CHECK(match.submit(Seat::two, 7, RestoreResponse{}) ==
        CommandStatus::restore_response_required);
  CHECK(match.submit(Seat::one, 7, RestoreResponse{47}) ==
        CommandStatus::invalid_restore);
  REQUIRE(match.submit(Seat::one, 7, RestoreResponse{12}) ==
          CommandStatus::accepted);
  const auto restored = match.view_for(Seat::two);
  CHECK(restored.board[node_index(NodeId::a1)].processes[0] == 2);
  CHECK_FALSE(restored.restore);
  CHECK(restored.top_discard == base_card(6).face);
  CHECK(match.log_for(Seat::two).back().kind == EventKind::processes_restored);

  REQUIRE(match.undo(8) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).restore == waiting.restore);
  REQUIRE(match.submit(Seat::one, 9, RestoreResponse{12}) ==
          CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).board == restored.board);
}

TEST_CASE(
    "Microsoft chooses which License Generator receives the last available "
    "license") {
  auto match = ready_standard_session(74, true);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto finish = [&](Seat seat) {
    auto view = match.view_for(seat);
    while (view.active == seat) {
      const Command command =
          view.turn->phase == Phase::sync && view.hand.size() > 5
              ? Command{DiscardCard{view.hand.back().id}}
              : Command{EndTurn{}};
      REQUIRE(submit(seat, command) == CommandStatus::accepted);
      view = match.view_for(seat);
    }
  };
  REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::one, BuildService{ServiceType::license_generator,
                                         NodeId::b2,
                                         {NodeId::a2}}) ==
          CommandStatus::accepted);
  finish(Seat::one);
  finish(Seat::two);
  REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::one, IssueLicense{26, NodeId::a2}) ==
          CommandStatus::accepted);
  for (int round = 0; round < 3; ++round) {
    finish(Seat::one);
    finish(Seat::two);
  }

  const auto waiting = match.view_for(Seat::one);
  REQUIRE(waiting.turn->awaiting_licenses);
  REQUIRE(waiting.standard->license_supply == 1);
  CHECK(submit(Seat::one, EndTurn{}) == CommandStatus::choose_init_licenses);
  CHECK(submit(Seat::one, PlaceInitLicenses{{NodeId::a1}}) ==
        CommandStatus::choose_init_licenses);
  REQUIRE(submit(Seat::one, PlaceInitLicenses{{NodeId::b2}}) ==
          CommandStatus::accepted);
  const auto chosen = match.view_for(Seat::two);
  CHECK_FALSE(chosen.turn->awaiting_licenses);
  CHECK(chosen.standard->license_supply == 0);
  CHECK(chosen.standard->licenses[node_index(NodeId::b2)] ==
        waiting.standard->licenses[node_index(NodeId::b2)] + 1);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).turn->awaiting_licenses);
}

TEST_CASE("Microsoft chooses non-process losses in Campus battles") {
  auto match = ready_standard_session(42, true);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  for (int phase = 0; phase < 3; ++phase)
    REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  for (const auto &move : {MoveProcesses{NodeId::d3, NodeId::c2, 6},
                           MoveProcesses{NodeId::c2, NodeId::b3, 6},
                           MoveProcesses{NodeId::b3, NodeId::b2, 6},
                           MoveProcesses{NodeId::b2, NodeId::a1, 6}}) {
    REQUIRE(submit(Seat::two, move) == CommandStatus::accepted);
  }

  SECTION("Losing HQ disables System Restore, while losing a service leaves it "
          "available") {
    REQUIRE(submit(Seat::two, StartBattle{NodeId::a1}) ==
            CommandStatus::accepted);
    REQUIRE(submit(Seat::one, BattleResponse{}) == CommandStatus::accepted);
    const auto prompt = match.view_for(Seat::one).casualties;
    REQUIRE(prompt);
    CHECK(prompt->count == 1);
    CHECK(prompt->victim == Seat::one);
    CHECK(prompt->options ==
          std::vector{Casualty::slot_one, Casualty::headquarters});
    CHECK(match.view_for(Seat::two).casualties == prompt);
    CHECK(submit(Seat::two, ChooseCasualties{{Casualty::headquarters}}) ==
          CommandStatus::choose_casualties);
    CHECK(submit(Seat::one, ChooseCasualties{{Casualty::license}}) ==
          CommandStatus::choose_casualties);

    REQUIRE(submit(Seat::one, ChooseCasualties{{Casualty::headquarters}}) ==
            CommandStatus::accepted);
    CHECK(match.view_for(Seat::two).standard->headquarters_destroyed);
    CHECK_FALSE(match.view_for(Seat::two).restore);
    CHECK(match.view_for(Seat::two).scores[1] == 1);
    const auto result = match.log_for(Seat::two).back().battle_result;
    REQUIRE(result);
    CHECK(result->defender_tokens_lost == 1);

    REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
    REQUIRE(submit(Seat::one, ChooseCasualties{{Casualty::slot_one}}) ==
            CommandStatus::accepted);
    CHECK_FALSE(match.view_for(Seat::two).standard->headquarters_destroyed);
    CHECK(match.view_for(Seat::two).restore.has_value());
    CHECK(match.log_for(Seat::two).back().battle_result->rolls ==
          result->rolls);
    CHECK(
        match.log_for(Seat::two).back().battle_result->defender_services_lost ==
        1);
    CHECK(match.view_for(Seat::two).standard->service_tracks[0] == 6);
  }

  SECTION("Destroyed license tokens return to the available supply") {
    REQUIRE(submit(Seat::two, MoveProcesses{NodeId::a1, NodeId::a2, 6}) ==
            CommandStatus::accepted);
    REQUIRE(submit(Seat::two, StartBattle{NodeId::a2}) ==
            CommandStatus::accepted);
    REQUIRE(submit(Seat::one, BattleResponse{}) == CommandStatus::accepted);
    const auto before = match.view_for(Seat::one);
    REQUIRE(before.casualties);
    REQUIRE(submit(Seat::one, ChooseCasualties{{Casualty::license}}) ==
            CommandStatus::accepted);
    const auto after = match.view_for(Seat::two);
    CHECK(after.standard->licenses[node_index(NodeId::a2)] == 0);
    CHECK(after.standard->license_supply ==
          before.standard->license_supply + 1);
    CHECK(after.scores[1] == 1);
  }
}

TEST_CASE("IBM runs ordered jobs, scores Mainframes, and recovers from System "
          "ABEND") {
  auto match = ready_standard_session(42);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto skip_microsoft = [&] {
    for (int phase = 0; phase < 3; ++phase)
      REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  };
  skip_microsoft();
  CHECK(submit(Seat::two, EndTurn{}) == CommandStatus::submit_job_required);
  REQUIRE(submit(Seat::two, SubmitIbmJob{8, JobColumn::build}) ==
          CommandStatus::accepted);
  auto view = match.view_for(Seat::one);
  CHECK(view.ibm_queue == match.view_for(Seat::two).ibm_queue);
  CHECK(view.ibm_queue->columns[3] ==
        std::vector{IbmJobView{"Root", false, false}});
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  CHECK(submit(Seat::two, MoveProcesses{NodeId::d3, NodeId::c2, 3}) ==
        CommandStatus::run_job_required);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  CHECK(submit(Seat::two, RunIbmJob{0, NodeId::c2, {}}) ==
        CommandStatus::invalid_job);
  REQUIRE(submit(Seat::two, RunIbmJob{0, NodeId::d3, {}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two,
                 RunIbmJob{0, {}, MoveProcesses{NodeId::d3, NodeId::c2, 3}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two, RunIbmJob{0, NodeId::c2, {}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).scores[1] == 1);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);

  skip_microsoft();
  REQUIRE(submit(Seat::two, SubmitIbmJob{6, JobColumn::battle}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, RunIbmJob{0, NodeId::d3, {}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two,
                 RunIbmJob{0, {}, MoveProcesses{NodeId::d3, NodeId::c2, 1}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two, RunIbmJob{0, {}, {}}) == CommandStatus::accepted);
  view = match.view_for(Seat::one);
  REQUIRE(view.ibm_queue->choosing_operator);
  CHECK(view.scores[1] == 0);
  CHECK(view.ibm_queue->columns[3].empty());
  CHECK(submit(Seat::two, ChooseIbmOperator{IbmOperator::compiler}) ==
        CommandStatus::operator_required);
  REQUIRE(submit(Seat::two, ChooseIbmOperator{IbmOperator::provisioning}) ==
          CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).turn->phase == Phase::sync);
  CHECK(match.view_for(Seat::two).standard->system_jobs ==
        std::array{JobColumn::recruit, JobColumn::battle});
  const auto replayed = MatchSession::replay(match.record());
  REQUIRE(replayed);
  CHECK(replayed->view_for(Seat::two) == match.view_for(Seat::two));
  CHECK(replayed->log_for(Seat::one) == match.log_for(Seat::one));
}

TEST_CASE("Mainframe Priority breaks actual ties but leaves empty nodes "
          "uncontrolled") {
  NodeState node{};
  CHECK_FALSE(node.ruler(true));
  node.processes[0] = 1;
  node.slots[0] = Service{Seat::two, ServiceType::mainframe};
  CHECK_FALSE(node.ruler());
  CHECK(node.ruler(true) == Seat::two);
}

TEST_CASE("IBM Cold Start replaces a lost Mainframe before Run") {
  auto match = ready_standard_session(42);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  for (int phase = 0; phase < 3; ++phase)
    REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, SubmitIbmJob{26, JobColumn::move}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, RunIbmJob{0, NodeId::d3, {}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two,
                 RunIbmJob{0, {}, MoveProcesses{NodeId::d3, NodeId::c2, 7}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two,
                 RunIbmJob{1, {}, MoveProcesses{NodeId::c2, NodeId::b4, 1}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);

  REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::one, MoveProcesses{NodeId::c1, NodeId::d3, 1}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::one, StartBattle{NodeId::d3}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two, BattleResponse{}) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).standard->service_tracks[1] == 7);
  REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, SubmitIbmJob{6, JobColumn::battle}) ==
          CommandStatus::accepted);
  CHECK(submit(Seat::two, EndTurn{}) == CommandStatus::cold_start_required);
  CHECK(submit(Seat::two, ColdStart{NodeId::a1}) ==
        CommandStatus::cold_start_required);
  REQUIRE(submit(Seat::two, ColdStart{NodeId::c1}) == CommandStatus::accepted);
  const auto ready = match.view_for(Seat::two);
  CHECK(ready.board[node_index(NodeId::c1)].processes[1] == 3);
  CHECK(std::get<Service>(ready.board[node_index(NodeId::c1)].slots[1]).type ==
        ServiceType::mainframe);
  CHECK(submit(Seat::two, SubmitIbmJob{8, JobColumn::recruit}) ==
        CommandStatus::invalid_job);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).turn->phase == Phase::run);
}

TEST_CASE(
    "Compiled Packet Sniffer reveals the other hand only in the viewer's log") {
  MatchSession match(18, MatchMode::standard);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  REQUIRE(submit(Seat::one,
                 SetupCommand{MicrosoftSetup{
                     NodeId::a1, {NodeId::a1, NodeId::a2, NodeId::b1}}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two,
                 SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::one, CompileModule{19, {NodeId::a2}}) ==
          CommandStatus::accepted);
  CHECK(match.view_for(Seat::two).play_areas[0] == std::vector{base_card(19)});
  CHECK(match.view_for(Seat::two).discard_size == 0);

  const auto before = match.log_for(Seat::one);
  const auto opponent_before = match.log_for(Seat::two);
  const auto opponent_hand = match.view_for(Seat::two).hand;
  REQUIRE(submit(Seat::one, UseEffect{19, {}}) == CommandStatus::accepted);
  const auto after = match.log_for(Seat::one);
  const auto opponent_after = match.log_for(Seat::two);
  CHECK(after.size() == before.size() + 1 + opponent_hand.size());
  CHECK(opponent_after.size() == opponent_before.size() + 1);
  CHECK(opponent_after.back().kind == EventKind::effect_used);
  for (std::size_t index = 0; index < opponent_hand.size(); ++index) {
    const auto &entry = after.at(before.size() + 1 + index);
    CHECK(entry.kind == EventKind::private_card);
    CHECK(entry.card == opponent_hand[index].face);
  }
  CHECK(submit(Seat::one, UseEffect{19, {}}) == CommandStatus::invalid_effect);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  CHECK(match.log_for(Seat::one) == before);
  REQUIRE(submit(Seat::one, UseEffect{19, {}}) == CommandStatus::accepted);
  CHECK(match.log_for(Seat::one) == after);
  CHECK(match.log_for(Seat::two) == opponent_after);
}

TEST_CASE("Process Migration offers a move before the Sync draw") {
  MatchSession match(42, MatchMode::standard);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  REQUIRE(submit(Seat::one,
                 SetupCommand{MicrosoftSetup{
                     NodeId::a1, {NodeId::a2, NodeId::b1, NodeId::a1}}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two,
                 SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::one, BuildService{ServiceType::build_server,
                                         NodeId::b2,
                                         {NodeId::a2}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, SubmitIbmJob{26, JobColumn::move}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, RunIbmJob{0, NodeId::d3, {}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two,
                 RunIbmJob{0, {}, MoveProcesses{NodeId::d3, NodeId::c2, 1}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two,
                 RunIbmJob{1, {}, MoveProcesses{NodeId::c2, NodeId::d3, 1}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  REQUIRE(submit(Seat::one, CompileModule{18, {NodeId::b1, NodeId::b2}}) ==
          CommandStatus::accepted);
  const auto deck = match.view_for(Seat::one).deck_size;
  REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);
  const auto offered = match.view_for(Seat::two);
  CHECK(offered.turn->phase_offer == Effect::process_migration);
  CHECK(offered.deck_size == deck);
  REQUIRE(submit(Seat::one,
                 UseEffect{18, {}, MoveProcesses{NodeId::a1, NodeId::a2, 1}}) ==
          CommandStatus::accepted);
  const auto after = match.view_for(Seat::one);
  CHECK_FALSE(after.turn->phase_offer);
  CHECK(after.turn->phase == Phase::sync);
  CHECK(after.deck_size == deck - 1);
  CHECK(after.board[node_index(NodeId::a1)].processes[0] == 0);
  CHECK(match.log_for(Seat::one).back().card.has_value());
  CHECK_FALSE(match.log_for(Seat::two).back().card);
}

TEST_CASE("Data Synchronization offers both draws before Microsoft places Init "
          "licenses") {
  MatchSession match(42, MatchMode::standard);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto end = [&](Seat seat) {
    REQUIRE(submit(seat, EndTurn{}) == CommandStatus::accepted);
  };
  const auto ibm = [&](CardId card) {
    REQUIRE(submit(Seat::two, SubmitIbmJob{card, JobColumn::recruit}) ==
            CommandStatus::accepted);
    end(Seat::two);
    end(Seat::two);
    const auto jobs = match.view_for(Seat::two).ibm_queue->columns[0].size();
    for (std::size_t index = 0; index < jobs; ++index) {
      REQUIRE(submit(Seat::two, RunIbmJob{index, NodeId::d3, {}}) ==
              CommandStatus::accepted);
    }
    REQUIRE(
        submit(Seat::two,
               RunIbmJob{0, {}, MoveProcesses{NodeId::d3, NodeId::c2, 1}}) ==
        CommandStatus::accepted);
    end(Seat::two);
    end(Seat::two);
  };
  REQUIRE(submit(Seat::one,
                 SetupCommand{MicrosoftSetup{
                     NodeId::a1, {NodeId::a2, NodeId::b1, NodeId::a1}}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two,
                 SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}}) ==
          CommandStatus::accepted);
  end(Seat::one);
  REQUIRE(submit(Seat::one, BuildService{ServiceType::build_server,
                                         NodeId::b2,
                                         {NodeId::a2}}) ==
          CommandStatus::accepted);
  end(Seat::one);
  end(Seat::one);
  ibm(6);

  end(Seat::one);
  REQUIRE(submit(Seat::one, CompileModule{12, {NodeId::b1, NodeId::b2}}) ==
          CommandStatus::accepted);
  end(Seat::one);
  end(Seat::one);
  ibm(8);

  const auto before = match.view_for(Seat::one);
  REQUIRE(before.turn->phase_offer == Effect::data_synchronization);
  CHECK(submit(Seat::one, DrawCard{}) == CommandStatus::wrong_phase);
  REQUIRE(submit(Seat::one, UseEffect{12, {}}) == CommandStatus::accepted);
  const auto after = match.view_for(Seat::one);
  CHECK_FALSE(after.turn->phase_offer);
  CHECK(after.hand_sizes[0] == before.hand_sizes[0] + 1);
  CHECK(after.hand_sizes[1] == before.hand_sizes[1] + 1);
  CHECK(after.standard->licenses[node_index(NodeId::a2)] ==
        before.standard->licenses[node_index(NodeId::a2)] + 1);
  CHECK(after.turn->phase == Phase::init);
}

TEST_CASE("Public Firewall responses can be ordered and resubmitted after the "
          "same seeded roll") {
  MatchSession match(703, MatchMode::standard);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(submit(seat, command) == CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d2, NodeId::c2}}});
  play(Seat::two, SetupCommand{IbmSetup{NodeId::a1, IbmOperator::compiler}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{9, {NodeId::d2}});
  play(Seat::one, EndTurn{});
  play(Seat::one, EndTurn{});
  play(Seat::two, SubmitIbmJob{32, JobColumn::recruit});
  play(Seat::two, EndTurn{});
  play(Seat::two, CompileModule{8, {NodeId::a1}});
  play(Seat::two, EndTurn{});
  play(Seat::two, RunIbmJob{0, NodeId::a1, {}});
  play(Seat::two, RunIbmJob{1, NodeId::a1, {}});
  play(Seat::two, RunIbmJob{0, {}, MoveProcesses{NodeId::a1, NodeId::a2, 1}});
  play(Seat::two, EndTurn{});
  play(Seat::two, EndTurn{});
  play(Seat::one, EndTurn{});
  play(Seat::one, StartBattle{NodeId::a2});
  play(Seat::two, BattleResponse{});

  const auto rolled = match.view_for(Seat::one).battle_effects;
  REQUIRE(rolled);
  CHECK(rolled == match.view_for(Seat::two).battle_effects);
  CHECK((rolled->rolls == std::array<std::size_t, 2>{3, 2}));
  CHECK_FALSE(rolled->responder);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::two, BattleResponse{});
  CHECK(match.view_for(Seat::one).battle_effects == rolled);

  play(Seat::one, OrderBattleEffects{Seat::two});
  CHECK(submit(Seat::two, ChooseBattleEffects{{8, 8}}) ==
        CommandStatus::invalid_effect);
  play(Seat::two, ChooseBattleEffects{{8}});
  CHECK(match.view_for(Seat::one).battle_effects->responder == Seat::one);
  play(Seat::one, ChooseBattleEffects{});
  play(Seat::one, RestoreResponse{});

  const auto after = match.view_for(Seat::one);
  CHECK_FALSE(after.battle_effects);
  CHECK((after.board[node_index(NodeId::a2)].processes == SeatCounts{0, 1}));
  REQUIRE(after.play_areas[0].size() == 1);
  CHECK(after.play_areas[0].front().id == 9);
  CHECK(after.play_areas[1].empty());
  CHECK(after.discard_size == 1);
  const auto replay = MatchSession::replay(match.record());
  REQUIRE(replay);
  auto replayed_view = replay->view_for(Seat::one);
  replayed_view.revision = after.revision;
  CHECK(replayed_view == after);
  CHECK(replay->log_for(Seat::two) == match.log_for(Seat::two));
}

TEST_CASE("Data Corruption removes all matching enemy pieces before System "
          "Restore and discards only after responses") {
  MatchSession match(399, MatchMode::standard);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(submit(seat, command) == CommandStatus::accepted);
  };
  const auto skip_microsoft = [&](std::optional<CardId> discard = {}) {
    play(Seat::one, EndTurn{});
    play(Seat::one, EndTurn{});
    if (discard)
      play(Seat::one, DiscardCard{*discard});
    play(Seat::one, EndTurn{});
  };
  const auto move = [&](std::size_t job, NodeId from, NodeId to,
                        std::size_t count) {
    play(Seat::two, RunIbmJob{job, {}, MoveProcesses{from, to, count}});
  };

  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a3, {NodeId::a2, NodeId::b4, NodeId::b3}}});
  play(Seat::two, SetupCommand{IbmSetup{NodeId::d1, IbmOperator::compiler}});
  skip_microsoft();

  play(Seat::two, SubmitIbmJob{16, JobColumn::move});
  play(Seat::two, SubmitIbmJob{19, JobColumn::build});
  play(Seat::two, EndTurn{});
  play(Seat::two, EndTurn{});
  play(Seat::two, RunIbmJob{0, NodeId::d1, {}});
  move(0, NodeId::d1, NodeId::d2, 6);
  move(1, NodeId::d2, NodeId::c1, 6);
  play(Seat::two, RunIbmJob{0, NodeId::c1, {}});
  play(Seat::two, EndTurn{});
  play(Seat::two, EndTurn{});
  skip_microsoft();

  play(Seat::two, SubmitIbmJob{25, JobColumn::move});
  play(Seat::two, EndTurn{});
  play(Seat::two, EndTurn{});
  play(Seat::two, RunIbmJob{0, NodeId::d1, {}});
  move(0, NodeId::c1, NodeId::b3, 5);
  move(1, NodeId::b3, NodeId::a2, 4);
  move(2, NodeId::b3, NodeId::c1, 1);
  play(Seat::two, RunIbmJob{0, NodeId::a2, {}});
  play(Seat::two, EndTurn{});
  play(Seat::two, EndTurn{});
  skip_microsoft(30);

  play(Seat::two, SubmitIbmJob{38, JobColumn::recruit});
  play(Seat::two, EndTurn{});
  const auto before = match.view_for(Seat::two);
  CHECK(submit(Seat::two,
               CompileModule{26, {NodeId::d1, NodeId::c1, NodeId::c1}}) ==
        CommandStatus::invalid_compilation_pieces);
  play(Seat::two, CompileModule{26, {NodeId::d1, NodeId::c1, NodeId::a2}});
  const auto waiting = match.view_for(Seat::two);
  CHECK((waiting.restore_order == std::vector{RestorePrompt{NodeId::a2, 1},
                                              RestorePrompt{NodeId::c1, 1},
                                              RestorePrompt{NodeId::c2, 1}}));
  CHECK(waiting.restore_order == match.view_for(Seat::one).restore_order);
  CHECK(waiting.scores[1] == before.scores[1] + 4);
  CHECK(waiting.standard->license_supply ==
        before.standard->license_supply + 3);
  CHECK(waiting.discard_size == before.discard_size);
  CHECK(std::holds_alternative<AbandonedHost>(
      waiting.board[node_index(NodeId::c1)].slots[0]));
  CHECK(waiting.board[node_index(NodeId::b4)] ==
        before.board[node_index(NodeId::b4)]);
  for (const auto &prompt : waiting.restore_order) {
    const auto index = node_index(prompt.from);
    CHECK(waiting.board[index].processes[0] == 0);
    CHECK(waiting.board[index].processes[1] ==
          before.board[index].processes[1]);
  }
  CHECK(submit(Seat::one, ChooseRestoreNode{NodeId::c2}) ==
        CommandStatus::restore_order_required);
  CHECK(submit(Seat::two, ChooseRestoreNode{NodeId::b4}) ==
        CommandStatus::restore_order_required);
  play(Seat::two, ChooseRestoreNode{NodeId::c2});
  CHECK(match.view_for(Seat::one).restore == RestorePrompt{NodeId::c2, 1});
  play(Seat::one, RestoreResponse{});
  play(Seat::two, ChooseRestoreNode{NodeId::c1});
  play(Seat::one, RestoreResponse{});
  CHECK(match.view_for(Seat::one).restore == RestorePrompt{NodeId::a2, 1});
  play(Seat::one, RestoreResponse{});
  CHECK(match.view_for(Seat::two).top_discard->name == "Data Corruption");
  CHECK(match.view_for(Seat::two).play_areas[1].empty());
  const auto replay = MatchSession::replay(match.record());
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::two) == match.view_for(Seat::two));
  CHECK(replay->log_for(Seat::one) == match.log_for(Seat::one));
}

namespace {

struct StandardEffectMatch {
  MatchSession match;

  StandardEffectMatch(std::uint32_t seed, MicrosoftSetup microsoft, NodeId home)
      : match(seed, MatchMode::standard) {
    play(Seat::one, SetupCommand{microsoft});
    play(Seat::two, SetupCommand{IbmSetup{home, IbmOperator::compiler}});
  }

  void play(Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  }

  void microsoft(Command command) {
    play(Seat::one, command);
  }

  void finish_microsoft() {
    microsoft(EndTurn{});
    microsoft(EndTurn{});
  }

  void ibm_recruits(CardId card, std::size_t jobs, NodeId home = NodeId::a1,
                    NodeId to = NodeId::a2, std::size_t moving = 1) {
    play(Seat::two, SubmitIbmJob{card, JobColumn::recruit});
    play(Seat::two, EndTurn{});
    play(Seat::two, EndTurn{});
    for (std::size_t job = 0; job < jobs; ++job)
      play(Seat::two, RunIbmJob{job, home, {}});
    play(Seat::two, RunIbmJob{0, {}, MoveProcesses{home, to, moving}});
    play(Seat::two, EndTurn{});
    play(Seat::two, EndTurn{});
  }

  PlayerView view(Seat seat = Seat::one) const {
    return match.view_for(seat);
  }
};

constexpr MicrosoftSetup storage_build_setup{
    NodeId::d3, {NodeId::c1, NodeId::c2, NodeId::d3}};

}  // namespace

TEST_CASE("Cron Job launches a normal battle without using a Run action") {
  StandardEffectMatch game(
      6, {NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}, NodeId::a1);
  game.microsoft(EndTurn{});
  game.microsoft(
      BuildService{ServiceType::build_server, NodeId::b2, {NodeId::c1}});
  game.finish_microsoft();
  game.ibm_recruits(4, 2);
  game.microsoft(EndTurn{});
  game.microsoft(CompileModule{21, {NodeId::d3, NodeId::b2}});
  game.finish_microsoft();
  game.ibm_recruits(3, 3);

  game.microsoft(EndTurn{});
  CHECK(game.view().turn->phase_offer == Effect::cron_job);
  game.microsoft(UseEffect{21, NodeId::a2});
  REQUIRE(game.view(Seat::two).battle);
  CHECK(game.view(Seat::two).battle->responder() == Seat::two);
  game.play(Seat::two, BattleResponse{});
  CHECK(game.view().turn->actions_spent == 0);
}

TEST_CASE("Garbage Collection draws privately and opens System Restore once") {
  StandardEffectMatch game(2, storage_build_setup, NodeId::a1);
  game.microsoft(EndTurn{});
  game.microsoft(
      BuildService{ServiceType::build_server, NodeId::b3, {NodeId::c1}});
  game.microsoft(IssueLicense{38, NodeId::c1});
  game.finish_microsoft();
  game.ibm_recruits(42, 2);
  game.microsoft(EndTurn{});
  game.microsoft(BuildService{
      ServiceType::build_server, NodeId::b2, {NodeId::c1, NodeId::c1}});
  game.finish_microsoft();
  game.ibm_recruits(14, 3);

  game.microsoft(EndTurn{});
  game.microsoft(CompileModule{47, {NodeId::b3, NodeId::c2, NodeId::b2}});
  const auto before = game.view();
  game.microsoft(UseEffect{47, NodeId::c1});
  CHECK(game.view(Seat::two).restore == RestorePrompt{NodeId::c1, 1});
  CHECK(game.view().hand.size() == before.hand.size() + 1);
  CHECK(game.match.log_for(Seat::one).back().card.has_value());
  CHECK_FALSE(game.match.log_for(Seat::two).back().card);
  game.microsoft(RestoreResponse{});
  CHECK(game.match.submit(Seat::one, game.match.revision(),
                          UseEffect{47, NodeId::b1}) ==
        CommandStatus::invalid_effect);
}

TEST_CASE("Sandbox prevents Interrupt damage while preserving both prompts") {
  StandardEffectMatch game(479, storage_build_setup, NodeId::a1);
  game.microsoft(EndTurn{});
  game.microsoft(
      BuildService{ServiceType::build_server, NodeId::c1, {NodeId::c1}});
  game.finish_microsoft();
  game.ibm_recruits(4, 2);
  game.microsoft(EndTurn{});
  game.microsoft(CompileModule{39, {NodeId::c1, NodeId::c2}});
  game.microsoft(StartBattle{NodeId::a2});
  REQUIRE(game.view(Seat::two).battle->responder() == Seat::two);
  game.play(Seat::two, BattleResponse{3});
  REQUIRE(game.view().battle->responder() == Seat::one);
  game.microsoft(BattleResponse{});
  const auto after = game.view();
  CHECK_FALSE(after.restore);
  CHECK((after.board[node_index(NodeId::a2)].processes == ProcessCounts{1, 0}));
  CHECK(after.top_discard->name == "Kernel Interrupt");
}

TEST_CASE("Root Privileges scores exactly the ruled nodes and discards") {
  StandardEffectMatch game(242, storage_build_setup, NodeId::a1);
  game.microsoft(EndTurn{});
  game.microsoft(
      BuildService{ServiceType::build_server, NodeId::c1, {NodeId::c1}});
  game.microsoft(IssueLicense{15, NodeId::c1});
  game.finish_microsoft();
  game.ibm_recruits(8, 2);
  game.microsoft(EndTurn{});
  game.microsoft(BuildService{
      ServiceType::build_server, NodeId::d1, {NodeId::c1, NodeId::c1}});
  game.microsoft(IssueLicense{39, NodeId::c1});
  game.finish_microsoft();
  game.ibm_recruits(42, 3);
  game.microsoft(EndTurn{});
  game.microsoft(IssueLicense{38, NodeId::c1});
  game.microsoft(BuildService{ServiceType::build_server,
                              NodeId::d2,
                              {NodeId::c1, NodeId::c1, NodeId::c1}});
  game.finish_microsoft();
  game.ibm_recruits(45, 4);

  game.microsoft(EndTurn{});
  game.microsoft(
      CompileModule{36, {NodeId::c1, NodeId::c2, NodeId::d1, NodeId::d2}});
  game.finish_microsoft();
  game.ibm_recruits(43, 5);

  const auto before = game.view();
  game.microsoft(UseEffect{36, {}});
  const auto after = game.view();
  CHECK(after.scores[0] == before.scores[0] + 10);
  CHECK(after.play_areas[0].empty());
  CHECK(after.top_discard->name == "Root Privileges");
}

TEST_CASE("Data Exfiltration repeats the same card after undo and scores its "
          "former owner") {
  StandardEffectMatch game(9, storage_build_setup, NodeId::a1);
  game.microsoft(EndTurn{});
  game.microsoft(
      BuildService{ServiceType::build_server, NodeId::c1, {NodeId::c1}});
  game.microsoft(IssueLicense{39, NodeId::c1});
  game.finish_microsoft();
  game.ibm_recruits(38, 2);
  game.microsoft(EndTurn{});
  game.microsoft(BuildService{
      ServiceType::build_server, NodeId::d1, {NodeId::c1, NodeId::c1}});
  game.finish_microsoft();
  game.ibm_recruits(29, 3);
  game.microsoft(EndTurn{});
  game.microsoft(CompileModule{43, {NodeId::c1, NodeId::c2, NodeId::d1}});
  game.finish_microsoft();
  game.ibm_recruits(8, 4);

  const auto before = game.view();
  game.microsoft(UseEffect{43, {}});
  const auto after = game.view();
  const auto other = game.view(Seat::two);
  const auto log_one = game.match.log_for(Seat::one);
  const auto log_two = game.match.log_for(Seat::two);
  CHECK(after.scores[1] == before.scores[1] + 1);
  CHECK(after.hand_sizes[0] == before.hand_sizes[0] + 1);
  CHECK(after.hand_sizes[1] == before.hand_sizes[1] - 1);
  CHECK(after.hand.back().face == log_one.back().card);
  CHECK(log_one.back().card == log_two.back().card);
  REQUIRE(game.match.undo(game.match.revision()) == CommandStatus::accepted);
  game.microsoft(UseEffect{43, {}});
  CHECK(game.view().hand == after.hand);
  CHECK(game.view(Seat::two).hand == other.hand);
  CHECK(game.match.log_for(Seat::one) == log_one);
  CHECK(game.match.log_for(Seat::two) == log_two);
  CHECK(game.match.submit(Seat::one, game.match.revision(),
                          UseEffect{43, {}}) == CommandStatus::invalid_effect);
}

TEST_CASE("Intrusion Prevention adds a defender hit on a zero roll") {
  StandardEffectMatch game(
      2, {NodeId::a1, {NodeId::b1, NodeId::a2, NodeId::a1}}, NodeId::d3);
  game.microsoft(EndTurn{});
  game.microsoft(CompileModule{38, {NodeId::a2}});
  game.finish_microsoft();
  game.play(Seat::two, SubmitIbmJob{14, JobColumn::battle});
  game.play(Seat::two, EndTurn{});
  game.play(Seat::two, EndTurn{});
  game.play(Seat::two, RunIbmJob{0, NodeId::d3, {}});
  game.play(Seat::two,
            RunIbmJob{0, {}, MoveProcesses{NodeId::d3, NodeId::c2, 4}});
  game.play(Seat::two, RunIbmJob{0, NodeId::c2, {}});
  game.microsoft(BattleResponse{});
  REQUIRE(game.view().battle_effects);
  CHECK(game.view().battle_effects->rolls[1] == 0);
  game.microsoft(ChooseBattleEffects{{38}});
  CHECK(game.view().board[node_index(NodeId::c2)].processes[1] == 3);
  CHECK(game.view().play_areas[0].empty());
}

TEST_CASE(
    "Brute Force adds an extra hit and scores one point for the defender") {
  StandardEffectMatch game(
      48, {NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}, NodeId::d3);
  game.microsoft(EndTurn{});
  game.microsoft(
      BuildService{ServiceType::build_server, NodeId::b3, {NodeId::a2}});
  game.finish_microsoft();
  game.ibm_recruits(23, 2, NodeId::d3, NodeId::c2, 2);
  game.microsoft(EndTurn{});
  game.microsoft(CompileModule{15, {NodeId::a1, NodeId::b3}});
  game.microsoft(StartBattle{NodeId::c2});
  game.play(Seat::two, BattleResponse{});
  REQUIRE(game.view().battle_effects);
  CHECK(game.view().battle_effects->rolls[0] > 0);
  game.microsoft(ChooseBattleEffects{{15}});
  CHECK(game.view().scores[1] == 1);
  CHECK(game.view().board[node_index(NodeId::c2)].processes[1] == 0);
  REQUIRE(game.view().play_areas[0].size() == 1);
  CHECK(game.view().play_areas[0].front().id == 15);
}

TEST_CASE("GNU setup and Commit Code put private Source cards into the Repo") {
  MatchSession match(42, MatchMode::microsoft_gnu);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  REQUIRE(submit(Seat::one,
                 SetupCommand{MicrosoftSetup{
                     NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}}) ==
          CommandStatus::accepted);
  REQUIRE(submit(Seat::two,
                 SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}}) ==
          CommandStatus::invalid_setup);
  REQUIRE(submit(Seat::two, SetupCommand{GnuSetup{}}) ==
          CommandStatus::accepted);
  for (int steps = 0; steps < 3; ++steps)
    REQUIRE(submit(Seat::one, EndTurn{}) == CommandStatus::accepted);

  const auto microsoft_view = match.view_for(Seat::one);
  const auto gnu_view = match.view_for(Seat::two);
  REQUIRE(gnu_view.gnu);
  CHECK_FALSE(gnu_view.ibm_queue);
  CHECK(gnu_view.gnu->repo_size == 3);
  CHECK(microsoft_view.gnu->repo_size == 3);
  CHECK(microsoft_view.gnu->sources.empty());
  REQUIRE(gnu_view.gnu->sources.size() == 3);
  CHECK(gnu_view.gnu->sources[0].id == 1);
  CHECK(gnu_view.gnu->sources[1].id == 22);
  CHECK(gnu_view.gnu->sources[2].id == 36);
  for (const auto &entry : match.log_for(Seat::one)) {
    if (entry.kind == EventKind::source_added)
      CHECK_FALSE(entry.card);
  }

  SECTION("Commit Code enforces Repo capacity and keeps identity private") {
    REQUIRE(submit(Seat::two, CommitCode{8}) == CommandStatus::wrong_phase);
    REQUIRE(submit(Seat::two, EndTurn{}) == CommandStatus::accepted);
    REQUIRE(submit(Seat::two, CommitCode{8}) == CommandStatus::accepted);
    CHECK(match.log_for(Seat::two).back().card->name == "Firewall");
    CHECK_FALSE(match.log_for(Seat::one).back().card);
    REQUIRE(submit(Seat::two, CommitCode{6}) == CommandStatus::accepted);
    REQUIRE(submit(Seat::two, CommitCode{26}) == CommandStatus::accepted);
    CHECK(match.view_for(Seat::two).gnu->repo_size == 5);
    CHECK(match.view_for(Seat::two).hand.empty());
    CHECK(match.view_for(Seat::one).top_discard->name == "Data Corruption");
  }

  SECTION("Distribute uses distinct matching Sources and scores new Adoption") {
    REQUIRE(submit(Seat::two, Distribute{NodeId::a1, {1}}) ==
            CommandStatus::invalid_source);
    REQUIRE(submit(Seat::two, Distribute{NodeId::b1, {1}}) ==
            CommandStatus::accepted);
    REQUIRE(submit(Seat::two, Distribute{NodeId::d3, {22}}) ==
            CommandStatus::invalid_adoption);
    REQUIRE(submit(Seat::two, Distribute{NodeId::a1, {36}}) ==
            CommandStatus::accepted);
    const auto after = match.view_for(Seat::one);
    CHECK(after.gnu->adopted[node_index(NodeId::b1)]);
    CHECK(after.gnu->adopted[node_index(NodeId::a1)]);
    CHECK(after.gnu->repo_size == 1);
    CHECK(after.scores[1] == 1);
    const auto replayed = MatchSession::replay(match.record());
    REQUIRE(replayed);
    CHECK(replayed->view_for(Seat::one) == after);
    CHECK(replayed->view_for(Seat::two) == match.view_for(Seat::two));
  }
}

TEST_CASE("GNU Clean Install, Maintainers and Sync actions share the process "
          "reserve") {
  MatchSession match(42, MatchMode::microsoft_gnu);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(submit(seat, command) == CommandStatus::accepted);
  };
  const auto finish = [&](Seat seat, int count) {
    for (int step = 0; step < count; ++step)
      play(seat, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  finish(Seat::one, 3);

  SECTION("Adoption provides a reusable, once-per-turn compilation piece") {
    play(Seat::two, Distribute{NodeId::a1, {36}});
    finish(Seat::two, 1);
    play(Seat::two, CompileModule{8, {NodeId::a1}});
    const auto gnu = match.view_for(Seat::two);
    CHECK(gnu.gnu->activated[node_index(NodeId::a1)]);
    CHECK(gnu.play_areas[1].front().id == 8);
  }

  SECTION("Clean Install waits for System Restore before any further action") {
    play(Seat::two, Distribute{NodeId::b1, {1}});
    CHECK(submit(Seat::two, CleanInstall{NodeId::b1, {22, 36}}) ==
          CommandStatus::wrong_phase);
    finish(Seat::two, 4);
    finish(Seat::one, 3);
    REQUIRE(submit(Seat::two, CleanInstall{NodeId::b1, {22, 22}}) ==
            CommandStatus::invalid_source);
    play(Seat::two, CleanInstall{NodeId::b1, {22, 36}});
    const auto installed = match.view_for(Seat::two);
    const auto &node = installed.board[node_index(NodeId::b1)];
    CHECK((node.processes == ProcessCounts{0, 1}));
    CHECK(std::get<Service>(node.slots[0]).type == ServiceType::distribution);
    CHECK(installed.gnu->repo_size == 0);
    CHECK(installed.gnu->maintainers == 1);
    CHECK(installed.gnu->reserve == 8);
    CHECK(installed.scores[1] == 1);
    CHECK(installed.restore == RestorePrompt{NodeId::b1, 1});
    CHECK(submit(Seat::two, EndTurn{}) ==
          CommandStatus::restore_response_required);
    play(Seat::one, RestoreResponse{});
    finish(Seat::two, 1);
    play(Seat::two, TrainMaintainer{6});
    finish(Seat::two, 1);
    const auto before_draw = match.view_for(Seat::two);
    CHECK(before_draw.gnu->maintainers == 2);
    CHECK_FALSE(before_draw.gnu->sync_drew);
    play(Seat::two, MoveProcesses{NodeId::b1, NodeId::d1, 1});
    play(Seat::two, GnuSyncAction{NodeId::d1, GnuSyncKind::organize});
    CHECK(submit(Seat::two, GnuSyncAction{NodeId::b1, GnuSyncKind::recruit}) ==
          CommandStatus::action_limit);
    finish(Seat::two, 1);
    const auto after_draw = match.view_for(Seat::two);
    CHECK(after_draw.gnu->adopted[node_index(NodeId::d1)]);
    CHECK(after_draw.gnu->reserve == 8);
    CHECK(after_draw.scores[1] == 2);
    CHECK(after_draw.gnu->sync_drew);
    CHECK(after_draw.hand.size() == before_draw.hand.size() + 2);
    const auto replayed = MatchSession::replay(match.record());
    REQUIRE(replayed);
    CHECK(replayed->view_for(Seat::two) == after_draw);
  }
}

TEST_CASE(
    "Copyleft always pauses movement and protects Source and reveal logs") {
  MatchSession match(42, MatchMode::microsoft_gnu);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(submit(seat, command) == CommandStatus::accepted);
  };
  const auto finish = [&](Seat seat, int count) {
    for (int step = 0; step < count; ++step)
      play(seat, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  finish(Seat::one, 3);

  SECTION("A two-move March pauses once at each adopted destination") {
    play(Seat::two, Distribute{NodeId::b1, {1}});
    play(Seat::two, Distribute{NodeId::a1, {36}});
    finish(Seat::two, 4);
    finish(Seat::one, 1);
    play(Seat::one, March{{NodeId::b2, NodeId::a1, 1},
                          MoveProcesses{NodeId::a1, NodeId::b1, 1}});
    CHECK(match.view_for(Seat::one).gnu->copyleft == NodeId::a1);
    CHECK(match.view_for(Seat::two).gnu->copyleft == NodeId::a1);
    CHECK(
        match.view_for(Seat::one).board[node_index(NodeId::b1)].processes[0] ==
        1);
    CHECK(submit(Seat::one, CopyleftResponse{}) ==
          CommandStatus::invalid_copyleft);
    play(Seat::one, CopyleftResponse{47});
    CHECK(match.view_for(Seat::two).gnu->copyleft == NodeId::b1);
    play(Seat::one, CopyleftResponse{18});
    const auto after = match.view_for(Seat::two);
    CHECK_FALSE(after.gnu->copyleft);
    CHECK(after.gnu->sources.back().id == 18);
    CHECK_FALSE(match.log_for(Seat::one).back().card);
    CHECK(after.turn->actions_spent == 1);
    CHECK(after.board[node_index(NodeId::b1)].processes[0] == 2);
  }

  SECTION("A player with no matching card still answers Copyleft") {
    play(Seat::two, Distribute{NodeId::a2, {36}});
    finish(Seat::two, 4);
    finish(Seat::one, 1);
    play(Seat::one, MoveProcesses{NodeId::a1, NodeId::a2, 1});
    CHECK(match.view_for(Seat::one).gnu->copyleft == NodeId::a2);
    CHECK(submit(Seat::one, EndTurn{}) == CommandStatus::copyleft_required);
    CHECK(submit(Seat::one, CopyleftResponse{18}) ==
          CommandStatus::invalid_copyleft);
    const auto before = match.view_for(Seat::one);
    play(Seat::one, CopyleftResponse{});
    CHECK(match.view_for(Seat::one).hand == before.hand);
    const auto after = match.view_for(Seat::two);
    CHECK(after.gnu->sources.back().id == 41);
    const auto reveals = [](const std::vector<LogEntry> &log) {
      return std::ranges::count(log, EventKind::private_card, &LogEntry::kind);
    };
    CHECK(reveals(match.log_for(Seat::one)) == 0);
    CHECK(reveals(match.log_for(Seat::two)) == before.hand.size());
    REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
    play(Seat::one, CopyleftResponse{});
    CHECK(match.view_for(Seat::two).gnu == after.gnu);
  }

  SECTION("Community Defense reverses dice and removing Adoption triggers "
          "Copyleft") {
    play(Seat::two, Distribute{NodeId::b1, {1}});
    finish(Seat::two, 4);
    finish(Seat::one, 1);
    play(Seat::one, StartBattle{NodeId::b1});
    CHECK(submit(Seat::one, EndTurn{}) ==
          CommandStatus::battle_response_required);
    play(Seat::two, BattleResponse{});
    const auto result = match.log_for(Seat::one).back().battle_result;
    REQUIRE(result);
    CHECK((result->rolls == std::array<std::size_t, 2>{1, 2}));
    CHECK(result->defender_tokens_lost == 1);
    CHECK_FALSE(match.view_for(Seat::two).gnu->adopted[node_index(NodeId::b1)]);
    CHECK(match.view_for(Seat::one).gnu->copyleft == NodeId::b1);
    play(Seat::one, CopyleftResponse{18});
    CHECK(match.view_for(Seat::one).scores[0] == 1);
    const auto replayed = MatchSession::replay(match.record());
    REQUIRE(replayed);
    CHECK(replayed->view_for(Seat::two) == match.view_for(Seat::two));
  }
}

TEST_CASE("Losing a GNU Distribution trims the Repo and resolves simultaneous "
          "Copyleft in the selected order") {
  MatchSession match(42, MatchMode::microsoft_gnu);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(submit(seat, command) == CommandStatus::accepted);
  };
  const auto end = [&](Seat seat, int count = 1) {
    for (int step = 0; step < count; ++step)
      play(seat, EndTurn{});
  };
  const auto garrison = [&](std::optional<CardId> discard = {}) {
    end(Seat::one);
    play(Seat::one, RollOut{});
    play(Seat::one, MoveProcesses{NodeId::a2, NodeId::a1, 1});
    end(Seat::one);
    if (discard)
      play(Seat::one, DiscardCard{*discard});
    end(Seat::one);
  };
  const auto commit = [&](std::initializer_list<CardId> cards) {
    end(Seat::two);
    for (auto card : cards)
      play(Seat::two, CommitCode{card});
    end(Seat::two, 3);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::b1, NodeId::a1, NodeId::a2}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  garrison();
  play(Seat::two, Distribute{NodeId::b1, {1}});
  end(Seat::two, 4);
  garrison();
  play(Seat::two, CleanInstall{NodeId::b1, {22, 36}});
  play(Seat::one, RestoreResponse{});
  commit({8, 6, 26, 15});
  garrison(47);
  commit({23, 39});
  garrison(46);
  commit({21, 28});
  garrison(7);
  commit({3, 13});
  garrison(18);
  commit({32, 4});
  garrison(12);
  commit({37, 17});
  garrison(41);
  commit({25, 16});

  end(Seat::one);
  play(Seat::one, MoveProcesses{NodeId::a1, NodeId::b1, 4});
  play(Seat::one, CopyleftResponse{27});
  play(Seat::one, StartBattle{NodeId::b1});
  play(Seat::two, BattleResponse{});
  play(Seat::one, RestoreResponse{});
  play(Seat::one, StartBattle{NodeId::b1});
  play(Seat::two, BattleResponse{});

  const auto waiting = match.view_for(Seat::two);
  CHECK(waiting.gnu->maintainers == 0);
  CHECK(waiting.gnu->trim_repo_count == 1);
  CHECK((waiting.gnu->response_choices ==
         std::vector{GnuResponse::copyleft, GnuResponse::repo}));
  for (const auto &source : waiting.gnu->sources) {
    CHECK(source.face.suit != "Network");
    CHECK(source.face.suit != "Root");
  }
  CHECK(submit(Seat::two, TrimRepo{{26}}) == CommandStatus::gnu_order_required);
  play(Seat::one, OrderGnuResponses{GnuResponse::repo});
  play(Seat::two, TrimRepo{{26}});
  play(Seat::one, CopyleftResponse{9});
  const auto final = match.view_for(Seat::one);
  CHECK(final.gnu->repo_size == 5);
  CHECK(final.gnu->response_choices.empty());
  CHECK(final.top_discard->name == "Firewall");
  CHECK(final.scores[0] == 2);
}

TEST_CASE(
    "Campus off-grid regions share edges and touch only their printed nodes") {
  CHECK(campus_locations_are_adjacent(RegionId::f1, RegionId::f2));
  CHECK_FALSE(campus_locations_are_adjacent(RegionId::f1, RegionId::f3));
  CHECK(campus_locations_are_adjacent(RegionId::f5, NodeId::b3));
  CHECK(campus_locations_are_adjacent(NodeId::b3, RegionId::f5));
  CHECK_FALSE(campus_locations_are_adjacent(RegionId::f5, NodeId::a1));
  CHECK_FALSE(campus_locations_are_adjacent(RegionId::f5, RegionId::f5));
}

TEST_CASE(
    "Worm scans and completes a seeded Subroutine without claiming nodes") {
  MatchSession match(42, MatchMode::microsoft_worm);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(submit(seat, command) == CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{WormSetup{WormProfile::thief, RegionId::f2}});
  const auto setup = match.view_for(Seat::one);
  REQUIRE(setup.worm);
  CHECK(setup.worm == match.view_for(Seat::two).worm);
  CHECK(setup.worm->market.size() == 3);
  CHECK(setup.worm->market[0].name == "Dispatch a Job");
  CHECK(setup.worm->modules.size() == 4);
  CHECK(setup.worm->pawn == CampusLocation{RegionId::f2});
  for (int step = 0; step < 3; ++step)
    play(Seat::one, EndTurn{});

  CHECK(submit(Seat::two, WormMove{NodeId::d3, true}) ==
        CommandStatus::move_requires_link);
  play(Seat::two, WormMove{NodeId::b3, true});
  CHECK(submit(Seat::two, WormMove{RegionId::f2, true}) ==
        CommandStatus::wrong_phase);
  play(Seat::two, EndTurn{});
  play(Seat::two, WormScan{});

  const auto scanned = match.view_for(Seat::one);
  CHECK(scanned.board[node_index(NodeId::b3)].ruler() == Seat::one);
  CHECK(std::holds_alternative<std::monostate>(
      scanned.board[node_index(NodeId::b3)].slots[0]));
  CHECK(scanned.worm->modules.back().type == Module::network_interface);
  CHECK(scanned.scores[1] == 1);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::two, WormScan{});
  CHECK(match.view_for(Seat::one).worm == scanned.worm);

  play(Seat::two, RunSubroutine{0, false});
  const auto completed = match.view_for(Seat::two);
  CHECK(completed.scores[1] == 2);
  REQUIRE(completed.worm->completed.size() == 1);
  CHECK(completed.worm->completed[0].name == "Dispatch a Job");
  CHECK(completed.worm->market[0] != setup.worm->market[0]);
  CHECK_FALSE(completed.worm->modules[0].ready);
  CHECK_FALSE(completed.worm->modules[2].ready);
  play(Seat::two, WormMove{NodeId::a2});
  play(Seat::two, EndTurn{});
  play(Seat::two, EndTurn{});
  for (int step = 0; step < 3; ++step)
    play(Seat::one, EndTurn{});

  CHECK(submit(Seat::two, EndTurn{}) == CommandStatus::worm_refresh_required);
  CHECK(submit(Seat::two, WormRefresh{{0, 0, 2}}) ==
        CommandStatus::worm_refresh_required);
  play(Seat::two, WormRefresh{{0, 1, 2}});
  const auto refreshed = match.view_for(Seat::two);
  CHECK(refreshed.worm->modules[0].ready);
  CHECK(refreshed.worm->modules[1].ready);
  CHECK(refreshed.worm->modules[2].ready);
  CHECK_FALSE(refreshed.worm->modules[4].ready);
  const auto replayed = MatchSession::replay(match.record());
  REQUIRE(replayed);
  CHECK(replayed->view_for(Seat::two).worm == refreshed.worm);
  CHECK(replayed->log_for(Seat::one) == match.log_for(Seat::one));
}

TEST_CASE("Worm battles cap rolled hits by Exploits and damage modules instead "
          "of removing the pawn") {
  MatchSession match(42, MatchMode::microsoft_worm);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(submit(seat, command) == CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{WormSetup{WormProfile::thief, RegionId::f2}});
  for (int step = 0; step < 3; ++step)
    play(Seat::one, EndTurn{});
  play(Seat::two, WormMove{NodeId::b3, true});
  play(Seat::two, EndTurn{});

  SECTION("The first process removed makes Microsoft Hostile without scoring") {
    play(Seat::two, StartBattle{NodeId::b3});
    CHECK(match.view_for(Seat::one).battle->responder() == Seat::one);
    play(Seat::one, BattleResponse{});
    const auto after = match.view_for(Seat::two);
    CHECK(after.worm->trust == WormTrust::hostile);
    CHECK(after.scores[1] == 0);
    CHECK_FALSE(after.worm->modules[3].ready);
    CHECK(after.restore == RestorePrompt{NodeId::b3, 1});
    play(Seat::one, RestoreResponse{});
    CHECK(submit(Seat::two, WormMove{NodeId::a2}) ==
          CommandStatus::invalid_worm_action);
  }

  SECTION("The defender selects which module takes the hit after both passes") {
    play(Seat::two, EndTurn{});
    play(Seat::two, EndTurn{});
    play(Seat::one, EndTurn{});
    play(Seat::one, StartBattle{NodeId::b3});
    CHECK(match.view_for(Seat::two).battle->responder() == Seat::two);
    play(Seat::two, BattleResponse{});
    const auto waiting = match.view_for(Seat::one);
    CHECK(waiting.worm->damage_required == 1);
    CHECK(submit(Seat::one, ChooseWormDamage{{2}}) ==
          CommandStatus::worm_damage_required);
    play(Seat::two, ChooseWormDamage{{2}});
    const auto after = match.view_for(Seat::one);
    CHECK(after.worm->pawn == CampusLocation{NodeId::b3});
    CHECK(after.worm->modules[2].damaged);
    CHECK(after.worm->damage_required == 0);
    CHECK(after.board[node_index(NodeId::b3)].processes[0] == 1);
    REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
    play(Seat::two, ChooseWormDamage{{2}});
    CHECK(match.view_for(Seat::one).worm == after.worm);
  }
}

TEST_CASE(
    "Worm profile actions pay with modules and preserve replay outcomes") {
  MatchSession match(42, MatchMode::microsoft_worm);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(submit(seat, command) == CommandStatus::accepted);
  };
  const auto end = [&](Seat seat, int count) {
    for (int step = 0; step < count; ++step)
      play(seat, EndTurn{});
  };
  const auto setup = [&](WormProfile profile) {
    play(Seat::one, SetupCommand{MicrosoftSetup{
                        NodeId::a1, {NodeId::a1, NodeId::a2, NodeId::b1}}});
    play(Seat::two, SetupCommand{WormSetup{profile, RegionId::f2}});
    end(Seat::one, 1);
    play(Seat::one, IssueLicense{47, NodeId::a1});
    end(Seat::one, 2);
    play(Seat::two, WormMove{NodeId::b3, true});
    end(Seat::two, 1);
  };

  SECTION(
      "Thief can raise Trust by giving a Root card and Steal reproducibly") {
    setup(WormProfile::thief);
    CHECK(submit(Seat::two, WormAction{WormAid{0, 8, Module::compiler}}) ==
          CommandStatus::invalid_worm_action);
    play(Seat::two, WormAction{WormAid{0, 8, {}}});
    const auto before = match.view_for(Seat::two);
    CHECK(before.worm->trust == WormTrust::first);
    CHECK(before.scores[1] == 1);
    CHECK(match.view_for(Seat::one).hand.back().id == 8);
    play(Seat::two, WormAction{WormSteal{}});
    const auto stolen = match.view_for(Seat::two);
    CHECK(stolen.hand.size() == before.hand.size() + 1);
    CHECK_FALSE(stolen.worm->modules[1].ready);
    REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
    play(Seat::two, WormAction{WormSteal{}});
    CHECK(match.view_for(Seat::two).hand == stolen.hand);
  }

  SECTION(
      "Recycler salvages a matching public discard and compiles at its pawn") {
    setup(WormProfile::recycler);
    CHECK(match.view_for(Seat::two).public_discards.back().id == 47);
    play(Seat::two, WormAction{WormSalvage{47}});
    CHECK(match.view_for(Seat::two).hand.back().id == 47);
    CHECK(match.view_for(Seat::two).public_discards.empty());
    CHECK(submit(Seat::two, CompileModule{8, {NodeId::a1}}) ==
          CommandStatus::invalid_compilation_pieces);
    play(Seat::two, CompileModule{8, {NodeId::b3}});
    const auto compiled = match.view_for(Seat::two);
    CHECK_FALSE(compiled.worm->modules[3].ready);
    CHECK(compiled.play_areas[1].front().id == 8);
    const auto replay = MatchSession::replay(match.record());
    REQUIRE(replay);
    CHECK(replay->view_for(Seat::two) == compiled);
  }

  SECTION("Ranger terminates a process and ends Run by hiding") {
    setup(WormProfile::ranger);
    play(Seat::two, WormAction{WormTerminate{}});
    CHECK(match.view_for(Seat::two).worm->trust == WormTrust::hostile);
    CHECK(match.view_for(Seat::one).restore == RestorePrompt{NodeId::b3, 1});
    play(Seat::one, RestoreResponse{});
    play(Seat::two, WormAction{WormHideout{}});
    CHECK(match.view_for(Seat::two).turn->phase == Phase::sync);
  }
}

TEST_CASE(
    "Virus uses the public card Log and locks revealed cards until Sync") {
  MatchSession match(42, MatchMode::microsoft_virus);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(submit(seat, command) == CommandStatus::accepted);
  };
  const auto end = [&](Seat seat, int count) {
    for (int step = 0; step < count; ++step)
      play(seat, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a3, {NodeId::a3, NodeId::b4, NodeId::b3}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d1, VirusSuit::storage}});
  end(Seat::one, 1);
  play(Seat::one, IssueLicense{18, NodeId::a3});
  const auto logged = match.view_for(Seat::two);
  CHECK(logged.discard_size == 0);
  REQUIRE(logged.virus->log.size() == 1);
  CHECK(logged.virus->log.front().id == 18);
  CHECK(logged.virus == match.view_for(Seat::one).virus);
  end(Seat::one, 2);

  const auto targeted = match.view_for(Seat::two);
  CHECK(targeted.virus->target == VirusSuit::network);
  CHECK_FALSE(targeted.virus->exposed);
  CHECK(targeted.virus->log.empty());
  CHECK(targeted.top_discard->name == "Process Migration");
  end(Seat::two, 1);
  CHECK(submit(Seat::two,
               VirusAction{VirusRun{VirusRunKind::replicate, 8, NodeId::b1}}) ==
        CommandStatus::invalid_virus_action);
  play(Seat::two, VirusAction{VirusRun{VirusRunKind::store, 8, {}}});
  play(Seat::two, VirusAction{VirusRun{VirusRunKind::infect, 26, NodeId::d1}});
  CHECK(submit(Seat::two, VirusAction{VirusRun{VirusRunKind::score, 26, {}}}) ==
        CommandStatus::card_not_in_hand);
  play(Seat::two,
       VirusAction{VirusRun{VirusRunKind::replicate, 6, NodeId::b1}});
  const auto run = match.view_for(Seat::one);
  CHECK(run.virus->hosts[1] == 2);
  CHECK(run.virus->samples == 1);
  CHECK(run.virus->revealed.size() == 3);
  CHECK(run.hand_sizes[1] == 0);
  end(Seat::two, 1);
  const auto sync = match.view_for(Seat::two);
  CHECK(sync.hand.size() == 3);
  CHECK(sync.virus->revealed.empty());
  end(Seat::two, 1);
  CHECK(match.view_for(Seat::two).hand.size() == 5);
  end(Seat::two, 1);
  end(Seat::one, 3);

  CHECK(match.view_for(Seat::two).virus->exposed);
  CHECK(submit(Seat::two, VirusAction{VirusConvert{NodeId::c1}}) ==
        CommandStatus::invalid_virus_action);
  play(Seat::two, VirusAction{VirusConvert{NodeId::b1}});
  const auto converted = match.view_for(Seat::one);
  CHECK(converted.virus->samples == 0);
  CHECK((converted.board[node_index(NodeId::b1)].processes ==
         ProcessCounts{0, 3}));
  CHECK(converted.restore == RestorePrompt{NodeId::b1, 1});
  const auto replayed = MatchSession::replay(match.record());
  REQUIRE(replayed);
  CHECK(replayed->view_for(Seat::one) == converted);
}

TEST_CASE("Virus battles collect defeated defenders as Samples and Host Loss "
          "discards reproducibly into the Log") {
  MatchSession match(42, MatchMode::microsoft_virus);
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  const auto end = [&](Seat seat, int count) {
    for (int step = 0; step < count; ++step)
      play(seat, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  end(Seat::one, 1);

  SECTION("Removed defending processes become Samples before System Restore") {
    play(Seat::one, StartBattle{NodeId::c1});
    play(Seat::two, BattleResponse{});
    CHECK(match.view_for(Seat::one).virus->samples == 1);
    CHECK(match.view_for(Seat::one).restore == RestorePrompt{NodeId::c1, 1});
  }

  SECTION("Raid can empty a node and a lost host discards a random card") {
    end(Seat::one, 2);
    end(Seat::two, 1);
    play(Seat::two, VirusAction{VirusRun{VirusRunKind::store, 8, {}}});
    end(Seat::two, 3);
    end(Seat::one, 3);
    play(Seat::two,
         VirusAction{VirusRaid{
             NodeId::d3, MoveProcesses{NodeId::d3, NodeId::c1, 4}, false}});
    end(Seat::two, 4);
    end(Seat::one, 1);
    play(Seat::one, March{{NodeId::d1, NodeId::d2, 1},
                          MoveProcesses{NodeId::d2, NodeId::d3, 1}});
    play(Seat::one, StartBattle{NodeId::d3});
    play(Seat::two, BattleResponse{});
    const auto lost = match.view_for(Seat::one);
    CHECK(lost.virus->hosts[2] == 0);
    REQUIRE(lost.virus->log.size() == 1);
    CHECK(lost.scores[0] == 1);
    REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
    play(Seat::two, BattleResponse{});
    CHECK(match.view_for(Seat::one).virus == lost.virus);
  }
}

TEST_CASE(
    "Backbone shuffles printed suits and records topology with the match") {
  MatchSession match(42, MatchMode::prototype, MapKind::backbone);
  const auto initial = match.view_for(Seat::one);
  const auto &map = initial.map;
  REQUIRE(map.find_node("1"));
  REQUIRE(map.find_node("10"));
  REQUIRE(map.find_node("11"));
  const auto first = *map.find_node("1");
  const auto ten = *map.find_node("10");
  const auto eleven = *map.find_node("11");
  CHECK(map.opposite_corner(first) == map.find_node("3"));
  CHECK(map.find_region("F8") == RegionId::f8);
  CHECK(map.adjacent(RegionId::f1, RegionId::f2));
  CHECK_FALSE(map.link_is_open(ten, eleven));
  CHECK(map.link_is_open(first, eleven));
  for (const auto suit : {"Compute", "Storage", "Network"})
    CHECK(std::ranges::count(map.nodes, suit, &CampusNode::suit) == 4);
  CHECK(std::holds_alternative<AbandonedHost>(
      initial.board[node_index(eleven)].slots[0]));
  const auto actor = initial.active;
  REQUIRE(actor == Seat::one);
  REQUIRE(match.submit(actor, match.revision(), MoveProcesses{first, ten, 1}) ==
          CommandStatus::accepted);
  CHECK(match.submit(actor, match.revision(), MoveProcesses{ten, eleven, 1}) ==
        CommandStatus::move_requires_link);
  const auto replay = MatchSession::replay(match.record());
  REQUIRE(replay);
  CHECK(replay->view_for(actor) == match.view_for(actor));
}

TEST_CASE("Firewall keeps its closed links as region boundaries and scores "
          "opening links and controlling Relay") {
  MatchSession match(42, MatchMode::standard, MapKind::firewall);
  const auto submit = [&](Seat seat, Command command) {
    return match.submit(seat, match.revision(), command);
  };
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(submit(seat, command) == CommandStatus::accepted);
  };
  const auto map = match.board_map();
  const auto n = [&](std::string_view name) { return *map.find_node(name); };
  const auto first = n("1");
  const auto enemy = n("3");
  const auto eight = n("8");
  const auto nine = n("9");
  const auto relay = n("10");
  const auto eleven = n("11");
  CHECK(map.relay == relay);
  CHECK_FALSE(map.link_is_open(eight, nine));
  CHECK(map.adjacent(RegionId::f1, RegionId::f6));
  play(Seat::one, SetupCommand{MicrosoftSetup{first, {eight, first, nine}}});
  play(Seat::two, SetupCommand{IbmSetup{enemy, IbmOperator::compiler}});
  play(Seat::one, EndTurn{});

  const auto card = match.view_for(Seat::one).hand.front().id;
  CHECK(submit(Seat::one, MoveProcesses{eight, nine, 1}) ==
        CommandStatus::move_requires_link);
  play(Seat::one, OpenLink{eight, nine, card});
  CHECK(match.board_map().link_is_open(eight, nine));
  CHECK(match.view_for(Seat::one).scores[0] == 1);
  CHECK(submit(Seat::one, OpenLink{n("6"), eleven, card}) ==
        CommandStatus::invalid_open_link);
  play(Seat::one, MoveProcesses{eight, nine, 1});
  CHECK(match.view_for(Seat::one).turn->actions_spent == 1);
  play(Seat::one, EndTurn{});
  play(Seat::one, EndTurn{});
  CHECK(match.view_for(Seat::one).scores[0] == 2);
  const auto replay = MatchSession::replay(match.record());
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::one) == match.view_for(Seat::one));
}

TEST_CASE("Switchboard Shuttle carries the token beyond ordinary links and "
          "draws privately once per turn") {
  MatchSession match(42, MatchMode::prototype, MapKind::switchboard);
  const auto start = match.view_for(Seat::one);
  const auto from = *start.map.find_node("1");
  const auto to = *start.map.find_node("11");
  const auto next = *start.map.find_node("10");
  CHECK(start.map.opposite_corner(from) == start.map.find_node("2"));
  CHECK(start.map.adjacent(RegionId::f9, RegionId::f1));
  CHECK_FALSE(start.map.link_is_open(from, to));
  REQUIRE(match.submit(Seat::one, match.revision(),
                       MoveProcesses{from, to, 1, true}) ==
          CommandStatus::accepted);
  const auto moved = match.view_for(Seat::one);
  CHECK(moved.map.shuttle == to);
  CHECK(moved.hand.size() == start.hand.size() + 1);
  CHECK(match.log_for(Seat::one).back().card.has_value());
  CHECK_FALSE(match.log_for(Seat::two).back().card);
  CHECK(match.submit(Seat::one, match.revision(),
                     MoveProcesses{to, next, 1, true}) ==
        CommandStatus::move_requires_link);
}

TEST_CASE("Partition crossings are disjoint movement links") {
  MatchSession match(42, MatchMode::prototype, MapKind::partition);
  const auto map = match.board_map();
  const auto n = [&](std::string_view name) { return *map.find_node(name); };
  CHECK(map.link_is_open(n("6"), n("10")));
  CHECK(map.link_is_open(n("7"), n("9")));
  CHECK(map.link_is_open(n("11"), n("12")));
  CHECK_FALSE(map.link_is_open(n("6"), n("11")));
  CHECK_FALSE(map.find_node("X"));
  CHECK_FALSE(
      map.adjacent(RegionId::f2, static_cast<NodeId>(campus_node_count + 1)));
}

TEST_CASE("Outage routes through open overlay arms and preserves four hosts") {
  const OutageLayout layout{11, 8, 13};
  MatchSession match(42, MatchMode::prototype, MapKind::outage, layout);
  const auto view = match.view_for(Seat::one);
  const auto &map = view.map;
  CHECK_FALSE(map.find_node("11"));
  CHECK_FALSE(map.find_node("8"));
  CHECK_FALSE(map.find_node("13"));
  const auto n = [&](std::string_view name) { return *map.find_node(name); };
  CHECK(map.link_is_open(n("1"), n("14")));
  CHECK_FALSE(map.link_is_open(n("1"), n("15")));
  CHECK(map.link_is_open(n("3"), n("9")));
  CHECK(map.link_is_open(n("3"), n("12")));
  CHECK(map.link_is_open(n("12"), n("14")));
  CHECK(map.node(n("6")).abandoned_host);
  CHECK(map.node(n("12")).abandoned_host);
  CHECK(map.node(n("14")).abandoned_host);
  CHECK(map.node(n("15")).abandoned_host);
  CHECK(std::ranges::count(map.nodes, true, &CampusNode::abandoned_host) == 4);
  CHECK(match.record().outage == layout);
  const auto replay = MatchSession::replay(match.record());
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::one) == view);

  auto invalid = match.record();
  invalid.outage.brown = 6;
  CHECK_FALSE(MatchSession::replay(invalid));
}

TEST_CASE("Advanced Setup keeps three cards privately and shuffles the return "
          "independently of response order") {
  const MatchConfiguration configuration{.mode = MatchMode::standard,
                                         .advanced = true};
  MatchSession match(42, configuration);
  const auto play = [](MatchSession &game, Seat seat, Command command) {
    REQUIRE(game.submit(seat, game.revision(), command) ==
            CommandStatus::accepted);
  };
  REQUIRE((match.view_for(Seat::one).hand_sizes == SeatCounts{5, 5}));
  play(match, Seat::one,
       SetupCommand{
           MicrosoftSetup{NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(match, Seat::two,
       SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}});
  auto reversed = MatchSession::replay(match.record()).value();
  const auto dealt_one = match.view_for(Seat::one);
  const auto dealt_two = match.view_for(Seat::two);
  CHECK_FALSE(dealt_one.turn);
  CHECK(match.submit(Seat::one, match.revision(), EndTurn{}) ==
        CommandStatus::starting_hand_required);
  const auto keep = [](const PlayerView &view) {
    return KeepStartingHand{
        {view.hand[1].id, view.hand[4].id, view.hand[2].id}};
  };
  const auto first = keep(dealt_one);
  const auto second = keep(dealt_two);
  CHECK(match.submit(Seat::one, match.revision(),
                     KeepStartingHand{
                         {first.cards[0], first.cards[0], first.cards[2]}}) ==
        CommandStatus::invalid_starting_hand);
  play(match, Seat::two, second);
  const auto waiting = match.view_for(Seat::one);
  CHECK_FALSE(waiting.turn);
  CHECK((*waiting.starting_hands_ready == SeatArray<bool>{false, true}));
  CHECK(waiting.hand == dealt_one.hand);
  CHECK(waiting.deck_size == dealt_one.deck_size);
  CHECK_FALSE(match.log_for(Seat::one).back().card);
  play(match, Seat::one, first);

  play(reversed, Seat::one, first);
  play(reversed, Seat::two, second);
  const auto after = match.view_for(Seat::one);
  CHECK_FALSE(after.starting_hands_ready);
  CHECK((after.hand_sizes == SeatCounts{3, 3}));
  CHECK(after.deck_size == dealt_one.deck_size + 4);
  CHECK(after == reversed.view_for(Seat::one));
  for (int phase = 0; phase < 2; ++phase) {
    play(match, Seat::one, EndTurn{});
    play(reversed, Seat::one, EndTurn{});
  }
  CHECK(match.view_for(Seat::one) == reversed.view_for(Seat::one));
  const auto replayed = MatchSession::replay(match.record());
  REQUIRE(replayed);
  CHECK(replayed->view_for(Seat::two) == match.view_for(Seat::two));
}

TEST_CASE("Advanced deck choices are disjoint and preserve the two-seat pool") {
  for (const auto kind :
       {DeckKind::base, DeckKind::extensions, DeckKind::automation}) {
    const auto deck = two_player_deck(kind);
    REQUIRE(deck.size() == 50);
    CHECK(std::ranges::count_if(
              deck, [](const Card &card) { return card.face.interrupt; }) == 5);
    for (const auto &card : deck)
      CHECK(card_by_id(card.id) == card);
  }
  CHECK(two_player_deck(DeckKind::base).back().id <
        two_player_deck(DeckKind::extensions).front().id);
  CHECK(two_player_deck(DeckKind::extensions).back().id <
        two_player_deck(DeckKind::automation).front().id);
}

TEST_CASE("Extensions Free Trial resolves before normal Sync draws") {
  MatchSession match(6, MatchConfiguration{.mode = MatchMode::standard,
                                           .deck = DeckKind::extensions});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{IbmSetup{NodeId::a1, IbmOperator::compiler}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{62, {NodeId::d3}});
  play(Seat::one, EndTurn{});
  const auto pending = match.view_for(Seat::one);
  CHECK(pending.turn->phase_offer == Effect::free_trial);
  play(Seat::one, UseEffect{62, {}});
  const auto after = match.view_for(Seat::one);
  CHECK_FALSE(after.turn->phase_offer);
  CHECK(after.hand.size() == pending.hand.size() + 2);
  CHECK(after.scores[1] == 1);
  CHECK(match.record().deck == DeckKind::extensions);
  const auto replay = MatchSession::replay(match.record());
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::one) == after);
}

TEST_CASE(
    "Stored matches preserve their revision, redo branch, and private views") {
  MatchSession match(42, MatchMode::prototype, MapKind::switchboard);
  const auto from = *match.board_map().find_node("1");
  const auto to = *match.board_map().find_node("11");
  REQUIRE(match.submit(Seat::one, match.revision(),
                       MoveProcesses{from, to, 1, true}) ==
          CommandStatus::accepted);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);

  std::stringstream stream;
  REQUIRE(write_match_record(stream, match.record()));
  const auto record = read_match_record(stream);
  REQUIRE(record);
  auto replay = MatchSession::replay(*record);
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::one) == match.view_for(Seat::one));
  CHECK(replay->view_for(Seat::two) == match.view_for(Seat::two));
  REQUIRE(replay->redo(replay->revision()) == CommandStatus::accepted);
  REQUIRE(match.redo(match.revision()) == CommandStatus::accepted);
  CHECK(replay->view_for(Seat::one) == match.view_for(Seat::one));
  CHECK(replay->log_for(Seat::two) == match.log_for(Seat::two));

  std::istringstream truncated(stream.str().substr(0, 24));
  CHECK_FALSE(read_match_record(truncated));
  std::istringstream trailing(stream.str() + "unexpected");
  CHECK_FALSE(read_match_record(trailing));
}

TEST_CASE("Every recorded command alternative roundtrips its type tag") {
  MatchRecord record{};
  [&]<std::size_t... Index>(std::index_sequence<Index...>) {
    (record.commands.push_back(
         {Seat::one, Command{std::in_place_index<Index>}}),
     ...);
  }(std::make_index_sequence<std::variant_size_v<Command>>{});
  std::stringstream stream;
  REQUIRE(write_match_record(stream, record));
  const auto restored = read_match_record(stream);
  REQUIRE(restored);
  CHECK(restored->commands.size() == record.commands.size());
  std::ostringstream rewritten;
  REQUIRE(write_match_record(rewritten, *restored));
  CHECK(rewritten.str() == stream.str());
}

TEST_CASE("Optional landmarks are placed before cards are dealt") {
  const MatchConfiguration settings{
      .mode = MatchMode::standard, .advanced = true, .landmarks = 2};
  MatchSession match(4, settings);
  auto view = match.view_for(Seat::one);
  const auto first = view.landmark_setup;
  REQUIRE(first);
  CHECK(first->first == opponent(view.active));
  CHECK(view.hand.empty());
  CHECK(match.view_for(Seat::two).hand.empty());
  CHECK(match.submit(view.active, match.revision(), EndTurn{}) ==
        CommandStatus::landmark_setup_required);
  CHECK(match.submit(view.active, match.revision(),
                     PlaceLandmark{NodeId::a1}) == CommandStatus::wrong_turn);

  for (int draw = 0; draw < 2; ++draw) {
    const auto prompt = match.view_for(Seat::one).landmark_setup;
    REQUIRE(prompt);
    if (draw == 1) {
      CHECK(prompt->first == opponent(first->first));
      CHECK(prompt->second != first->second);
    }
    for (const auto &node : match.board_map().nodes) {
      auto map = match.board_map();
      if (map.place_landmark(prompt->second, node.id)) {
        REQUIRE(match.submit(prompt->first, match.revision(),
                             PlaceLandmark{node.id}) ==
                CommandStatus::accepted);
        break;
      }
    }
  }
  const auto placed = match.view_for(Seat::one);
  CHECK_FALSE(placed.landmark_setup);
  CHECK(placed.hand.size() == 5);
  CHECK(match.view_for(Seat::two).hand.size() == 5);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).hand.empty());
  std::stringstream output;
  REQUIRE(write_match_record(output, match.record()));
  const auto restored = read_match_record(output);
  REQUIRE(restored);
  CHECK(restored->landmarks == 2);
  const auto replay = MatchSession::replay(*restored);
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::one) == match.view_for(Seat::one));
}

TEST_CASE(
    "Storage Hub resolves each seat's battle losses before faction effects") {
  MatchSession match(18, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                            .advanced = true,
                                            .landmarks = 1});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  REQUIRE(match.view_for(Seat::two).landmark_setup->second ==
          LandmarkKind::storage_hub);
  play(Seat::two, PlaceLandmark{NodeId::b4});
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  for (const auto seat : {Seat::one, Seat::two}) {
    const auto hand = match.view_for(seat).hand;
    play(seat, KeepStartingHand{{hand[0].id, hand[1].id, hand[2].id}});
  }
  play(Seat::one, EndTurn{});
  play(Seat::one, StartBattle{NodeId::c1});
  play(Seat::two, BattleResponse{});
  const auto waiting = match.view_for(Seat::one).storage_hub;
  REQUIRE(waiting);
  CHECK(waiting == match.view_for(Seat::two).storage_hub);
  CHECK_FALSE(waiting->responder);
  play(Seat::one, OrderStorageHub{Seat::two});
  play(Seat::two, ChooseStorageHub{true});
  CHECK(match.view_for(Seat::two).virus->samples == 0);
  CHECK(match.view_for(Seat::two).board[node_index(NodeId::b4)].processes[1] ==
        1);
  play(Seat::one, ChooseStorageHub{false});
  CHECK_FALSE(match.view_for(Seat::one).storage_hub);
  CHECK(match.view_for(Seat::one).restore == RestorePrompt{NodeId::c1, 1});
}

TEST_CASE("Landmark sites and Compute Hub edges follow the map") {
  BoardMap map;
  CHECK_FALSE(map.place_landmark(LandmarkKind::backup_server, NodeId::b3));
  CHECK(map.place_landmark(LandmarkKind::backup_server, NodeId::a3));
  CHECK_FALSE(map.place_landmark(LandmarkKind::black_market, NodeId::a3));
  CHECK_FALSE(map.place_landmark(LandmarkKind::backup_server, NodeId::b1));
  CHECK_FALSE(map.place_landmark(LandmarkKind::build_cluster, NodeId::a1));
  CHECK(map.place_landmark(LandmarkKind::compute_hub, NodeId::c2));
  CHECK(map.matches(NodeId::c2, "Compute"));
  CHECK(map.matches(NodeId::c2, "Storage"));
  CHECK_FALSE(map.link_is_open(NodeId::a1, NodeId::c2));
  CHECK(map.movement_link(NodeId::a1, NodeId::c2));
}

TEST_CASE(
    "Peer-to-Peer Exchange pauses to give a card and repeats the same take") {
  MatchSession match(0, MatchConfiguration{.mode = MatchMode::microsoft_gnu,
                                           .deck = DeckKind::extensions});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{93, {NodeId::d3}});
  play(Seat::one, EndTurn{});
  play(Seat::one, EndTurn{});
  for (int phase = 0; phase < 4; ++phase)
    play(Seat::two, EndTurn{});
  const auto before = match.view_for(Seat::one);
  play(Seat::one, UseEffect{93, {}});
  const auto received = match.view_for(Seat::one);
  CHECK(received.exchange_giver == Seat::one);
  CHECK(match.view_for(Seat::two).exchange_giver == Seat::one);
  CHECK(received.hand.size() == before.hand.size() + 1);
  CHECK(match.submit(Seat::one, match.revision(), EndTurn{}) ==
        CommandStatus::exchange_gift_required);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::one, UseEffect{93, {}});
  CHECK(match.view_for(Seat::one).hand.back() == received.hand.back());
  play(Seat::one, ExchangeGift{before.hand.front().id});
  CHECK_FALSE(match.view_for(Seat::two).exchange_giver);
  CHECK(match.view_for(Seat::two).hand.back() == before.hand.front());
  CHECK(match.submit(Seat::one, match.revision(), UseEffect{93, {}}) ==
        CommandStatus::invalid_effect);
}

TEST_CASE(
    "Data Broker spends distinct cards before drawing and leaves Init open") {
  MatchSession match(0, MatchConfiguration{.mode = MatchMode::microsoft_gnu,
                                           .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{140, {NodeId::a1}});
  play(Seat::one, EndTurn{});
  play(Seat::one, EndTurn{});
  for (int phase = 0; phase < 4; ++phase)
    play(Seat::two, EndTurn{});
  const auto offered = match.view_for(Seat::one);
  CHECK(offered.turn->phase_offer == Effect::data_broker);
  const auto card = offered.hand.front().id;
  CHECK(match.submit(Seat::one, match.revision(),
                     ChooseEffectCards{140, {card, card}}) ==
        CommandStatus::card_not_in_hand);
  CHECK(match.view_for(Seat::one) == offered);
  play(Seat::one, ChooseEffectCards{140, {card}});
  const auto after = match.view_for(Seat::one);
  CHECK(after.turn->phase == Phase::init);
  CHECK_FALSE(after.turn->phase_offer);
  CHECK(after.hand.size() == offered.hand.size() + 1);
  CHECK(after.top_discard->name == "Data Broker");
  CHECK(after.play_areas[0].empty());
  const auto replayed = MatchSession::replay(match.record());
  REQUIRE(replayed);
  CHECK(replayed->view_for(Seat::one) == after);
}

TEST_CASE("Extensions can remove a compiled card or recover an Interrupt") {
  const bool zero_day = GENERATE(true, false);
  MatchSession match(zero_day ? 9 : 64,
                     MatchConfiguration{.mode = MatchMode::microsoft_gnu,
                                        .deck = DeckKind::extensions});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  const auto end = [&](Seat seat, int count) {
    for (int step = 0; step < count; ++step)
      play(seat, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  end(Seat::one, 1);
  if (zero_day)
    play(Seat::one, CompileModule{89, {NodeId::a1}});
  else
    play(Seat::one,
         BuildService{ServiceType::build_server, NodeId::b3, {NodeId::a2}});
  end(Seat::one, 2);
  if (zero_day) {
    const auto source = match.view_for(Seat::two).gnu->sources.front();
    const auto destination =
        std::ranges::find_if(match.board_map().nodes, [&](const CampusNode
                                                              &node) {
          return source.face.suit == "Root" || node.suit == source.face.suit;
        })->id;
    play(Seat::two, Distribute{destination, {source.id}});
    end(Seat::two, 1);
    play(Seat::two, CompileModule{88, {destination}});
    end(Seat::two, 3);
    CHECK(match.view_for(Seat::one).turn->phase_offer == Effect::zero_day);
    play(Seat::one, ChooseEffectCards{89, {88}});
    const auto view = match.view_for(Seat::one);
    CHECK(view.play_areas[0].empty());
    CHECK(view.play_areas[1].empty());
    CHECK(view.discard_size >= 2);
  } else {
    play(Seat::two, Distribute{NodeId::b1, {53}});
    end(Seat::two, 4);
    end(Seat::one, 1);
    play(Seat::one, CompileModule{73, {NodeId::a1, NodeId::b3}});
    end(Seat::one, 1);
    const auto before = match.view_for(Seat::one);
    CHECK(before.turn->phase_offer == Effect::interrupt_handler);
    play(Seat::one, ChooseEffectCards{73, {53}});
    const auto after = match.view_for(Seat::one);
    CHECK(after.deck_size == before.deck_size);
    CHECK(after.hand.back().id == 53);
    CHECK(after.play_areas[0].front().id == 73);
  }
}

TEST_CASE(
    "Backbone Telemetry counts occupied nodes once and discards at Init") {
  MatchSession match(13, MatchConfiguration{.mode = MatchMode::microsoft_gnu,
                                            .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  const auto end = [&](Seat seat, int count) {
    for (int step = 0; step < count; ++step)
      play(seat, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  end(Seat::one, 1);
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::b2, {NodeId::c1}});
  end(Seat::one, 2);
  end(Seat::two, 4);
  end(Seat::one, 1);
  play(Seat::one, CompileModule{133, {NodeId::d3, NodeId::b2}});
  end(Seat::one, 2);
  end(Seat::two, 3);
  const auto before = match.view_for(Seat::one);
  end(Seat::two, 1);
  const auto after = match.view_for(Seat::one);
  CHECK(after.hand.size() == before.hand.size() + 5);
  CHECK(after.top_discard->name == "Backbone Telemetry");
  CHECK(after.play_areas[0].empty());
}

TEST_CASE(
    "Remote Code Execution forces half the processes to move without rule") {
  MatchSession match(18, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                            .deck = DeckKind::extensions});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{69, {NodeId::a1}});
  play(Seat::one, EndTurn{});
  play(Seat::one, EndTurn{});
  for (int phase = 0; phase < 4; ++phase)
    play(Seat::two, EndTurn{});

  const auto before = match.view_for(Seat::one);
  CHECK_FALSE(before.board[node_index(NodeId::c1)].ruler());
  CHECK_FALSE(before.board[node_index(NodeId::d2)].ruler());
  CHECK(match.submit(
            Seat::one, match.revision(),
            UseEffect{69, {}, MoveProcesses{NodeId::d3, NodeId::d2, 1}}) ==
        CommandStatus::invalid_effect);
  play(Seat::one, UseEffect{69, {}, MoveProcesses{NodeId::c1, NodeId::d2, 1}});
  const auto after = match.view_for(Seat::one);
  CHECK(after.board[node_index(NodeId::c1)].processes[1] == 0);
  CHECK(after.board[node_index(NodeId::d2)].processes[1] == 2);
  REQUIRE_FALSE(after.virus->log.empty());
  CHECK(after.virus->log.back().face.name == "Remote Code Execution");
  CHECK(after.play_areas[0].empty());
}

TEST_CASE("Virtual LAN returns to hand and moves across matching nodes without "
          "links") {
  MatchSession match(100, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                             .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  const auto end = [&](Seat seat, int count) {
    for (int phase = 0; phase < count; ++phase)
      play(seat, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::a1, VirusSuit::compute}});
  end(Seat::one, 1);
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::b3, {NodeId::c1}});
  end(Seat::one, 2);
  end(Seat::two, 4);
  end(Seat::one, 1);
  play(Seat::one, CompileModule{124, {NodeId::d3, NodeId::b3}});
  end(Seat::one, 2);
  end(Seat::two, 4);

  REQUIRE(match.view_for(Seat::one).turn->phase_offer == Effect::virtual_lan);
  CHECK_FALSE(match.board_map().link_is_open(NodeId::c1, NodeId::a2));
  play(Seat::one, UseEffect{124, {}, MoveProcesses{NodeId::c1, NodeId::a2, 1}});
  const auto after = match.view_for(Seat::one);
  CHECK(after.hand.back().id == 124);
  CHECK(after.play_areas[0].empty());
  CHECK(after.board[node_index(NodeId::a2)].processes[0] == 2);
  CHECK(after.turn->phase == Phase::init);
}

TEST_CASE(
    "Speculative Execution reveals the same card when resubmitted after undo") {
  MatchSession match(2, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                           .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::a1, VirusSuit::compute}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{147, {NodeId::d3}});
  play(Seat::one, StartBattle{NodeId::b1});
  play(Seat::two, BattleResponse{});
  REQUIRE(match.view_for(Seat::one).battle_effects);
  play(Seat::one, ChooseBattleEffects{{147}});

  const auto after = match.view_for(Seat::two);
  REQUIRE_FALSE(after.virus->log.empty());
  CHECK(after.board[node_index(NodeId::b1)].processes[1] == 0);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::one, ChooseBattleEffects{{147}});
  CHECK(match.view_for(Seat::two).virus->log == after.virus->log);
  CHECK(match.view_for(Seat::one).virus->log == after.virus->log);
}

TEST_CASE("The active seat orders simultaneous Init effects") {
  MatchSession match(155, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                             .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  const auto next_init = [&] {
    for (int phase = 0; phase < 2; ++phase)
      play(Seat::one, EndTurn{});
    for (int phase = 0; phase < 4; ++phase)
      play(Seat::two, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::a1, VirusSuit::compute}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{140, {NodeId::d3}});
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::b3, {NodeId::c1}});
  next_init();
  play(Seat::one, EndTurn{});  // Pass Data Broker.
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{124, {NodeId::d3, NodeId::b3}});
  next_init();

  REQUIRE(match.view_for(Seat::one).turn->init_effects ==
          std::vector<CardId>{140, 124});
  CHECK(match.submit(Seat::one, match.revision(), EndTurn{}) ==
        CommandStatus::init_order_required);
  play(Seat::one, SelectInitEffect{124});
  CHECK(match.view_for(Seat::one).turn->phase_offer == Effect::virtual_lan);
  play(Seat::one, UseEffect{124, {}, MoveProcesses{NodeId::c1, NodeId::a2, 1}});
  CHECK(match.view_for(Seat::one).turn->phase_offer == Effect::data_broker);
  play(Seat::one, ChooseEffectCards{140, {106}});
  const auto after = match.view_for(Seat::one);
  CHECK_FALSE(after.turn->phase_offer);
  CHECK(after.turn->init_effects.empty());
  CHECK(after.turn->phase == Phase::init);
  auto restored = MatchSession::replay(match.record());
  REQUIRE(restored);
  CHECK(restored->view_for(Seat::one).hand == after.hand);
  CHECK(restored->log_for(Seat::two) == match.log_for(Seat::two));
}

TEST_CASE("Process Fork places processes independently of compilation sites") {
  MatchSession match(49, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                            .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::a1, VirusSuit::compute}});
  play(Seat::one, EndTurn{});
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::b3, {NodeId::c1}});
  play(Seat::one, EndTurn{});
  play(Seat::one, EndTurn{});
  for (int phase = 0; phase < 4; ++phase)
    play(Seat::two, EndTurn{});
  play(Seat::one, EndTurn{});

  const auto before = match.view_for(Seat::one);
  const CompileModule compile{117, {NodeId::d3, NodeId::b3}};
  CHECK(match.submit(Seat::one, match.revision(),
                     CompileWithChoice{compile, NodeId::a1}) ==
        CommandStatus::invalid_effect);
  CHECK(match.view_for(Seat::one) == before);
  play(Seat::one, CompileWithChoice{compile, NodeId::c2});
  const auto after = match.view_for(Seat::one);
  const auto destination = node_index(NodeId::c2);
  CHECK(after.board[destination].processes[0] ==
        before.board[destination].processes[0] + 2);
  CHECK(after.hand.size() + 1 == before.hand.size());
  REQUIRE_FALSE(after.virus->log.empty());
  CHECK(after.virus->log.back().id == compile.card);
}

TEST_CASE("Package Theft trades a hand card and repeats its seeded shuffle") {
  MatchSession match(62, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                            .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::a1, VirusSuit::compute}});
  for (int phase = 0; phase < 3; ++phase)
    play(Seat::one, EndTurn{});
  play(Seat::two, EndTurn{});
  play(Seat::two, EndTurn{});
  play(Seat::two, CompileModule{139, {NodeId::a1}});
  play(Seat::two, EndTurn{});
  play(Seat::two, EndTurn{});
  play(Seat::one, EndTurn{});

  const auto before = match.view_for(Seat::one);
  const CompileModule compile{142, {NodeId::d3}};
  CHECK(match.submit(Seat::one, match.revision(),
                     CompileWithChoice{compile, CompiledCardTrade{142, 139}}) ==
        CommandStatus::card_not_in_hand);
  CHECK(match.view_for(Seat::one) == before);
  const CompileWithChoice steal{compile, CompiledCardTrade{125, 139}};
  play(Seat::one, steal);
  const auto after = match.view_for(Seat::one);
  CHECK(after.play_areas[1].empty());
  CHECK(after.hand.back().id == 139);
  CHECK(match.view_for(Seat::two).hand.back().id == 125);
  CHECK(after.deck_size == before.deck_size + 1);
  CHECK(after.virus->log.empty());
  play(Seat::one, EndTurn{});
  const auto hand = match.view_for(Seat::one).hand;
  const auto log = match.log_for(Seat::two);
  for (int action = 0; action < 2; ++action)
    REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::one, steal);
  play(Seat::one, EndTurn{});
  CHECK(match.view_for(Seat::one).hand == hand);
  CHECK(match.log_for(Seat::two) == log);

  std::stringstream output;
  REQUIRE(write_match_record(output, match.record()));
  const auto record = read_match_record(output);
  REQUIRE(record);
  const auto replay = MatchSession::replay(*record);
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::one) == match.view_for(Seat::one));
}

TEST_CASE("Access Control List makes GNU Adoption count twice toward rule") {
  MatchSession match(51, MatchConfiguration{.mode = MatchMode::microsoft_gnu,
                                            .deck = DeckKind::extensions});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  for (int phase = 0; phase < 3; ++phase)
    play(Seat::one, EndTurn{});
  play(Seat::two, Distribute{NodeId::a2, {97}});
  play(Seat::two, Distribute{NodeId::a3, {91}});
  play(Seat::two, Distribute{NodeId::b3, {96}});
  play(Seat::two, EndTurn{});
  const auto index = node_index(NodeId::a2);
  CHECK(match.view_for(Seat::one).rulers[index] == Seat::one);
  play(Seat::two, CompileModule{92, {NodeId::a2, NodeId::a3, NodeId::b3}});
  const auto after = match.view_for(Seat::one);
  CHECK(after.rulers[index] == Seat::two);
  CHECK(after.rulers[node_index(NodeId::d3)] == Seat::one);
  CHECK(match.view_for(Seat::two).rulers == after.rulers);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).rulers[index] == Seat::one);
  REQUIRE(match.redo(match.revision()) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).rulers == after.rulers);
}

TEST_CASE(
    "Process Hijacking pays a matching card and pauses for System Restore") {
  MatchSession match(87, MatchConfiguration{.mode = MatchMode::microsoft_gnu,
                                            .deck = DeckKind::extensions});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  for (int phase = 0; phase < 3; ++phase)
    play(Seat::one, EndTurn{});
  play(Seat::two, Distribute{NodeId::a2, {58}});
  play(Seat::two, Distribute{NodeId::a3, {62}});
  play(Seat::two, Distribute{NodeId::b3, {69}});
  play(Seat::two, EndTurn{});
  play(Seat::two, CompileModule{82, {NodeId::a2, NodeId::a3, NodeId::b3}});
  CHECK(match.submit(Seat::two, match.revision(),
                     HijackProcess{82, 93, NodeId::d3}) ==
        CommandStatus::invalid_effect);
  CHECK(match.submit(Seat::two, match.revision(),
                     HijackProcess{82, 93, NodeId::b3}) ==
        CommandStatus::invalid_effect);

  play(Seat::two, HijackProcess{82, 93, NodeId::a3});
  const auto after = match.view_for(Seat::one);
  const auto index = node_index(NodeId::a3);
  CHECK(after.board[index].processes == ProcessCounts{0, 1});
  REQUIRE(after.restore);
  CHECK(after.restore->from == NodeId::a3);
  REQUIRE(after.top_discard);
  CHECK(after.top_discard->name == "Peer-to-Peer Exchange");
  CHECK(match.submit(Seat::two, match.revision(), EndTurn{}) ==
        CommandStatus::restore_response_required);
  play(Seat::one, RestoreResponse{});
  CHECK(match.submit(Seat::two, match.revision(),
                     HijackProcess{82, 71, NodeId::b3}) ==
        CommandStatus::invalid_effect);
  const auto replay = MatchSession::replay(match.record());
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::one) == match.view_for(Seat::one));
}

TEST_CASE("A Worker buys one extra move or battle with a card or itself") {
  MatchSession match(31, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                            .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::a1, VirusSuit::compute}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{131, {NodeId::d3}});

  const auto before = match.view_for(Seat::one);
  const auto move = MoveProcesses{NodeId::d3, NodeId::c2, 1};
  CHECK(match.submit(Seat::one, match.revision(), UseWorker{131, 127, move}) ==
        CommandStatus::invalid_effect);
  CHECK(match.view_for(Seat::one) == before);
  play(Seat::one, UseWorker{131, 126, move});
  const auto moved = match.view_for(Seat::one);
  CHECK(moved.turn->actions_spent == before.turn->actions_spent);
  CHECK(moved.board[node_index(NodeId::c2)].processes[0] ==
        before.board[node_index(NodeId::c2)].processes[0] + 1);
  REQUIRE_FALSE(moved.play_areas[0].empty());
  CHECK(moved.play_areas[0].front().id == 131);
  CHECK(match.submit(Seat::one, match.revision(),
                     UseWorker{131, 131, StartBattle{NodeId::b1}}) ==
        CommandStatus::invalid_effect);

  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::one, UseWorker{131, 131, StartBattle{NodeId::b1}});
  const auto attacked = match.view_for(Seat::two);
  REQUIRE(attacked.battle);
  CHECK(attacked.battle->window == BattleWindow::defender_interrupt);
  CHECK(attacked.battle->responder() == Seat::two);
  CHECK(attacked.play_areas[0].empty());
  REQUIRE_FALSE(attacked.virus->log.empty());
  CHECK(attacked.virus->log.back().id == 131);
  CHECK(attacked.turn->actions_spent == before.turn->actions_spent);
}

TEST_CASE("Build Automation compiles without activation or publicly shows an "
          "unplayable hand") {
  const bool can_compile = GENERATE(true, false);
  MatchSession match(can_compile ? 24 : 477,
                     MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                        .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{108, {NodeId::a1}});
  if (!can_compile) {
    play(Seat::one, IssueLicense{128, NodeId::a2});
    play(Seat::one, IssueLicense{149, NodeId::a2});
  }
  play(Seat::one, EndTurn{});
  play(Seat::one, EndTurn{});
  for (int phase = 0; phase < 4; ++phase)
    play(Seat::two, EndTurn{});

  const auto before = match.view_for(Seat::one);
  REQUIRE(before.turn->phase_offer == Effect::build_automation);
  if (can_compile) {
    CHECK(match.submit(Seat::one, match.revision(), EndTurn{}) ==
          CommandStatus::compile_required);
    CHECK(match.submit(Seat::one, match.revision(),
                       CompileModule{129, {NodeId::a1}}) ==
          CommandStatus::invalid_compilation_pieces);
    CHECK(match.view_for(Seat::one) == before);
    play(Seat::one, CompileModule{129, {}});
    const auto after = match.view_for(Seat::one);
    CHECK(after.board == before.board);
    CHECK(after.play_areas[0].empty());
    CHECK(after.compiled_modules[0][module_index(Module::ram)] == 1);
    REQUIRE_FALSE(after.virus->log.empty());
    CHECK(after.virus->log.back().id == 108);
  } else {
    REQUIRE(before.hand.size() == 1);
    REQUIRE(before.hand.front().face.interrupt);
    play(Seat::one, EndTurn{});
    const auto after = match.view_for(Seat::one);
    CHECK(after.hand == before.hand);
    CHECK(after.play_areas[0] == before.play_areas[0]);
    const auto public_log = match.log_for(Seat::two);
    CHECK(std::ranges::any_of(public_log, [&](const LogEntry &entry) {
      return entry.kind == EventKind::hand_revealed &&
             entry.card == before.hand.front().face;
    }));
  }
  CHECK_FALSE(match.view_for(Seat::one).turn->phase_offer);
  CHECK(match.view_for(Seat::one).turn->phase == Phase::init);
}

TEST_CASE(
    "Aggressive Execution requires a decision and adds a hit on a zero roll") {
  const bool retain = GENERATE(true, false);
  MatchSession match(436, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                             .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{112, {NodeId::a1}});
  play(Seat::one, StartBattle{NodeId::d2});
  REQUIRE(match.view_for(Seat::two).battle);
  play(Seat::two, BattleResponse{});
  const auto before = match.view_for(Seat::one);
  REQUIRE(before.battle_effects);
  CHECK(before.battle_effects->rolls == std::array<std::size_t, 2>{0, 0});
  CHECK(before.battle_effects->aggressive == Seat::one);
  CHECK(match.submit(Seat::one, match.revision(), ChooseBattleEffects{}) ==
        CommandStatus::battle_effects_required);
  const ChooseAggressiveExecution choice{
      retain ? std::optional<CardId>{103} : std::nullopt, {}};
  play(Seat::one, choice);
  const auto after = match.view_for(Seat::one);
  CHECK(after.board[node_index(NodeId::d2)].processes == ProcessCounts{1, 0});
  if (retain) {
    REQUIRE_FALSE(after.play_areas[0].empty());
    CHECK(after.play_areas[0].front().id == 112);
    REQUIRE_FALSE(after.virus->log.empty());
    CHECK(after.virus->log.back().id == 103);
  } else {
    CHECK(after.play_areas[0].empty());
    CHECK(after.hand.back().id == 112);
  }
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::one, choice);
  CHECK(match.view_for(Seat::one).board == after.board);
  CHECK(match.view_for(Seat::one).hand == after.hand);
}

TEST_CASE("Watchdog and Rapid Deployment resolve in order before battle dice") {
  MatchSession match(302, MatchConfiguration{.mode = MatchMode::microsoft_gnu,
                                             .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  play(Seat::one, EndTurn{});
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::b2, {NodeId::a2}});
  play(Seat::one, EndTurn{});
  play(Seat::one, EndTurn{});
  play(Seat::two, Distribute{NodeId::a2, {117}});
  play(Seat::two, Distribute{NodeId::a3, {124}});
  play(Seat::two, EndTurn{});
  play(Seat::two, CompileModule{126, {NodeId::a3, NodeId::a2}});
  for (int phase = 0; phase < 3; ++phase)
    play(Seat::two, EndTurn{});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{146, {NodeId::a1, NodeId::b2}});
  play(Seat::one, StartBattle{NodeId::a3});
  CHECK_FALSE(match.view_for(Seat::one).before_roll);
  REQUIRE(match.view_for(Seat::two).battle);
  play(Seat::two, BattleResponse{});

  const auto before = match.view_for(Seat::one);
  REQUIRE(before.before_roll);
  CHECK_FALSE(before.before_roll->selected);
  CHECK(before.before_roll->pending.size() == 2);
  play(Seat::one, SelectBeforeRoll{146});
  CHECK(match.submit(
            Seat::one, match.revision(),
            ResolveDeployment{MoveProcesses{NodeId::a2, NodeId::b3, 1}}) ==
        CommandStatus::invalid_effect);
  play(Seat::one, ResolveDeployment{MoveProcesses{NodeId::a2, NodeId::a3, 1}});
  const auto moved = match.view_for(Seat::one);
  CHECK(moved.board[node_index(NodeId::a3)].processes == ProcessCounts{2, 0});
  CHECK(moved.hand.back().id == 146);
  CHECK(moved.gnu->copyleft == NodeId::a3);
  CHECK_FALSE(moved.before_roll->selected);
  play(Seat::one, CopyleftResponse{131});
  const auto awaiting = match.view_for(Seat::two);
  REQUIRE(awaiting.before_roll);
  REQUIRE(awaiting.before_roll->selected);
  CHECK(awaiting.before_roll->selected->card == 126);
  CHECK(match.submit(Seat::two, match.revision(), ResolveDeployment{}) ==
        CommandStatus::before_roll_required);

  play(Seat::two, ResolveWatchdog{});
  const auto after = match.view_for(Seat::two);
  CHECK_FALSE(after.before_roll);
  CHECK(after.hand.back().id == 126);
  const auto log = match.log_for(Seat::one);
  CHECK(std::ranges::any_of(log, [](const LogEntry &entry) {
    return entry.kind == EventKind::processes_recruited &&
           entry.actor == Seat::two && entry.battle_node == NodeId::a3;
  }));
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::two, ResolveWatchdog{});
  CHECK(match.view_for(Seat::two).board == after.board);
  CHECK(match.log_for(Seat::one) == log);
}

TEST_CASE("Exception Handler opens a normal counter for one immediate hit") {
  const bool counter = GENERATE(true, false);
  MatchSession match(88, MatchConfiguration{.mode = MatchMode::microsoft_gnu,
                                            .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  for (int phase = 0; phase < 3; ++phase)
    play(Seat::one, EndTurn{});
  play(Seat::two, Distribute{NodeId::a2, {125}});
  play(Seat::two, EndTurn{});
  play(Seat::two, CompileModule{127, {NodeId::a2}});
  for (int phase = 0; phase < 3; ++phase)
    play(Seat::two, EndTurn{});
  play(Seat::one, EndTurn{});
  play(Seat::one, MoveProcesses{NodeId::a1, NodeId::a2, 1});
  play(Seat::one, CopyleftResponse{145});
  play(Seat::one, StartBattle{NodeId::a2});

  const auto before = match.view_for(Seat::two);
  REQUIRE(before.battle);
  CHECK(before.battle->exception_handler_available);
  CHECK(match.submit(Seat::two, match.revision(), PlayExceptionHandler{112}) ==
        CommandStatus::invalid_interrupt);
  if (counter)
    play(Seat::two, PlayExceptionHandler{115});
  else
    play(Seat::two, PlayExceptionHandler{});
  const auto pending = match.view_for(Seat::one);
  REQUIRE(pending.battle);
  CHECK(pending.battle->window == BattleWindow::attacker_counter);
  CHECK_FALSE(pending.battle->exception_handler_available);
  const auto node = node_index(NodeId::a2);
  CHECK(pending.board[node].processes[0] == 2);
  if (counter) {
    play(Seat::one, BattleResponse{103});
    const auto after = match.view_for(Seat::one);
    CHECK(after.board[node].processes[0] == 2);
    REQUIRE_FALSE(after.play_areas[1].empty());
    CHECK(after.play_areas[1].front().id == 127);
  } else {
    play(Seat::one, BattleResponse{});
    const auto after = match.view_for(Seat::one);
    CHECK(after.board[node].processes[0] == 1);
    REQUIRE(after.restore);
    CHECK(after.restore->count == 1);
    CHECK(after.play_areas[1].empty());
  }
}

TEST_CASE(
    "Dynamic Linking exhausts a compiled module for an extra Run action") {
  MatchSession match(31, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                            .deck = DeckKind::extensions});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  const auto next_run = [&] {
    play(Seat::one, EndTurn{});
    play(Seat::one, EndTurn{});
    for (int phase = 0; phase < 4; ++phase)
      play(Seat::two, EndTurn{});
    play(Seat::one, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a1, NodeId::a2, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::a3, {NodeId::a1}});
  next_run();
  play(Seat::one, CompileModule{76, {NodeId::a2}});
  play(Seat::one, CompileModule{51, {NodeId::a3}});
  const auto before = match.view_for(Seat::one);
  const auto module = Module::network_interface;
  CHECK(
      match.submit(Seat::one, match.revision(),
                   UseDynamicLinking{
                       76, module, MoveProcesses{NodeId::a2, NodeId::d3, 1}}) ==
      CommandStatus::move_requires_link);
  CHECK(match.view_for(Seat::one) == before);
  const UseDynamicLinking linking{76, module,
                                  MoveProcesses{NodeId::a2, NodeId::a3, 1}};
  play(Seat::one, linking);
  const auto after = match.view_for(Seat::one);
  CHECK(after.turn->actions_spent == before.turn->actions_spent);
  CHECK(after.exhausted_modules[0][module_index(module)] == 1);
  CHECK(after.compiled_modules == before.compiled_modules);
  CHECK(match.view_for(Seat::two).exhausted_modules == after.exhausted_modules);
  CHECK(match.submit(Seat::one, match.revision(), linking) ==
        CommandStatus::invalid_effect);

  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  CHECK(match.view_for(Seat::one).exhausted_modules ==
        before.exhausted_modules);
  play(Seat::one, linking);
  next_run();
  CHECK(match.view_for(Seat::one).exhausted_modules == after.exhausted_modules);
  const auto restored = MatchSession::replay(match.record());
  REQUIRE(restored);
  CHECK(restored->view_for(Seat::one) == match.view_for(Seat::one));
}

TEST_CASE("Privilege Claim discards at Sync without taking a Monopoly in "
          "two-seat play") {
  MatchSession match(106, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                             .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a1, NodeId::a2, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{113, {NodeId::a2}});
  play(Seat::one, EndTurn{});
  const auto before = match.view_for(Seat::one);
  REQUIRE(before.turn->phase == Phase::sync);
  REQUIRE_FALSE(before.play_areas[0].empty());
  CHECK(before.play_areas[0].front().id == 113);

  play(Seat::one, EndTurn{});
  const auto after = match.view_for(Seat::one);
  CHECK(after.active == Seat::two);
  CHECK(after.play_areas[0].empty());
  CHECK(after.scores == before.scores);
  CHECK(after.hand == before.hand);
  REQUIRE(after.top_discard);
  CHECK(after.top_discard->name == "Privilege Claim");
}

TEST_CASE(
    "Crash Dumps holds only supply-bound processes until the owner's Init") {
  MatchSession match(312, MatchConfiguration{.mode = MatchMode::microsoft_gnu,
                                             .deck = DeckKind::extensions});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  const auto end = [&](Seat seat, int count) {
    for (int phase = 0; phase < count; ++phase)
      play(seat, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{GnuSetup{}});
  end(Seat::one, 1);
  play(Seat::one, March{{NodeId::a2, NodeId::a1, 1},
                        MoveProcesses{NodeId::b2, NodeId::a1, 1}});
  end(Seat::one, 2);
  play(Seat::two, Distribute{NodeId::b1, {65}});
  play(Seat::two, Distribute{NodeId::d1, {76}});
  play(Seat::two, Distribute{NodeId::b2, {87}});
  end(Seat::two, 1);
  play(Seat::two, CompileModule{63, {NodeId::b1, NodeId::b2}});
  play(Seat::two, CommitCode{52});
  play(Seat::two, CommitCode{94});
  end(Seat::two, 3);
  end(Seat::one, 1);
  play(Seat::one, March{{NodeId::a1, NodeId::b1, 3},
                        MoveProcesses{NodeId::d1, NodeId::b1, 1}});
  play(Seat::one, CopyleftResponse{91});
  play(Seat::one, CopyleftResponse{53});
  end(Seat::one, 2);
  play(Seat::two, CleanInstall{NodeId::b1, {52, 94}});

  const auto before = match.view_for(Seat::one);
  REQUIRE(before.restore);
  CHECK(before.restore->count == 5);
  CHECK(before.crash_dump_processes == ProcessCounts{0, 0});
  play(Seat::one, RestoreResponse{62});
  CHECK(match.view_for(Seat::one).crash_dump_processes == ProcessCounts{0, 0});
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::one, RestoreResponse{});
  const auto held = match.view_for(Seat::two);
  CHECK(held.crash_dump_processes == ProcessCounts{5, 0});
  CHECK(held.scores == before.scores);
  end(Seat::two, 4);
  end(Seat::one, 3);
  const auto cleared = match.view_for(Seat::two);
  CHECK(cleared.turn->phase == Phase::init);
  CHECK(cleared.crash_dump_processes == ProcessCounts{0, 0});
  CHECK(cleared.scores[1] == held.scores[1] + 1);
  CHECK(cleared.play_areas[1] == held.play_areas[1]);
  const auto replay = MatchSession::replay(match.record());
  REQUIRE(replay);
  CHECK(replay->log_for(Seat::one) == match.log_for(Seat::one));
}

TEST_CASE("Remote Orchestration completes the forced battle before returning "
          "to Init") {
  MatchSession match(65, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                            .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  const auto next_init = [&] {
    for (int phase = 0; phase < 2; ++phase)
      play(Seat::one, EndTurn{});
    for (int phase = 0; phase < 4; ++phase)
      play(Seat::two, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::a1, VirusSuit::compute}});
  play(Seat::one, EndTurn{});
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::b3, {NodeId::c1}});
  next_init();
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{137, {NodeId::d3, NodeId::b3}});
  next_init();

  const auto before = match.view_for(Seat::one);
  REQUIRE(before.turn->phase_offer == Effect::remote_orchestration);
  CHECK(match.submit(Seat::one, match.revision(), EndTurn{}) ==
        CommandStatus::orchestration_required);
  CHECK(match.submit(Seat::one, match.revision(),
                     OrchestrateBattle{112, NodeId::b1, Seat::two}) ==
        CommandStatus::invalid_effect);
  CHECK(match.view_for(Seat::one) == before);
  play(Seat::one, OrchestrateBattle{141, NodeId::b1, Seat::two});
  const auto battle = match.view_for(Seat::two);
  REQUIRE(battle.battle);
  CHECK(battle.battle->attacker == Seat::two);
  CHECK(battle.battle->responder() == Seat::one);
  CHECK(battle.battle->window == BattleWindow::defender_interrupt);
  CHECK(battle.turn->actions_spent == 0);
  CHECK_FALSE(battle.play_areas[0].empty());
  play(Seat::one, BattleResponse{});
  const auto restoring = match.view_for(Seat::one);
  REQUIRE(restoring.restore);
  CHECK_FALSE(restoring.play_areas[0].empty());
  play(Seat::one, RestoreResponse{});

  const auto after = match.view_for(Seat::one);
  CHECK(after.active == Seat::one);
  CHECK(after.turn->phase == Phase::init);
  CHECK(after.play_areas[0].empty());
  CHECK(after.hand.back().id == 137);
  const auto replay = MatchSession::replay(match.record());
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::one) == after);
}

TEST_CASE("Batch Processing uses an Init move then battles or discards") {
  const bool battle = GENERATE(true, false);
  MatchSession match(49, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                            .deck = DeckKind::extensions});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  const auto next_init = [&] {
    for (int phase = 0; phase < 2; ++phase)
      play(Seat::one, EndTurn{});
    for (int phase = 0; phase < 4; ++phase)
      play(Seat::two, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::b3, {NodeId::a2}});
  next_init();
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{67, {NodeId::a1, NodeId::b3}});
  next_init();

  play(Seat::one, EndTurn{});
  REQUIRE(match.view_for(Seat::one).turn->phase_offer ==
          Effect::batch_processing);
  CHECK(match.submit(Seat::one, match.revision(), EndTurn{}) ==
        CommandStatus::batch_move_required);
  const auto move = battle ? MoveProcesses{NodeId::d1, NodeId::d2, 1}
                           : MoveProcesses{NodeId::a1, NodeId::a2, 1};
  play(Seat::one, BatchMove{move});
  if (battle) {
    const auto awaiting = match.view_for(Seat::two);
    REQUIRE(awaiting.battle);
    CHECK(awaiting.battle->node == NodeId::d2);
    CHECK(awaiting.turn->phase == Phase::init);
    play(Seat::two, BattleResponse{});
    REQUIRE(match.view_for(Seat::one).restore);
    play(Seat::one, RestoreResponse{});
    REQUIRE_FALSE(match.view_for(Seat::one).play_areas[0].empty());
    CHECK(match.view_for(Seat::one).play_areas[0].front().id == 67);
  } else {
    const auto after = match.view_for(Seat::two);
    CHECK_FALSE(after.battle);
    CHECK(after.play_areas[0].empty());
    REQUIRE_FALSE(after.virus->log.empty());
    CHECK(after.virus->log.back().id == 67);
  }
  const auto after = match.view_for(Seat::one);
  CHECK(after.turn->phase == Phase::run);
  CHECK(after.turn->actions_spent == 0);
  const auto continued = MatchSession::replay(match.record());
  REQUIRE(continued);
  CHECK(continued->view_for(Seat::one) == after);
}

TEST_CASE("Retry Attack returns its card and opens a fresh defender window") {
  MatchSession match(124, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                             .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::a1, VirusSuit::compute}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{143, {NodeId::d3}});
  play(Seat::one, StartBattle{NodeId::b1});
  CHECK_FALSE(match.view_for(Seat::one).retry_attack);
  play(Seat::two, BattleResponse{});

  const auto offered = match.view_for(Seat::one);
  REQUIRE(offered.retry_attack ==
          RetryAttackPrompt{Seat::one, NodeId::b1, 143});
  CHECK(match.submit(Seat::two, match.revision(), ResolveRetryAttack{true}) ==
        CommandStatus::retry_attack_required);
  play(Seat::one, ResolveRetryAttack{});
  CHECK_FALSE(match.view_for(Seat::one).retry_attack);
  REQUIRE_FALSE(match.view_for(Seat::one).play_areas[0].empty());

  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::one, ResolveRetryAttack{true});
  const auto reopened = match.view_for(Seat::two);
  REQUIRE(reopened.battle);
  CHECK(reopened.battle->window == BattleWindow::defender_interrupt);
  CHECK(reopened.battle->node == NodeId::b1);
  CHECK(reopened.play_areas[0].empty());
  CHECK(match.view_for(Seat::one).hand.back().id == 143);
  CHECK(reopened.turn->actions_spent == offered.turn->actions_spent);
  play(Seat::two, BattleResponse{});
  CHECK_FALSE(match.view_for(Seat::one).retry_attack);
  const auto replay = MatchSession::replay(match.record());
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::two) == match.view_for(Seat::two));
  CHECK(replay->log_for(Seat::two) == match.log_for(Seat::two));
}

TEST_CASE(
    "Follow-up Execution finishes its battle before the second March move") {
  MatchSession match(24, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                            .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a1, NodeId::a2, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{132, {NodeId::a2}});
  const auto held = match.view_for(Seat::one).board[node_index(NodeId::a2)];
  play(Seat::one, March{{NodeId::d1, NodeId::d2, 1},
                        MoveProcesses{NodeId::a1, NodeId::a2, 1}});
  const auto after_move = match.view_for(Seat::one);
  REQUIRE(after_move.movement_effect);
  CHECK(after_move.movement_effect->cards == std::vector<CardId>{132});
  CHECK(after_move.board[node_index(NodeId::a2)] == held);
  play(Seat::one, ResolveMovementEffect{132, {}});
  REQUIRE(match.view_for(Seat::two).battle);
  CHECK(match.view_for(Seat::two).battle->node == NodeId::d2);
  play(Seat::two, BattleResponse{});
  const auto after_battle = match.view_for(Seat::one);
  REQUIRE(after_battle.restore);
  CHECK(after_battle.board[node_index(NodeId::a2)] == held);
  play(Seat::one, RestoreResponse{});
  const auto completed = match.view_for(Seat::one);
  CHECK(completed.board[node_index(NodeId::a2)].processes[0] ==
        held.processes[0] + 1);
  CHECK(completed.turn->actions_spent == 1);
  CHECK(completed.hand.back().id == 132);
  CHECK_FALSE(completed.movement_effect);
  const auto replay = MatchSession::replay(match.record());
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::one) == completed);
}

TEST_CASE("Pipeline inserts a move at the first March destination") {
  MatchSession match(69, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                            .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{144, {NodeId::a1}});
  const auto original = match.view_for(Seat::one);
  play(Seat::one, March{{NodeId::a1, NodeId::a2, 1},
                        MoveProcesses{NodeId::b2, NodeId::b3, 1}});
  const auto offered = match.view_for(Seat::one);
  REQUIRE(offered.movement_effect);
  CHECK(offered.movement_effect->destination == CampusLocation{NodeId::a2});
  CHECK(match.submit(Seat::one, match.revision(),
                     ResolveMovementEffect{
                         144, MoveProcesses{NodeId::b2, NodeId::b1, 1}}) ==
        CommandStatus::invalid_effect);
  const ResolveMovementEffect pipeline{
      144, MoveProcesses{NodeId::a2, NodeId::a3, 1}};
  play(Seat::one, pipeline);
  const auto completed = match.view_for(Seat::one);
  CHECK_FALSE(completed.movement_effect);
  for (const auto node : {NodeId::a3, NodeId::b3})
    CHECK(completed.board[node_index(node)].processes[0] ==
          original.board[node_index(node)].processes[0] + 1);
  CHECK(completed.turn->actions_spent == 1);
  CHECK(completed.hand.back().id == 144);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::one, pipeline);
  CHECK(match.view_for(Seat::one).board == completed.board);
}

TEST_CASE("Follow-up Execution can suspend a battle during Rapid Deployment") {
  MatchSession match(837, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                             .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a1, NodeId::a2, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{132, {NodeId::a2}});
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::b3, {NodeId::a1}});
  for (int phase = 0; phase < 2; ++phase)
    play(Seat::one, EndTurn{});
  for (int phase = 0; phase < 4; ++phase)
    play(Seat::two, EndTurn{});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{146, {NodeId::a2, NodeId::b3}});
  play(Seat::one, StartBattle{NodeId::d2});
  play(Seat::two, BattleResponse{});
  REQUIRE(match.view_for(Seat::one).before_roll);
  play(Seat::one, ResolveDeployment{MoveProcesses{NodeId::d1, NodeId::d2, 1}});
  REQUIRE(match.view_for(Seat::one).movement_effect);
  CHECK_FALSE(match.view_for(Seat::one).before_roll);
  play(Seat::one, ResolveMovementEffect{132, {}});
  REQUIRE(match.view_for(Seat::two).battle);
  play(Seat::two, BattleResponse{});
  const auto after = match.view_for(Seat::one);
  CHECK_FALSE(after.battle);
  CHECK_FALSE(after.before_roll);
  CHECK_FALSE(after.movement_effect);
  const auto log = match.log_for(Seat::one);
  CHECK(std::ranges::count(log, EventKind::battle_result, &LogEntry::kind) ==
        2);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::two, BattleResponse{});
  CHECK(match.log_for(Seat::one) == log);
}

TEST_CASE("Abstraction converts a payment once per turn and survives replay") {
  struct Example {
    std::uint32_t seed;
    CardId effect;
    CardId payment;
    CardId second_payment;
    NodeId server;
  };
  const auto example = GENERATE(Example{102, 120, 130, 119, NodeId::a2},
                                Example{176, 121, 135, 128, NodeId::a2},
                                Example{288, 122, 110, 133, NodeId::b2});
  MatchSession match(example.seed,
                     MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                        .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one,
       BuildService{ServiceType::build_server, example.server, {NodeId::a2}});
  for (int phase = 0; phase < 2; ++phase)
    play(Seat::one, EndTurn{});
  for (int phase = 0; phase < 4; ++phase)
    play(Seat::two, EndTurn{});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{example.effect, {NodeId::a1, example.server}});

  const auto before = match.view_for(Seat::one);
  CHECK(match.submit(Seat::one, match.revision(),
                     RunAsAdministrator{example.payment}) ==
        CommandStatus::root_card_required);
  const ActionModifiers root{
      AbstractionUse{example.effect, example.payment, ActionSuit::root}, {}};
  CHECK(match.submit(Seat::one, match.revision(), DrawCard{}, root) ==
        CommandStatus::wrong_phase);
  CHECK(match.view_for(Seat::one) == before);
  REQUIRE(match.submit(Seat::one, match.revision(),
                       RunAsAdministrator{example.payment},
                       root) == CommandStatus::accepted);
  const auto after = match.view_for(Seat::one);
  CHECK(after.turn->action_limit == before.turn->action_limit + 1);
  REQUIRE_FALSE(after.virus->log.empty());
  CHECK(after.virus->log.back().face.suit != "Root");

  const ActionModifiers second{
      AbstractionUse{example.effect, example.second_payment, ActionSuit::root},
      {}};
  CHECK(match.submit(Seat::one, match.revision(),
                     RunAsAdministrator{example.second_payment},
                     second) == CommandStatus::invalid_effect);
  for (int phase = 0; phase < 2; ++phase)
    play(Seat::one, EndTurn{});
  for (int phase = 0; phase < 4; ++phase)
    play(Seat::two, EndTurn{});
  play(Seat::one, EndTurn{});
  REQUIRE(match.submit(Seat::one, match.revision(),
                       RunAsAdministrator{example.second_payment},
                       second) == CommandStatus::accepted);

  std::stringstream output;
  REQUIRE(write_match_record(output, match.record()));
  const auto record = read_match_record(output);
  REQUIRE(record);
  const auto replay = MatchSession::replay(*record);
  REQUIRE(replay);
  CHECK(replay->view_for(Seat::one) == match.view_for(Seat::one));
  CHECK(replay->log_for(Seat::two) == match.log_for(Seat::two));
}

TEST_CASE("Abstraction can turn an off-suit Interrupt into a legal counter") {
  MatchSession match(376, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                             .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::a2, {NodeId::a2}});
  for (int phase = 0; phase < 2; ++phase)
    play(Seat::one, EndTurn{});
  for (int phase = 0; phase < 4; ++phase)
    play(Seat::two, EndTurn{});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{120, {NodeId::a1, NodeId::a2}});
  play(Seat::one, StartBattle{NodeId::c1});
  play(Seat::two, BattleResponse{103});
  CHECK(match.submit(Seat::one, match.revision(), BattleResponse{104}) ==
        CommandStatus::invalid_interrupt);
  const ActionModifiers counter{AbstractionUse{120, 104, ActionSuit::storage},
                                {}};
  REQUIRE(match.submit(Seat::one, match.revision(), BattleResponse{104},
                       counter) == CommandStatus::accepted);
  const auto log = match.log_for(Seat::two);
  CHECK(std::ranges::any_of(log, [](const LogEntry &entry) {
    return entry.kind == EventKind::interrupt_played && entry.card &&
           entry.card->name == "Compute Interrupt" &&
           entry.card->suit == "Storage";
  }));
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  REQUIRE(match.submit(Seat::one, match.revision(), BattleResponse{104},
                       counter) == CommandStatus::accepted);
  CHECK(match.log_for(Seat::two) == log);
}

TEST_CASE(
    "sudo remains scoped to a March while Pipeline pauses its second move") {
  const bool spend_effect = GENERATE(true, false);
  MatchSession match(306, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                             .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{144, {NodeId::a1}});
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::a2, {NodeId::a2}});
  for (int phase = 0; phase < 2; ++phase)
    play(Seat::one, EndTurn{});
  for (int phase = 0; phase < 4; ++phase)
    play(Seat::two, EndTurn{});
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{138, {NodeId::a1, NodeId::a2}});

  const March march{{NodeId::c1, NodeId::d2, 1},
                    MoveProcesses{NodeId::d2, NodeId::c1, 1}};
  CHECK(match.submit(Seat::one, match.revision(), march) ==
        CommandStatus::move_requires_rule);
  const auto payment = spend_effect ? CardId{138} : CardId{104};
  const auto node = spend_effect ? NodeId::c1 : NodeId::d2;
  const ActionModifiers wrong_suit{{}, SudoUse{138, 147, NodeId::d2}};
  const auto before = match.view_for(Seat::one);
  CHECK(match.submit(Seat::one, match.revision(), march, wrong_suit) ==
        CommandStatus::invalid_effect);
  CHECK(match.view_for(Seat::one) == before);
  const ActionModifiers sudo{{}, SudoUse{138, payment, node}};
  REQUIRE(match.submit(Seat::one, match.revision(), march, sudo) ==
          CommandStatus::accepted);
  const auto paused = match.view_for(Seat::one);
  REQUIRE(paused.movement_effect);
  CHECK(paused.board[node_index(NodeId::c1)].processes[0] == 0);
  CHECK(paused.rulers[node_index(NodeId::c1)] == Seat::two);
  play(Seat::one,
       ResolveMovementEffect{144, MoveProcesses{NodeId::d2, NodeId::d1, 1}});
  const auto after = match.view_for(Seat::one);
  CHECK(after.board[node_index(NodeId::c1)].processes[0] == 1);
  CHECK_FALSE(after.rulers[node_index(NodeId::c1)]);
  CHECK(match.submit(Seat::one, match.revision(), march) ==
        CommandStatus::move_requires_rule);
  REQUIRE_FALSE(after.virus->log.empty());
  CHECK(after.virus->log.back().id == payment);
  const auto &area = after.play_areas[0];
  CHECK((std::ranges::find(area, 138, &Card::id) == area.end()) ==
        spend_effect);
}

TEST_CASE("A seat cannot compile another Abstraction while one is active") {
  MatchSession match(184, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                             .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  const auto next_run = [&] {
    for (int phase = 0; phase < 2; ++phase)
      play(Seat::one, EndTurn{});
    for (int phase = 0; phase < 4; ++phase)
      play(Seat::two, EndTurn{});
    play(Seat::one, EndTurn{});
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
  play(Seat::one, EndTurn{});
  play(Seat::one,
       BuildService{ServiceType::build_server, NodeId::a2, {NodeId::a2}});
  next_run();
  play(Seat::one, CompileModule{120, {NodeId::a1, NodeId::a2}});
  next_run();
  const auto before = match.view_for(Seat::one);
  REQUIRE(std::ranges::find(before.hand, 121, &Card::id) != before.hand.end());
  CHECK(match.submit(Seat::one, match.revision(),
                     CompileModule{121, {NodeId::a2, NodeId::a1}}) ==
        CommandStatus::invalid_effect);
  CHECK(match.view_for(Seat::one) == before);
}

TEST_CASE(
    "An abstracted Virus reveal uses the chosen suit just for that effect") {
  MatchSession match(42, MatchConfiguration{.mode = MatchMode::microsoft_virus,
                                            .deck = DeckKind::automation});
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{
                      NodeId::d3, {NodeId::c1, NodeId::d3, NodeId::c2}}});
  play(Seat::two, SetupCommand{VirusSetup{NodeId::a1, VirusSuit::compute}});
  for (int phase = 0; phase < 3; ++phase)
    play(Seat::one, EndTurn{});
  for (int phase = 0; phase < 2; ++phase)
    play(Seat::two, EndTurn{});
  play(Seat::two, CompileModule{108, {NodeId::a1}});
  for (int phase = 0; phase < 2; ++phase)
    play(Seat::two, EndTurn{});
  for (int phase = 0; phase < 3; ++phase)
    play(Seat::one, EndTurn{});
  play(Seat::two, CompileModule{122, {}});
  play(Seat::two, EndTurn{});

  const VirusAction replicate =
      VirusRun{VirusRunKind::replicate, 106, NodeId::b3};
  CHECK(match.submit(Seat::two, match.revision(), replicate) ==
        CommandStatus::invalid_virus_action);
  const ActionModifiers modifiers{AbstractionUse{122, 106, ActionSuit::compute},
                                  {}};
  REQUIRE(match.submit(Seat::two, match.revision(), replicate, modifiers) ==
          CommandStatus::accepted);
  const auto revealed = match.view_for(Seat::one);
  CHECK(revealed.board[node_index(NodeId::b3)].processes[1] == 1);
  const auto log = match.log_for(Seat::one);
  CHECK(std::ranges::any_of(log, [](const LogEntry &entry) {
    return entry.kind == EventKind::virus_revealed && entry.card &&
           entry.card->name == "Network Interrupt" &&
           entry.card->suit == "Compute";
  }));
  play(Seat::two, EndTurn{});
  const auto hand = match.view_for(Seat::two).hand;
  const auto returned = std::ranges::find(hand, 106, &Card::id);
  REQUIRE(returned != hand.end());
  CHECK(returned->face.suit == "Network");
}
