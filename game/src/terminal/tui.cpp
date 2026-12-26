#include "tui.hpp"

#include "cli.hpp"
#include "commands.hpp"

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

std::string board_row(const PlayerView &view, const CampusNode &printed) {
  const auto index = node_index(printed.id);
  const auto &node = view.board[index];
  std::ostringstream row;
  const auto station = view.map.stations[index];
  row << printed.name << ' ';
  if (station == GroundStation::starlink)
    row << printed.suit.front() << "+O ";
  else
    row << (station == GroundStation::starshield ? 'O' : printed.suit.front())
        << ' ';

  for (std::size_t seat = 0; seat < view.turn_order.count; ++seat)
    row << (seat ? "/" : "") << node.processes[seat];
  row << "  ";
  constexpr std::array types{"B", "M", "L", "W", "D", "I", "C", "P", "U", "T"};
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
  if (view.bears) {
    const auto cells =
        std::ranges::count_if(view.bears->cells, [&](const auto &cell) {
          return cell.site == CampusLocation{printed.id};
        });
    if (cells)
      row << 'c' << cells;
    else
      row << "  ";
    row << (view.bears->persistence[index] ? "^ " : "  ");
  }
  if (view.crowdstrike) {
    const auto mode = view.crowdstrike->endpoints[index];
    row << (mode == EndpointMode::detection    ? "eD"
            : mode == EndpointMode::prevention ? "eP"
                                               : "  ");
  }
  if (view.scale) {
    const auto samples =
        std::ranges::count_if(view.scale->samples, [&](const auto &sample) {
          return sample.location == CampusLocation{printed.id};
        });
    if (samples)
      row << 's' << samples;
    else
      row << "  ";
  }
  if (view.swarm) {
    row << (view.swarm->orchestrator == printed.id ? "O" : " ")
        << (view.swarm->overloads[index] ? "!" : " ") << ' ';
  }
  if (view.botnet) {
    const auto &token = view.botnet->payloads[index];
    if (!token)
      row << "  ";
    else if (!token->payload)
      row << "? ";
    else
      row << botnet_payload_names[static_cast<std::size_t>(*token->payload)]
                 .front()
          << (token->activated ? '*' : ' ');
  }
  if (view.att)
    row << (view.att->exchanges[index] ? "E " : "  ");
  if (view.aws)
    row << (view.aws->gateways[index] ? "G " : "  ");
  if (view.gnu)
    row << (view.gnu->adopted[index]
                ? (view.gnu->activated[index] ? "A*" : "A ")
                : "  ");
  for (const auto seat : view.turn_order.participating()) {
    const auto &worm = view.worms[seat_index(seat)];
    if (worm)
      row << (worm->pawn == CampusLocation{printed.id} ? "X " : "  ");
  }
  if (view.bricked_nodes[node_index(printed.id)])
    row << "BRICK ";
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
    if (view.aws && view.standard->faction_for(view.active) == Faction::aws &&
        view.turn->phase == Phase::run) {
      constexpr std::array steps{"Console", "Managed Services", "Enable"};
      out << " / " << steps[static_cast<std::size_t>(view.aws->step)];
      if (view.aws->step == AwsRunStep::console)
        out << ' ' << view.turn->actions_spent << '/'
            << view.turn->action_limit;
    }
  }
  for (const auto seat : view.turn_order.participating()) {
    const auto &worm = view.worms[seat_index(seat)];
    if (worm && worm->pawn)
      out << "  |  " << faction_name(*view.standard->faction_for(seat)) << ' '
          << view.map.location_name(*worm->pawn);
  }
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
  if (view.bears)
    out << "  c Cell  ^ Persistence";
  if (view.crowdstrike)
    out << "  eD Detection  eP Prevention";
  if (view.spacex)
    out << "  O Orbital  +O StarLink";
  if (view.scale)
    out << "  T Labeling Center  s Data Samples";
  if (view.swarm)
    out << "  O Orchestrator  ! Overload  U GPU Cluster";
  if (view.botnet)
    out << "  ? Hidden Payload | view for Payloads";
  if (view.att)
    out << "  E Exchange | AT&T public hand and prices in view";
  if (view.aws) {
    out << "  C Data Center  P Billing Center  G Gateway";
    out << "\nAWS Private Cloud: " << view.aws->cloud_processes
        << " processes | Quotas";
    for (const auto quota : view.aws->quotas)
      out << ' ' << quota;
    out << " | view for Catalog";
  }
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
  out << '\n' << "COMMANDS\n" << available_commands(view) << '\n';
  if (view.turn && !view.winner) {
    for (const auto &card : view.play_areas[seat_index(view.viewer)]) {
      if (card.effect->effect == Effect::abstraction && !view.abstraction_used)
        out << "abstract " << card.id << " CARD_ID SUIT COMMAND\n";
      if (card.effect->effect == Effect::sudo_override &&
          view.viewer == view.active)
        out << "sudo " << card.id << " PAYMENT_ID NODE COMMAND\n";
    }
  }
  if (view.crowdstrike && view.turn && !view.winner) {
    if (view.standard->faction_for(view.viewer) == Faction::crowdstrike &&
        view.crowdstrike->reserves)
      out << "crowd release-reserves COUNT\n";
    else if (view.active == view.viewer && view.turn->phase != Phase::sync)
      out << "exception NODE\n";
  }
  if (view.spacex && view.active == view.viewer && view.turn && !view.winner) {
    out << "constellation  |  deck-draw";
    if (view.standard->faction_for(view.viewer) != Faction::spacex)
      out << "  |  open-access NODE [CARD_ID]";
    out << '\n';
  }
  if (view.botnet && view.turn && view.turn->phase != Phase::sync &&
      view.active == view.viewer && !view.botnet->payload_supply)
    out << "probe NODE ddos|lockout|blackmail|phishing CARD_ID\n";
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
    std::cout
        << "deck base|extensions|automation\n"
           "map campus|backbone|switchboard|firewall|partition|outage\n"
           "opponent ibm|gnu|worm|virus  |  players 2|3|4\n"
           "factions FACTION FACTION [FACTION ...]\n"
           "draft 2|3|4 [ELIGIBLE_FACTION ...]\n"
           "Factions: microsoft ibm gnu worm virus aws att botnet swarm scale "
           "spacex\n"
           "rules standard|advanced  |  landmarks 0|1|2\n"
           "worm-pack base|att|worm|frontiers|all\n"
           "relocate-landmark yes|no (optional on Firewall or Switchboard)\n"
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
              << deck_name(configuration.deck) << " deck | Worm pack "
              << worm_pack_name(configuration.worm_pack) << " | "
              << configuration.landmarks << " landmarks | Seed "
              << (seed ? std::to_string(*seed) : "random");
    if (configuration.relocate_preplaced_landmark)
      std::cout << " | Printed landmark eligible for relocation";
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
      if (configuration.relocate_preplaced_landmark &&
          (!configuration.landmarks ||
           (configuration.map != MapKind::firewall &&
            configuration.map != MapKind::switchboard))) {
        std::cout << "Relocation needs optional landmarks on Firewall or "
                     "Switchboard.\n";
        continue;
      }
      if (!configuration.landmarks || configuration.advanced) {
        try {
          MatchSession probe{seed.value_or(0), configuration};
          return true;
        } catch (const std::invalid_argument &error) {
          std::cout << error.what() << '\n';
          continue;
        }
      }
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
          (!(fields >> players) || players < 2 || players > max_seats)) {
        std::cout << "Choose draft 2, draft 3, or draft 4.\n";
        continue;
      }
      std::vector<Faction> choices;
      bool legal = true;
      while (fields >> value) {
        auto faction = parse_faction(value);
        if (faction == Faction::worm &&
            std::ranges::find(choices, Faction::worm) != choices.end())
          faction = Faction::worm_two;
        if (!faction || std::ranges::find(choices, *faction) != choices.end()) {
          legal = false;
          break;
        }
        choices.push_back(*faction);
      }
      if (command == "draft") {
        if (choices.empty())
          choices = {Faction::microsoft, Faction::ibm,   Faction::gnu,
                     Faction::worm,      Faction::virus, Faction::aws};
        if (players == 2)
          std::erase_if(choices, [](Faction faction) {
            return !militant_faction(faction);
          });
        if (players == 2 && legal && choices.size() <= players) {
          configuration.draft.reset();
          configuration.factions =
              FactionRoster{Faction::microsoft, Faction::ibm};
          if (choices.size() == 2)
            std::ranges::copy(choices, configuration.factions->begin());
          configuration.mode = MatchMode::standard;
          configuration.advanced = false;
          configuration.landmarks = 0;
          configuration.relocate_preplaced_landmark = false;
          std::cout << "Two-player draft needs three militants. "
                       "Using Standard Setup.\n";
          continue;
        }
        const bool militant = std::ranges::any_of(choices, militant_faction);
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
    if (command == "worm-pack") {
      if (const auto pack = parse_worm_pack(value)) {
        configuration.worm_pack = *pack;
        continue;
      }
    } else if (command == "deck") {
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
    } else if (command == "relocate-landmark" &&
               (value == "yes" || value == "no")) {
      configuration.relocate_preplaced_landmark = value == "yes";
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
