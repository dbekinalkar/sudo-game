#include "cli.hpp"

#ifdef SUDO_GAME_TERMINAL
#include "tui.hpp"
#endif

#include <algorithm>
#include <charconv>
#include <iostream>
#include <sstream>

namespace sudo_game {
namespace {

std::size_t seat_number(Seat seat) {
  return seat_index(seat) + 1;
}

constexpr std::array<std::string_view, 6> casualty_names{
    "slot1", "slot2", "slot3", "license", "hq", "adoption"};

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
    if (view.storage_hub)
      restoring += view.storage_hub->counts[0];
    for (const auto &pending : view.restore_order)
      restoring += pending.count;
    out << "Process reserves (Microsoft / "
        << (view.gnu     ? "GNU"
            : view.worm  ? "Worm"
            : view.virus ? "Virus"
                         : "IBM")
        << "): "
        << process_reserve(view.board, Seat::one) - restoring -
               view.crash_dump_processes[0]
        << " / "
        << (view.gnu    ? std::to_string(view.gnu->reserve)
            : view.worm ? "-"
            : view.virus
                ? std::to_string(view.virus->reserve)
                : std::to_string(process_reserve(view.board, Seat::two) -
                                 view.crash_dump_processes[1]))
        << '\n';
    if (view.crash_dump_processes[0] || view.crash_dump_processes[1])
      out << "Crash Dumps (processes by seat): " << view.crash_dump_processes[0]
          << " / " << view.crash_dump_processes[1] << '\n';
    if (setup.waiting && !view.landmark_setup) {
      out << "Standard setup | Waiting for seat " << seat_number(*setup.waiting)
          << (*setup.waiting == Seat::one ? " (Microsoft)\n"
              : view.gnu                  ? " (GNU)\n"
              : view.worm                 ? " (Worm)\n"
              : view.virus                ? " (Virus)\n"
                                          : " (IBM)\n");
      if (view.viewer == setup.waiting) {
        out << (*setup.waiting == Seat::one
                    ? "Choose a corner HQ and three service locations with "
                      "setup-microsoft HQ LICENSE BUILD UPDATE.\n"
                : view.gnu ? "Enter setup-gnu to draw the starting Repo.\n"
                : view.worm
                    ? "Choose setup-worm thief|recycler|ranger F1..F7.\n"
                : view.virus
                    ? "Choose setup-virus CORNER Compute|Storage|Network.\n"
                    : "Choose a corner and an operator (compiler, "
                      "provisioning, strike, salvage) with setup-ibm CORNER "
                      "OPERATOR.\n");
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
      out << "Starting hand selected. Waiting for the other seat.\n";
  }
  out << "Score (seat 1 / seat 2): " << view.scores[0] << " / "
      << view.scores[1] << '\n';
  if (view.winner) {
    out << "Seat " << seat_number(*view.winner) << " won.\n";
  }
  if (view.turn) {
    out << "Phase: " << phase_name(view.turn->phase);
    if (view.turn->phase == Phase::run && view.active == Seat::one) {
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
        case Effect::build_automation:
          out << "compile CARD_ID with no compilation nodes, "
                 "or end to reveal if you cannot compile.\n";
          break;
        case Effect::remote_orchestration:
          out << "orchestrate PAYMENT_ID NODE ATTACKER_SEAT, or end if no "
                 "battle is possible.\n";
          break;
        case Effect::batch_processing:
          out << (view.viewer == Seat::two && view.worm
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
  if (view.ibm_queue && view.active == Seat::two) {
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
          << " | Microsoft enters copyleft CARD_ID or copyleft reveal.\n";
    } else if (view.gnu->response_choices == std::vector{GnuResponse::repo}) {
      out << "GNU must discard " << view.gnu->trim_repo_count
          << " Source card(s) using trim-repo CARD_ID ...\n";
    }
    for (const auto &source : view.gnu->sources) {
      out << "  " << source.id << "  ";
      write_card(out, source.face);
      out << '\n';
    }
    if (view.active == Seat::two && view.turn &&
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
  if (view.worm && view.worm->setup) {
    const auto &worm = *view.worm;
    out << "Worm (" << worm_profile_name(worm.setup->profile) << ") at "
        << view.map.location_name(*worm.pawn) << '\n';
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
      out << "| The active seat enters storage-order 1 or storage-order 2.\n";
    }
  }
  if (view.restore) {
    out << "System Restore | Waiting for seat 1 | " << view.restore->count
        << " removed at " << view.map.node(view.restore->from).name << '\n';
    if (view.viewer == Seat::one)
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
      out << "The active seat chooses response order with effect-order 1 or "
             "effect-order 2.\n";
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
      << " | Hands: " << view.hand_sizes[0] << ", " << view.hand_sizes[1]
      << '\n';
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
    if (card.effect && card.effect->effect == Effect::pending) {
      out << " | Effect pending";
    } else if (card.effect) {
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
  out << map_name(view.map.kind)
      << " | Processes: seat 1 / seat 2 | Open links\n";
  for (const auto &node : view.map.nodes) {
    const auto &state = view.board[node_index(node.id)];
    const auto &processes = state.processes;
    out << node.name << ' ' << node.suit << " | " << processes[0] << " / "
        << processes[1] << " |";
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
    if (view.worm && view.worm->pawn == CampusLocation{node.id})
      out << " | Worm";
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
  out << "Modules | Market / seat 1 / seat 2\n";
  for (std::size_t index = 0; index < module_index(Module::scanner); ++index) {
    out << index + 1 << ". " << module_name(static_cast<Module>(index)) << " | "
        << view.module_market[index] << " / " << view.compiled_modules[0][index]
        << " / " << view.compiled_modules[1][index];
    const auto first = view.exhausted_modules[0][index];
    const auto second = view.exhausted_modules[1][index];
    if (first || second)
      out << " | Exhausted: " << first << " / " << second;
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
      type == "license"  ? std::optional{ServiceType::license_server}
      : type == "server" ? std::optional{ServiceType::build_server}
      : type == "update" ? std::optional{ServiceType::windows_update}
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

std::string render_log(const std::vector<LogEntry> &log, const BoardMap &map) {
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
      } else {
        out << "GNU set up the Repo";
      }
      break;
    case EventKind::phase_started:
      out << "Seat " << seat_number(*entry.actor) << " entered "
          << phase_name(*entry.phase);
      break;
    case EventKind::service_built:
      out << (*entry.service == ServiceType::infected_host  ? "Virus"
              : *entry.service == ServiceType::distribution ? "GNU"
              : *entry.actor == Seat::one                   ? "Microsoft"
                                                            : "IBM")
          << " built a " << service_name(*entry.service) << " at "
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
      out << "Worm aided Microsoft with ";
      write_card(out, *entry.card);
      if (entry.module)
        out << " for " << module_name(*entry.module);
      break;
    case EventKind::worm_stole:
    case EventKind::worm_salvaged:
      out << (entry.kind == EventKind::worm_stole ? "Worm stole "
                                                  : "Worm salvaged ");
      write_card(out, *entry.card);
      break;
    case EventKind::subroutine_completed:
      out << "Worm completed " << entry.subroutine->name << " ("
          << entry.subroutine->suit << ')';
      break;
    case EventKind::worm_terminated:
      out << "Worm removed a Microsoft piece at "
          << map.node(*entry.battle_node).name;
      break;
    case EventKind::link_opened:
      out << "Seat " << seat_number(*entry.actor) << " opened "
          << map.node(entry.move->from).name << '-'
          << map.node(entry.move->to).name << " by spending ";
      write_card(out, *entry.card);
      break;
    case EventKind::exchange_received:
      out << "Seat " << seat_number(*entry.actor) << " received ";
      write_card(out, *entry.card);
      out << " in the Peer-to-Peer Exchange";
      break;
    case EventKind::exchange_gifted:
      out << "Seat " << seat_number(*entry.actor) << " returned ";
      write_card(out, *entry.card);
      out << " in the Peer-to-Peer Exchange";
      break;
    case EventKind::package_taken:
      out << "Seat " << seat_number(*entry.actor) << " took ";
      write_card(out, *entry.card);
      out << " with Package Theft";
      break;
    case EventKind::package_gifted:
      out << "Seat " << seat_number(*entry.actor) << " gave a card to seat "
          << seat_number(opponent(*entry.actor)) << " with Package Theft";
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
    return "Issue License requires a License Server, a matching card, and an "
           "available license.";
  case CommandStatus::choose_init_licenses:
    return "Allocate the remaining licenses among nodes with License Servers "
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
    return "Both seats must keep three starting cards before play.";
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

std::string_view cli_help() {
  return "Commands: view, board, market, log, draw, discard CARD_ID, compile "
         "CARD_ID NODE..., move FROM TO "
         "COUNT, battle NODE, interrupt CARD_ID, pass, end, undo, redo, help, "
         "quit\n"
         "Microsoft Run: march FROM TO COUNT [FROM TO COUNT], admin CARD_ID, "
         "build TYPE NODE [PAYMENT ...], issue CARD_ID NODE, roll-out [NODE "
         "...]\n";
}

static std::string execute_request(MatchSession &match, Seat viewer,
                                   Revision expected, bool controls_history,
                                   std::string_view input) {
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

  CommandStatus status;
  if (input.starts_with("setup-")) {
    const auto setup = parse_setup(input, map);
    if (!setup) {
      return "Usage: setup-microsoft HQ LICENSE BUILD UPDATE or setup-ibm "
             "CORNER OPERATOR or setup-gnu or setup-worm PROFILE REGION\n";
    }
    status = match.submit(viewer, expected, *setup);
  } else if (input.starts_with("place-landmark ")) {
    const auto node = map.find_node(input.substr(15));
    if (!node)
      return "Usage: place-landmark NODE\n";
    status = match.submit(viewer, expected, PlaceLandmark{*node});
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
    status = match.submit(viewer, expected, use);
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
    status = match.submit(viewer, expected, keep);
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
    status = match.submit(viewer, expected, OpenLink{*from, *to, *card});
  } else if (input.starts_with("shuttle ")) {
    std::istringstream fields{std::string(input.substr(8))};
    auto move = read_move(fields, map);
    std::string extra;
    if (!move || fields >> extra)
      return "Usage: shuttle FROM TO COUNT\n";
    move->shuttle = true;
    status = match.submit(viewer, expected, *move);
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
    status = match.submit(viewer, expected,
                          VirusAction{VirusRun{kind, *card, node}});
  } else if (input.starts_with("raid ")) {
    const auto arguments = input.substr(5);
    if (const auto node = map.find_node(arguments)) {
      status = match.submit(viewer, expected,
                            VirusAction{VirusRaid{*node, {}, true}});
    } else {
      std::istringstream fields{std::string(arguments)};
      const auto move = read_move(fields, map);
      std::string follow, extra;
      const bool battle = static_cast<bool>(fields >> follow);
      if (!move || (battle && follow != "battle") || fields >> extra)
        return "Usage: raid NODE or raid FROM TO COUNT [battle]\n";
      status = match.submit(viewer, expected,
                            VirusAction{VirusRaid{move->from, move, battle}});
    }
  } else if (input.starts_with("convert ")) {
    const auto node = map.find_node(input.substr(8));
    if (!node)
      return "Usage: convert NODE\n";
    status = match.submit(viewer, expected, VirusAction{VirusConvert{*node}});
  } else if (input.starts_with("replace ")) {
    std::istringstream fields{std::string(input.substr(8))};
    std::string target, name, extra;
    if (!(fields >> target >> name) || fields >> extra)
      return "Usage: replace NODE SLOT (1..3)\n";
    const auto node = map.find_node(target);
    const auto slot = parse_card_id(name);
    if (!node || !slot || *slot < 1 || *slot > 3)
      return "Usage: replace NODE SLOT (1..3)\n";
    status = match.submit(
        viewer, expected,
        VirusAction{VirusReplace{*node, static_cast<std::size_t>(*slot - 1)}});
  } else if (input.starts_with("hop ") || input.starts_with("worm-move ")) {
    const auto name = input.substr(input.find(' ') + 1);
    const auto hop = input.starts_with("hop ");
    if (const auto node = map.find_node(name))
      status = match.submit(viewer, expected, WormMove{*node, hop});
    else if (const auto region = map.find_region(name))
      status = match.submit(viewer, expected, WormMove{*region, hop});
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
    status = match.submit(viewer, expected, command);
  } else if (input.starts_with("aid ")) {
    std::istringstream fields{std::string(input.substr(4))};
    std::string payment, id, taken, extra;
    if (!(fields >> payment >> id))
      return "Usage: aid INDEX CARD_ID [MODULE_ID]\n";
    const auto index = parse_card_id(payment);
    const auto card = parse_card_id(id);
    if (!index || !*index || !card)
      return "Usage: aid INDEX CARD_ID [MODULE_ID]\n";
    WormAid aid{static_cast<std::size_t>(*index - 1), *card, {}};
    if (fields >> taken) {
      const auto module = parse_card_id(taken);
      if (!module || !*module || *module > module_index(Module::scanner) ||
          fields >> extra)
        return "Use the module number from market.\n";
      aid.take = static_cast<Module>(*module - 1);
    }
    status = match.submit(viewer, expected, WormAction{aid});
  } else if (input == "steal") {
    status = match.submit(viewer, expected, WormAction{WormSteal{}});
  } else if (input.starts_with("salvage ") || input.starts_with("repair ")) {
    const auto index = parse_card_id(input.substr(input.find(' ') + 1));
    if (!index || !*index)
      return "Usage: salvage CARD_ID or repair INDEX\n";
    const WormAction command =
        input.starts_with("salvage ")
            ? WormAction{WormSalvage{*index}}
            : WormAction{WormRepair{static_cast<std::size_t>(*index - 1)}};
    status = match.submit(viewer, expected, command);
  } else if (input == "terminate" || input.starts_with("terminate ")) {
    WormTerminate command{};
    if (input.starts_with("terminate ")) {
      const auto target = std::ranges::find(casualty_names, input.substr(10));
      if (target == casualty_names.end())
        return "Usage: terminate [slot1|slot2|slot3|license|hq]\n";
      command.target = static_cast<Casualty>(target - casualty_names.begin());
    }
    status = match.submit(viewer, expected, WormAction{command});
  } else if (input.starts_with("subroutine ")) {
    std::istringstream fields{std::string(input.substr(11))};
    std::string id, reward, extra;
    if (!(fields >> id >> reward) || fields >> extra)
      return "Usage: subroutine INDEX score|draw\n";
    const auto index = parse_card_id(id);
    if (!index || *index == 0 || (reward != "score" && reward != "draw"))
      return "Usage: subroutine INDEX score|draw\n";
    status = match.submit(
        viewer, expected,
        RunSubroutine{static_cast<std::size_t>(*index - 1), reward == "draw"});
  } else if (input.starts_with("commit ")) {
    const auto card = parse_card_id(input.substr(7));
    if (!card)
      return "Usage: commit CARD_ID\n";
    status = match.submit(viewer, expected, CommitCode{*card});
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
    status = match.submit(viewer, expected, command);
  } else if (input.starts_with("train ")) {
    const auto card = parse_card_id(input.substr(6));
    if (!card)
      return "Usage: train CARD_ID\n";
    status = match.submit(viewer, expected, TrainMaintainer{*card});
  } else if (input.starts_with("gnu-order ")) {
    const auto choice = std::ranges::find(gnu_response_names, input.substr(10));
    if (choice == gnu_response_names.end())
      return "Usage: gnu-order restore|copyleft|repo\n";
    status = match.submit(viewer, expected,
                          OrderGnuResponses{static_cast<GnuResponse>(
                              choice - gnu_response_names.begin())});
  } else if (input.starts_with("copyleft ")) {
    CopyleftResponse command{};
    if (input != "copyleft reveal") {
      command.card = parse_card_id(input.substr(9));
      if (!command.card)
        return "Usage: copyleft CARD_ID or copyleft reveal\n";
    }
    status = match.submit(viewer, expected, command);
  } else if (input.starts_with("trim-repo ")) {
    std::istringstream fields{std::string(input.substr(10))};
    TrimRepo command{};
    for (std::string id; fields >> id;) {
      const auto card = parse_card_id(id);
      if (!card)
        return "Usage: trim-repo CARD_ID ...\n";
      command.cards.push_back(*card);
    }
    status = match.submit(viewer, expected, command);
  } else if (input.starts_with("recruit ") || input.starts_with("organize ")) {
    const auto node = map.find_node(input.substr(input.find(' ') + 1));
    if (!node)
      return "Usage: recruit NODE or organize NODE\n";
    const auto action = input.starts_with("recruit ") ? GnuSyncKind::recruit
                                                      : GnuSyncKind::organize;
    status = match.submit(viewer, expected, GnuSyncAction{*node, action});
  } else if (input == "undo" || input == "redo") {
    if (!controls_history) {
      return "History controls belong to the host seat.\n";
    }
    status = input == "undo" ? match.undo(expected) : match.redo(expected);
  } else if (input == "draw") {
    status = match.submit(viewer, expected, DrawCard{});
  } else if (input == "end") {
    status = match.submit(viewer, expected, EndTurn{});
  } else if (input.starts_with("discard ")) {
    const auto card = parse_card_id(input.substr(8));
    if (!card) {
      return "Usage: discard CARD_ID\n";
    }
    status = match.submit(viewer, expected, DiscardCard{*card});
  } else if (input == "compile" || input.starts_with("compile ")) {
    const auto command = input.starts_with("compile ")
                             ? parse_compile(input.substr(8), map)
                             : std::nullopt;
    if (!command) {
      return "Usage: compile CARD_ID NODE [NODE ...] "
             "[at NODE | trade GIFT_ID TAKE_ID]\n";
    }
    status = match.submit(viewer, expected, *command);
  } else if (input == "move" || input.starts_with("move ")) {
    std::istringstream fields{input.size() > 5 ? std::string(input.substr(5))
                                               : ""};
    const auto move = read_move(fields, map);
    std::string extra;
    if (!move || fields >> extra) {
      return "Usage: move FROM TO COUNT, with Campus node names such as A1 "
             "A2.\n";
    }
    status = match.submit(viewer, expected, *move);
  } else if (input.starts_with("march ")) {
    const auto march = parse_march(input.substr(6), map);
    if (!march)
      return "Usage: march FROM TO COUNT [FROM TO COUNT]\n";
    status = match.submit(viewer, expected, *march);
  } else if (input.starts_with("admin ")) {
    const auto card = parse_card_id(input.substr(6));
    if (!card)
      return "Usage: admin CARD_ID\n";
    status = match.submit(viewer, expected, RunAsAdministrator{*card});
  } else if (input.starts_with("init-order ")) {
    const auto card = parse_card_id(input.substr(11));
    if (!card)
      return "Usage: init-order CARD_ID\n";
    status = match.submit(viewer, expected, SelectInitEffect{*card});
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
    status = linking ? match.submit(viewer, expected,
                                    UseDynamicLinking{
                                        *id, static_cast<Module>(*cost - 1),
                                        effect_action})
                     : match.submit(viewer, expected,
                                    UseWorker{*id, *cost, effect_action});
  } else if (input.starts_with("batch ")) {
    const auto arguments = input.substr(6);
    constexpr auto usage =
        "Usage: batch [shuttle] FROM TO COUNT | batch worm NODE\n";
    if (arguments.starts_with("worm ")) {
      const auto node = map.find_node(arguments.substr(5));
      if (!node)
        return usage;
      status =
          match.submit(viewer, expected, BatchMove{WormMove{*node, false}});
    } else {
      const bool shuttle = arguments.starts_with("shuttle ");
      std::istringstream fields{
          std::string(shuttle ? arguments.substr(8) : arguments)};
      auto move = read_move(fields, map);
      std::string extra;
      if (!move || fields >> extra)
        return usage;
      move->shuttle = shuttle;
      status = match.submit(viewer, expected, BatchMove{*move});
    }
  } else if (input.starts_with("orchestrate ")) {
    std::istringstream fields{std::string(input.substr(12))};
    std::string card, name, attacker, extra;
    constexpr auto usage = "Usage: orchestrate PAYMENT_ID NODE 1|2\n";
    if (!(fields >> card >> name >> attacker) || fields >> extra ||
        (attacker != "1" && attacker != "2"))
      return usage;
    const auto payment = parse_card_id(card);
    const auto node = map.find_node(name);
    if (!payment || !node)
      return usage;
    status = match.submit(
        viewer, expected,
        OrchestrateBattle{*payment, *node,
                          attacker == "1" ? Seat::one : Seat::two});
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
    status =
        match.submit(viewer, expected, HijackProcess{*effect, *cost, *node});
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
    status = match.submit(viewer, expected, command);
  } else if (input.starts_with("gift ")) {
    const auto card = parse_card_id(input.substr(5));
    if (!card)
      return "Usage: gift CARD_ID\n";
    status = match.submit(viewer, expected, ExchangeGift{*card});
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
    status = match.submit(viewer, expected, effect);
  } else if (input.starts_with("build ")) {
    const auto build = parse_build(input.substr(6), map);
    if (!build)
      return "Usage: build license|server|update NODE [PAYMENT ...]\n";
    status = match.submit(viewer, expected, *build);
  } else if (input.starts_with("issue ")) {
    const auto issue = parse_issue(input.substr(6), map);
    if (!issue)
      return "Usage: issue CARD_ID NODE\n";
    status = match.submit(viewer, expected, *issue);
  } else if (input.starts_with("licenses ")) {
    PlaceInitLicenses allocation{};
    std::istringstream fields{std::string(input.substr(9))};
    if (!read_nodes(fields, allocation.nodes, map))
      return "Usage: licenses NODE [NODE ...]\n";
    status = match.submit(viewer, expected, allocation);
  } else if (input.starts_with("submit ")) {
    const auto job = parse_job_submission(input.substr(7));
    if (!job)
      return "Usage: submit CARD_ID recruit|move|battle|build\n";
    status = match.submit(viewer, expected, *job);
  } else if (input.starts_with("job ")) {
    const auto job = parse_run_job(input.substr(4), map);
    if (!job)
      return "Usage: job INDEX [NODE [TO COUNT]]\n";
    status = match.submit(viewer, expected, *job);
  } else if (input.starts_with("cold-start ")) {
    const auto node = map.find_node(input.substr(11));
    if (!node)
      return "Usage: cold-start NODE\n";
    status = match.submit(viewer, expected, ColdStart{*node});
  } else if (input.starts_with("operator ")) {
    const auto choice = parse_operator(input.substr(9));
    if (!choice)
      return "Usage: operator compiler|provisioning|strike|salvage\n";
    status = match.submit(viewer, expected, ChooseIbmOperator{*choice});
  } else if (input == "roll-out" || input.starts_with("roll-out ")) {
    RollOut roll_out{};
    std::istringstream fields{input.size() > 9 ? std::string(input.substr(9))
                                               : ""};
    if (!read_nodes(fields, roll_out.nodes, map))
      return "Usage: roll-out [NODE ...]\n";
    status = match.submit(viewer, expected, roll_out);
  } else if (input == "battle" || input.starts_with("battle ")) {
    const auto node = input.starts_with("battle ")
                          ? map.find_node(input.substr(7))
                          : std::nullopt;
    if (!node) {
      return "Usage: battle NODE, with a Campus node name such as C1.\n";
    }
    status = match.submit(viewer, expected, StartBattle{*node});
  } else if (input == "storage-order 1" || input == "storage-order 2") {
    status = match.submit(
        viewer, expected,
        OrderStorageHub{input.back() == '1' ? Seat::one : Seat::two});
  } else if (input == "storage-hub") {
    status = match.submit(viewer, expected, ChooseStorageHub{true});
  } else if (input == "retry-attack") {
    status = match.submit(viewer, expected, ResolveRetryAttack{true});
  } else if (input.starts_with("follow-up ")) {
    const auto card = parse_card_id(input.substr(10));
    if (!card)
      return "Usage: follow-up CARD_ID\n";
    status = match.submit(viewer, expected, ResolveMovementEffect{card, {}});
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
      status =
          match.submit(viewer, expected,
                       ResolveMovementEffect{card, WormMove{*node, false}});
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
      status =
          match.submit(viewer, expected, ResolveMovementEffect{card, *move});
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
    status = match.submit(viewer, expected, response);
  } else if (input.starts_with("pre-roll ")) {
    const auto card = parse_card_id(input.substr(9));
    if (!card)
      return "Usage: pre-roll CARD_ID\n";
    status = match.submit(viewer, expected, SelectBeforeRoll{*card});
  } else if (input.starts_with("watchdog ")) {
    const auto choice = input.substr(9);
    const auto card = parse_card_id(choice);
    if (!card && choice != "return")
      return "Usage: watchdog return|PAYMENT_ID\n";
    status = match.submit(viewer, expected, ResolveWatchdog{card});
  } else if (input.starts_with("deploy ")) {
    std::istringstream fields{std::string(input.substr(7))};
    const auto move = read_move(fields, map);
    std::string extra;
    if (!move || fields >> extra)
      return "Usage: deploy FROM TO COUNT\n";
    status = match.submit(viewer, expected, ResolveDeployment{move});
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
    status = aggressive ? match.submit(viewer, expected,
                                       ChooseAggressiveExecution{
                                           payment, std::move(response)})
                        : match.submit(viewer, expected, response);
  } else if (input == "effect-order 1" || input == "effect-order 2") {
    status = match.submit(
        viewer, expected,
        OrderBattleEffects{input.back() == '1' ? Seat::one : Seat::two});
  } else if (input.starts_with("restore-next ")) {
    const auto node = map.find_node(input.substr(13));
    if (!node)
      return "Usage: restore-next NODE\n";
    status = match.submit(viewer, expected, ChooseRestoreNode{*node});
  } else if (input.starts_with("restore ")) {
    const auto card = parse_card_id(input.substr(8));
    if (!card)
      return "Usage: restore CARD_ID\n";
    status = match.submit(viewer, expected, RestoreResponse{card});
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
    status = match.submit(viewer, expected, choices);
  } else if (input.starts_with("exception ")) {
    const auto cost = input.substr(10);
    const auto payment = parse_card_id(cost);
    if (!payment && cost != "spend")
      return "Usage: exception spend|PAYMENT_ID\n";
    status = match.submit(viewer, expected, PlayExceptionHandler{payment});
  } else if (input.starts_with("interrupt ")) {
    const auto card = parse_card_id(input.substr(10));
    if (!card) {
      return "Usage: interrupt CARD_ID\n";
    }
    status = match.submit(viewer, expected, BattleResponse{card});
  } else {
    return "Unknown command. Enter help for available commands.\n";
  }
  return std::string(status_message(status)) + '\n' +
         render_view(match.view_for(viewer));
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

void run_local(MatchSession &match, std::uint32_t seed, const SaveMatch &save) {
  auto viewer = match.view_for(Seat::one).active;
  std::cout << "Local two-seat match | Seed: " << seed << '\n'
            << cli_help() << "Use seat 1 or seat 2 to switch the local view.\n"
            << render_view(match.view_for(viewer));

  std::string input;
  while (std::cout << "> " && std::getline(std::cin, input) &&
         input != "quit") {
    if (input == "seat 1" || input == "seat 2") {
      viewer = input == "seat 1" ? Seat::one : Seat::two;
      std::cout << render_view(match.view_for(viewer));
    } else {
      std::cout << handle_request(match, viewer, match.revision(), true, input,
                                  save);
    }
  }
}

}  // namespace sudo_game
