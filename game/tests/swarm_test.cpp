#include "match/match.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <sstream>

using namespace sudo_game;

namespace {
constexpr auto swarm = Seat::one;
constexpr auto cloud = Seat::two;
constexpr auto home = NodeId::a1;

void play(MatchSession &match, Seat seat, Command action) {
  REQUIRE(match.submit(seat, match.revision(), action) ==
          CommandStatus::accepted);
}

void end(MatchSession &match, Seat seat, int count = 1) {
  for (int step = 0; step < count; ++step)
    play(match, seat, EndTurn{});
}

MatchSession setup(bool for_compilation) {
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .factions = FactionRoster{Faction::swarm, Faction::aws}};
  for (std::uint32_t seed = 1; seed < 200; ++seed) {
    MatchSession match{seed, config};
    const auto table = match.view_for(swarm);
    if (table.active != swarm)
      continue;
    if (for_compilation &&
        std::ranges::none_of(table.hand, [](const auto &card) {
          return card.recipe && card.recipe->cost == 1 &&
                 card.recipe->cost_suit == "Compute";
        }))
      continue;
    if (!for_compilation &&
        std::ranges::none_of(table.hand, [](const auto &card) {
          return card.face.suit == "Network" || card.face.suit == "Root";
        }))
      continue;
    play(match, swarm, SetupCommand{SwarmSetup{home}});
    play(match, cloud, SetupCommand{AwsSetup{NodeId::d3}});
    return match;
  }
  FAIL("No seeded AI Swarm opening meets the fixture conditions.");
  return {1, config};
}

void replay_equal(const MatchSession &match) {
  std::stringstream stream;
  REQUIRE(write_match_record(stream, match.record()));
  const auto record = read_match_record(stream);
  REQUIRE(record);
  const auto loaded = MatchSession::replay(*record);
  REQUIRE(loaded);
  for (const auto viewer : match.view_for(swarm).turn_order.participating()) {
    CHECK(loaded->view_for(viewer) == match.view_for(viewer));
    CHECK(loaded->log_for(viewer) == match.log_for(viewer));
  }
}

}  // namespace

TEST_CASE("AI Swarm can keep or score a GPU Cluster compilation") {
  const bool keep = GENERATE(false, true);
  auto match = setup(true);
  const auto initial = match.view_for(swarm);
  CHECK(initial.swarm->orchestrator == home);
  CHECK(initial.swarm->rolled_suit.has_value());
  CHECK(initial.board[node_index(home)].processes[seat_index(swarm)] == 6);
  CHECK(initial.swarm->objective == SwarmObjective::hardening);
  CHECK(match.submit(swarm, match.revision(), EndTurn{}) ==
        CommandStatus::swarm_choice_required);
  const auto card = std::ranges::find_if(initial.hand, [](const auto &entry) {
    return entry.recipe && entry.recipe->cost == 1 &&
           entry.recipe->cost_suit == "Compute";
  });
  REQUIRE(card != initial.hand.end());
  play(match, swarm,
       SwarmAction{ChooseSwarmObjective{SwarmObjective::reorder}});
  end(match, swarm);
  play(match, swarm, SwarmCompile{{card->id, {home}}, {}, keep});
  const auto compiled = match.view_for(cloud);
  CHECK(compiled.swarm->capacity.size() == (keep ? 1 : 0));
  CHECK(compiled.scores[seat_index(swarm)] ==
        (keep ? 0 : card->recipe->points));
  CHECK(compiled.compiled_modules[seat_index(swarm)] == ModuleCounts{});
  end(match, swarm);
  CHECK(match.view_for(swarm).swarm->step == SwarmRunStep::advance);
  play(match, swarm, SwarmAction{SwarmAdvanceMove{NodeId::a2, 0}});
  CHECK(match.view_for(swarm).swarm->orchestrator == NodeId::a2);
  CHECK(match.view_for(swarm).board[node_index(NodeId::a2)].processes[0] == 0);
  CHECK(match.view_for(swarm).rulers[node_index(NodeId::a2)] == swarm);
  end(match, swarm);
  CHECK(match.view_for(swarm).swarm->step == SwarmRunStep::command);
  replay_equal(match);
}

TEST_CASE(
    "AI Swarm Cascade takes host modules and repeats seeded Overload rolls") {
  auto match = setup(false);
  const auto initial = match.view_for(swarm);
  const auto payment =
      std::ranges::find_if(initial.hand, [](const auto &entry) {
        return entry.face.suit == "Network" || entry.face.suit == "Root";
      });
  REQUIRE(payment != initial.hand.end());
  play(match, swarm,
       SwarmAction{ChooseSwarmObjective{SwarmObjective::throughput}});
  end(match, swarm, 3);
  constexpr auto host = NodeId::b2;
  play(match, swarm, SwarmAction{SwarmAdvanceMove{host, 1}});
  end(match, swarm);
  play(match, swarm, SwarmAction{SwarmPlaceOverload{payment->id, host}});
  CHECK(match.view_for(swarm).swarm->throughput_rolls == 4);
  const Command roll = SwarmAction{SwarmRollOverload{}};
  play(match, swarm, roll);
  const auto rolled = match.view_for(swarm).swarm;
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(match, swarm, roll);
  CHECK(match.view_for(swarm).swarm == rolled);
  if (!rolled->growth_sites.empty())
    play(match, swarm,
         SwarmAction{SwarmGrowOverload{rolled->growth_sites.front()}});

  end(match, swarm, 2);
  end(match, cloud, 6);
  const auto cascade = match.view_for(swarm);
  REQUIRE(cascade.swarm);
  CHECK(cascade.swarm->command.size() + cascade.swarm->capacity.size() > 0);
  CHECK(std::ranges::find(cascade.board[node_index(host)].slots,
                          ExpansionSlot{AbandonedHost{}}) ==
        cascade.board[node_index(host)].slots.end());
  CHECK(cascade.swarm->rolled_suit.has_value());
  CHECK(cascade.scores[0] > 0);
  replay_equal(match);
}

TEST_CASE("AI Swarm Advanced setup adds garrison and a GPU Cluster") {
  MatchSession match{
      42,
      {.mode = MatchMode::standard,
       .advanced = true,
       .draft = AdvancedSeats{
           2, {Faction::swarm, Faction::aws, Faction::ibm, Faction::virus}}}};
  const auto initial = match.view_for(swarm);
  REQUIRE(initial.draft);
  const auto picker = initial.draft->seat;
  play(match, picker, DraftFaction{Faction::swarm});
  play(match, picker, SetupCommand{SwarmSetup{home}});
  const auto placed = match.view_for(cloud);
  CHECK(placed.swarm->orchestrator == home);
  CHECK(placed.board[node_index(home)].processes[seat_index(picker)] == 4);
  CHECK(std::ranges::any_of(placed.board[node_index(home)].slots,
                            [picker](const ExpansionSlot &slot) {
                              const auto *gpu = std::get_if<Service>(&slot);
                              return gpu && gpu->owner == picker &&
                                     gpu->type == ServiceType::gpu_cluster;
                            }));
  replay_equal(match);
}

TEST_CASE("AI Swarm Loot waives rolled hits and transfers a public module") {
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .factions = FactionRoster{Faction::swarm, Faction::aws}};
  for (std::uint32_t seed = 1; seed < 200; ++seed) {
    MatchSession match{seed, config};
    if (match.view_for(swarm).active != swarm)
      continue;
    const auto cards = match.view_for(cloud).hand;
    const auto module = std::ranges::find_if(cards, [](const auto &card) {
      return card.recipe && card.recipe->cost == 1 &&
             card.recipe->cost_suit == "Network";
    });
    if (module == cards.end())
      continue;
    const auto payment = std::ranges::find_if(cards, [&](const auto &card) {
      return card.id != module->id &&
             (card.face.suit == "Network" || card.face.suit == "Root");
    });
    if (payment == cards.end())
      continue;
    play(match, swarm, SetupCommand{SwarmSetup{home}});
    play(match, cloud, SetupCommand{AwsSetup{NodeId::d3}});

    play(match, swarm,
         SwarmAction{ChooseSwarmObjective{SwarmObjective::reorder}});
    end(match, swarm, 2);
    play(match, swarm, SwarmAction{SwarmAdvanceMove{NodeId::b2, 6}});
    end(match, swarm);
    play(match, swarm, MoveProcesses{NodeId::b2, NodeId::d1, 5});
    end(match, swarm, 3);

    end(match, cloud);
    play(match, cloud,
         AwsAction{AwsBuild{payment->id, NodeId::d3, AwsCenter::data}});
    end(match, cloud, 3);
    play(match, cloud, CompileModule{module->id, {NodeId::d3}});
    end(match, cloud, 2);

    play(match, swarm,
         SwarmAction{ChooseSwarmObjective{SwarmObjective::chain}});
    end(match, swarm, 3);
    play(match, swarm, SwarmAction{SwarmAdvanceMove{NodeId::d1, 1}});
    end(match, swarm, 3);
    end(match, cloud, 6);

    play(match, swarm,
         SwarmAction{ChooseSwarmObjective{SwarmObjective::exploration}});
    end(match, swarm, 3);
    play(match, swarm, SwarmAction{SwarmAdvanceMove{NodeId::d2, 6}});
    const auto before = match.view_for(swarm);
    play(match, swarm, SwarmAction{SwarmBattle{NodeId::d2, cloud, true}});
    play(match, cloud, BattleResponse{});
    const auto battle = match.view_for(swarm);
    REQUIRE(battle.swarm->loot == cloud);
    CHECK(battle.board[node_index(NodeId::d2)].processes[seat_index(cloud)] ==
          before.board[node_index(NodeId::d2)].processes[seat_index(cloud)]);
    play(match, swarm, SwarmAction{SwarmLootModule{module->recipe->module}});
    const auto after = match.view_for(swarm);
    CHECK(after.compiled_modules[seat_index(cloud)]
                                [module_index(module->recipe->module)] == 0);
    CHECK(after.swarm->command == std::vector{module->recipe->module});
    CHECK_FALSE(after.swarm->loot);
    replay_equal(match);
    return;
  }
  FAIL("No seeded opening allows the defender to compile before Loot.");
}
