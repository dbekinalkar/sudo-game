#pragma once

#include "campus.hpp"
#include "cards.hpp"

#include <array>
#include <optional>
#include <random>
#include <variant>
#include <vector>

namespace sudo_game {

enum class Seat { one, two };
using Revision = std::uint64_t;

constexpr std::size_t seat_index(Seat seat) {
  return static_cast<std::size_t>(seat);
}

struct DrawCard {};
struct DiscardCard {
  CardId card;
};
struct MoveProcesses {
  NodeId from;
  NodeId to;
  std::size_t count;
  bool operator==(const MoveProcesses &) const = default;
};
struct EndTurn {};

using Command = std::variant<DrawCard, DiscardCard, MoveProcesses, EndTurn>;

struct PlayedCommand {
  Seat actor;
  Command command;
};

enum class CommandStatus {
  accepted,
  stale_revision,
  wrong_turn,
  already_drew,
  empty_deck,
  card_not_in_hand,
  move_requires_link,
  invalid_process_count,
  move_requires_rule,
  hand_limit,
  no_undo,
  no_redo,
};

enum class EventKind { drew, discarded, reshuffled, moved, turn_started };

struct LogEntry {
  EventKind kind;
  std::optional<Seat> actor;
  std::optional<CardFace> card;
  std::optional<MoveProcesses> move;
  bool operator==(const LogEntry &) const = default;
};

struct PlayerView {
  Revision revision;
  Seat viewer;
  Seat active;
  std::array<std::size_t, 2> hand_sizes;
  std::size_t deck_size;
  std::size_t discard_size;
  std::optional<CardFace> top_discard;
  std::vector<Card> hand;
  CampusBoard board;
  bool can_draw;
  bool can_undo;
  bool can_redo;
  bool operator==(const PlayerView &) const = default;
};

// Authority-only data. The format version also pins the rules and random
// stream.
struct MatchRecord {
  std::uint32_t version;
  std::uint32_t seed;
  std::vector<PlayedCommand> commands;
  std::size_t cursor;
};

class MatchSession {
public:
  explicit MatchSession(std::uint32_t seed);

  Revision revision() const {
    return revision_;
  }
  PlayerView view_for(Seat viewer) const;
  std::vector<LogEntry> log_for(Seat viewer) const;

  CommandStatus submit(Seat actor, Revision expected, Command command);
  CommandStatus undo(Revision expected);
  CommandStatus redo(Revision expected);
  MatchRecord record() const;
  static std::optional<MatchSession> replay(const MatchRecord &record);

private:
  struct GameState {
    Seat active = Seat::one;
    std::array<std::vector<CardId>, 2> hands;
    std::vector<CardId> deck;
    std::vector<CardId> discard;
    CampusBoard board{};
    bool drew_this_turn = false;
  };

  struct Event {
    EventKind kind;
    std::optional<Seat> actor;
    std::optional<CardId> card;
    std::optional<Seat> card_viewer = std::nullopt;
    std::optional<MoveProcesses> move = std::nullopt;
  };

  struct Frame {
    GameState state;
    std::mt19937 random;
    std::optional<PlayedCommand> play;
    std::vector<Event> events;

    void draw(Seat actor);
    void refill_deck();
    CommandStatus move(Seat actor, const MoveProcesses &command);
  };

  std::uint32_t seed_;
  Revision revision_ = 0;
  std::size_t cursor_ = 0;
  std::vector<Frame> frames_;
};

}  // namespace sudo_game
