#include "match/match.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <sstream>

using namespace sudo_game;

namespace {

constexpr auto crowd = Seat::one;
constexpr auto carrier = Seat::two;
constexpr auto space = Seat::three;
constexpr auto cloud = Seat::four;
constexpr auto station = NodeId::b1;

void play(MatchSession &match, Seat seat, Command command) {
  CAPTURE(seat_index(seat), match.revision(), command.index());
  REQUIRE(match.submit(seat, match.revision(), command) ==
          CommandStatus::accepted);
}

void end(MatchSession &match, Seat seat, int count = 1) {
  for (int i = 0; i < count; ++i)
    play(match, seat, EndTurn{});
}

void replay_equal(const MatchSession &match) {
  std::stringstream stream;
  REQUIRE(write_match_record(stream, match.record()));
  const auto record = read_match_record(stream);
  REQUIRE(record);
  const auto replay = MatchSession::replay(*record);
  REQUIRE(replay);
  for (const auto seat : match.view_for(crowd).turn_order.participating()) {
    CHECK(replay->view_for(seat) == match.view_for(seat));
    CHECK(replay->log_for(seat) == match.log_for(seat));
  }
}

bool network_or_root(const Card &card) {
  return card.face.suit == "Network" || card.face.suit == "Root";
}

void finish_crowd_turn(MatchSession &match) {
  end(match, crowd, 2);
  const auto revealed = match.view_for(crowd).crowdstrike->revealed;
  for (const auto card : revealed)
    play(match, crowd,
         CrowdAction{CrowdReview{
             card, CrowdReviewMode::return_card, {}, {}, {}, false}});
  end(match, crowd, 3);
  auto hand = match.view_for(crowd).hand;
  if (hand.size() > 5)
    for (const auto &card : std::span{hand}.subspan(5))
      play(match, crowd, DiscardCard{card.id});
  end(match, crowd);
}

void finish_spacex_turn(MatchSession &match, bool deploy = false) {
  end(match, space);
  play(match, space, SpaceXAction{SpaceXReinforce{}});
  end(match, space);
  if (deploy) {
    play(match, space, SpaceXAction{SpaceXDeploy{NodeId::b2}});
    play(match, space, SpaceXAction{SpaceXDeployMove{station, 4}});
    play(match, space,
         SpaceXAction{SpaceXFinishDeploy{SpaceXDeployResult::finish, {}}});
  }
  end(match, space, 2);
  auto hand = match.view_for(space).hand;
  if (hand.size() > 5)
    for (const auto &card : std::span{hand}.subspan(5))
      play(match, space, DiscardCard{card.id});
  end(match, space);
}

void finish_cloud_turn(MatchSession &match) {
  end(match, cloud, 5);
  auto hand = match.view_for(cloud).hand;
  if (hand.size() > 5)
    for (const auto &card : std::span{hand}.subspan(5))
      play(match, cloud, DiscardCard{card.id});
  end(match, cloud);
}
}  // namespace

TEST_CASE("CrowdStrike audits Prevention and handles an enemy's Exception") {
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .factions = FactionRoster{Faction::crowdstrike, Faction::aws}};
  constexpr auto customer = Seat::two;
  constexpr auto node = NodeId::d3;
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    MatchSession match{seed, config};
    const auto start = match.view_for(crowd);
    if (start.active != crowd)
      continue;
    std::vector<Card> revealed;
    std::ranges::copy_if(start.hand, std::back_inserter(revealed),
                         network_or_root);
    if (revealed.size() < 2)
      continue;
    play(match, crowd, SetupCommand{CrowdStrikeSetup{NodeId::a1, node}});
    play(match, customer, SetupCommand{AwsSetup{node}});
    play(match, crowd, CrowdAction{CrowdRecruit{revealed[0].id, node}});
    play(match, crowd, CrowdAction{CrowdInstall{revealed[1].id, node, 0}});
    CHECK(match.view_for(customer).crowdstrike->revealed.size() == 2);
    finish_crowd_turn(match);
    const auto audited = match.view_for(customer);
    CHECK(audited.crowdstrike->endpoints[node_index(node)] ==
          EndpointMode::prevention);
    CHECK(audited.scores[seat_index(crowd)] == 1);
    end(match, customer);
    const Command transfer = AwsAction{AwsCloudMove{node, 1, false}};
    CHECK(match.submit(customer, match.revision(), transfer) ==
          CommandStatus::invalid_aws_action);
    play(match, customer, CrowdException{node});
    CHECK(match.view_for(customer).crowdstrike->exception == node);
    CHECK(match.submit(customer, match.revision(), transfer) ==
          CommandStatus::crowd_response_required);
    play(match, crowd, CrowdRespondException{0, true});
    CHECK(match.view_for(customer).crowdstrike->reserves == 1);
    CHECK(match.view_for(customer).crowdstrike->endpoints[node_index(node)] ==
          EndpointMode::detection);
    play(match, customer, transfer);
    replay_equal(match);
    return;
  }
  FAIL("No seeded opening yields matching CrowdStrike cards.");
}

TEST_CASE("SpaceX chooses between CrowdStrike and Global Coverage defending "
          "processes") {
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .factions = FactionRoster{Faction::crowdstrike, Faction::att,
                                Faction::spacex, Faction::aws}};
  for (std::uint32_t seed = 1; seed < 15000; ++seed) {
    MatchSession match{seed, config};
    const auto start = match.view_for(crowd);
    const SeatArray expected{crowd, carrier, space, cloud};
    if (start.turn_order.seats != expected)
      continue;
    const auto provider_hand = match.view_for(carrier).hand;
    const auto coverage =
        std::ranges::find_if(provider_hand, [](const auto &card) {
          return card.monopoly == Monopoly::global_coverage;
        });
    const auto install = std::ranges::find_if(start.hand, network_or_root);
    if (coverage == provider_hand.end() || install == start.hand.end())
      continue;
    play(match, crowd, SetupCommand{CrowdStrikeSetup{NodeId::d3, station}});
    play(match, carrier,
         SetupCommand{AttSetup{{station, NodeId::c1, NodeId::c2, NodeId::a3},
                               {1, 1, 1}}});
    play(match, space, SetupCommand{SpaceXSetup{station}});
    play(match, cloud, SetupCommand{AwsSetup{NodeId::a1}});

    end(match, crowd);
    play(match, crowd, CrowdAction{CrowdInstall{install->id, station, 0}});
    finish_crowd_turn(match);
    end(match, carrier);
    play(match, carrier, AttAction{OpenAttExchange{NodeId::a3}});
    end(match, carrier, 2);
    // Each customer declines the optional service window.
    end(match, space);
    finish_spacex_turn(match, true);
    end(match, cloud);
    finish_cloud_turn(match);
    for (int round = 0; round < 10; ++round) {
      end(match, crowd);
      finish_crowd_turn(match);
      if (match.view_for(carrier).scores[seat_index(carrier)] >= 10)
        break;
      end(match, carrier, 3);
      end(match, space);
      finish_spacex_turn(match);
      end(match, cloud);
      finish_cloud_turn(match);
    }
    REQUIRE(match.view_for(carrier).scores[seat_index(carrier)] >= 10);
    end(match, carrier);
    play(match, carrier, ActivateMonopoly{coverage->id, {}});
    end(match, carrier, 2);
    end(match, space);
    finish_spacex_turn(match);
    end(match, cloud, 2);
    play(match, cloud, StartTargetedBattle{station, space});
    play(match, space, BattleResponse{});

    const auto prompt = match.view_for(space).defense_support;
    if (!prompt)
      continue;
    CHECK(prompt->hits == 1);
    CHECK(prompt->crowdstrike == 2);
    CHECK(prompt->orbital == 1);
    CHECK(match.submit(space, match.revision(), ChooseDefenseSupport{0, 0}) ==
          CommandStatus::defense_support_required);
    play(match, space, ChooseDefenseSupport{0, 1});
    const auto resolved = match.view_for(space);
    CHECK(resolved.board[node_index(station)].processes[seat_index(carrier)] ==
          0);
    CHECK(resolved.board[node_index(station)].processes[seat_index(crowd)] ==
          2);
    replay_equal(match);
    return;
  }
  FAIL("No seeded battle offers a choice between the two supporting factions.");
}

TEST_CASE("CrowdStrike does not Intervene when Worm is defending") {
  constexpr auto worm = Seat::three;
  constexpr auto attacker = Seat::two;
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .factions =
          FactionRoster{Faction::crowdstrike, Faction::aws, Faction::worm}};
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    MatchSession match{seed, config};
    const auto initial = match.view_for(crowd);
    if (initial.turn_order.seats[0] != crowd ||
        initial.turn_order.seats[1] != worm)
      continue;
    const auto payment = std::ranges::find_if(initial.hand, network_or_root);
    if (payment == initial.hand.end())
      continue;
    std::optional<RegionId> region;
    for (std::size_t i = 0; i < initial.map.region_count(); ++i) {
      const auto off_grid = static_cast<RegionId>(i);
      if (initial.map.adjacent(off_grid, station)) {
        region = off_grid;
        break;
      }
    }
    REQUIRE(region);
    play(match, crowd, SetupCommand{CrowdStrikeSetup{NodeId::d3, station}});
    play(match, worm, SetupCommand{WormSetup{WormProfile::recycler, *region}});
    play(match, attacker, SetupCommand{AwsSetup{NodeId::a1}});
    play(match, crowd, CrowdAction{CrowdInstall{payment->id, station, 0}});
    finish_crowd_turn(match);
    play(match, worm, WormMove{station, true});
    end(match, worm, 3);
    end(match, attacker);
    play(match, attacker, StartTargetedBattle{station, worm});
    play(match, worm, BattleResponse{});
    const auto damaged = match.view_for(worm);
    if (damaged.worm->damage_required) {
      std::vector<std::size_t> chosen;
      for (std::size_t i = 0; i < damaged.worm->damage_required; ++i)
        chosen.push_back(i);
      play(match, worm, ChooseWormDamage{chosen});
    }
    const auto after = match.view_for(crowd);
    CHECK_FALSE(after.defense_support);
    CHECK(after.board[node_index(station)].processes[seat_index(attacker)] ==
          2);
    CHECK(after.board[node_index(station)].processes[seat_index(crowd)] == 2);
    replay_equal(match);
    return;
  }
  FAIL("No seeded opening supports a Worm defense at an Endpoint.");
}

TEST_CASE(
    "CrowdStrike Evict moves defending processes without rolled counter-hits") {
  constexpr auto defender = Seat::two;
  constexpr auto site = NodeId::d3;
  constexpr auto destination = NodeId::c1;
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .factions = FactionRoster{Faction::crowdstrike, Faction::aws}};
  for (std::uint32_t seed = 1; seed < 150; ++seed) {
    MatchSession match{seed, config};
    const auto initial = match.view_for(crowd);
    if (initial.active != crowd)
      continue;
    const auto review =
        std::ranges::find_if(initial.hand, [](const auto &card) {
          return card.face.suit == "Network";
        });
    if (review == initial.hand.end())
      continue;
    const auto install =
        std::ranges::find_if(initial.hand, [&](const auto &card) {
          return card.id != review->id && network_or_root(card);
        });
    if (install == initial.hand.end())
      continue;
    play(match, crowd, SetupCommand{CrowdStrikeSetup{NodeId::a1, site}});
    play(match, defender, SetupCommand{AwsSetup{site}});
    play(match, crowd, CrowdAction{CrowdInstall{install->id, site, 0}});
    play(match, crowd, CrowdAction{CrowdRecruit{review->id, site}});
    end(match, crowd, 2);
    const auto before = match.view_for(crowd);
    play(match, crowd,
         CrowdAction{CrowdReview{review->id, CrowdReviewMode::evict, site,
                                 destination, defender, false}});
    play(match, defender, BattleResponse{});
    const auto after = match.view_for(crowd);
    const auto moved =
        before.board[node_index(site)].processes[seat_index(defender)] -
        after.board[node_index(site)].processes[seat_index(defender)];
    if (!moved)
      continue;
    CHECK(after.board[node_index(site)].processes[seat_index(crowd)] ==
          before.board[node_index(site)].processes[seat_index(crowd)]);
    CHECK(
        after.board[node_index(destination)].processes[seat_index(defender)] ==
        before.board[node_index(destination)].processes[seat_index(defender)] +
            moved);
    CHECK(after.aws->gateways[node_index(site)]);
    replay_equal(match);
    return;
  }
  FAIL("No seeded Evict battle moves a defending process.");
}

TEST_CASE("CrowdStrike Advanced setup places four home processes and a "
          "separate post") {
  MatchSession match{
      42,
      {.mode = MatchMode::standard,
       .advanced = true,
       .draft = AdvancedSeats{3,
                              {Faction::crowdstrike, Faction::spacex,
                               Faction::aws, Faction::ibm}}}};
  const auto initial = match.view_for(crowd);
  REQUIRE(initial.draft);
  if (initial.draft->pool.back().locked &&
      initial.draft->pool.back().faction == Faction::crowdstrike) {
    const auto picker = initial.draft->seat;
    const auto first = initial.draft->pool.front().faction;
    play(match, picker, DraftFaction{first});
    if (first == Faction::spacex)
      play(match, picker, SetupCommand{SpaceXSetup{NodeId::b1}});
    else if (first == Faction::aws)
      play(match, picker,
           SetupCommand{AwsDraftSetup{{NodeId::d3}, {NodeId::c2, NodeId::d2}}});
    else
      play(match, picker,
           SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}});
  }
  const auto picker = match.view_for(crowd).draft->seat;
  play(match, picker, DraftFaction{Faction::crowdstrike});
  play(match, picker, SetupCommand{CrowdStrikeSetup{NodeId::a1, NodeId::c1}});
  const auto placed = match.view_for(picker);
  CHECK(placed.board[node_index(NodeId::a1)].processes[seat_index(picker)] ==
        4);
  CHECK(placed.board[node_index(NodeId::c1)].processes[seat_index(picker)] ==
        2);
  CHECK(std::ranges::count(placed.crowdstrike->endpoints, EndpointMode::none) ==
        campus_node_count);
  replay_equal(match);
}
