#include "match/match.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <sstream>

using namespace sudo_game;

namespace {
constexpr auto bears = Seat::one;
constexpr auto cloud = Seat::two;
constexpr auto site = NodeId::b1;

void play(MatchSession &match, Seat seat, Command action) {
  CAPTURE(seat_index(seat), match.revision(), action.index());
  REQUIRE(match.submit(seat, match.revision(), action) ==
          CommandStatus::accepted);
}

void end(MatchSession &match, Seat seat, int count = 1) {
  for (int i = 0; i < count; ++i)
    play(match, seat, EndTurn{});
}

void end_aws_turn(MatchSession &match) {
  end(match, cloud, 5);
  const auto hand = match.view_for(cloud).hand;
  for (std::size_t i = 5; i < hand.size(); ++i)
    play(match, cloud, DiscardCard{hand[i].id});
  end(match, cloud);
}

void end_bears_turn(MatchSession &match) {
  end(match, bears, 3);
  const auto hand = match.view_for(bears).hand;
  for (std::size_t i = 5; i < hand.size(); ++i)
    play(match, bears, DiscardCard{hand[i].id});
  end(match, bears);
}

void replay_equal(const MatchSession &match) {
  std::stringstream stream;
  REQUIRE(write_match_record(stream, match.record()));
  const auto record = read_match_record(stream);
  REQUIRE(record);
  const auto replay = MatchSession::replay(*record);
  REQUIRE(replay);
  for (const auto player : match.view_for(bears).turn_order.participating()) {
    CHECK(replay->view_for(player) == match.view_for(player));
    CHECK(replay->log_for(player) == match.log_for(player));
  }
}
}  // namespace

TEST_CASE(
    "Dancing Bears capture Assets, retire every Cell, and release at Reset") {
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .factions = FactionRoster{Faction::bears, Faction::aws}};
  for (std::uint32_t seed = 1; seed < 150; ++seed) {
    MatchSession match{seed, config};
    const auto initial = match.view_for(bears);
    if (initial.active != bears)
      continue;
    std::vector<RegionId> regions;
    for (std::size_t i = 0; i < initial.map.region_count(); ++i) {
      if (initial.map.adjacent(site, static_cast<RegionId>(i)))
        regions.push_back(static_cast<RegionId>(i));
    }
    REQUIRE_FALSE(regions.empty());
    const auto near = regions.front();
    std::array placements{near, RegionId::f1, RegionId::f2};
    if (near == RegionId::f1 || near == RegionId::f2) {
      placements[1] = RegionId::f3;
      placements[2] = RegionId::f4;
    }
    play(match, bears,
         SetupCommand{BearsSetup{
             {CellProfile::gladiator, CellProfile::thief, CellProfile::vagrant},
             placements}});
    play(match, cloud, SetupCommand{AwsSetup{NodeId::a1}});
    play(match, bears, BearsAction{ReadyBearsCell{0, {}}});
    end(match, bears);
    play(match, bears, BearsAction{BearsMove{site, 1}});
    play(match, bears,
         BearsAction{StartBearsOperation{BearsOperation::assault, {0}}});
    play(match, bears, BearsAction{BearsBattle{cloud, {}}});
    play(match, cloud, BattleResponse{});
    const auto pending = match.view_for(bears);
    if (pending.bears->capture_regions.empty() ||
        pending.bears->cells[0].site != CampusLocation{site})
      continue;
    while (!match.view_for(bears).bears->capture_regions.empty()) {
      const auto prompt = match.view_for(bears);
      play(match, bears,
           BearsAction{
               ChooseBearsCapture{prompt.bears->capture_regions.front()}});
    }
    const auto captured = match.view_for(bears);
    CHECK(captured.bears->persistence[node_index(site)]);
    CHECK_FALSE(captured.bears->arsenal[0].ready);
    const auto assets = captured.bears->assets.size();
    REQUIRE(assets >= 1);
    CHECK(captured.board[node_index(site)].processes[seat_index(cloud)] ==
          2 - assets);
    end_bears_turn(match);
    end_aws_turn(match);

    CHECK(match.submit(bears, match.revision(),
                       BearsAction{ReadyBearsCell{0, {}}}) ==
          CommandStatus::invalid_bears_action);
    play(match, bears, BearsAction{ReadyBearsCell{1, {}}});
    end(match, bears);
    end_bears_turn(match);
    end_aws_turn(match);

    play(match, bears, BearsAction{ReadyBearsCell{2, {}}});
    end(match, bears);
    end(match, bears, 3);
    const auto reset = match.view_for(cloud);
    CHECK(reset.bears->release == cloud);
    CHECK(std::ranges::all_of(reset.bears->cells, &BearsCell::ready));
    CHECK(std::ranges::all_of(reset.bears->arsenal, &ArsenalModule::ready));
    play(match, cloud, BearsAction{ReleaseBearsAssets{site}});
    const auto released = match.view_for(bears);
    CHECK(released.bears->assets.empty());
    CHECK(released.board[node_index(site)].processes[seat_index(cloud)] == 2);
    replay_equal(match);
    return;
  }
  FAIL("No seeded Bears battle captures an Asset while the active Cell "
       "survives.");
}

TEST_CASE("Dancing Bears choose three of four dealt Advanced Cell Profiles") {
  MatchSession match{
      42,
      {.mode = MatchMode::standard,
       .advanced = true,
       .draft = AdvancedSeats{
           3, {Faction::bears, Faction::aws, Faction::ibm, Faction::spacex}}}};
  auto initial = match.view_for(bears);
  REQUIRE(initial.draft);
  if (initial.draft->pool.back().locked &&
      initial.draft->pool.back().faction == Faction::bears) {
    const auto other = initial.draft->seat;
    const auto chosen = initial.draft->pool.front().faction;
    play(match, other, DraftFaction{chosen});
    if (chosen == Faction::aws)
      play(match, other, SetupCommand{AwsSetup{NodeId::d3}});
    else if (chosen == Faction::spacex)
      play(match, other, SetupCommand{SpaceXSetup{site}});
    else
      play(match, other,
           SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}});
  }
  const auto ready = match.view_for(bears);
  const auto picker = ready.draft->seat;
  play(match, picker, DraftFaction{Faction::bears});
  const auto offer = match.view_for(picker).draft->pending_placement->cells;
  REQUIRE(offer.size() == 4);
  play(match, picker,
       SetupCommand{BearsSetup{{offer[0], offer[1], offer[2]},
                               {RegionId::f1, RegionId::f3, RegionId::f4}}});
  const auto placed = match.view_for(picker);
  CHECK(placed.bears->arsenal.size() == 6);
  CHECK(placed.bears->cells[1].profile == offer[1]);
  CHECK(placed.bears->operators[static_cast<std::size_t>(RegionId::f4)] == 1);
  replay_equal(match);
}

TEST_CASE("Base eligibility excludes choosing both Worm and Dancing Bears") {
  const MatchConfiguration standard{
      .mode = MatchMode::standard,
      .factions =
          FactionRoster{Faction::microsoft, Faction::bears, Faction::worm}};
  REQUIRE_THROWS_AS((MatchSession{42, standard}), std::invalid_argument);
  const MatchConfiguration advanced{
      .mode = MatchMode::standard,
      .advanced = true,
      .draft = AdvancedSeats{
          3,
          {Faction::microsoft, Faction::ibm, Faction::bears, Faction::worm}}};
  REQUIRE_THROWS_AS((MatchSession{42, advanced}), std::invalid_argument);
}
