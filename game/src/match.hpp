#pragma once

#include "campus.hpp"
#include "cards.hpp"
#include "standard_setup.hpp"

#include <array>
#include <optional>
#include <random>
#include <variant>
#include <vector>

namespace sudo_game {

using Revision = std::uint64_t;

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
struct March {
  MoveProcesses first;
  std::optional<MoveProcesses> second;
};
struct RunAsAdministrator {
  CardId card;
};
struct EndTurn {};
struct StartBattle {
  NodeId node;
};
struct BattleResponse {
  std::optional<CardId> interrupt;
};
struct CompileModule {
  CardId card;
  std::vector<NodeId> nodes;
};

using Command = std::variant<DrawCard, DiscardCard, MoveProcesses, EndTurn,
                             StartBattle, BattleResponse, CompileModule,
                             SetupCommand, March, RunAsAdministrator>;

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
  battle_requires_two_sides,
  battle_response_required,
  no_battle_response,
  invalid_interrupt,
  invalid_module,
  setup_required,
  invalid_setup,
  wrong_phase,
  action_limit,
  root_card_required,
  invalid_compilation_pieces,
  module_unavailable,
  match_finished,
  hand_limit,
  no_undo,
  no_redo,
};

enum class BattleWindow { defender_interrupt, attacker_counter };

struct BattlePrompt {
  NodeId node;
  Seat attacker;
  BattleWindow window;

  Seat responder() const {
    return window == BattleWindow::defender_interrupt ? opponent(attacker)
                                                      : attacker;
  }
  bool operator==(const BattlePrompt &) const = default;
};

struct BattleResult {
  NodeId node;
  std::optional<std::array<std::size_t, 2>> rolls;
  std::size_t attacker_losses;
  std::size_t defender_losses;
  std::size_t attacker_services_lost = 0;
  std::size_t defender_services_lost = 0;
  bool operator==(const BattleResult &) const = default;
};

struct CompilationResult {
  Module module;
  std::size_t points;
  bool operator==(const CompilationResult &) const = default;
};

enum class Phase { init, run, sync };

struct StandardTurn {
  Phase phase = Phase::init;
  std::size_t actions_spent = 0;
  std::size_t action_limit = 3;
  bool operator==(const StandardTurn &) const = default;
};

enum class EventKind {
  drew,
  discarded,
  reshuffled,
  moved,
  turn_started,
  battle_started,
  interrupt_played,
  battle_result,
  module_compiled,
  faction_set_up,
  phase_started,
};

struct LogEntry {
  EventKind kind;
  std::optional<Seat> actor;
  std::optional<CardFace> card;
  std::optional<MoveProcesses> move;
  std::optional<NodeId> battle_node;
  std::optional<BattleResult> battle_result;
  std::optional<CompilationResult> compilation;
  std::optional<SetupCommand> setup;
  std::optional<Phase> phase;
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
  std::optional<BattlePrompt> battle;
  std::array<std::size_t, 2> scores;
  std::optional<Seat> winner;
  ModuleCounts module_market;
  std::array<ModuleCounts, 2> compiled_modules;
  std::optional<StandardSetup> standard;
  std::optional<StandardTurn> turn;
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
  MatchMode mode = MatchMode::prototype;
};

class MatchSession {
public:
  explicit MatchSession(std::uint32_t seed,
                        MatchMode mode = MatchMode::prototype);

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
  struct PendingBattle {
    BattlePrompt prompt;
    std::optional<CardId> defender_interrupt;
  };

  struct GameState {
    Seat active = Seat::one;
    std::array<std::vector<CardId>, 2> hands;
    std::vector<CardId> deck;
    std::vector<CardId> discard;
    CampusBoard board{};
    std::array<std::size_t, 2> scores{};
    std::optional<Seat> winner;
    ModuleCounts module_market{};
    std::array<ModuleCounts, 2> compiled_modules{};
    std::optional<StandardSetup> standard;
    std::optional<StandardTurn> turn;
    std::optional<PendingBattle> battle;
    bool drew_this_turn = false;
  };

  struct Event {
    EventKind kind;
    std::optional<Seat> actor;
    std::optional<CardId> card;
    std::optional<Seat> card_viewer = std::nullopt;
    std::optional<MoveProcesses> move = std::nullopt;
    std::optional<NodeId> battle_node = std::nullopt;
    std::optional<BattleResult> battle_result = std::nullopt;
    std::optional<CompilationResult> compilation = std::nullopt;
    std::optional<SetupCommand> setup = std::nullopt;
    std::optional<Phase> phase = std::nullopt;
  };

  struct Frame {
    GameState state;
    std::mt19937 random;
    std::optional<PlayedCommand> play;
    std::vector<Event> events;

    void draw(Seat actor);
    void refill_deck();
    CommandStatus move(Seat actor, const MoveProcesses &command);
    CommandStatus start_battle(Seat actor, NodeId node);
    CommandStatus respond_to_battle(Seat actor, const BattleResponse &response);
    void roll_battle(const BattlePrompt &prompt);
    CommandStatus compile(Seat actor, const CompileModule &command);
    void score(std::array<std::size_t, 2> points);
    void refresh_services(Seat actor);
    void start_turn();
    CommandStatus end_phase();
    CommandStatus check_phase(const Command &command) const;
  };

  MatchSession(std::uint32_t seed, std::uint32_t version, MatchMode mode);
  std::uint32_t version_;
  std::uint32_t seed_;
  MatchMode mode_;
  Revision revision_ = 0;
  std::size_t cursor_ = 0;
  std::vector<Frame> frames_;
};

}  // namespace sudo_game
