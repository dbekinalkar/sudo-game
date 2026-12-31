#include "match/match.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <sstream>

using namespace sudo_game;

namespace {
constexpr auto net = Seat::one;
constexpr auto cloud = Seat::two;
constexpr auto virus = Seat::three;
constexpr auto site = NodeId::b2;

void play(MatchSession &match, Seat seat, Command command) {
  REQUIRE(match.submit(seat, match.revision(), command) ==
          CommandStatus::accepted);
}

void end(MatchSession &match, Seat seat, int times = 1) {
  for (int i = 0; i < times; ++i)
    play(match, seat, EndTurn{});
}

bool matches_probe(const Card &card) {
  return card.face.suit == "Network" || card.face.suit == "Root";
}

MatchSession setup(bool probe_payments = false) {
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .factions = FactionRoster{Faction::botnet, Faction::aws, Faction::virus}};
  for (std::uint32_t seed = 1; seed < 200; ++seed) {
    MatchSession match{seed, config};
    const auto order = match.view_for(net).turn_order;
    if (order.seats[0] != net || order.seats[1] != cloud)
      continue;
    const auto hand = match.view_for(cloud).hand;
    if (probe_payments && std::ranges::count_if(hand, matches_probe) < 2)
      continue;
    play(match, net,
         SetupCommand{BotnetSetup{{NodeId::b3, NodeId::a2, site}, {}, {}}});
    play(match, cloud, SetupCommand{AwsSetup{NodeId::a1}});
    play(match, virus,
         SetupCommand{VirusSetup{NodeId::d3, VirusSuit::compute}});
    return match;
  }
  FAIL("No seeded Botnet opening meets the fixture conditions.");
  return {1, config};
}

void plant(MatchSession &match, BotnetPayload type, bool add_process) {
  end(match, net, 3);
  play(match, net, BotnetAction{PlantBotnetPayload{site, type}});
  if (add_process)
    play(match, net, MoveProcesses{NodeId::b3, site, 1});
  end(match, net, 3);
}

void replay_equal(const MatchSession &match) {
  std::stringstream saved;
  REQUIRE(write_match_record(saved, match.record()));
  const auto record = read_match_record(saved);
  REQUIRE(record);
  const auto replay = MatchSession::replay(*record);
  REQUIRE(replay);
  for (const auto seat : match.view_for(net).turn_order.participating()) {
    CHECK(replay->view_for(seat) == match.view_for(seat));
    CHECK(replay->log_for(seat) == match.log_for(seat));
  }
}

}  // namespace

TEST_CASE("Probe guesses and outcomes are public while the card is private") {
  auto match = setup(true);
  plant(match, BotnetPayload::phishing, false);
  const auto index = node_index(site);
  const auto owner = match.view_for(net);
  const auto peer = match.view_for(cloud);
  REQUIRE(owner.botnet->payloads[index]);
  REQUIRE(peer.botnet->payloads[index]);
  CHECK(owner.botnet->payloads[index]->payload == BotnetPayload::phishing);
  CHECK_FALSE(peer.botnet->payloads[index]->payload);
  CHECK(owner.botnet->supply == 7);
  CHECK_FALSE(peer.botnet->payload_supply);
  std::vector<Card> payments;
  std::ranges::copy_if(peer.hand, std::back_inserter(payments), matches_probe);
  REQUIRE(payments.size() >= 2);
  play(match, cloud, ProbeBotnet{site, BotnetPayload::lockout, payments[0].id});
  const auto disclosed = [](const LogEntry &entry) {
    return entry.kind == EventKind::botnet_card_shown && entry.card;
  };
  CHECK(std::ranges::count_if(match.log_for(net), disclosed) == 1);
  CHECK(std::ranges::count_if(match.log_for(cloud), disclosed) == 1);
  const auto check_probe = [&](BotnetPayload guess, bool correct) {
    const auto public_entry = match.log_for(virus).back();
    CHECK(public_entry.kind == EventKind::botnet_probe);
    CHECK(public_entry.actor == cloud);
    CHECK(public_entry.battle_node == site);
    CHECK(public_entry.payload_guess == guess);
    CHECK(public_entry.amount == correct);
    CHECK_FALSE(public_entry.card);
    CHECK(match.log_for(net).back() == public_entry);
    CHECK(match.log_for(cloud).back() == public_entry);
    CHECK(std::ranges::count_if(match.log_for(virus), disclosed) == 0);
  };
  check_probe(BotnetPayload::lockout, false);
  CHECK(match.view_for(cloud).hand.size() == peer.hand.size() - 1);
  CHECK(match.view_for(net).hand.size() == owner.hand.size() + 1);
  play(match, cloud,
       ProbeBotnet{site, BotnetPayload::phishing, payments[1].id});
  const auto success = match.view_for(cloud);
  CHECK(success.board == peer.board);
  CHECK(success.hand.size() == peer.hand.size() - 1);
  CHECK(success.scores[seat_index(cloud)] == 1);
  CHECK_FALSE(success.botnet->payloads[index]);
  CHECK(success.botnet->supply == 8);
  check_probe(BotnetPayload::phishing, true);
  const auto observer = match.view_for(virus);
  CHECK_FALSE(observer.botnet->payloads[index]);
  CHECK(observer.scores[seat_index(cloud)] == 1);
  replay_equal(match);
}

TEST_CASE(
    "Botnet flips apply DDoS, Lockout, and Blackmail on their first reveal") {
  const auto type = GENERATE(BotnetPayload::ddos, BotnetPayload::lockout,
                             BotnetPayload::blackmail);
  auto match = setup();
  plant(match, type, true);
  end(match, cloud, 6);
  end(match, virus, 4);
  end(match, net);
  const auto before = match.view_for(net);
  const auto index = node_index(site);
  REQUIRE(before.botnet->init == BotnetInitStep::flip);
  const Command flip = BotnetAction{FlipBotnetPayload{site}};
  play(match, net, flip);
  const auto after = match.view_for(net);
  CHECK(after.scores[seat_index(net)] == before.scores[seat_index(net)] + 1);
  if (type == BotnetPayload::ddos) {
    CHECK_FALSE(after.botnet->payloads[index]);
    CHECK(after.board[index].processes == ProcessCounts{1, 0, 0, 0});
    CHECK(after.board[node_index(NodeId::b1)] ==
          before.board[node_index(NodeId::b1)]);
  } else if (type == BotnetPayload::lockout) {
    CHECK(after.botnet->payloads[index]->face_up);
    end(match, net, 5);
    end(match, cloud);
    CHECK(match.submit(cloud, match.revision(),
                       MoveProcesses{site, NodeId::b3, 1}) ==
          CommandStatus::locked_out);
  } else {
    CHECK(after.botnet->payloads[index]->face_up);
    CHECK(after.hand.size() == before.hand.size() + 1);
    CHECK(after.hand_sizes[seat_index(cloud)] ==
          before.hand_sizes[seat_index(cloud)] - 1);
    REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
    play(match, net, flip);
    CHECK(match.view_for(net).hand == after.hand);
    end(match, net, 4);
    CHECK(match.view_for(net).hand.size() == after.hand.size() + 2);
  }
  replay_equal(match);
}

TEST_CASE(
    "Battle removal of Phishing recruits and Backdoor hits while defenseless") {
  auto match = setup();
  plant(match, BotnetPayload::phishing, false);
  end(match, cloud);
  const auto before = match.view_for(cloud);
  play(match, cloud, StartTargetedBattle{site, net});
  play(match, net, BattleResponse{});
  const auto after = match.view_for(cloud);
  CHECK_FALSE(after.botnet->payloads[node_index(site)]);
  CHECK(after.board[node_index(site)].processes[seat_index(cloud)] ==
        before.board[node_index(site)].processes[seat_index(cloud)] - 1);
  for (const auto &node : before.map.nodes)
    if (before.map.link_is_open(site, node.id))
      CHECK(after.board[node_index(node.id)].processes[seat_index(net)] ==
            before.board[node_index(node.id)].processes[seat_index(net)] + 1);
  replay_equal(match);
}

TEST_CASE("Botnet Advanced setup keeps its homeland Payload type private") {
  MatchSession match{
      42,
      {.mode = MatchMode::standard,
       .advanced = true,
       .draft = AdvancedSeats{
           3, {Faction::aws, Faction::ibm, Faction::botnet, Faction::virus}}}};
  const auto initial = match.view_for(net);
  REQUIRE(initial.draft);
  if (initial.draft->pool.back().locked &&
      initial.draft->pool.back().faction == Faction::botnet) {
    const auto seat = initial.draft->seat;
    const auto pick = initial.draft->pool.front().faction;
    play(match, seat, DraftFaction{pick});
    if (pick == Faction::aws)
      play(match, seat, SetupCommand{AwsSetup{NodeId::a1}});
    else
      play(match, seat,
           SetupCommand{IbmSetup{NodeId::a1, IbmOperator::compiler}});
  }
  const auto owner = match.view_for(net).draft->seat;
  const auto other = initial.turn_order.next(owner);
  play(match, owner, DraftFaction{Faction::botnet});
  play(match, owner,
       SetupCommand{BotnetSetup{
           {NodeId::b3, NodeId::a2, site}, site, BotnetPayload::blackmail}});
  CHECK(match.view_for(owner).botnet->payloads[node_index(site)]->payload ==
        BotnetPayload::blackmail);
  CHECK_FALSE(
      match.view_for(other).botnet->payloads[node_index(site)]->payload);
  const auto events = match.log_for(other);
  const auto event = std::ranges::find_if(events, [](const LogEntry &entry) {
    return entry.setup && std::holds_alternative<BotnetSetup>(*entry.setup);
  });
  REQUIRE(event != events.end());
  CHECK_FALSE(std::get<BotnetSetup>(*event->setup).payload);
  replay_equal(match);
}

TEST_CASE(
    "Botnet plant costs rise during the turn and Overtime replaces drawing") {
  auto match = setup();
  end(match, net, 3);
  play(match, net,
       BotnetAction{PlantBotnetPayload{site, BotnetPayload::lockout}});
  const Command second =
      BotnetAction{PlantBotnetPayload{NodeId::a2, BotnetPayload::blackmail}};
  CHECK(match.submit(net, match.revision(), second) ==
        CommandStatus::invalid_botnet_action);
  play(match, net, MoveProcesses{NodeId::b3, NodeId::a2, 1});
  play(match, net, second);
  end(match, net);
  const auto before = match.view_for(net);
  CHECK(before.botnet->supply == 6);
  play(match, net, BotnetAction{BotnetOvertime{}});
  const Command swap = BotnetAction{SwapBotnetPayloads{NodeId::a2, site}};
  play(match, net, swap);
  CHECK(match.submit(net, match.revision(), swap) ==
        CommandStatus::action_limit);
  end(match, net, 2);
  const auto after = match.view_for(net);
  CHECK(after.hand == before.hand);
  CHECK(after.botnet->payloads[node_index(site)]->payload ==
        BotnetPayload::blackmail);
  CHECK(after.botnet->payloads[node_index(NodeId::a2)]->payload ==
        BotnetPayload::lockout);
  replay_equal(match);
}
