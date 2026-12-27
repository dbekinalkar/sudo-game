#include "factions/advanced_setup.hpp"
#include "match/scoring.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <sstream>

using namespace sudo_game;

namespace {

constexpr std::array all_factions{Faction::microsoft, Faction::ibm,
                                  Faction::gnu, Faction::worm, Faction::virus};

}  // namespace

TEST_CASE("The seeded four-player draft has an extra card and a Worm profile") {
  const SeatOrder order{{Seat::three, Seat::four, Seat::one, Seat::two}, 4};
  std::mt19937 random(73);
  auto repeated_random = random;
  const auto draft = AdvancedDraft::deal(order, all_factions, random);
  const auto repeated =
      AdvancedDraft::deal(order, all_factions, repeated_random);
  REQUIRE(draft);
  REQUIRE(repeated);
  REQUIRE(draft->pool().size() == 5);
  CHECK(std::ranges::equal(draft->pool(), repeated->pool()));
  CHECK((draft->pool().front().faction == Faction::microsoft ||
         draft->pool().front().faction == Faction::ibm));
  for (const auto &card : draft->pool())
    CHECK(card.worm_profile.has_value() == (card.faction == Faction::worm));
  CHECK(draft->next_seat() == Seat::two);
}

TEST_CASE("The three-player draft requires placement before the next pick") {
  const SeatOrder order{{Seat::three, Seat::one, Seat::two, Seat::four}, 3};
  constexpr std::array eligible{Faction::ibm, Faction::gnu, Faction::worm,
                                Faction::virus};
  std::mt19937 random(31);
  auto draft = AdvancedDraft::deal(order, eligible, random);
  REQUIRE(draft);
  const auto locked = draft->pool().back().faction;
  CHECK(draft->pool().back().locked);
  CHECK_FALSE(draft->pick(Seat::two, locked));
  CHECK_FALSE(draft->pick(Seat::one, Faction::ibm));
  REQUIRE(draft->pick(Seat::two, Faction::ibm));
  CHECK(draft->next_seat() == Seat::two);
  CHECK(draft->pending_placement()->faction == Faction::ibm);
  CHECK_FALSE(draft->pick(Seat::one, locked));
  CHECK_FALSE(draft->finish_placement(Seat::one));
  REQUIRE(draft->finish_placement(Seat::two));
  REQUIRE(draft->pick(Seat::one, locked));
  REQUIRE(draft->finish_placement(Seat::one));
  REQUIRE(draft->pick(Seat::three, draft->pool().front().faction));
  REQUIRE(draft->finish_placement(Seat::three));
  CHECK(draft->assignments()[0] == locked);
  CHECK(draft->pool().size() == 1);
  CHECK_FALSE(draft->next_seat());
}

TEST_CASE("Invalid draft pools leave the random stream untouched") {
  const SeatOrder three{{Seat::one, Seat::two, Seat::three, Seat::four}, 3};
  constexpr std::array no_militants{Faction::gnu, Faction::worm,
                                    Faction::virus};
  constexpr std::array duplicates{Faction::microsoft, Faction::microsoft,
                                  Faction::gnu, Faction::worm};
  const SeatOrder duplicate_seats{
      {Seat::one, Seat::one, Seat::three, Seat::four}, 3};
  std::mt19937 random(17);
  const auto original = random;
  CHECK_FALSE(AdvancedDraft::deal(SeatOrder{}, all_factions, random));
  CHECK_FALSE(AdvancedDraft::deal(three, no_militants, random));
  CHECK_FALSE(AdvancedDraft::deal(three, duplicates, random));
  CHECK_FALSE(AdvancedDraft::deal(duplicate_seats, all_factions, random));
  CHECK(random == original);
}

TEST_CASE("Advanced homelands fall back to the best available distance") {
  const BoardMap map;
  constexpr std::array homes{NodeId::a1};
  constexpr std::array candidates{NodeId::a1, NodeId::a2, NodeId::a3,
                                  NodeId::d3};
  CHECK(preferred_homelands(map, candidates, homes, 2) ==
        std::vector{NodeId::d3});
  CHECK(preferred_homelands(map, std::span{candidates}.first(3), homes, 2) ==
        std::vector{NodeId::a3});
  CHECK(preferred_homelands(map, std::span{candidates}.first(2), homes, 2) ==
        std::vector{NodeId::a2});
  CHECK(preferred_homelands(map, homes, homes, 0).empty());
}

TEST_CASE(
    "Advanced Microsoft places HQ away from enemies within its chosen group") {
  const BoardMap map;
  constexpr auto player = Seat::one;
  const auto state = [player] {
    StandardSetup setup;
    setup.waiting = player;
    setup.factions = {Faction::microsoft, Faction::ibm};
    setup.homelands = {NodeId::a1};
    return setup;
  };
  auto setup = state();
  auto board = starting_board(map, true, false);
  const std::array group{NodeId::a2, NodeId::b3, NodeId::c2};
  CHECK_FALSE(setup.apply_advanced(player, MicrosoftSetup{NodeId::a2, group},
                                   board, map, SeatOrder{}));
  REQUIRE(setup.apply_advanced(player, MicrosoftSetup{NodeId::c2, group}, board,
                               map, SeatOrder{}));
  CHECK(setup.microsoft->headquarters == NodeId::c2);
  for (const auto site : group)
    CHECK(board[node_index(site)].processes[seat_index(player)] == 2);
}

TEST_CASE("Multiplayer decks append one Monopoly of each suit") {
  for (const auto kind :
       {DeckKind::base, DeckKind::extensions, DeckKind::automation}) {
    const auto two = deck_for_players(kind, 2);
    const auto three = deck_for_players(kind, 3);
    const auto four = deck_for_players(kind, 4);
    REQUIRE(two.size() == 50);
    REQUIRE(three.size() == 54);
    CHECK(std::ranges::equal(three.first(50), two));
    CHECK(std::ranges::equal(three, four));
    const auto monopolies = three.last(4);
    CHECK(monopolies[0].face.suit == "Root");
    CHECK(monopolies[1].face.suit == "Compute");
    CHECK(monopolies[2].face.suit == "Storage");
    CHECK(monopolies[3].face.suit == "Network");
    for (const auto &card : monopolies) {
      REQUIRE(card.monopoly);
      CHECK(card == card_by_id(card.id));
    }
  }
}

TEST_CASE(
    "Configured Standard rosters deal private hands and replay placement") {
  const auto count = GENERATE(3U, 4U);
  const FactionRoster factions{Faction::gnu, Faction::microsoft, Faction::ibm,
                               count == 4 ? std::optional{Faction::virus}
                                          : std::nullopt};
  MatchSession match(53, MatchConfiguration{.mode = MatchMode::standard,
                                            .factions = factions});
  const auto initial = match.view_for(Seat::one);
  REQUIRE(initial.turn_order.count == count);
  CHECK(initial.turn_order.participating().front() == initial.active);
  CHECK(initial.deck_size == 54 - 3 * count);

  constexpr std::array placements{
      MicrosoftSetup{NodeId::a1, {NodeId::a1, NodeId::a2, NodeId::b1}},
      MicrosoftSetup{NodeId::a3, {NodeId::a3, NodeId::a2, NodeId::b4}},
      MicrosoftSetup{NodeId::d1, {NodeId::d1, NodeId::b1, NodeId::d2}},
      MicrosoftSetup{NodeId::d3, {NodeId::d3, NodeId::c1, NodeId::c2}},
  };
  for (const auto seat : initial.turn_order.participating()) {
    const auto view = match.view_for(seat);
    REQUIRE(view.standard->waiting == seat);
    CHECK(view.hand.size() == 3);
    CHECK(view.standard->faction_for(seat) == factions[seat_index(seat)]);
    const auto log = match.log_for(seat);
    for (const auto &entry : log) {
      if (entry.kind == EventKind::drew)
        CHECK(entry.card.has_value() == (entry.actor == seat));
    }
    const auto play = [&](SetupCommand command) {
      return match.submit(seat, match.revision(), command) ==
             CommandStatus::accepted;
    };
    if (seat == Seat::one) {
      REQUIRE(play(GnuSetup{}));
    } else {
      REQUIRE(std::ranges::any_of(placements, [&](const auto &placement) {
        if (seat == Seat::two)
          return play(placement);
        if (seat == Seat::three)
          return play(IbmSetup{placement.headquarters, IbmOperator::compiler});
        return play(VirusSetup{placement.headquarters, VirusSuit::compute});
      }));
    }
  }
  REQUIRE_FALSE(match.view_for(initial.active).standard->waiting);
  REQUIRE(match.view_for(initial.active).turn);

  std::stringstream history;
  REQUIRE(write_match_record(history, match.record()));
  const auto saved = read_match_record(history);
  REQUIRE(saved);
  CHECK(saved->factions == factions);
  const auto restored = MatchSession::replay(*saved);
  REQUIRE(restored);
  for (const auto seat : initial.turn_order.participating()) {
    CHECK(restored->view_for(seat) == match.view_for(seat));
    CHECK(restored->log_for(seat) == match.log_for(seat));
  }
}

TEST_CASE(
    "Spent Monopolies follow discard routing and replay deterministically") {
  const auto with_virus = GENERATE(false, true);
  const FactionRoster roster{Faction::microsoft,
                             with_virus ? Faction::virus : Faction::ibm,
                             Faction::gnu};
  const MatchConfiguration configuration{.mode = MatchMode::standard,
                                         .factions = roster};
  std::optional<MatchSession> chosen;
  Card monopoly{};
  Card payment{};
  for (std::uint32_t seed = 1; seed < 300 && !chosen; ++seed) {
    MatchSession candidate(seed, configuration);
    const auto view = candidate.view_for(Seat::one);
    if (view.active != Seat::one ||
        view.turn_order.next(Seat::one) != Seat::two)
      continue;
    for (const auto &card : view.hand) {
      if (!card.monopoly)
        continue;
      const auto matching =
          std::ranges::find_if(view.hand, [&](const Card &other) {
            return other.id != card.id && (other.face.suit == card.face.suit ||
                                           other.face.suit == "Root");
          });
      if (matching != view.hand.end()) {
        monopoly = card;
        payment = *matching;
        chosen = std::move(candidate);
        break;
      }
    }
  }
  REQUIRE(chosen);
  auto &match = *chosen;
  const auto license = monopoly.face.suit == "Storage"   ? NodeId::a2
                       : monopoly.face.suit == "Network" ? NodeId::b1
                                                         : NodeId::a1;
  auto services = std::array{NodeId::a1, NodeId::a2, NodeId::b1};
  std::ranges::iter_swap(services.begin(),
                         std::ranges::find(services, license));
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one, SetupCommand{MicrosoftSetup{NodeId::a1, services}});
  if (with_virus)
    play(Seat::two, SetupCommand{VirusSetup{NodeId::d3, VirusSuit::compute}});
  else
    play(Seat::two, SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}});
  play(Seat::three, SetupCommand{GnuSetup{}});
  play(Seat::one, EndTurn{});
  CHECK(match.submit(Seat::one, match.revision(),
                     ActivateMonopoly{monopoly.id, {}}) ==
        CommandStatus::invalid_monopoly);
  const auto spend = IssueLicense{monopoly.id, license};
  play(Seat::one, spend);
  const auto first_log = match.log_for(Seat::three);
  const auto first_available = match.view_for(Seat::three).available_monopolies;
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  play(Seat::one, spend);
  CHECK(match.log_for(Seat::three) == first_log);
  CHECK(match.view_for(Seat::three).available_monopolies == first_available);
  if (with_virus) {
    CHECK(first_available.empty());
    REQUIRE(match.view_for(Seat::three).virus->log == std::vector{monopoly});
    play(Seat::one, EndTurn{});
    play(Seat::one, EndTurn{});
    CHECK(match.view_for(Seat::three).available_monopolies ==
          std::vector{monopoly});
  } else {
    CHECK(first_available == std::vector{monopoly});
    play(Seat::one, TakeMonopoly{monopoly.id, payment.id});
    CHECK(match.view_for(Seat::three).available_monopolies.empty());
    const auto hand = match.view_for(Seat::one).hand;
    CHECK(std::ranges::find(hand, monopoly) != hand.end());
  }
  const auto replayed = MatchSession::replay(match.record());
  REQUIRE(replayed);
  CHECK(replayed->view_for(Seat::three) == match.view_for(Seat::three));
}

TEST_CASE("Advanced matches draft in reverse order and keep hands privately") {
  const auto count = GENERATE(3U, 4U);
  std::vector<Faction> eligible{Faction::microsoft, Faction::ibm, Faction::gnu,
                                Faction::worm, Faction::virus};
  if (count == 3)
    eligible.pop_back();
  MatchSession match(
      73, MatchConfiguration{.mode = MatchMode::standard,
                             .advanced = true,
                             .landmarks = count == 4 ? 2U : 0U,
                             .draft = AdvancedSeats{count, eligible}});
  const auto order = match.view_for(Seat::one).turn_order;
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  if (count == 4) {
    for (const auto seat : {order.seats[3], order.seats[2]}) {
      const auto view = match.view_for(seat);
      REQUIRE(view.landmark_setup);
      CHECK(view.landmark_setup->first == seat);
      REQUIRE(std::ranges::any_of(view.map.nodes, [&](const auto &node) {
        return match.submit(seat, match.revision(), PlaceLandmark{node.id}) ==
               CommandStatus::accepted;
      }));
    }
  }

  constexpr std::array choices{Faction::ibm, Faction::microsoft, Faction::worm,
                               Faction::virus};
  for (std::size_t index = 0; index < count; ++index) {
    const auto seat = order.seats[count - index - 1];
    const auto faction = choices[index];
    const auto before = match.view_for(seat);
    REQUIRE(before.draft);
    CHECK(before.draft->seat == seat);
    CHECK(before.draft->pool.size() == count + 1 - index);
    CHECK(before.hand.size() == 5);
    play(seat, DraftFaction{faction});
    const auto picked = match.view_for(seat);
    REQUIRE(picked.draft->pending_placement);
    CHECK(picked.draft->pending_placement->faction == faction);
    CHECK(match.submit(seat, match.revision(), DraftFaction{Faction::gnu}) ==
          CommandStatus::wrong_phase);
    switch (faction) {
    case Faction::ibm:
      play(seat, SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}});
      break;
    case Faction::microsoft:
      play(seat, SetupCommand{MicrosoftSetup{
                     NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
      break;
    case Faction::worm: {
      const auto profile = picked.draft->pending_placement->worm_profile;
      REQUIRE(profile);
      const auto wrong = *profile == WormProfile::ranger ? WormProfile::thief
                                                         : WormProfile::ranger;
      CHECK(match.submit(seat, match.revision(),
                         SetupCommand{WormSetup{wrong, RegionId::f1}}) ==
            CommandStatus::invalid_setup);
      play(seat, SetupCommand{WormSetup{*profile, RegionId::f1}});
      break;
    }
    case Faction::virus:
      REQUIRE(std::ranges::any_of(picked.map.nodes, [&](const auto &node) {
        return match.submit(
                   seat, match.revision(),
                   SetupCommand{VirusSetup{node.id, VirusSuit::network}}) ==
               CommandStatus::accepted;
      }));
      CHECK(match.view_for(seat).virus->samples == 2);
      break;
    case Faction::gnu:
      FAIL("The fixture does not pick GNU");
    }
  }

  for (const auto seat : order.participating()) {
    const auto dealt = match.view_for(seat);
    CHECK_FALSE(dealt.draft);
    REQUIRE(dealt.starting_hands_ready);
    REQUIRE(dealt.hand.size() == 5);
    play(seat, KeepStartingHand{
                   {dealt.hand[0].id, dealt.hand[1].id, dealt.hand[2].id}});
    const auto observer = match.view_for(order.next(seat));
    if (observer.starting_hands_ready)
      CHECK((*observer.starting_hands_ready)[seat_index(seat)]);
    for (const auto &entry : match.log_for(order.next(seat))) {
      if (entry.kind == EventKind::starting_hand_kept)
        CHECK_FALSE(entry.card);
    }
  }
  CHECK(match.view_for(order.seats.front()).turn);
  std::stringstream stream;
  REQUIRE(write_match_record(stream, match.record()));
  const auto record = read_match_record(stream);
  REQUIRE(record);
  const auto replayed = MatchSession::replay(*record);
  REQUIRE(replayed);
  for (const auto seat : order.participating()) {
    CHECK(replayed->view_for(seat) == match.view_for(seat));
    CHECK(replayed->log_for(seat) == match.log_for(seat));
  }
}

TEST_CASE("An IBM battle job targets one opponent at a shared node") {
  const auto defender = GENERATE(Seat::one, Seat::two);
  const auto bystander = defender == Seat::one ? Seat::two : Seat::one;
  const FactionRoster factions{Faction::virus, Faction::microsoft,
                               Faction::ibm};
  const MatchConfiguration configuration{.mode = MatchMode::standard,
                                         .factions = factions};
  std::optional<MatchSession> chosen;
  CardId job = 0;
  for (std::uint32_t seed = 1; seed < 200 && !chosen; ++seed) {
    MatchSession candidate(seed, configuration);
    const auto view = candidate.view_for(Seat::three);
    if (view.active != Seat::three ||
        view.turn_order.next(Seat::three) != Seat::two)
      continue;
    const auto card = std::ranges::find_if(view.hand, [](const Card &card) {
      return card.face.suit == "Compute" || card.face.suit == "Root";
    });
    if (card != view.hand.end()) {
      job = card->id;
      chosen = std::move(candidate);
    }
  }
  REQUIRE(chosen);
  auto &match = *chosen;
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::three, SetupCommand{IbmSetup{NodeId::d3, IbmOperator::strike}});
  play(Seat::two, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::one, SetupCommand{VirusSetup{NodeId::d1, VirusSuit::compute}});
  play(Seat::three, SubmitIbmJob{job, JobColumn::battle});
  play(Seat::three, EndTurn{});
  play(Seat::three, EndTurn{});
  play(Seat::three, RunIbmJob{0, {}, MoveProcesses{NodeId::d3, NodeId::d2, 3}});
  const auto command = RunIbmJob{0, NodeId::d2, {}};
  CHECK(match.submit(Seat::three, match.revision(), command) ==
        CommandStatus::invalid_job);
  play(Seat::three, TargetedAction{defender, command});
  REQUIRE(match.view_for(bystander).battle);
  CHECK(match.view_for(bystander).battle->responder() == defender);
  CHECK(match.submit(bystander, match.revision(), BattleResponse{}) ==
        CommandStatus::battle_response_required);

  play(defender, BattleResponse{});
  const auto result = match.view_for(Seat::two);
  CHECK(result.board[node_index(NodeId::d2)].processes[seat_index(bystander)] ==
        1);
  if (defender == Seat::one) {
    CHECK(result.virus->samples == 1);
    CHECK_FALSE(result.restore);
  } else {
    REQUIRE(result.restore);
    CHECK(result.restore->count == 1);
    CHECK(result.virus->samples == 0);
  }
  const auto log = match.log_for(Seat::two);
  REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
  CHECK(match.view_for(bystander).battle->responder() == defender);
  play(defender, BattleResponse{});
  CHECK(match.log_for(Seat::two) == log);
  CHECK(match.view_for(Seat::two).board == result.board);
  if (defender == Seat::two) {
    CHECK(match.submit(bystander, match.revision(), RestoreResponse{}) ==
          CommandStatus::restore_response_required);
    play(defender, RestoreResponse{});
  }
  const auto replayed = MatchSession::replay(match.record());
  REQUIRE(replayed);
  CHECK(replayed->view_for(Seat::two) == match.view_for(Seat::two));
}

TEST_CASE("Worm Trust and Aid visibility follow each recipient") {
  const FactionRoster factions{Faction::virus, Faction::microsoft, Faction::ibm,
                               Faction::worm};
  const MatchConfiguration configuration{.mode = MatchMode::standard,
                                         .factions = factions};
  std::optional<MatchSession> chosen;
  std::vector<CardId> aid;
  for (std::uint32_t seed = 1; seed < 1000 && !chosen; ++seed) {
    MatchSession candidate(seed, configuration);
    const auto view = candidate.view_for(Seat::four);
    if (view.turn_order.seats !=
        SeatArray<Seat>{Seat::four, Seat::two, Seat::three, Seat::one})
      continue;
    aid.clear();
    for (const auto &card : view.hand) {
      if (card.face.suit == "Root" || card.face.suit == "Compute")
        aid.push_back(card.id);
    }
    if (aid.size() >= 2)
      chosen = std::move(candidate);
  }
  REQUIRE(chosen);
  auto &match = *chosen;
  std::optional<RegionId> region;
  for (std::size_t index = 0; index < static_cast<std::size_t>(RegionId::count);
       ++index) {
    const auto id = static_cast<RegionId>(index);
    const auto &map = match.board_map();
    if (map.find_region(map.location_name(id)) &&
        map.adjacent(id, NodeId::d2)) {
      region = id;
      break;
    }
  }
  REQUIRE(region);
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::four, SetupCommand{WormSetup{WormProfile::thief, *region}});
  play(Seat::two, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::three, SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}});
  play(Seat::one, SetupCommand{VirusSetup{NodeId::d1, VirusSuit::compute}});
  play(Seat::four, WormMove{NodeId::d2, true});
  play(Seat::four, EndTurn{});
  const WormAction aid_virus = WormAid{0, aid[0], {}};
  CHECK(match.submit(Seat::four, match.revision(), aid_virus) ==
        CommandStatus::invalid_worm_action);
  play(Seat::four, TargetedAction{Seat::one, aid_virus});
  const auto after = match.view_for(Seat::three);
  CHECK(after.worm->relationships[0] == WormTrust::first);
  CHECK(after.worm->relationships[1] == WormTrust::neutral);
  CHECK(match.log_for(Seat::one).back().card);
  CHECK_FALSE(match.log_for(Seat::three).back().card);
  const WormAction aid_microsoft = WormAid{1, aid[1], {}};
  play(Seat::four, TargetedAction{Seat::two, aid_microsoft});
  CHECK(match.view_for(Seat::three).worm->relationships[1] == WormTrust::first);
  CHECK(match.view_for(Seat::three).scores[3] == 2);
  CHECK(match.log_for(Seat::two).back().card);
  CHECK_FALSE(match.log_for(Seat::one).back().card);
  const auto replayed = MatchSession::replay(match.record());
  REQUIRE(replayed);
  CHECK(replayed->log_for(Seat::three) == match.log_for(Seat::three));
}

TEST_CASE("Simultaneous scores resolve clockwise from the active seat") {
  const SeatOrder order{{Seat::two, Seat::four, Seat::one, Seat::three}, 4};
  std::optional<Seat> winner;
  SeatCounts scores{29, 28, 29, 29};
  const SeatArray<bool> markers{true, true, false, true};
  award_points(order, Seat::three, {1, 0, 5, 1}, markers, scores, winner);
  CHECK(winner == Seat::four);
  CHECK(scores == SeatCounts{30, 28, 29, 30});
}

TEST_CASE(
    "A four-seat Worm can choose either lowest-scoring coalition partner") {
  const SeatOrder order{{Seat::four, Seat::three, Seat::one, Seat::two}, 4};
  const SeatCounts scores{4, 10, 4, 8};
  SeatArray<bool> markers{true, true, true, true};
  CHECK(
      eligible_coalition_partner(order, Seat::two, Seat::one, scores, markers));
  CHECK(eligible_coalition_partner(order, Seat::two, Seat::three, scores,
                                   markers));
  CHECK_FALSE(eligible_coalition_partner(order, Seat::two, Seat::four, scores,
                                         markers));
  CHECK_FALSE(
      eligible_coalition_partner(order, Seat::two, Seat::two, scores, markers));
  markers[0] = false;
  CHECK_FALSE(
      eligible_coalition_partner(order, Seat::two, Seat::one, scores, markers));
  CHECK_FALSE(eligible_coalition_partner(SeatOrder{}, Seat::two, Seat::one,
                                         scores, markers));
}

TEST_CASE("IBM resolves Copyleft when its processes enter a GNU node") {
  const FactionRoster factions{Faction::gnu, Faction::microsoft, Faction::ibm};
  const MatchConfiguration configuration{.mode = MatchMode::standard,
                                         .factions = factions};
  std::optional<MatchSession> chosen;
  CardId source = 0;
  NodeId adopted = NodeId::d2;
  for (std::uint32_t seed = 1; seed < 200 && !chosen; ++seed) {
    MatchSession candidate(seed, configuration);
    const auto view = candidate.view_for(Seat::one);
    if (view.active != Seat::one ||
        view.turn_order.next(Seat::one) != Seat::three)
      continue;
    REQUIRE(candidate.submit(Seat::one, 0, SetupCommand{GnuSetup{}}) ==
            CommandStatus::accepted);
    const auto gnu = candidate.view_for(Seat::one);
    REQUIRE(gnu.gnu->sources.size() == 3);
    for (const auto &card : gnu.gnu->sources) {
      if (card.face.suit != "Root" && card.face.suit != "Compute" &&
          card.face.suit != "Storage")
        continue;
      adopted = card.face.suit == "Storage" ? NodeId::c2 : NodeId::d2;
      source = card.id;
      chosen = std::move(candidate);
      break;
    }
  }
  REQUIRE(chosen);
  auto &match = *chosen;
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::three, SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}});
  play(Seat::two, SetupCommand{MicrosoftSetup{
                      NodeId::a1, {NodeId::a2, NodeId::a1, NodeId::b1}}});
  play(Seat::one, Distribute{adopted, {source}});
  for (int phase = 0; phase < 4; ++phase)
    play(Seat::one, EndTurn{});
  const auto hand = match.view_for(Seat::three).hand;
  play(Seat::three, SubmitIbmJob{hand.front().id, JobColumn::move});
  play(Seat::three, EndTurn{});
  play(Seat::three, EndTurn{});
  play(Seat::three, RunIbmJob{0, NodeId::d3, {}});
  play(Seat::three, RunIbmJob{0, {}, MoveProcesses{NodeId::d3, adopted, 1}});
  REQUIRE(match.view_for(Seat::two).gnu->copyleft_actor == Seat::three);
  CHECK(match.submit(Seat::two, match.revision(), CopyleftResponse{}) ==
        CommandStatus::copyleft_required);
  const auto remaining = match.view_for(Seat::three).hand;
  const auto payment = std::ranges::find_if(remaining, [&](const Card &card) {
    return card.face.suit == "Root" ||
           match.board_map().matches(adopted, card.face.suit);
  });
  play(Seat::three,
       CopyleftResponse{payment != remaining.end() ? std::optional{payment->id}
                                                   : std::nullopt});
  CHECK_FALSE(match.view_for(Seat::two).gnu->copyleft);
  CHECK(match.view_for(Seat::two).gnu->sources.empty());
  CHECK(match.view_for(Seat::one).gnu->sources.size() == 3);
}

TEST_CASE(
    "Privilege Claim activates a Monopoly while retaining the score marker") {
  const FactionRoster factions{Faction::microsoft, Faction::gnu, Faction::ibm};
  const MatchConfiguration configuration{.mode = MatchMode::standard,
                                         .deck = DeckKind::automation,
                                         .factions = factions};
  std::optional<MatchSession> chosen;
  CardId claim = 0;
  Card monopoly{};
  for (std::uint32_t seed = 1; seed < 2000 && !chosen; ++seed) {
    MatchSession candidate(seed, configuration);
    const auto view = candidate.view_for(Seat::one);
    if (view.active != Seat::one)
      continue;
    const auto effect = std::ranges::find_if(view.hand, [](const Card &card) {
      return card.effect && card.effect->effect == Effect::privilege_claim;
    });
    const auto goal = std::ranges::find_if(view.hand, [](const Card &card) {
      return card.monopoly && card.face.suit != "Storage";
    });
    if (effect != view.hand.end() && goal != view.hand.end()) {
      claim = effect->id;
      monopoly = *goal;
      chosen = std::move(candidate);
    }
  }
  REQUIRE(chosen);
  auto &match = *chosen;
  const auto initial = match.view_for(Seat::one);
  const auto license =
      monopoly.face.suit == "Network" ? NodeId::b1 : NodeId::a1;
  const auto update = license == NodeId::a1 ? NodeId::b1 : NodeId::a1;
  const auto play = [&](Seat seat, Command command) {
    REQUIRE(match.submit(seat, match.revision(), command) ==
            CommandStatus::accepted);
  };
  play(Seat::one,
       SetupCommand{MicrosoftSetup{NodeId::a1, {license, NodeId::a2, update}}});
  for (const auto seat : initial.turn_order.participating().subspan(1)) {
    if (seat == Seat::two)
      play(seat, SetupCommand{GnuSetup{}});
    else
      play(seat, SetupCommand{IbmSetup{NodeId::d3, IbmOperator::compiler}});
  }
  play(Seat::one, EndTurn{});
  play(Seat::one, CompileModule{claim, {NodeId::a2}});
  play(Seat::one, IssueLicense{monopoly.id, license});
  CHECK(match.submit(Seat::one, match.revision(),
                     ClaimMonopoly{monopoly.id, true}) ==
        CommandStatus::invalid_monopoly);
  play(Seat::one, EndTurn{});
  play(Seat::one, EndTurn{});
  REQUIRE(match.view_for(Seat::three).turn->phase_offer ==
          Effect::privilege_claim);
  play(Seat::one, ClaimMonopoly{monopoly.id, true});
  const auto after = match.view_for(Seat::three);
  REQUIRE(after.active_monopolies[0]);
  CHECK(after.active_monopolies[0]->score_retained);
  CHECK(after.active_monopolies[0]->card == monopoly.id);
  CHECK(after.scores[0] == 0);
  CHECK(after.available_monopolies.empty());
  CHECK(after.active == initial.turn_order.next(Seat::one));
  const auto replayed = MatchSession::replay(match.record());
  REQUIRE(replayed);
  CHECK(replayed->view_for(Seat::three) == after);
}
