#include "match.hpp"

#include <algorithm>
#include <tuple>
#include <utility>

namespace sudo_game {
namespace {

struct DamageLosses {
  std::size_t processes;
  std::size_t services = 0;
  std::size_t tokens = 0;
  bool distribution = false;
  bool adoption = false;
  std::size_t infected_hosts = 0;
  bool aws_service = false;
  bool exchange = false;
  bool payload = false;
  bool overload = false;
  bool station = false;
  bool endpoint = false;
  bool persistence = false;
  std::vector<std::size_t> scale_samples;
};

DamageLosses remove_pieces(NodeState &node, NodeId id, Seat victim,
                           StandardSetup &standard, std::size_t hits,
                           const std::vector<Casualty> &choices,
                           AwsView *aws = nullptr) {
  auto &processes = node.processes[seat_index(victim)];
  DamageLosses losses{std::min(hits, processes)};
  processes -= losses.processes;
  for (const auto piece : choices) {
    if (piece >= Casualty::first_sample && piece <= Casualty::last_sample) {
      losses.scale_samples.push_back(
          static_cast<std::size_t>(piece) -
          static_cast<std::size_t>(Casualty::first_sample));
      ++losses.tokens;
      continue;
    }
    switch (piece) {
    case Casualty::license:
      --standard.licenses[node_index(id)];
      ++standard.license_supply;
      ++losses.tokens;
      break;
    case Casualty::headquarters:
      standard.headquarters_destroyed = true;
      ++losses.tokens;
      break;
    case Casualty::adoption:
      losses.adoption = true;
      ++losses.tokens;
      break;
    case Casualty::persistence:
      losses.persistence = true;
      ++losses.tokens;
      break;
    case Casualty::endpoint:
      losses.endpoint = true;
      ++losses.tokens;
      break;
    case Casualty::station:
      losses.station = true;
      ++losses.tokens;
      break;
    case Casualty::overload:
      losses.overload = true;
      ++losses.tokens;
      break;
    case Casualty::payload:
      losses.payload = true;
      ++losses.tokens;
      break;
    case Casualty::exchange:
      losses.exchange = true;
      ++losses.tokens;
      break;
    case Casualty::gateway:
      aws->gateways[node_index(id)] = false;
      ++losses.tokens;
      break;
    default: {
      auto &slot = node.slots[static_cast<std::size_t>(piece)];
      const auto type = std::get<Service>(slot).type;
      if (type == ServiceType::distribution)
        losses.distribution = true;
      else if (type == ServiceType::infected_host)
        ++losses.infected_hosts;
      else if (type == ServiceType::data_center ||
               type == ServiceType::billing_center)
        losses.aws_service = true;
      else if (static_cast<std::size_t>(type) < standard.service_tracks.size())
        ++standard.service_tracks[static_cast<std::size_t>(type)];
      slot = std::monostate{};
      ++losses.services;
      break;
    }
    }
  }
  return losses;
}

}  // namespace

std::vector<Casualty>
MatchSession::Frame::casualty_targets(NodeId node, Seat victim,
                                      bool include_adoption) const {
  const auto index = node_index(node);
  std::vector<Casualty> options;
  const auto &slots = state.board[index].slots;
  for (std::size_t slot = 0; slot < slots.size(); ++slot) {
    const auto *service = std::get_if<Service>(&slots[slot]);
    if (service && service->owner == victim)
      options.push_back(static_cast<Casualty>(slot));
  }
  const auto &standard = *state.standard;
  const auto piece = [&]() -> std::optional<Casualty> {
    switch (standard.faction_for(victim).value()) {
    case Faction::microsoft:
      options.insert(options.end(), standard.licenses[index],
                     Casualty::license);
      if (standard.microsoft && standard.microsoft->headquarters == node &&
          !standard.headquarters_destroyed)
        return Casualty::headquarters;
      break;
    case Faction::gnu:
      if (include_adoption && state.gnu_copyleft && state.gnu->adopted[index])
        return Casualty::adoption;
      break;
    case Faction::aws:
      if (state.aws->gateways[index])
        return Casualty::gateway;
      break;
    case Faction::att:
      if (state.att->exchanges[index])
        return Casualty::exchange;
      break;
    case Faction::botnet:
      if (state.botnet->payloads[index])
        return Casualty::payload;
      break;
    case Faction::swarm:
      if (state.swarm->overloads[index])
        return Casualty::overload;
      break;
    case Faction::scale:
      for (std::size_t id = 0; id < state.scale->samples.size(); ++id)
        if (state.scale->samples[id].location == CampusLocation{node})
          options.push_back(static_cast<Casualty>(
              static_cast<std::size_t>(Casualty::first_sample) + id));
      break;
    case Faction::bears:
      if (state.bears->persistence[index])
        return Casualty::persistence;
      break;
    case Faction::crowdstrike:
      if (state.crowdstrike->endpoints[index] != EndpointMode::none)
        return Casualty::endpoint;
      break;
    case Faction::spacex:
      if (state.map.stations[index] != GroundStation::none)
        return Casualty::station;
      break;
    default:
      break;
    }
    return std::nullopt;
  }();
  if (piece)
    options.push_back(*piece);
  return options;
}

CommandStatus MatchSession::Frame::terminate_worm(const WormTerminate &command,
                                                  std::optional<Seat> chosen) {
  const auto worm = state.active;
  const auto *id =
      std::get_if<NodeId>(&*state.worms[seat_index(worm)]->view.pawn);
  const auto victim = id ? nearby_opponent(worm, *id, chosen) : std::nullopt;
  if (!victim || tamper_protected(worm, *id) ||
      !exhaust_worm(worm, Module::debugger))
    return CommandStatus::invalid_worm_action;
  const auto index = node_index(*id);
  auto &node = state.board[index];
  auto choices = casualty_targets(*id, *victim);
  if (node.processes[seat_index(*victim)]) {
    if (command.target)
      return CommandStatus::invalid_worm_action;
    choices.clear();
  } else {
    if (!command.target ||
        std::ranges::find(choices, *command.target) == choices.end())
      return CommandStatus::invalid_worm_action;
    choices = {*command.target};
  }
  const auto loss = remove_pieces(node, *id, *victim, *state.standard, 1,
                                  choices, state.aws ? &*state.aws : nullptr);
  if (loss.distribution)
    lose_distribution(*id);
  if (loss.infected_hosts)
    lose_virus_host();
  if (loss.aws_service)
    begin_aws_outage();
  if (loss.exchange)
    lose_att_exchange(*id);
  if (loss.payload)
    remove_botnet_payload(*id);
  if (loss.overload)
    state.swarm->overloads[node_index(*id)] = false;
  if (loss.station)
    remove_ground_station(*id, worm, false);
  if (loss.endpoint)
    remove_endpoint(*id, true);
  if (loss.persistence)
    remove_persistence(*id, worm);
  if (!loss.scale_samples.empty())
    queue_scale_bounties(worm, loss.scale_samples);
  if (loss.adoption) {
    state.gnu->adopted[index] = false;
    state.gnu->activated[index] = false;
    queue_copyleft(worm, *id);
  }
  worm_notoriety(worm, *victim, loss.processes, loss.services + loss.tokens,
                 false);
  events.push_back({.kind = EventKind::worm_terminated,
                    .actor = *victim,
                    .card = {},
                    .battle_node = *id,
                    .amount = 1});
  SeatCounts points{};
  points[seat_index(worm)] = loss.services + loss.tokens;
  score(points);
  if (state.faction_for(*victim) == Faction::microsoft)
    queue_restore(*id, loss.processes);
  else
    collect_crash_dump(*victim, loss.processes);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::virus_replace(const VirusReplace &command) {
  auto &virus = *state.virus;
  const auto index = node_index(command.node);
  const auto cost = virus.exposed ? 2U : 3U;
  const auto virus_seat = state.standard->seat_for(Faction::virus).value();
  if (index >= state.board.size() || !can_place_at(virus_seat, command.node) ||
      state.map.node(command.node).suit != virus_suit_name(virus.target) ||
      virus.samples < cost ||
      command.slot >= state.map.node(command.node).expansion_slots)
    return CommandStatus::invalid_virus_action;
  auto &node = state.board[index];
  auto &slot = node.slots[command.slot];
  const auto *service = std::get_if<Service>(&slot);
  if (!service || service->owner == virus_seat)
    return CommandStatus::invalid_virus_action;
  const auto loss =
      remove_pieces(node, command.node, service->owner, *state.standard, 0,
                    {static_cast<Casualty>(command.slot)});
  if (loss.distribution)
    lose_distribution(command.node);
  if (loss.aws_service)
    begin_aws_outage();
  if (!place_virus_host(command.node))
    return CommandStatus::invalid_virus_action;
  virus.samples -= cost;
  SeatCounts points{};
  points[seat_index(virus_seat)] = 1;
  score(points);
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::clean_install(const CleanInstall &command) {
  const auto gnu = state.standard->seat_for(Faction::gnu).value();
  const auto index = node_index(command.node);
  if (index >= state.board.size() || !state.gnu->adopted[index] ||
      !can_place_at(gnu, command.node))
    return CommandStatus::invalid_distribution;
  const auto suit = state.map.node(command.node).suit;
  for (const auto &printed : state.map.nodes) {
    if (printed.suit == suit &&
        std::ranges::any_of(state.board[node_index(printed.id)].slots,
                            [](const ExpansionSlot &slot) {
                              const auto *service = std::get_if<Service>(&slot);
                              return service &&
                                     service->type == ServiceType::distribution;
                            }))
      return CommandStatus::invalid_distribution;
  }
  auto &node = state.board[index];
  const auto slots =
      std::span(node.slots).first(state.map.node(command.node).expansion_slots);
  const auto available =
      std::ranges::find_if(slots, [gnu](const ExpansionSlot &slot) {
        const auto *service = std::get_if<Service>(&slot);
        return std::holds_alternative<std::monostate>(slot) ||
               (service && service->owner != gnu);
      });
  if (available == slots.end())
    return CommandStatus::invalid_distribution;
  if (command.sources.size() != 2 ||
      !spend_sources(command.node, command.sources))
    return CommandStatus::invalid_source;

  SeatCounts points{};
  std::size_t restoring = 0;
  for (const auto seat : state.turn_order.participating()) {
    if (seat == gnu)
      continue;
    const auto options = casualty_targets(command.node, seat, false);
    const auto losses = remove_pieces(node, command.node, seat, *state.standard,
                                      node.processes[seat_index(seat)], options,
                                      state.aws ? &*state.aws : nullptr);
    if (losses.infected_hosts)
      lose_virus_host();
    if (losses.aws_service)
      begin_aws_outage();
    if (losses.exchange)
      lose_att_exchange(command.node);
    if (losses.payload)
      remove_botnet_payload(command.node);
    if (losses.overload)
      state.swarm->overloads[index] = false;
    if (losses.station)
      remove_ground_station(command.node, gnu, false);
    if (losses.endpoint)
      remove_endpoint(command.node, true);
    if (losses.persistence)
      remove_persistence(command.node, gnu);
    if (!losses.scale_samples.empty())
      queue_scale_bounties(gnu, losses.scale_samples);
    const auto total = losses.processes + losses.services + losses.tokens;
    if (total)
      events.push_back({.kind = EventKind::pieces_removed,
                        .actor = seat,
                        .card = {},
                        .battle_node = command.node,
                        .amount = total});
    points[seat_index(gnu)] += losses.services + losses.tokens;
    if (state.faction_for(seat) == Faction::microsoft)
      restoring = losses.processes;
    else
      collect_crash_dump(seat, losses.processes);
  }
  for (const auto seat : state.turn_order.participating()) {
    if (!worm_at(seat, command.node))
      continue;
    const auto undamaged = undamaged_worm_modules(seat);
    if (undamaged.size() > 3)
      state.worms[seat_index(seat)]->view.damage_required = 3;
    else
      damage_worm_modules(seat, undamaged);
  }
  *available = Service{gnu, ServiceType::distribution};
  events.push_back({.kind = EventKind::service_built,
                    .actor = gnu,
                    .card = {},
                    .battle_node = command.node,
                    .service = ServiceType::distribution});
  std::size_t adopted = 0;
  for (const auto &printed : state.map.nodes) {
    if (printed.suit == suit && state.gnu->adopted[node_index(printed.id)])
      ++adopted;
  }
  const auto recruited = std::min(adopted, gnu_reserve());
  if (recruited) {
    node.processes[seat_index(gnu)] += recruited;
    events.push_back({.kind = EventKind::processes_recruited,
                      .actor = gnu,
                      .card = {},
                      .battle_node = command.node,
                      .amount = recruited});
  }
  add_maintainer();
  score(points);
  if (restoring)
    queue_restore(command.node, restoring);
  return CommandStatus::accepted;
}

void MatchSession::Frame::resolve_node_failure(Seat actor, CardId card,
                                               std::string_view suit) {
  std::vector<NodeId> sites;
  for (const auto &node : state.map.nodes)
    if (state.map.matches(node.id, suit))
      sites.push_back(node.id);
  remove_enemy_node_pieces(actor, sites, card);
}

void MatchSession::Frame::remove_enemy_node_pieces(
    Seat actor, std::span<const NodeId> nodes,
    std::optional<CardId> failed_card, bool tokens_and_services_only) {
  state.immediate_effect = PendingImmediateEffect{failed_card, {}};
  SeatCounts points{};
  bool aws_service = false;
  std::vector<NodeId> botnet_losses;
  for (const auto id : nodes) {
    if (tamper_protected(actor, id))
      continue;
    const auto &printed = state.map.node(id);
    const auto index = node_index(printed.id);
    auto &node = state.board[index];
    for (const auto victim : state.turn_order.participating()) {
      if (victim == actor)
        continue;
      const auto options = casualty_targets(printed.id, victim);
      const auto losses =
          remove_pieces(node, printed.id, victim, *state.standard,
                        (tokens_and_services_only ||
                         (att_buyer_has_lease(actor) &&
                          state.faction_for(victim) == Faction::att))
                            ? 0
                            : node.processes[seat_index(victim)],
                        options, state.aws ? &*state.aws : nullptr);
      aws_service |= losses.aws_service;
      if (losses.payload)
        botnet_losses.push_back(id);
      if (losses.overload)
        state.swarm->overloads[index] = false;
      if (losses.station)
        remove_ground_station(printed.id, actor, false);
      if (losses.endpoint)
        remove_endpoint(printed.id, true);
      if (losses.persistence)
        remove_persistence(printed.id, actor);
      if (!losses.scale_samples.empty())
        queue_scale_bounties(actor, losses.scale_samples);
      if (losses.exchange)
        lose_att_exchange(printed.id);
      if (losses.distribution)
        lose_distribution(printed.id);
      for (std::size_t loss = 0; loss < losses.infected_hosts; ++loss)
        lose_virus_host();
      if (losses.adoption) {
        state.gnu->adopted[index] = false;
        state.gnu->activated[index] = false;
        queue_copyleft(actor, printed.id);
      }
      if (!tokens_and_services_only && worm_at(victim, printed.id)) {
        const auto undamaged = undamaged_worm_modules(victim);
        if (undamaged.size() <= 3)
          damage_worm_modules(victim, undamaged);
        else
          state.worms[seat_index(victim)]->view.damage_required = 3;
      }
      points[seat_index(actor)] += losses.services + losses.tokens;
      if (state.worms[seat_index(actor)])
        worm_notoriety(actor, victim, losses.processes,
                       losses.services + losses.tokens, false);
      const auto total = losses.processes + losses.services + losses.tokens;
      if (total != 0)
        events.push_back({.kind = EventKind::pieces_removed,
                          .actor = victim,
                          .card = failed_card,
                          .battle_node = printed.id,
                          .amount = total});
      if (state.faction_for(victim) == Faction::microsoft &&
          losses.processes != 0)
        state.immediate_effect->restores.push_back(
            {printed.id, losses.processes});
    }
  }
  for (const auto node : botnet_losses)
    remove_botnet_payload(node);
  if (aws_service)
    begin_aws_outage();
  score(points);
  advance_immediate_effect();
}

void MatchSession::Frame::advance_immediate_effect() {
  auto &pending = *state.immediate_effect;
  if (!state.winner &&
      (state.copyleft || repo_trim_count() || !state.scale_bounties.empty() ||
       !state.bears_dispersals.empty() ||
       (state.aws && !state.aws->outage.empty()) || worm_damage_seat()))
    return;
  if (!state.winner && !state.standard->headquarters_destroyed &&
      !pending.restores.empty()) {
    if (pending.restores.size() == 1)
      choose_restore_node({pending.restores.front().from});
    return;
  }
  if (pending.card)
    discard_card(*pending.card);
  state.immediate_effect.reset();
  refill_deck();
}

CommandStatus
MatchSession::Frame::choose_restore_node(const ChooseRestoreNode &choice) {
  auto &restores = state.immediate_effect->restores;
  const auto found =
      std::ranges::find(restores, choice.from, &RestorePrompt::from);
  if (found == restores.end())
    return CommandStatus::restore_order_required;
  queue_restore(found->from, found->count);
  restores.erase(found);
  return CommandStatus::accepted;
}

void MatchSession::Frame::begin_damage(
    const BattlePrompt &battle, std::optional<std::array<std::size_t, 2>> rolls,
    SeatCounts hits, std::optional<InterruptContinuation> continuation) {
  auto combat = battle;
  if (state.swarm && !combat.swarm_hardening_used &&
      state.swarm->objective == SwarmObjective::hardening) {
    for (const auto seat : {combat.attacker, combat.defender}) {
      if (!swarm_at(seat, combat.node) || hits[seat_index(seat)] == 0)
        continue;
      --hits[seat_index(seat)];
      combat.swarm_hardening_used = true;
      if (continuation)
        continuation->battle.swarm_hardening_used = true;
    }
  }
  if (!combat.scale_redundancy_used && scale_samples_at(combat.node)) {
    const auto &processes = state.board[node_index(combat.node)].processes;
    for (const auto seat : {combat.attacker, combat.defender}) {
      const auto index = seat_index(seat);
      if (state.faction_for(seat) != Faction::scale || !processes[index] ||
          !hits[index])
        continue;
      --hits[index];
      combat.scale_redundancy_used = true;
      if (continuation)
        continuation->battle.scale_redundancy_used = true;
    }
  }
  if (combat.bears_skirmish_protected && !combat.bears_skirmish_used &&
      hits[seat_index(combat.attacker)]) {
    --hits[seat_index(combat.attacker)];
    combat.bears_skirmish_used = true;
    if (continuation)
      continuation->battle.bears_skirmish_used = true;
  }
  state.damage = PendingDamage{combat,
                               BattleResult{battle.node, rolls, 0, 0},
                               hits,
                               {},
                               continuation,
                               {},
                               {}};
  advance_damage();
}

void MatchSession::Frame::advance_damage() {
  auto &damage = *state.damage;
  const auto id = damage.battle.node;
  auto &node = state.board[node_index(id)];
  const auto crowd = crowd_intervention(damage.battle);
  const auto orbital = orbital_defense(damage.battle);
  const auto allied = crowd_worm_support(damage.battle);
  const auto defender = damage.battle.defender;
  const auto attacker = damage.battle.attacker;
  const auto crowd_count =
      crowd && crowd != orbital ? node.processes[seat_index(*crowd)] : 0;
  const auto orbital_count = orbital ? node.processes[seat_index(*orbital)] : 0;
  const auto front =
      damage.battle.evict_to
          ? node.processes[seat_index(defender)] + bears_cells_at(defender, id)
          : battle_processes(defender, attacker, id);
  const auto defender_hits = damage.hits[seat_index(defender)];
  const auto unassigned = defender_hits - std::min(defender_hits, front);
  const auto support_hits = std::min(unassigned, crowd_count + orbital_count);
  if (!damage.support_losses) {
    const auto least_crowd =
        support_hits - std::min(orbital_count, support_hits);
    const auto most_crowd = std::min(crowd_count, support_hits);
    if (least_crowd != most_crowd) {
      damage.defense_support = {defender, id, support_hits, crowd_count,
                                orbital_count};
      return;
    }
    damage.support_losses =
        ChooseDefenseSupport{least_crowd, support_hits - least_crowd};
  }
  const auto attacking_support =
      allied ? std::min(damage.hits[seat_index(attacker)],
                        node.processes[seat_index(*allied)])
             : 0;
  auto victim = state.active;
  for (std::size_t player = 0; player < state.turn_order.count;
       ++player, victim = state.turn_order.next(victim)) {
    if (victim != damage.battle.attacker && victim != damage.battle.defender)
      continue;
    const auto seat = seat_index(victim);
    if (damage.chosen[seat])
      continue;
    if (damage.battle.evict_to && victim == defender) {
      damage.chosen[seat] = std::vector<Casualty>{};
      continue;
    }
    if (worm_at(victim, id)) {
      if (!damage.worm_modules[seat]) {
        auto options = undamaged_worm_modules(victim);
        const auto required = std::min(
            damage.hits[seat] - (victim == attacker ? attacking_support : 0),
            options.size());
        if (required != 0 && required < options.size()) {
          damage.prompt.reset();
          state.worms[seat_index(victim)]->view.damage_required = required;
          return;
        }
        options.resize(required);
        damage.worm_modules[seat] = std::move(options);
      }
      damage.chosen[seat] = std::vector<Casualty>{};
      continue;
    }
    auto options = casualty_targets(id, victim);
    const auto rival = victim == damage.battle.attacker
                           ? damage.battle.defender
                           : damage.battle.attacker;
    const auto hits =
        damage.hits[seat] - (victim == defender ? support_hits : 0);
    if (state.faction_for(victim) == Faction::bears &&
        !damage.cell_losses[seat]) {
      const auto cells = bears_cells_at(victim, id);
      const auto operators = battle_processes(victim, rival, id) - cells;
      const auto required = std::min(cells, hits - std::min(hits, operators));
      std::vector<std::size_t> removed;
      std::vector<Casualty> choices;
      for (std::size_t index = 0; required && index < state.bears->cells.size();
           ++index) {
        if (state.bears->cells[index].site == CampusLocation{id}) {
          removed.push_back(index);
          choices.push_back(static_cast<Casualty>(
              static_cast<std::size_t>(Casualty::first_cell) + index));
        }
      }
      if (required && required < choices.size()) {
        damage.prompt =
            CasualtyPrompt{id, victim, required, std::move(choices)};
        return;
      }
      damage.cell_losses[seat] = std::move(removed);
    }
    const auto after_processes =
        hits - std::min(hits, battle_processes(victim, rival, id));
    const auto required = std::min(after_processes, options.size());
    if (required != 0 && required != options.size() &&
        !std::ranges::all_of(options, [&](Casualty piece) {
          return piece == options.front();
        })) {
      damage.prompt = CasualtyPrompt{id, victim, required, std::move(options)};
      return;
    }
    options.resize(required);
    damage.chosen[seat] = std::move(options);
  }

  auto resolved = std::move(damage);
  state.damage.reset();

  const auto attacker_index = seat_index(attacker);
  const auto defender_index = seat_index(defender);
  const bool station_defended =
      state.faction_for(defender) == Faction::spacex &&
      state.map.stations[node_index(id)] == GroundStation::starlink;
  const auto &support = *resolved.support_losses;
  const auto evict = [&](Seat seat, std::size_t count) {
    if (!count)
      return;
    if (move(seat, {id, *resolved.battle.evict_to, count},
             MovementRule::ignore_control) == CommandStatus::accepted)
      events.push_back({.kind = EventKind::crowd_evicted,
                        .actor = attacker,
                        .card = {},
                        .battle_node = id,
                        .amount = count,
                        .affected_seat = seat});
  };
  const auto settle_support = [&](std::optional<Seat> owner,
                                  std::size_t count) {
    if (!owner || !count)
      return;
    if (resolved.battle.evict_to) {
      evict(*owner, count);
    } else {
      node.processes[seat_index(*owner)] -= count;
      events.push_back({.kind = EventKind::crowd_support_losses,
                        .actor = *owner,
                        .card = {},
                        .battle_node = id,
                        .amount = count});
      collect_crash_dump(*owner, count);
    }
  };
  settle_support(crowd, support.crowdstrike);
  settle_support(orbital, support.orbital);
  if (allied && attacking_support) {
    node.processes[seat_index(*allied)] -= attacking_support;
    events.push_back({.kind = EventKind::crowd_support_losses,
                      .actor = *allied,
                      .card = {},
                      .battle_node = id,
                      .amount = attacking_support});
  }
  if (resolved.battle.evict_to) {
    const auto operators =
        std::min(node.processes[defender_index], defender_hits);
    const auto cells =
        std::min(defender_hits - operators, bears_cells_at(defender, id));
    evict(defender, operators);
    if (cells && !botnet_lockout(defender, id)) {
      auto remaining = cells;
      for (auto &cell : state.bears->cells) {
        if (!remaining)
          break;
        if (cell.site == CampusLocation{id}) {
          cell.site = *resolved.battle.evict_to;
          --remaining;
        }
      }
    }
  }
  const auto attack_lease_losses =
      leased_losses(attacker, defender, id, resolved.hits[attacker_index]);
  const auto defend_lease_losses =
      resolved.battle.evict_to
          ? 0
          : leased_losses(defender, attacker, id, defender_hits - support_hits);
  if (attack_lease_losses || defend_lease_losses) {
    const auto carrier = state.standard->seat_for(Faction::att).value();
    node.processes[seat_index(carrier)] -=
        attack_lease_losses + defend_lease_losses;
  }
  const auto remove_orchestrator = [&](Seat seat, std::size_t own_hits) {
    if (swarm_at(seat, id) && own_hits > node.processes[seat_index(seat)]) {
      state.swarm->orchestrator.reset();
      return std::size_t{1};
    }
    return std::size_t{0};
  };
  const auto attack_orchestrator = remove_orchestrator(
      attacker,
      resolved.hits[attacker_index] - attack_lease_losses - attacking_support);
  const auto defend_orchestrator = remove_orchestrator(
      defender, resolved.battle.evict_to
                    ? 0
                    : defender_hits - defend_lease_losses - support_hits);
  const bool active_bears_attacked =
      state.bears && state.bears->active &&
      state.faction_for(attacker) == Faction::bears &&
      state.bears->cells[*state.bears->active].site == CampusLocation{id};
  bool lost_active_cell = false;
  const auto remove_cells = [&](Seat seat) {
    const auto &cells = resolved.cell_losses[seat_index(seat)];
    if (!cells)
      return std::size_t{0};
    for (const auto index : *cells) {
      auto &cell = state.bears->cells[index];
      const auto active = state.bears->active == index;
      lost_active_cell |= active;
      if (active && seat == attacker &&
          resolved.battle.bears_operation == BearsOperation::escape &&
          !botnet_lockout(seat, id)) {
        const auto regions = bears_regions(id, false);
        if (!regions.empty()) {
          cell.site = resolved.battle.bears_escape.value_or(regions.front());
          continue;
        }
      }
      cell.site.reset();
    }
    return cells->size();
  };
  const auto removed_attack_cells = remove_cells(attacker);
  const auto removed_defend_cells = remove_cells(defender);
  const auto attacker_losses = remove_pieces(
      node, id, attacker, *state.standard,
      resolved.hits[attacker_index] - attack_lease_losses - attacking_support -
          removed_attack_cells,
      *resolved.chosen[attacker_index], state.aws ? &*state.aws : nullptr);
  const auto defender_losses = remove_pieces(
      node, id, defender, *state.standard,
      resolved.battle.evict_to ? 0
                               : defender_hits - defend_lease_losses -
                                     support_hits - removed_defend_cells,
      *resolved.chosen[defender_index], state.aws ? &*state.aws : nullptr);
  for (const auto seat : {attacker, defender})
    if (const auto &modules = resolved.worm_modules[seat_index(seat)])
      damage_worm_modules(seat, *modules);
  if (attacker_losses.aws_service || defender_losses.aws_service)
    begin_aws_outage();
  if (attacker_losses.exchange || defender_losses.exchange)
    lose_att_exchange(id);
  if (attacker_losses.payload || defender_losses.payload)
    remove_botnet_payload(id);
  if (attacker_losses.endpoint || defender_losses.endpoint)
    remove_endpoint(id, true);
  if (attacker_losses.persistence || defender_losses.persistence)
    remove_persistence(id, attacker_losses.persistence ? defender : attacker);
  if (attacker_losses.station)
    remove_ground_station(id, defender, true);
  if (defender_losses.station)
    remove_ground_station(id, attacker, true);
  if (station_defended && !resolved.continuation)
    disrupt_starlinks(attacker);
  if (attacker_losses.overload || defender_losses.overload)
    state.swarm->overloads[node_index(id)] = false;
  if (!attacker_losses.scale_samples.empty())
    queue_scale_bounties(defender, attacker_losses.scale_samples);
  if (!defender_losses.scale_samples.empty())
    queue_scale_bounties(attacker, defender_losses.scale_samples);
  if (state.swarm_loot_battle && !resolved.continuation &&
      state.swarm_loot_battle->attacker == attacker &&
      state.swarm_loot_battle->defender == defender &&
      state.swarm_loot_battle->node == id)
    state.swarm_loot_resolved = true;
  const auto hosts_lost =
      attacker_losses.infected_hosts + defender_losses.infected_hosts;
  for (std::size_t loss = 0; loss < hosts_lost; ++loss)
    lose_virus_host();
  if (attacker_losses.distribution || defender_losses.distribution)
    lose_distribution(id);
  if (attacker_losses.adoption || defender_losses.adoption) {
    state.gnu->adopted[node_index(id)] = false;
    state.gnu->activated[node_index(id)] = false;
    queue_copyleft(attacker_losses.adoption ? defender : attacker, id);
  }
  auto result = resolved.result;
  result.attacker_losses = attacker_losses.processes + attack_lease_losses +
                           attack_orchestrator + attacking_support +
                           removed_attack_cells;
  result.defender_losses = defender_losses.processes + defend_lease_losses +
                           defend_orchestrator + removed_defend_cells +
                           (resolved.battle.evict_to ? 0 : support_hits);
  result.attacker_services_lost = attacker_losses.services;
  result.defender_services_lost = defender_losses.services;
  result.attacker_tokens_lost = attacker_losses.tokens;
  result.defender_tokens_lost = defender_losses.tokens;
  events.push_back({.kind = EventKind::battle_result,
                    .actor = attacker,
                    .card = {},
                    .battle_result = result});

  SeatCounts points{};
  points[attacker_index] = defender_losses.services + defender_losses.tokens;
  points[defender_index] = attacker_losses.services + attacker_losses.tokens;
  const auto attacker_faction = state.faction_for(attacker);
  const auto defender_faction = state.faction_for(defender);
  if (worm_at(attacker, id))
    points[attacker_index] +=
        worm_notoriety(attacker, defender, defender_losses.processes,
                       defender_losses.services + defender_losses.tokens, true);
  if (worm_at(defender, id))
    points[defender_index] +=
        worm_notoriety(defender, attacker, attacker_losses.processes,
                       attacker_losses.services + attacker_losses.tokens, true);

  if (const auto instigator = resolved.battle.instigator) {
    const auto index = seat_index(*instigator);
    for (const auto [victim, processes, pieces] :
         {std::tuple{attacker, attacker_losses.processes,
                     attacker_losses.services + attacker_losses.tokens},
          std::tuple{defender, defender_losses.processes,
                     defender_losses.services + defender_losses.tokens}}) {
      if (victim == *instigator)
        continue;
      points[seat_index(victim == attacker ? defender : attacker)] -= pieces;
      points[index] += pieces;
      if (attacker != *instigator && defender != *instigator)
        points[index] +=
            worm_notoriety(*instigator, victim, processes, pieces, true);
    }
  }
  const auto ibm = state.standard->seat_for(Faction::ibm);
  if (state.ibm_queue && ibm && points[seat_index(*ibm)] > 0 &&
      !resolved.battle.ibm_salvage_scored &&
      state.standard->ibm->system_operator == IbmOperator::salvage) {
    ++points[seat_index(*ibm)];
    if (resolved.continuation)
      resolved.continuation->battle.ibm_salvage_scored = true;
  }
  score(points);

  std::size_t captured = 0;
  if (active_bears_attacked && !resolved.continuation && !state.winner) {
    const auto limit =
        resolved.battle.bears_operation == BearsOperation::assault
            ? defender_losses.processes
            : std::size_t{1};
    captured = std::min(
        {defender_losses.processes, limit, bears_regions(id, true).size()});
  }
  if (!resolved.continuation && state.faction_for(attacker) == Faction::bears)
    finish_bears_combat(resolved.battle, captured, lost_active_cell);
  SeatCounts losses{};
  losses[attacker_index] = attacker_losses.processes;
  losses[defender_index] = defender_losses.processes - captured;
  const auto virus_samples =
      defender_faction == Faction::virus ? losses[defender_index] : 0;
  const auto hub = state.map.landmark(LandmarkKind::storage_hub);
  if (!state.winner && hub && *hub != id && state.map.matches(id, "Storage")) {
    auto eligible = losses;
    for (const auto seat : {attacker, defender})
      if (!can_place_at(seat, *hub))
        eligible[seat_index(seat)] = 0;
    const bool attacker_eligible = eligible[attacker_index] != 0;
    const bool defender_eligible = eligible[defender_index] != 0;
    if (attacker_eligible || defender_eligible) {
      const auto responder =
          attacker_eligible && defender_eligible
              ? std::nullopt
              : std::optional{attacker_eligible ? attacker : defender};
      state.storage_hub = PendingStorageHub{{id, *hub, responder, eligible},
                                            losses,
                                            virus_samples,
                                            resolved.continuation};
      return;
    }
  }
  finish_battle_losses(id, losses, virus_samples, resolved.continuation);
}

void MatchSession::Frame::finish_battle_losses(
    NodeId node, SeatCounts losses, std::size_t virus_samples,
    std::optional<InterruptContinuation> continuation) {
  if (virus_samples) {
    const auto virus = state.standard->seat_for(Faction::virus).value();
    losses[seat_index(virus)] -= virus_samples;
    state.virus->samples += virus_samples;
    events.push_back({.kind = EventKind::virus_sampled,
                      .actor = virus,
                      .card = {},
                      .amount = virus_samples});
  }
  const auto microsoft = state.standard->seat_for(Faction::microsoft);
  for (const auto seat : state.turn_order.participating()) {
    if (seat != microsoft)
      collect_crash_dump(seat, losses[seat_index(seat)]);
  }
  const auto restoring = microsoft ? losses[seat_index(*microsoft)] : 0;
  if (!queue_restore(node, restoring, continuation) && continuation)
    finish_interrupt(*continuation);
}

CommandStatus
MatchSession::Frame::order_storage_hub(const OrderStorageHub &command) {
  const auto index = seat_index(command.first);
  if (index >= state.turn_order.count ||
      state.storage_hub->prompt.counts[index] == 0)
    return CommandStatus::storage_hub_required;
  state.storage_hub->prompt.responder = command.first;
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::choose_storage_hub(Seat actor,
                                        const ChooseStorageHub &command) {
  auto &pending = *state.storage_hub;
  const auto index = seat_index(actor);
  auto &count = pending.prompt.counts[index];
  if (command.place) {
    state.board[node_index(pending.prompt.hub)].processes[index] += count;
    events.push_back({.kind = EventKind::landmark_used,
                      .actor = actor,
                      .card = {},
                      .battle_node = pending.prompt.hub,
                      .amount = count,
                      .landmark = LandmarkKind::storage_hub});
    pending.losses[index] = 0;
    if (state.faction_for(actor) == Faction::virus)
      pending.virus_samples = 0;
  }
  count = 0;
  for (const auto seat : state.turn_order.participating()) {
    if (pending.prompt.counts[seat_index(seat)] != 0) {
      pending.prompt.responder = seat;
      return CommandStatus::accepted;
    }
  }
  const auto resolved = pending;
  state.storage_hub.reset();
  finish_battle_losses(resolved.prompt.from, resolved.losses,
                       resolved.virus_samples, resolved.continuation);
  return CommandStatus::accepted;
}

CommandStatus
MatchSession::Frame::choose_casualties(const ChooseCasualties &command) {
  const auto &prompt = *state.damage->prompt;
  if (command.pieces.size() != prompt.count)
    return CommandStatus::choose_casualties;
  auto options = prompt.options;
  for (const auto piece : command.pieces) {
    const auto position = std::ranges::find(options, piece);
    if (position == options.end())
      return CommandStatus::choose_casualties;
    options.erase(position);
  }
  if (!command.pieces.empty() &&
      command.pieces.front() >= Casualty::first_cell &&
      command.pieces.front() <= Casualty::last_cell) {
    std::vector<std::size_t> cells;
    for (const auto piece : command.pieces)
      cells.push_back(static_cast<std::size_t>(piece) -
                      static_cast<std::size_t>(Casualty::first_cell));
    state.damage->cell_losses[seat_index(prompt.victim)] = std::move(cells);
    state.damage->prompt.reset();
  } else {
    state.damage->chosen[seat_index(prompt.victim)] = command.pieces;
  }
  advance_damage();
  return CommandStatus::accepted;
}

}  // namespace sudo_game
