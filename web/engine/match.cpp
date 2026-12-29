#include "decks/cards.hpp"
#include "persistence/record.hpp"
#include "terminal/cli.hpp"
#include "terminal/commands.hpp"

#include <emscripten/emscripten.h>

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <vector>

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

template <typename Range, typename Write>
void json_list(std::ostream &out, const Range &items, Write write) {
  out << '[';
  bool first = true;
  for (const auto &item : items) {
    if (!first)
      out << ',';
    first = false;
    write(item);
  }
  out << ']';
}

void write_worms(std::ostream &out, const PlayerView &view) {
  out << ",\"worms\":[";
  for (std::size_t index = 0; index < view.turn_order.count; ++index) {
    if (index)
      out << ',';
    const auto &worm = view.worms[index];
    if (!worm || !worm->setup) {
      out << "null";
      continue;
    }
    json_text(out << "{\"profile\":", worm_profile_name(worm->setup->profile));
    if (worm->pawn)
      json_text(out << ",\"pawn\":", view.map.location_name(*worm->pawn));
    out << ",\"damage\":" << worm->damage_required
        << ",\"trim\":" << worm->trim_required << ",\"modules\":";
    json_list(out, worm->modules, [&](const WormModule &module) {
      json_text(out << "{\"name\":", module_name(module.type))
          << ",\"ready\":" << (module.ready ? "true" : "false")
          << ",\"damaged\":" << (module.damaged ? "true" : "false")
          << ",\"starting\":" << (module.starting_module ? "true" : "false")
          << '}';
    });
    constexpr std::array trust_names{"Neutral", "First aid", "Second aid",
                                     "Allied", "Hostile"};
    out << ",\"relationships\":";
    json_list(out, std::span{worm->relationships}.first(view.turn_order.count),
              [&](WormTrust trust) {
                json_text(out, trust_names[static_cast<std::size_t>(trust)]);
              });
    const auto write_subroutines = [&](const auto &cards) {
      json_list(out, cards, [&](const Subroutine &card) {
        json_text(out << "{\"name\":", card.name);
        json_text(out << ",\"suit\":", card.suit) << ",\"cost\":";
        json_list(out, card.cost,
                  [&](Module type) { json_text(out, module_name(type)); });
        out << '}';
      });
    };
    out << ",\"completed\":";
    write_subroutines(worm->completed);
    out << ",\"market\":";
    write_subroutines(worm->market);
    out << '}';
  }
  out << "],\"wormCatalog\":";
  json_list(out, worm_profiles(view.worm_pack), [&](WormProfile profile) {
    json_text(out << "{\"name\":", worm_profile_name(profile))
        << ",\"modules\":";
    json_list(out, worm_starting_modules(profile),
              [&](Module type) { json_text(out, module_name(type)); });
    out << '}';
  });
  if (view.host_module && view.host_module->responder == view.viewer) {
    out << ",\"hostOptions\":";
    json_list(out, view.host_module->options, [&](Module type) {
      out << "{\"id\":" << module_index(type) + 1;
      json_text(out << ",\"name\":", module_name(type)) << '}';
    });
  }
}

void write_expansions(std::ostream &out, const PlayerView &view) {
  const auto &map = view.map;
  const auto bool_text = [](bool value) { return value ? "true" : "false"; };
  const auto counts = [&](const auto &values) {
    json_list(out, values, [&](auto value) { out << value; });
  };
  if (view.virus && view.standard && view.standard->virus) {
    out << ",\"virusGarden\":{\"hosts\":";
    counts(view.virus->hosts);
    out << ",\"points\":";
    counts(virus_host_points);
    const auto target = virus_suit_name(view.virus->target);
    json_text(out << ",\"targetSuit\":", target);
    out << ",\"exposed\":" << bool_text(view.turn && view.virus->exposed)
        << ",\"matchingClearings\":";
    std::vector<std::string_view> matching;
    for (const auto &node : map.nodes)
      if (node.suit == target)
        matching.push_back(node.name);
    json_list(out, matching, [&](auto name) { json_text(out, name); });
    out << '}';
  }
  const auto nodes = [&](const auto &values) {
    json_list(out, values,
              [&](NodeId site) { json_text(out, map.node(site).name); });
  };
  const auto regions = [&](const auto &values) {
    json_list(out, values, [&](RegionId region) {
      json_text(out, map.location_name(region));
    });
  };
  const auto modules = [&](const auto &values) {
    json_list(out, values,
              [&](Module type) { json_text(out, module_name(type)); });
  };
  const auto cards = [&](const auto &ids) {
    std::vector<Card> definitions;
    for (const auto id : ids)
      definitions.push_back(card_by_id(id));
    write_cards(out, definitions);
  };
  if (view.aws) {
    const auto &aws = *view.aws;
    out << ",\"aws\":{\"cloud\":" << aws.cloud_processes
        << ",\"step\":" << static_cast<int>(aws.step) << ",\"quotas\":";
    counts(aws.quotas);
    out << ",\"revealed\":";
    cards(aws.revealed);
    out << ",\"outage\":[";
    for (std::size_t i = 0; i < aws.outage.size(); ++i)
      out << (i ? "," : "") << static_cast<std::size_t>(aws.outage[i]) + 1;
    out << "],\"catalog\":[";
    for (std::size_t i = 0; i < aws_catalog.size(); ++i) {
      const auto &service = aws_catalog[i];
      json_text(out << (i ? "," : "") << "{\"id\":" << i + 1 << ",\"name\":",
                service.name)
          << ",\"tier\":" << service.tier << ",\"reveals\":" << service.reveals
          << ",\"enabled\":" << bool_text(aws.enabled[i])
          << ",\"broken\":" << bool_text(aws.broken[i])
          << ",\"used\":" << bool_text(aws.used[i]) << '}';
    }
    out << ']';
    if (aws.follow_up)
      out << ",\"followUp\":{\"service\":"
          << static_cast<std::size_t>(aws.follow_up->service) + 1
          << ",\"battle\":" << bool_text(aws.follow_up->battle) << '}';
    out << '}';
  }
  if (view.att) {
    const auto &att = *view.att;
    out << ",\"att\":{\"prices\":";
    counts(att.prices);
    out << ",\"payments\":";
    counts(std::span{att.payments}.first(view.turn_order.count));
    out << ",\"balance\":";
    counts(std::span{att.balance}.first(view.turn_order.count));
    out << ",\"committed\":";
    counts(std::span{att.committed}.first(view.turn_order.count));
    out << ",\"exchangeSupply\":";
    counts(att.exchanges_left);
    out << ",\"hand\":";
    write_cards(out, att.hand);
    out << ",\"purchases\":" << att.purchases_left.value_or(0)
        << ",\"transit\":" << bool_text(att.transit)
        << ",\"lease\":" << bool_text(att.lease) << '}';
  }
  if (view.botnet) {
    const auto &botnet = *view.botnet;
    out << ",\"botnet\":{\"supply\":" << botnet.supply
        << ",\"step\":" << static_cast<int>(botnet.init);
    if (botnet.payload_supply) {
      out << ",\"ownSupply\":";
      counts(*botnet.payload_supply);
    }
    out << '}';
  }
  if (view.swarm) {
    const auto &swarm = *view.swarm;
    json_text(out << ",\"swarm\":{\"objective\":",
              swarm_objectives[static_cast<std::size_t>(swarm.objective)].name);
    out << ",\"command\":";
    modules(swarm.command);
    out << ",\"capacity\":";
    modules(swarm.capacity);
    out << ",\"pending\":";
    modules(swarm.pending_modules);
    out << ",\"growth\":";
    nodes(swarm.growth_sites);
    if (swarm.rolled_suit)
      json_text(out << ",\"roll\":", *swarm.rolled_suit);
    if (swarm.loot)
      out << ",\"loot\":" << number(*swarm.loot);
    if (swarm.orchestrator)
      json_text(out << ",\"orchestrator\":",
                map.node(*swarm.orchestrator).name);
    out << ",\"step\":" << static_cast<int>(swarm.step) << '}';
  }
  if (view.scale) {
    const auto &scale = *view.scale;
    out << ",\"scale\":{\"samples\":[";
    for (std::size_t i = 0; i < scale.samples.size(); ++i) {
      const auto &sample = scale.samples[i];
      json_text(out << (i ? "," : "") << "{\"id\":" << i + 1 << ",\"type\":",
                scale_sample_types[static_cast<std::size_t>(sample.type)]);
      if (sample.location)
        json_text(out << ",\"site\":", map.location_name(*sample.location));
      if (sample.value)
        out << ",\"value\":" << *sample.value;
      out << '}';
    }
    out << "],\"centers\":[";
    for (std::size_t i = 0; i < scale.centers.size(); ++i) {
      const auto &center = scale.centers[i];
      json_text(out << (i ? "," : "") << "{\"type\":",
                scale_sample_types[static_cast<std::size_t>(
                    scale_center_type(i, center.reverse))])
          << ",\"reverse\":" << bool_text(center.reverse);
      if (center.node)
        json_text(out << ",\"site\":", map.node(*center.node).name);
      out << '}';
    }
    out << "],\"workflow\":";
    json_list(out, scale.workflow, [&](const auto &column) {
      json_list(out, column, [&](const ScaleTask &task) {
        const auto *card = std::get_if<CardId>(&task.card);
        json_text(out << "{\"name\":",
                  card ? card_by_id(*card).face.name
                       : scale_starter_tasks[static_cast<std::size_t>(
                             std::get<ScaleColumn>(task.card))]);
        if (card)
          out << ",\"card\":" << *card;
        out << ",\"used\":" << bool_text(task.used) << '}';
      });
    });
    out << ",\"training\":";
    counts(scale.training);
    if (scale.workflow_column)
      out << ",\"column\":" << static_cast<int>(*scale.workflow_column);
    out << '}';
  }
  if (view.spacex) {
    const auto &space = *view.spacex;
    out << ",\"spacex\":{\"constellation\":";
    cards(space.constellation);
    out << ",\"retaliation\":";
    nodes(space.retaliation_sites);
    out << ",\"drawConstellation\":" << bool_text(space.draw_constellation);
    if (space.deployment)
      json_text(out << ",\"deployment\":", map.node(*space.deployment).name);
    out << '}';
  }
  if (view.crowdstrike) {
    const auto &crowd = *view.crowdstrike;
    out << ",\"crowdstrike\":{\"reserves\":" << crowd.reserves
        << ",\"review\":";
    cards(crowd.revealed);
    out << '}';
  }
  if (view.defense_support) {
    const auto &choice = *view.defense_support;
    out << ",\"defenseSupport\":{\"hits\":" << choice.hits
        << ",\"crowdstrike\":" << choice.crowdstrike
        << ",\"orbital\":" << choice.orbital << '}';
  }
  if (view.bears) {
    const auto &bears = *view.bears;
    out << ",\"bears\":{\"cells\":";
    json_list(out, bears.cells, [&](const BearsCell &cell) {
      const auto &rule = cell_profiles[static_cast<std::size_t>(cell.profile)];
      json_text(out << "{\"name\":", rule.name);
      json_text(out << ",\"ability\":", rule.ability);
      out << ",\"ready\":" << bool_text(cell.ready);
      if (cell.site)
        json_text(out << ",\"site\":", map.location_name(*cell.site));
      out << '}';
    });
    out << ",\"arsenal\":";
    json_list(out, bears.arsenal, [&](const ArsenalModule &module) {
      json_text(out << "{\"name\":", module_name(module.type))
          << ",\"ready\":" << bool_text(module.ready) << '}';
    });
    out << ",\"assets\":";
    json_list(out, bears.assets, [&](const BearsAsset &asset) {
      json_text(out << "{\"region\":", map.location_name(asset.region))
          << ",\"owner\":" << number(asset.owner) << '}';
    });
    out << ",\"operators\":";
    counts(std::span{bears.operators}.first(map.region_count()));
    out << ",\"capture\":";
    regions(bears.capture_regions);
    out << ",\"disperse\":";
    regions(bears.disperse_regions);
    if (bears.active)
      out << ",\"active\":" << *bears.active + 1;
    out << '}';
  }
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
      std::string_view kind, label;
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
      case EventKind::aws_connected:
        kind = "place";
        label = "Gateway opened";
        break;
      case EventKind::aws_cloud_departure:
        kind = "place";
        label = "Cloud redeployment";
        break;
      case EventKind::att_exchange_opened:
        kind = "place";
        label = "Exchange opened";
        break;
      case EventKind::botnet_planted:
        kind = "place";
        label = "Payload planted";
        break;
      case EventKind::botnet_flipped:
        kind = "place";
        label = "Payload activated";
        break;
      case EventKind::swarm_overload:
        kind = "place";
        label = "Overload placed";
        break;
      case EventKind::scale_deployed:
        kind = "place";
        label = "Labeling Center deployed";
        break;
      case EventKind::scale_extracted:
        kind = "place";
        label = "Sample extracted";
        break;
      case EventKind::orbit_station:
        kind = "place";
        label = "Station updated";
        break;
      case EventKind::orbit_deployed:
        kind = "place";
        label = "Deployment complete";
        break;
      case EventKind::crowd_endpoint:
        kind = "place";
        label = "Endpoint updated";
        break;
      case EventKind::bears_persistence:
        kind = "place";
        label = "Persistence established";
        break;
      case EventKind::bears_capture:
        kind = "place";
        label = "Asset captured";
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
      if (!label.empty())
        json_text(out << ",\"label\":", label);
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
    const bool headquarters = view.standard && view.standard->microsoft &&
                              !view.standard->headquarters_destroyed &&
                              view.standard->microsoft->headquarters == node.id;
    if (index)
      out << ',';
    json_text(out << "{\"id\":", node.name);
    json_text(out << ",\"suit\":", node.suit)
        << ",\"licenses\":"
        << (view.standard ? view.standard->licenses[index] : 0)
        << ",\"adopted\":"
        << (view.gnu && view.gnu->adopted[index] ? "true" : "false")
        << ",\"bricked\":" << (view.bricked_nodes[index] ? "true" : "false")
        << ",\"headquarters\":" << (headquarters ? "true" : "false")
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
    out << "],\"tokens\":[";
    bool first_token = true;
    const auto token = [&](std::string_view name, Faction faction) {
      json_text(out << (first_token ? "" : ",") << "{\"name\":", name);
      json_text(out << ",\"faction\":", faction_name(faction)) << '}';
      first_token = false;
    };
    if (headquarters)
      token("Microsoft HQ token", Faction::microsoft);
    if (view.aws && view.aws->gateways[index])
      token("Gateway", Faction::aws);
    if (view.att && view.att->exchanges[index])
      token("Exchange", Faction::att);
    if (view.botnet && view.botnet->payloads[index]) {
      const auto &payload = *view.botnet->payloads[index];
      token(
          payload.payload
              ? botnet_payload_names[static_cast<std::size_t>(*payload.payload)]
              : "Face-down Payload",
          Faction::botnet);
    }
    if (view.swarm) {
      if (view.swarm->orchestrator == node.id)
        token("Orchestrator", Faction::swarm);
      if (view.swarm->overloads[index])
        token("Overload", Faction::swarm);
    }
    if (view.scale)
      for (const auto &sample : view.scale->samples)
        if (sample.location == CampusLocation{node.id})
          token(scale_sample_types[static_cast<std::size_t>(sample.type)],
                Faction::scale);
    const auto station = map.stations[index];
    if (station != GroundStation::none)
      token(station == GroundStation::starlink ? "StarLink" : "StarShield",
            Faction::spacex);
    if (view.crowdstrike &&
        view.crowdstrike->endpoints[index] != EndpointMode::none)
      token(view.crowdstrike->endpoints[index] == EndpointMode::detection
                ? "Detection Endpoint"
                : "Prevention Endpoint",
            Faction::crowdstrike);
    if (view.bears) {
      if (view.bears->persistence[index])
        token("Persistence", Faction::bears);
      for (const auto &cell : view.bears->cells)
        if (cell.site == CampusLocation{node.id})
          token(cell_profiles[static_cast<std::size_t>(cell.profile)].name,
                Faction::bears);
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
    const auto inventory = [type](const auto &worm) {
      return worm ? std::ranges::count_if(
                        worm->modules,
                        [type](const auto &item) { return item.type == type; })
                  : 0;
    };
    out << "],\"wormInventory\":" << inventory(view.worm)
        << ",\"wormInventories\":";
    json_list(out, std::span{view.worms}.first(view.turn_order.count),
              [&](const auto &worm) { out << inventory(worm); });
    out << '}';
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
    if (const auto &worm = view.worms[index]; worm && worm->setup) {
      if (worm->pawn)
        json_text(out << ",\"pawn\":", view.map.location_name(*worm->pawn));
      json_text(out << ",\"profile\":",
                worm_profile_name(worm->setup->profile));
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
    const auto &active_worm = view.worms[seat_index(view.active)];
    if (active_worm && phase == Phase::init && active_worm->setup)
      progress = active_worm->refresh_pending ? "Refresh modules"
                 : active_worm->hopped        ? "Hop complete"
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
      case Faction::worm_two:
        step = active_worm && active_worm->refresh_pending ? "refresh" : "hop";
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
    } else if (active_worm && active_worm->trim_required) {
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
  const auto response_at = [&](std::optional<NodeId> site, Seat seat,
                               std::string_view step) {
    out << ",\"response\":{\"responder\":" << number(seat);
    if (site)
      json_text(out << ",\"node\":", view.map.node(*site).name);
    json_text(out << ",\"step\":", step) << '}';
  };
  if (view.bears && view.bears->choosing_battle_ability)
    response_at({}, *view.standard->seat_for(Faction::bears), "Cell ability");
  else if (view.bears && view.bears->disperse_responder)
    response_at({}, *view.bears->disperse_responder, "Disperse");
  else if (view.bears && !view.bears->capture_regions.empty())
    response_at({}, *view.standard->seat_for(Faction::bears), "Capture");
  else if (view.bears && view.bears->release)
    response_at({}, *view.bears->release, "Asset recovery");
  else if (view.crowdstrike && view.crowdstrike->exception)
    response_at(view.crowdstrike->exception,
                *view.standard->seat_for(Faction::crowdstrike), "Exception");
  else if (view.defense_support)
    response_at(view.defense_support->node, view.defense_support->defender,
                "Choose defense losses");
  else if (view.scale && view.scale->bounty_responder)
    response_at({}, *view.scale->bounty_responder, "Bounty");
  else if (view.swarm_fault_responder)
    response_at({}, *view.swarm_fault_responder, "Fault Tolerance");
  else if (view.exchange_giver)
    response_at({}, *view.exchange_giver, "Peer-to-Peer Exchange");
  else if (view.aws && !view.aws->outage.empty())
    response_at({}, *view.standard->seat_for(Faction::aws), "Service outage");
  else if (view.storage_hub)
    response_at(view.storage_hub->from,
                view.storage_hub->responder.value_or(view.active),
                "Storage Hub");
  else if (view.gnu && !view.gnu->response_choices.empty()) {
    if (view.gnu->response_choices.size() > 1)
      response_at({}, view.active, "Choose next GNU response");
    else if (view.gnu->response_choices.front() == GnuResponse::repo)
      response_at({}, *view.standard->seat_for(Faction::gnu), "Trim the Repo");
    else if (view.gnu->response_choices.front() == GnuResponse::copyleft)
      response_at(view.gnu->copyleft, *view.gnu->copyleft_actor, "Copyleft");
    else
      response_at(view.restore->from,
                  *view.standard->seat_for(Faction::microsoft),
                  "System Restore");
  } else if (view.worm_battle) {
    const auto &choice = *view.worm_battle;
    out << ",\"battleWorm\":" << number(choice.worm);
    if (choice.rolls)
      out << ",\"wormBattleRolls\":[" << (*choice.rolls)[0] << ','
          << (*choice.rolls)[1] << ']';
    const auto &worm = view.worms[seat_index(choice.worm)];
    const auto *node =
        worm && worm->pawn ? std::get_if<NodeId>(&*worm->pawn) : nullptr;
    response_at(node ? std::optional{*node} : std::nullopt, choice.responder,
                choice.ability == WormBattleAbility::protector
                    ? "Protector"
                    : "Swift Strike");
  } else if (view.host_module)
    response_at(view.host_module->node, view.host_module->responder,
                "Abandoned host");
  else if (view.worm_damage_responder)
    response_at({}, *view.worm_damage_responder, "Choose module damage");
  else if (view.battle)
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
  else if (view.retry_attack)
    response_at(view.retry_attack->node, view.retry_attack->attacker,
                "Retry attack");
  else if (view.restore && view.standard)
    response_at(
        view.restore->from,
        view.standard->seat_for(Faction::microsoft).value_or(view.active),
        "System Restore");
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
  write_expansions(out, view);
  write_worms(out, view);
  if (view.downlink_card)
    out << ",\"downlinkCard\":" << *view.downlink_card;
  if (!view.onboard_suits.empty()) {
    out << ",\"onboardSuits\":";
    json_list(out, view.onboard_suits,
              [&](auto suit) { json_text(out, suit); });
  }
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
