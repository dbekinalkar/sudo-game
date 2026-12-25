#include "decks/cards.hpp"
#include "persistence/record.hpp"
#include "terminal/cli.hpp"
#include "terminal/commands.hpp"

#include <emscripten/emscripten.h>

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {
using namespace sudo_game;

std::optional<MatchSession> match;
std::string result;

std::ostream &json_text(std::ostream &out, std::string_view text) {
  out << '"';
  for (const unsigned char character : text) {
    switch (character) {
    case '"':
    case '\\':
      out << '\\' << character;
      break;
    default:
      if (character < 32)
        out << "\\u00" << std::hex << std::setw(2) << std::setfill('0')
            << static_cast<unsigned>(character) << std::dec;
      else
        out << character;
    }
  }
  return out << '"';
}

const char *error(std::string_view message) {
  std::ostringstream out;
  json_text(out << "{\"error\":", message) << '}';
  result = std::move(out).str();
  return result.c_str();
}

std::size_t number(Seat seat) {
  return seat_index(seat) + 1;
}

std::optional<Seat> viewer(unsigned seat) {
  if (!match || seat == 0 || seat > match->player_count())
    return std::nullopt;
  return static_cast<Seat>(seat - 1);
}

void write_cards(std::ostream &out, const std::vector<Card> &cards) {
  out << '[';
  bool first = true;
  for (const auto &card : cards) {
    if (!first)
      out << ',';
    first = false;
    json_text(out << "{\"id\":" << card.id << ",\"name\":", card.face.name);
    json_text(out << ",\"suit\":", card.face.suit)
        << ",\"interrupt\":" << (card.face.interrupt ? "true" : "false");
    if (card.recipe) {
      json_text(out << ",\"costSuit\":", card.recipe->cost_suit)
          << ",\"cost\":" << card.recipe->cost
          << ",\"points\":" << card.recipe->points;
    }
    out << '}';
  }
  out << ']';
}

void write_board(std::ostream &out, const PlayerView &view) {
  const auto &map = view.map;
  out << ",\"nodes\":[";
  for (const auto &node : map.nodes) {
    const auto index = node_index(node.id);
    const auto &state = view.board[index];
    if (index)
      out << ',';
    json_text(out << "{\"id\":", node.name);
    json_text(out << ",\"suit\":", node.suit)
        << ",\"ruler\":"
        << (view.rulers[index] ? number(*view.rulers[index]) : 0)
        << ",\"processes\":[";
    for (std::size_t seat = 0; seat < view.turn_order.count; ++seat)
      out << (seat ? "," : "") << state.processes[seat];
    out << "],\"slots\":[";
    for (std::size_t slot = 0; slot < node.expansion_slots; ++slot) {
      if (slot)
        out << ',';
      const auto &piece = state.slots[slot];
      if (const auto *service = std::get_if<Service>(&piece)) {
        json_text(out << "{\"name\":", service_name(service->type))
            << ",\"owner\":" << number(service->owner) << '}';
      } else if (std::holds_alternative<AbandonedHost>(piece)) {
        out << "{\"name\":\"Abandoned host\"}";
      } else {
        out << "null";
      }
    }
    out << "],\"landmarks\":[";
    bool landmark = false;
    for (std::size_t kind = 0; kind < map.landmarks.size(); ++kind) {
      if (map.landmark(static_cast<LandmarkKind>(kind)) == node.id) {
        json_text(out << (landmark ? "," : ""),
                  landmark_name(static_cast<LandmarkKind>(kind)));
        landmark = true;
      }
    }
    out << "]}";
  }
  out << "],\"links\":[";
  bool first = true;
  const auto links = [&](std::span<const CampusLink> edges, bool backbone) {
    for (const auto &edge : edges) {
      json_text(out << (first ? "" : ",") << "{\"from\":",
                map.node(edge.first).name);
      first = false;
      json_text(out << ",\"to\":", map.node(edge.second).name);
      json_text(out << ",\"kind\":", backbone ? "backbone"
                                     : map.link_is_open(edge.first, edge.second)
                                         ? "open"
                                         : "closed")
          << '}';
    }
  };
  links(map.links(), false);
  links(map.backbones(), true);
  out << "],\"regions\":[";
  first = true;
  for (std::size_t index = 0; index < static_cast<std::size_t>(RegionId::count);
       ++index) {
    const auto region = static_cast<RegionId>(index);
    const auto name = map.location_name(region);
    if (!map.find_region(name))
      continue;
    json_text(out << (first ? "" : ",") << "{\"id\":", name)
        << ",\"adjacent\":[";
    first = false;
    bool adjacent = false;
    for (const auto &node : map.nodes) {
      if (map.adjacent(region, node.id)) {
        json_text(out << (adjacent ? "," : ""), node.name);
        adjacent = true;
      }
    }
    out << "]}";
  }
  out << ']';
}

void write_placement(std::ostream &out, const PlayerView &view) {
  if (!view.standard || view.standard->waiting != view.viewer)
    return;
  const auto faction = view.standard->faction_for(view.viewer);
  out << ",\"placement\":[";
  bool first = true;
  for (const auto &node : view.map.nodes) {
    if (!view.map.opposite_corner(node.id))
      continue;
    std::optional<std::array<NodeId, 3>> services;
    bool valid = false;
    if (faction == Faction::ibm) {
      valid = match->valid_setup(view.viewer,
                                 IbmSetup{node.id, IbmOperator::compiler});
    } else if (faction == Faction::virus) {
      valid = match->valid_setup(view.viewer,
                                 VirusSetup{node.id, VirusSuit::compute});
    } else if (faction == Faction::microsoft) {
      std::vector<NodeId> sites{node.id};
      for (const auto &site : view.map.nodes)
        if (view.map.link_is_open(node.id, site.id))
          sites.push_back(site.id);
      for (const auto license : sites)
        for (const auto build : sites)
          for (const auto update : sites) {
            const std::array choice{license, build, update};
            if (!services && match->valid_setup(
                                 view.viewer, MicrosoftSetup{node.id, choice}))
              services = choice;
          }
      valid = services.has_value();
    }
    if (!valid)
      continue;
    json_text(out << (first ? "" : ",") << "{\"node\":", node.name);
    first = false;
    if (services) {
      out << ",\"services\":[";
      for (std::size_t i = 0; i < services->size(); ++i)
        json_text(out << (i ? "," : ""), view.map.node((*services)[i]).name);
      out << ']';
    }
    out << '}';
  }
  out << ']';
}
}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE const char *
sudo_match_create_v1(unsigned seed, const char *map_name, const char *deck_name,
                     unsigned players, const char *setup, const char *factions,
                     unsigned landmarks, unsigned overlays) {
  const auto map = parse_map_kind(map_name);
  const auto deck = parse_deck_kind(deck_name);
  const std::string_view mode = setup;
  if (!map || !deck || players < 2 || players > 4 || landmarks > 2 ||
      (mode != "standard" && mode != "advanced" && mode != "draft") ||
      (mode == "standard" && landmarks) || (players == 2 && mode == "draft") ||
      overlays > 7)
    return error("Unsupported match configuration.");

  MatchConfiguration config{.mode = MatchMode::standard,
                            .map = *map,
                            .outage = {overlays & 1 ? 11 : 10,
                                       overlays & 2 ? 8 : 6,
                                       overlays & 4 ? 13 : 12},
                            .advanced = mode != "standard",
                            .deck = *deck,
                            .landmarks = landmarks};
  std::istringstream names(factions);
  std::vector<Faction> roster;
  for (std::string name; names >> name;) {
    const auto faction = parse_faction(name);
    if (!faction || std::ranges::find(roster, *faction) != roster.end())
      return error("Choose distinct supported factions.");
    roster.push_back(*faction);
  }
  if (mode == "draft") {
    std::mt19937 random(seed);
    if (roster.size() < players + 1 ||
        !AdvancedDraft::deal(SeatOrder{.count = players}, roster, random))
      return error("Choose an eligible Advanced draft pool.");
    config.draft = AdvancedSeats{players, roster};
  } else {
    if (roster.size() != players)
      return error("Choose one faction per seat.");
    config.factions.emplace();
    std::ranges::copy(roster, config.factions->begin());
  }
  try {
    match.emplace(seed, config);
  } catch (const std::invalid_argument &) {
    return error("Unsupported match configuration.");
  }
  return "{}";
}

EMSCRIPTEN_KEEPALIVE const char *sudo_match_save_v1() {
  if (!match)
    return "";
  std::ostringstream out;
  if (!write_match_record(out, match->record()))
    return "";
  result = std::move(out).str();
  return result.c_str();
}

EMSCRIPTEN_KEEPALIVE const char *sudo_match_restore_v1(const char *saved) {
  std::istringstream input(saved);
  const auto record = read_match_record(input);
  match = record ? MatchSession::replay(*record) : std::nullopt;
  if (!match)
    return error("The saved match could not be restored.");
  return "{}";
}

EMSCRIPTEN_KEEPALIVE const char *
sudo_match_action_v1(unsigned seat, double revision, const char *action) {
  const auto actor = viewer(seat);
  if (!actor)
    return error("Join a seat first.");
  if (revision != static_cast<double>(match->revision()))
    return "{\"error\":\"This view is stale. Refresh your "
           "choices.\",\"stale\":true}";
  const auto response =
      handle_request(*match, *actor, match->revision(), false, action);
  if (revision == static_cast<double>(match->revision()))
    return error(std::string_view(response).substr(0, response.find('\n')));
  return "{}";
}

EMSCRIPTEN_KEEPALIVE const char *sudo_match_view_v1(unsigned seat) {
  const auto actor = viewer(seat);
  if (!actor)
    return error("Join a seat first.");
  const auto view = match->view_for(*actor);
  std::ostringstream out;
  out << "{\"revision\":" << view.revision << ",\"seat\":" << seat
      << ",\"active\":" << number(view.active)
      << ",\"deckCount\":" << view.deck_size;
  json_text(out << ",\"map\":", map_name(view.map.kind));
  out << ",\"players\":[";
  for (std::size_t index = 0; index < match->player_count(); ++index) {
    if (index)
      out << ',';
    const auto player = static_cast<Seat>(index);
    const auto faction =
        view.standard ? view.standard->faction_for(player) : std::nullopt;
    const auto &monopoly = view.active_monopolies[index];
    json_text(out << "{\"seat\":" << index + 1 << ",\"faction\":",
              faction ? faction_name(*faction) : "Unassigned")
        << ",\"score\":" << view.scores[index]
        << ",\"handCount\":" << view.hand_sizes[index] << ",\"scoreRemoved\":"
        << (monopoly && !monopoly->score_retained ? "true" : "false") << '}';
  }
  out << "],\"hand\":";
  write_cards(out, view.hand);
  if (view.turn) {
    constexpr std::array phases{"Init", "Run", "Sync"};
    json_text(out << ",\"phase\":",
              phases[static_cast<unsigned>(view.turn->phase)])
        << ",\"actionsSpent\":" << view.turn->actions_spent
        << ",\"actionLimit\":" << view.turn->action_limit;
  }
  if (view.battle) {
    const auto &battle = *view.battle;
    json_text(out << ",\"battle\":{\"node\":", view.map.node(battle.node).name)
        << ",\"attacker\":" << number(battle.attacker)
        << ",\"defender\":" << number(battle.defender)
        << ",\"responder\":" << number(battle.responder());
    json_text(out << ",\"window\":",
              battle.window == BattleWindow::defender_interrupt ? "Interrupt"
                                                                : "Counter")
        << '}';
    if (battle.responder() == *actor) {
      std::vector<Card> interrupts;
      std::ranges::copy_if(
          view.hand, std::back_inserter(interrupts), [&](const Card &card) {
            return card.face.interrupt &&
                   (card.face.suit == "Root" ||
                    view.map.matches(battle.node, card.face.suit));
          });
      out << ",\"interrupts\":";
      write_cards(out, interrupts);
    }
  }
  if (view.draft) {
    out << ",\"draft\":[";
    bool first = true;
    for (const auto &card : view.draft->pool) {
      json_text(out << (first ? "" : ",") << "{\"faction\":",
                faction_name(card.faction))
          << ",\"locked\":" << (card.locked ? "true" : "false");
      first = false;
      if (card.worm_profile)
        json_text(out << ",\"profile\":",
                  worm_profile_name(*card.worm_profile));
      out << '}';
    }
    out << ']';
  }
  if (view.winner) {
    out << ",\"winner\":" << number(*view.winner);
    const auto &monopoly = view.active_monopolies[seat_index(*view.winner)];
    const auto monopoly_win =
        monopoly && view.scores[seat_index(*view.winner)] < 30;
    json_text(out << ",\"victory\":", monopoly_win ? "Monopoly" : "Points");
    if (monopoly_win)
      json_text(out << ",\"winningCard\":",
                card_by_id(monopoly->card).face.name);
    if (view.coalition_winner)
      out << ",\"coalition\":" << number(*view.coalition_winner);
  }
  write_board(out, view);
  write_placement(out, view);
  const auto commands = available_commands(view);
  if (commands.find("march FROM") != std::string::npos ||
      commands.find("move FROM") != std::string::npos) {
    out << ",\"moves\":[";
    bool first = true;
    for (const auto &from : view.map.nodes)
      for (const auto &to : view.map.nodes) {
        if (!match->valid_move_route(*actor, {from.id, to.id, 1}))
          continue;
        json_text(out << (first ? "" : ",") << "{\"from\":", from.name);
        first = false;
        json_text(out << ",\"to\":", to.name)
            << ",\"max\":"
            << view.board[node_index(from.id)].processes[seat - 1] << '}';
      }
    out << ']';
  }
  if (commands.find("battle NODE") != std::string::npos) {
    out << ",\"targets\":[";
    bool first = true;
    for (const auto &node : view.map.nodes)
      for (const auto defender : view.turn_order.participating()) {
        if (!match->valid_battle_target(*actor, node.id, defender))
          continue;
        json_text(out << (first ? "" : ",") << "{\"node\":", node.name)
            << ",\"defender\":" << number(defender) << '}';
        first = false;
      }
    out << ']';
  }
  json_text(out << ",\"commands\":", commands);
  json_text(out << ",\"details\":",
            handle_request(*match, *actor, view.revision, false, "view"));
  json_text(out << ",\"market\":",
            handle_request(*match, *actor, view.revision, false, "market"));
  json_text(out << ",\"log\":",
            handle_request(*match, *actor, view.revision, false, "log"))
      << '}';
  result = std::move(out).str();
  return result.c_str();
}

}  // extern "C"
