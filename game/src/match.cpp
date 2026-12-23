#include "match.hpp"

#include <algorithm>
#include <utility>

namespace sudo_game {
namespace {

constexpr std::uint32_t card_only_record_version = 1;
constexpr std::uint32_t movement_record_version = 2;
constexpr std::uint32_t record_version = 3;
constexpr std::size_t starting_hand = 3;
constexpr std::size_t hand_limit = 5;
constexpr std::size_t starting_processes = 3;

std::size_t bounded_draw(std::mt19937 &random, std::size_t bound) {
  constexpr auto range = std::uint64_t{1} << 32;
  const auto limit = range - range % bound;
  auto value = random();
  while (value >= limit) {
    value = random();
  }
  return value % bound;
}

void shuffle(std::vector<CardId> &cards, std::mt19937 &random) {
  for (auto size = cards.size(); size > 1; --size) {
    std::swap(cards[size - 1], cards[bounded_draw(random, size)]);
  }
}

}  // namespace

void MatchSession::Frame::refill_deck() {
  if (!state.deck.empty() || state.discard.empty()) {
    return;
  }
  state.deck.swap(state.discard);
  shuffle(state.deck, random);
  events.push_back({EventKind::reshuffled, {}, {}});
}

void MatchSession::Frame::draw(Seat actor) {
  const auto card = state.deck.back();
  state.deck.pop_back();
  state.hands[seat_index(actor)].push_back(card);
  events.push_back({EventKind::drew, actor, card, actor});
  refill_deck();
}

CommandStatus MatchSession::Frame::move(Seat actor,
                                        const MoveProcesses &command) {
  if (!campus_link_is_open(command.from, command.to)) {
    return CommandStatus::move_requires_link;
  }
  const auto player = seat_index(actor);
  const auto rival = seat_index(opponent(actor));
  auto &origin = state.board[node_index(command.from)];
  auto &destination = state.board[node_index(command.to)];
  if (command.count == 0 || command.count > origin[player]) {
    return CommandStatus::invalid_process_count;
  }
  if (origin[player] <= origin[rival] &&
      destination[player] <= destination[rival]) {
    return CommandStatus::move_requires_rule;
  }
  origin[player] -= command.count;
  destination[player] += command.count;
  events.push_back({EventKind::moved, actor, {}, {}, command});
  return CommandStatus::accepted;
}

CommandStatus MatchSession::Frame::start_battle(Seat actor, NodeId node) {
  if (node_index(node) >= state.board.size() ||
      state.board[node_index(node)][0] == 0 ||
      state.board[node_index(node)][1] == 0) {
    return CommandStatus::battle_requires_two_sides;
  }
  state.battle =
      PendingBattle{{node, actor, BattleWindow::defender_interrupt}, {}};
  events.push_back({.kind = EventKind::battle_started,
                    .actor = actor,
                    .card = {},
                    .battle_node = node});
  return CommandStatus::accepted;
}

void MatchSession::Frame::roll_battle(const BattlePrompt &prompt) {
  const auto first = bounded_draw(random, 4);
  const auto second = bounded_draw(random, 4);
  const auto [defense_roll, attack_roll] = std::minmax(first, second);
  auto &counts = state.board[node_index(prompt.node)];
  auto &attacker = counts[seat_index(prompt.attacker)];
  auto &defender = counts[seat_index(opponent(prompt.attacker))];

  const auto attacker_losses = std::min({defense_roll, defender, attacker});
  const auto defender_losses = std::min({attack_roll, attacker, defender});
  attacker -= attacker_losses;
  defender -= defender_losses;
  events.push_back({.kind = EventKind::battle_result,
                    .actor = prompt.attacker,
                    .card = {},
                    .battle_result = BattleResult{
                        prompt.node, std::array{attack_roll, defense_roll},
                        attacker_losses, defender_losses}});
}

CommandStatus
MatchSession::Frame::respond_to_battle(Seat actor,
                                       const BattleResponse &response) {
  const auto pending = *state.battle;
  const auto &prompt = pending.prompt;
  if (response.interrupt) {
    auto &hand = state.hands[seat_index(actor)];
    const auto card = std::ranges::find(hand, *response.interrupt);
    if (card == hand.end()) {
      return CommandStatus::invalid_interrupt;
    }
    const auto face = base_card(*card).face;
    if (!face.interrupt ||
        (face.suit != "Root" && face.suit != campus_node(prompt.node).suit)) {
      return CommandStatus::invalid_interrupt;
    }
    events.push_back({.kind = EventKind::interrupt_played,
                      .actor = actor,
                      .card = *card,
                      .battle_node = prompt.node});
    hand.erase(card);
  }

  if (prompt.window == BattleWindow::defender_interrupt && response.interrupt) {
    state.battle = PendingBattle{
        {prompt.node, prompt.attacker, BattleWindow::attacker_counter},
        response.interrupt};
    return CommandStatus::accepted;
  }

  bool attacker_eliminated = false;
  if (pending.defender_interrupt) {
    if (!response.interrupt) {
      auto &attacker =
          state.board[node_index(prompt.node)][seat_index(prompt.attacker)];
      const auto losses = std::min(attacker, std::size_t{2});
      attacker -= losses;
      attacker_eliminated = attacker == 0;
      events.push_back(
          {.kind = EventKind::battle_result,
           .actor = prompt.attacker,
           .card = {},
           .battle_result = BattleResult{prompt.node, {}, losses, 0}});
    }
    state.discard.push_back(*pending.defender_interrupt);
    if (response.interrupt) {
      state.discard.push_back(*response.interrupt);
    }
    refill_deck();
  }
  if (!attacker_eliminated) {
    roll_battle(prompt);
  }
  state.battle.reset();
  return CommandStatus::accepted;
}

MatchSession::MatchSession(std::uint32_t seed) : seed_(seed) {
  Frame initial{{}, std::mt19937{seed}, {}, {}};
  initial.state.board[node_index(NodeId::a1)][seat_index(Seat::one)] =
      starting_processes;
  initial.state.board[node_index(NodeId::d3)][seat_index(Seat::two)] =
      starting_processes;
  initial.state.active =
      bounded_draw(initial.random, 2) == 0 ? Seat::one : Seat::two;
  for (const auto &card : two_player_base_deck()) {
    initial.state.deck.push_back(card.id);
  }
  shuffle(initial.state.deck, initial.random);
  for (const auto seat :
       {initial.state.active, opponent(initial.state.active)}) {
    for (std::size_t index = 0; index < starting_hand; ++index) {
      initial.draw(seat);
    }
  }
  initial.events.push_back({EventKind::turn_started, initial.state.active, {}});
  frames_.push_back(std::move(initial));
}

PlayerView MatchSession::view_for(Seat viewer) const {
  const auto &state = frames_[cursor_].state;
  PlayerView view{
      revision_,
      viewer,
      state.active,
      {state.hands[0].size(), state.hands[1].size()},
      state.deck.size(),
      state.discard.size(),
      {},
      {},
      state.board,
      state.battle ? std::optional{state.battle->prompt} : std::nullopt,
      !state.battle && viewer == state.active && !state.drew_this_turn &&
          !state.deck.empty(),
      cursor_ > 0,
      cursor_ + 1 < frames_.size(),
  };
  if (!state.discard.empty()) {
    view.top_discard = base_card(state.discard.back()).face;
  }
  for (const auto card : state.hands.at(seat_index(viewer))) {
    view.hand.push_back(base_card(card));
  }
  return view;
}

std::vector<LogEntry> MatchSession::log_for(Seat viewer) const {
  std::vector<LogEntry> log;
  for (std::size_t index = 0; index <= cursor_; ++index) {
    for (const auto &event : frames_[index].events) {
      LogEntry entry{event.kind, event.actor,       {},
                     event.move, event.battle_node, event.battle_result};
      if (event.card && (!event.card_viewer || event.card_viewer == viewer)) {
        entry.card = base_card(*event.card).face;
      }
      log.push_back(entry);
    }
  }
  return log;
}

CommandStatus MatchSession::submit(Seat actor, Revision expected,
                                   Command command) {
  if (expected != revision_) {
    return CommandStatus::stale_revision;
  }
  const auto &current = frames_[cursor_];
  const auto *response = std::get_if<BattleResponse>(&command);
  if (current.state.battle) {
    if (!response || actor != current.state.battle->prompt.responder()) {
      return CommandStatus::battle_response_required;
    }
  } else if (response) {
    return CommandStatus::no_battle_response;
  } else if (actor != current.state.active) {
    return CommandStatus::wrong_turn;
  }
  Frame next{current.state, current.random, PlayedCommand{actor, command}, {}};
  auto &state = next.state;
  auto &hand = state.hands[seat_index(actor)];
  if (response) {
    const auto status = next.respond_to_battle(actor, *response);
    if (status != CommandStatus::accepted) {
      return status;
    }
  } else if (const auto *battle = std::get_if<StartBattle>(&command)) {
    const auto status = next.start_battle(actor, battle->node);
    if (status != CommandStatus::accepted) {
      return status;
    }
  } else if (std::holds_alternative<DrawCard>(command)) {
    if (state.drew_this_turn) {
      return CommandStatus::already_drew;
    }
    if (state.deck.empty()) {
      return CommandStatus::empty_deck;
    }
    next.draw(actor);
    state.drew_this_turn = true;
  } else if (const auto *discard = std::get_if<DiscardCard>(&command)) {
    const auto card = std::ranges::find(hand, discard->card);
    if (card == hand.end()) {
      return CommandStatus::card_not_in_hand;
    }
    state.discard.push_back(*card);
    hand.erase(card);
    next.events.push_back({EventKind::discarded, actor, discard->card});
    next.refill_deck();
  } else if (const auto *move = std::get_if<MoveProcesses>(&command)) {
    const auto status = next.move(actor, *move);
    if (status != CommandStatus::accepted) {
      return status;
    }
  } else {
    if (hand.size() > hand_limit) {
      return CommandStatus::hand_limit;
    }
    state.active = opponent(actor);
    state.drew_this_turn = false;
    next.events.push_back({EventKind::turn_started, state.active, {}});
  }

  if (cursor_ + 1 == frames_.size()) {
    frames_.push_back(std::move(next));
  } else {
    frames_[cursor_ + 1] = std::move(next);
    frames_.erase(frames_.begin() + cursor_ + 2, frames_.end());
  }
  ++cursor_;
  ++revision_;
  return CommandStatus::accepted;
}

CommandStatus MatchSession::undo(Revision expected) {
  if (expected != revision_) {
    return CommandStatus::stale_revision;
  }
  if (cursor_ == 0) {
    return CommandStatus::no_undo;
  }
  --cursor_;
  ++revision_;
  return CommandStatus::accepted;
}

CommandStatus MatchSession::redo(Revision expected) {
  if (expected != revision_) {
    return CommandStatus::stale_revision;
  }
  if (cursor_ + 1 == frames_.size()) {
    return CommandStatus::no_redo;
  }
  ++cursor_;
  ++revision_;
  return CommandStatus::accepted;
}

MatchRecord MatchSession::record() const {
  MatchRecord result{record_version, seed_, {}, cursor_};
  for (std::size_t index = 1; index < frames_.size(); ++index) {
    result.commands.push_back(*frames_[index].play);
  }
  return result;
}

std::optional<MatchSession> MatchSession::replay(const MatchRecord &record) {
  const bool card_only = record.version == card_only_record_version;
  const bool pre_battle =
      card_only || record.version == movement_record_version;
  if ((!pre_battle && record.version != record_version) ||
      record.cursor > record.commands.size()) {
    return std::nullopt;
  }
  MatchSession session{record.seed};
  for (const auto &play : record.commands) {
    if ((card_only && std::holds_alternative<MoveProcesses>(play.command)) ||
        (pre_battle &&
         (std::holds_alternative<StartBattle>(play.command) ||
          std::holds_alternative<BattleResponse>(play.command))) ||
        session.submit(play.actor, session.revision(), play.command) !=
            CommandStatus::accepted) {
      return std::nullopt;
    }
  }
  session.cursor_ = record.cursor;
  return session;
}

}  // namespace sudo_game
