#include "match/match.hpp"
#include "persistence/record.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <sstream>
#include <stdexcept>

using namespace sudo_game;

namespace {
constexpr auto microsoft = Seat::one;
constexpr auto worm = Seat::two;
constexpr auto other_worm = Seat::three;
constexpr auto corner = NodeId::a1;
constexpr auto node = NodeId::b3;

void play(MatchSession &match, Seat seat, const Command &action) {
  CAPTURE(seat, match.revision(), action.index());
  REQUIRE(match.submit(seat, match.revision(), action) ==
          CommandStatus::accepted);
}

void end(MatchSession &match, Seat seat, unsigned count = 1) {
  for (unsigned step = 0; step < count; ++step)
    play(match, seat, EndTurn{});
}

void setup_microsoft(MatchSession &match) {
  play(match, microsoft,
       SetupCommand{MicrosoftSetup{corner, {corner, NodeId::a2, NodeId::b1}}});
}

MatchSession profile_match(WormProfile profile, WormPack pack) {
  MatchSession match{42, MatchConfiguration{.mode = MatchMode::microsoft_worm,
                                            .worm_pack = pack}};
  setup_microsoft(match);
  play(match, worm, SetupCommand{WormSetup{profile, RegionId::f2}});
  end(match, microsoft, 3);
  play(match, worm, WormMove{node, true});
  end(match, worm);
  return match;
}

void replay_equal(const MatchSession &match) {
  std::stringstream stream;
  REQUIRE(write_match_record(stream, match.record()));
  CHECK(stream.str().starts_with("SUDO-MATCH-7\n"));
  const auto record = read_match_record(stream);
  REQUIRE(record);
  const auto replay = MatchSession::replay(*record);
  REQUIRE(replay);
  for (const auto seat : match.view_for(microsoft).turn_order.participating()) {
    CHECK(replay->view_for(seat) == match.view_for(seat));
    CHECK(replay->log_for(seat) == match.log_for(seat));
  }
}

bool matches(const BoardMap &map, NodeId site, const Card &card) {
  return card.face.suit == "Root" || map.matches(site, card.face.suit);
}

std::pair<NodeId, RegionId> reachable_host(const BoardMap &map) {
  for (const auto &site : map.nodes) {
    if (!site.abandoned_host)
      continue;
    for (std::size_t i = 0; i < map.region_count(); ++i)
      if (const auto region = static_cast<RegionId>(i);
          map.adjacent(region, site.id))
        return {site.id, region};
  }
  FAIL("No abandoned host is reachable from off-grid.");
  return {};
}
}  // namespace

TEST_CASE(
    "Worm packs expose three base profiles and their own expansion cards") {
  for (const auto pack : {WormPack::base, WormPack::att, WormPack::worm,
                          WormPack::frontiers, WormPack::all}) {
    CHECK(parse_worm_pack(worm_pack_name(pack)) == pack);
    const auto profiles = worm_profiles(pack);
    CHECK(profiles.size() == (pack == WormPack::base  ? 3U
                              : pack == WormPack::all ? 12U
                                                      : 6U));
    for (const auto profile : profiles)
      CHECK(parse_worm_profile(worm_profile_name(profile)) == profile);
  }
  MatchSession base{42, MatchMode::microsoft_worm};
  setup_microsoft(base);
  CHECK(base.submit(
            worm, base.revision(),
            SetupCommand{WormSetup{WormProfile::vagrant, RegionId::f2}}) ==
        CommandStatus::invalid_setup);

  const FactionRoster roster{Faction::worm, Faction::bears, Faction::worm_two};
  const auto with_bears = [&](WormPack pack) {
    return MatchSession{42, MatchConfiguration{.mode = MatchMode::standard,
                                               .factions = roster,
                                               .worm_pack = pack}};
  };
  CHECK_THROWS_AS(with_bears(WormPack::base), std::invalid_argument);
  CHECK_THROWS_AS(with_bears(WormPack::worm), std::invalid_argument);
  CHECK_THROWS_AS(with_bears(WormPack::att), std::invalid_argument);
  std::mt19937 random{42};
  SeatOrder order;
  order.count = 4;
  const std::array pool{Faction::microsoft, Faction::aws, Faction::worm,
                        Faction::worm_two, Faction::bears};
  CHECK_FALSE(AdvancedDraft::deal(order, pool, random));
  const auto draft = AdvancedDraft::deal(order, pool, random, WormPack::att);
  REQUIRE(draft);
  std::vector<WormProfile> profiles;
  for (const auto &card : draft->pool())
    if (card.worm_profile)
      profiles.push_back(*card.worm_profile);
  REQUIRE(profiles.size() == 2);
  CHECK(profiles.front() != profiles.back());
}

TEST_CASE("Two Worms share concealed hosts and a market while keeping their "
          "own modules") {
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .factions =
          FactionRoster{Faction::microsoft, Faction::worm, Faction::worm_two},
      .worm_pack = WormPack::att};
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    MatchSession match{seed, config};
    if (match.view_for(worm).active != worm)
      continue;
    const auto [host, region] = reachable_host(match.board_map());
    while (const auto waiting = match.view_for(worm).standard->waiting) {
      if (*waiting == microsoft)
        setup_microsoft(match);
      else
        play(match, *waiting,
             SetupCommand{WormSetup{*waiting == worm ? WormProfile::thief
                                                     : WormProfile::recycler,
                                    region}});
    }
    const auto second_before =
        match.view_for(other_worm).worms[seat_index(other_worm)];
    REQUIRE(second_before);
    play(match, worm, WormMove{host, true});
    end(match, worm);
    play(match, worm, WormScan{});
    const auto peek = match.view_for(worm).host_module;
    REQUIRE(peek);
    REQUIRE_FALSE(peek->options.empty());
    REQUIRE(match.view_for(other_worm).host_module);
    CHECK(match.view_for(other_worm).host_module->options.empty());
    const auto choice = WormAction{ChooseHostModule{peek->options.front()}};
    CHECK(match.submit(other_worm, match.revision(), choice) ==
          CommandStatus::invalid_worm_action);
    play(match, worm, choice);
    auto first = match.view_for(worm);
    CHECK(first.worm->modules.size() == 5);
    CHECK(first.worm->modules.back().host_module);
    CHECK(first.scores[seat_index(worm)] == 1);
    CHECK(first.worms[seat_index(other_worm)] == second_before);
    const auto &slots = first.board[node_index(host)].slots;
    CHECK(std::ranges::find(slots, ExpansionSlot{AbandonedHost{}}) !=
          slots.end());
    CHECK(first.worm->market == second_before->market);
    REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
    play(match, worm, choice);
    first.revision = match.revision();
    CHECK(match.view_for(worm) == first);
    replay_equal(match);
    return;
  }
  FAIL("No opening gave the first Worm the active turn.");
}

TEST_CASE("Jumper reaches a distant node without a Network Interface") {
  auto match = profile_match(WormProfile::jumper, WormPack::worm);
  const auto before = match.view_for(worm);
  const auto destination =
      std::ranges::find_if(before.map.nodes, [&](const auto &site) {
        return site.id != node && !before.map.adjacent(node, site.id);
      })->id;
  play(match, worm, WormAction{WormJump{destination}});
  const auto after = match.view_for(worm);
  CHECK(after.worm->pawn == CampusLocation{destination});
  CHECK_FALSE(after.worm->modules[1].ready);
  CHECK(match.submit(worm, match.revision(), WormAction{WormJump{node}}) ==
        CommandStatus::invalid_worm_action);
  replay_equal(match);
}

TEST_CASE(
    "Gladiator Duel damages one chosen module and keeps neutral relations") {
  auto match = profile_match(WormProfile::gladiator, WormPack::frontiers);
  const auto before = match.view_for(worm);
  play(match, worm, WormAction{WormDuel{microsoft, 0}});
  const auto after = match.view_for(worm);
  CHECK(after.worm->modules[0].damaged);
  CHECK_FALSE(after.worm->modules[0].ready);
  CHECK(after.hand.size() == before.hand.size() + 1);
  CHECK(after.worm->trust == WormTrust::neutral);
  CHECK(after.restore == RestorePrompt{node, 1});
  replay_equal(match);
}

TEST_CASE(
    "Saboteur removes enemy pieces and prevents repopulating a bricked node") {
  auto match = profile_match(WormProfile::saboteur, WormPack::att);
  play(match, worm, WormAction{WormBrick{}});
  const auto after = match.view_for(worm);
  CHECK(after.bricked_nodes[node_index(node)]);
  CHECK(after.worm->modules.size() == 3);
  CHECK(after.worm->pawn == CampusLocation{node});
  CHECK(after.board[node_index(node)].processes[seat_index(microsoft)] == 0);
  if (after.restore)
    play(match, microsoft, RestoreResponse{});
  const auto neighbor =
      std::ranges::find_if(after.map.nodes, [&](const auto &site) {
        return after.map.movement_link(node, site.id);
      })->id;
  play(match, worm, WormMove{neighbor});
  CHECK(match.submit(worm, match.revision(), WormMove{node}) ==
        CommandStatus::move_requires_link);
  replay_equal(match);
}

TEST_CASE(
    "Jailor Coerce spends a matching card and discounts Aid by one point") {
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    MatchSession match{seed,
                       MatchConfiguration{.mode = MatchMode::microsoft_worm,
                                          .worm_pack = WormPack::frontiers}};
    if (match.view_for(worm).active != microsoft)
      continue;
    setup_microsoft(match);
    play(match, worm,
         SetupCommand{WormSetup{WormProfile::jailor, RegionId::f2}});
    end(match, microsoft, 3);
    play(match, worm, WormMove{node, true});
    end(match, worm);
    const auto before = match.view_for(worm);
    std::vector<CardId> cards;
    for (const auto &card : before.hand)
      if (matches(before.map, node, card))
        cards.push_back(card.id);
    if (cards.size() < 2)
      continue;
    play(match, worm, WormAction{WormCoerce{cards[0], Module::compiler}});
    CHECK(match.view_for(worm).hand == before.hand);
    play(match, worm, WormAction{WormAid{coerced_worm_payment, cards[1], {}}});
    const auto after = match.view_for(worm);
    CHECK(after.hand.size() + 2 == before.hand.size());
    CHECK(after.worm->modules == before.worm->modules);
    CHECK(after.worm->trust == WormTrust::first);
    CHECK(after.scores[seat_index(worm)] == 0);
    CHECK(match.submit(worm, match.revision(),
                       WormAction{WormCoerce{cards[0], Module::compiler}}) ==
          CommandStatus::invalid_worm_action);
    replay_equal(match);
    return;
  }
  FAIL("No opening hand offered two matching cards for Coerce and Aid.");
}

TEST_CASE(
    "Vagrant forces a battle between the chosen sides and pays its Scanner") {
  auto match = profile_match(WormProfile::vagrant, WormPack::att);
  play(match, worm, WormAction{WormInstigate{microsoft, worm}});
  const auto battle = match.view_for(worm).battle;
  REQUIRE(battle);
  CHECK(battle->instigator == worm);
  CHECK(battle->attacker == microsoft);
  CHECK(battle->responder() == worm);
  CHECK_FALSE(match.view_for(worm).worm->modules[1].ready);
  play(match, worm, BattleResponse{});
  if (const auto view = match.view_for(worm); view.worm_damage_responder) {
    std::vector<std::size_t> damage(view.worm->damage_required);
    for (std::size_t i = 0; i < damage.size(); ++i)
      damage[i] = i;
    play(match, worm, ChooseWormDamage{damage});
  }
  CHECK(match.view_for(worm).active == worm);
  replay_equal(match);
}

TEST_CASE("Ronin can add a Swift Strike after seeing the rolls") {
  auto match = profile_match(WormProfile::ronin, WormPack::worm);
  end(match, worm, 2);
  end(match, microsoft);
  play(match, microsoft, StartBattle{node});
  play(match, worm, BattleResponse{});
  const auto choice = match.view_for(worm).worm_battle;
  REQUIRE(choice);
  CHECK(choice->ability == WormBattleAbility::swift_strike);
  CHECK(choice->responder == worm);
  CHECK(choice->rolls);
  play(match, worm, WormAction{WormBattleResponse{true}});
  CHECK_FALSE(match.view_for(worm).worm->modules[3].ready);
  replay_equal(match);
}

TEST_CASE(
    "The defending faction can enlist a third seat's Arbiter before rolling") {
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .factions =
          FactionRoster{Faction::microsoft, Faction::worm, Faction::worm_two},
      .worm_pack = WormPack::att};
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    MatchSession match{seed, config};
    const SeatArray order{other_worm, worm, microsoft, Seat::four};
    if (match.view_for(worm).turn_order.seats != order)
      continue;
    play(match, other_worm,
         SetupCommand{WormSetup{WormProfile::arbiter, RegionId::f2}});
    play(match, worm,
         SetupCommand{WormSetup{WormProfile::thief, RegionId::f2}});
    setup_microsoft(match);
    play(match, other_worm, WormMove{node, true});
    end(match, other_worm, 3);
    play(match, worm, WormMove{node, true});
    end(match, worm);
    play(match, worm, StartTargetedBattle{node, microsoft});
    play(match, microsoft, BattleResponse{});
    const auto choice = match.view_for(microsoft).worm_battle;
    REQUIRE(choice);
    CHECK(choice->ability == WormBattleAbility::protector);
    CHECK(choice->responder == microsoft);
    CHECK(choice->worm == other_worm);
    CHECK_FALSE(choice->rolls);
    play(match, microsoft, WormAction{WormBattleResponse{true}});
    CHECK(match.view_for(worm).scores[seat_index(other_worm)] == 1);
    replay_equal(match);
    return;
  }
  FAIL("No starting order let the Arbiter reach the battle site.");
}

TEST_CASE(
    "Improvise and Con resolve a matching Subroutine with alternate modules") {
  const auto profile = GENERATE(WormProfile::adventurer, WormProfile::cheat);
  const auto pack =
      profile == WormProfile::cheat ? WormPack::frontiers : WormPack::worm;
  for (std::uint32_t seed = 1; seed < 100; ++seed) {
    MatchSession match{seed,
                       MatchConfiguration{.mode = MatchMode::microsoft_worm,
                                          .worm_pack = pack}};
    if (match.view_for(worm).active != microsoft)
      continue;
    setup_microsoft(match);
    play(match, worm, SetupCommand{WormSetup{profile, RegionId::f2}});
    end(match, microsoft, 3);
    play(match, worm, WormMove{node, true});
    end(match, worm);
    const auto before = match.view_for(worm);
    const auto &market = before.worm->market;
    for (std::size_t i = 0; i < market.size(); ++i) {
      if (market[i].suit != before.map.node(node).suit)
        continue;
      for (std::size_t replacement = 0; replacement < 2; ++replacement) {
        const auto action =
            profile == WormProfile::cheat
                ? WormAction{WormCon{i, true, {0, 1}}}
                : WormAction{WormImprovise{i, true, 0, replacement}};
        if (match.submit(worm, match.revision(), action) !=
            CommandStatus::accepted)
          continue;
        auto after = match.view_for(worm);
        CHECK(after.hand.size() == before.hand.size() + 2);
        CHECK(after.worm->market != market);
        CHECK_FALSE(after.worm->modules[0].ready);
        CHECK(after.worm->modules[0].damaged ==
              (profile == WormProfile::adventurer));
        CHECK(after.worm->completed.size() ==
              (profile == WormProfile::adventurer ? 1 : 0));
        REQUIRE(match.undo(match.revision()) == CommandStatus::accepted);
        play(match, worm, action);
        after.revision = match.revision();
        CHECK(match.view_for(worm) == after);
        replay_equal(match);
        return;
      }
    }
  }
  FAIL("No seeded market offered a usable matching Subroutine.");
}

TEST_CASE(
    "Drafting the second Worm restocks hosts already placed by the first") {
  const MatchConfiguration config{
      .mode = MatchMode::standard,
      .advanced = true,
      .draft = AdvancedSeats{4,
                             {Faction::aws, Faction::microsoft, Faction::gnu,
                              Faction::worm, Faction::worm_two}},
      .worm_pack = WormPack::att};
  MatchSession match{42, config};
  const auto [host, region] = reachable_host(match.board_map());
  const auto choose = [&](Faction faction) {
    const auto draft = match.view_for(worm).draft;
    REQUIRE(draft);
    play(match, draft->seat, DraftFaction{faction});
    return draft->seat;
  };
  play(match, choose(Faction::aws),
       SetupCommand{AwsDraftSetup{{NodeId::a1}, {NodeId::b1, NodeId::b2}}});
  play(match, choose(Faction::gnu), SetupCommand{GnuSetup{}});
  const auto setup_worm = [&](Faction faction) {
    const auto seat = choose(faction);
    const auto pending = match.view_for(seat).draft->pending_placement;
    REQUIRE(pending);
    REQUIRE(pending->worm_profile);
    play(match, seat, SetupCommand{WormSetup{*pending->worm_profile, region}});
    return seat;
  };
  const auto first = setup_worm(Faction::worm);
  const auto second = setup_worm(Faction::worm_two);
  const auto opening = match.view_for(second);
  for (const auto seat : opening.turn_order.participating()) {
    const auto hand = match.view_for(seat).hand;
    play(match, seat, KeepStartingHand{{hand[0].id, hand[1].id, hand[2].id}});
  }
  REQUIRE(match.view_for(second).active == second);
  play(match, second, WormMove{host, true});
  end(match, second);
  play(match, second, WormScan{});
  const auto prompt = match.view_for(second).host_module;
  REQUIRE(prompt);
  REQUIRE_FALSE(prompt->options.empty());
  CHECK(match.view_for(first).host_module->options.empty());
  play(match, second, WormAction{ChooseHostModule{prompt->options.front()}});
  const auto view = match.view_for(second);
  CHECK(view.scores[seat_index(second)] == 1);
  CHECK(view.scores[seat_index(first)] == 0);
  const auto &slots = view.board[node_index(host)].slots;
  CHECK(std::ranges::find(slots, ExpansionSlot{AbandonedHost{}}) !=
        slots.end());
  replay_equal(match);
}
