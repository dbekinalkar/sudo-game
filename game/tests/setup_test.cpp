#include "factions/advanced_setup.hpp"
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
