#include "match/match.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <sstream>

using namespace sudo_game;

namespace {

constexpr auto scale = Seat::one;
constexpr auto other = Seat::two;
constexpr auto home = NodeId::a1;
constexpr auto edge = NodeId::a2;

void play(MatchSession &match, Seat seat, Command command) {
  REQUIRE(match.submit(seat, match.revision(), command) ==
          CommandStatus::accepted);
}

void end(MatchSession &match, Seat seat, int count = 1) {
  for (int i = 0; i < count; ++i)
    play(match, seat, EndTurn{});
}

MatchSession setup(Faction opponent) {
  const MatchConfiguration config{.mode = MatchMode::standard,
                                  .factions =
                                      FactionRoster{Faction::scale, opponent}};
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    MatchSession match{seed, config};
    if (match.view_for(scale).active != scale)
      continue;
    play(match, scale, SetupCommand{ScaleSetup{home, edge}});
    if (opponent == Faction::aws)
      play(match, other, SetupCommand{AwsSetup{NodeId::d3}});
    else
      play(match, other,
           SetupCommand{BotnetSetup{{NodeId::b3, edge, NodeId::b1}, {}, {}}});
    return match;
  }
  FAIL("No seeded opening puts Scale AI first.");
  return {1, config};
}

std::size_t sample_at_edge(const PlayerView &table) {
  const auto &samples = table.scale->samples;
  const auto found = std::ranges::find_if(samples, [&](const auto &sample) {
    return sample.location &&
           std::holds_alternative<RegionId>(*sample.location) &&
           table.map.adjacent(edge, *sample.location);
  });
  REQUIRE(found != samples.end());
  return found - samples.begin();
}

void replay_equal(const MatchSession &match) {
  std::stringstream stream;
  REQUIRE(write_match_record(stream, match.record()));
  const auto record = read_match_record(stream);
  REQUIRE(record);
  const auto restored = MatchSession::replay(*record);
  REQUIRE(restored);
  for (const auto seat : {scale, other}) {
    CHECK(restored->view_for(seat) == match.view_for(seat));
    CHECK(restored->log_for(seat) == match.log_for(seat));
  }
}

}  // namespace

TEST_CASE(
    "Scale AI reveals samples only after extraction and curates by type") {
  auto match = setup(Faction::aws);
  const auto opening = match.view_for(other);
  const auto sample = sample_at_edge(opening);
  CHECK(opening.scale->samples[sample].location.has_value());
  CHECK_FALSE(opening.scale->samples[sample].value);
  const auto type =
      static_cast<std::size_t>(opening.scale->samples[sample].type);
  const auto flipped_center = (type + 2) % 3;
  play(match, scale, ScaleAction{ScaleDeploy{edge, flipped_center, true}});
  CHECK(match.view_for(other).scale->centers[flipped_center].reverse);
  end(match, scale, 4);
  play(match, scale, ScaleAction{ScaleWorkflowMove{0, {home, edge, 1}, {}}});
  end(match, scale);
  play(match, scale, ScaleAction{ScaleExtract{0, edge, sample, {}}});
  const auto extracted = match.view_for(other);
  CHECK(extracted.scale->samples[sample].location == CampusLocation{edge});
  REQUIRE(extracted.scale->samples[sample].value);
  const auto value = *extracted.scale->samples[sample].value;
  CHECK(value >= 1);
  CHECK(value <= 3);
  end(match, scale);
  play(match, scale, ScaleAction{ScaleCurate{0, edge, {sample}}});
  const auto curated = match.view_for(other);
  CHECK(curated.scale->training[type] == 1);
  CHECK(curated.scores[seat_index(scale)] == value);
  CHECK_FALSE(curated.scale->samples[sample].location);
  end(match, scale);
  const auto crowded = match.view_for(scale);
  CHECK(crowded.board[node_index(edge)].processes[0] == 3);
  REQUIRE_FALSE(crowded.hand.empty());
  const auto card = crowded.hand.front().id;
  play(match, scale,
       ScaleAction{ScaleSchedule{{{card, ScaleColumn::extract}}}});
  end(match, scale);
  CHECK(match.view_for(scale).hand.size() == crowded.hand.size() + 1);
  replay_equal(match);
}

TEST_CASE("Scale AI resolves a battle before extracting, and a Bounty returns "
          "the sample") {
  auto match = setup(Faction::botnet);
  const auto before = match.view_for(scale);
  const auto sample = sample_at_edge(before);

  end(match, scale, 5);
  play(match, scale, ScaleAction{ScaleExtract{0, edge, sample, other}});
  const auto interrupt = match.view_for(other);
  REQUIRE(interrupt.battle);
  CHECK_FALSE(interrupt.scale->samples[sample].value);
  play(match, other, BattleResponse{});
  const auto extracted = match.view_for(other);
  REQUIRE(extracted.scale->samples[sample].location == CampusLocation{edge});
  REQUIRE(extracted.scale->samples[sample].value);
  end(match, scale);
  play(match, scale,
       ScaleAction{ScaleWorkflowMove{
           0,
           {edge, home, extracted.board[node_index(edge)].processes[0]},
           {}}});
  end(match, scale, 3);
  end(match, other, 3);
  if (!match.view_for(other).board[node_index(edge)].processes[1])
    play(match, other, MoveProcesses{NodeId::b3, edge, 1});
  play(match, other, StartTargetedBattle{edge, scale});
  play(match, scale, BattleResponse{});
  const auto bounty = match.view_for(other);
  CHECK(bounty.scale->bounty_responder == other);
  CHECK(bounty.scores[seat_index(other)] == 2);
  play(match, other, ScaleAction{ScaleReturnSample{RegionId::f1}});
  const auto returned = match.view_for(scale);
  CHECK(returned.scale->samples[sample].location ==
        CampusLocation{RegionId::f1});
  CHECK(returned.scale->samples[sample].value ==
        extracted.scale->samples[sample].value);
  replay_equal(match);
}

TEST_CASE("Scale AI Advanced Setup deals seeded samples and all three Starter "
          "Tasks") {
  MatchSession match{
      42,
      {.mode = MatchMode::standard,
       .advanced = true,
       .draft = AdvancedSeats{
           2, {Faction::scale, Faction::aws, Faction::ibm, Faction::botnet}}}};
  const auto draft = match.view_for(scale);
  const auto picker = draft.draft->seat;
  play(match, picker, DraftFaction{Faction::scale});
  play(match, picker, SetupCommand{ScaleSetup{home, edge}});
  const auto placed = match.view_for(picker);
  CHECK(placed.board[node_index(home)].processes[seat_index(picker)] == 4);
  CHECK(placed.board[node_index(edge)].processes[seat_index(picker)] == 4);
  for (std::size_t i = 0; i < scale_columns.size(); ++i) {
    REQUIRE(placed.scale->workflow[i].size() == 1);
    CHECK(placed.scale->workflow[i][0].card ==
          (std::variant<ScaleColumn, CardId>{static_cast<ScaleColumn>(i)}));
    CHECK(std::ranges::count_if(placed.scale->samples, [i](const auto &sample) {
            return sample.type == static_cast<ScaleSampleType>(i);
          }) == 4);
  }
  for (std::size_t i = 0; i < placed.map.region_count(); ++i) {
    CHECK(std::ranges::any_of(placed.scale->samples, [i](const auto &sample) {
      return sample.location == CampusLocation{static_cast<RegionId>(i)};
    }));
  }
  replay_equal(match);
}
