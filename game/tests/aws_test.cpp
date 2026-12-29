#include "match/match.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <sstream>

using namespace sudo_game;

namespace {

constexpr auto aws = Seat::one;
constexpr auto virus = Seat::two;
constexpr auto home = NodeId::a1;

CommandStatus play(MatchSession &session, Seat seat, Command action) {
  return session.submit(seat, session.revision(), action);
}

void accept(MatchSession &session, Seat seat, Command action) {
  REQUIRE(play(session, seat, action) == CommandStatus::accepted);
}

void end(MatchSession &session, Seat seat) {
  accept(session, seat, EndTurn{});
}

MatchSession start(std::uint32_t seed) {
  return MatchSession{
      seed,
      {.mode = MatchMode::standard,
       .factions = FactionRoster{Faction::aws, Faction::virus}}};
}

void place_factions(MatchSession &session) {
  accept(session, aws, SetupCommand{AwsSetup{home}});
  accept(session, virus,
         SetupCommand{VirusSetup{NodeId::d3, VirusSuit::compute}});
}

void replay_equal(const MatchSession &session) {
  std::stringstream stream;
  REQUIRE(write_match_record(stream, session.record()));
  const auto record = read_match_record(stream);
  REQUIRE(record);
  const auto reloaded = MatchSession::replay(*record);
  REQUIRE(reloaded);
  for (const auto seat : {aws, virus}) {
    CHECK(reloaded->view_for(seat) == session.view_for(seat));
    CHECK(reloaded->log_for(seat) == session.log_for(seat));
  }
}

void finish_sync(MatchSession &session, Seat seat) {
  end(session, seat);
  auto view = session.view_for(seat);
  while (view.hand.size() > 5) {
    accept(session, seat, DiscardCard{view.hand.back().id});
    view = session.view_for(seat);
  }
  end(session, seat);
}

struct BillingStart {
  MatchSession session;
  CardId build;
  std::vector<CardId> enable;
};

BillingStart billing_start(bool with_outage = false) {
  for (std::uint32_t seed = 1; seed < 2000; ++seed) {
    auto session = start(seed);
    if (session.view_for(aws).active != aws)
      continue;
    place_factions(session);
    const auto virus_hand = session.view_for(virus).hand;
    if (with_outage && std::ranges::count_if(virus_hand, [](const auto &card) {
                         return card.face.suit == "Root";
                       }) < 2)
      continue;
    const auto view = session.view_for(aws);
    for (const auto &card : view.hand) {
      if (card.face.suit != "Compute")
        continue;
      auto prepared = session;
      end(prepared, aws);
      if (play(prepared, aws,
               AwsAction{AwsBuild{card.id, home, AwsCenter::billing}}) !=
          CommandStatus::accepted)
        continue;
      end(prepared, aws);
      end(prepared, aws);
      std::vector<CardId> payment;
      for (const auto &other : view.hand)
        if (other.id != card.id)
          payment.push_back(other.id);
      if (play(prepared, aws,
               AwsAction{AwsEnable{AwsService::cloudformation, payment}}) ==
          CommandStatus::accepted)
        return {std::move(session), card.id, std::move(payment)};
    }
  }
  FAIL("No seeded opening allows a Billing Center and CloudFormation.");
  return {start(1), {}, {}};
}

}  // namespace

TEST_CASE("AWS reveals public payments and uses an enabled service next turn") {
  auto opening = billing_start();
  auto &session = opening.session;
  const auto placed = session.view_for(aws);
  REQUIRE(placed.aws);
  CHECK(placed.aws->cloud_processes == 1);
  CHECK(placed.aws->gateways[node_index(home)]);
  CHECK(placed.board[node_index(home)].processes[seat_index(aws)] == 2);
  end(session, aws);
  const Command build =
      AwsAction{AwsBuild{opening.build, home, AwsCenter::billing}};
  accept(session, aws, build);
  accept(session, aws, AwsAction{AwsRecruit{}});
  CHECK(play(session, aws, AwsAction{AwsRecruit{}}) ==
        CommandStatus::action_limit);
  end(session, aws);
  end(session, aws);
  CHECK(play(session, aws,
             AwsAction{AwsEnable{
                 AwsService::cloudformation,
                 {opening.enable.front(), opening.enable.front()}}}) ==
        CommandStatus::card_not_in_hand);
  accept(session, aws,
         AwsAction{AwsEnable{AwsService::cloudformation, opening.enable}});
  const auto enabled = session.view_for(virus);
  CHECK(enabled.aws->quotas[0] == 2);
  CHECK(enabled.aws->revealed.size() == 3);
  CHECK(enabled.hand_sizes[seat_index(aws)] == 0);
  CHECK(enabled.scores[seat_index(aws)] == 1);
  end(session, aws);
  const auto sync = session.view_for(aws);
  CHECK(sync.aws->revealed.empty());
  end(session, aws);
  const auto drew = session.view_for(aws);
  CHECK(drew.hand.size() == sync.hand.size() + 2);
  end(session, aws);
  end(session, virus);
  end(session, virus);
  finish_sync(session, virus);

  end(session, aws);
  end(session, aws);
  const auto available = session.view_for(aws);
  REQUIRE(available.aws->step == AwsRunStep::services);
  const auto card = std::ranges::find_if(available.hand, [](const auto &entry) {
    return entry.face.suit != "Storage";
  });
  REQUIRE(card != available.hand.end());
  const UseAwsService cloudformation{
      AwsService::cloudformation,
      {},
      AwsBuild{card->id, NodeId::a2, AwsCenter::data}};
  accept(session, aws, cloudformation);
  CHECK(session.view_for(aws).aws->used[0]);
  CHECK(play(session, aws, cloudformation) ==
        CommandStatus::invalid_aws_action);
  replay_equal(session);
}

TEST_CASE(
    "AWS can deploy and move through Gateways without exposing its hand") {
  auto opening = billing_start();
  auto &session = opening.session;
  end(session, aws);
  const auto view = session.view_for(aws);
  const auto to = std::ranges::find_if(view.map.nodes, [&](const auto &node) {
    return node.id != home && node.suit == "Compute";
  });
  REQUIRE(to != view.map.nodes.end());
  const Command connect = AwsAction{AwsConnect{opening.build, to->id, 1, {}}};
  accept(session, aws, connect);
  const auto connected = session.view_for(aws);
  CHECK(connected.aws->cloud_processes == 0);
  CHECK(connected.aws->gateways[node_index(to->id)]);
  CHECK(connected.board[node_index(to->id)].processes[seat_index(aws)] ==
        view.board[node_index(to->id)].processes[seat_index(aws)] + 1);
  REQUIRE(session.undo(session.revision()) == CommandStatus::accepted);
  accept(session, aws, connect);
  CHECK(session.view_for(aws).aws == connected.aws);
  accept(session, aws, AwsAction{AwsCloudMove{to->id, 1, true}});
  CHECK(session.view_for(virus).aws->cloud_processes == 1);
  CHECK(session.view_for(virus).hand.size() == 3);
  CHECK(
      std::ranges::none_of(session.view_for(virus).hand, [&](const auto &card) {
        return card.id == opening.build;
      }));
  replay_equal(session);
}

TEST_CASE("Two-seat Advanced draft offers exactly three militants with AWS") {
  const std::vector eligible{Faction::microsoft, Faction::ibm, Faction::aws,
                             Faction::virus};
  MatchSession session{42,
                       {.mode = MatchMode::standard,
                        .advanced = true,
                        .draft = AdvancedSeats{2, eligible}}};
  const auto offered = session.view_for(Seat::one);
  REQUIRE(offered.draft);
  REQUIRE(offered.draft->pool.size() == 3);
  CHECK(std::ranges::none_of(offered.draft->pool, [](const DraftCard &card) {
    return card.faction == Faction::virus || card.locked;
  }));
  const auto picker = offered.draft->seat;
  accept(session, picker, DraftFaction{Faction::aws});
  auto legacy_record = session.record();
  legacy_record.version = 60;
  auto legacy = MatchSession::replay(legacy_record);
  REQUIRE(legacy);
  accept(*legacy, picker, SetupCommand{AwsSetup{home}});
  CHECK(legacy->view_for(picker)
            .board[node_index(NodeId::a2)]
            .processes[seat_index(picker)] == 2);
  replay_equal(*legacy);
  CHECK_FALSE(session.valid_setup(picker, SetupCommand{AwsSetup{home}}));
  CHECK_FALSE(session.valid_setup(
      picker, SetupCommand{AwsDraftSetup{{home}, {NodeId::b1, NodeId::b1}}}));
  CHECK_FALSE(session.valid_setup(
      picker, SetupCommand{AwsDraftSetup{{home}, {NodeId::b1, NodeId::d3}}}));
  auto alternate = session;
  auto exactly_even = session;
  accept(alternate, picker,
         SetupCommand{AwsDraftSetup{{home}, {NodeId::a2, NodeId::b1}}});
  accept(exactly_even, picker, SetupCommand{AwsSetup{NodeId::b3}});
  accept(session, picker,
         SetupCommand{AwsDraftSetup{{home}, {NodeId::b1, NodeId::b2}}});
  const auto placed = session.view_for(picker);
  std::size_t total = 0;
  for (const auto &node : placed.board)
    total += node.processes[seat_index(picker)];
  CHECK(total == 7);
  CHECK(placed.aws->gateways[node_index(home)]);
  CHECK(placed.board[node_index(NodeId::a2)].processes[seat_index(picker)] ==
        1);
  CHECK(alternate.view_for(picker)
            .board[node_index(NodeId::a2)]
            .processes[seat_index(picker)] == 2);
  CHECK(exactly_even.view_for(picker)
            .board[node_index(NodeId::a2)]
            .processes[seat_index(picker)] == 1);
  replay_equal(session);
  replay_equal(alternate);
  replay_equal(exactly_even);
}

TEST_CASE("AWS Service Outage removes a Quota and repeats the seeded discard") {
  auto opening = billing_start(true);
  auto &session = opening.session;
  end(session, aws);
  accept(session, aws,
         AwsAction{AwsBuild{opening.build, home, AwsCenter::billing}});
  end(session, aws);
  end(session, aws);
  accept(session, aws,
         AwsAction{AwsEnable{AwsService::cloudformation, opening.enable}});
  end(session, aws);
  finish_sync(session, aws);

  end(session, virus);
  const auto payments = session.view_for(virus).hand;
  for (const auto &card : payments)
    if (card.face.suit == "Root")
      accept(session, virus,
             VirusAction{VirusRun{VirusRunKind::store, card.id, {}}});
  end(session, virus);
  finish_sync(session, virus);
  end(session, aws);
  end(session, aws);
  end(session, aws);
  end(session, aws);
  finish_sync(session, aws);

  const auto before = session.view_for(aws);
  CHECK_FALSE(before.aws->broken[0]);
  REQUIRE(before.virus->exposed);
  REQUIRE(before.virus->target == VirusSuit::compute);
  const Command replace = VirusAction{VirusReplace{home, 0}};
  accept(session, virus, replace);
  const auto after = session.view_for(aws);
  CHECK_FALSE(after.aws->enabled[0]);
  CHECK(after.aws->broken[0]);
  CHECK_FALSE(after.aws->broken[1]);
  CHECK(after.aws->quotas == before.aws->quotas);
  CHECK(after.hand.size() + 1 == before.hand.size());
  REQUIRE(session.undo(session.revision()) == CommandStatus::accepted);
  CHECK_FALSE(session.view_for(aws).aws->broken[0]);
  accept(session, virus, replace);
  CHECK(session.view_for(aws).aws->broken[0]);
  CHECK(session.view_for(aws).hand == after.hand);
  CHECK(session.view_for(aws).virus == after.virus);
  replay_equal(session);
}
