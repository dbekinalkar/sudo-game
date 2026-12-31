#include "cli.hpp"

#ifdef SUDO_GAME_TERMINAL
#include "tui.hpp"
#endif

#include <algorithm>
#include <charconv>
#include <iostream>
#include <sstream>
#include <type_traits>

namespace sudo_game {
namespace {

std::size_t seat_number(Seat seat) {
  return seat_index(seat) + 1;
}

void write_seat_labels(std::ostream &out, std::size_t players) {
  for (std::size_t index = 0; index < players; ++index)
    out << (index ? " / " : "") << "seat " << index + 1;
}

void write_counts(std::ostream &out, const SeatCounts &counts,
                  std::size_t players, std::string_view separator = " / ") {
  for (std::size_t index = 0; index < players; ++index)
    out << (index ? separator : "") << counts[index];
}

constexpr std::array<std::string_view, 16 + scale_sample_count> casualty_names{
    "slot1",       "slot2",    "slot3",    "license",  "hq",      "adoption",
    "gateway",     "exchange", "payload",  "overload", "sample1", "sample2",
    "sample3",     "sample4",  "sample5",  "sample6",  "sample7", "sample8",
    "sample9",     "sample10", "sample11", "sample12", "station", "endpoint",
    "persistence", "cell1",    "cell2",    "cell3"};

constexpr std::array<std::string_view, 3> gnu_response_names{
    "restore", "copyleft", "repo"};

constexpr std::array<std::string_view, 4> column_names{"recruit", "move",
                                                       "battle", "build"};

std::string_view phase_name(Phase phase) {
  constexpr std::array<std::string_view, 3> names{"Init", "Run", "Sync"};
  return names.at(static_cast<std::size_t>(phase));
}

void write_card(std::ostream &out, const CardFace &card) {
  out << card.name << " (" << card.suit << ')';
}

std::string render_view(const PlayerView &view) {
  std::ostringstream out;
  out << "Seat " << seat_number(view.viewer) << " | Turn: seat "
      << seat_number(view.active) << " | Revision: " << view.revision << '\n';
  if (view.standard) {
    const auto &setup = *view.standard;
    auto restoring = view.restore ? view.restore->count : 0;
    const auto microsoft = setup.seat_for(Faction::microsoft);
    if (view.storage_hub && microsoft)
      restoring += view.storage_hub->counts[seat_index(*microsoft)];
    for (const auto &pending : view.restore_order)
      restoring += pending.count;
    const auto players = view.turn_order.count;
    out << "Process reserves (";
    for (std::size_t index = 0; index < players; ++index) {
      const auto faction = setup.factions[index];
      out << (index ? " / " : "")
          << (faction ? faction_name(*faction) : "Unassigned");
    }
    out << "): ";
    for (std::size_t index = 0; index < players; ++index) {
      std::size_t carrier_held = 0;
      if (view.att) {
        carrier_held = view.att->payments[index] + view.att->balance[index] +
                       view.att->committed[index];
        for (const auto &track : view.att->allocations)
          carrier_held += std::ranges::count(track, static_cast<Seat>(index));
      }
      const auto seat = static_cast<Seat>(index);
      const auto faction = setup.factions[index];
      out << (index ? " / " : "");
      if (!faction) {
        out << '-';
        continue;
      }
      switch (*faction) {
      case Faction::gnu:
        out << view.gnu->reserve;
        break;
      case Faction::aws: {
        auto available =
            20 - view.aws->cloud_processes - view.crash_dump_processes[index];
        for (const auto &node : view.board)
          available -= node.processes[index];
        out << available - carrier_held;
        break;
      }
      case Faction::count:
      case Faction::worm_two:
      case Faction::worm:
        out << '-';
        break;
      case Faction::virus:
        out << view.virus->reserve;
        break;
      case Faction::ibm:
      case Faction::microsoft:
      case Faction::att:
      case Faction::botnet:
      case Faction::swarm:
      case Faction::scale:
      case Faction::spacex:
      case Faction::crowdstrike:
      case Faction::bears:
        out << process_reserve(view.board, seat, *faction) -
                   view.crash_dump_processes[index] - carrier_held -
                   (view.bears ? std::ranges::count(view.bears->assets, seat,
                                                    &BearsAsset::owner)
                               : 0) -
                   (faction == Faction::crowdstrike ? view.crowdstrike->reserves
                                                    : 0) -
                   (faction == Faction::bears
                        ? std::accumulate(view.bears->operators.begin(),
                                          view.bears->operators.end(),
                                          std::size_t{})
                        : 0) -
                   (faction == Faction::microsoft ? restoring : 0);
        break;
      }
    }
    out << '\n';
    if (std::ranges::any_of(view.crash_dump_processes,
                            [](std::size_t count) { return count != 0; })) {
      out << "Crash Dumps (processes by seat): ";
      write_counts(out, view.crash_dump_processes, players);
      out << '\n';
    }
    if (view.draft && !view.draft->pending_placement) {
      out << "Advanced draft | Seat " << seat_number(view.draft->seat)
          << " chooses with draft FACTION\n";
      for (const auto &card : view.draft->pool) {
        out << "  " << faction_name(card.faction);
        if (card.worm_profile)
          out << " (" << worm_profile_name(*card.worm_profile) << ')';
        if (card.locked)
          out << " | locked until a militant is chosen";
        out << '\n';
      }
    } else if (setup.waiting && !view.landmark_setup) {
      const auto faction = setup.faction_for(*setup.waiting).value();
      out << (view.draft ? "Advanced placement" : "Standard setup")
          << " | Waiting for seat " << seat_number(*setup.waiting) << " ("
          << faction_name(faction) << ")\n";
      if (view.viewer == setup.waiting) {
        switch (faction) {
        case Faction::microsoft:
          out << (view.draft
                      ? "Choose three connected homelands. The HQ must be "
                        "in one of them.\n"
                      : "Choose a corner HQ and its service locations.\n")
              << "Use setup-microsoft HQ LICENSE BUILD UPDATE.\n";
          break;
        case Faction::ibm:
          out << (view.draft ? "Choose an edge homeland. "
                             : "Choose an open corner. ")
              << "Use setup-ibm NODE OPERATOR.\n";
          break;
        case Faction::gnu:
          out << "Enter setup-gnu to draw the starting Repo.\n";
          break;
        case Faction::worm_two:
        case Faction::worm:
          out << "Choose setup-worm "
              << (view.draft ? worm_profile_name(
                                   *view.draft->pending_placement->worm_profile)
                             : "PROFILE")
              << " REGION. Profiles:";
          for (const auto profile : worm_profiles(view.worm_pack))
            out << ' ' << worm_profile_name(profile);
          out << '\n';
          break;
        case Faction::bears:
          out << "Use setup-bears PROFILE REGION PROFILE REGION PROFILE "
                 "REGION.\n";
          if (view.draft) {
            out << "Choose three dealt profiles:";
            for (const auto profile : view.draft->pending_placement->cells)
              out << ' '
                  << cell_profiles[static_cast<std::size_t>(profile)].name;
            out << '\n';
          }
          break;
        case Faction::crowdstrike:
          out << "Use setup-crowdstrike HOME POST to place six processes.\n";
          break;
        case Faction::spacex:
          out << "Use setup-spacex NODE to place the first StarLink ground "
                 "station.\n";
          break;
        case Faction::scale:
          out << "Use setup-scale HOME EDGE_NODE for the two Scale AI "
                 "garrisons.\n";
          break;
        case Faction::swarm:
          out << "Use setup-swarm NODE to place the Orchestrator and GPU "
                 "Cluster.\n";
          break;
        case Faction::botnet:
          out << "Use setup-botnet COMPUTE STORAGE NETWORK"
              << (view.draft ? " HOMELAND PAYLOAD" : "") << ".\n";
          break;
        case Faction::att:
          out << "Use setup-att NODE NODE NODE NODE DATA TRANSIT LEASE "
                 "with backbone nodes and prices from 1 to 4.\n";
          break;
        case Faction::aws:
          out << "Choose setup-aws NODE for the first Gateway.";
          if (view.draft)
            out << " Append one distinct adjacent node for each extra process "
                   "after dividing five evenly among eligible neighbors.";
          out << '\n';
          break;
        case Faction::count:
          break;
        case Faction::virus:
          out << "Choose setup-virus NODE Compute|Storage|Network.\n";
          break;
        }
      }
    }
    if (setup.ibm) {
      out << "IBM operator: " << operator_name(setup.ibm->system_operator)
          << " | Root jobs: " << job_name(setup.system_jobs[0]) << ", "
          << job_name(setup.system_jobs[1]) << '\n';
    }
  }
  if (view.landmark_setup) {
    const auto [placer, kind] = *view.landmark_setup;
    out << "Seat " << seat_number(placer) << " places " << landmark_name(kind)
        << " with place-landmark NODE.\n";
  }
  if (view.starting_hands_ready) {
    if (!(*view.starting_hands_ready)[seat_index(view.viewer)])
      out << "Keep three cards with keep CARD_ID CARD_ID CARD_ID.\n";
    else
      out << "Starting hand selected. Waiting for the remaining seats.\n";
  }
  out << "Score (";
  write_seat_labels(out, view.turn_order.count);
  out << "): ";
  for (std::size_t index = 0; index < view.turn_order.count; ++index) {
    const auto &monopoly = view.active_monopolies[index];
    out << (index ? " / " : "");
    if (monopoly && !monopoly->score_retained)
      out << '-';
    else
      out << view.scores[index];
  }
  out << '\n';
  if (view.winner) {
    out << "Seat " << seat_number(*view.winner) << " won.\n";
    if (view.coalition_winner)
      out << "Seat " << seat_number(*view.coalition_winner)
          << " shares the victory through a coalition.\n";
  }
  for (const auto seat : view.turn_order.participating()) {
    const auto &monopoly = view.active_monopolies[seat_index(seat)];
    if (!monopoly)
      continue;
    out << "Seat " << seat_number(seat) << " activated "
        << card_by_id(monopoly->card).face.name;
    if (monopoly->coalition_partner)
      out << " with seat " << seat_number(*monopoly->coalition_partner);
    if (!monopoly->score_retained)
      out << " | Score marker removed";
    out << '\n';
  }
  if (view.turn) {
    out << "Phase: " << phase_name(view.turn->phase);
    if (view.turn->phase == Phase::run &&
        view.standard->faction_for(view.active) == Faction::microsoft) {
      out << " | Actions: " << view.turn->actions_spent << " / "
          << view.turn->action_limit;
    }
    out << '\n';
    if (view.turn->phase_offer) {
      const auto &area = view.play_areas[seat_index(view.active)];
      const auto offered = std::ranges::find_if(area, [&](const Card &card) {
        return card.effect && card.effect->effect == *view.turn->phase_offer;
      });
      if (offered != area.end()) {
        out << "Effect prompt: " << offered->face.name << " | ";
        switch (*view.turn->phase_offer) {
        case Effect::privilege_claim:
          out << "claim-monopoly CARD_ID [activate]\n";
          break;
        case Effect::build_automation:
          out << "compile CARD_ID with no compilation nodes, "
                 "or end to reveal if you cannot compile.\n";
          break;
        case Effect::remote_orchestration:
          out << "orchestrate PAYMENT_ID NODE ATTACKER_SEAT, or end if no "
                 "battle is possible.\n";
          break;
        case Effect::batch_processing:
          out << (worm_faction(view.standard->faction_for(view.viewer)) &&
                          view.worm
                      ? "batch worm NODE\n"
                      : "batch FROM TO COUNT\n");
          break;
        case Effect::zero_day:
        case Effect::data_broker:
        case Effect::interrupt_handler:
          out << "effect-cards " << offered->id << " CARD_ID ...";
          break;
        case Effect::process_migration:
        case Effect::virtual_lan:
          out << "use " << offered->id << " FROM TO COUNT";
          break;
        case Effect::cron_job:
          out << "use " << offered->id << " NODE";
          break;
        default:
          out << "use " << offered->id;
          break;
        }
        if (*view.turn->phase_offer != Effect::build_automation &&
            *view.turn->phase_offer != Effect::remote_orchestration &&
            *view.turn->phase_offer != Effect::batch_processing)
          out << " or end to pass.\n";
      }
    }
    if (!view.turn->phase_offer && !view.turn->init_effects.empty() &&
        !view.battle && !view.casualties && !view.before_roll &&
        !view.battle_effects && !view.restore && !view.storage_hub &&
        (!view.gnu || view.gnu->response_choices.empty())) {
      out << "Choose the next Init effect with init-order CARD_ID:";
      for (const auto card : view.turn->init_effects)
        out << ' ' << card << '=' << card_by_id(card).face.name;
      out << '\n';
    }
    if (view.turn->awaiting_licenses)
      out << "Choose Init license locations with licenses NODE [NODE ...].\n";
  }
  if (view.ibm_queue &&
      view.standard->faction_for(view.active) == Faction::ibm) {
    const auto &queue = *view.ibm_queue;
    if (queue.choosing_operator) {
      out << "System ABEND | Choose an operator:";
      for (std::size_t index = 0; index < queue.operators.size(); ++index)
        if (queue.operators[index])
          out << ' ' << operator_name(static_cast<IbmOperator>(index));
      out << '\n';
    } else if (queue.running && queue.next_column) {
      out << "Next IBM column: " << job_name(*queue.next_column) << '\n';
    }
    if (!queue.cold_start_nodes.empty()) {
      out << "Cold Start choices:";
      for (const auto node : queue.cold_start_nodes)
        out << ' ' << view.map.node(node).name;
      out << '\n';
    }
  }
  if (view.gnu) {
    out << "GNU Repo: " << view.gnu->repo_size << " Source card(s)\n";
    out << "GNU Maintainers: " << view.gnu->maintainers << '\n';
    if (view.gnu->response_choices.size() > 1) {
      out << "Seat " << seat_number(view.active)
          << " orders simultaneous effects with gnu-order:";
      for (const auto choice : view.gnu->response_choices)
        out << ' ' << gnu_response_names[static_cast<std::size_t>(choice)];
      out << '\n';
    } else if (view.gnu->response_choices ==
               std::vector{GnuResponse::copyleft}) {
      out << "Copyleft at " << view.map.node(*view.gnu->copyleft).name
          << " | Seat " << seat_number(*view.gnu->copyleft_actor)
          << " enters copyleft CARD_ID or copyleft reveal.\n";
    } else if (view.gnu->response_choices == std::vector{GnuResponse::repo}) {
      out << "GNU must discard " << view.gnu->trim_repo_count
          << " Source card(s) using trim-repo CARD_ID ...\n";
    }
    for (const auto &source : view.gnu->sources) {
      out << "  " << source.id << "  ";
      write_card(out, source.face);
      out << '\n';
    }
    if (view.standard->faction_for(view.active) == Faction::gnu && view.turn &&
        view.turn->phase == Phase::sync) {
      if (!view.gnu->sync_drew)
        out << "GNU Sync actions: " << view.turn->actions_spent << " / "
            << view.gnu->maintainers << " | end to draw\n";
      else
        out << "GNU Sync draw complete.\n";
    }
  }
  if (view.virus && view.standard->virus) {
    const auto &virus = *view.virus;
    out << "Virus target: " << virus_suit_name(virus.target)
        << (virus.exposed ? " (Exposed)" : "")
        << " | Samples: " << virus.samples << '\n';
    out << "Virus Log (" << virus.log.size() << "):";
    for (const auto &card : virus.log)
      out << ' ' << card.id << ' ' << card.face.name;
    out << '\n';
    if (!virus.revealed.empty()) {
      out << "Revealed:";
      for (const auto &card : virus.revealed)
        out << ' ' << card.id << ' ' << card.face.name;
      out << '\n';
    }
  }
  if (view.bears) {
    const auto &bears = *view.bears;
    out << "Dancing Bears Cells\n";
    for (std::size_t i = 0; i < bears.cells.size(); ++i) {
      const auto &cell = bears.cells[i];
      const auto &profile =
          cell_profiles[static_cast<std::size_t>(cell.profile)];
      out << i + 1 << ' ' << profile.name << " | "
          << (bears.active == i ? "Active"
              : cell.ready      ? "Ready"
                                : "Retired");
      if (cell.site)
        out << " | " << view.map.location_name(*cell.site);
      else
        out << " | Off map";
      out << " | " << profile.ability << '\n';
    }
    out << "Arsenal";
    for (std::size_t i = 0; i < bears.arsenal.size(); ++i)
      out << " | " << i + 1 << ' ' << module_name(bears.arsenal[i].type)
          << (bears.arsenal[i].ready ? "" : " exhausted");
    out << "\nOff-grid Operators";
    for (std::size_t i = 0; i < view.map.region_count(); ++i)
      if (bears.operators[i])
        out << " | " << view.map.location_name(static_cast<RegionId>(i)) << ' '
            << bears.operators[i];
    out << "\nAssets";
    for (const auto &asset : bears.assets)
      out << " | " << faction_name(*view.standard->faction_for(asset.owner))
          << " at " << view.map.location_name(asset.region);
    out << '\n';
  }
  if (view.crowdstrike) {
    const auto &crowd = *view.crowdstrike;
    out << "CrowdStrike Reserves: " << crowd.reserves << "/4\n";
    out << "Endpoints";
    for (const auto &node : view.map.nodes) {
      const auto endpoint = crowd.endpoints[node_index(node.id)];
      if (endpoint != EndpointMode::none)
        out << " | " << node.name << ' '
            << (endpoint == EndpointMode::detection ? "Detection"
                                                    : "Prevention");
    }
    out << "\nRevealed cards";
    for (const auto id : crowd.revealed)
      out << " | " << id << ' ' << card_by_id(id).face.name;
    out << '\n';
  }
  if (view.spacex) {
    out << "SpaceX ground stations";
    for (const auto &node : view.map.nodes) {
      const auto station = view.map.stations[node_index(node.id)];
      if (station != GroundStation::none)
        out << " | " << node.name << ' '
            << (station == GroundStation::starlink ? "StarLink" : "StarShield");
    }
    out << "\nConstellation (" << view.spacex->constellation.size() << ')';
    for (auto id = view.spacex->constellation.rbegin();
         id != view.spacex->constellation.rend(); ++id)
      out << " | " << *id << ' ' << card_by_id(*id).face.name;
    out << "\nNext draw: "
        << (view.spacex->draw_constellation ? "Constellation if available"
                                            : "Deck")
        << '\n';
  }
  if (view.scale) {
    const auto &scale = *view.scale;
    out << "Scale AI Workflow\n";
    for (std::size_t column = 0; column < scale.workflow.size(); ++column) {
      out << scale_columns[column];
      const auto &tasks = scale.workflow[column];
      for (std::size_t i = 0; i < tasks.size(); ++i) {
        out << " | " << i + 1 << ' ';
        if (const auto *card = std::get_if<CardId>(&tasks[i].card)) {
          const auto definition = card_by_id(*card);
          out << definition.face.name << " (" << definition.face.suit << ')';
        } else {
          out << scale_starter_tasks[static_cast<std::size_t>(
                     std::get<ScaleColumn>(tasks[i].card))]
              << " (Root)";
        }
        if (tasks[i].used)
          out << " used";
      }
      out << '\n';
    }
    out << "Labeling Centers";
    for (std::size_t i = 0; i < scale.centers.size(); ++i) {
      const auto &center = scale.centers[i];
      out << " | " << i + 1 << ' ';
      if (center.node)
        out << scale_sample_types[static_cast<std::size_t>(
                   scale_center_type(i, center.reverse))]
            << " at " << view.map.node(*center.node).name;
      else
        out << scale_sample_types[i] << '/' << scale_sample_types[(i + 1) % 3]
            << " in supply";
    }
    out << "\nTraining Sets";
    for (std::size_t i = 0; i < scale.training.size(); ++i)
      out << " | " << scale_sample_types[i] << ' ' << scale.training[i] << "/4";
    out << "\nData Samples\n";
    for (std::size_t i = 0; i < scale.samples.size(); ++i) {
      const auto &sample = scale.samples[i];
      if (!sample.location)
        continue;
      out << i + 1 << ' '
          << scale_sample_types[static_cast<std::size_t>(sample.type)] << " at "
          << view.map.location_name(*sample.location);
      if (sample.value)
        out << " | Value " << *sample.value;
      out << '\n';
    }
  }
  if (view.swarm) {
    const auto &swarm = *view.swarm;
    out << "AI Swarm Objective: "
        << swarm_objectives[static_cast<std::size_t>(swarm.objective)].name
        << "\nOrchestrator: "
        << (swarm.orchestrator ? view.map.node(*swarm.orchestrator).name
                               : "Off map");
    if (swarm.rolled_suit)
      out << " | Last Overload roll: " << *swarm.rolled_suit;
    out << "\nCommand " << swarm_track_level(swarm.command.size());
    for (const auto module : swarm.command)
      out << " | " << module_name(module);
    out << "\nCapacity " << swarm_track_level(swarm.capacity.size());
    for (const auto module : swarm.capacity)
      out << " | " << module_name(module);
    out << '\n';
  }
  if (view.botnet) {
    out << "Botnet Payloads in supply: " << view.botnet->supply << '\n';
    if (view.botnet->payload_supply) {
      for (std::size_t i = 0; i < botnet_payload_names.size(); ++i)
        out << botnet_payload_names[i] << ' '
            << (*view.botnet->payload_supply)[i] << "  ";
      out << '\n';
    }
    for (const auto &node : view.map.nodes) {
      const auto &token = view.botnet->payloads[node_index(node.id)];
      if (!token)
        continue;
      out << node.name << " | " << (token->face_up ? "Face up" : "Face down");
      if (token->payload)
        out << " | "
            << botnet_payload_names[static_cast<std::size_t>(*token->payload)];
      out << (token->activated ? " | Used" : "") << '\n';
    }
  }
  if (view.att) {
    const auto &carrier = *view.att;
    out << "AT&T prices";
    for (std::size_t i = 0; i < carrier.prices.size(); ++i)
      out << " | " << att_service_names[i] << ' ' << carrier.prices[i];
    out << "\nCredits by owner | Balance ";
    write_counts(out, carrier.balance, view.turn_order.count);
    out << " | Payments ";
    write_counts(out, carrier.payments, view.turn_order.count);
    out << " | Committed ";
    write_counts(out, carrier.committed, view.turn_order.count);
    out << "\nExchange tracks";
    for (std::size_t i = 0; i < att_exchange_suits.size(); ++i)
      out << " | " << att_exchange_suits[i] << ' ' << carrier.exchanges_left[i]
          << " left, " << carrier.allocations[i].size() << " allocated";
    out << "\nExchanges:";
    for (const auto &node : view.map.nodes)
      if (carrier.exchanges[node_index(node.id)])
        out << ' ' << node.name;
    out << "\nAT&T public hand:";
    for (const auto &card : carrier.hand)
      out << " | " << card.id << ' ' << card.face.name << " (" << card.face.suit
          << ')';
    out << '\n';
  }
  if (view.aws) {
    out << "AWS Private Cloud: " << view.aws->cloud_processes
        << " processes | Gateways:";
    for (const auto &node : view.map.nodes)
      if (view.aws->gateways[node_index(node.id)])
        out << ' ' << node.name;
    out << "\nAWS Catalog\n";
    for (std::size_t i = 0; i < aws_catalog.size(); ++i) {
      const auto &entry = aws_catalog[i];
      out << i + 1 << ". " << entry.name << " | Tier " << entry.tier << " | "
          << (view.aws->enabled[i] ? "Enabled"
                                   : "Reveal " + std::to_string(entry.reveals))
          << (view.aws->enabled[i] && view.aws->used[i] ? " (used)" : "")
          << '\n';
    }
    if (!view.aws->revealed.empty()) {
      out << "AWS revealed:";
      for (const auto card : view.aws->revealed)
        out << ' ' << card << ' ' << card_by_id(card).face.name;
      out << '\n';
    }
  }
  if (view.worm_battle && view.worm_battle->rolls) {
    const auto rolls = *view.worm_battle->rolls;
    out << "Battle rolls " << rolls[0] << " attack, " << rolls[1]
        << " defense.\n";
  }
  if (view.host_module && !view.host_module->options.empty()) {
    out << "Host choices at " << view.map.node(view.host_module->node).name
        << ':';
    for (const auto type : view.host_module->options)
      out << "  " << module_index(type) + 1 << ' ' << module_name(type);
    out << '\n';
  }
  for (const auto seat : view.turn_order.participating()) {
    const auto &instance = view.worms[seat_index(seat)];
    if (!instance || !instance->setup)
      continue;
    const auto &worm = *instance;
    out << faction_name(*view.standard->faction_for(seat)) << " ("
        << worm_profile_name(worm.setup->profile) << ") at "
        << view.map.location_name(*worm.pawn) << '\n';
    constexpr std::array trust{"Neutral", "First", "Second", "Allied",
                               "Hostile"};
    for (const auto rival : view.turn_order.participating()) {
      const auto faction = view.standard->faction_for(rival);
      if (faction && rival != seat)
        out << "  " << faction_name(*faction) << " trust "
            << trust.at(static_cast<std::size_t>(
                   worm.relationships[seat_index(rival)]))
            << '\n';
    }
    for (std::size_t index = 0; index < worm.modules.size(); ++index) {
      const auto &module = worm.modules[index];
      out << "  " << index + 1 << "  " << module_name(module.type)
          << (module.damaged ? " (damaged)"
              : module.ready ? ""
                             : " (exhausted)")
          << '\n';
    }
    if (worm.refresh_pending)
      out << "Use refresh INDEX ... to flip exhausted modules.\n";
    if (worm.damage_required)
      out << "Worm uses worm-damage INDEX ... to damage "
          << worm.damage_required << " module(s).\n";
    if (worm.trim_required)
      out << "Use trim-worm INDEX ... to remove " << worm.trim_required
          << " module(s) outside the tracks.\n";
  }
  if (view.battle) {
    const auto &prompt = *view.battle;
    out << "Battle at " << view.map.node(prompt.node).name
        << " | Waiting for seat " << seat_number(prompt.responder())
        << (prompt.window == BattleWindow::defender_interrupt
                ? " to respond"
                : " to counter or pass")
        << '\n';
    if (view.viewer == prompt.responder()) {
      out << "Enter pass or interrupt CARD_ID.\n";
      if (prompt.exception_handler_available)
        out << "Exception Handler | exception spend|PAYMENT_ID\n";
    }
  }
  if (view.retry_attack) {
    const auto &prompt = *view.retry_attack;
    out << "Retry Attack at " << view.map.node(prompt.node).name << " | Seat "
        << seat_number(prompt.attacker) << " may retry.\n";
    if (view.viewer == prompt.attacker)
      out << "Enter retry-attack or pass.\n";
  }
  if (view.movement_effect) {
    const auto &prompt = *view.movement_effect;
    out << "After moving to " << view.map.location_name(prompt.destination)
        << " | Seat " << seat_number(prompt.actor) << " may use:";
    for (const auto card : prompt.cards)
      out << ' ' << card << '=' << card_by_id(card).face.name;
    out << '\n';
    if (view.viewer == prompt.actor)
      out << "Enter follow-up CARD_ID, pipeline CARD_ID FROM TO COUNT, or "
             "pass.\n";
  }
  if (view.exchange_giver)
    out << "Seat " << seat_number(*view.exchange_giver)
        << " must finish the exchange with gift CARD_ID.\n";
  if (view.storage_hub) {
    const auto &hub = *view.storage_hub;
    out << "Storage Hub " << view.map.node(hub.hub).name << " | Losses at "
        << view.map.node(hub.from).name << ' ';
    if (hub.responder) {
      out << "| Seat " << seat_number(*hub.responder) << " may place "
          << hub.counts[seat_index(*hub.responder)]
          << " process(es) with storage-hub, or pass.\n";
    } else {
      out << "| The active seat chooses who responds first with storage-order "
             "SEAT.\n";
    }
  }
  if (view.restore) {
    const auto microsoft = view.standard->seat_for(Faction::microsoft).value();
    out << "System Restore | Waiting for seat " << seat_number(microsoft)
        << " | " << view.restore->count << " removed at "
        << view.map.node(view.restore->from).name << '\n';
    if (view.viewer == microsoft)
      out << "Enter pass or restore CARD_ID.\n";
  }
  if (view.before_roll && !view.restore &&
      (!view.gnu || view.gnu->response_choices.empty())) {
    const auto &prompt = *view.before_roll;
    out << "Before-roll effects at " << view.map.node(prompt.node).name << '\n';
    if (prompt.selected) {
      const auto [card, owner] = *prompt.selected;
      const auto definition = card_by_id(card);
      out << "Seat " << seat_number(owner) << " resolves "
          << definition.face.name << ".\n";
      if (view.viewer == owner)
        out << (definition.effect->effect == Effect::watchdog
                    ? "Enter watchdog return|PAYMENT_ID.\n"
                    : "Enter deploy FROM TO COUNT or pass.\n");
    } else {
      out << "The active seat chooses pre-roll CARD_ID from:";
      for (const auto &option : prompt.pending)
        out << ' ' << option.card << '=' << card_by_id(option.card).face.name;
      out << '\n';
    }
  }
  if (view.battle_effects) {
    const auto &prompt = *view.battle_effects;
    out << "After-roll effects at " << view.map.node(prompt.node).name
        << " | Rolls: " << prompt.rolls[0] << " / " << prompt.rolls[1] << '\n';
    if (prompt.responder) {
      out << "Waiting for seat " << seat_number(*prompt.responder) << ':';
      for (const auto card : prompt.available[seat_index(*prompt.responder)])
        out << ' ' << card << '=' << card_by_id(card).face.name;
      out << '\n';
      if (view.viewer == prompt.responder) {
        if (prompt.aggressive == prompt.responder)
          out << "Aggressive Execution | aggressive return|PAYMENT_ID "
                 "[OTHER_EFFECT_ID ...]\n";
        else
          out << "Enter effects CARD_ID [CARD_ID ...] or pass.\n";
      }
    } else {
      out << "The active seat chooses who responds first with effect-order "
             "SEAT.\n";
    }
  }
  if (!view.restore && !view.restore_order.empty()) {
    out << "System Restore | Seat " << seat_number(view.active)
        << " chooses the next node with restore-next NODE:";
    for (const auto &prompt : view.restore_order)
      out << ' ' << view.map.node(prompt.from).name << '=' << prompt.count;
    out << '\n';
  }
  if (view.casualties) {
    const auto &prompt = *view.casualties;
    out << "Battle losses at " << view.map.node(prompt.node).name << " | Seat "
        << seat_number(prompt.victim) << " must choose " << prompt.count
        << " after process losses:";
    for (const auto piece : prompt.options)
      out << ' ' << casualty_names[static_cast<std::size_t>(piece)];
    out << '\n';
    if (view.viewer == prompt.victim)
      out << "Enter casualties PIECE [PIECE ...].\n";
  }
  out << "Deck: " << view.deck_size << " | Discard: " << view.discard_size
      << " | Hands: ";
  write_counts(out, view.hand_sizes, view.turn_order.count, ", ");
  out << '\n';
  if (!view.available_monopolies.empty()) {
    out << "Available Monopolies:";
    for (const auto &card : view.available_monopolies)
      out << "  " << card.id << ' ' << card.face.name;
    out << '\n';
  }
  if (view.top_discard) {
    out << "Top discard: ";
    write_card(out, *view.top_discard);
    out << '\n';
  }
  for (std::size_t seat = 0; seat < view.play_areas.size(); ++seat) {
    if (view.play_areas[seat].empty())
      continue;
    out << "Seat " << seat + 1 << " compiled effects:";
    for (const auto &card : view.play_areas[seat])
      out << ' ' << card.id << '=' << card.face.name;
    out << '\n';
  }
  out << "Your hand:\n";
  for (const auto &card : view.hand) {
    out << "  " << card.id << "  ";
    write_card(out, card.face);
    if (card.recipe) {
      out << " | " << module_name(card.recipe->module)
          << " | Compile: " << card.recipe->cost << " x "
          << card.recipe->cost_suit;
    }
    if (card.effect) {
      out << " | Compile:";
      for (const auto icon : card.effect->icons)
        if (!icon.empty())
          out << ' ' << icon;
      if (card.effect->effect == Effect::process_fork)
        out << " | Use at NODE";
      if (card.effect->effect == Effect::package_theft)
        out << " | Use trade GIFT_ID TAKE_ID";
    }
    out << '\n';
  }
  return out.str();
}

std::string render_board(const PlayerView &view) {
  std::ostringstream out;
  out << map_name(view.map.kind) << " | Processes: ";
  write_seat_labels(out, view.turn_order.count);
  out << " | Open links\n";
  for (const auto &node : view.map.nodes) {
    const auto &state = view.board[node_index(node.id)];
    out << node.name << ' ' << node.suit << " | ";
    write_counts(out, state.processes, view.turn_order.count);
    out << " |";
    for (const auto &link : view.map.links()) {
      if (!view.map.link_is_open(link.first, link.second))
        continue;
      if (link.first == node.id) {
        out << ' ' << view.map.node(link.second).name;
      } else if (link.second == node.id) {
        out << ' ' << view.map.node(link.first).name;
      }
    }
    out << " | Slots:";
    for (std::size_t index = 0; index < node.expansion_slots; ++index) {
      const auto &slot = state.slots[index];
      out << ' ';
      if (const auto *service = std::get_if<Service>(&slot)) {
        out << service_name(service->type) << " (seat "
            << seat_number(service->owner)
            << (service->activated ? ", activated)" : ")");
      } else if (std::holds_alternative<AbandonedHost>(slot)) {
        out << "Abandoned Host";
      } else {
        out << "open";
      }
    }
    if (const auto ruler = view.rulers[node_index(node.id)]) {
      out << " | Ruled by seat " << seat_number(*ruler);
    }
    if (view.standard && view.standard->microsoft &&
        !view.standard->headquarters_destroyed &&
        view.standard->microsoft->headquarters == node.id) {
      out << " | Microsoft HQ";
    }
    if (view.standard && view.standard->licenses[node_index(node.id)] != 0) {
      out << " | Licenses: " << view.standard->licenses[node_index(node.id)];
    }
    if (view.gnu && view.gnu->adopted[node_index(node.id)])
      out << " | GNU Adoption"
          << (view.gnu->activated[node_index(node.id)] ? " (used)" : "");
    for (const auto seat : view.turn_order.participating())
      if (const auto &worm = view.worms[seat_index(seat)];
          worm && worm->pawn == CampusLocation{node.id})
        out << " | " << faction_name(*view.standard->faction_for(seat));
    if (view.bricked_nodes[node_index(node.id)])
      out << " | Bricked";
    for (std::size_t i = 0; i < static_cast<std::size_t>(LandmarkKind::count);
         ++i) {
      const auto kind = static_cast<LandmarkKind>(i);
      if (view.map.landmark(kind) == node.id)
        out << " | " << landmark_name(kind);
    }
    out << '\n';
  }
  if (view.map.kind == MapKind::firewall) {
    out << "Closed links:";
    for (const auto &link : view.map.links()) {
      if (!view.map.link_is_open(link.first, link.second))
        out << ' ' << view.map.node(link.first).name << '-'
            << view.map.node(link.second).name;
    }
    out << '\n';
  }
  return out.str();
}

std::string render_jobs(const IbmQueueView &queue) {
  std::ostringstream out;
  for (std::size_t column = 0; column < queue.columns.size(); ++column) {
    out << job_name(static_cast<JobColumn>(column)) << ':';
    const auto &jobs = queue.columns[column];
    for (std::size_t index = 0; index < jobs.size(); ++index) {
      const auto &job = jobs[index];
      out << ' ' << index + 1 << '=' << job.suit;
      if (job.system)
        out << " (system)";
      if (job.ran)
        out << " (ran)";
    }
    out << '\n';
  }
  return out.str();
}

std::string render_market(const PlayerView &view) {
  std::ostringstream out;
  out << "Modules | Market / ";
  write_seat_labels(out, view.turn_order.count);
  out << '\n';
  for (std::size_t index = 0; index < module_index(Module::scanner); ++index) {
    out << index + 1 << ". " << module_name(static_cast<Module>(index)) << " | "
        << view.module_market[index] << " / ";
    SeatCounts compiled{};
    SeatCounts exhausted{};
    for (std::size_t seat = 0; seat < view.turn_order.count; ++seat) {
      compiled[seat] = view.compiled_modules[seat][index];
      exhausted[seat] = view.exhausted_modules[seat][index];
    }
    write_counts(out, compiled, view.turn_order.count);
    if (std::ranges::any_of(exhausted,
                            [](std::size_t count) { return count != 0; })) {
      out << " | Exhausted: ";
      write_counts(out, exhausted, view.turn_order.count);
    }
    out << '\n';
  }
  if (view.worm) {
    out << "Subroutines\n";
    for (std::size_t index = 0; index < view.worm->market.size(); ++index) {
      const auto &card = view.worm->market[index];
      out << index + 1 << ". " << card.name << " (" << card.suit << ") | "
          << module_name(card.cost[0]) << " + " << module_name(card.cost[1])
          << '\n';
    }
  }
  return out.str();
}

std::optional<MoveProcesses> read_move(std::istream &fields,
                                       const BoardMap &map) {
  std::string from_name, to_name, amount;
  if (!(fields >> from_name >> to_name >> amount)) {
    return std::nullopt;
  }
  const auto from = map.find_node(from_name);
  const auto to = map.find_node(to_name);
  std::size_t count{};
  const auto [end, error] =
      std::from_chars(amount.data(), amount.data() + amount.size(), count);
  if (!from || !to || error != std::errc{} ||
      end != amount.data() + amount.size()) {
    return std::nullopt;
  }
  return MoveProcesses{*from, *to, count};
}

std::optional<March> parse_march(std::string_view input, const BoardMap &map) {
  std::istringstream fields{std::string(input)};
  const auto first = read_move(fields, map);
  if (!first)
    return std::nullopt;
  fields >> std::ws;
  if (fields.eof())
    return March{*first, {}};
  const auto second = read_move(fields, map);
  std::string extra;
  if (!second || fields >> extra)
    return std::nullopt;
  return March{*first, second};
}

std::optional<CardId> parse_card_id(std::string_view input) {
  CardId card{};
  const auto [end, error] =
      std::from_chars(input.data(), input.data() + input.size(), card);
  if (error != std::errc{} || end != input.data() + input.size()) {
    return std::nullopt;
  }
  return card;
}

bool read_att_prices(std::istream &fields, AttPrices &prices) {
  for (auto &price : prices)
    if (!(fields >> price))
      return false;
  std::string extra;
  return att_valid_prices(prices) && !(fields >> extra);
}

std::optional<BuyAttService> parse_att_purchase(std::string_view input) {
  std::istringstream fields{std::string(input)};
  std::string service, number;
  if (!(fields >> service))
    return std::nullopt;
  constexpr std::array names{"data", "transit", "lease"};
  const auto found = std::ranges::find(names, service);
  if (found == names.end())
    return std::nullopt;
  BuyAttService purchase{
      static_cast<AttService>(found - names.begin()), {}, {}};
  if (purchase.service == AttService::data) {
    if (!(fields >> number) || !(purchase.card = parse_card_id(number)))
      return std::nullopt;
  }
  while (fields >> number) {
    if (number == "coerce") {
      purchase.worm_modules.push_back(coerced_worm_payment);
      continue;
    }
    const auto index = parse_card_id(number);
    if (!index || *index < 1)
      return std::nullopt;
    purchase.worm_modules.push_back(*index - 1);
  }
  return purchase;
}

std::optional<AttAction> parse_att_action(std::string_view input,
                                          const BoardMap &map,
                                          std::size_t players) {
  std::istringstream fields{std::string(input)};
  std::string kind, arg, extra;
  if (!(fields >> kind))
    return std::nullopt;
  if (kind == "prices") {
    SetAttPrices pricing{};
    if (!read_att_prices(fields, pricing.prices))
      return std::nullopt;
    return pricing;
  }
  if (!(fields >> arg))
    return std::nullopt;
  if (kind == "exchange") {
    const auto node = map.find_node(arg);
    if (!node || fields >> extra)
      return std::nullopt;
    return OpenAttExchange{*node};
  }
  if (kind == "compile" || kind == "sell") {
    const auto card = parse_card_id(arg);
    if (!card)
      return std::nullopt;
    AttCompile compile{
        .card = *card, .payments = {}, .choice = {}, .sell = kind == "sell"};
    while (fields >> arg) {
      if (arg == "at" || arg == "trade")
        break;
      const auto colon = arg.find(':');
      if (colon == std::string::npos)
        return std::nullopt;
      const auto owner = parse_seat_number(arg.substr(0, colon), players);
      constexpr std::array suits{"compute", "storage", "network"};
      const auto suit = std::ranges::find(suits, arg.substr(colon + 1));
      if (!owner || suit == suits.end())
        return std::nullopt;
      compile.payments.emplace_back(*owner, suit - suits.begin());
    }
    if (arg == "at") {
      const auto node = fields >> extra ? map.find_node(extra) : std::nullopt;
      if (!node || fields >> extra)
        return std::nullopt;
      compile.choice = *node;
    } else if (arg == "trade") {
      std::string take;
      if (!(fields >> extra >> take))
        return std::nullopt;
      const auto gift = parse_card_id(extra);
      const auto target = parse_card_id(take);
      if (!gift || !target || fields >> extra)
        return std::nullopt;
      compile.choice = CompiledCardTrade{*gift, *target};
    }
    return compile;
  }
  const auto owner = parse_seat_number(arg, players);
  if (!owner)
    return std::nullopt;
  if (kind == "draw" && !(fields >> extra))
    return CommitAttCredit{*owner, DrawCard{}};
  if (kind == "move") {
    const auto movement = read_move(fields, map);
    if (movement && !(fields >> extra))
      return CommitAttCredit{*owner, *movement};
    return std::nullopt;
  }
  const auto node = fields >> arg ? map.find_node(arg) : std::nullopt;
  if (!node)
    return std::nullopt;
  if (kind == "recruit" && !(fields >> extra))
    return AttRecruit{*owner, *node};
  if (kind != "battle")
    return std::nullopt;
  if (!(fields >> arg))
    return CommitAttCredit{*owner, StartBattle{*node}};
  const auto target = parse_seat_number(arg, players);
  if (!target || fields >> extra)
    return std::nullopt;
  return CommitAttCredit{*owner, StartTargetedBattle{*node, *target}};
}

std::optional<AwsService> parse_aws_service_index(std::string_view input) {
  const auto index = parse_card_id(input);
  if (!index || *index == 0 || *index > aws_catalog.size())
    return std::nullopt;
  return static_cast<AwsService>(*index - 1);
}

std::optional<UseAwsService> parse_aws_service(std::string_view input,
                                               const BoardMap &map,
                                               std::size_t players) {
  std::istringstream fields{std::string(input)};
  std::string word, node_name, choice, extra;
  if (!(fields >> word))
    return std::nullopt;
  const auto service = parse_aws_service_index(word);
  if (!service)
    return std::nullopt;
  UseAwsService action{.service = *service, .copy = {}, .step = {}};
  if (*service == AwsService::lambda) {
    if (!(fields >> word))
      return std::nullopt;
    action.copy = parse_aws_service_index(word);
    if (!action.copy)
      return std::nullopt;
  }
  if (!(fields >> word))
    return action;
  if (word == "again") {
    action.follow_up = true;
    if (!(fields >> word))
      return std::nullopt;
  }
  if (word == "move") {
    const auto move = read_move(fields, map);
    if (!move)
      return std::nullopt;
    action.step = *move;
  } else if (word == "battle") {
    const auto node =
        fields >> node_name ? map.find_node(node_name) : std::nullopt;
    if (!node)
      return std::nullopt;
    if (!(fields >> choice)) {
      action.step = StartBattle{*node};
      return action;
    }
    const auto seat = parse_seat_number(choice, players);
    if (!seat)
      return std::nullopt;
    action.step = StartTargetedBattle{*node, *seat};
  } else if (word == "build" || word == "transfer") {
    std::string number;
    if (!(fields >> node_name >> number >> choice))
      return std::nullopt;
    const auto node = map.find_node(node_name);
    const auto parsed = parse_card_id(number);
    if (!node || !parsed)
      return std::nullopt;
    if (word == "build") {
      if (choice != "data" && choice != "billing")
        return std::nullopt;
      action.step =
          AwsBuild{*parsed, *node,
                   choice == "data" ? AwsCenter::data : AwsCenter::billing};
    } else {
      if (choice != "in" && choice != "out")
        return std::nullopt;
      action.step = AwsCloudMove{*node, *parsed, choice == "in"};
    }
  } else if (word == "spend") {
    std::vector<CardId> cards;
    while (fields >> choice) {
      const auto card = parse_card_id(choice);
      if (!card)
        return std::nullopt;
      cards.push_back(*card);
    }
    if (cards.empty())
      return std::nullopt;
    action.step = std::move(cards);
    return action;
  } else {
    return std::nullopt;
  }
  return fields >> extra ? std::nullopt : std::optional{action};
}

std::optional<Command> parse_compile(std::string_view input,
                                     const BoardMap &map) {
  std::istringstream fields{std::string(input)};
  std::string id;
  if (!(fields >> id)) {
    return std::nullopt;
  }
  const auto card = parse_card_id(id);
  if (!card) {
    return std::nullopt;
  }
  CompileModule command{*card, {}};
  for (std::string name; fields >> name;) {
    if (name == "move") {
      const auto move = read_move(fields, map);
      std::string extra;
      if (!move || fields >> extra)
        return std::nullopt;
      return CompileWithChoice{std::move(command), *move};
    }
    if (name == "battle") {
      std::string target, seat, extra;
      if (!(fields >> target >> seat) || fields >> extra)
        return std::nullopt;
      const auto node = map.find_node(target);
      const auto defender = parse_seat_number(seat, max_seats);
      if (!node || !defender)
        return std::nullopt;
      return CompileWithChoice{std::move(command),
                               OrbitalForcedBattle{*node, *defender}};
    }
    if (name == "at" || name == "trade") {
      std::string target, take, extra;
      if (!(fields >> target))
        return std::nullopt;
      if (name == "at") {
        const auto node = map.find_node(target);
        if (!node || fields >> extra)
          return std::nullopt;
        return CompileWithChoice{std::move(command), *node};
      }
      if (!(fields >> take) || fields >> extra)
        return std::nullopt;
      const auto gift_card = parse_card_id(target);
      const auto take_card = parse_card_id(take);
      if (!gift_card || !take_card)
        return std::nullopt;
      return CompileWithChoice{std::move(command),
                               CompiledCardTrade{*gift_card, *take_card}};
    }
    const auto node = map.find_node(name);
    if (!node) {
      return std::nullopt;
    }
    command.nodes.push_back(*node);
  }
  return command;
}

std::optional<SubmitIbmJob> parse_job_submission(std::string_view input) {
  std::istringstream fields{std::string(input)};
  std::string id, column, extra;
  if (!(fields >> id >> column) || fields >> extra)
    return std::nullopt;
  const auto card = parse_card_id(id);
  const auto target = std::ranges::find(column_names, column);
  if (!card || target == column_names.end())
    return std::nullopt;
  return SubmitIbmJob{*card,
                      static_cast<JobColumn>(target - column_names.begin())};
}

std::optional<RunIbmJob> parse_run_job(std::string_view input,
                                       const BoardMap &map) {
  std::istringstream fields{std::string(input)};
  std::size_t ordinal{};
  if (!(fields >> ordinal) || ordinal == 0)
    return std::nullopt;
  fields >> std::ws;
  if (fields.eof())
    return RunIbmJob{ordinal - 1, {}, {}};
  std::string args, extra;
  std::getline(fields, args);
  if (const auto node = map.find_node(args))
    return RunIbmJob{ordinal - 1, node, {}};
  const bool shuttle = args.starts_with("shuttle ");
  std::istringstream movement{shuttle ? args.substr(8) : args};
  auto move = read_move(movement, map);
  if (move)
    move->shuttle = shuttle;
  if (!move || movement >> extra)
    return std::nullopt;
  return RunIbmJob{ordinal - 1, {}, move};
}

bool read_nodes(std::istream &fields, std::vector<NodeId> &nodes,
                const BoardMap &map) {
  for (std::string name; fields >> name;) {
    const auto node = map.find_node(name);
    if (!node)
      return false;
    nodes.push_back(*node);
  }
  return true;
}

std::optional<BuildService> parse_build(std::string_view input,
                                        const BoardMap &map) {
  std::istringstream fields{std::string(input)};
  std::string type, target;
  if (!(fields >> type >> target))
    return std::nullopt;
  const auto node = map.find_node(target);
  if (!node)
    return std::nullopt;

  const auto service =
      type == "license"  ? std::optional{ServiceType::license_generator}
      : type == "server" ? std::optional{ServiceType::build_server}
      : type == "update" ? std::optional{ServiceType::deployment_server}
                         : std::nullopt;
  if (!service)
    return std::nullopt;
  BuildService result{*service, *node, {}};
  if (!read_nodes(fields, result.payments, map))
    return std::nullopt;
  return result;
}

std::optional<IssueLicense> parse_issue(std::string_view input,
                                        const BoardMap &map) {
  std::istringstream fields{std::string(input)};
  std::string id, target, extra;
  if (!(fields >> id >> target) || fields >> extra)
    return std::nullopt;
  const auto card = parse_card_id(id);
  const auto node = map.find_node(target);
  if (!card || !node)
    return std::nullopt;
  return IssueLicense{*card, *node};
}

std::optional<SetupCommand> parse_setup(std::string_view input,
                                        const BoardMap &map) {
  if (input == "setup-gnu")
    return GnuSetup{};
  std::istringstream fields{std::string(input)};
  std::string command, home, extra;
  if (!(fields >> command >> home))
    return std::nullopt;
  if (command == "setup-worm") {
    const auto profile = parse_worm_profile(home);
    std::string name;
    if (!profile || !(fields >> name) || fields >> extra)
      return std::nullopt;
    const auto region = map.find_region(name);
    if (!region)
      return std::nullopt;
    return WormSetup{*profile, *region};
  }
  const auto node = map.find_node(home);
  if (!node)
    return std::nullopt;
  if (command == "setup-aws") {
    if (!(fields >> extra))
      return AwsSetup{*node};
    AwsDraftSetup result{{*node}, {}};
    do {
      const auto site = map.find_node(extra);
      if (!site || result.extras.size() == 5)
        return std::nullopt;
      result.extras.push_back(*site);
    } while (fields >> extra);
    return result;
  }
  if (command == "setup-virus") {
    std::string name;
    if (!(fields >> name) || fields >> extra)
      return std::nullopt;
    const auto target = parse_virus_suit(name);
    if (!target)
      return std::nullopt;
    return VirusSetup{*node, *target};
  }
  if (command == "setup-microsoft") {
    MicrosoftSetup result{*node, {}};
    for (auto &service : result.services) {
      std::string name;
      if (!(fields >> name))
        return std::nullopt;
      const auto id = map.find_node(name);
      if (!id)
        return std::nullopt;
      service = *id;
    }
    if (fields >> extra)
      return std::nullopt;
    return result;
  }
  if (command != "setup-ibm")
    return std::nullopt;
  std::string name;
  if (!(fields >> name) || fields >> extra)
    return std::nullopt;
  const auto choice = parse_operator(name);
  if (!choice)
    return std::nullopt;
  return IbmSetup{*node, *choice};
}

std::string render_log(std::span<const LogEntry> log, const BoardMap &map) {
  std::ostringstream out;
  for (const auto &entry : log) {
    switch (entry.kind) {
    case EventKind::drew:
      out << "Seat " << seat_number(*entry.actor) << " drew ";
      if (entry.card) {
        write_card(out, *entry.card);
      } else {
        out << "a card";
      }
      break;
    case EventKind::discarded:
      out << "Seat " << seat_number(*entry.actor) << " discarded ";
      write_card(out, *entry.card);
      break;
    case EventKind::reshuffled:
      out << "The discard pile was shuffled into the deck";
      break;
    case EventKind::moved: {
      const auto &move = *entry.move;
      out << "Seat " << seat_number(*entry.actor) << " moved " << move.count
          << (move.count == 1 ? " process" : " processes") << " from "
          << map.node(move.from).name << " to " << map.node(move.to).name;
      break;
    }
    case EventKind::turn_started:
      out << "Seat " << seat_number(*entry.actor) << " began a turn";
      break;
    case EventKind::battle_started:
      out << "Seat " << seat_number(*entry.actor) << " started a battle at "
          << map.node(*entry.battle_node).name;
      if (entry.battle_defender)
        out << " against seat " << seat_number(*entry.battle_defender);
      break;
    case EventKind::interrupt_played:
      out << "Seat " << seat_number(*entry.actor) << " played ";
      write_card(out, *entry.card);
      break;
    case EventKind::battle_result: {
      const auto &result = *entry.battle_result;
      out << "Battle at " << map.node(result.node).name << " | ";
      if (result.rolls) {
        out << "Dice (attacker / defender): " << (*result.rolls)[0] << " / "
            << (*result.rolls)[1] << " | ";
      } else {
        out << "Interrupt hits | ";
      }
      out << "Processes lost (attacker / defender): " << result.attacker_losses
          << " / " << result.defender_losses;
      if (result.attacker_services_lost || result.defender_services_lost) {
        out << " | Services lost (attacker / defender): "
            << result.attacker_services_lost << " / "
            << result.defender_services_lost;
      }
      if (result.attacker_tokens_lost || result.defender_tokens_lost) {
        out << " | Tokens lost (attacker / defender): "
            << result.attacker_tokens_lost << " / "
            << result.defender_tokens_lost;
      }
      break;
    }
    case EventKind::module_compiled:
      out << "Seat " << seat_number(*entry.actor) << " compiled ";
      write_card(out, *entry.card);
      out << " for " << entry.compilation->points << " point"
          << (entry.compilation->points == 1 ? "" : "s") << " and gained "
          << module_name(entry.compilation->module);
      break;
    case EventKind::faction_set_up:
      if (const auto *microsoft = std::get_if<MicrosoftSetup>(&*entry.setup)) {
        out << "Microsoft set up HQ at "
            << map.node(microsoft->headquarters).name;
      } else if (const auto *ibm = std::get_if<IbmSetup>(&*entry.setup)) {
        out << "IBM set up a Mainframe at " << map.node(ibm->home).name
            << " with the " << operator_name(ibm->system_operator)
            << " operator";
      } else if (const auto *worm = std::get_if<WormSetup>(&*entry.setup)) {
        out << "Worm chose the " << worm_profile_name(worm->profile)
            << " profile at " << map.location_name(worm->region);
      } else if (const auto *virus = std::get_if<VirusSetup>(&*entry.setup)) {
        out << "Virus placed its first Infected Host at "
            << map.node(virus->home).name;
      } else if (const auto *aws = std::get_if<AwsSetup>(&*entry.setup)) {
        out << "AWS placed a Gateway at " << map.node(aws->home).name;
      } else if (const auto *aws = std::get_if<AwsDraftSetup>(&*entry.setup)) {
        out << "AWS placed a Gateway at " << map.node(aws->placement.home).name
            << " and assigned extra processes to";
        for (const auto site : aws->extras)
          out << ' ' << map.node(site).name;
      } else if (std::holds_alternative<BearsSetup>(*entry.setup)) {
        out << "Dancing Bears placed three Cells and their Operators";
      } else if (const auto *crowd =
                     std::get_if<CrowdStrikeSetup>(&*entry.setup)) {
        out << "CrowdStrike set up at " << map.node(crowd->home).name << " and "
            << map.node(crowd->post).name;
      } else if (const auto *space = std::get_if<SpaceXSetup>(&*entry.setup)) {
        out << "SpaceX established StarLink at " << map.node(space->home).name;
      } else if (const auto *scale = std::get_if<ScaleSetup>(&*entry.setup)) {
        out << "Scale AI garrisoned " << map.node(scale->home).name << " and "
            << map.node(scale->site).name;
      } else if (const auto *swarm = std::get_if<SwarmSetup>(&*entry.setup)) {
        out << "AI Swarm garrisoned " << map.node(swarm->home).name;
      } else if (std::holds_alternative<BotnetSetup>(*entry.setup)) {
        out << "Botnet placed its starting pieces";
      } else if (std::holds_alternative<AttSetup>(*entry.setup)) {
        out << "AT&T placed processes along the backbone";
      } else {
        out << "GNU set up the Repo";
      }
      break;
    case EventKind::bears_readied:
      out << "readied Cell " << entry.amount + 1;
      if (entry.location)
        out << " at " << map.location_name(*entry.location);
      break;
    case EventKind::bears_retired:
      out << "retired Cell " << entry.amount + 1;
      break;
    case EventKind::bears_moved:
      out << "moved a Cell with " << entry.amount << " Operators to "
          << map.location_name(*entry.location);
      break;
    case EventKind::bears_persistence:
      out << "placed Persistence at " << map.node(*entry.battle_node).name;
      break;
    case EventKind::bears_capture:
      out << "captured an Asset at " << map.location_name(*entry.location);
      break;
    case EventKind::bears_release:
      out << "recovered " << entry.amount << " Assets at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::bears_disperse:
      out << "dispersed an Operator to " << map.location_name(*entry.location);
      break;
    case EventKind::bears_score:
      out << "scored " << entry.amount << " from Assets and Persistence";
      break;
    case EventKind::bears_arsenal:
      out << "added " << module_name(*entry.module) << " to the Arsenal";
      break;
    case EventKind::bears_reset:
      out << "reset all Cell Profiles and Arsenal modules";
      break;
    case EventKind::crowd_revealed:
      out << "revealed ";
      write_card(out, *entry.card);
      break;
    case EventKind::crowd_endpoint:
      if (entry.amount == static_cast<std::size_t>(EndpointMode::none))
        out << "removed the Endpoint";
      else
        out << "set "
            << (entry.amount ==
                        static_cast<std::size_t>(EndpointMode::detection)
                    ? "Detection"
                    : "Prevention");
      out << " at " << map.node(*entry.battle_node).name;
      break;
    case EventKind::crowd_reserves:
      out << "set CrowdStrike Reserves to " << entry.amount;
      break;
    case EventKind::crowd_audit:
      out << "scored " << entry.amount << " points from Audit";
      break;
    case EventKind::crowd_evicted:
      out << "evicted " << entry.amount << " processes from "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::crowd_support_losses:
      out << "lost " << entry.amount << " processes supporting battle at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::orbit_station:
      out << "set StarLink at " << map.node(*entry.battle_node).name;
      break;
    case EventKind::orbit_escalated:
    case EventKind::orbit_disrupted:
      out << "set StarShield at " << map.node(*entry.battle_node).name;
      break;
    case EventKind::orbit_reinforced:
      out << "reinforced the ground station at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::orbit_deployed:
      out << "began deploying to " << map.node(*entry.battle_node).name;
      break;
    case EventKind::orbit_uplink:
      out << "scored " << entry.amount << " points through Uplink";
      break;
    case EventKind::orbit_drawn:
      out << "drew ";
      write_card(out, *entry.card);
      out << " from the Constellation";
      break;
    case EventKind::orbit_spectrum:
      out << "allocated " << action_suits.at(entry.amount) << " spectrum";
      break;
    case EventKind::scale_deployed:
      out << "deployed a " << scale_sample_types.at(entry.amount)
          << " Labeling Center at " << map.node(*entry.battle_node).name;
      break;
    case EventKind::scale_packed:
      out << "packed a Labeling Center at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::scale_recruited:
      out << "recruited " << entry.amount << " processes at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::scale_extracted:
      out << "extracted sample " << entry.amount + 1 << " from "
          << map.location_name(*entry.location) << " into "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::scale_curated:
      out << "curated a sample for " << entry.amount << " points at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::scale_carried:
      out << "carried " << entry.amount << " samples to "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::scale_scheduled:
      out << "updated the Workflow";
      break;
    case EventKind::scale_crowded:
      out << "removed a process from crowded "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::scale_bounty:
      out << "returned sample " << entry.amount + 1 << " to "
          << map.location_name(*entry.location);
      break;
    case EventKind::swarm_objective:
      out << "selected " << swarm_objectives.at(entry.amount).name;
      break;
    case EventKind::swarm_overload:
      out << "placed Overload at " << map.node(*entry.battle_node).name;
      break;
    case EventKind::swarm_roll:
      out << "rolled " << action_suits.at(entry.amount) << " for Overload";
      break;
    case EventKind::swarm_failover:
      out << "restored the Orchestrator at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::swarm_footprint:
      out << "scored " << entry.amount << " from Footprint";
      break;
    case EventKind::swarm_module_gained:
      out << "installed " << module_name(*entry.module) << " on the Model Rack";
      break;
    case EventKind::swarm_module_removed:
      out << "removed " << module_name(*entry.module) << " from the Model Rack";
      break;
    case EventKind::swarm_loot:
      out << "looted " << module_name(*entry.module);
      break;
    case EventKind::botnet_planted:
      out << "planted a face-down Payload at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::botnet_swapped:
      out << "swapped Payloads at " << map.node(*entry.battle_node).name
          << " and " << map.node(entry.payment_sites.front()).name;
      break;
    case EventKind::botnet_flipped:
      out << "flipped " << botnet_payload_names.at(entry.amount) << " at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::botnet_recruited:
      out << "recruited Botnet processes at " << entry.amount << " nodes";
      break;
    case EventKind::botnet_phishing:
      out << "Phishing placed " << entry.amount << " processes around "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::botnet_probe:
      out << "Seat " << seat_number(*entry.actor) << " guessed "
          << botnet_payload_names.at(
                 static_cast<std::size_t>(*entry.payload_guess))
          << " at " << map.node(*entry.battle_node).name
          << (entry.amount ? " and removed the Payload"
                           : " and missed the Probe");
      break;
    case EventKind::botnet_card_shown:
      out << "disclosed ";
      write_card(out, *entry.card);
      out << " during a Botnet action at " << map.node(*entry.battle_node).name;
      break;
    case EventKind::att_service_bought:
      out << "bought AT&T " << att_service_names.at(entry.amount);
      if (entry.card) {
        out << " ";
        write_card(out, *entry.card);
      }
      break;
    case EventKind::att_exchange_opened:
      out << "opened an AT&T Exchange at " << map.node(*entry.battle_node).name
          << " for 2 points";
      break;
    case EventKind::att_exchange_lost:
      out << "lost the AT&T Exchange at " << map.node(*entry.battle_node).name;
      break;
    case EventKind::att_prices_updated:
      out << "updated AT&T service prices";
      break;
    case EventKind::att_revenue:
      out << "scored " << entry.amount << " points from AT&T Revenue";
      break;
    case EventKind::att_recruited:
      out << "recruited at " << map.node(*entry.battle_node).name;
      break;
    case EventKind::att_sold:
      out << "sold ";
      write_card(out, *entry.card);
      break;
    case EventKind::aws_cloud_recruited:
      out << "AWS recruited " << entry.amount << " into the Private Cloud";
      break;
    case EventKind::aws_cloud_arrival:
    case EventKind::aws_cloud_departure:
      out << "AWS moved " << entry.amount;
      if (entry.kind == EventKind::aws_cloud_arrival)
        out << " from " << map.node(*entry.battle_node).name
            << " into the Private Cloud";
      else
        out << " from the Private Cloud to "
            << map.node(*entry.battle_node).name;
      break;
    case EventKind::aws_connected:
      out << "AWS connected " << map.node(*entry.battle_node).name
          << " and deployed " << entry.amount;
      break;
    case EventKind::aws_outage:
      out << "AWS Service Outage returned "
          << aws_catalog.at(entry.amount).name;
      break;
    case EventKind::aws_service_used:
      out << "AWS used " << aws_catalog.at(entry.amount).name;
      break;
    case EventKind::aws_enabled:
      out << "AWS enabled " << aws_catalog.at(entry.amount).name;
      break;
    case EventKind::phase_started:
      out << "Seat " << seat_number(*entry.actor) << " entered "
          << phase_name(*entry.phase);
      break;
    case EventKind::service_built:
      if (*entry.service == ServiceType::data_center ||
          *entry.service == ServiceType::billing_center) {
        out << "AWS";
      } else if (*entry.service == ServiceType::labeling_center) {
        out << "Scale AI";
      } else if (*entry.service == ServiceType::gpu_cluster) {
        out << "AI Swarm";
      } else {
        out << (*entry.service == ServiceType::infected_host  ? "Virus"
                : *entry.service == ServiceType::distribution ? "GNU"
                : *entry.service == ServiceType::mainframe    ? "IBM"
                                                              : "Microsoft");
      }
      out << " built a " << service_name(*entry.service) << " at "
          << map.node(*entry.battle_node).name << " for " << entry.amount
          << " points";
      break;
    case EventKind::license_issued:
      out << "Microsoft issued a license at "
          << map.node(*entry.battle_node).name << " by spending ";
      write_card(out, *entry.card);
      break;
    case EventKind::init_licenses_placed:
      out << "Microsoft placed " << entry.amount << " Init license(s) at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::processes_recruited:
      out << "Seat " << seat_number(*entry.actor) << " recruited "
          << entry.amount << " at " << map.node(*entry.battle_node).name;
      break;
    case EventKind::processes_restored:
      out << "Microsoft restored " << entry.amount << " to HQ at "
          << map.node(*entry.battle_node).name << " by spending ";
      write_card(out, *entry.card);
      break;
    case EventKind::job_submitted:
      out << "IBM submitted ";
      write_card(out, *entry.card);
      out << " to " << job_name(*entry.job_column);
      break;
    case EventKind::job_ran:
      out << "IBM ran a " << job_name(*entry.job_column) << " job";
      break;
    case EventKind::system_abend:
      out << "IBM triggered System ABEND and lost " << entry.amount
          << " points";
      break;
    case EventKind::operator_changed:
      out << "IBM chose the " << operator_name(*entry.system_operator)
          << " operator";
      break;
    case EventKind::effect_compiled:
    case EventKind::effect_used:
      out << "Seat " << seat_number(*entry.actor)
          << (entry.kind == EventKind::effect_compiled ? " compiled "
                                                       : " used ");
      write_card(out, *entry.card);
      if (entry.module)
        out << " by exhausting " << module_name(*entry.module);
      if (entry.amount)
        out << " and scored " << entry.amount;
      break;
    case EventKind::private_card:
      out << "Private card: ";
      write_card(out, *entry.card);
      break;
    case EventKind::source_added:
      out << "Added ";
      if (entry.card)
        write_card(out, *entry.card);
      else
        out << "a card";
      out << " to the GNU Repo";
      break;
    case EventKind::adoption_placed:
      out << "GNU placed Adoption at " << map.node(*entry.battle_node).name
          << " and scored " << entry.amount;
      break;
    case EventKind::maintainer_trained:
      out << "GNU trained a Maintainer";
      break;
    case EventKind::worm_moved:
      out << "Worm moved to " << map.location_name(*entry.location);
      break;
    case EventKind::worm_scanned:
      out << "Worm found " << module_name(*entry.module) << " at "
          << map.location_name(*entry.location);
      break;
    case EventKind::worm_module_damaged:
      out << "Worm damaged " << module_name(*entry.module);
      break;
    case EventKind::worm_module_removed:
      out << "Worm removed " << module_name(*entry.module);
      break;
    case EventKind::worm_module_repaired:
      out << "Worm repaired " << module_name(*entry.module);
      break;
    case EventKind::worm_aided:
      out << "Worm aided seat " << seat_number(*entry.affected_seat)
          << " with ";
      if (entry.card)
        write_card(out, *entry.card);
      else
        out << "a card";
      if (entry.module)
        out << " for " << module_name(*entry.module);
      break;
    case EventKind::worm_stole:
    case EventKind::worm_salvaged:
      out << (entry.kind == EventKind::worm_stole ? "Worm stole "
                                                  : "Worm salvaged ");
      if (entry.card)
        write_card(out, *entry.card);
      else
        out << "a card";
      break;
    case EventKind::subroutine_completed:
      out << "Worm completed " << entry.subroutine->name << " ("
          << entry.subroutine->suit << ')';
      break;
    case EventKind::worm_terminated:
      out << "Worm removed a piece from seat " << seat_number(*entry.actor)
          << " at " << map.node(*entry.battle_node).name;
      break;
    case EventKind::link_opened:
      out << "Seat " << seat_number(*entry.actor) << " opened "
          << map.node(entry.move->from).name << '-'
          << map.node(entry.move->to).name << " by spending ";
      write_card(out, *entry.card);
      break;
    case EventKind::exchange_received:
      out << "Seat " << seat_number(*entry.actor) << " received ";
      if (entry.card)
        write_card(out, *entry.card);
      else
        out << "a card";
      out << " in the Peer-to-Peer Exchange";
      break;
    case EventKind::exchange_gifted:
      out << "Seat " << seat_number(*entry.actor) << " returned ";
      if (entry.card)
        write_card(out, *entry.card);
      else
        out << "a card";
      out << " in the Peer-to-Peer Exchange";
      break;
    case EventKind::package_taken:
      out << "Seat " << seat_number(*entry.actor) << " took ";
      write_card(out, *entry.card);
      out << " with Package Theft";
      break;
    case EventKind::package_gifted:
      out << "Seat " << seat_number(*entry.actor) << " gave a card to seat "
          << seat_number(*entry.affected_seat) << " with Package Theft";
      break;
    case EventKind::process_hijacked:
      out << "Seat " << seat_number(*entry.actor)
          << " replaced an enemy process at "
          << map.node(*entry.battle_node).name << " by spending ";
      write_card(out, *entry.card);
      break;
    case EventKind::hand_revealed:
      out << "Seat " << seat_number(*entry.actor);
      if (entry.card) {
        out << " showed ";
        write_card(out, *entry.card);
      } else {
        out << " revealed their hand for Build Automation";
      }
      break;
    case EventKind::crash_dump_collected:
      out << "Crash Dumps held " << entry.amount << " process(es) from seat "
          << seat_number(*entry.actor);
      break;
    case EventKind::compound_action_skipped:
      out << "Seat " << seat_number(*entry.actor)
          << " could no longer complete the next action at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::monopoly_taken:
    case EventKind::monopoly_activated:
      out << "Seat " << seat_number(*entry.actor)
          << (entry.kind == EventKind::monopoly_taken ? " took "
                                                      : " activated ");
      write_card(out, *entry.card);
      break;
    case EventKind::faction_drafted:
      out << "Seat " << seat_number(*entry.actor) << " drafted "
          << faction_name(*entry.drafted_faction);
      break;
    case EventKind::interrupt_recovered:
      out << "Seat " << seat_number(*entry.actor) << " recovered ";
      write_card(out, *entry.card);
      break;
    case EventKind::landmark_placed:
    case EventKind::landmark_used:
      out << "Seat " << seat_number(*entry.actor)
          << (entry.kind == EventKind::landmark_placed ? " placed " : " used ")
          << landmark_name(*entry.landmark) << " at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::starting_hand_kept:
      out << "Seat " << seat_number(*entry.actor)
          << " selected a starting hand";
      break;
    case EventKind::relay_scored:
      out << "Seat " << seat_number(*entry.actor)
          << " scored one point at the Relay Tower";
      break;
    case EventKind::virus_targeted:
      out << "Virus targeted " << virus_suit_name(*entry.target)
          << (entry.amount ? " (Exposed)" : "");
      break;
    case EventKind::virus_revealed:
      out << "Virus revealed ";
      write_card(out, *entry.card);
      break;
    case EventKind::virus_sampled:
      out << "Virus collected " << entry.amount << " Sample(s)";
      break;
    case EventKind::pieces_removed:
      if (entry.card)
        write_card(out, *entry.card);
      else
        out << "GNU Clean Install";
      out << " removed " << entry.amount << " piece(s) from seat "
          << seat_number(*entry.actor) << " at "
          << map.node(*entry.battle_node).name;
      break;
    }
    out << ".\n";
  }
  return out.str();
}

std::string_view status_message(CommandStatus status) {
  switch (status) {
  case CommandStatus::accepted:
    return "OK.";
  case CommandStatus::stale_revision:
    return "The match changed. Review the current view and try again.";
  case CommandStatus::wrong_turn:
    return "Wait for your turn.";
  case CommandStatus::already_drew:
    return "You already drew this turn.";
  case CommandStatus::empty_deck:
    return "The deck is empty.";
  case CommandStatus::card_not_in_hand:
    return "That card is unavailable in your hand.";
  case CommandStatus::move_requires_link:
    return "Choose nodes connected by an open movement link.";
  case CommandStatus::invalid_process_count:
    return "Choose a positive number of your processes at the origin.";
  case CommandStatus::move_requires_rule:
    return "You must rule the origin or destination.";
  case CommandStatus::battle_requires_two_sides:
    return "Choose a node with processes from both seats.";
  case CommandStatus::battle_response_required:
    return "Wait for the designated seat to respond to the battle.";
  case CommandStatus::no_battle_response:
    return "Battle responses require an open prompt.";
  case CommandStatus::invalid_interrupt:
    return "Choose a matching Interrupt in your hand or enter pass.";
  case CommandStatus::invalid_module:
    return "Choose a module card from your hand.";
  case CommandStatus::setup_required:
    return "Finish faction setup before starting play.";
  case CommandStatus::wrong_phase:
    return "That action is unavailable in the current phase.";
  case CommandStatus::action_limit:
    return "Microsoft has used its Run actions.";
  case CommandStatus::root_card_required:
    return "Run as Administrator requires a Root card from your hand.";
  case CommandStatus::invalid_build:
    return "Build requires an available service, an open slot at a ruled node, "
           "and the exact license payment from connected ruled nodes.";
  case CommandStatus::invalid_license:
    return "Issue License requires a License Generator, a matching card, and "
           "an "
           "available license.";
  case CommandStatus::choose_init_licenses:
    return "Allocate the remaining licenses among nodes with License "
           "Generators "
           "before ending Init.";
  case CommandStatus::invalid_roll_out:
    return "Roll Out is once per turn. If processes run short, choose "
           "locations up to the number available.";
  case CommandStatus::invalid_setup:
    return "Choose a legal corner, starting pieces and operator for the "
           "requested faction.";
  case CommandStatus::restore_response_required:
    return "Wait for Microsoft to respond to System Restore.";
  case CommandStatus::invalid_restore:
    return "System Restore requires an open prompt and a card matching the "
           "node of removal.";
  case CommandStatus::invalid_source:
    return "Choose the required number of distinct Source cards matching the "
           "node.";
  case CommandStatus::invalid_monopoly:
    return "Choose an available Monopoly, matching payment, or eligible "
           "activation.";
  case CommandStatus::draft_pick_required:
    return "The drafting seat must choose an unlocked faction before placing "
           "it.";
  case CommandStatus::invalid_target:
    return "Choose a participating opponent for an action that accepts a "
           "target.";
  case CommandStatus::invalid_bears_action:
    return "Choose an eligible Cell action, module, or destination.";
  case CommandStatus::bears_choice_required:
    return "Resolve the current Dancing Bears choice first.";
  case CommandStatus::invalid_crowd_action:
    return "Choose an eligible CrowdStrike card, Endpoint, or Reserve action.";
  case CommandStatus::crowd_response_required:
    return "Resolve the current CrowdStrike response or Review card.";
  case CommandStatus::defense_support_required:
    return "Assign the required hits among the defending supporters.";
  case CommandStatus::invalid_spacex_action:
    return "Choose an eligible SpaceX action, station, or payment.";
  case CommandStatus::spacex_choice_required:
    return "Resolve the current SpaceX or Orbital choice first.";
  case CommandStatus::invalid_scale_action:
    return "Choose an eligible Scale AI task, sample, site, or payment.";
  case CommandStatus::scale_bounty_required:
    return "Return the removed Data Sample to an off-grid region.";
  case CommandStatus::invalid_swarm_action:
    return "Choose an eligible AI Swarm action or payment.";
  case CommandStatus::swarm_choice_required:
    return "Resolve AI Swarm's current choice first.";
  case CommandStatus::locked_out:
    return "A face-up Lockout blocks moving from this node.";
  case CommandStatus::invalid_botnet_action:
    return "Choose an eligible Botnet action, Payload, or payment.";
  case CommandStatus::att_purchase_pending:
    return "Buy an AT&T service or enter end to continue Init.";
  case CommandStatus::invalid_att_action:
    return "Choose an eligible AT&T action, payment, or service.";
  case CommandStatus::aws_outage_required:
    return "AWS must choose a highest-tier service to return.";
  case CommandStatus::invalid_aws_action:
    return "Choose an eligible AWS action, site, or payment.";
  case CommandStatus::invalid_adoption:
    return "Choose a node eligible for a GNU Adoption token.";
  case CommandStatus::invalid_distribution:
    return "Choose an eligible GNU Distribution action and target.";
  case CommandStatus::copyleft_required:
    return "Wait for Microsoft to resolve Copyleft.";
  case CommandStatus::invalid_copyleft:
    return "Copyleft needs a matching card. Reveal only if you have none.";
  case CommandStatus::trim_repo_required:
    return "GNU must discard the requested number of Source cards.";
  case CommandStatus::gnu_order_required:
    return "The active seat must order the simultaneous GNU effects.";
  case CommandStatus::worm_refresh_required:
    return "Refresh up to three exhausted modules plus two per ready CPU.";
  case CommandStatus::invalid_worm_action:
    return "Choose a valid Worm action, module and destination.";
  case CommandStatus::worm_damage_required:
    return "Worm must choose the requested number of undamaged modules.";
  case CommandStatus::landmark_setup_required:
    return "Place the drawn landmark before faction setup.";
  case CommandStatus::invalid_landmark:
    return "Choose a legal landmark site and payment.";
  case CommandStatus::storage_hub_required:
    return "Resolve the Storage Hub prompt before continuing.";
  case CommandStatus::starting_hand_required:
    return "Each seat must keep three starting cards before play.";
  case CommandStatus::invalid_starting_hand:
    return "Choose three distinct cards from your starting hand.";
  case CommandStatus::invalid_open_link:
    return "Spend a card to open one closed link per Run where you have a "
           "piece.";
  case CommandStatus::invalid_virus_action:
    return "Choose a legal Virus target, card, and Sample payment.";
  case CommandStatus::worm_trim_required:
    return "Worm must remove enough modules to fit the inventory.";
  case CommandStatus::restore_order_required:
    return "The active seat must choose a listed node for System Restore.";
  case CommandStatus::choose_casualties:
    return "The seat taking losses must choose the requested battle "
           "casualties.";
  case CommandStatus::invalid_job:
    return "Choose a valid job and target in the current IBM column.";
  case CommandStatus::submit_job_required:
    return "IBM must submit one or two cards before ending Init.";
  case CommandStatus::run_job_required:
    return "IBM must finish its current queue. Use jobs to see the columns.";
  case CommandStatus::operator_required:
    return "IBM must choose an available operator after System ABEND.";
  case CommandStatus::cold_start_required:
    return "IBM must place its Cold Start pieces at an eligible node.";
  case CommandStatus::exchange_gift_required:
    return "Finish the Peer-to-Peer Exchange with gift CARD_ID.";
  case CommandStatus::init_order_required:
    return "Choose which Init effect is next with init-order CARD_ID.";
  case CommandStatus::compile_required:
    return "Build Automation requires a compilation with no compilation nodes.";
  case CommandStatus::before_roll_required:
    return "Resolve the before-roll effect before continuing the battle.";
  case CommandStatus::orchestration_required:
    return "Remote Orchestration requires a battle when a matching payment "
           "and legal attacker are available.";
  case CommandStatus::batch_move_required:
    return "Batch Processing requires a move before Run.";
  case CommandStatus::retry_attack_required:
    return "Wait for the attacker to enter retry-attack or pass.";
  case CommandStatus::movement_effect_required:
    return "Resolve the after-move effect or pass.";
  case CommandStatus::invalid_effect:
    return "That card effect is unavailable in the current state or timing "
           "window.";
  case CommandStatus::battle_effects_required:
    return "Finish the after-roll effects prompt before taking another action.";
  case CommandStatus::invalid_compilation_pieces:
    return "Choose one ready compilation service for each cost icon, on a node "
           "of the matching suit.";
  case CommandStatus::module_unavailable:
    return "That module is unavailable in the market.";
  case CommandStatus::match_finished:
    return "The match has a winner.";
  case CommandStatus::hand_limit:
    return "Discard down to five cards before ending the turn.";
  case CommandStatus::no_undo:
    return "Reached the beginning of the match.";
  case CommandStatus::no_redo:
    return "Reached the end of the match history.";
  }
  return "Invalid command.";
}

}  // namespace

std::string format_log(std::span<const LogEntry> log, const BoardMap &map) {
  return render_log(log, map);
}

std::string_view cli_help() {
  return "Commands: view, board, market, log, draw, discard CARD_ID, compile "
         "CARD_ID NODE..., move FROM TO "
         "COUNT, battle NODE, interrupt CARD_ID, pass, end, undo, redo, help, "
         "quit\n"
         "Microsoft Run: march FROM TO COUNT [FROM TO COUNT], admin CARD_ID, "
         "build TYPE NODE [PAYMENT ...], issue CARD_ID NODE, roll-out [NODE "
         "...]\n"
         "Select an opponent with target SEAT COMMAND.\n"
         "Action modifiers: abstract EFFECT_ID CARD_ID SUIT COMMAND | "
         "sudo EFFECT_ID PAYMENT_ID NODE COMMAND\n";
}

static std::string execute_request(MatchSession &match, Seat viewer,
                                   Revision expected, bool controls_history,
                                   std::string_view input,
                                   bool preview = false) {
  const auto &map = match.board_map();
#ifdef SUDO_GAME_TERMINAL
  if (input == "screen") {
    return render_terminal(match.view_for(viewer),
                           render_log(match.log_for(viewer), map),
                           controls_history);
  }
#endif
  if (input == "help") {
    return std::string(cli_help());
  }
  if (input == "view") {
    return render_view(match.view_for(viewer));
  }
  if (input == "board") {
    return render_board(match.view_for(viewer));
  }
  if (input == "jobs") {
    const auto queue = match.view_for(viewer).ibm_queue;
    return queue ? render_jobs(*queue) : "This match has no IBM queue.\n";
  }
  if (input == "market") {
    return render_market(match.view_for(viewer));
  }
  if (input == "log") {
    return render_log(match.log_for(viewer), map);
  }

  if (input == "discard-pile") {
    const auto view = match.view_for(viewer);
    if (view.public_discards.empty())
      return "No cards available to salvage.\n";
    std::ostringstream out;
    for (const auto &card : view.public_discards) {
      out << card.id << ' ';
      write_card(out, card.face);
      out << '\n';
    }
    return out.str();
  }

  ActionModifiers modifiers;
  std::optional<Seat> opponent;
  const auto word = [&] {
    const auto first = input.find_first_not_of(" \t");
    input.remove_prefix(first == std::string_view::npos ? input.size() : first);
    const auto end = input.find_first_of(" \t");
    const auto result = input.substr(0, end);
    input.remove_prefix(result.size());
    return result;
  };
  if (input.starts_with("target ")) {
    word();
    opponent = parse_seat_number(word(), match.player_count());
    const auto first = input.find_first_not_of(" \t");
    input.remove_prefix(first == std::string_view::npos ? input.size() : first);
    if (!opponent || input.empty())
      return "Usage: target SEAT COMMAND\n";
  }
  while (input.starts_with("abstract ") || input.starts_with("sudo ")) {
    const auto kind = word();
    const auto effect = parse_card_id(word());
    const auto card = parse_card_id(word());
    const auto target = word();
    const auto next = input.find_first_not_of(" \t");
    input.remove_prefix(next == std::string_view::npos ? input.size() : next);
    if (kind == "abstract") {
      const auto suit = std::ranges::find(action_suits, target);
      if (!effect || !card || suit == action_suits.end() ||
          modifiers.abstraction || input.empty())
        return "Usage: abstract EFFECT_ID CARD_ID Compute|Storage|Network|Root "
               "COMMAND\n";
      modifiers.abstraction = AbstractionUse{
          *effect, *card, static_cast<ActionSuit>(suit - action_suits.begin())};
    } else {
      const auto node = map.find_node(target);
      if (!effect || !card || !node || modifiers.sudo || input.empty())
        return "Usage: sudo EFFECT_ID PAYMENT_ID NODE COMMAND\n";
      modifiers.sudo = SudoUse{*effect, *card, *node};
    }
  }

  const auto submit = [&](Command command) {
    if (opponent) {
      const auto targetable = std::visit(
          [](const auto &action) -> std::optional<TargetableAction> {
            if constexpr (std::is_constructible_v<TargetableAction,
                                                  decltype(action)>)
              return TargetableAction{action};
            return std::nullopt;
          },
          command);
      if (!targetable)
        return CommandStatus::invalid_target;
      command = TargetedAction{*opponent, *targetable};
    }
    return match.submit(viewer, expected, std::move(command), modifiers,
                        preview);
  };
  CommandStatus status;
  if (const auto setup = input.starts_with("setup-") ? parse_setup(input, map)
                                                     : std::nullopt) {
    status = submit(*setup);
  } else if (input.starts_with("setup-bears ")) {
    std::istringstream fields{std::string(input.substr(12))};
    std::string word, extra;
    BearsSetup setup{};
    constexpr auto usage =
        "Usage: setup-bears PROFILE REGION PROFILE REGION PROFILE REGION\n";
    for (std::size_t i = 0; i < setup.profiles.size(); ++i) {
      const auto profile =
          fields >> word ? parse_cell_profile(word) : std::nullopt;
      const auto region = fields >> word ? map.find_region(word) : std::nullopt;
      if (!profile || !region)
        return usage;
      setup.profiles[i] = *profile;
      setup.regions[i] = *region;
    }
    if (fields >> extra)
      return usage;
    status = submit(SetupCommand{setup});
  } else if (input.starts_with("bears compile ")) {
    const auto parsed = parse_compile(input.substr(14), map);
    if (!parsed)
      return "Usage: bears compile CARD_ID NODE ...\n";
    if (const auto *choice = std::get_if<CompileWithChoice>(&*parsed))
      status =
          submit(BearsAction{BearsCompile{choice->compile, choice->choice}});
    else
      status = submit(
          BearsAction{BearsCompile{std::get<CompileModule>(*parsed), {}}});
  } else if (input.starts_with("bears ")) {
    std::istringstream fields{std::string(input.substr(6))};
    std::string verb, word, extra;
    fields >> verb;
    constexpr auto usage = "Enter help for Dancing Bears actions.\n";
    BearsAction action;
    if (verb == "ready") {
      const auto cell = fields >> word ? parse_card_id(word) : std::nullopt;
      if (!cell || *cell == 0)
        return usage;
      std::optional<RegionId> place;
      if (fields >> word && !(place = map.find_region(word)))
        return usage;
      action = ReadyBearsCell{static_cast<std::size_t>(*cell - 1), place};
    } else if (verb == "move") {
      if (!(fields >> word))
        return usage;
      std::optional<CampusLocation> site;
      if (const auto node = map.find_node(word))
        site = *node;
      else if (const auto region = map.find_region(word))
        site = *region;
      const auto count = fields >> word ? parse_card_id(word) : std::nullopt;
      if (!site || !count)
        return usage;
      action = BearsMove{*site, *count};
    } else if (verb == "battle") {
      BearsBattle battle{};
      if (fields >> word) {
        if (word != "-" &&
            !(battle.defender = parse_seat_number(word, match.player_count())))
          return usage;
        if (fields >> word && !(battle.escape = map.find_region(word)))
          return usage;
      }
      action = battle;
    } else if (verb == "take") {
      const auto owner = fields >> word
                             ? parse_seat_number(word, match.player_count())
                             : std::nullopt;
      const auto module = fields >> word ? parse_card_id(word) : std::nullopt;
      if (!owner || !module || *module == 0 ||
          *module > module_index(Module::count))
        return usage;
      action = BearsAcquireModule{*owner, static_cast<Module>(*module - 1)};
    } else if (verb == "op") {
      constexpr std::array names{"dash",     "assault", "skirmish", "escape",
                                 "mobilize", "cache",   "bootstrap"};
      if (!(fields >> word))
        return usage;
      const auto choice = std::ranges::find(names, word);
      if (choice == names.end())
        return usage;
      StartBearsOperation operation{
          static_cast<BearsOperation>(choice - names.begin()), {}};
      while (fields >> word) {
        const auto module = parse_card_id(word);
        if (!module || *module == 0)
          return usage;
        operation.payments.push_back(*module - 1);
      }
      action = std::move(operation);
    } else if (verb == "finish") {
      action = FinishBearsOperation{};
    } else if (verb == "recruit") {
      const auto node = fields >> word ? map.find_node(word) : std::nullopt;
      const auto card = fields >> word ? parse_card_id(word) : std::nullopt;
      if (!node || !card)
        return usage;
      action = BearsRecruit{*node, *card};
    } else if (verb == "release") {
      std::optional<NodeId> node;
      if (fields >> word && word != "pass" && !(node = map.find_node(word)))
        return usage;
      action = ReleaseBearsAssets{node};
    } else if (verb == "release-seat") {
      const auto owner = fields >> word
                             ? parse_seat_number(word, match.player_count())
                             : std::nullopt;
      if (!owner)
        return usage;
      action = ChooseAssetRelease{*owner};
    } else if (verb == "capture" || verb == "disperse") {
      const auto region = fields >> word ? map.find_region(word) : std::nullopt;
      if (!region)
        return usage;
      action = verb == "capture" ? BearsAction{ChooseBearsCapture{*region}}
                                 : BearsAction{ResolveBearsDisperse{*region}};
    } else if (verb == "ability") {
      if (!(fields >> word) || (word != "use" && word != "pass"))
        return usage;
      action = ChooseBearsBattleAbility{word == "use"};
    } else {
      return usage;
    }
    if (fields >> extra)
      return usage;
    status = submit(action);
  } else if (input.starts_with("setup-crowdstrike ")) {
    std::istringstream fields{std::string(input.substr(18))};
    std::string word, extra;
    const auto home = fields >> word ? map.find_node(word) : std::nullopt;
    const auto post = fields >> word ? map.find_node(word) : std::nullopt;
    if (!home || !post || fields >> extra)
      return "Usage: setup-crowdstrike HOME POST\n";
    status = submit(SetupCommand{CrowdStrikeSetup{*home, *post}});
  } else if (input.starts_with("exception ") &&
             map.find_node(input.substr(10)) &&
             !match.view_for(viewer).battle) {
    const auto site = map.find_node(input.substr(10));
    if (!site)
      return "Usage: exception NODE\n";
    status = submit(CrowdException{*site});
  } else if (input.starts_with("support-losses ")) {
    std::istringstream fields{std::string(input.substr(15))};
    ChooseDefenseSupport support{};
    std::string extra;
    if (!(fields >> support.crowdstrike >> support.orbital) || fields >> extra)
      return "Usage: support-losses CROWDSTRIKE_COUNT ORBITAL_COUNT\n";
    status = submit(support);
  } else if (input.starts_with("crowd ")) {
    std::istringstream fields{std::string(input.substr(6))};
    std::string verb, word, extra;
    fields >> verb;
    constexpr auto usage = "Enter help for CrowdStrike actions.\n";
    if (verb == "respond") {
      CrowdRespondException response{};
      if (!(fields >> word))
        return usage;
      if (word == "store")
        response.store = true;
      else if (word != "pass") {
        const auto count = parse_card_id(word);
        if (!count)
          return usage;
        response.deploy = *count;
      }
      if (fields >> extra)
        return usage;
      status = submit(response);
    } else {
      CrowdAction action;
      if (verb == "secure") {
        CrowdSecure secure{};
        if (!read_nodes(fields, secure.remove, map))
          return usage;
        action = std::move(secure);
      } else if (verb == "release-reserves") {
        const auto count = fields >> word ? parse_card_id(word) : std::nullopt;
        if (!count)
          return usage;
        action = CrowdReleaseReserves{*count};
      } else {
        const auto card = fields >> word ? parse_card_id(word) : std::nullopt;
        if (!card)
          return usage;
        if (verb == "move") {
          const auto move = read_move(fields, map);
          if (!move)
            return usage;
          action = CrowdMove{*card, *move};
        } else if (verb == "review") {
          if (!(fields >> word))
            return usage;
          constexpr std::array options{"return", "evict", "enforce", "release"};
          const auto choice = std::ranges::find(options, word);
          if (choice == options.end())
            return usage;
          CrowdReview review{
              *card, static_cast<CrowdReviewMode>(choice - options.begin()),
              {},    {},
              {},    false};
          if (review.mode != CrowdReviewMode::return_card) {
            review.node = fields >> word ? map.find_node(word) : std::nullopt;
            if (!review.node)
              return usage;
          }
          if (review.mode == CrowdReviewMode::evict) {
            review.destination =
                fields >> word ? map.find_node(word) : std::nullopt;
            if (!review.destination)
              return usage;
            if (fields >> word) {
              review.defender = parse_seat_number(word, match.player_count());
              if (!review.defender)
                return usage;
            }
          } else if (review.mode == CrowdReviewMode::release) {
            if (!(fields >> word) || (word != "reserve" && word != "score"))
              return usage;
            review.reserve_released = word == "reserve";
          }
          action = review;
        } else {
          const auto node = fields >> word ? map.find_node(word) : std::nullopt;
          if (!node)
            return usage;
          if (verb == "recruit")
            action = CrowdRecruit{*card, *node};
          else if (verb == "install") {
            const auto count =
                fields >> word ? parse_card_id(word) : std::optional<CardId>{0};
            if (!count)
              return usage;
            action = CrowdInstall{*card, *node, *count};
          } else if (verb == "battle") {
            std::optional<Seat> defender;
            if (fields >> word) {
              defender = parse_seat_number(word, match.player_count());
              if (!defender)
                return usage;
            }
            action = CrowdBattle{*card, *node, defender};
          } else {
            return usage;
          }
        }
      }
      if (fields >> extra)
        return usage;
      status = submit(action);
    }
  } else if (input.starts_with("setup-spacex ")) {
    const auto node = map.find_node(input.substr(13));
    if (!node)
      return "Usage: setup-spacex NODE\n";
    status = submit(SetupCommand{SpaceXSetup{*node}});
  } else if (input == "constellation" || input == "deck-draw") {
    status = submit(DrawFromConstellation{input == "constellation"});
  } else if (input.starts_with("open-access ")) {
    std::istringstream fields{std::string(input.substr(12))};
    std::string word, extra;
    const auto node = fields >> word ? map.find_node(word) : std::nullopt;
    std::optional<CardId> payment;
    if (!node || (fields >> word && !(payment = parse_card_id(word))) ||
        fields >> extra)
      return "Usage: open-access NODE [CARD_ID]\n";
    status = submit(OpenStarLink{*node, payment});
  } else if (input.starts_with("spectrum ")) {
    const auto suit = std::ranges::find(action_suits, input.substr(9));
    if (suit - action_suits.begin() >= 3)
      return "Usage: spectrum Compute|Storage|Network\n";
    status = submit(SpectrumAllocation{
        static_cast<std::size_t>(suit - action_suits.begin())});
  } else if (input.starts_with("onboard ")) {
    const auto action = parse_compile(input.substr(8), map);
    if (!action)
      return "Usage: onboard CARD_ID NODE ...\n";
    if (const auto *choice = std::get_if<CompileWithChoice>(&*action))
      status = submit(OrbitalSyncCompile{
          choice->compile.card, choice->compile.nodes, choice->choice});
    else {
      const auto &compile = std::get<CompileModule>(*action);
      status = submit(OrbitalSyncCompile{compile.card, compile.nodes, {}});
    }
  } else if (input.starts_with("spacex ")) {
    std::istringstream fields{std::string(input.substr(7))};
    std::string verb, word, extra;
    fields >> verb;
    constexpr auto usage = "Enter help for SpaceX actions.\n";
    SpaceXAction action;
    if (verb == "reinforce") {
      action = SpaceXReinforce{};
    } else if (verb == "reconnect") {
      SpaceXReconnect reconnect{};
      if (!read_nodes(fields, reconnect.nodes, map))
        return usage;
      action = std::move(reconnect);
    } else if (verb == "uplink") {
      const auto card = fields >> word ? parse_card_id(word) : std::nullopt;
      if (!card)
        return usage;
      std::optional<std::size_t> suit;
      if (fields >> word) {
        const auto selected = std::ranges::find(action_suits, word);
        if (selected - action_suits.begin() >= 3)
          return usage;
        suit = selected - action_suits.begin();
      }
      action = SpaceXUplink{*card, suit};
    } else if (verb == "finish") {
      if (!(fields >> word))
        return usage;
      constexpr std::array choices{"pass", "station", "battle"};
      const auto choice = std::ranges::find(choices, word);
      if (choice == choices.end())
        return usage;
      std::optional<Seat> defender;
      if (fields >> word) {
        defender = parse_seat_number(word, match.player_count());
        if (!defender)
          return usage;
      }
      action = SpaceXFinishDeploy{
          static_cast<SpaceXDeployResult>(choice - choices.begin()), defender};
    } else {
      const auto node = fields >> word ? map.find_node(word) : std::nullopt;
      if (!node)
        return usage;
      if (verb == "escalate")
        action = SpaceXEscalate{*node};
      else if (verb == "deploy")
        action = SpaceXDeploy{*node};
      else if (verb == "move") {
        const auto count = fields >> word ? parse_card_id(word) : std::nullopt;
        if (!count)
          return usage;
        action = SpaceXDeployMove{*node, *count};
      } else if (verb == "retaliate") {
        std::optional<Seat> defender;
        if (fields >> word) {
          defender = parse_seat_number(word, match.player_count());
          if (!defender)
            return usage;
        }
        action = SpaceXRetaliate{*node, defender};
      } else {
        return usage;
      }
    }
    if (fields >> extra)
      return usage;
    status = submit(action);
  } else if (input.starts_with("setup-scale ")) {
    std::istringstream fields{std::string(input.substr(12))};
    std::string word, extra;
    const auto home = fields >> word ? map.find_node(word) : std::nullopt;
    const auto edge = fields >> word ? map.find_node(word) : std::nullopt;
    if (!home || !edge || fields >> extra)
      return "Usage: setup-scale HOME EDGE_NODE\n";
    status = submit(SetupCommand{ScaleSetup{*home, *edge}});
  } else if (input.starts_with("scale ")) {
    std::istringstream fields{std::string(input.substr(6))};
    std::string verb, word, extra;
    fields >> verb;
    constexpr auto usage = "Enter help for Scale AI actions.\n";
    const auto number = [&]() -> std::optional<std::size_t> {
      const auto value = fields >> word ? parse_card_id(word) : std::nullopt;
      if (!value || *value == 0)
        return std::nullopt;
      return *value - 1;
    };
    const auto node = [&]() {
      return fields >> word ? map.find_node(word) : std::nullopt;
    };
    const auto column = [&]() -> std::optional<ScaleColumn> {
      if (!(fields >> word))
        return std::nullopt;
      constexpr std::array names{"move", "extract", "curate"};
      const auto index = std::ranges::find(names, word);
      if (index == names.end())
        return std::nullopt;
      return static_cast<ScaleColumn>(index - names.begin());
    };
    ScaleAction action;
    if (verb == "deploy") {
      const auto site = node();
      const auto center = number();
      const auto sided = fields >> word && (word == "front" || word == "back");
      if (!site || !center || !sided)
        return usage;
      action = ScaleDeploy{*site, *center, word == "back"};
    } else if (verb == "pack") {
      const auto center = number();
      if (!center)
        return usage;
      action = ScalePack{*center};
    } else if (verb == "recruit") {
      const auto site = node();
      const auto card = fields >> word ? parse_card_id(word) : std::nullopt;
      if (!site || !card)
        return usage;
      action = ScaleRecruit{*site, *card};
    } else if (verb == "move") {
      const auto task = number();
      const auto movement = read_move(fields, map);
      if (!task || !movement)
        return usage;
      ScaleWorkflowMove move{*task, *movement, {}};
      while (fields >> word) {
        const auto sample = parse_card_id(word);
        if (!sample || *sample == 0)
          return usage;
        move.samples.push_back(*sample - 1);
      }
      action = std::move(move);
    } else if (verb == "extract" || verb == "curate") {
      const auto task = number();
      const auto site = node();
      if (!task || !site)
        return usage;
      if (verb == "extract") {
        ScaleExtract extract{*task, *site, {}, {}};
        if (fields >> word) {
          if (word != "-") {
            const auto sample = parse_card_id(word);
            if (!sample || *sample == 0)
              return usage;
            extract.sample = *sample - 1;
          }
          if (fields >> word) {
            extract.defender = parse_seat_number(word, match.player_count());
            if (!extract.defender)
              return usage;
          }
        }
        action = extract;
      } else {
        ScaleCurate curate{*task, *site, {}};
        while (fields >> word) {
          const auto sample = parse_card_id(word);
          if (!sample || *sample == 0)
            return usage;
          curate.samples.push_back(*sample - 1);
        }
        action = std::move(curate);
      }
    } else if (verb == "schedule") {
      ScaleSchedule schedule{};
      while (fields >> word) {
        const auto card = parse_card_id(word);
        const auto destination = column();
        if (!card || !destination)
          return usage;
        schedule.cards.emplace_back(*card, *destination);
      }
      action = std::move(schedule);
    } else if (verb == "shift") {
      const auto from = column();
      const auto task = number();
      const auto to = column();
      if (!from || !task || !to)
        return usage;
      action = ScaleShiftTask{*from, *task, *to};
    } else if (verb == "bounty") {
      const auto region = fields >> word ? map.find_region(word) : std::nullopt;
      if (!region)
        return usage;
      action = ScaleReturnSample{*region};
    } else {
      return usage;
    }
    if (fields >> extra)
      return usage;
    status = submit(action);
  } else if (input.starts_with("setup-swarm ")) {
    const auto node = map.find_node(input.substr(12));
    if (!node)
      return "Usage: setup-swarm NODE\n";
    status = submit(SetupCommand{SwarmSetup{*node}});
  } else if (input.starts_with("swarm compile ")) {
    const auto body = input.substr(14);
    const auto split = body.find(' ');
    const auto choice = body.substr(0, split);
    const auto compile = split == std::string_view::npos
                             ? std::nullopt
                             : parse_compile(body.substr(split + 1), map);
    if (!compile || (choice != "keep" && choice != "score"))
      return "Usage: swarm compile keep|score CARD_ID NODE ...\n";
    if (const auto *selected = std::get_if<CompileWithChoice>(&*compile))
      status = submit(
          SwarmCompile{selected->compile, selected->choice, choice == "keep"});
    else
      status = submit(SwarmCompile{
          std::get<CompileModule>(*compile), {}, choice == "keep"});
  } else if (input.starts_with("swarm ")) {
    std::istringstream fields{std::string(input.substr(6))};
    std::string verb, arg, extra;
    fields >> verb;
    constexpr auto usage = "Enter help for AI Swarm actions.\n";
    SwarmAction command;
    if (verb == "objective") {
      const auto objective = fields >> arg ? parse_card_id(arg) : std::nullopt;
      if (!objective || *objective == 0 || *objective > swarm_objectives.size())
        return usage;
      command =
          ChooseSwarmObjective{static_cast<SwarmObjective>(*objective - 1)};
    } else if (verb == "grow" || verb == "failover" || verb == "advance" ||
               verb == "battle" || verb == "loot") {
      const auto node = fields >> arg ? map.find_node(arg) : std::nullopt;
      if (!node)
        return usage;
      if (verb == "grow")
        command = SwarmGrowOverload{*node};
      else if (verb == "failover")
        command = SwarmFailover{*node};
      else if (verb == "advance") {
        const auto count = fields >> arg ? parse_card_id(arg) : std::nullopt;
        if (!count)
          return usage;
        command = SwarmAdvanceMove{*node, *count};
      } else {
        std::optional<Seat> defender;
        if (fields >> arg) {
          defender = parse_seat_number(arg, match.player_count());
          if (!defender)
            return usage;
        }
        command = SwarmBattle{*node, defender, verb == "loot"};
      }
    } else if (verb == "overload" || verb == "build") {
      const auto card = fields >> arg ? parse_card_id(arg) : std::nullopt;
      const auto node = fields >> arg ? map.find_node(arg) : std::nullopt;
      if (!card || !node)
        return usage;
      command = verb == "overload"
                    ? SwarmAction{SwarmPlaceOverload{*card, *node}}
                    : SwarmAction{SwarmBuild{*card, *node}};
    } else if (verb == "roll")
      command = SwarmRollOverload{};
    else if (verb == "next")
      command = SwarmFinishAdvance{};
    else if (verb == "fault") {
      SwarmFaultTolerance response{};
      if (!read_nodes(fields, response.nodes, map))
        return usage;
      command = std::move(response);
    } else if (verb == "take" || verb == "allocate") {
      std::vector<Module> modules;
      while (fields >> arg) {
        const auto index = parse_card_id(arg);
        if (!index || *index < 1 || *index > module_index(Module::count))
          return usage;
        modules.push_back(static_cast<Module>(*index - 1));
      }
      if (modules.empty() || (verb == "take" && modules.size() != 1))
        return usage;
      command = verb == "take"
                    ? SwarmAction{SwarmLootModule{modules.front()}}
                    : SwarmAction{SwarmRackAllocation{std::move(modules)}};
    } else if (verb == "replace") {
      if (!(fields >> arg) || (arg != "command" && arg != "capacity"))
        return usage;
      const auto command_track = arg == "command";
      if (fields >> arg) {
        const auto index = parse_card_id(arg);
        if (!index || *index == 0)
          return usage;
        command = SwarmRackReplacement{command_track, *index - 1};
      } else {
        command = SwarmRackReplacement{command_track, {}};
      }
    } else {
      return usage;
    }
    if (fields >> extra)
      return usage;
    status = submit(command);
  } else if (input.starts_with("setup-botnet ")) {
    std::istringstream fields{std::string(input.substr(13))};
    BotnetSetup setup{};
    constexpr auto usage = "Usage: setup-botnet COMPUTE STORAGE NETWORK "
                           "[HOMELAND PAYLOAD]\n";
    std::string name, type, extra;
    for (auto &site : setup.ordinary_nodes) {
      const auto node = fields >> name ? map.find_node(name) : std::nullopt;
      if (!node)
        return usage;
      site = *node;
    }
    if (fields >> name) {
      if (!(fields >> type) || fields >> extra)
        return usage;
      setup.homeland = map.find_node(name);
      setup.payload = parse_botnet_payload(type);
      if (!setup.homeland || !setup.payload)
        return usage;
    }
    status = submit(SetupCommand{setup});
  } else if (input.starts_with("probe ")) {
    std::istringstream fields{std::string(input.substr(6))};
    std::string name, guess, number, extra;
    constexpr auto usage =
        "Usage: probe NODE ddos|lockout|blackmail|phishing CARD_ID\n";
    if (!(fields >> name >> guess >> number) || fields >> extra)
      return usage;
    const auto node = map.find_node(name);
    const auto payload = parse_botnet_payload(guess);
    const auto card = parse_card_id(number);
    if (!node || !payload || !card)
      return usage;
    status = submit(ProbeBotnet{*node, *payload, *card});
  } else if (input.starts_with("botnet ")) {
    std::istringstream fields{std::string(input.substr(7))};
    std::string verb, word, extra;
    constexpr auto usage = "Enter help for Botnet actions.\n";
    fields >> verb;
    if (verb == "overtime") {
      if (fields >> extra)
        return usage;
      status = submit(BotnetAction{BotnetOvertime{}});
    } else if (verb == "recruit") {
      if (!(fields >> word))
        return usage;
      const auto card = parse_card_id(word);
      if (!card)
        return usage;
      BotnetRecruit recruit{*card, {}, {}};
      while (fields >> word) {
        constexpr std::array suits{"Compute", "Storage", "Network"};
        if (const auto suit = std::ranges::find(suits, word);
            suit != suits.end() && !recruit.root_suit && recruit.sites.empty())
          recruit.root_suit = suit - suits.begin();
        else if (const auto site = map.find_node(word))
          recruit.sites.push_back(*site);
        else
          return usage;
      }
      status = submit(BotnetAction{std::move(recruit)});
    } else {
      if (!(fields >> word))
        return usage;
      const auto node = map.find_node(word);
      if (!node)
        return usage;
      if (verb == "flip" && !(fields >> extra)) {
        status = submit(BotnetAction{FlipBotnetPayload{*node}});
      } else if (verb == "plant" && fields >> word && !(fields >> extra)) {
        const auto payload = parse_botnet_payload(word);
        if (!payload)
          return usage;
        status = submit(BotnetAction{PlantBotnetPayload{*node, *payload}});
      } else if (verb == "swap" && fields >> word && !(fields >> extra)) {
        const auto other = map.find_node(word);
        if (!other)
          return usage;
        status = submit(BotnetAction{SwapBotnetPayloads{*node, *other}});
      } else {
        return usage;
      }
    }
  } else if (input.starts_with("setup-att ")) {
    std::istringstream fields{std::string(input.substr(10))};
    AttSetup setup{};
    constexpr auto usage =
        "Usage: setup-att NODE NODE NODE NODE DATA TRANSIT LEASE\n";
    for (auto &site : setup.nodes) {
      std::string name;
      const auto node = fields >> name ? map.find_node(name) : std::nullopt;
      if (!node)
        return usage;
      site = *node;
    }
    if (!read_att_prices(fields, setup.prices))
      return usage;
    status = submit(SetupCommand{setup});
  } else if (input.starts_with("buy-att ")) {
    const auto purchase = parse_att_purchase(input.substr(8));
    if (!purchase)
      return "Usage: buy-att data CARD_ID|transit|lease [WORM_MODULE_INDEX "
             "...]\n";
    status = submit(*purchase);
  } else if (input.starts_with("att ")) {
    const auto action =
        parse_att_action(input.substr(4), map, match.player_count());
    if (!action)
      return "Enter help for AT&T actions.\n";
    status = submit(*action);
  } else if (input.starts_with("aws-outage ")) {
    const auto index = parse_card_id(input.substr(11));
    if (!index || *index < 1 || *index > aws_catalog.size())
      return "Usage: aws-outage SERVICE_INDEX\n";
    status = submit(ChooseAwsOutage{static_cast<AwsService>(*index - 1)});
  } else if (input.starts_with("aws-service ")) {
    const auto service =
        parse_aws_service(input.substr(12), map, match.player_count());
    if (!service)
      return "Usage: aws-service INDEX [LAMBDA_COPY_INDEX] [again] "
             "[build|move|transfer|battle|spend ...]\n";
    status = submit(*service);
  } else if (input == "aws-recruit") {
    status = submit(AwsAction{AwsRecruit{}});
  } else if (input.starts_with("aws-build ") ||
             input.starts_with("aws-connect ") ||
             input.starts_with("aws-transfer ") ||
             input.starts_with("aws-enable ")) {
    std::istringstream fields{std::string(input)};
    std::string command, first, second, third, last, extra;
    fields >> command;
    if (command == "aws-enable") {
      if (!(fields >> first))
        return "Usage: aws-enable SERVICE_INDEX CARD_ID ...\n";
      const auto service = parse_card_id(first);
      if (!service || *service < 1 || *service > aws_catalog.size())
        return "Choose a service index from the AWS Catalog.\n";
      AwsEnable enable{static_cast<AwsService>(*service - 1), {}};
      while (fields >> first) {
        const auto card = parse_card_id(first);
        if (!card || enable.cards.size() >= 4)
          return "Choose up to four distinct card IDs.\n";
        enable.cards.push_back(*card);
      }
      status = submit(AwsAction{std::move(enable)});
    } else if (!(fields >> first >> second >> third)) {
      return "Enter help for AWS commands.\n";
    } else if (command == "aws-build") {
      const auto card = parse_card_id(first);
      const auto node = map.find_node(second);
      if (!card || !node || (third != "data" && third != "billing") ||
          fields >> extra)
        return "Usage: aws-build CARD_ID NODE data|billing\n";
      status = submit(AwsAction{
          AwsBuild{*card, *node,
                   third == "data" ? AwsCenter::data : AwsCenter::billing}});
    } else if (command == "aws-transfer") {
      const auto node = map.find_node(first);
      const auto count = parse_card_id(second);
      if (!node || !count || (third != "in" && third != "out") ||
          fields >> extra)
        return "Usage: aws-transfer NODE COUNT in|out\n";
      status = submit(AwsAction{AwsCloudMove{*node, *count, third == "in"}});
    } else {
      const auto card = parse_card_id(first);
      const auto node = map.find_node(second);
      const auto count = parse_card_id(third);
      std::optional<NodeId> replace;
      if ((fields >> last) && !(replace = map.find_node(last)))
        return "Choose a Gateway node to replace.\n";
      if (!card || !node || !count || fields >> extra)
        return "Usage: aws-connect CARD_ID NODE COUNT [REPLACE_NODE]\n";
      status = submit(AwsAction{AwsConnect{*card, *node, *count, replace}});
    }
  } else if (input.starts_with("place-landmark ")) {
    const auto node = map.find_node(input.substr(15));
    if (!node)
      return "Usage: place-landmark NODE\n";
    status = submit(PlaceLandmark{*node});
  } else if (input.starts_with("black-market ") ||
             input.starts_with("network-hub ") ||
             input.starts_with("peering-hub ")) {
    const auto command = input.substr(0, input.find(' '));
    const auto kind = command == "black-market"  ? LandmarkKind::black_market
                      : command == "network-hub" ? LandmarkKind::network_hub
                                                 : LandmarkKind::peering_hub;
    std::istringstream fields{std::string(input.substr(command.size() + 1))};
    UseLandmark use{kind, {}, {}};
    std::string id;
    const int cards = kind == LandmarkKind::black_market ? 2 : 1;
    for (int index = 0; index < cards; ++index) {
      fields >> id;
      const auto card = parse_card_id(id);
      if (!fields || !card)
        return "Provide the card ID(s) shown in your hand.\n";
      use.cards.push_back(*card);
    }
    if (kind == LandmarkKind::peering_hub) {
      fields >> id;
      use.target = map.find_node(id);
      if (!fields || !use.target)
        return "Usage: peering-hub CARD_ID NODE\n";
    }
    if (fields >> id)
      return "Unexpected argument in landmark command.\n";
    status = submit(use);
  } else if (input.starts_with("draft ")) {
    const auto faction = parse_faction(input.substr(6));
    if (!faction)
      return "Usage: draft microsoft|ibm|gnu|worm|virus|aws|att|botnet\n";
    status = submit(DraftFaction{*faction});
  } else if (input.starts_with("keep ")) {
    std::istringstream fields{std::string(input.substr(5))};
    KeepStartingHand keep{};
    for (auto &id : keep.cards) {
      std::string text;
      fields >> text;
      const auto card = parse_card_id(text);
      if (!card)
        return "Usage: keep CARD_ID CARD_ID CARD_ID\n";
      id = *card;
    }
    std::string extra;
    if (fields >> extra)
      return "Usage: keep CARD_ID CARD_ID CARD_ID\n";
    status = submit(keep);
  } else if (input.starts_with("open-link ")) {
    std::istringstream fields{std::string(input.substr(10))};
    std::string first, second, id, extra;
    if (!(fields >> first >> second >> id) || fields >> extra)
      return "Usage: open-link FROM TO CARD_ID\n";
    const auto from = map.find_node(first);
    const auto to = map.find_node(second);
    const auto card = parse_card_id(id);
    if (!from || !to || !card)
      return "Usage: open-link FROM TO CARD_ID\n";
    status = submit(OpenLink{*from, *to, *card});
  } else if (input.starts_with("shuttle ")) {
    std::istringstream fields{std::string(input.substr(8))};
    auto move = read_move(fields, map);
    std::string extra;
    if (!move || fields >> extra)
      return "Usage: shuttle FROM TO COUNT\n";
    move->shuttle = true;
    status = submit(*move);
  } else if (input.starts_with("virus-score ") || input.starts_with("store ") ||
             input.starts_with("infect ") || input.starts_with("replicate ")) {
    const auto split = input.find(' ');
    const auto name = input.substr(0, split);
    const auto kind = name == "infect"        ? VirusRunKind::infect
                      : name == "replicate"   ? VirusRunKind::replicate
                      : name == "virus-score" ? VirusRunKind::score
                                              : VirusRunKind::store;
    std::istringstream fields{std::string(input.substr(split + 1))};
    std::string id, destination, extra;
    fields >> id;
    const auto card = parse_card_id(id);
    std::optional<NodeId> node;
    if (fields >> destination) {
      node = map.find_node(destination);
      if (!node || fields >> extra)
        return "Usage: infect|replicate CARD_ID NODE or virus-score|store "
               "CARD_ID\n";
    }
    if (!card)
      return "Usage: infect|replicate CARD_ID NODE or virus-score|store "
             "CARD_ID\n";
    status = submit(VirusAction{VirusRun{kind, *card, node}});
  } else if (input.starts_with("raid ")) {
    const auto arguments = input.substr(5);
    if (const auto node = map.find_node(arguments)) {
      status = submit(VirusAction{VirusRaid{*node, {}, true}});
    } else {
      std::istringstream fields{std::string(arguments)};
      const auto move = read_move(fields, map);
      std::string follow, extra;
      const bool battle = static_cast<bool>(fields >> follow);
      if (!move || (battle && follow != "battle") || fields >> extra)
        return "Usage: raid NODE or raid FROM TO COUNT [battle]\n";
      status = submit(VirusAction{VirusRaid{move->from, move, battle}});
    }
  } else if (input.starts_with("convert ")) {
    const auto node = map.find_node(input.substr(8));
    if (!node)
      return "Usage: convert NODE\n";
    status = submit(VirusAction{VirusConvert{*node}});
  } else if (input.starts_with("replace ")) {
    std::istringstream fields{std::string(input.substr(8))};
    std::string target, name, extra;
    if (!(fields >> target >> name) || fields >> extra)
      return "Usage: replace NODE SLOT (1..3)\n";
    const auto node = map.find_node(target);
    const auto slot = parse_card_id(name);
    if (!node || !slot || *slot < 1 || *slot > 3)
      return "Usage: replace NODE SLOT (1..3)\n";
    status = submit(
        VirusAction{VirusReplace{*node, static_cast<std::size_t>(*slot - 1)}});
  } else if (input == "scan") {
    status = submit(WormScan{});
  } else if (input == "brick") {
    status = submit(WormAction{WormBrick{}});
  } else if (input == "worm-battle yes" || input == "worm-battle no") {
    status = submit(WormAction{WormBattleResponse{input.ends_with("yes")}});
  } else if (input.starts_with("jump ")) {
    const auto node = map.find_node(input.substr(5));
    if (!node)
      return "Usage: jump NODE\n";
    status = submit(WormAction{WormJump{*node}});
  } else if (input.starts_with("host ")) {
    const auto value = input.substr(5);
    const auto type = parse_card_id(value);
    if (value != "pass" &&
        (!type || !*type || *type > module_index(Module::count)))
      return "Usage: host MODULE_ID|pass\n";
    status = submit(WormAction{ChooseHostModule{
        value == "pass" ? Module::count : static_cast<Module>(*type - 1)}});
  } else if (input.starts_with("instigate ") || input.starts_with("duel ") ||
             input.starts_with("coerce ")) {
    const auto split = input.find(' ');
    const auto name = input.substr(0, split);
    std::istringstream fields{std::string(input.substr(split + 1))};
    std::string first, second, extra;
    if (!(fields >> first >> second) || fields >> extra)
      return "Usage: instigate ATTACKER DEFENDER, duel SEAT MODULE_INDEX, or "
             "coerce CARD_ID MODULE_ID\n";
    const auto player = parse_seat_number(first, match.player_count());
    const auto number = parse_card_id(second);
    if (name == "instigate") {
      const auto defender = parse_seat_number(second, match.player_count());
      if (!player || !defender)
        return "Usage: instigate ATTACKER DEFENDER\n";
      status = submit(WormAction{WormInstigate{*player, *defender}});
    } else if (name == "duel") {
      if (!player || !number || !*number)
        return "Usage: duel SEAT MODULE_INDEX\n";
      status = submit(
          WormAction{WormDuel{*player, static_cast<std::size_t>(*number - 1)}});
    } else {
      const auto card = parse_card_id(first);
      if (!card || !number || !*number || *number > module_index(Module::count))
        return "Usage: coerce CARD_ID MODULE_ID\n";
      status = submit(
          WormAction{WormCoerce{*card, static_cast<Module>(*number - 1)}});
    }
  } else if (input.starts_with("improvise ") || input.starts_with("con ")) {
    const auto split = input.find(' ');
    const bool improvise = input.starts_with("improvise ");
    std::istringstream fields{std::string(input.substr(split + 1))};
    std::string id, reward, first, second, extra;
    const std::string usage =
        "Usage: improvise SUBROUTINE score|draw MODULE_INDEX COST_SLOT or con "
        "SUBROUTINE score|draw MODULE_INDEX MODULE_INDEX\n";
    if (!(fields >> id >> reward >> first >> second) || fields >> extra ||
        (reward != "score" && reward != "draw"))
      return usage;
    const auto index = parse_card_id(id);
    const auto a = parse_card_id(first);
    const auto b = parse_card_id(second);
    if (!index || !*index || !a || !*a || !b || !*b)
      return usage;
    const bool draw = reward == "draw";
    const auto subroutine = static_cast<std::size_t>(*index - 1);
    const auto left = static_cast<std::size_t>(*a - 1);
    const auto right = static_cast<std::size_t>(*b - 1);
    status =
        improvise
            ? submit(WormAction{WormImprovise{subroutine, draw, left, right}})
            : submit(WormAction{WormCon{subroutine, draw, {left, right}}});
  } else if (input.starts_with("hop ") || input.starts_with("worm-move ")) {
    const auto name = input.substr(input.find(' ') + 1);
    const auto hop = input.starts_with("hop ");
    if (const auto node = map.find_node(name))
      status = submit(WormMove{*node, hop});
    else if (const auto region = map.find_region(name))
      status = submit(WormMove{*region, hop});
    else
      return "Usage: hop NODE|REGION or worm-move NODE\n";
  } else if (input.starts_with("refresh ") ||
             input.starts_with("worm-damage ") ||
             input.starts_with("trim-worm ") || input == "hideout" ||
             input.starts_with("hideout ")) {
    const auto split = input.find(' ');
    std::istringstream fields{split == std::string_view::npos
                                  ? ""
                                  : std::string(input.substr(split + 1))};
    std::vector<std::size_t> indices;
    for (std::string id; fields >> id;) {
      const auto index = parse_card_id(id);
      if (!index || *index == 0)
        return "Enter the module indices from view.\n";
      indices.push_back(*index - 1);
    }
    const Command command =
        input.starts_with("refresh ") ? Command{WormRefresh{std::move(indices)}}
        : input.starts_with("worm-damage ")
            ? Command{ChooseWormDamage{std::move(indices)}}
        : input.starts_with("trim-worm ")
            ? Command{WormAction{WormTrim{std::move(indices)}}}
            : Command{WormAction{WormHideout{std::move(indices)}}};
    status = submit(command);
  } else if (input.starts_with("aid ")) {
    std::istringstream fields{std::string(input.substr(4))};
    std::string payment, id, taken, extra;
    if (!(fields >> payment >> id))
      return "Usage: aid INDEX CARD_ID [MODULE_ID]\n";
    const auto index = parse_card_id(payment);
    const auto card = parse_card_id(id);
    if (((!index || !*index) && payment != "coerce") || !card)
      return "Usage: aid INDEX|coerce CARD_ID [MODULE_ID]\n";
    WormAid aid{payment == "coerce" ? coerced_worm_payment
                                    : static_cast<std::size_t>(*index - 1),
                *card,
                {}};
    if (fields >> taken) {
      const auto module = parse_card_id(taken);
      if (!module || !*module || *module > module_index(Module::scanner) ||
          fields >> extra)
        return "Use the module number from market.\n";
      aid.take = static_cast<Module>(*module - 1);
    }
    status = submit(WormAction{aid});
  } else if (input == "steal") {
    status = submit(WormAction{WormSteal{}});
  } else if (input.starts_with("salvage ") || input.starts_with("repair ")) {
    const auto index = parse_card_id(input.substr(input.find(' ') + 1));
    if (!index || !*index)
      return "Usage: salvage CARD_ID or repair INDEX\n";
    const WormAction command =
        input.starts_with("salvage ")
            ? WormAction{WormSalvage{*index}}
            : WormAction{WormRepair{static_cast<std::size_t>(*index - 1)}};
    status = submit(command);
  } else if (input == "terminate" || input.starts_with("terminate ")) {
    WormTerminate command{};
    if (input.starts_with("terminate ")) {
      const auto target = std::ranges::find(casualty_names, input.substr(10));
      if (target == casualty_names.end())
        return "Usage: terminate [slot1|slot2|slot3|license|hq]\n";
      command.target = static_cast<Casualty>(target - casualty_names.begin());
    }
    status = submit(WormAction{command});
  } else if (input.starts_with("subroutine ")) {
    std::istringstream fields{std::string(input.substr(11))};
    std::string id, reward, extra;
    if (!(fields >> id >> reward) || fields >> extra)
      return "Usage: subroutine INDEX score|draw\n";
    const auto index = parse_card_id(id);
    if (!index || *index == 0 || (reward != "score" && reward != "draw"))
      return "Usage: subroutine INDEX score|draw\n";
    status = submit(
        RunSubroutine{static_cast<std::size_t>(*index - 1), reward == "draw"});
  } else if (input.starts_with("commit ")) {
    const auto card = parse_card_id(input.substr(7));
    if (!card)
      return "Usage: commit CARD_ID\n";
    status = submit(CommitCode{*card});
  } else if (input.starts_with("distribute ") ||
             input.starts_with("clean-install ")) {
    const auto install = input.starts_with("clean-install ");
    std::istringstream fields{std::string(input.substr(input.find(' ') + 1))};
    const auto usage = install
                           ? "Usage: clean-install NODE SOURCE_ID SOURCE_ID\n"
                           : "Usage: distribute NODE SOURCE_ID ...\n";
    std::string target;
    fields >> target;
    const auto node = map.find_node(target);
    if (!node)
      return usage;
    std::vector<CardId> sources;
    for (std::string id; fields >> id;) {
      const auto card = parse_card_id(id);
      if (!card)
        return usage;
      sources.push_back(*card);
    }
    const Command command =
        install ? Command{CleanInstall{*node, std::move(sources)}}
                : Command{Distribute{*node, std::move(sources)}};
    status = submit(command);
  } else if (input.starts_with("train ")) {
    const auto card = parse_card_id(input.substr(6));
    if (!card)
      return "Usage: train CARD_ID\n";
    status = submit(TrainMaintainer{*card});
  } else if (input.starts_with("gnu-order ")) {
    const auto choice = std::ranges::find(gnu_response_names, input.substr(10));
    if (choice == gnu_response_names.end())
      return "Usage: gnu-order restore|copyleft|repo\n";
    status = submit(OrderGnuResponses{
        static_cast<GnuResponse>(choice - gnu_response_names.begin())});
  } else if (input.starts_with("copyleft ")) {
    CopyleftResponse command{};
    if (input != "copyleft reveal") {
      command.card = parse_card_id(input.substr(9));
      if (!command.card)
        return "Usage: copyleft CARD_ID or copyleft reveal\n";
    }
    status = submit(command);
  } else if (input.starts_with("trim-repo ")) {
    std::istringstream fields{std::string(input.substr(10))};
    TrimRepo command{};
    for (std::string id; fields >> id;) {
      const auto card = parse_card_id(id);
      if (!card)
        return "Usage: trim-repo CARD_ID ...\n";
      command.cards.push_back(*card);
    }
    status = submit(command);
  } else if (input.starts_with("recruit ") || input.starts_with("organize ")) {
    const auto node = map.find_node(input.substr(input.find(' ') + 1));
    if (!node)
      return "Usage: recruit NODE or organize NODE\n";
    const auto action = input.starts_with("recruit ") ? GnuSyncKind::recruit
                                                      : GnuSyncKind::organize;
    status = submit(GnuSyncAction{*node, action});
  } else if (input == "undo" || input == "redo") {
    if (modifiers.abstraction || modifiers.sudo)
      return "Choose a game action to modify.\n";
    if (!controls_history) {
      return "History controls belong to the host seat.\n";
    }
    status = input == "undo" ? match.undo(expected) : match.redo(expected);
  } else if (input == "draw") {
    status = submit(DrawCard{});
  } else if (input == "end") {
    status = submit(EndTurn{});
  } else if (input.starts_with("discard ")) {
    const auto card = parse_card_id(input.substr(8));
    if (!card) {
      return "Usage: discard CARD_ID\n";
    }
    status = submit(DiscardCard{*card});
  } else if (input == "compile" || input.starts_with("compile ")) {
    const auto command = input.starts_with("compile ")
                             ? parse_compile(input.substr(8), map)
                             : std::nullopt;
    if (!command) {
      return "Usage: compile CARD_ID NODE [NODE ...] "
             "[at NODE | trade GIFT_ID TAKE_ID]\n";
    }
    status = submit(*command);
  } else if (input == "move" || input.starts_with("move ")) {
    std::istringstream fields{input.size() > 5 ? std::string(input.substr(5))
                                               : ""};
    const auto move = read_move(fields, map);
    std::string extra;
    if (!move || fields >> extra) {
      return "Usage: move FROM TO COUNT, with Campus node names such as A1 "
             "A2.\n";
    }
    status = submit(*move);
  } else if (input.starts_with("march ")) {
    const auto march = parse_march(input.substr(6), map);
    if (!march)
      return "Usage: march FROM TO COUNT [FROM TO COUNT]\n";
    status = submit(*march);
  } else if (input.starts_with("admin ")) {
    const auto card = parse_card_id(input.substr(6));
    if (!card)
      return "Usage: admin CARD_ID\n";
    status = submit(RunAsAdministrator{*card});
  } else if (input.starts_with("init-order ")) {
    const auto card = parse_card_id(input.substr(11));
    if (!card)
      return "Usage: init-order CARD_ID\n";
    status = submit(SelectInitEffect{*card});
  } else if (input.starts_with("worker ") ||
             input.starts_with("link-module ")) {
    const bool linking = input.starts_with("link-module ");
    std::istringstream fields{std::string(input.substr(linking ? 12 : 7))};
    std::string effect, payment, action, name, extra;
    const auto usage = linking ? "Usage: link-module EFFECT_ID MODULE_INDEX "
                                 "move FROM TO COUNT | battle NODE\n"
                               : "Usage: worker EFFECT_ID PAYMENT_ID "
                                 "move FROM TO COUNT | battle NODE\n";
    if (!(fields >> effect >> payment >> action))
      return usage;
    const auto id = parse_card_id(effect);
    const auto cost = parse_card_id(payment);
    if (!id || !cost ||
        (linking && (*cost == 0 || *cost > module_index(Module::scanner))))
      return usage;
    CardAction effect_action;
    if (action == "move") {
      const auto move = read_move(fields, map);
      if (!move || fields >> extra)
        return usage;
      effect_action = *move;
    } else {
      if (action != "battle" || !(fields >> name) || fields >> extra)
        return usage;
      const auto node = map.find_node(name);
      if (!node)
        return usage;
      effect_action = StartBattle{*node};
    }
    status = linking ? submit(UseDynamicLinking{
                           *id, static_cast<Module>(*cost - 1), effect_action})
                     : submit(UseWorker{*id, *cost, effect_action});
  } else if (input.starts_with("batch ")) {
    const auto arguments = input.substr(6);
    constexpr auto usage =
        "Usage: batch [shuttle] FROM TO COUNT | batch worm NODE\n";
    if (arguments.starts_with("worm ")) {
      const auto node = map.find_node(arguments.substr(5));
      if (!node)
        return usage;
      status = submit(BatchMove{WormMove{*node, false}});
    } else {
      const bool shuttle = arguments.starts_with("shuttle ");
      std::istringstream fields{
          std::string(shuttle ? arguments.substr(8) : arguments)};
      auto move = read_move(fields, map);
      std::string extra;
      if (!move || fields >> extra)
        return usage;
      move->shuttle = shuttle;
      status = submit(BatchMove{*move});
    }
  } else if (input.starts_with("orchestrate ")) {
    std::istringstream fields{std::string(input.substr(12))};
    std::string card, name, attacker, extra;
    constexpr auto usage = "Usage: orchestrate PAYMENT_ID NODE ATTACKER_SEAT\n";
    if (!(fields >> card >> name >> attacker) || fields >> extra)
      return usage;
    const auto payment = parse_card_id(card);
    const auto node = map.find_node(name);
    const auto seat = parse_seat_number(attacker, match.player_count());
    if (!payment || !node || !seat)
      return usage;
    status = submit(OrchestrateBattle{*payment, *node, *seat});
  } else if (input.starts_with("hijack ")) {
    std::istringstream fields{std::string(input.substr(7))};
    std::string card, payment, name, extra;
    constexpr auto usage = "Usage: hijack EFFECT_ID PAYMENT_ID NODE\n";
    if (!(fields >> card >> payment >> name) || fields >> extra)
      return usage;
    const auto effect = parse_card_id(card);
    const auto cost = parse_card_id(payment);
    const auto node = map.find_node(name);
    if (!effect || !cost || !node)
      return usage;
    status = submit(HijackProcess{*effect, *cost, *node});
  } else if (input.starts_with("effect-cards ")) {
    std::istringstream fields{std::string(input.substr(13))};
    std::string id;
    fields >> id;
    const auto effect = parse_card_id(id);
    if (!effect)
      return "Usage: effect-cards EFFECT_ID CARD_ID ...\n";
    ChooseEffectCards command{*effect, {}};
    while (fields >> id) {
      const auto card = parse_card_id(id);
      if (!card)
        return "Usage: effect-cards EFFECT_ID CARD_ID ...\n";
      command.cards.push_back(*card);
    }
    status = submit(command);
  } else if (input.starts_with("gift ")) {
    const auto card = parse_card_id(input.substr(5));
    if (!card)
      return "Usage: gift CARD_ID\n";
    status = submit(ExchangeGift{*card});
  } else if (input.starts_with("use ")) {
    std::istringstream fields{std::string(input.substr(4))};
    std::string id;
    if (!(fields >> id))
      return "Usage: use CARD_ID [NODE [TO COUNT]]\n";
    const auto card = parse_card_id(id);
    if (!card)
      return "Usage: use CARD_ID [NODE [TO COUNT]]\n";
    UseEffect effect{*card, {}};
    fields >> std::ws;
    if (!fields.eof()) {
      std::string args, extra;
      std::getline(fields, args);
      effect.node = map.find_node(args);
      if (!effect.node) {
        std::istringstream movement{args};
        effect.move = read_move(movement, map);
        if (!effect.move || movement >> extra)
          return "Usage: use CARD_ID [NODE [TO COUNT]]\n";
      }
    }
    status = submit(effect);
  } else if (input.starts_with("build ")) {
    const auto build = parse_build(input.substr(6), map);
    if (!build)
      return "Usage: build license|server|update NODE [PAYMENT ...]\n";
    status = submit(*build);
  } else if (input.starts_with("issue ")) {
    const auto issue = parse_issue(input.substr(6), map);
    if (!issue)
      return "Usage: issue CARD_ID NODE\n";
    status = submit(*issue);
  } else if (input.starts_with("licenses ")) {
    PlaceInitLicenses allocation{};
    std::istringstream fields{std::string(input.substr(9))};
    if (!read_nodes(fields, allocation.nodes, map))
      return "Usage: licenses NODE [NODE ...]\n";
    status = submit(allocation);
  } else if (input.starts_with("submit ")) {
    const auto job = parse_job_submission(input.substr(7));
    if (!job)
      return "Usage: submit CARD_ID recruit|move|battle|build\n";
    status = submit(*job);
  } else if (input.starts_with("job ")) {
    const auto job = parse_run_job(input.substr(4), map);
    if (!job)
      return "Usage: job INDEX [NODE [TO COUNT]]\n";
    status = submit(*job);
  } else if (input.starts_with("cold-start ")) {
    const auto node = map.find_node(input.substr(11));
    if (!node)
      return "Usage: cold-start NODE\n";
    status = submit(ColdStart{*node});
  } else if (input.starts_with("operator ")) {
    const auto choice = parse_operator(input.substr(9));
    if (!choice)
      return "Usage: operator compiler|provisioning|strike|salvage\n";
    status = submit(ChooseIbmOperator{*choice});
  } else if (input == "roll-out" || input.starts_with("roll-out ")) {
    RollOut roll_out{};
    std::istringstream fields{input.size() > 9 ? std::string(input.substr(9))
                                               : ""};
    if (!read_nodes(fields, roll_out.nodes, map))
      return "Usage: roll-out [NODE ...]\n";
    status = submit(roll_out);
  } else if (input == "battle" || input.starts_with("battle ")) {
    std::istringstream fields{std::string(input.substr(6))};
    std::string name, target, extra;
    const auto node = fields >> name ? map.find_node(name) : std::nullopt;
    constexpr auto usage = "Usage: battle NODE [DEFENDER_SEAT]\n";
    if (!node)
      return usage;
    if (fields >> target) {
      const auto seat = parse_seat_number(target, match.player_count());
      if (!seat || fields >> extra)
        return usage;
      status = submit(StartTargetedBattle{*node, *seat});
    } else {
      status = submit(StartBattle{*node});
    }
  } else if (input.starts_with("take-monopoly ") ||
             input.starts_with("activate-monopoly ") ||
             input.starts_with("claim-monopoly ")) {
    std::istringstream fields{std::string(input)};
    std::string action, id, choice, extra;
    fields >> action >> id >> choice;
    const auto card = parse_card_id(id);
    constexpr auto usage =
        "Usage: take-monopoly CARD_ID PAYMENT_ID | activate-monopoly CARD_ID "
        "[COALITION_SEAT] | claim-monopoly CARD_ID [activate]\n";
    if (!card || fields >> extra)
      return usage;
    if (action == "take-monopoly") {
      const auto payment = parse_card_id(choice);
      if (!payment)
        return usage;
      status = submit(TakeMonopoly{*card, *payment});
    } else if (action == "activate-monopoly") {
      const auto partner = parse_seat_number(choice, match.player_count());
      if (!choice.empty() && !partner)
        return usage;
      status = submit(ActivateMonopoly{*card, partner});
    } else {
      if (!choice.empty() && choice != "activate")
        return usage;
      status = submit(ClaimMonopoly{*card, choice == "activate"});
    }
  } else if (input.starts_with("storage-order ")) {
    const auto seat = parse_seat_number(input.substr(14), match.player_count());
    if (!seat)
      return "Usage: storage-order SEAT\n";
    status = submit(OrderStorageHub{*seat});
  } else if (input == "storage-hub") {
    status = submit(ChooseStorageHub{true});
  } else if (input == "retry-attack") {
    status = submit(ResolveRetryAttack{true});
  } else if (input.starts_with("follow-up ")) {
    const auto card = parse_card_id(input.substr(10));
    if (!card)
      return "Usage: follow-up CARD_ID\n";
    status = submit(ResolveMovementEffect{card, {}});
  } else if (input.starts_with("pipeline ")) {
    std::istringstream fields{std::string(input.substr(9))};
    std::string id, first, extra;
    constexpr auto usage = "Usage: pipeline CARD_ID [shuttle] FROM TO COUNT | "
                           "pipeline CARD_ID worm NODE\n";
    if (!(fields >> id >> first))
      return usage;
    const auto card = parse_card_id(id);
    if (!card)
      return usage;
    if (first == "worm") {
      if (!(fields >> first) || fields >> extra)
        return usage;
      const auto node = map.find_node(first);
      if (!node)
        return usage;
      status = submit(ResolveMovementEffect{card, WormMove{*node, false}});
    } else {
      const bool shuttle = first == "shuttle";
      if (!shuttle) {
        std::string arguments;
        std::getline(fields, arguments);
        fields = std::istringstream{first + arguments};
      }
      auto move = read_move(fields, map);
      if (!move || fields >> extra)
        return usage;
      move->shuttle = shuttle;
      status = submit(ResolveMovementEffect{card, *move});
    }
  } else if (input == "pass") {
    const auto view = match.view_for(viewer);
    const Command response =
        view.storage_hub       ? Command{ChooseStorageHub{false}}
        : view.battle_effects  ? Command{ChooseBattleEffects{}}
        : view.restore         ? Command{RestoreResponse{}}
        : view.before_roll     ? Command{ResolveDeployment{}}
        : view.retry_attack    ? Command{ResolveRetryAttack{}}
        : view.movement_effect ? Command{ResolveMovementEffect{}}
                               : Command{BattleResponse{}};
    status = submit(response);
  } else if (input.starts_with("pre-roll ")) {
    const auto card = parse_card_id(input.substr(9));
    if (!card)
      return "Usage: pre-roll CARD_ID\n";
    status = submit(SelectBeforeRoll{*card});
  } else if (input.starts_with("watchdog ")) {
    const auto choice = input.substr(9);
    const auto card = parse_card_id(choice);
    if (!card && choice != "return")
      return "Usage: watchdog return|PAYMENT_ID\n";
    status = submit(ResolveWatchdog{card});
  } else if (input.starts_with("deploy ")) {
    std::istringstream fields{std::string(input.substr(7))};
    const auto move = read_move(fields, map);
    std::string extra;
    if (!move || fields >> extra)
      return "Usage: deploy FROM TO COUNT\n";
    status = submit(ResolveDeployment{move});
  } else if (input.starts_with("effects ") ||
             input.starts_with("aggressive ")) {
    const bool aggressive = input.starts_with("aggressive ");
    std::istringstream fields{std::string(input.substr(aggressive ? 11 : 8))};
    constexpr auto aggressive_usage =
        "Usage: aggressive return|PAYMENT_ID [OTHER_EFFECT_ID ...]\n";
    std::optional<CardId> payment;
    if (aggressive) {
      std::string cost;
      if (!(fields >> cost))
        return aggressive_usage;
      if (cost != "return") {
        payment = parse_card_id(cost);
        if (!payment)
          return aggressive_usage;
      }
    }
    ChooseBattleEffects response{};
    for (std::string id; fields >> id;) {
      const auto card = parse_card_id(id);
      if (!card)
        return aggressive ? aggressive_usage
                          : "Usage: effects CARD_ID [CARD_ID ...]\n";
      response.cards.push_back(*card);
    }
    status =
        aggressive
            ? submit(ChooseAggressiveExecution{payment, std::move(response)})
            : submit(response);
  } else if (input.starts_with("effect-order ")) {
    const auto seat = parse_seat_number(input.substr(13), match.player_count());
    if (!seat)
      return "Usage: effect-order SEAT\n";
    status = submit(OrderBattleEffects{*seat});
  } else if (input.starts_with("restore-next ")) {
    const auto node = map.find_node(input.substr(13));
    if (!node)
      return "Usage: restore-next NODE\n";
    status = submit(ChooseRestoreNode{*node});
  } else if (input.starts_with("restore ")) {
    const auto card = parse_card_id(input.substr(8));
    if (!card)
      return "Usage: restore CARD_ID\n";
    status = submit(RestoreResponse{card});
  } else if (input.starts_with("casualties ")) {
    ChooseCasualties choices{};
    std::istringstream fields{std::string(input.substr(11))};
    for (std::string name; fields >> name;) {
      const auto found = std::ranges::find(casualty_names, name);
      if (found == casualty_names.end())
        return "Use the piece labels shown in the battle prompt.\n";
      choices.pieces.push_back(
          static_cast<Casualty>(found - casualty_names.begin()));
    }
    status = submit(choices);
  } else if (input.starts_with("exception ")) {
    const auto cost = input.substr(10);
    const auto payment = parse_card_id(cost);
    if (!payment && cost != "spend")
      return "Usage: exception spend|PAYMENT_ID\n";
    status = submit(PlayExceptionHandler{payment});
  } else if (input.starts_with("interrupt ")) {
    const auto card = parse_card_id(input.substr(10));
    if (!card) {
      return "Usage: interrupt CARD_ID\n";
    }
    status = submit(BattleResponse{card});
  } else {
    return "Unknown command. Enter help for available commands.\n";
  }
  if (preview)
    return status == CommandStatus::accepted ? "accepted" : "";
  return std::string(status_message(status)) + '\n' +
         render_view(match.view_for(viewer));
}

bool valid_request(MatchSession &match, Seat viewer, Revision expected,
                   std::string_view input) {
  return execute_request(match, viewer, expected, false, input, true) ==
         "accepted";
}

std::string handle_request(MatchSession &match, Seat viewer, Revision expected,
                           bool controls_history, std::string_view input,
                           const SaveMatch &save) {
  if (!save || input == "view" || input == "screen" || input == "board" ||
      input == "log" || input == "market" || input == "jobs" ||
      input == "help" || input == "discard-pile")
    return execute_request(match, viewer, expected, controls_history, input);

  const auto previous = match.record();
  auto response =
      execute_request(match, viewer, expected, controls_history, input);
  if (match.revision() != previous.revision) {
    try {
      save(match.record());
    } catch (const std::exception &error) {
      match = MatchSession::replay(previous).value();
      return "Match record could not be saved. " + std::string(error.what()) +
             '\n';
    }
  }
  return response;
}

std::optional<Seat> parse_seat_number(std::string_view number,
                                      std::size_t players) {
  if (number.size() != 1 || number.front() < '1')
    return std::nullopt;
  const auto index = static_cast<std::size_t>(number.front() - '1');
  return index < players ? std::optional{static_cast<Seat>(index)}
                         : std::nullopt;
}

void run_local(MatchSession &match, std::uint32_t seed, const SaveMatch &save) {
  auto viewer = match.view_for(Seat::one).active;
  std::cout << "Local match | " << match.player_count()
            << " seats | Seed: " << seed << '\n'
            << cli_help() << "Use seat N to switch the local view.\n"
            << render_view(match.view_for(viewer));

  std::string input;
  while (std::cout << "> " && std::getline(std::cin, input) &&
         input != "quit") {
    if (input.starts_with("seat ")) {
      const auto seat = parse_seat_number(std::string_view(input).substr(5),
                                          match.player_count());
      if (!seat) {
        std::cout << "Choose a participating seat.\n";
        continue;
      }
      viewer = *seat;
      std::cout << render_view(match.view_for(viewer));
    } else {
      std::cout << handle_request(match, viewer, match.revision(), true, input,
                                  save);
    }
  }
}

}  // namespace sudo_game
