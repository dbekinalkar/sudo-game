#include "match/match.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <sstream>

using namespace sudo_game;

namespace {
constexpr auto space = Seat::one;
constexpr auto virus = Seat::two;
constexpr auto home = NodeId::b1;

void play(MatchSession &match, Seat seat, Command command) {
  REQUIRE(match.submit(seat, match.revision(), command) ==
          CommandStatus::accepted);
}

void end(MatchSession &match, Seat seat, int count = 1) {
  for (int i = 0; i < count; ++i)
    play(match, seat, EndTurn{});
}

MatchSession start(std::uint32_t seed) {
  return {seed,
          {.mode = MatchMode::standard,
           .factions = FactionRoster{Faction::spacex, Faction::virus}}};
}

void start_run(MatchSession &match) {
  end(match, space);
  play(match, space, SpaceXAction{SpaceXReinforce{}});
  end(match, space);
}

void replay_equal(const MatchSession &match) {
  std::stringstream stream;
  REQUIRE(write_match_record(stream, match.record()));
  const auto record = read_match_record(stream);
  REQUIRE(record);
  const auto replay = MatchSession::replay(*record);
  REQUIRE(replay);
  for (const auto seat : match.view_for(space).turn_order.participating()) {
    CHECK(replay->view_for(seat) == match.view_for(seat));
    CHECK(replay->log_for(seat) == match.log_for(seat));
  }
}

}  // namespace

TEST_CASE("SpaceX routes Orbital discards to the Constellation before the "
          "Virus Log") {
  REQUIRE(orbital_cards().size() == 14);
  CHECK(std::ranges::count_if(orbital_cards(), [](const auto &card) {
          return card.face.name == "Phased Array";
        }) == 2);
  const Command escalate = SpaceXAction{SpaceXEscalate{home}};
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    auto match = start(seed);
    const auto opening = match.view_for(space);
    if (opening.active != space)
      continue;
    CHECK(opening.deck_size == 57);
    play(match, space, SetupCommand{SpaceXSetup{home}});
    play(match, virus,
         SetupCommand{VirusSetup{NodeId::d3, VirusSuit::compute}});
    const auto link = match.view_for(virus);
    CHECK(link.map.matches(home, "Network"));
    CHECK(link.map.matches(home, "Orbital"));
    start_run(match);
    play(match, space, escalate);

    const auto shield = match.view_for(virus);
    REQUIRE(shield.spacex);
    if (shield.spacex->constellation.empty())
      continue;
    CHECK(shield.virus->log.empty());
    CHECK_FALSE(shield.map.matches(home, "Network"));
    CHECK(shield.map.matches(home, "Orbital"));
    CHECK(shield.map.stations[node_index(home)] == GroundStation::starshield);
    const auto orbital = shield.spacex->constellation.back();
    CHECK(card_by_id(orbital).face.suit == "Orbital");
    REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
    play(match, space, escalate);
    CHECK(match.view_for(space).spacex->constellation == std::vector{orbital});
    auto legacy_record = match.record();
    legacy_record.version = 61;
    auto legacy = MatchSession::replay(legacy_record);
    REQUIRE(legacy);
    end(*legacy, space);
    CHECK(legacy->view_for(space).spacex->sync == SpaceXSyncStep::retaliate);
    end(*legacy, space);
    CHECK(legacy->view_for(space).spacex->sync == SpaceXSyncStep::uplink);

    end(match, space);
    CHECK(match.view_for(space).spacex->sync == SpaceXSyncStep::uplink);
    play(match, space, DrawFromConstellation{true});
    end(match, space);
    const auto drew = match.view_for(space);
    CHECK(std::ranges::any_of(
        drew.hand, [orbital](const auto &card) { return card.id == orbital; }));
    CHECK(drew.spacex->constellation.empty());
    CHECK(std::ranges::none_of(drew.virus->log, [orbital](const auto &card) {
      return card.id == orbital;
    }));
    replay_equal(match);
    return;
  }
  FAIL("No seeded opening discards an Orbital card through Escalate.");
}

TEST_CASE(
    "SpaceX uses a station to compile and deploys across a backbone chain") {
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    auto match = start(seed);
    const auto opening = match.view_for(space);
    if (opening.active != space)
      continue;
    const auto card = std::ranges::find_if(opening.hand, [](const auto &entry) {
      return entry.recipe && entry.recipe->cost == 1 &&
             entry.recipe->cost_suit == "Network";
    });
    if (card == opening.hand.end())
      continue;
    play(match, space, SetupCommand{SpaceXSetup{home}});
    play(match, virus,
         SetupCommand{VirusSetup{NodeId::d3, VirusSuit::compute}});
    play(match, space, CompileModule{card->id, {home}});
    const auto compiled = match.view_for(virus);
    CHECK(compiled.spacex->used_stations[node_index(home)]);
    CHECK(compiled.compiled_modules[0][module_index(card->recipe->module)] ==
          1);

    start_run(match);
    constexpr auto destination = NodeId::c2;
    REQUIRE_FALSE(compiled.map.movement_link(home, destination));
    play(match, space, SpaceXAction{SpaceXDeploy{destination}});
    play(match, space, SpaceXAction{SpaceXDeployMove{home, 3}});
    play(match, space,
         SpaceXAction{SpaceXFinishDeploy{SpaceXDeployResult::station, {}}});
    const auto deployed = match.view_for(space);
    CHECK(deployed.map.stations[node_index(destination)] ==
          GroundStation::starlink);
    CHECK(deployed.board[node_index(destination)].processes[0] == 3);
    CHECK(deployed.turn->actions_spent == 1);
    replay_equal(match);
    return;
  }
  FAIL("No seeded opening deals a Network compilation recipe.");
}

TEST_CASE("SpaceX Advanced draft adds Global Coverage only with three or more "
          "seats") {
  MatchSession match{
      42,
      {.mode = MatchMode::standard,
       .advanced = true,
       .draft = AdvancedSeats{
           3, {Faction::spacex, Faction::aws, Faction::ibm, Faction::swarm}}}};
  const auto before = match.view_for(space);
  const auto picker = before.draft->seat;
  play(match, picker, DraftFaction{Faction::spacex});
  play(match, picker, SetupCommand{SpaceXSetup{home}});
  const auto placement = match.view_for(space);
  CHECK(placement.deck_size == before.deck_size + orbital_cards().size());
  CHECK(placement.map.stations[node_index(home)] == GroundStation::starlink);
  CHECK(placement.board[node_index(home)].processes[seat_index(picker)] == 5);
  replay_equal(match);
}
