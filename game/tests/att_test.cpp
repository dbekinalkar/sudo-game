#include "match/match.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <sstream>

using namespace sudo_game;

namespace {

constexpr auto carrier = Seat::one;
constexpr auto customer = Seat::two;

void accept(MatchSession &match, Seat seat, Command command) {
  REQUIRE(match.submit(seat, match.revision(), command) ==
          CommandStatus::accepted);
}

void end(MatchSession &match, Seat seat) {
  accept(match, seat, EndTurn{});
}

void replay_equal(const MatchSession &session) {
  std::stringstream stream;
  REQUIRE(write_match_record(stream, session.record()));
  const auto record = read_match_record(stream);
  REQUIRE(record);
  const auto replay = MatchSession::replay(*record);
  REQUIRE(replay);
  for (const auto seat : session.view_for(carrier).turn_order.participating()) {
    CHECK(replay->view_for(seat) == session.view_for(seat));
    CHECK(replay->log_for(seat) == session.log_for(seat));
  }
}

MatchSession carrier_first(MapKind map = MapKind::campus) {
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .map = map,
      .factions = FactionRoster{Faction::att, Faction::aws}};
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    MatchSession match{seed, config};
    if (match.view_for(carrier).active == carrier)
      return match;
  }
  FAIL("No seed puts AT&T first.");
  return {1, config};
}

}  // namespace

TEST_CASE("AT&T sells a public card and Lease with the customer's processes") {
  auto match = carrier_first();
  const Command bad_setup = SetupCommand{
      AttSetup{{NodeId::a1, NodeId::b1, NodeId::b1, NodeId::c1}, {1, 1, 1}}};
  CHECK(match.submit(carrier, match.revision(), bad_setup) ==
        CommandStatus::invalid_setup);
  accept(match, carrier,
         SetupCommand{AttSetup{{NodeId::b1, NodeId::b1, NodeId::b1, NodeId::c1},
                               {1, 1, 1}}});
  accept(match, customer, SetupCommand{AwsSetup{NodeId::a1}});
  const auto setup = match.view_for(customer);
  REQUIRE(setup.att);
  CHECK(setup.att->balance == SeatCounts{3, 0, 0, 0});
  CHECK(setup.att->hand == match.view_for(carrier).hand);
  CHECK(setup.hand != setup.att->hand);

  end(match, carrier);
  accept(match, carrier, AttAction{OpenAttExchange{NodeId::b1}});
  const auto exchange = match.view_for(carrier);
  CHECK(exchange.att->exchanges[node_index(NodeId::b1)]);
  CHECK(exchange.att->exchanges_left[2] == 2);
  CHECK(exchange.scores[seat_index(carrier)] == 2);
  CHECK(exchange.att->balance[seat_index(carrier)] == 1);
  end(match, carrier);
  end(match, carrier);

  const auto shopper = match.view_for(customer);
  CHECK(shopper.att->purchases_left == 2);
  const auto card = shopper.att->hand.front();
  accept(match, customer, BuyAttService{AttService::data, card.id, {}});
  const auto data = match.view_for(customer);
  CHECK(data.att->purchases_left == 1);
  CHECK(std::ranges::find(data.hand, card) != data.hand.end());
  CHECK(std::ranges::find(data.att->hand, card) == data.att->hand.end());
  accept(match, customer, BuyAttService{AttService::lease, {}, {}});
  const auto init = match.view_for(customer);
  CHECK_FALSE(init.att->purchases_left);
  CHECK(init.att->payments == SeatCounts{0, 2, 0, 0});
  CHECK(init.rulers[node_index(NodeId::c1)] == carrier);
  end(match, customer);
  const auto run = match.view_for(customer);
  CHECK(run.rulers[node_index(NodeId::c1)] == customer);
  CHECK(run.board[node_index(NodeId::c1)].processes[seat_index(carrier)] == 1);
  CHECK(run.board[node_index(NodeId::c1)].processes[seat_index(customer)] == 0);
  CHECK(match.submit(customer, match.revision(),
                     MoveProcesses{NodeId::c1, NodeId::b3, 1}) ==
        CommandStatus::invalid_process_count);
  CHECK(match.submit(customer, match.revision(),
                     StartTargetedBattle{NodeId::c1, carrier}) ==
        CommandStatus::battle_requires_two_sides);
  replay_equal(match);

  end(match, customer);
  end(match, customer);
  end(match, customer);
  end(match, customer);
  end(match, customer);
  const auto next = match.view_for(carrier);
  CHECK_FALSE(next.att->lease);
  CHECK(next.att->payments == SeatCounts{});
  CHECK(next.att->balance == SeatCounts{1, 2, 0, 0});
  CHECK(next.rulers[node_index(NodeId::c1)] == carrier);
}

TEST_CASE("AT&T Long Lines and paid Transit use variant map backbones") {
  const auto kind = GENERATE(MapKind::campus, MapKind::backbone);
  auto match = carrier_first(kind);
  const auto opening = match.view_for(carrier);
  REQUIRE_FALSE(opening.map.backbones().empty());
  const auto [from, to] = [&]() {
    for (const auto &link : opening.map.backbones())
      if (!opening.map.movement_link(link.first, link.second))
        return std::pair{link.first, link.second};
    FAIL("Map needs a backbone without a parallel ordinary link.");
    return std::pair{NodeId::a1, NodeId::a2};
  }();
  accept(match, carrier, SetupCommand{AttSetup{{from, to, to, to}, {1, 1, 1}}});
  const auto home =
      std::ranges::find_if(opening.map.nodes, [&](const auto &node) {
        return opening.map.opposite_corner(node.id).has_value() &&
               opening.map.link_is_open(node.id, from);
      });
  REQUIRE(home != opening.map.nodes.end());
  accept(match, customer, SetupCommand{AwsSetup{home->id}});
  end(match, carrier);
  accept(match, carrier,
         AttAction{CommitAttCredit{carrier, MoveProcesses{from, to, 1}}});
  CHECK(match.view_for(carrier).att->committed[0] == 1);
  end(match, carrier);
  end(match, carrier);

  accept(match, customer, BuyAttService{AttService::transit, {}, {}});
  end(match, customer);
  const auto before = match.view_for(customer);
  const Command trip = MoveProcesses{from, to, 1};
  REQUIRE(before.rulers[node_index(from)] == customer);
  REQUIRE(before.att->transit);
  accept(match, customer, trip);
  CHECK(match.view_for(customer).board[node_index(to)].processes[1] ==
        before.board[node_index(to)].processes[1] + 1);
  replay_equal(match);
}

TEST_CASE("AT&T Advanced placement preserves public starting hand selection") {
  MatchSession match{
      42,
      {.mode = MatchMode::standard,
       .advanced = true,
       .draft = AdvancedSeats{
           3, {Faction::att, Faction::aws, Faction::ibm, Faction::virus}}}};
  const auto draft = match.view_for(carrier);
  REQUIRE(draft.draft);
  if (draft.draft->pool.back().locked &&
      draft.draft->pool.back().faction == Faction::att) {
    const auto seat = draft.draft->seat;
    const auto pick = draft.draft->pool.front().faction;
    accept(match, seat, DraftFaction{pick});
    if (pick == Faction::aws)
      accept(match, seat, SetupCommand{AwsSetup{NodeId::a1}});
    else
      accept(match, seat,
             SetupCommand{IbmSetup{NodeId::a1, IbmOperator::compiler}});
  }
  const auto next = match.view_for(carrier).draft->seat;
  accept(match, next, DraftFaction{Faction::att});
  accept(match, next,
         SetupCommand{AttSetup{{NodeId::b1, NodeId::b1, NodeId::b2, NodeId::a3},
                               {1, 2, 3}}});
  const auto placed = match.view_for(next);
  CHECK(placed.standard->att);
  CHECK(placed.att->payments[seat_index(next)] == 3);
  CHECK(placed.att->prices == AttPrices{1, 2, 3});
  replay_equal(match);
}

TEST_CASE("Lease puts leased battle casualties back in AT&T's supply") {
  const auto kind =
      GENERATE(MapKind::campus, MapKind::backbone, MapKind::switchboard,
               MapKind::firewall, MapKind::partition, MapKind::outage);
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .map = kind,
      .factions = FactionRoster{Faction::att, Faction::aws, Faction::virus}};
  constexpr auto opponent = Seat::three;
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    MatchSession match{seed, config};
    const auto order = match.view_for(carrier).turn_order;
    if (order.seats[0] != carrier || order.seats[1] != customer)
      continue;
    CAPTURE(map_name(kind), seed);
    const auto &map = match.board_map();
    struct Placement {
      NodeId aws;
      NodeId virus;
      NodeId carrier_site;
      NodeId battle_site;
    };
    std::optional<Placement> placement;
    for (const auto &home : map.nodes) {
      const auto enemy = map.opposite_corner(home.id);
      if (!enemy)
        continue;
      for (const auto &site : map.nodes) {
        if (site.id == home.id || !map.link_is_open(*enemy, site.id) ||
            map.link_is_open(home.id, site.id))
          continue;
        const auto origin =
            std::ranges::find_if(map.nodes, [&](const auto &source) {
              return source.id != home.id && source.id != *enemy &&
                     map.touches_backbone(source.id) &&
                     (source.id == site.id ||
                      map.movement_link(source.id, site.id));
            });
        if (origin != map.nodes.end()) {
          placement = {home.id, *enemy, origin->id, site.id};
          break;
        }
      }
      if (placement)
        break;
    }
    REQUIRE(placement);
    const auto [aws_home, virus_home, carrier_site, battle_site] = *placement;
    const auto spare = std::ranges::find_if(map.nodes, [&](const auto &site) {
      return site.id != battle_site && map.touches_backbone(site.id);
    });
    REQUIRE(spare != map.nodes.end());
    const auto rest = carrier_site == battle_site ? spare->id : carrier_site;
    accept(match, carrier,
           SetupCommand{AttSetup{{rest, rest, rest, carrier_site}, {1, 1, 1}}});
    accept(match, customer, SetupCommand{AwsSetup{aws_home}});
    accept(match, opponent,
           SetupCommand{VirusSetup{virus_home, VirusSuit::network}});
    end(match, carrier);
    if (carrier_site != battle_site)
      accept(match, carrier,
             AttAction{CommitAttCredit{
                 carrier, MoveProcesses{carrier_site, battle_site, 1}}});
    end(match, carrier);
    end(match, carrier);
    accept(match, customer, BuyAttService{AttService::lease, {}, {}});
    end(match, customer);
    const auto before = match.view_for(customer);
    REQUIRE(before.board[node_index(battle_site)].processes ==
            ProcessCounts{1, 0, 1, 0});
    accept(match, customer, StartTargetedBattle{battle_site, opponent});
    accept(match, opponent, BattleResponse{});
    const auto after = match.view_for(customer);
    if (after.board[node_index(battle_site)].processes[seat_index(carrier)] !=
        0)
      continue;
    CHECK(
        after.board[node_index(battle_site)].processes[seat_index(customer)] ==
        0);
    CHECK(after.crash_dump_processes[seat_index(customer)] == 0);
    CHECK(after.att->payments[seat_index(customer)] == 1);
    replay_equal(match);
    return;
  }
  FAIL("No seeded battle assigned a casualty to a leased AT&T process.");
}

TEST_CASE("AT&T compilation and Sell allocate the same credit on an uncovered "
          "track") {
  const bool sell = GENERATE(false, true);
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .factions = FactionRoster{Faction::att, Faction::aws}};
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    MatchSession match{seed, config};
    if (match.view_for(carrier).active != carrier)
      continue;
    const auto hand = match.view_for(carrier).hand;
    const auto recipe = std::ranges::find_if(hand, [](const auto &card) {
      return card.recipe && card.recipe->cost == 1 &&
             card.recipe->cost_suit == "Network";
    });
    if (recipe == hand.end())
      continue;
    accept(match, carrier,
           SetupCommand{AttSetup{
               {NodeId::b1, NodeId::b1, NodeId::b1, NodeId::c1}, {1, 1, 1}}});
    accept(match, customer, SetupCommand{AwsSetup{NodeId::a1}});
    end(match, carrier);
    const Command compile =
        AttAction{AttCompile{recipe->id, {{carrier, 2}}, {}, sell}};
    CHECK(match.submit(carrier, match.revision(), compile) ==
          CommandStatus::invalid_att_action);
    accept(match, carrier, AttAction{OpenAttExchange{NodeId::b1}});
    accept(match, carrier, compile);
    const auto result = match.view_for(customer);
    CHECK(result.att->allocations[2] == std::vector{carrier});
    CHECK(result.att->balance[0] == 0);
    CHECK(result.att->payments[0] == (sell ? 1 : 0));
    CHECK(result.compiled_modules[0][module_index(recipe->recipe->module)] ==
          (sell ? 0 : 1));
    replay_equal(match);
    return;
  }
  FAIL("No seeded opening yields a single-Network compilation recipe.");
}

TEST_CASE(
    "Losing an AT&T Exchange permanently removes it and halves the Balance") {
  auto match = carrier_first();
  constexpr auto node = NodeId::b1;
  accept(match, carrier,
         SetupCommand{AttSetup{{node, node, node, NodeId::c1}, {1, 1, 1}}});
  accept(match, customer, SetupCommand{AwsSetup{NodeId::a1}});
  end(match, carrier);
  accept(match, carrier, AttAction{OpenAttExchange{node}});
  end(match, carrier);
  end(match, carrier);

  const auto shoppers = match.view_for(customer);
  accept(match, customer,
         BuyAttService{AttService::data, shoppers.att->hand.front().id, {}});
  accept(match, customer, BuyAttService{AttService::lease, {}, {}});
  for (int step = 0; step < 6; ++step)
    end(match, customer);
  end(match, carrier);
  accept(
      match, carrier,
      AttAction{CommitAttCredit{carrier, MoveProcesses{node, NodeId::c1, 4}}});
  end(match, carrier);
  end(match, carrier);

  end(match, customer);
  end(match, customer);
  const auto before = match.view_for(customer);
  CHECK(before.att->balance[seat_index(customer)] == 2);
  accept(match, customer, StartBattle{node});
  accept(match, carrier, BattleResponse{});
  const auto after = match.view_for(customer);
  CHECK_FALSE(after.att->exchanges[node_index(node)]);
  CHECK(after.att->exchanges_left[2] == before.att->exchanges_left[2]);
  CHECK(after.att->balance[seat_index(customer)] == 1);
  CHECK(after.scores[seat_index(customer)] ==
        before.scores[seat_index(customer)] + 1);
  replay_equal(match);
}
