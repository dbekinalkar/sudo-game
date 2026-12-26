#include "match/match.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <sstream>

using namespace sudo_game;

namespace {

MatchSession positioned_map(MapKind kind, std::size_t count,
                            OutageLayout outage = {}) {
  const FactionRoster factions{Faction::microsoft, Faction::ibm, Faction::gnu,
                               count == 4 ? std::optional{Faction::virus}
                                          : std::nullopt};
  const MatchConfiguration configuration{
      .mode = MatchMode::standard,
      .map = kind,
      .outage = outage,
      .factions = factions,
  };
  std::uint32_t seed = 1;
  MatchSession session(seed, configuration);
  while (session.view_for(Seat::one).active != Seat::one) {
    REQUIRE(seed < 100);
    session = MatchSession(++seed, configuration);
  }
  const auto table = session.view_for(Seat::one);
  const auto home = table.map.nodes.front().id;
  std::vector<NodeId> slots;
  for (const auto &node : table.map.nodes) {
    if (node.id == home || table.map.link_is_open(home, node.id)) {
      for (std::size_t index = 0; index < node.expansion_slots; ++index) {
        if (std::holds_alternative<std::monostate>(
                table.board[node_index(node.id)].slots[index]))
          slots.push_back(node.id);
      }
    }
  }
  REQUIRE(slots.size() >= 3);
  REQUIRE(session.submit(Seat::one, session.revision(),
                         SetupCommand{MicrosoftSetup{
                             home, {slots[0], slots[1], slots[2]}}}) ==
          CommandStatus::accepted);
  for (const auto seat : table.turn_order.participating().subspan(1)) {
    const auto place = [&](SetupCommand command) {
      return session.submit(seat, session.revision(), command) ==
             CommandStatus::accepted;
    };
    if (seat == Seat::three) {
      REQUIRE(place(GnuSetup{}));
    } else {
      REQUIRE(std::ranges::any_of(table.map.nodes, [&](const auto &node) {
        if (seat == Seat::two)
          return place(IbmSetup{node.id, IbmOperator::compiler});
        return place(VirusSetup{node.id, VirusSuit::compute});
      }));
    }
  }
  return session;
}

void check_replay(const MatchSession &session) {
  std::stringstream stream;
  REQUIRE(write_match_record(stream, session.record()));
  const auto record = read_match_record(stream);
  REQUIRE(record);
  const auto reloaded = MatchSession::replay(*record);
  REQUIRE(reloaded);
  const auto order = session.view_for(Seat::one).turn_order;
  for (const auto seat : order.participating()) {
    CHECK(reloaded->view_for(seat) == session.view_for(seat));
    CHECK(reloaded->log_for(seat) == session.log_for(seat));
  }
}

void submit(MatchSession &session, Command command) {
  REQUIRE(session.submit(Seat::one, session.revision(), command) ==
          CommandStatus::accepted);
}

}  // namespace

TEST_CASE("Backbone and Switchboard topology survives multiplayer setup") {
  const auto count = GENERATE(3U, 4U);
  const auto kind = GENERATE(MapKind::backbone, MapKind::switchboard);
  auto session = positioned_map(kind, count);
  const auto view = session.view_for(Seat::one);
  const auto &map = view.map;
  const auto n = [&](std::string_view name) {
    return map.find_node(name).value();
  };
  for (const auto suit : {"Compute", "Storage", "Network"})
    CHECK(std::ranges::count(map.nodes, suit, &CampusNode::suit) == 4);
  auto seed = session.record().seed;
  std::mt19937 random(seed);
  BoardMap repeated(kind, random);
  CHECK(repeated.nodes == map.nodes);
  if (kind == MapKind::backbone) {
    CHECK(map.backbones().size() == 3);
    CHECK(map.adjacent(RegionId::f1, RegionId::f2));
    CHECK(map.adjacent(RegionId::f4, RegionId::f8));
    CHECK_FALSE(map.adjacent(RegionId::f1, n("12")));
    CHECK_FALSE(map.link_is_open(n("10"), n("11")));
  } else {
    CHECK(map.backbones().size() == 6);
    CHECK(map.adjacent(RegionId::f9, RegionId::f1));
    CHECK(map.adjacent(RegionId::f1, RegionId::f2));
    CHECK_FALSE(map.adjacent(RegionId::f9, RegionId::f2));
    CHECK(map.shuttle == n("1"));
    CHECK(map.shuttle_can_reach(n("11")));
    CHECK_FALSE(map.shuttle_can_reach(n("7")));
    CHECK_FALSE(map.link_is_open(n("1"), n("11")));
    REQUIRE(view.rulers[node_index(n("1"))] == Seat::one);
    submit(session, EndTurn{});
    const auto before = session.view_for(Seat::one);
    submit(session, MoveProcesses{n("1"), n("11"), 1, true});
    CHECK(session.view_for(Seat::one).hand.size() == before.hand.size() + 1);
    CHECK(session.board_map().shuttle == n("11"));
    for (const auto seat : before.turn_order.participating())
      CHECK(session.log_for(seat).back().card.has_value() ==
            (seat == Seat::one));
    CHECK(session.submit(Seat::one, session.revision(),
                         MoveProcesses{n("11"), n("10"), 1, true}) ==
          CommandStatus::move_requires_link);
  }
  check_replay(session);
}

TEST_CASE("Firewall and Partition links remain independent with more seats") {
  const auto count = GENERATE(3U, 4U);
  const auto kind = GENERATE(MapKind::firewall, MapKind::partition);
  auto session = positioned_map(kind, count);
  const auto view = session.view_for(Seat::one);
  const auto &map = view.map;
  const auto n = [&](std::string_view name) {
    return map.find_node(name).value();
  };
  submit(session, EndTurn{});
  if (kind == MapKind::firewall) {
    CHECK(map.adjacent(RegionId::f1, RegionId::f6));
    CHECK_FALSE(map.link_is_open(n("8"), n("9")));
    CHECK(map.relay == n("10"));
    REQUIRE(view.rulers[node_index(n("10"))] == Seat::one);
    const auto hand = session.view_for(Seat::one).hand;
    REQUIRE(hand.size() >= 2);
    const auto points = session.view_for(Seat::one).scores[0];
    submit(session, OpenLink{n("8"), n("9"), hand[0].id});
    CHECK(session.view_for(Seat::one).hand.size() == hand.size() - 1);
    CHECK(session.view_for(Seat::one).scores[0] == points + 1);
    CHECK(session.board_map().link_is_open(n("8"), n("9")));
    CHECK(session.board_map().adjacent(RegionId::f1, RegionId::f6));
    CHECK(session.submit(Seat::one, session.revision(),
                         OpenLink{n("6"), n("11"), hand[1].id}) ==
          CommandStatus::invalid_open_link);
    submit(session, MoveProcesses{n("8"), n("9"), 1});
    submit(session, EndTurn{});
    submit(session, EndTurn{});
    CHECK(session.view_for(Seat::one).scores[0] == points + 2);
  } else {
    CHECK(map.adjacent(RegionId::f2, RegionId::f8));
    CHECK(map.adjacent(RegionId::f4, RegionId::f7));
    CHECK_FALSE(map.adjacent(RegionId::f2, RegionId::f4));
    CHECK_FALSE(map.adjacent(RegionId::f6, n("7")));
    CHECK_FALSE(map.find_node("X"));
    CHECK_FALSE(map.link_is_open(n("6"), n("11")));
    CHECK(map.link_is_open(n("11"), n("12")));
    submit(session, MoveProcesses{n("6"), n("10"), 1});
    submit(session, MoveProcesses{n("7"), n("9"), 1});
  }
  check_replay(session);
}

TEST_CASE("Each short Outage layout supports three and four seats") {
  const auto count = GENERATE(3U, 4U);
  const OutageLayout layout{GENERATE(10, 11), GENERATE(6, 8), GENERATE(12, 13)};
  auto session = positioned_map(MapKind::outage, count, layout);
  const auto view = session.view_for(Seat::one);
  const auto &map = view.map;
  const auto n = [&](int number) {
    return map.find_node(std::to_string(number)).value();
  };
  for (const auto covered :
       {layout.brown, layout.dark_green, layout.light_green})
    CHECK_FALSE(map.find_node(std::to_string(covered)));
  CHECK(map.nodes.size() == 12);
  for (const auto suit : {"Compute", "Storage", "Network"})
    CHECK(std::ranges::count(map.nodes, suit, &CampusNode::suit) == 4);
  CHECK(map.link_is_open(n(1), n(layout.brown == 10 ? 4 : 14)));
  CHECK_FALSE(map.link_is_open(n(1), n(layout.brown == 10 ? 14 : 15)));
  CHECK(map.link_is_open(n(layout.dark_green == 6 ? 2 : 3),
                         n(layout.dark_green == 6 ? 5 : 9)));
  const auto triangle =
      layout.light_green == 12 ? std::array{2, 13, 15} : std::array{3, 12, 14};
  CHECK(map.link_is_open(n(triangle[0]), n(triangle[1])));
  CHECK(map.link_is_open(n(triangle[1]), n(triangle[2])));
  CHECK(map.link_is_open(n(triangle[0]), n(triangle[2])));
  CHECK(map.adjacent(RegionId::f1, RegionId::f2));
  CHECK(map.adjacent(RegionId::f2, RegionId::f7));
  CHECK(map.adjacent(RegionId::f3, RegionId::f4));
  CHECK_FALSE(map.adjacent(RegionId::f1, RegionId::f4));
  CHECK(std::ranges::count(map.nodes, true, &CampusNode::abandoned_host) == 4);
  for (const auto host : {14, 15, layout.dark_green == 6 ? 8 : 6,
                          layout.light_green == 12 ? 13 : 12}) {
    CHECK(map.node(n(host)).abandoned_host);
    CHECK(std::holds_alternative<AbandonedHost>(
        view.board[node_index(n(host))].slots.front()));
  }
  submit(session, EndTurn{});
  submit(session, MoveProcesses{n(1), n(layout.brown == 10 ? 4 : 14), 1});
  check_replay(session);
}

TEST_CASE("A printed Relay or Shuttle can enter a multiplayer landmark draw") {
  const auto count = GENERATE(3U, 4U);
  const auto map = GENERATE(MapKind::firewall, MapKind::switchboard);
  const auto relocated =
      map == MapKind::firewall ? LandmarkKind::relay : LandmarkKind::shuttle;
  const FactionRoster factions{Faction::microsoft, Faction::ibm, Faction::gnu,
                               count == 4 ? std::optional{Faction::virus}
                                          : std::nullopt};
  MatchConfiguration configuration{
      .mode = MatchMode::standard,
      .map = map,
      .advanced = true,
      .landmarks = 1,
      .factions = factions,
      .relocate_preplaced_landmark = true,
  };
  std::uint32_t seed = 1;
  MatchSession session(seed, configuration);
  while (session.view_for(Seat::one).landmark_setup->second != relocated) {
    REQUIRE(seed < 100);
    session = MatchSession(++seed, configuration);
  }
  const auto view = session.view_for(Seat::one);
  const auto placer = view.turn_order.previous(view.active);
  const auto &board = view.map;
  REQUIRE(view.landmark_setup->first == placer);
  REQUIRE(board.landmark(relocated));
  const auto original = *board.landmark(relocated);
  const auto new_site =
      board.find_node(map == MapKind::firewall ? "9" : "11").value();
  configuration.relocate_preplaced_landmark = false;
  const MatchSession defaults(seed, configuration);
  CHECK(defaults.view_for(Seat::one).landmark_setup->second != relocated);
  CHECK(session.submit(view.active, session.revision(),
                       PlaceLandmark{new_site}) == CommandStatus::wrong_turn);
  CHECK(session.submit(placer, session.revision(), PlaceLandmark{original}) ==
        CommandStatus::invalid_landmark);
  REQUIRE(session.submit(placer, session.revision(), PlaceLandmark{new_site}) ==
          CommandStatus::accepted);
  CHECK(session.board_map().landmark(relocated) == new_site);
  for (const auto seat : view.turn_order.participating()) {
    CHECK(session.view_for(seat).hand.size() == 5);
    CHECK(session.view_for(seat).map.landmark(relocated) == new_site);
  }
  check_replay(session);
}

TEST_CASE("A Network Hub battle chooses one opponent at three and four seats") {
  const auto count = GENERATE(3U, 4U);
  const FactionRoster factions{Faction::ibm, Faction::microsoft, Faction::virus,
                               count == 4 ? std::optional{Faction::gnu}
                                          : std::nullopt};
  const MatchConfiguration configuration{
      .mode = MatchMode::standard,
      .advanced = true,
      .landmarks = 1,
      .factions = factions,
  };
  std::optional<MatchSession> selected;
  CardId payment{};
  for (std::uint32_t seed = 1; seed < 500 && !selected; ++seed) {
    MatchSession candidate(seed, configuration);
    const auto view = candidate.view_for(Seat::one);
    if (view.active != Seat::one ||
        view.turn_order.next(Seat::one) != Seat::two ||
        view.landmark_setup->second != LandmarkKind::network_hub)
      continue;
    REQUIRE(candidate.submit(view.landmark_setup->first, candidate.revision(),
                             PlaceLandmark{NodeId::d2}) ==
            CommandStatus::accepted);
    const auto hand = candidate.view_for(Seat::one).hand;
    const auto card = std::ranges::find_if(hand, [](const auto &card) {
      return card.face.suit == "Network" || card.face.suit == "Root";
    });
    if (card != hand.end()) {
      payment = card->id;
      selected.emplace(std::move(candidate));
    }
  }
  REQUIRE(selected);
  auto &session = *selected;
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(session.submit(seat, session.revision(), command) ==
            CommandStatus::accepted);
  };
  const auto order = session.view_for(Seat::one).turn_order;
  for (const auto seat : order.participating()) {
    if (seat == Seat::one)
      play(seat, SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}});
    else if (seat == Seat::two)
      play(seat, SetupCommand{MicrosoftSetup{
                     NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
    else if (seat == Seat::three)
      play(seat, SetupCommand{VirusSetup{NodeId::d1, VirusSuit::compute}});
    else
      play(seat, SetupCommand{GnuSetup{}});
  }
  for (const auto seat : order.participating()) {
    auto hand = session.view_for(seat).hand;
    if (seat == Seat::one)
      std::ranges::iter_swap(hand.begin(),
                             std::ranges::find(hand, payment, &Card::id));
    play(seat, KeepStartingHand{{hand[0].id, hand[1].id, hand[2].id}});
  }
  CHECK(session.board_map().matches(NodeId::d2, "Compute"));
  CHECK(session.board_map().matches(NodeId::d2, "Network"));
  const auto hand = session.view_for(Seat::one).hand;
  const auto job_card = std::ranges::find_if(
      hand, [&](const Card &card) { return card.id != payment; });
  REQUIRE(job_card != hand.end());
  submit(session, SubmitIbmJob{job_card->id, JobColumn::recruit});
  submit(session, EndTurn{});
  submit(session, EndTurn{});
  const auto before = session.view_for(Seat::one);
  const auto command = UseLandmark{LandmarkKind::network_hub, {payment}, {}};
  CHECK(session.submit(Seat::one, session.revision(), command) !=
        CommandStatus::accepted);
  CHECK(session.view_for(Seat::one) == before);
  submit(session, TargetedAction{Seat::three, command});
  for (const auto seat : order.participating()) {
    const auto view = session.view_for(seat);
    REQUIRE(view.battle);
    CHECK(view.battle->responder() == Seat::three);
  }
  CHECK(session.submit(Seat::two, session.revision(), BattleResponse{}) ==
        CommandStatus::battle_response_required);
  check_replay(session);
}

TEST_CASE("Compute and Storage Hubs work across multiplayer openings") {
  const auto count = GENERATE(3U, 4U);
  const auto kind =
      GENERATE(LandmarkKind::compute_hub, LandmarkKind::storage_hub);
  CAPTURE(count, static_cast<unsigned>(kind));
  const FactionRoster factions{Faction::microsoft, Faction::virus, Faction::gnu,
                               count == 4 ? std::optional{Faction::ibm}
                                          : std::nullopt};
  const MatchConfiguration configuration{
      .mode = MatchMode::standard,
      .advanced = true,
      .landmarks = 1,
      .factions = factions,
  };
  std::optional<MatchSession> match;
  for (std::uint32_t seed = 1; seed < 5000 && !match; ++seed) {
    MatchSession candidate(seed, configuration);
    const auto view = candidate.view_for(Seat::one);
    if (view.active != Seat::one ||
        view.turn_order.next(Seat::one) != Seat::two ||
        view.landmark_setup->second != kind)
      continue;
    const auto play = [&](Seat seat, Command command) {
      REQUIRE(candidate.submit(seat, candidate.revision(), command) ==
              CommandStatus::accepted);
    };
    play(view.landmark_setup->first, PlaceLandmark{NodeId::b4});
    for (const auto seat : view.turn_order.participating()) {
      switch (seat) {
      case Seat::one:
        play(seat, SetupCommand{MicrosoftSetup{
                       NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
        break;
      case Seat::two:
        play(seat, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::network}});
        break;
      case Seat::three:
        play(seat, SetupCommand{GnuSetup{}});
        break;
      case Seat::four:
        play(seat, SetupCommand{IbmSetup{NodeId::a3, IbmOperator::compiler}});
        break;
      }
    }
    for (const auto seat : view.turn_order.participating()) {
      const auto hand = candidate.view_for(seat).hand;
      play(seat, KeepStartingHand{{hand[0].id, hand[1].id, hand[2].id}});
    }
    play(Seat::one, EndTurn{});
    if (kind == LandmarkKind::compute_hub) {
      CHECK_FALSE(candidate.board_map().link_is_open(NodeId::b4, NodeId::a1));
      CHECK(candidate.board_map().movement_link(NodeId::b4, NodeId::a1));
      play(Seat::one, MoveProcesses{NodeId::b4, NodeId::a1, 1});
    } else {
      CHECK(candidate.board_map().matches(NodeId::b4, "Storage"));
      CHECK(candidate.board_map().matches(NodeId::b4, "Compute"));
      play(Seat::one, StartTargetedBattle{NodeId::c1, Seat::two});
      play(Seat::two, BattleResponse{});
      const auto pending = candidate.view_for(Seat::one).storage_hub;
      if (!pending || pending->responder)
        continue;
      for (const auto seat : view.turn_order.participating())
        CHECK(candidate.view_for(seat).storage_hub == pending);
      CHECK(candidate.submit(Seat::one, candidate.revision(),
                             OrderStorageHub{Seat::three}) ==
            CommandStatus::storage_hub_required);
      play(Seat::one, OrderStorageHub{Seat::two});
      play(Seat::two, ChooseStorageHub{true});
      play(Seat::one, ChooseStorageHub{false});
      CHECK_FALSE(candidate.view_for(Seat::one).storage_hub);
      CHECK(candidate.view_for(Seat::one)
                .board[node_index(NodeId::b4)]
                .processes[1] == 1);
      CHECK((candidate.view_for(Seat::one).restore ==
             RestorePrompt{NodeId::c1, 1}));
    }
    match.emplace(std::move(candidate));
  }
  REQUIRE(match);
  check_replay(*match);
}

TEST_CASE("Landmark payments, draws and points belong to the acting seat") {
  const auto count = GENERATE(3U, 4U);
  const auto kind =
      GENERATE(LandmarkKind::black_market, LandmarkKind::peering_hub,
               LandmarkKind::build_cluster, LandmarkKind::backup_server);
  const FactionRoster factions{Faction::microsoft, Faction::ibm, Faction::gnu,
                               count == 4 ? std::optional{Faction::worm}
                                          : std::nullopt};
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .advanced = true,
      .landmarks = 1,
      .factions = factions,
  };
  std::optional<MatchSession> match;
  std::vector<CardId> payments;
  const auto required = kind == LandmarkKind::backup_server  ? 3U
                        : kind == LandmarkKind::black_market ? 2U
                                                             : 1U;
  for (std::uint32_t seed = 1; seed < 5000 && !match; ++seed) {
    MatchSession candidate(seed, config);
    const auto view = candidate.view_for(Seat::one);
    if (view.active != Seat::one || view.landmark_setup->second != kind)
      continue;
    REQUIRE(candidate.submit(view.landmark_setup->first, candidate.revision(),
                             PlaceLandmark{NodeId::a2}) ==
            CommandStatus::accepted);
    payments.clear();
    const auto suit = kind == LandmarkKind::peering_hub ? "Compute" : "Storage";
    const auto hand = candidate.view_for(Seat::one).hand;
    for (const auto &card : hand) {
      if (kind == LandmarkKind::build_cluster) {
        if (card.recipe && card.recipe->cost == 1 &&
            card.recipe->cost_suit == "Storage")
          payments.push_back(card.id);
      } else if (card.face.suit == suit || card.face.suit == "Root") {
        payments.push_back(card.id);
      }
    }
    if (payments.size() < required)
      continue;
    payments.resize(required);
    const auto play = [&](Seat seat, Command command) {
      REQUIRE(candidate.submit(seat, candidate.revision(), command) ==
              CommandStatus::accepted);
    };
    for (const auto seat : view.turn_order.participating()) {
      switch (seat) {
      case Seat::one:
        if (kind == LandmarkKind::build_cluster)
          play(seat, SetupCommand{MicrosoftSetup{
                         NodeId::a1, {NodeId::a1, NodeId::a2, NodeId::b1}}});
        else
          play(seat, SetupCommand{MicrosoftSetup{
                         NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
        break;
      case Seat::two:
        play(seat, SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}});
        break;
      case Seat::three:
        play(seat, SetupCommand{GnuSetup{}});
        break;
      case Seat::four:
        play(seat, SetupCommand{WormSetup{WormProfile::thief, RegionId::f1}});
        break;
      }
    }
    for (const auto seat : view.turn_order.participating()) {
      auto keep = seat == Seat::one ? payments : std::vector<CardId>{};
      for (const auto &card : candidate.view_for(seat).hand) {
        if (keep.size() == 3)
          break;
        if (std::ranges::find(keep, card.id) == keep.end())
          keep.push_back(card.id);
      }
      play(seat, KeepStartingHand{{keep[0], keep[1], keep[2]}});
    }
    submit(candidate, EndTurn{});
    match.emplace(std::move(candidate));
  }
  REQUIRE(match);
  auto &session = *match;
  const auto before = session.view_for(Seat::one);
  if (kind == LandmarkKind::black_market) {
    submit(session, UseLandmark{kind, payments, {}});
    CHECK(session.view_for(Seat::one).hand.size() == before.hand.size());
    for (const auto seat : before.turn_order.participating())
      CHECK(session.log_for(seat).back().card.has_value() ==
            (seat == Seat::one));
  } else if (kind == LandmarkKind::peering_hub) {
    submit(session, UseLandmark{kind, payments, NodeId::a1});
    CHECK(session.view_for(Seat::one)
              .board[node_index(NodeId::a1)]
              .processes[0] ==
          before.board[node_index(NodeId::a1)].processes[0] + 1);
  } else if (kind == LandmarkKind::build_cluster) {
    submit(session, CompileModule{payments[0], {NodeId::a2}});
    CHECK(session.view_for(Seat::one).scores[0] ==
          before.scores[0] + card_by_id(payments[0]).recipe->points + 1);
  } else {
    for (const auto card : payments)
      submit(session, IssueLicense{card, NodeId::a2});
    CHECK(session.view_for(Seat::one).hand.empty());
    submit(session, EndTurn{});
    CHECK(session.view_for(Seat::one).hand.size() == 1);
    submit(session, EndTurn{});
    CHECK(session.view_for(Seat::one).hand.size() == 2);
  }
  check_replay(session);
}

TEST_CASE("SUDO-MATCH-5 remains readable after landmark relocation support") {
  const AdvancedSeats eligible{
      3, {Faction::microsoft, Faction::ibm, Faction::gnu, Faction::worm}};
  const MatchSession session(42, MatchConfiguration{.mode = MatchMode::standard,
                                                    .advanced = true,
                                                    .draft = eligible});
  auto record = session.record();
  record.version = 50;
  std::stringstream stream;
  REQUIRE(write_match_record(stream, record));
  REQUIRE(stream.str().starts_with("SUDO-MATCH-5\n"));
  const auto previous = read_match_record(stream);
  REQUIRE(previous);
  CHECK_FALSE(previous->relocate_preplaced_landmark);
  const auto replayed = MatchSession::replay(*previous);
  REQUIRE(replayed);
  CHECK(replayed->view_for(Seat::one) == session.view_for(Seat::one));
}
