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
    if (card.effect)
      out << ",\"icons\":"
          << std::ranges::count_if(
                 card.effect->icons,
                 [](std::string_view icon) { return !icon.empty(); });
    out << '}';
  }
  out << ']';
}

void write_results(std::ostream &out, std::span<const LogEntry> events,
                   const BoardMap &map) {
  out << ",\"results\":[";
  bool first = true;
  const auto newest = events.empty() ? 0 : events.back().frame;
  const auto recent = std::max<std::size_t>(newest, 12) - 12;
  while (!events.empty()) {
    const auto frame = events.front().frame;
    const auto end = std::ranges::find_if(
        events, [frame](const auto &event) { return event.frame != frame; });
    const auto size = static_cast<std::size_t>(end - events.begin());
    const auto group = events.first(size);
    events = events.subspan(size);
    if (frame < recent)
      continue;
    out << (first ? "" : ",") << "{\"frame\":" << frame;
    first = false;
    json_text(out << ",\"text\":", format_log(group, map));
    out << ",\"changes\":[";
    bool first_change = true;
    for (const auto &event : group) {
      std::string_view kind;
      switch (event.kind) {
      case EventKind::moved:
      case EventKind::worm_moved:
        kind = "move";
        break;
      case EventKind::link_opened:
        kind = "link";
        break;
      case EventKind::service_built:
      case EventKind::processes_recruited:
      case EventKind::processes_restored:
      case EventKind::landmark_placed:
      case EventKind::landmark_used:
        kind = "place";
        break;
      case EventKind::battle_started:
        kind = "battle";
        break;
      case EventKind::battle_result:
        kind = "roll";
        break;
      case EventKind::pieces_removed:
        kind = "loss";
        break;
      case EventKind::effect_compiled:
      case EventKind::module_compiled:
        kind = "compile";
        break;
      case EventKind::turn_started:
        kind = "turn";
        break;
      case EventKind::system_abend:
        kind = "abend";
        break;
      default:
        continue;
      }
      json_text(out << (first_change ? "" : ",") << "{\"kind\":", kind);
      first_change = false;
      if (event.actor)
        out << ",\"seat\":" << number(*event.actor);
      if (event.move) {
        json_text(out << ",\"from\":", map.node(event.move->from).name);
        json_text(out << ",\"site\":", map.node(event.move->to).name);
        out << ",\"count\":" << event.move->count;
      } else if (event.battle_node) {
        json_text(out << ",\"site\":", map.node(*event.battle_node).name);
      } else if (event.battle_result) {
        json_text(out << ",\"site\":",
                  map.node(event.battle_result->node).name);
      } else if (event.kind == EventKind::worm_moved && event.location) {
        json_text(out << ",\"site\":", map.location_name(*event.location));
      }
      if (event.kind == EventKind::system_abend)
        out << ",\"pointsLost\":" << event.amount;
      if (!event.payment_sites.empty()) {
        out << ",\"payment\":[";
        for (std::size_t i = 0; i < event.payment_sites.size(); ++i)
          json_text(out << (i ? "," : ""),
                    map.node(event.payment_sites[i]).name);
        out << ']';
      }
      if (event.battle_result && event.battle_result->rolls)
        out << ",\"dice\":[" << (*event.battle_result->rolls)[0] << ','
            << (*event.battle_result->rolls)[1] << ']';
      out << '}';
    }
    out << "]}";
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
        << ",\"licenses\":"
        << (view.standard ? view.standard->licenses[index] : 0)
        << ",\"adopted\":"
        << (view.gnu && view.gnu->adopted[index] ? "true" : "false")
        << ",\"headquarters\":"
        << (view.standard && view.standard->microsoft &&
                    !view.standard->headquarters_destroyed &&
                    view.standard->microsoft->headquarters == node.id
                ? "true"
                : "false")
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
            << ",\"owner\":" << number(service->owner)
            << ",\"activated\":" << (service->activated ? "true" : "false")
            << '}';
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
    if (!view.draft && !view.map.opposite_corner(node.id))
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
      if (view.draft)
        for (const auto &site : view.map.nodes)
          if (site.id != node.id)
            sites.push_back(site.id);
      for (const auto &site : view.map.nodes)
        if (!view.draft && view.map.link_is_open(node.id, site.id))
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
                     unsigned landmarks, unsigned overlays,
                     const char *worm_pack_name, unsigned relocate_landmark) {
  const auto map = parse_map_kind(map_name);
  const auto deck = parse_deck_kind(deck_name);
  const auto pack = parse_worm_pack(worm_pack_name ? worm_pack_name : "base");
  const std::string_view mode = setup;
  if (!map || !deck || !pack || players < 2 || players > 4 || landmarks > 2 ||
      (mode != "standard" && mode != "advanced" && mode != "draft") ||
      (mode == "standard" && landmarks) || overlays > 7)
    return error("Unsupported match configuration.");

  MatchConfiguration config{
      .mode = MatchMode::standard,
      .map = *map,
      .outage = {overlays & 1 ? 11 : 10, overlays & 2 ? 8 : 6,
                 overlays & 4 ? 13 : 12},
      .advanced = mode != "standard",
      .deck = *deck,
      .landmarks = landmarks,
      .relocate_preplaced_landmark = relocate_landmark != 0,
      .worm_pack = *pack};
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
        !AdvancedDraft::deal(SeatOrder{.count = players}, roster, random,
                             *pack))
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

// Only the Worker supplies candidates, generated from the viewer's projection.
EMSCRIPTEN_KEEPALIVE const char *
sudo_match_probe_v1(unsigned seat, double revision, const char *candidates) {
  const auto actor = viewer(seat);
  if (!actor || revision != static_cast<double>(match->revision()))
    return "";
  std::istringstream input(candidates);
  result.clear();
  for (std::string line; std::getline(input, line);)
    result +=
        valid_request(*match, *actor, match->revision(), line) ? '1' : '0';
  return result.c_str();
}

EMSCRIPTEN_KEEPALIVE const char *sudo_match_view_v1(unsigned seat) {
  const auto actor = viewer(seat);
  if (!actor)
    return error("Join a seat first.");
  const auto view = match->view_for(*actor);
  const auto events = match->log_for(*actor);
  std::size_t turn = 0;
  std::optional<std::size_t> first_turn_frame;
  const LogEntry *last_job = nullptr;
  bool compiled_this_turn = false;
  for (const auto &event : events) {
    if (event.kind == EventKind::turn_started) {
      if (!first_turn_frame)
        first_turn_frame = event.frame;
      ++turn;
      last_job = nullptr;
      compiled_this_turn = false;
    } else if (event.kind == EventKind::job_ran) {
      last_job = &event;
    } else if ((event.kind == EventKind::module_compiled ||
                event.kind == EventKind::effect_compiled) &&
               event.actor == view.active) {
      compiled_this_turn = true;
    }
  }
  std::ostringstream out;
  out << "{\"revision\":" << view.revision << ",\"seat\":" << seat
      << ",\"active\":" << number(view.active)
      << ",\"deckCount\":" << view.deck_size << ",\"turn\":" << turn
      << ",\"round\":" << (turn ? (turn - 1) / match->player_count() + 1 : 0);
  if (first_turn_frame)
    out << ",\"firstTurnFrame\":" << *first_turn_frame;
  if (view.standard && view.standard->microsoft) {
    constexpr std::array services{
        std::pair{"license", ServiceType::license_generator},
        std::pair{"server", ServiceType::build_server},
        std::pair{"update", ServiceType::deployment_server},
    };
    out << ",\"microsoftBuild\":{";
    bool first = true;
    for (const auto &[name, service] : services) {
      const auto quote = microsoft_build_quote(
          service,
          view.standard->service_tracks[static_cast<std::size_t>(service)]);
      if (!quote)
        continue;
      json_text(out << (first ? "" : ","), name)
          << ":{\"licenses\":" << quote->licenses
          << ",\"points\":" << quote->points << '}';
      first = false;
    }
    out << "},\"microsoftTracks\":{";
    first = true;
    for (const auto &[name, service] : services) {
      json_text(out << (first ? "" : ","), name) << ":[";
      const auto remaining =
          view.standard->service_tracks[static_cast<std::size_t>(service)];
      for (std::size_t slot = 0; slot < microsoft_service_track_size; ++slot) {
        const auto on_track = microsoft_service_track_size - slot;
        const auto quote = microsoft_build_quote(service, on_track).value();
        const auto extra_draws =
            service == ServiceType::deployment_server
                ? microsoft_extra_draws(slot + 1) - microsoft_extra_draws(slot)
                : 0;
        out << (slot ? "," : "")
            << "{\"placed\":" << (on_track > remaining ? "true" : "false")
            << ",\"points\":" << quote.points << ",\"draws\":" << extra_draws
            << '}';
      }
      out << ']';
      first = false;
    }
    out << '}';
  }
  out << ",\"moduleMarket\":[";
  for (std::size_t index = 0; index < module_index(Module::count); ++index) {
    const auto type = static_cast<Module>(index);
    json_text(out << (index ? "," : "") << "{\"name\":", module_name(type))
        << ",\"available\":" << view.module_market[index] << ",\"owners\":[";
    for (std::size_t player = 0; player < match->player_count(); ++player)
      out << (player ? "," : "") << view.compiled_modules[player][index];
    const auto worm_count =
        view.worm ? std::ranges::count_if(view.worm->modules,
                                          [type](const auto &module) {
                                            return module.type == type;
                                          })
                  : 0;
    out << "],\"wormInventory\":" << worm_count << '}';
  }
  json_text(out << "],\"map\":", map_name(view.map.kind));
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
        << (monopoly && !monopoly->score_retained ? "true" : "false");
    out << ",\"effects\":";
    write_cards(out, view.play_areas[index]);
    if (faction == Faction::microsoft)
      out << ",\"reserve\":" << view.standard->license_supply;
    if (faction == Faction::gnu && view.gnu)
      out << ",\"repoCount\":" << view.gnu->repo_size
          << ",\"maintainers\":" << view.gnu->maintainers;
    if (faction == Faction::virus && view.virus)
      out << ",\"samples\":" << view.virus->samples
          << ",\"processReserve\":" << view.virus->reserve;
    if (faction == Faction::gnu && view.gnu)
      out << ",\"processReserve\":" << view.gnu->reserve;
    if (faction == Faction::microsoft || faction == Faction::ibm)
      out << ",\"processReserve\":"
          << process_reserve(view.board, player, *faction);
    if (faction == Faction::worm && view.worm && view.worm->setup &&
        view.worm->pawn) {
      json_text(out << ",\"pawn\":", view.map.location_name(*view.worm->pawn));
      json_text(out << ",\"profile\":",
                worm_profile_name(view.worm->setup->profile));
    }
    out << '}';
  }
  out << "],\"hand\":";
  write_cards(out, view.hand);
  if (view.turn) {
    constexpr std::array phases{"Init", "Run", "Sync"};
    json_text(out << ",\"phase\":",
              phases[static_cast<unsigned>(view.turn->phase)])
        << ",\"actionsSpent\":" << view.turn->actions_spent
        << ",\"actionLimit\":" << view.turn->action_limit;
    const auto faction =
        view.standard ? view.standard->faction_for(view.active) : std::nullopt;
    const auto phase = view.turn->phase;
    std::string_view progress;
    if (faction == Faction::microsoft && view.turn->awaiting_licenses)
      progress = "Allocate Init licenses";
    if (faction == Faction::ibm && phase == Phase::run && view.ibm_queue &&
        !view.ibm_queue->running)
      progress = "Compile before running the queue";
    if (faction == Faction::gnu && phase == Phase::sync && view.gnu)
      progress = view.gnu->sync_drew ? "Clean up hand" : "Maintainer actions";
    if (faction == Faction::virus && phase == Phase::sync && view.virus)
      progress = view.virus->sync_drew ? "Clean up hand" : "Compile or draw";
    if (faction == Faction::worm && phase == Phase::init && view.worm)
      progress = view.worm->refresh_pending ? "Refresh modules"
                 : view.worm->hopped        ? "Hop complete"
                                            : "Choose a hop";
    if (!progress.empty())
      json_text(out << ",\"progress\":", progress);
    std::string_view step;
    if (phase == Phase::init) {
      switch (faction.value_or(Faction::microsoft)) {
      case Faction::microsoft:
        step = "licenses";
        break;
      case Faction::ibm:
        step = view.ibm_queue && !view.ibm_queue->cold_start_nodes.empty()
                   ? "cold-start"
                   : "submit";
        break;
      case Faction::gnu:
        step = "install";
        break;
      case Faction::worm:
        step = view.worm && view.worm->refresh_pending ? "refresh" : "hop";
        break;
      case Faction::virus:
        step = "raid";
        break;
      default:
        break;
      }
    } else if (phase == Phase::run) {
      if (faction == Faction::ibm && view.ibm_queue) {
        step = view.ibm_queue->choosing_operator ? "operator"
               : view.ibm_queue->running         ? "jobs"
                                                 : "compile";
      } else if (faction == Faction::microsoft &&
                 view.turn->actions_spent == 0 &&
                 view.turn->action_limit == 3) {
        step = "compile";
      } else {
        step = "run";
      }
    } else if (faction == Faction::gnu && view.gnu && !view.gnu->sync_drew) {
      step = "maintainers";
    } else if (faction == Faction::virus && view.virus &&
               !view.virus->sync_drew) {
      step = "compile";
    } else if (view.hand_sizes[seat_index(view.active)] > 5) {
      step = "discard";
    } else if (faction == Faction::worm && view.worm &&
               view.worm->trim_required) {
      step = "trim";
    } else {
      step = "draw";
    }
    json_text(out << ",\"step\":", step);
    if (faction == Faction::ibm && !compiled_this_turn &&
        ((phase == Phase::run && step != "compile") || phase == Phase::sync))
      out << ",\"skippedSteps\":[\"compile\"]";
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
  const auto response_at = [&](NodeId site, Seat seat, std::string_view step) {
    json_text(out << ",\"response\":{\"node\":", view.map.node(site).name)
        << ",\"responder\":" << number(seat);
    json_text(out << ",\"step\":", step) << '}';
  };
  if (view.battle)
    response_at(view.battle->node, view.battle->responder(),
                view.battle->window == BattleWindow::defender_interrupt
                    ? "Interrupt"
                    : "Counter");
  else if (view.before_roll)
    response_at(view.before_roll->node,
                view.before_roll->selected ? view.before_roll->selected->owner
                                           : view.active,
                "Before the roll");
  else if (view.battle_effects)
    response_at(view.battle_effects->node,
                view.battle_effects->responder.value_or(view.active),
                "Battle effects");
  else if (view.casualties)
    response_at(view.casualties->node, view.casualties->victim,
                "Choose losses");
  else if (view.storage_hub)
    response_at(view.storage_hub->from,
                view.storage_hub->responder.value_or(view.active),
                "Storage Hub");
  else if (view.retry_attack)
    response_at(view.retry_attack->node, view.retry_attack->attacker,
                "Retry attack");
  else if (view.restore && view.standard)
    response_at(
        view.restore->from,
        view.standard->seat_for(Faction::microsoft).value_or(view.active),
        "System Restore");
  else if (view.gnu && view.gnu->copyleft && view.gnu->copyleft_actor)
    response_at(*view.gnu->copyleft, *view.gnu->copyleft_actor, "Copyleft");
  else if (view.movement_effect) {
    if (const auto *site =
            std::get_if<NodeId>(&view.movement_effect->destination))
      response_at(*site, view.movement_effect->actor, "Movement follow-up");
  }
  if (view.draft) {
    out << ",\"draftSeat\":" << number(view.draft->seat);
    out << ",\"draftOrder\":[";
    const auto order = view.turn_order.participating();
    for (std::size_t i = order.size(); i > 0; --i)
      out << (i == order.size() ? "" : ",") << number(order[i - 1]);
    out << "]";
    const auto write_draft_card = [&](const DraftCard &card) {
      json_text(out << "{\"faction\":", faction_name(card.faction))
          << ",\"locked\":" << (card.locked ? "true" : "false");
      if (card.worm_profile)
        json_text(out << ",\"profile\":",
                  worm_profile_name(*card.worm_profile));
      out << ",\"cells\":[";
      for (std::size_t i = 0; i < card.cells.size(); ++i)
        json_text(out << (i ? "," : ""),
                  cell_profiles[static_cast<std::size_t>(card.cells[i])].name);
      out << "]}";
    };
    out << ",\"draft\":[";
    bool first = true;
    for (const auto &card : view.draft->pool) {
      if (!first)
        out << ',';
      first = false;
      write_draft_card(card);
    }
    out << ']';
    if (view.draft->pending_placement) {
      out << ",\"draftPlacement\":";
      write_draft_card(*view.draft->pending_placement);
    }
  }
  if (view.landmark_setup) {
    const auto [seat, kind] = *view.landmark_setup;
    out << ",\"landmarkSetup\":{\"seat\":" << number(seat);
    json_text(out << ",\"name\":", landmark_name(kind)) << '}';
  }
  if (view.standard && view.standard->waiting)
    out << ",\"placementSeat\":" << number(*view.standard->waiting);
  if (view.starting_hands_ready) {
    out << ",\"keepReady\":[";
    for (std::size_t i = 0; i < match->player_count(); ++i)
      out << (i ? "," : "")
          << ((*view.starting_hands_ready)[i] ? "true" : "false");
    out << ']';
  }
  out << ",\"wormProfiles\":[";
  bool first_profile = true;
  for (const auto profile : worm_profiles(view.worm_pack)) {
    if (std::ranges::any_of(view.worms, [profile](const auto &other) {
          return other && other->setup && other->setup->profile == profile;
        }))
      continue;
    json_text(out << (first_profile ? "" : ","), worm_profile_name(profile));
    first_profile = false;
  }
  out << ']';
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
  if (view.ibm_queue) {
    const auto &queue = *view.ibm_queue;
    out << ",\"ibm\":{\"running\":" << (queue.running ? "true" : "false");
    if (view.standard && view.standard->ibm)
      json_text(out << ",\"operator\":",
                operator_name(view.standard->ibm->system_operator));
    if (queue.next_column)
      json_text(out << ",\"next\":", job_name(*queue.next_column));
    if (last_job && last_job->job_column) {
      json_text(out << ",\"lastColumn\":", job_name(*last_job->job_column));
      out << ",\"lastIndex\":" << last_job->amount;
    }
    out << ",\"jobs\":[";
    bool first_job = true;
    for (std::size_t column = 0; column < queue.columns.size(); ++column) {
      const auto &jobs = queue.columns[column];
      for (std::size_t index = 0; index < jobs.size(); ++index) {
        const auto &job = jobs[index];
        json_text(out << (first_job ? "" : ",") << "{\"column\":",
                  job_name(static_cast<JobColumn>(column)));
        first_job = false;
        json_text(out << ",\"suit\":", job.suit)
            << ",\"index\":" << index + 1
            << ",\"done\":" << (job.ran ? "true" : "false") << '}';
      }
    }
    out << "]}";
  }
  if (view.casualties && view.casualties->victim == *actor) {
    constexpr std::array pieces{"slot1", "slot2",    "slot3",  "license",
                                "hq",    "adoption", "gateway"};
    out << ",\"lossCount\":" << view.casualties->count << ",\"lossChoices\":[";
    bool first_loss = true;
    for (const auto piece : view.casualties->options) {
      json_text(out << (first_loss ? "" : ","),
                pieces[static_cast<unsigned>(piece)]);
      first_loss = false;
    }
    out << ']';
  }
  if (view.gnu) {
    out << ",\"sources\":";
    write_cards(out, view.gnu->sources);
  }
  out << ",\"moduleChoices\":[";
  bool first_module = true;
  for (std::size_t index = 0;
       index < view.compiled_modules[seat_index(*actor)].size(); ++index) {
    if (view.compiled_modules[seat_index(*actor)][index] >
        view.exhausted_modules[seat_index(*actor)][index]) {
      json_text(out << (first_module ? "" : ","), std::to_string(index + 1));
      first_module = false;
    }
  }
  out << ']';
  if (view.worm) {
    out << ",\"wormModules\":" << view.worm->modules.size();
    out << ",\"wormTakeModules\":[";
    bool first = true;
    for (std::size_t index = 0; index < module_index(Module::count); ++index) {
      for (std::size_t player = 0; player < match->player_count(); ++player) {
        if (player == seat_index(*actor) ||
            !view.compiled_modules[player][index])
          continue;
        json_text(out << (first ? "" : ","), std::to_string(index + 1));
        first = false;
        break;
      }
    }
    out << ']';
    if (view.worm->setup)
      json_text(out << ",\"wormProfile\":",
                worm_profile_name(view.worm->setup->profile));
  }
  if (view.virus)
    out << ",\"samples\":" << view.virus->samples;
  out << ",\"effectChoices\":[";
  std::vector<CardId> visible_effects;
  for (const auto &card : view.play_areas[seat_index(*actor)])
    visible_effects.push_back(card.id);
  if (view.battle_effects && view.battle_effects->responder == *actor)
    visible_effects = view.battle_effects->available[seat_index(*actor)];
  if (view.before_roll && view.active == *actor)
    for (const auto &entry : view.before_roll->pending)
      visible_effects.push_back(entry.card);
  if (view.movement_effect && view.movement_effect->actor == *actor)
    visible_effects = view.movement_effect->cards;
  for (std::size_t index = 0; index < visible_effects.size(); ++index)
    out << (index ? "," : "") << visible_effects[index];
  out << ']';
  out << ",\"discard\":";
  write_cards(out, view.public_discards);
  out << ",\"monopolies\":";
  write_cards(out, view.available_monopolies);
  write_results(out, events, view.map);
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
