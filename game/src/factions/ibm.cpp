#include "match/match.hpp"

#include <algorithm>
#include <limits>
#include <numeric>

namespace sudo_game {
namespace {

constexpr std::size_t column_index(JobColumn column) {
  return static_cast<std::size_t>(column);
}

bool has_mainframe(const NodeState &node) {
  return std::ranges::any_of(node.slots, [](const auto &slot) {
    const auto *service = std::get_if<Service>(&slot);
    return service && service->type == ServiceType::mainframe;
  });
}

std::span<ExpansionSlot> usable_slots(NodeState &node, NodeId id,
                                      const BoardMap &map) {
  return std::span(node.slots).first(map.node(id).expansion_slots);
}

bool matches(NodeId node, std::string_view suit, const BoardMap &map) {
  return node_index(node) < campus_node_count &&
         (suit == "Root" || map.matches(node, suit));
}

}  // namespace

void MatchSession::Frame::add_system_jobs() {
  for (const auto column : state.standard->system_jobs) {
    state.ibm_queue->columns[column_index(column)].insert(
        state.ibm_queue->columns[column_index(column)].begin(), IbmJob{});
  }
}

void MatchSession::Frame::reset_ibm_turn() {
  auto &queue = *state.ibm_queue;
  queue.submitted = 0;
  queue.submitted_root = false;
  queue.cold_started = false;
  queue.running = false;
  for (auto &column : queue.columns)
    for (auto &job : column)
      job.ran = false;
}

std::optional<JobColumn> MatchSession::Frame::next_job_column() const {
  const auto &columns = state.ibm_queue->columns;
  for (std::size_t index = 0; index < columns.size(); ++index) {
    if (std::ranges::any_of(columns[index],
                            [](const IbmJob &job) { return !job.ran; }))
      return static_cast<JobColumn>(index);
  }
  return std::nullopt;
}

bool MatchSession::Frame::can_place_outside_hq(NodeId id) const {
  return node_index(id) < state.board.size() &&
         (!state.standard->microsoft ||
          state.standard->headquarters_destroyed ||
          state.standard->microsoft->headquarters != id);
}

std::vector<NodeId> MatchSession::Frame::cold_start_nodes() const {
  const auto ibm = state.standard->seat_for(Faction::ibm).value();
  const auto track = static_cast<std::size_t>(ServiceType::mainframe);
  if (state.standard->service_tracks[track] == 0 ||
      available_processes(ibm) < 3 ||
      std::ranges::any_of(state.board, has_mainframe))
    return {};

  std::size_t fewest = std::numeric_limits<std::size_t>::max();
  std::vector<NodeId> choices;
  for (const auto &item : state.map.nodes) {
    const auto &node = state.board[node_index(item.id)];
    if (!can_place_outside_hq(item.id) ||
        std::ranges::none_of(std::span(node.slots).first(item.expansion_slots),
                             [](const auto &slot) {
                               return std::holds_alternative<std::monostate>(
                                   slot);
                             }))
      continue;
    const auto total = std::accumulate(node.processes.begin(),
                                       node.processes.end(), std::size_t{});
    if (total < fewest) {
      choices.clear();
      fewest = total;
    }
    if (total == fewest)
      choices.push_back(item.id);
  }
  return choices;
}

IbmQueueView MatchSession::Frame::view_ibm_queue() const {
  const auto &queue = *state.ibm_queue;
  IbmQueueView view{{},
                    next_job_column(),
                    queue.operators,
                    {},
                    queue.submitted,
                    queue.running,
                    queue.choosing_operator};
  if (state.turn && state.faction_for(state.active) == Faction::ibm &&
      state.turn->phase == Phase::init && queue.submitted > 0)
    view.cold_start_nodes = cold_start_nodes();
  for (std::size_t index = 0; index < queue.columns.size(); ++index) {
    for (const auto &job : queue.columns[index]) {
      view.columns[index].push_back({job.suit, !job.card, job.ran});
    }
  }
  return view;
}

CommandStatus MatchSession::Frame::submit_job(const SubmitIbmJob &command) {
  const auto ibm = state.standard->seat_for(Faction::ibm).value();
  auto &queue = *state.ibm_queue;
  auto &hand = state.hands[seat_index(ibm)];
  const auto index = column_index(command.column);
  if (index >= queue.columns.size() || queue.submitted == 2 ||
      queue.cold_started)
    return CommandStatus::invalid_job;
  const auto card = std::ranges::find(hand, command.card);
  if (card == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto suit = action_suit(ibm, *card);
  const bool root = suit == "Root";
  if (root && queue.submitted_root)
    return CommandStatus::invalid_job;
  queue.submitted_root |= root;
  ++queue.submitted;
  queue.columns[index].push_back({*card, false, suit});
  events.push_back({.kind = EventKind::job_submitted,
                    .actor = ibm,
                    .card = *card,
                    .job_column = command.column});
  hand.erase(card);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::run_job(const RunIbmJob &command,
                                           std::optional<Seat> target) {
  const auto ibm = state.standard->seat_for(Faction::ibm).value();
  const auto column = next_job_column();
  if (!column)
    return CommandStatus::invalid_job;
  if (target && column != JobColumn::battle)
    return CommandStatus::invalid_target;
  auto &jobs = state.ibm_queue->columns[column_index(*column)];
  if (command.index >= jobs.size() || jobs[command.index].ran)
    return CommandStatus::invalid_job;

  auto &job = jobs[command.index];
  const auto suit = job.suit;
  const auto recruit_count =
      state.standard->ibm->system_operator == IbmOperator::provisioning
          ? std::size_t{2}
          : std::size_t{1};
  auto &mainframes =
      state.standard
          ->service_tracks[static_cast<std::size_t>(ServiceType::mainframe)];
  const auto valid_node = [&](NodeId id) {
    if (!matches(id, suit, state.map))
      return false;
    auto &node = state.board[node_index(id)];
    switch (*column) {
    case JobColumn::recruit:
      return can_place_outside_hq(id) && has_mainframe(node) &&
             available_processes(ibm) >= recruit_count;
    case JobColumn::battle:
      return std::ranges::any_of(
          state.turn_order.participating(),
          [&](Seat seat) { return can_start_battle(ibm, id, seat); });
    case JobColumn::build:
      return mainframes > 0 && can_place_outside_hq(id) && rules_at(ibm, id) &&
             !has_mainframe(node) &&
             std::ranges::any_of(
                 usable_slots(node, id, state.map), [](const auto &slot) {
                   return std::holds_alternative<std::monostate>(slot);
                 });
    case JobColumn::move:
      return std::ranges::any_of(
          state.map.nodes, [&](const CampusNode &destination) {
            return validate_move(ibm, {id, destination.id, 1}) ==
                   CommandStatus::accepted;
          });
    }
    return false;
  };

  if (std::ranges::none_of(state.map.nodes, [&](const CampusNode &node) {
        return valid_node(node.id);
      })) {
    abend();
    return CommandStatus::accepted;
  }
  if (*column == JobColumn::move) {
    if (!command.move || command.node ||
        !matches(command.move->from, suit, state.map) ||
        move(ibm, *command.move) != CommandStatus::accepted)
      return CommandStatus::invalid_job;
  } else {
    if (!command.node || command.move || !valid_node(*command.node))
      return CommandStatus::invalid_job;
    const auto id = *command.node;
    auto &node = state.board[node_index(id)];
    if (*column == JobColumn::battle) {
      if (start_battle(ibm, id, target) != CommandStatus::accepted)
        return CommandStatus::invalid_job;
    } else if (*column == JobColumn::recruit) {
      node.processes[seat_index(ibm)] += recruit_count;
      events.push_back({.kind = EventKind::processes_recruited,
                        .actor = ibm,
                        .card = {},
                        .battle_node = id,
                        .amount = recruit_count});
    } else {
      const auto free = std::ranges::find_if(
          usable_slots(node, id, state.map), [](const auto &slot) {
            return std::holds_alternative<std::monostate>(slot);
          });
      *free = Service{ibm, ServiceType::mainframe};
      --mainframes;
      events.push_back({.kind = EventKind::service_built,
                        .actor = ibm,
                        .card = {},
                        .battle_node = id,
                        .service = ServiceType::mainframe});
    }
  }

  job.ran = true;
  events.push_back({.kind = EventKind::job_ran,
                    .actor = ibm,
                    .card = {},
                    .amount = command.index + 1,
                    .job_column = *column});
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::cold_start(const ColdStart &command) {
  const auto ibm = state.standard->seat_for(Faction::ibm).value();
  const auto choices = cold_start_nodes();
  if (std::ranges::find(choices, command.node) == choices.end())
    return CommandStatus::cold_start_required;
  auto &node = state.board[node_index(command.node)];
  const auto free = std::ranges::find_if(
      usable_slots(node, command.node, state.map), [](const auto &slot) {
        return std::holds_alternative<std::monostate>(slot);
      });
  *free = Service{ibm, ServiceType::mainframe};
  --state.standard
        ->service_tracks[static_cast<std::size_t>(ServiceType::mainframe)];
  node.processes[seat_index(ibm)] += 3;
  state.ibm_queue->cold_started = true;
  events.push_back({.kind = EventKind::service_built,
                    .actor = ibm,
                    .card = {},
                    .battle_node = command.node,
                    .service = ServiceType::mainframe});
  events.push_back({.kind = EventKind::processes_recruited,
                    .actor = ibm,
                    .card = {},
                    .battle_node = command.node,
                    .amount = 3});
  return CommandStatus::accepted;
}

void MatchSession::Frame::abend() {
  const auto ibm = state.standard->seat_for(Faction::ibm).value();
  auto &queue = *state.ibm_queue;
  std::size_t penalty = 0;
  for (auto &column : queue.columns) {
    for (const auto &job : column) {
      if (job.suit == "Root")
        ++penalty;
      if (job.card)
        discard_card(*job.card);
    }
    column.clear();
  }
  const auto lost = std::min(state.scores[seat_index(ibm)], penalty);
  state.scores[seat_index(ibm)] -= lost;
  queue.operators[static_cast<std::size_t>(
      state.standard->ibm->system_operator)] = false;
  if (std::ranges::none_of(queue.operators,
                           [](bool available) { return available; }))
    queue.operators.fill(true);
  queue.choosing_operator = true;
  events.push_back({.kind = EventKind::system_abend,
                    .actor = ibm,
                    .card = {},
                    .amount = lost});
  refill_deck();
}

CommandStatus
MatchSession::Frame::choose_operator(const ChooseIbmOperator &command) {
  const auto ibm = state.standard->seat_for(Faction::ibm).value();
  auto &queue = *state.ibm_queue;
  const auto index = static_cast<std::size_t>(command.choice);
  if (index >= queue.operators.size() || !queue.operators[index])
    return CommandStatus::operator_required;
  state.standard->set_operator(command.choice);
  add_system_jobs();
  queue.choosing_operator = false;
  events.push_back({.kind = EventKind::operator_changed,
                    .actor = ibm,
                    .card = {},
                    .system_operator = command.choice});
  return end_phase(true);
}

}  // namespace sudo_game
