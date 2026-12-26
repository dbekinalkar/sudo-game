#include "match/match.hpp"
#include "match/random.hpp"

#include <algorithm>

namespace sudo_game {
namespace {

std::size_t index_of(ScaleColumn column) {
  return static_cast<std::size_t>(column);
}

void advance_workflow_column(ScaleView &scale) {
  auto next = scale.workflow_column ? index_of(*scale.workflow_column) + 1 : 0;
  while (next < scale.workflow.size() && scale.workflow[next].empty())
    ++next;
  scale.workflow_column = next < scale.workflow.size()
                              ? std::optional{static_cast<ScaleColumn>(next)}
                              : std::nullopt;
}

std::size_t workflow_size(const ScaleView &scale) {
  std::size_t count = 0;
  for (const auto &column : scale.workflow)
    count += column.size();
  return count;
}

}  // namespace

ScaleSampleType scale_center_type(std::size_t center, bool reverse) {
  return static_cast<ScaleSampleType>((center + reverse) %
                                      scale_sample_types.size());
}

void MatchSession::Frame::setup_scale(const ScaleSetup &setup) {
  auto &scale = *state.scale;
  const auto regions = state.map.region_count();
  constexpr std::array values{1U, 2U, 3U, 3U};
  for (std::size_t i = 0; i < scale.samples.size(); ++i)
    scale.samples[i] = {static_cast<ScaleSampleType>(i / values.size()),
                        values[i % values.size()],
                        {},
                        false};
  shuffle(scale.samples, random);
  std::vector<RegionId> remote;
  for (std::size_t i = 0; i < regions; ++i) {
    const auto region = static_cast<RegionId>(i);
    scale.samples[i].location = region;
    if (!state.map.adjacent(region, setup.home) &&
        !state.map.adjacent(region, setup.site))
      remote.push_back(region);
  }
  if (remote.empty())
    for (std::size_t i = 0; i < regions; ++i)
      remote.push_back(static_cast<RegionId>(i));
  shuffle(remote, random);
  for (std::size_t i = regions; i < scale.samples.size(); ++i)
    scale.samples[i].location = remote[(i - regions) % remote.size()];
  for (std::size_t i = 0; i < scale.workflow.size(); ++i)
    scale.workflow[i].push_back({static_cast<ScaleColumn>(i)});
}

ScaleView MatchSession::Frame::view_scale() const {
  auto view = *state.scale;
  for (auto &sample : view.samples)
    if (!sample.exposed)
      sample.value.reset();
  if (!state.scale_bounties.empty())
    view.bounty_responder = state.scale_bounties.front().second;
  return view;
}

bool MatchSession::Frame::scale_samples_at(NodeId node) const {
  return state.scale &&
         std::ranges::any_of(state.scale->samples, [&](const auto &sample) {
           return sample.location == CampusLocation{node};
         });
}

void MatchSession::Frame::reconcile_scale_centers() {
  for (auto &center : state.scale->centers) {
    if (center.node) {
      const auto *service = std::get_if<Service>(
          &state.board[node_index(*center.node)].slots[center.slot]);
      if (!service || service->type != ServiceType::labeling_center)
        center.node.reset();
    }
  }
}

void MatchSession::Frame::start_scale_init() {
  auto &scale = *state.scale;
  scale.init = ScaleInitStep::deploy;
  scale.workflow_column.reset();
  scale.scheduled = false;
  scale.sync_drew = false;
  state.scale_packed.fill(false);
  state.scale_deployed.fill(false);
  for (auto &column : scale.workflow)
    for (auto &task : column)
      task.used = false;
}

void MatchSession::Frame::start_scale_sync() {
  const auto index = seat_index(state.active);
  for (const auto &printed : state.map.nodes) {
    auto &processes = state.board[node_index(printed.id)].processes[index];
    if (processes < 4 || tamper_protected(state.active, printed.id))
      continue;
    --processes;
    events.push_back({.kind = EventKind::scale_crowded,
                      .actor = state.active,
                      .card = {},
                      .battle_node = printed.id});
  }
}

bool MatchSession::Frame::advance_scale_phase() {
  auto &scale = *state.scale;
  const auto &turn = *state.turn;
  if (turn.phase == Phase::init) {
    if (scale.init == ScaleInitStep::recruit)
      return false;
    scale.init = scale.init == ScaleInitStep::deploy ? ScaleInitStep::pack
                                                     : ScaleInitStep::recruit;
    return true;
  }
  if (turn.phase == Phase::run) {
    advance_workflow_column(scale);
    return scale.workflow_column.has_value();
  }
  if (scale.sync_drew)
    return false;
  const auto draws =
      1 + std::ranges::count_if(scale.centers, [](const auto &center) {
        return center.node.has_value();
      });
  for (std::ptrdiff_t i = 0; i < draws && !state.deck.empty(); ++i)
    draw(state.active);
  scale.sync_drew = true;
  return true;
}

CommandStatus
MatchSession::Frame::check_scale_phase(const Command &command) const {
  const auto &scale = *state.scale;
  const auto &turn = *state.turn;
  if (std::holds_alternative<ScaleAction>(command))
    return CommandStatus::accepted;
  if (turn.phase == Phase::run && !scale.workflow_column &&
      std::holds_alternative<CompileModule>(command))
    return CommandStatus::accepted;
  if (turn.phase == Phase::sync && scale.sync_drew &&
      std::holds_alternative<DiscardCard>(command) &&
      state.hands[seat_index(state.active)].size() > 5)
    return CommandStatus::accepted;
  return CommandStatus::wrong_phase;
}

void MatchSession::Frame::queue_scale_bounties(
    Seat remover, std::span<const std::size_t> samples) {
  for (const auto id : samples) {
    state.scale->samples[id].location.reset();
    state.scale_bounties.emplace_back(id, remover);
  }
  if (!samples.empty()) {
    SeatCounts points{};
    points[seat_index(remover)] = samples.size();
    score(points);
  }
}

void MatchSession::Frame::finish_scale_extraction() {
  if (!state.scale_extraction || battle_pending() ||
      !state.scale_bounties.empty())
    return;
  const auto extract = *state.scale_extraction;
  state.scale_extraction.reset();
  auto &scale = *state.scale;
  const auto actor = state.standard->seat_for(Faction::scale).value();
  if (!extract.sample || state.winner ||
      !state.board[node_index(extract.node)].processes[seat_index(actor)] ||
      !rules_at(actor, extract.node))
    return;
  auto &sample = scale.samples[*extract.sample];
  if (!sample.location || !std::holds_alternative<RegionId>(*sample.location))
    return;
  const auto region = std::get<RegionId>(*sample.location);
  sample.location = extract.node;
  sample.exposed = true;
  const auto controlled =
      std::ranges::count_if(state.map.nodes, [&](const auto &node) {
        return state.map.adjacent(node.id, region) && rules_at(actor, node.id);
      });
  auto &tasks = scale.workflow[index_of(ScaleColumn::extract)];
  if (static_cast<std::size_t>(controlled) < *sample.value) {
    if (const auto *card = std::get_if<CardId>(&tasks[extract.task].card)) {
      discard_card(*card);
      events.push_back({EventKind::discarded, actor, *card});
    }
    tasks.erase(tasks.begin() + extract.task);
    refill_deck();
  }
  events.push_back({.kind = EventKind::scale_extracted,
                    .actor = actor,
                    .card = {},
                    .battle_node = extract.node,
                    .amount = *extract.sample,
                    .location = region});
}

CommandStatus
MatchSession::Frame::run_scale_workflow(Seat actor,
                                        const ScaleAction &command) {
  auto &scale = *state.scale;
  if (!scale.workflow_column)
    return CommandStatus::wrong_phase;
  const auto column = *scale.workflow_column;
  auto &tasks = scale.workflow[index_of(column)];
  const auto *movement = std::get_if<ScaleWorkflowMove>(&command);
  const auto *extract = std::get_if<ScaleExtract>(&command);
  const auto *curate = std::get_if<ScaleCurate>(&command);
  if ((!movement && !extract && !curate) ||
      (movement && column == ScaleColumn::extract) ||
      (extract && column != ScaleColumn::extract) ||
      (curate && column != ScaleColumn::curate))
    return CommandStatus::invalid_scale_action;
  const auto task = movement  ? movement->task
                    : extract ? extract->task
                              : curate->task;
  const auto site = movement  ? movement->move.from
                    : extract ? extract->node
                              : curate->node;
  if (task >= tasks.size() || tasks[task].used ||
      node_index(site) >= state.board.size())
    return CommandStatus::invalid_scale_action;
  if (const auto *card = std::get_if<CardId>(&tasks[task].card)) {
    const auto suit = action_suit(actor, *card);
    if (suit != "Root" && !state.map.matches(site, suit))
      return CommandStatus::invalid_scale_action;
  }
  tasks[task].used = true;
  if (movement) {
    if (movement->samples.size() > movement->move.count)
      return CommandStatus::invalid_scale_action;
    const auto status = move(actor, movement->move);
    if (status != CommandStatus::accepted)
      return status;
    for (const auto id : movement->samples) {
      if (id >= scale.samples.size() ||
          scale.samples[id].location != CampusLocation{site})
        return CommandStatus::invalid_scale_action;
      scale.samples[id].location = movement->move.to;
    }
    if (!movement->samples.empty())
      events.push_back({.kind = EventKind::scale_carried,
                        .actor = actor,
                        .card = {},
                        .battle_node = movement->move.to,
                        .amount = movement->samples.size()});
    return CommandStatus::accepted;
  }
  if (extract) {
    if (extract->sample) {
      if (*extract->sample >= scale.samples.size() ||
          !scale.samples[*extract->sample].location)
        return CommandStatus::invalid_scale_action;
      const auto *region =
          std::get_if<RegionId>(&*scale.samples[*extract->sample].location);
      if (!region || !state.map.adjacent(site, *region) ||
          !can_place_at(actor, site))
        return CommandStatus::invalid_scale_action;
    }
    const bool must_battle =
        std::ranges::any_of(state.turn_order.participating(), [&](auto rival) {
          return can_start_battle(actor, site, rival);
        });
    if (!must_battle &&
        (!extract->sample || extract->defender || !rules_at(actor, site) ||
         !state.board[node_index(site)].processes[seat_index(actor)]))
      return CommandStatus::invalid_scale_action;
    if (must_battle) {
      const auto status = start_battle(actor, site, extract->defender);
      if (status != CommandStatus::accepted)
        return status;
    }
    state.scale_extraction = *extract;
    return CommandStatus::accepted;
  }

  if (curate->samples.empty() || tamper_protected(actor, site))
    return CommandStatus::invalid_scale_action;
  for (std::size_t i = 0; i < curate->samples.size(); ++i) {
    const auto id = curate->samples[i];
    if (id >= scale.samples.size())
      return CommandStatus::invalid_scale_action;
    auto &sample = scale.samples[id];
    if (sample.location != CampusLocation{site})
      return CommandStatus::invalid_scale_action;
    bool matches_center = false;
    for (std::size_t center = 0; center < scale.centers.size(); ++center) {
      const auto &label = scale.centers[center];
      matches_center |= label.node == site &&
                        sample.type == scale_center_type(center, label.reverse);
    }
    if (!matches_center)
      return CommandStatus::invalid_scale_action;
    sample.location.reset();
    sample.exposed = true;
    const auto filled = ++scale.training[static_cast<std::size_t>(sample.type)];
    const auto set = std::ranges::all_of(
        scale.training, [filled](auto count) { return count >= filled; });
    SeatCounts points{};
    points[seat_index(actor)] = *sample.value + (set ? 2 : 0);
    score(points);
    events.push_back({.kind = EventKind::scale_curated,
                      .actor = actor,
                      .card = {},
                      .battle_node = site,
                      .amount = points[seat_index(actor)]});
    const auto controlled =
        std::ranges::count_if(state.map.nodes, [&](const auto &node) {
          return state.map.matches(node.id, state.map.node(site).suit) &&
                 rules_at(actor, node.id);
        });
    if (static_cast<std::size_t>(controlled) < *sample.value) {
      if (i + 1 != curate->samples.size())
        return CommandStatus::invalid_scale_action;
      if (const auto *card = std::get_if<CardId>(&tasks[task].card)) {
        discard_card(*card);
        events.push_back({EventKind::discarded, actor, *card});
      }
      tasks.erase(tasks.begin() + task);
      refill_deck();
      break;
    }
    if (state.winner)
      break;
  }
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::scale_action(Seat actor,
                                                const ScaleAction &command) {
  auto &scale = *state.scale;
  const auto player = seat_index(actor);
  if (const auto *bounty = std::get_if<ScaleReturnSample>(&command)) {
    if (static_cast<std::size_t>(bounty->region) >= state.map.region_count())
      return CommandStatus::invalid_scale_action;
    const auto [sample, owner] = state.scale_bounties.front();
    scale.samples[sample].location = bounty->region;
    scale.samples[sample].exposed = true;
    state.scale_bounties.erase(state.scale_bounties.begin());
    events.push_back({.kind = EventKind::scale_bounty,
                      .actor = owner,
                      .card = {},
                      .amount = sample,
                      .location = bounty->region});
    if (state.immediate_effect && !state.restore)
      advance_immediate_effect();
    return CommandStatus::accepted;
  }
  const auto phase = state.turn->phase;
  if (phase == Phase::run)
    return run_scale_workflow(actor, command);
  if (phase == Phase::sync && !scale.sync_drew && !scale.scheduled) {
    auto &hand = state.hands[player];
    if (const auto *schedule = std::get_if<ScaleSchedule>(&command)) {
      if (schedule->cards.empty() ||
          workflow_size(scale) + schedule->cards.size() > 10)
        return CommandStatus::invalid_scale_action;
      for (const auto &[id, column] : schedule->cards) {
        const auto card = std::ranges::find(hand, id);
        if (index_of(column) >= scale.workflow.size() || card == hand.end())
          return CommandStatus::invalid_scale_action;
        scale.workflow[index_of(column)].push_back({id});
        hand.erase(card);
      }
    } else if (const auto *shift = std::get_if<ScaleShiftTask>(&command)) {
      if (shift->from == shift->to ||
          index_of(shift->from) >= scale.workflow.size() ||
          index_of(shift->to) >= scale.workflow.size())
        return CommandStatus::invalid_scale_action;
      auto &from = scale.workflow[index_of(shift->from)];
      if (shift->task >= from.size())
        return CommandStatus::invalid_scale_action;
      scale.workflow[index_of(shift->to)].push_back(from[shift->task]);
      from.erase(from.begin() + shift->task);
    } else {
      return CommandStatus::invalid_scale_action;
    }
    scale.scheduled = true;
    events.push_back(
        {.kind = EventKind::scale_scheduled, .actor = actor, .card = {}});
    return CommandStatus::accepted;
  }
  if (phase != Phase::init)
    return CommandStatus::wrong_phase;

  if (const auto *deploy = std::get_if<ScaleDeploy>(&command)) {
    const auto site = node_index(deploy->node);
    if (scale.init != ScaleInitStep::deploy ||
        !can_place_at(actor, deploy->node) || state.scale_deployed[site] ||
        deploy->center >= scale.centers.size() ||
        scale.centers[deploy->center].node)
      return CommandStatus::invalid_scale_action;
    auto &board = state.board[site];
    auto &processes = board.processes[player];
    if (!processes) {
      if (!state.map.edge(deploy->node) || !available_processes(actor) ||
          std::ranges::any_of(state.board,
                              [player](const auto &node) {
                                return node.processes[player] != 0;
                              }) ||
          std::ranges::any_of(scale.centers, [](const auto &center) {
            return center.node.has_value();
          }))
        return CommandStatus::invalid_scale_action;
      ++processes;
    } else {
      --processes;
    }
    auto slots = std::span(board.slots)
                     .first(state.map.node(deploy->node).expansion_slots);
    const auto found =
        std::ranges::find(slots, ExpansionSlot{std::monostate{}});
    if (found == slots.end())
      return CommandStatus::invalid_scale_action;
    *found = Service{actor, ServiceType::labeling_center};
    scale.centers[deploy->center] = ScaleCenter{
        deploy->node, static_cast<std::size_t>(found - slots.begin()),
        deploy->reverse};
    state.scale_deployed[site] = true;
    events.push_back({.kind = EventKind::scale_deployed,
                      .actor = actor,
                      .card = {},
                      .battle_node = deploy->node,
                      .amount = static_cast<std::size_t>(
                          scale_center_type(deploy->center, deploy->reverse))});
    return CommandStatus::accepted;
  }
  if (const auto *pack = std::get_if<ScalePack>(&command)) {
    if (scale.init != ScaleInitStep::pack ||
        pack->center >= scale.centers.size())
      return CommandStatus::invalid_scale_action;
    auto &center = scale.centers[pack->center];
    if (!center.node || state.scale_packed[node_index(*center.node)] ||
        !can_place_at(actor, *center.node) || !available_processes(actor))
      return CommandStatus::invalid_scale_action;
    const auto index = node_index(*center.node);
    ++state.board[index].processes[player];
    state.board[index].slots[center.slot] = std::monostate{};
    state.scale_packed[index] = true;
    events.push_back({.kind = EventKind::scale_packed,
                      .actor = actor,
                      .card = {},
                      .battle_node = *center.node});
    center.node.reset();
    return CommandStatus::accepted;
  }
  const auto *recruit = std::get_if<ScaleRecruit>(&command);
  if (!recruit || scale.init != ScaleInitStep::recruit ||
      !can_place_at(actor, recruit->node) || !available_processes(actor) ||
      std::ranges::none_of(scale.centers, [&](const auto &center) {
        return center.node == recruit->node;
      }))
    return CommandStatus::invalid_scale_action;
  auto &hand = state.hands[player];
  const auto payment = std::ranges::find(hand, recruit->card);
  if (payment == hand.end())
    return CommandStatus::card_not_in_hand;
  const auto suit = action_suit(actor, recruit->card);
  if (suit != "Root" && !state.map.matches(recruit->node, suit))
    return CommandStatus::invalid_scale_action;
  const auto count = std::min<std::size_t>(2, available_processes(actor));
  state.board[node_index(recruit->node)].processes[player] += count;
  discard_card(recruit->card);
  hand.erase(payment);
  refill_deck();
  events.push_back({.kind = EventKind::scale_recruited,
                    .actor = actor,
                    .card = recruit->card,
                    .battle_node = recruit->node,
                    .amount = count});
  return CommandStatus::accepted;
}

}  // namespace sudo_game
