#include "tui.hpp"

#include "cli.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>

#ifndef _WIN32
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace sudo_game {
namespace {

std::size_t seat_number(Seat seat) {
  return seat_index(seat) + 1;
}

std::string waiting_for(Seat seat) {
  return "Waiting for seat " + std::to_string(seat_number(seat)) + ".";
}

std::string command_panel(const PlayerView &view) {
  const auto only = [&](Seat seat, std::string commands) {
    return view.viewer == seat ? commands : waiting_for(seat);
  };
  const auto faction =
      view.standard ? view.standard->faction_for(view.viewer) : std::nullopt;
  if (view.winner)
    return "Match complete.";
  if (view.landmark_setup) {
    const auto [placer, kind] = *view.landmark_setup;
    return only(placer, "Place " + std::string(landmark_name(kind)) +
                            " with place-landmark NODE");
  }
  if (view.draft && !view.draft->pending_placement) {
    std::string choices = "draft FACTION";
    for (const auto &card : view.draft->pool) {
      choices += "  |  " + std::string(faction_name(card.faction));
      if (card.worm_profile)
        choices +=
            " (" + std::string(worm_profile_name(*card.worm_profile)) + ")";
      if (card.locked)
        choices += " locked";
    }
    return only(view.draft->seat, choices);
  }
  if (view.standard && view.standard->waiting) {
    const auto seat = *view.standard->waiting;
    switch (view.standard->faction_for(seat).value()) {
    case Faction::microsoft:
      return only(seat, "setup-microsoft HQ LICENSE BUILD UPDATE");
    case Faction::ibm:
      return only(seat, "setup-ibm NODE compiler|provisioning|strike|salvage");
    case Faction::gnu:
      return only(seat, "setup-gnu");
    case Faction::worm:
      return only(seat,
                  "setup-worm " +
                      (view.draft
                           ? std::string(worm_profile_name(
                                 *view.draft->pending_placement->worm_profile))
                           : "thief|recycler|ranger") +
                      " REGION");
    case Faction::virus:
      return only(seat, "setup-virus NODE Compute|Storage|Network");
    }
  }
  if (view.starting_hands_ready) {
    return (*view.starting_hands_ready)[seat_index(view.viewer)]
               ? "Waiting for the remaining seats to select starting hands."
               : "keep CARD_ID CARD_ID CARD_ID";
  }
  if (view.exchange_giver)
    return only(*view.exchange_giver, "Peer-to-Peer Exchange | gift CARD_ID");
  if (view.storage_hub) {
    const auto &hub = *view.storage_hub;
    if (!hub.responder)
      return only(view.active, "Storage Hub | storage-order SEAT");
    return only(*hub.responder, "storage-hub  |  pass");
  }
  if (view.gnu && !view.gnu->response_choices.empty()) {
    if (view.gnu->response_choices.size() > 1)
      return only(view.active,
                  "gnu-order restore|copyleft|repo (choices in view)");
    if (view.gnu->response_choices.front() == GnuResponse::repo)
      return only(view.standard->seat_for(Faction::gnu).value(),
                  "trim-repo CARD_ID ... (number in view)");
    if (view.gnu->response_choices.front() == GnuResponse::copyleft)
      return only(view.gnu->copyleft_actor.value(),
                  "Copyleft at " +
                      std::string(view.map.node(*view.gnu->copyleft).name) +
                      "  |  copyleft CARD_ID  |  copyleft reveal");
  }
  if (view.worm && view.worm->damage_required)
    return only(view.standard->seat_for(Faction::worm).value(),
                "worm-damage INDEX ... (module indices in view)");
  if (view.before_roll) {
    const auto &prompt = *view.before_roll;
    if (prompt.selected) {
      const auto [card, owner] = *prompt.selected;
      const auto effect = card_by_id(card).effect->effect;
      return only(owner,
                  effect == Effect::watchdog
                      ? "Watchdog | watchdog return|PAYMENT_ID"
                      : "Rapid Deployment | deploy FROM TO COUNT | pass");
    }
    std::string commands = "pre-roll CARD_ID";
    for (const auto &option : prompt.pending)
      commands += "  |  " + std::to_string(option.card) + " " +
                  std::string(card_by_id(option.card).face.name);
    return only(view.active, commands);
  }
  if (view.battle_effects) {
    const auto &prompt = *view.battle_effects;
    std::ostringstream choices;
    choices << view.map.node(prompt.node).name << " rolled " << prompt.rolls[0]
            << '/' << prompt.rolls[1] << "  |  ";
    if (!prompt.responder)
      return only(view.active, choices.str() + "effect-order SEAT");
    choices << (prompt.aggressive == prompt.responder
                    ? "aggressive return|PAYMENT_ID [OTHER_EFFECT_ID ...] ("
                    : "pass  |  effects CARD_ID ... (");
    for (const auto id : prompt.available[seat_index(*prompt.responder)])
      choices << ' ' << id;
    choices << " )";
    return only(*prompt.responder, choices.str());
  }
  if (view.casualties)
    return only(view.casualties->victim,
                "casualties PIECE ... (labels in view)");
  if (view.restore)
    return only(view.standard->seat_for(Faction::microsoft).value(),
                "Restore from " +
                    std::string(view.map.node(view.restore->from).name) +
                    "  |  pass  |  restore CARD_ID");
  if (!view.restore_order.empty())
    return only(view.active, "restore-next NODE (choices in view)");
  if (view.battle)
    return only(view.battle->responder(),
                "Battle at " +
                    std::string(view.map.node(view.battle->node).name) +
                    "  |  pass  |  interrupt CARD_ID" +
                    (view.battle->exception_handler_available
                         ? "  |  exception spend|PAYMENT_ID"
                         : ""));
  if (view.retry_attack)
    return only(view.retry_attack->attacker,
                "Retry Attack | retry-attack | pass");
  if (view.movement_effect) {
    const auto &prompt = *view.movement_effect;
    std::string commands;
    for (const auto card : prompt.cards) {
      if (card_by_id(card).effect->effect == Effect::follow_up_execution)
        commands += "follow-up " + std::to_string(card) + "  |  ";
      else
        commands += "pipeline " + std::to_string(card) +
                    (faction == Faction::worm ? " worm NODE  |  "
                                              : " FROM TO COUNT  |  ");
    }
    return only(prompt.actor, commands + "pass");
  }
  if (view.viewer != view.active)
    return waiting_for(view.active);
  if (!view.turn)
    return "move FROM TO COUNT  |  battle NODE [DEFENDER_SEAT]  |  compile "
           "CARD_ID NODE ...\n"
           "draw  |  discard CARD_ID  |  end";
  if (view.turn->phase_offer) {
    switch (*view.turn->phase_offer) {
    case Effect::privilege_claim:
      return "Privilege Claim | claim-monopoly CARD_ID [activate]";
    case Effect::build_automation:
      return "Build Automation | compile CARD_ID [at NODE | trade GIFT_ID "
             "TAKE_ID]\n"
             "end to reveal if you cannot compile";
    case Effect::remote_orchestration:
      return "Remote Orchestration | orchestrate PAYMENT_ID NODE "
             "ATTACKER_SEAT\n"
             "end if no battle is possible";
    case Effect::batch_processing:
      return faction == Faction::worm
                 ? "Batch Processing | batch worm NODE"
                 : "Batch Processing | batch FROM TO COUNT";
    case Effect::data_synchronization:
    case Effect::free_trial:
      return "use CARD_ID  |  end to pass";
    case Effect::zero_day:
    case Effect::data_broker:
      return "effect-cards EFFECT_ID CARD_ID ...  |  end to pass";
    case Effect::interrupt_handler:
      return "discard-pile  |  effect-cards EFFECT_ID INTERRUPT_ID  |  end";
    case Effect::cron_job:
      return "use CARD_ID NODE  |  end to pass";
    default:
      return "use CARD_ID FROM TO COUNT  |  end to pass";
    }
  }
  if (!view.turn->init_effects.empty()) {
    std::string commands = "init-order CARD_ID";
    for (const auto card : view.turn->init_effects)
      commands += "  |  " + std::to_string(card) + " " +
                  std::string(card_by_id(card).face.name);
    return commands;
  }
  if (view.turn->awaiting_licenses)
    return "licenses NODE ...";
  std::string compile = "compile CARD_ID NODE ...";
  for (const auto &card : view.hand) {
    if (!card.effect)
      continue;
    if (card.effect->effect == Effect::process_fork)
      compile +=
          "\ncompile " + std::to_string(card.id) + " NODE NODE at DESTINATION";
    if (card.effect->effect == Effect::package_theft)
      compile += "\ncompile " + std::to_string(card.id) +
                 " NODE trade GIFT_ID TAKE_ID";
  }
  std::string run_effects;
  if (view.turn->phase == Phase::run) {
    if (!view.available_monopolies.empty())
      run_effects += "take-monopoly CARD_ID PAYMENT_ID\n";
    const auto seat = seat_index(view.viewer);
    if (view.scores[seat] >= 10 && !view.active_monopolies[seat] &&
        std::ranges::any_of(view.hand, [](const Card &card) {
          return card.monopoly.has_value();
        })) {
      if (faction != Faction::worm)
        run_effects += "activate-monopoly CARD_ID\n";
      else if (view.turn_order.count == 4)
        run_effects += "activate-monopoly CARD_ID COALITION_SEAT\n";
    }
    for (const auto &card : view.play_areas[seat_index(view.viewer)]) {
      if (card.effect->effect == Effect::process_hijacking)
        run_effects +=
            "hijack " + std::to_string(card.id) + " PAYMENT_ID NODE\n";
      if (card.effect->effect == Effect::worker)
        run_effects += "worker " + std::to_string(card.id) +
                       " PAYMENT_ID move FROM TO COUNT | battle NODE\n";
      if (card.effect->effect == Effect::dynamic_linking &&
          faction != Faction::worm)
        run_effects += "link-module " + std::to_string(card.id) +
                       " MODULE_INDEX move FROM TO COUNT | battle NODE\n";
    }
  }
  if (faction == Faction::gnu) {
    switch (view.turn->phase) {
    case Phase::init:
      return "clean-install NODE SOURCE_ID SOURCE_ID  |  use CARD_ID\n"
             "distribute NODE SOURCE_ID ...  |  end";
    case Phase::run:
      return run_effects + compile +
             "  |  commit CARD_ID  |  train CARD_ID\n"
             "use CARD_ID [NODE]  |  end";
    case Phase::sync:
      if (!view.gnu->sync_drew) {
        if (view.turn->actions_spent >= view.gnu->maintainers)
          return "end to draw";
        return "move FROM TO COUNT  |  battle NODE [DEFENDER_SEAT]\n"
               "recruit NODE  |  organize NODE  |  end to draw";
      }
      break;
    }
  }
  if (faction == Faction::worm) {
    if (view.turn->phase == Phase::init) {
      if (view.worm->refresh_pending)
        return "refresh INDEX ... (module indices in view)";
      return view.worm->hopped ? "end" : "hop NODE|REGION  |  end";
    }
    if (view.turn->phase == Phase::run) {
      const auto special = view.worm->setup->profile == WormProfile::thief
                               ? "steal"
                           : view.worm->setup->profile == WormProfile::recycler
                               ? "salvage CARD_ID"
                               : "hideout [INDEX ...]";
      return run_effects +
             "worm-move NODE  |  scan  |  battle NODE [DEFENDER_SEAT]  |  "
             "terminate [PIECE]\n"
             "subroutine INDEX score|draw  |  aid INDEX CARD_ID "
             "[MODULE_ID]\n" +
             compile + "  |  repair INDEX  |  " + special + "  |  end";
    }
    if (view.worm->trim_required && view.hand.size() <= 5)
      return "trim-worm INDEX ... (module indices in view)";
  }
  if (faction == Faction::virus) {
    switch (view.turn->phase) {
    case Phase::init:
      return "raid NODE  |  raid FROM TO COUNT [battle]  |  convert NODE\n"
             "replace NODE SLOT  |  end";
    case Phase::run:
      return run_effects + "infect CARD_ID NODE  |  replicate CARD_ID NODE\n"
                           "virus-score CARD_ID  |  store CARD_ID  |  end";
    case Phase::sync:
      if (!view.virus->sync_drew)
        return compile + "  |  end to draw";
      break;
    }
  }
  if (view.turn->phase == Phase::sync)
    return view.hand.size() > 5 ? "discard CARD_ID (down to five)" : "end";
  if (faction == Faction::ibm && view.ibm_queue) {
    const auto &queue = *view.ibm_queue;
    if (queue.choosing_operator)
      return "operator NAME (choices in view)";
    if (view.turn->phase == Phase::init) {
      if (!queue.cold_start_nodes.empty() &&
          (queue.submitted || view.hand.empty()))
        return "cold-start NODE (choices in view)";
      return "submit CARD_ID recruit|move|battle|build  |  use CARD_ID  |  end";
    }
    if (queue.running)
      return run_effects +
             (queue.next_column
                  ? "job INDEX [NODE | FROM TO COUNT] (current column in jobs)"
                  : "end");
    return run_effects + compile +
           "  |  use CARD_ID [NODE]  |  end to start "
           "jobs";
  }
  if (view.turn->phase == Phase::init)
    return "use CARD_ID  |  end";
  if (view.turn->actions_spent >= view.turn->action_limit)
    return run_effects + "admin CARD_ID  |  use CARD_ID [NODE]  |  end";
  const auto start =
      view.turn->actions_spent == 0 && view.turn->action_limit == 3
          ? compile + "  |  "
          : std::string{};
  return run_effects + start +
         "use CARD_ID [NODE]  |  admin CARD_ID\n"
         "march FROM TO COUNT [FROM TO COUNT]  |  battle NODE [DEFENDER_SEAT]\n"
         "build TYPE NODE [PAYMENT ...]  |  issue CARD_ID NODE  |  roll-out  | "
         " end";
}

std::string board_row(const PlayerView &view, const CampusNode &printed) {
  const auto index = node_index(printed.id);
  const auto &node = view.board[index];
  std::ostringstream row;
  row << printed.name << ' ' << printed.suit.front() << ' ';
  for (std::size_t seat = 0; seat < view.turn_order.count; ++seat)
    row << (seat ? "/" : "") << node.processes[seat];
  row << "  ";
  constexpr std::array types{"B", "M", "L", "W", "D", "I"};
  for (std::size_t slot = 0; slot < printed.expansion_slots; ++slot) {
    if (const auto *service = std::get_if<Service>(&node.slots[slot]))
      row << types[static_cast<std::size_t>(service->type)]
          << seat_number(service->owner) << (service->activated ? '*' : ' ');
    else
      row << (std::holds_alternative<AbandonedHost>(node.slots[slot]) ? "H  "
                                                                      : ".  ");
  }
  for (std::size_t slot = printed.expansion_slots; slot < 3; ++slot)
    row << "   ";
  if (view.standard) {
    const auto &setup = *view.standard;
    if (setup.microsoft && !setup.headquarters_destroyed &&
        setup.microsoft->headquarters == printed.id)
      row << "HQ ";
    else
      row << "   ";
    const auto licenses = setup.licenses[index];
    if (licenses != 0)
      row << '$' << std::setw(2) << std::left << licenses;
    else
      row << "   ";
  } else {
    row << "      ";
  }
  if (view.gnu)
    row << (view.gnu->adopted[index]
                ? (view.gnu->activated[index] ? "A*" : "A ")
                : "  ");
  if (view.worm)
    row << (view.worm->pawn == CampusLocation{printed.id} ? "X " : "  ");
  if (view.map.relay == printed.id)
    row << " R";
  if (view.map.shuttle == printed.id)
    row << " S";
  if (const auto ruler = view.rulers[index])
    row << " R" << seat_number(*ruler);
  for (const auto &link : view.map.links()) {
    if (!view.map.link_is_open(link.first, link.second))
      continue;
    if (link.first == printed.id)
      row << ' ' << view.map.node(link.second).name;
    else if (link.second == printed.id)
      row << ' ' << view.map.node(link.first).name;
  }
  return row.str();
}

std::size_t terminal_width() {
#ifndef _WIN32
  winsize size{};
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_col)
    return size.ws_col;
#endif
  return 100;
}

std::string fit(std::string_view line, std::size_t width) {
  if (line.size() <= width)
    return std::string(line);
  return std::string(line.substr(0, width - 3)) + "...";
}

void paint(std::string_view screen, std::string_view status) {
  const auto split = screen.find('\n');
  std::cout << "\x1b[H\x1b[2J" << screen.substr(0, split) << '\n';
  if (!status.empty())
    std::cout << status << '\n';
  std::cout << screen.substr(split + 1);
}

}  // namespace

std::string render_terminal(const PlayerView &view, std::string_view log,
                            bool controls_history) {
  constexpr int board_width = 42;
  std::ostringstream out;
  out << "SUDO  |  Seat " << seat_number(view.viewer) << "  |  Turn "
      << seat_number(view.active) << "  |  Score ";
  for (std::size_t seat = 0; seat < view.turn_order.count; ++seat) {
    const auto &monopoly = view.active_monopolies[seat];
    out << (seat ? "/" : "");
    if (monopoly && !monopoly->score_retained)
      out << '-';
    else
      out << view.scores[seat];
  }
  out << "  |  Rev " << view.revision;
  if (view.winner)
    out << "  |  Seat " << seat_number(*view.winner) << " won.";
  else if (view.turn) {
    constexpr std::array phases{"Init", "Run", "Sync"};
    out << "  |  " << phases[static_cast<std::size_t>(view.turn->phase)];
  }
  if (view.worm && view.worm->pawn)
    out << "  |  Worm " << view.map.location_name(*view.worm->pawn);
  if (view.virus && view.standard->virus)
    out << "  |  Virus " << virus_suit_name(view.virus->target)
        << (view.virus->exposed ? "*" : "");
  const auto crash_dumps =
      std::accumulate(view.crash_dump_processes.begin(),
                      view.crash_dump_processes.end(), std::size_t{});
  if (crash_dumps)
    out << "  |  Crash Dumps " << crash_dumps;
  if (view.coalition_winner)
    out << "  |  Coalition win for seat "
        << seat_number(*view.coalition_winner);
  out << '\n'
      << std::left << std::setw(board_width) << "BOARD  (processes by seat)"
      << " | LOG  (your seat)\n";

  std::istringstream transcript{std::string(log)};
  std::vector<std::string> entries;
  for (std::string line; std::getline(transcript, line);)
    entries.push_back(std::move(line));
  const auto recent = entries.size() > campus_node_count
                          ? entries.size() - campus_node_count
                          : 0;
  for (const auto &node : view.map.nodes) {
    out << std::setw(board_width) << board_row(view, node) << " |";
    const auto entry = recent + node_index(node.id);
    if (entry < entries.size())
      out << ' ' << entries[entry];
    out << '\n';
  }
  out << "B Build  M Mainframe  L License  W Update  H Host  * Used  R1–R"
      << view.turn_order.count
      << " "
         "Rule";
  if (view.gnu)
    out << "  D Dist.  A Adopted";
  if (view.virus)
    out << "  I Infected Host";
  out << "\nHAND (" << view.hand.size() << ")\n";
  for (const auto &card : view.hand)
    out << card.id << ' ' << card.face.name << "  |  ";
  if (!view.available_monopolies.empty()) {
    out << "\nAvailable Monopolies ";
    for (const auto &card : view.available_monopolies)
      out << card.id << ' ' << card.face.name << "  |  ";
  }
  if (view.gnu)
    out << "Repo: " << view.gnu->repo_size << " (view for details)";
  out << '\n' << "COMMANDS\n" << command_panel(view) << '\n';
  if (view.turn && !view.winner) {
    for (const auto &card : view.play_areas[seat_index(view.viewer)]) {
      if (card.effect->effect == Effect::abstraction && !view.abstraction_used)
        out << "abstract " << card.id << " CARD_ID SUIT COMMAND\n";
      if (card.effect->effect == Effect::sudo_override &&
          view.viewer == view.active)
        out << "sudo " << card.id << " PAYMENT_ID NODE COMMAND\n";
    }
  }
  if (view.turn_order.count > 2 && !view.winner)
    out << "target SEAT COMMAND when choosing an opponent\n";
  out << "view  board  log  market  jobs  help  quit";
  if (view.viewer == view.active && view.turn &&
      view.turn->phase == Phase::run) {
    if (view.map.kind == MapKind::firewall)
      out << "  open-link";
    if (view.map.shuttle)
      out << "  shuttle";
  }
  if (controls_history && view.can_undo)
    out << "  undo";
  if (controls_history && view.can_redo)
    out << "  redo";
  return out.str() + "  |  Enter refreshes\n";
}

void run_terminal(const std::function<std::string(std::string_view)> &request,
                  std::size_t local_seats) {
  struct AlternateScreen {
    AlternateScreen() {
      std::cout << "\x1b[?1049h";
    }
    ~AlternateScreen() {
      std::cout << "\x1b[?1049l" << std::flush;
    }
  } screen;

  std::string input;
  std::string status;
  for (;;) {
    const auto width = std::max(std::size_t{20}, terminal_width());
    std::istringstream frame{request("screen")};
    std::ostringstream visible;
    for (std::string line; std::getline(frame, line);)
      visible << fit(line, width) << '\n';
    paint(visible.str(), fit(status, width));
    if (local_seats)
      std::cout << "seat 1-" << local_seats << " to switch  |  ";
    std::cout << "> ";
    if (!std::getline(std::cin, input) || input == "quit")
      break;
    status.clear();
    if (input.empty())
      continue;
    const auto result = request(input);
    if (input == "view" || input == "board" || input == "log" ||
        input == "jobs" || input == "market" || input == "discard-pile" ||
        input == "help") {
      std::cout << "\x1b[H\x1b[2J" << result << "\nEnter to return\n> ";
      if (!std::getline(std::cin, input) || input == "quit")
        break;
    } else {
      status = result.substr(0, result.find('\n'));
    }
  }
}

void run_local_terminal(MatchSession &match, const SaveMatch &save) {
  auto viewer = match.view_for(Seat::one).active;
  run_terminal(
      [&](std::string_view input) {
        if (input.starts_with("seat ")) {
          const auto seat =
              parse_seat_number(input.substr(5), match.player_count());
          if (!seat)
            return std::string{"Choose a participating seat."};
          viewer = *seat;
          return std::string{};
        }
        return handle_request(match, viewer, match.revision(), true, input,
                              save);
      },
      match.player_count());
}

bool configure_terminal_match(MatchConfiguration &configuration,
                              std::optional<std::uint32_t> &seed) {
  constexpr std::array matchups{
      std::pair{"ibm", MatchMode::standard},
      std::pair{"gnu", MatchMode::microsoft_gnu},
      std::pair{"worm", MatchMode::microsoft_worm},
      std::pair{"virus", MatchMode::microsoft_virus},
  };
  const auto help = [] {
    std::cout << "deck base|extensions|automation\n"
                 "map campus|backbone|switchboard|firewall|partition|outage\n"
                 "opponent ibm|gnu|worm|virus  |  players 2|3|4\n"
                 "factions FACTION FACTION [FACTION ...]\n"
                 "draft 3|4 [ELIGIBLE_FACTION ...]\n"
                 "Factions: microsoft ibm gnu worm virus\n"
                 "rules standard|advanced  |  landmarks 0|1|2\n"
                 "seed NUMBER|random  |  outage 10|11 6|8 12|13\n"
                 "start  help  quit\n";
  };
  std::cout << "SUDO match setup\n";
  help();
  for (;;) {
    const auto matchup = std::ranges::find_if(matchups, [&](const auto &item) {
      return item.second == configuration.mode;
    });
    if (configuration.draft) {
      std::cout << configuration.draft->players << " players | Draft eligible";
      for (const auto faction : configuration.draft->eligible)
        std::cout << ' ' << faction_name(faction);
    } else if (configuration.factions) {
      std::size_t players = 0;
      std::size_t reach = 0;
      for (const auto faction : *configuration.factions) {
        if (faction) {
          ++players;
          reach += faction_reach(*faction);
        }
      }
      constexpr std::array recommended{17, 18, 21};
      std::cout << players << " players";
      for (const auto faction : *configuration.factions) {
        if (faction)
          std::cout << " | " << faction_name(*faction);
      }
      std::cout << " | Reach " << reach << " (recommended "
                << recommended.at(players - 2) << "+)";
    } else {
      std::cout << "2 players | Microsoft vs. " << matchup->first;
    }
    std::cout << " | " << (configuration.advanced ? "Advanced" : "Standard")
              << " | " << map_name(configuration.map) << " | "
              << deck_name(configuration.deck) << " deck | "
              << configuration.landmarks << " landmarks | Seed "
              << (seed ? std::to_string(*seed) : "random");
    if (configuration.map == MapKind::outage)
      std::cout << " | Outage " << configuration.outage.brown << ' '
                << configuration.outage.dark_green << ' '
                << configuration.outage.light_green;
    std::cout << "\nsetup> ";

    std::string input, command, value, extra;
    if (!std::getline(std::cin, input))
      return false;
    std::istringstream fields{input};
    if (!(fields >> command))
      continue;
    if (command == "quit" && !(fields >> extra))
      return false;
    if (command == "help" && !(fields >> extra)) {
      help();
      continue;
    }
    if (command == "start" && !(fields >> extra)) {
      if (!configuration.landmarks || configuration.advanced)
        return true;
      std::cout << "Choose rules advanced or landmarks 0.\n";
      continue;
    }
    if (command == "outage") {
      OutageLayout layout;
      if (configuration.map == MapKind::outage &&
          fields >> layout.brown >> layout.dark_green >> layout.light_green &&
          !(fields >> extra) && layout.valid()) {
        configuration.outage = layout;
      } else {
        std::cout << "Choose map outage, then enter outage 10|11 6|8 12|13.\n";
      }
      continue;
    }
    if (command == "factions" || command == "draft") {
      std::size_t players = 0;
      if (command == "draft" &&
          (!(fields >> players) || players < 3 || players > max_seats)) {
        std::cout << "Choose draft 3 or draft 4.\n";
        continue;
      }
      std::vector<Faction> choices;
      bool legal = true;
      while (fields >> value) {
        const auto faction = parse_faction(value);
        if (!faction || std::ranges::find(choices, *faction) != choices.end()) {
          legal = false;
          break;
        }
        choices.push_back(*faction);
      }
      if (command == "draft") {
        if (choices.empty())
          choices = {Faction::microsoft, Faction::ibm, Faction::gnu,
                     Faction::worm, Faction::virus};
        const bool militant =
            std::ranges::find(choices, Faction::microsoft) != choices.end() ||
            std::ranges::find(choices, Faction::ibm) != choices.end();
        if (legal && choices.size() > players && militant) {
          configuration.factions.reset();
          configuration.draft = AdvancedSeats{players, std::move(choices)};
          configuration.mode = MatchMode::standard;
          configuration.advanced = true;
          continue;
        }
      } else if (legal && choices.size() >= 2 && choices.size() <= max_seats) {
        auto &roster = configuration.factions.emplace();
        std::ranges::copy(choices, roster.begin());
        configuration.draft.reset();
        configuration.mode = MatchMode::standard;
        continue;
      }
      std::cout
          << "Choose distinct factions. Draft pools need a militant and one "
             "more faction than players.\n";
      continue;
    }
    if (!(fields >> value) || fields >> extra) {
      std::cout << "Enter help for setup commands.\n";
      continue;
    }
    if (command == "deck") {
      if (const auto deck = parse_deck_kind(value)) {
        configuration.deck = *deck;
        continue;
      }
    } else if (command == "map") {
      if (const auto map = parse_map_kind(value)) {
        configuration.map = *map;
        continue;
      }
    } else if (command == "players" && value.size() == 1 && value[0] >= '2' &&
               value[0] <= '4') {
      const auto count = static_cast<std::size_t>(value[0] - '0');
      constexpr std::array defaults{Faction::microsoft, Faction::ibm,
                                    Faction::gnu, Faction::virus};
      configuration.draft.reset();
      configuration.mode = MatchMode::standard;
      auto &roster = configuration.factions.emplace();
      std::ranges::copy(std::span{defaults}.first(count), roster.begin());
      continue;
    } else if (command == "opponent") {
      const auto match = std::ranges::find_if(
          matchups, [&](const auto &item) { return item.first == value; });
      if (match != matchups.end()) {
        configuration.mode = match->second;
        configuration.factions.reset();
        configuration.draft.reset();
        continue;
      }
    } else if (command == "rules" &&
               (value == "standard" || value == "advanced")) {
      configuration.advanced = value == "advanced";
      if (!configuration.advanced)
        configuration.draft.reset();
      continue;
    } else if (command == "landmarks" && value.size() == 1 && value[0] >= '0' &&
               value[0] <= '2') {
      configuration.landmarks = static_cast<std::size_t>(value[0] - '0');
      continue;
    } else if (command == "seed") {
      if (value == "random") {
        seed.reset();
        continue;
      }
      std::uint32_t number{};
      const auto end = value.data() + value.size();
      const auto [parsed, error] = std::from_chars(value.data(), end, number);
      if (error == std::errc{} && parsed == end) {
        seed = number;
        continue;
      }
    }
    std::cout << "Invalid setup choice. Enter help for available choices.\n";
  }
}

}  // namespace sudo_game
