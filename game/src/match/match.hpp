#pragma once

#include "decks/cards.hpp"
#include "factions/advanced_setup.hpp"
#include "maps/campus.hpp"

#include <array>
#include <bitset>
#include <limits>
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
  bool shuttle = false;
  bool operator==(const MoveProcesses &) const = default;
};
struct March {
  MoveProcesses first;
  std::optional<MoveProcesses> second;
};
struct OpenLink {
  NodeId from;
  NodeId to;
  CardId card;
};
struct KeepStartingHand {
  std::array<CardId, 3> cards;
};
struct PlaceLandmark {
  NodeId node;
};
struct UseLandmark {
  LandmarkKind kind;
  std::vector<CardId> cards;
  std::optional<NodeId> target;
};
struct ChooseStorageHub {
  bool place;
};
struct OrderStorageHub {
  Seat first;
};
struct RunAsAdministrator {
  CardId card;
};
struct BuildService {
  ServiceType service;
  NodeId node;
  std::vector<NodeId> payments;
};
struct IssueLicense {
  CardId card;
  NodeId node;
};
struct PlaceInitLicenses {
  std::vector<NodeId> nodes;
};
struct RollOut {
  std::vector<NodeId> nodes;
};
struct RestoreResponse {
  std::optional<CardId> card;
};
struct ChooseRestoreNode {
  NodeId from;
};
struct CommitCode {
  CardId card;
};
struct Distribute {
  NodeId node;
  std::vector<CardId> sources;
};
struct CleanInstall {
  NodeId node;
  std::vector<CardId> sources;
};
struct TrainMaintainer {
  CardId card;
};
enum class GnuSyncKind { recruit, organize };
struct GnuSyncAction {
  NodeId node;
  GnuSyncKind kind;
};
struct CopyleftResponse {
  std::optional<CardId> card;
};
struct TrimRepo {
  std::vector<CardId> cards;
};
enum class GnuResponse { restore, copyleft, repo };
struct OrderGnuResponses {
  GnuResponse first;
};
struct WormRefresh {
  std::vector<std::size_t> modules;
};
struct WormMove {
  CampusLocation to;
  bool hop = false;
};
struct WormScan {};
struct ChooseWormDamage {
  std::vector<std::size_t> modules;
};
struct WormAid {
  std::size_t payment;
  CardId card;
  std::optional<Module> take;
};
struct WormRepair {
  std::size_t module;
};
struct WormSteal {};
struct WormSalvage {
  CardId card;
};
struct WormHideout {
  std::vector<std::size_t> modules;
};
enum class Casualty {
  slot_one,
  slot_two,
  slot_three,
  license,
  headquarters,
  adoption,
  gateway,
  exchange,
  payload,
  overload,
  first_sample,
  last_sample = first_sample + scale_sample_count - 1,
  station,
  endpoint,
  persistence,
  first_cell,
  last_cell = first_cell + 2
};
struct WormTerminate {
  std::optional<Casualty> target;
};
struct WormTrim {
  std::vector<std::size_t> modules;
};
struct WormInstigate {
  Seat attacker;
  Seat defender;
};
struct WormBrick {};
struct WormImprovise {
  std::size_t subroutine;
  bool draw;
  std::size_t module;
  std::size_t cost_slot;
};
struct WormJump {
  NodeId to;
};
struct WormCon {
  std::size_t subroutine;
  bool draw;
  std::array<std::size_t, 2> modules;
};
struct WormDuel {
  Seat victim;
  std::size_t module;
};
struct WormCoerce {
  CardId card;
  Module type;
};
struct WormBattleResponse {
  bool accept;
};
struct ChooseHostModule {
  Module type;
};
inline constexpr auto coerced_worm_payment =
    std::numeric_limits<std::uint16_t>::max();
using WormAction =
    std::variant<WormAid, WormRepair, WormSteal, WormSalvage, WormHideout,
                 WormTerminate, WormTrim, WormInstigate, WormBrick,
                 WormImprovise, WormJump, WormCon, WormDuel, WormCoerce,
                 WormBattleResponse, ChooseHostModule>;
enum class VirusRunKind { infect, replicate, score, store };
struct VirusRun {
  VirusRunKind kind;
  CardId card;
  std::optional<NodeId> node;
};
struct VirusRaid {
  NodeId source;
  std::optional<MoveProcesses> move;
  bool battle;
};
struct VirusConvert {
  NodeId node;
};
struct VirusReplace {
  NodeId node;
  std::size_t slot;
};
using VirusAction =
    std::variant<VirusRun, VirusRaid, VirusConvert, VirusReplace>;
struct RunSubroutine {
  std::size_t index;
  bool draw;
};
struct ChooseCasualties {
  std::vector<Casualty> pieces;
};
struct SubmitIbmJob {
  CardId card;
  JobColumn column;
};
struct RunIbmJob {
  std::size_t index;
  std::optional<NodeId> node;
  std::optional<MoveProcesses> move;
};
struct ColdStart {
  NodeId node;
};
struct ChooseIbmOperator {
  IbmOperator choice;
};
struct UseEffect {
  CardId card;
  std::optional<NodeId> node;
  std::optional<MoveProcesses> move = std::nullopt;
};
struct ChooseEffectCards {
  CardId effect;
  std::vector<CardId> cards;
};
struct ExchangeGift {
  CardId card;
};
struct SelectInitEffect {
  CardId card;
};
struct OrchestrateBattle {
  CardId payment;
  NodeId node;
  Seat attacker;
};
struct HijackProcess {
  CardId effect;
  CardId payment;
  NodeId node;
};
struct OrderBattleEffects {
  Seat first;
};
struct ChooseBattleEffects {
  std::vector<CardId> cards;
};
struct ChooseAggressiveExecution {
  std::optional<CardId> payment;
  ChooseBattleEffects effects;
};
struct SelectBeforeRoll {
  CardId card;
};
struct ResolveWatchdog {
  std::optional<CardId> payment;
};
struct ResolveDeployment {
  std::optional<MoveProcesses> move;
};
struct EndTurn {};
struct StartBattle {
  NodeId node;
};
struct StartTargetedBattle {
  NodeId node;
  Seat defender;
};
struct BattleResponse {
  std::optional<CardId> interrupt;
};
struct PlayExceptionHandler {
  std::optional<CardId> payment;
};
struct CompileModule {
  CardId card;
  std::vector<NodeId> nodes;
};
struct CompiledCardTrade {
  CardId gift;
  CardId take;
};
using CompileChoice =
    std::variant<NodeId, CompiledCardTrade, OrbitalForcedBattle, MoveProcesses>;
struct OrbitalSyncCompile {
  CardId card;
  std::vector<NodeId> nodes;
  std::optional<CompileChoice> choice;
};
struct CompileWithChoice {
  CompileModule compile;
  CompileChoice choice;
};
using CardAction = std::variant<MoveProcesses, StartBattle>;
struct UseWorker {
  CardId worker;
  CardId payment;
  CardAction action;
};
struct UseDynamicLinking {
  CardId effect;
  Module module;
  CardAction action;
};
struct BatchMove {
  std::variant<MoveProcesses, WormMove> move;
};
struct ResolveRetryAttack {
  bool retry = false;
};
struct ResolveMovementEffect {
  std::optional<CardId> card;
  std::optional<std::variant<MoveProcesses, WormMove>> move;
};
struct TakeMonopoly {
  CardId card;
  CardId payment;
};
struct ActivateMonopoly {
  CardId card;
  std::optional<Seat> partner;
};
struct ClaimMonopoly {
  CardId card;
  bool activate = false;
};
struct DraftFaction {
  Faction faction;
};
using TargetableAction =
    std::variant<WormAction, VirusAction, RunIbmJob, UseEffect, HijackProcess,
                 UseWorker, UseDynamicLinking, OrchestrateBattle, UseLandmark,
                 ResolveRetryAttack, ResolveMovementEffect, BatchMove>;
struct TargetedAction {
  Seat target;
  TargetableAction action;
};

using AwsServiceStep =
    std::variant<std::monostate, AwsBuild, MoveProcesses, AwsCloudMove,
                 StartBattle, StartTargetedBattle, std::vector<CardId>>;

struct UseAwsService {
  AwsService service;
  std::optional<AwsService> copy;
  AwsServiceStep step;
  bool follow_up = false;
};

using AttCommittedAction =
    std::variant<MoveProcesses, StartBattle, StartTargetedBattle, DrawCard>;

struct CommitAttCredit {
  Seat payment;
  AttCommittedAction action;
};

struct AttCompile {
  CardId card;
  std::vector<std::pair<Seat, std::size_t>> payments;
  std::optional<CompileChoice> choice;
  bool sell = false;
};

using AttAction = std::variant<CommitAttCredit, AttRecruit, OpenAttExchange,
                               AttCompile, SetAttPrices>;

struct SwarmCompile {
  CompileModule compile;
  std::optional<CompileChoice> choice;
  bool keep;
};

struct ScaleWorkflowMove {
  std::size_t task;
  MoveProcesses move;
  std::vector<std::size_t> samples;
};

using ScaleAction =
    std::variant<ScaleDeploy, ScalePack, ScaleRecruit, ScaleExtract,
                 ScaleCurate, ScaleSchedule, ScaleShiftTask, ScaleWorkflowMove,
                 ScaleReturnSample>;

struct CrowdMove {
  CardId card;
  MoveProcesses move;
};

using CrowdAction =
    std::variant<CrowdRecruit, CrowdInstall, CrowdBattle, CrowdMove,
                 CrowdReview, CrowdSecure, CrowdReleaseReserves>;

struct BearsCompile {
  CompileModule compile;
  std::optional<CompileChoice> choice;
};

using BearsAction =
    std::variant<ReadyBearsCell, BearsMove, BearsBattle, BearsAcquireModule,
                 StartBearsOperation, FinishBearsOperation, BearsRecruit,
                 BearsCompile, ChooseAssetRelease, ReleaseBearsAssets,
                 ResolveBearsDisperse, ChooseBearsCapture,
                 ChooseBearsBattleAbility>;

enum class BearsCompileMode { acquire, bootstrap };

using Command = std::variant<
    DrawCard, DiscardCard, MoveProcesses, EndTurn, StartBattle, BattleResponse,
    CompileModule, SetupCommand, March, RunAsAdministrator, BuildService,
    IssueLicense, RollOut, RestoreResponse, PlaceInitLicenses, ChooseCasualties,
    SubmitIbmJob, RunIbmJob, ColdStart, ChooseIbmOperator, UseEffect,
    OrderBattleEffects, ChooseBattleEffects, ChooseRestoreNode, CommitCode,
    Distribute, CleanInstall, TrainMaintainer, GnuSyncAction, CopyleftResponse,
    TrimRepo, OrderGnuResponses, WormRefresh, WormMove, WormScan, RunSubroutine,
    ChooseWormDamage, WormAction, VirusAction, OpenLink, KeepStartingHand,
    PlaceLandmark, UseLandmark, ChooseStorageHub, OrderStorageHub,
    ChooseEffectCards, ExchangeGift, SelectInitEffect, CompileWithChoice,
    HijackProcess, UseWorker, ChooseAggressiveExecution, SelectBeforeRoll,
    ResolveWatchdog, ResolveDeployment, PlayExceptionHandler, UseDynamicLinking,
    OrchestrateBattle, BatchMove, ResolveRetryAttack, ResolveMovementEffect,
    StartTargetedBattle, TakeMonopoly, ActivateMonopoly, ClaimMonopoly,
    DraftFaction, TargetedAction, AwsAction, ChooseAwsOutage, UseAwsService,
    BuyAttService, AttAction, BotnetAction, ProbeBotnet, SwarmAction,
    SwarmCompile, ScaleAction, SpaceXAction, OpenStarLink,
    DrawFromConstellation, SpectrumAllocation, OrbitalSyncCompile, CrowdAction,
    CrowdException, CrowdRespondException, ChooseDefenseSupport, BearsAction>;

enum class ActionSuit { compute, storage, network, root, orbital };
constexpr std::array<std::string_view, 5> action_suits{
    "Compute", "Storage", "Network", "Root", "Orbital"};

struct AbstractionUse {
  CardId effect;
  CardId card;
  ActionSuit suit;
};
struct SudoUse {
  CardId effect;
  CardId payment;
  NodeId node;
};
struct ActionModifiers {
  std::optional<AbstractionUse> abstraction;
  std::optional<SudoUse> sudo;
};

struct PlayedCommand {
  Seat actor;
  Command command;
  ActionModifiers modifiers{};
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
  invalid_build,
  invalid_license,
  choose_init_licenses,
  invalid_roll_out,
  restore_response_required,
  invalid_restore,
  restore_order_required,
  invalid_source,
  invalid_adoption,
  invalid_distribution,
  copyleft_required,
  invalid_copyleft,
  trim_repo_required,
  gnu_order_required,
  worm_refresh_required,
  invalid_worm_action,
  worm_damage_required,
  worm_trim_required,
  invalid_virus_action,
  invalid_open_link,
  starting_hand_required,
  invalid_starting_hand,
  landmark_setup_required,
  invalid_landmark,
  storage_hub_required,
  choose_casualties,
  invalid_job,
  submit_job_required,
  run_job_required,
  operator_required,
  cold_start_required,
  invalid_effect,
  exchange_gift_required,
  init_order_required,
  compile_required,
  before_roll_required,
  orchestration_required,
  batch_move_required,
  retry_attack_required,
  movement_effect_required,
  battle_effects_required,
  invalid_compilation_pieces,
  module_unavailable,
  match_finished,
  hand_limit,
  no_undo,
  no_redo,
  invalid_monopoly,
  draft_pick_required,
  invalid_target,
  invalid_aws_action,
  invalid_att_action,
  att_purchase_pending,
  invalid_botnet_action,
  locked_out,
  invalid_swarm_action,
  invalid_scale_action,
  invalid_spacex_action,
  invalid_crowd_action,
  invalid_bears_action,
  bears_choice_required,
  crowd_response_required,
  defense_support_required,
  spacex_choice_required,
  scale_bounty_required,
  swarm_choice_required,
  aws_outage_required,
};

enum class BattleWindow { defender_interrupt, attacker_counter };

enum class WormBattleAbility { protector, swift_strike };
struct WormBattlePrompt {
  WormBattleAbility ability;
  Seat responder;
  Seat worm;
  std::optional<std::array<std::size_t, 2>> rolls;
  bool operator==(const WormBattlePrompt &) const = default;
};
struct HostModulePrompt {
  NodeId node;
  Seat responder;
  std::vector<Module> options;
  bool operator==(const HostModulePrompt &) const = default;
};
struct BattlePrompt {
  NodeId node;
  Seat attacker;
  BattleWindow window;
  bool ibm_salvage_scored = false;
  bool exception_handler_available = false;
  Seat defender = opponent(attacker);
  bool swarm_fault_offered = false;
  bool swarm_hardening_used = false;
  bool scale_redundancy_used = false;
  std::optional<NodeId> evict_to;
  std::optional<BearsOperation> bears_operation;
  std::optional<RegionId> bears_escape;
  std::optional<bool> bears_battle_ability;
  bool bears_skirmish_used = false;
  bool bears_skirmish_protected = false;
  std::optional<Seat> instigator;
  std::optional<Seat> protector;
  bool protector_offered = false;
  SeatArray<bool> swift_offered{};
  SeatArray<bool> swift_hits{};

  Seat responder() const {
    return window == BattleWindow::defender_interrupt ? defender : attacker;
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
  std::size_t attacker_tokens_lost = 0;
  std::size_t defender_tokens_lost = 0;
  bool operator==(const BattleResult &) const = default;
};
struct CasualtyPrompt {
  NodeId node;
  Seat victim;
  std::size_t count;
  std::vector<Casualty> options;
  bool operator==(const CasualtyPrompt &) const = default;
};
struct BattleEffectsPrompt {
  NodeId node;
  std::array<std::size_t, 2> rolls;
  std::optional<Seat> responder;
  SeatArray<std::vector<CardId>> available;
  std::optional<Seat> aggressive;
  bool operator==(const BattleEffectsPrompt &) const = default;
};
struct BeforeRollEffect {
  CardId card;
  Seat owner;
  bool operator==(const BeforeRollEffect &) const = default;
};
struct BeforeRollPrompt {
  NodeId node;
  std::vector<BeforeRollEffect> pending;
  std::optional<BeforeRollEffect> selected;
  bool operator==(const BeforeRollPrompt &) const = default;
};
struct RetryAttackPrompt {
  Seat attacker;
  NodeId node;
  CardId card;
  bool operator==(const RetryAttackPrompt &) const = default;
};
struct MovementEffectPrompt {
  Seat actor;
  CampusLocation destination;
  std::vector<CardId> cards;
  bool operator==(const MovementEffectPrompt &) const = default;
};

struct RestorePrompt {
  NodeId from;
  std::size_t count;
  bool operator==(const RestorePrompt &) const = default;
};

struct StorageHubPrompt {
  NodeId from;
  NodeId hub;
  std::optional<Seat> responder;
  SeatArray<std::size_t> counts;
  bool operator==(const StorageHubPrompt &) const = default;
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
  bool rolled_out = false;
  bool awaiting_licenses = false;
  std::optional<Effect> phase_offer;
  std::vector<CardId> init_effects;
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
  aws_cloud_recruited,
  aws_cloud_arrival,
  aws_cloud_departure,
  aws_connected,
  aws_enabled,
  aws_outage,
  aws_service_used,
  att_service_bought,
  att_exchange_opened,
  att_exchange_lost,
  att_prices_updated,
  att_revenue,
  att_recruited,
  att_sold,
  botnet_planted,
  botnet_swapped,
  botnet_flipped,
  botnet_recruited,
  botnet_phishing,
  botnet_probe,
  botnet_card_shown,
  swarm_objective,
  swarm_overload,
  swarm_roll,
  swarm_failover,
  swarm_footprint,
  swarm_module_gained,
  swarm_module_removed,
  swarm_loot,
  scale_deployed,
  scale_packed,
  scale_recruited,
  scale_extracted,
  scale_curated,
  scale_carried,
  scale_scheduled,
  scale_crowded,
  scale_bounty,
  orbit_station,
  orbit_reinforced,
  orbit_escalated,
  orbit_deployed,
  orbit_uplink,
  orbit_disrupted,
  orbit_drawn,
  orbit_spectrum,
  crowd_revealed,
  crowd_endpoint,
  crowd_reserves,
  crowd_audit,
  crowd_evicted,
  crowd_support_losses,
  bears_readied,
  bears_retired,
  bears_moved,
  bears_persistence,
  bears_capture,
  bears_release,
  bears_disperse,
  bears_score,
  bears_arsenal,
  bears_reset,
  service_built,
  license_issued,
  init_licenses_placed,
  processes_recruited,
  processes_restored,
  job_submitted,
  job_ran,
  system_abend,
  operator_changed,
  effect_compiled,
  effect_used,
  exchange_received,
  exchange_gifted,
  interrupt_recovered,
  pieces_removed,
  source_added,
  adoption_placed,
  maintainer_trained,
  worm_moved,
  worm_scanned,
  worm_module_damaged,
  worm_module_removed,
  worm_module_repaired,
  worm_aided,
  worm_stole,
  worm_salvaged,
  worm_terminated,
  virus_targeted,
  virus_revealed,
  virus_sampled,
  link_opened,
  relay_scored,
  starting_hand_kept,
  landmark_placed,
  landmark_used,
  subroutine_completed,
  private_card,
  package_taken,
  package_gifted,
  process_hijacked,
  hand_revealed,
  crash_dump_collected,
  compound_action_skipped,
  monopoly_taken,
  monopoly_activated,
  faction_drafted,
};

struct IbmJobView {
  std::string_view suit;
  bool system;
  bool ran;
  bool operator==(const IbmJobView &) const = default;
};

struct IbmQueueView {
  std::array<std::vector<IbmJobView>, 4> columns;
  std::optional<JobColumn> next_column;
  std::array<bool, 4> operators;
  std::vector<NodeId> cold_start_nodes;
  std::size_t submitted;
  bool running;
  bool choosing_operator;
  bool operator==(const IbmQueueView &) const = default;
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
  std::optional<ServiceType> service;
  std::size_t amount;
  std::optional<JobColumn> job_column;
  std::optional<IbmOperator> system_operator;
  std::optional<CampusLocation> location;
  std::optional<Module> module;
  std::optional<Subroutine> subroutine;
  std::optional<VirusSuit> target;
  std::optional<LandmarkKind> landmark;
  std::optional<Seat> battle_defender;
  std::optional<Faction> drafted_faction;
  std::optional<Seat> affected_seat;
  std::size_t frame = 0;
  std::vector<NodeId> payment_sites;
  std::optional<BotnetPayload> payload_guess = std::nullopt;
  bool operator==(const LogEntry &) const = default;
};

struct GnuView {
  std::size_t repo_size;
  std::vector<Card> sources;
  std::array<bool, campus_node_count> adopted;
  std::array<bool, campus_node_count> activated;
  std::size_t maintainers;
  std::size_t reserve;
  bool sync_drew;
  std::optional<NodeId> copyleft;
  std::size_t trim_repo_count;
  std::vector<GnuResponse> response_choices;
  std::optional<Seat> copyleft_actor;
  bool operator==(const GnuView &) const = default;
};

struct ActiveMonopoly {
  CardId card;
  bool score_retained;
  std::optional<Seat> coalition_partner;
  bool operator==(const ActiveMonopoly &) const = default;
};

struct DraftView {
  Seat seat;
  std::vector<DraftCard> pool;
  std::optional<DraftCard> pending_placement;
  bool operator==(const DraftView &) const = default;
};

struct PlayerView {
  Revision revision;
  Seat viewer;
  Seat active;
  SeatArray<std::size_t> hand_sizes;
  std::size_t deck_size;
  std::size_t discard_size;
  std::optional<CardFace> top_discard;
  std::vector<Card> hand;
  CampusBoard board;
  BoardMap map;
  std::optional<std::pair<Seat, LandmarkKind>> landmark_setup;
  std::optional<BattlePrompt> battle;
  std::optional<RestorePrompt> restore;
  std::optional<StorageHubPrompt> storage_hub;
  std::vector<RestorePrompt> restore_order;
  std::optional<CasualtyPrompt> casualties;
  std::optional<BattleEffectsPrompt> battle_effects;
  std::optional<Seat> exchange_giver;
  SeatArray<std::size_t> scores;
  std::optional<Seat> winner;
  ModuleCounts module_market;
  SeatArray<ModuleCounts> compiled_modules;
  std::optional<StandardSetup> standard;
  std::optional<SeatArray<bool>> starting_hands_ready;
  std::optional<StandardTurn> turn;
  std::optional<IbmQueueView> ibm_queue;
  std::optional<GnuView> gnu;
  std::optional<WormView> worm;
  std::optional<VirusView> virus;
  std::vector<Card> public_discards;
  SeatArray<std::vector<Card>> play_areas;
  bool can_draw;
  bool can_undo;
  bool can_redo;
  std::array<std::optional<Seat>, campus_node_count> rulers;
  std::optional<BeforeRollPrompt> before_roll;
  SeatArray<ModuleCounts> exhausted_modules;
  ProcessCounts crash_dump_processes;
  std::optional<RetryAttackPrompt> retry_attack;
  std::optional<MovementEffectPrompt> movement_effect;
  bool abstraction_used;
  SeatOrder turn_order;
  std::vector<Card> available_monopolies;
  SeatArray<std::optional<ActiveMonopoly>> active_monopolies;
  std::optional<Seat> coalition_winner;
  std::optional<DraftView> draft;
  std::optional<AwsView> aws;
  std::optional<AttView> att;
  std::optional<BotnetView> botnet;
  std::optional<SwarmView> swarm;
  std::optional<ScaleView> scale;
  std::optional<SpaceXView> spacex;
  std::optional<CrowdStrikeView> crowdstrike;
  std::optional<BearsView> bears;
  SeatArray<std::optional<WormView>> worms;
  WormPack worm_pack = WormPack::base;
  std::optional<Seat> worm_damage_responder;
  std::optional<WormBattlePrompt> worm_battle;
  std::optional<HostModulePrompt> host_module;
  std::bitset<campus_node_count> bricked_nodes;
  std::optional<DefenseSupportPrompt> defense_support;
  std::vector<std::string_view> onboard_suits;
  std::optional<CardId> downlink_card;
  std::optional<Seat> swarm_fault_responder;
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
  MapKind map = MapKind::campus;
  OutageLayout outage{};
  bool advanced = false;
  DeckKind deck = DeckKind::base;
  Revision revision = 0;
  std::size_t landmarks = 0;
  std::optional<FactionRoster> factions;
  std::optional<AdvancedSeats> draft;
  bool relocate_preplaced_landmark = false;
  WormPack worm_pack = WormPack::base;
};

struct MatchConfiguration {
  MatchMode mode = MatchMode::prototype;
  MapKind map = MapKind::campus;
  OutageLayout outage{};
  bool advanced = false;
  DeckKind deck = DeckKind::base;
  std::size_t landmarks = 0;
  std::optional<FactionRoster> factions;
  std::optional<AdvancedSeats> draft;
  bool relocate_preplaced_landmark = false;
  WormPack worm_pack = WormPack::base;
};

class MatchSession {
public:
  explicit MatchSession(std::uint32_t seed,
                        MatchMode mode = MatchMode::prototype,
                        MapKind map = MapKind::campus,
                        OutageLayout outage = {});
  MatchSession(std::uint32_t seed, MatchConfiguration configuration);
  const BoardMap &board_map() const;

  Revision revision() const {
    return revision_;
  }
  std::size_t player_count() const {
    return frames_[cursor_].state.turn_order.count;
  }
  PlayerView view_for(Seat viewer) const;
  std::vector<LogEntry> log_for(Seat viewer) const;
  bool valid_move_route(Seat actor, const MoveProcesses &move) const;
  bool valid_battle_target(Seat actor, NodeId node, Seat defender) const;
  bool valid_setup(Seat actor, const SetupCommand &command) const;

  CommandStatus submit(Seat actor, Revision expected, Command command,
                       ActionModifiers modifiers = {}, bool preview = false);
  CommandStatus undo(Revision expected);
  CommandStatus redo(Revision expected);
  MatchRecord record() const;
  static std::optional<MatchSession> replay(const MatchRecord &record);

private:
  struct PendingBattle {
    BattlePrompt prompt;
    std::optional<CardId> defender_interrupt;
    std::size_t interrupt_hits = 2;
  };

  struct InterruptContinuation {
    BattlePrompt battle;
    CardId interrupt;
  };

  struct PendingRestore {
    RestorePrompt prompt;
    std::optional<InterruptContinuation> continuation;
    bool was_replaced = false;
  };

  struct PendingStorageHub {
    StorageHubPrompt prompt;
    SeatCounts losses;
    std::size_t virus_samples;
    std::optional<InterruptContinuation> continuation;
  };

  struct PendingImmediateEffect {
    std::optional<CardId> card;
    std::vector<RestorePrompt> restores;
  };

  struct PendingDamage {
    BattlePrompt battle;
    BattleResult result;
    SeatArray<std::size_t> hits;
    SeatArray<std::optional<std::vector<Casualty>>> chosen;
    std::optional<InterruptContinuation> continuation;
    std::optional<CasualtyPrompt> prompt;
    SeatArray<std::optional<std::vector<std::size_t>>> worm_modules;
    std::optional<DefenseSupportPrompt> defense_support;
    std::optional<ChooseDefenseSupport> support_losses;
    SeatArray<std::optional<std::vector<std::size_t>>> cell_losses;
  };

  struct BattleModifiers {
    SeatArray<bool> firewall{};
    bool brute_force = false;
    bool intrusion_prevention = false;
    SeatArray<std::size_t> extra_hits{};
  };

  struct PendingBattleEffects {
    BattlePrompt battle;
    BattleEffectsPrompt prompt;
    BattleModifiers modifiers;
  };
  struct PendingBeforeRoll {
    BattlePrompt battle;
    BeforeRollPrompt prompt;
  };
  struct PendingMovementEffect {
    MovementEffectPrompt prompt;
    std::optional<CardAction> continuation;
    bool closes_phase_offer = false;
    std::optional<NodeId> sudo_node;
    std::optional<Seat> continuation_target = std::nullopt;
  };
  struct SuspendedBeforeRoll {
    std::size_t parent_depth;
    PendingBeforeRoll window;
    std::optional<RetryAttackPrompt> retry_candidate;
  };
  struct PendingBatchProcessing {
    CardId card;
    std::optional<NodeId> destination;
    std::optional<Seat> defender;
  };

  struct IbmJob {
    std::optional<CardId> card;
    bool ran = false;
    std::string_view suit = "Root";
  };

  struct IbmQueue {
    std::array<std::vector<IbmJob>, 4> columns;
    std::array<bool, 4> operators{true, true, true, true};
    std::size_t submitted = 0;
    bool submitted_root = false;
    bool cold_started = false;
    bool running = false;
    bool choosing_operator = false;
  };

  struct GnuState {
    std::vector<CardId> repo;
    std::array<bool, campus_node_count> adopted{};
    std::array<bool, campus_node_count> activated{};
    std::size_t maintainers = 0;
    bool sync_drew = false;
    bool distributed_this_init = false;
  };

  struct PendingCopyleft {
    Seat actor;
    NodeId node;
    std::optional<MoveProcesses> next_move;
    bool closes_phase_offer = false;
    std::vector<NodeId> remaining;
    std::optional<NodeId> sudo_node;
  };

  struct WormState {
    WormView view;
    SeatCounts aids{};
    bool used_special = false;
    std::optional<WormCoerce> coercion;
    bool coercion_used = false;
  };

  struct PendingWormBattle {
    WormBattlePrompt choice;
    BattlePrompt battle;
    std::array<std::size_t, 2> rolls{};
    BattleModifiers modifiers{};
  };

  struct VirusState {
    VirusSuit target = VirusSuit::compute;
    bool exposed = false;
    bool sync_drew = false;
    std::size_t samples = 0;
    std::array<bool, 3> scored{};
    std::vector<CardId> log;
    std::vector<CardId> revealed;
  };

  struct LandmarkSetup {
    Seat placer;
    std::vector<LandmarkKind> pending;
  };

  struct PendingBearsAbility {
    BattlePrompt battle;
    std::array<std::size_t, 2> rolls;
    BattleModifiers modifiers;
  };

  struct PendingBearsCapture {
    Seat defender;
    NodeId node;
    std::size_t count;
  };

  struct GameState {
    std::uint32_t record_version = 0;
    Seat active = Seat::one;
    SeatOrder turn_order;
    SeatArray<std::vector<CardId>> hands;
    std::vector<CardId> deck;
    std::vector<CardId> discard;
    std::vector<CardId> available_monopolies;
    SeatArray<std::optional<ActiveMonopoly>> active_monopolies;
    CampusBoard board{};
    BoardMap map;
    std::optional<LandmarkSetup> landmark_setup;
    std::array<bool, static_cast<std::size_t>(LandmarkKind::count)>
        used_landmarks{};
    SeatArray<std::size_t> scores{};
    std::optional<Seat> winner;
    ModuleCounts module_market{};
    SeatArray<ModuleCounts> compiled_modules{};
    SeatArray<ModuleCounts> exhausted_modules{};
    ProcessCounts crash_dump_processes{};
    std::optional<CardId> orchestrating;
    std::optional<PendingBatchProcessing> batch_processing;
    std::optional<RetryAttackPrompt> retry_candidate;
    std::optional<RetryAttackPrompt> retry_attack;
    std::vector<PendingMovementEffect> movement_effects;
    std::vector<SuspendedBeforeRoll> suspended_before_roll;
    SeatArray<std::vector<CardId>> play_areas;
    SeatArray<std::vector<CardId>> used_effects;
    SeatArray<bool> used_abstraction{};
    std::optional<StandardSetup> standard;
    std::optional<AdvancedSeats> draft_configuration;
    std::optional<AdvancedDraft> draft;
    std::optional<SeatArray<std::optional<std::vector<CardId>>>> starting_hands;
    std::optional<StandardTurn> turn;
    std::optional<IbmQueue> ibm_queue;
    std::optional<GnuState> gnu;
    SeatArray<std::optional<WormState>> worms;
    std::vector<Subroutine> worm_deck;
    std::vector<Subroutine> worm_market;
    WormPack worm_pack = WormPack::base;
    std::array<std::vector<Module>, campus_node_count> host_modules;
    std::bitset<campus_node_count> bricked_nodes;
    std::vector<NodeId> swarm_host_choices;
    std::optional<HostModulePrompt> host_choice;
    std::optional<PendingWormBattle> worm_battle;
    bool hosts_stocked = false;
    bool hosts_double_stocked = false;
    std::optional<VirusState> virus;
    std::optional<AwsView> aws;
    std::optional<AttState> att;
    std::optional<BotnetState> botnet;
    std::optional<SwarmView> swarm;
    std::optional<ScaleView> scale;
    std::optional<SpaceXView> spacex;
    std::optional<CrowdStrikeView> crowdstrike;
    std::optional<BearsView> bears;
    std::optional<PendingBearsAbility> bears_ability;
    std::optional<PendingBearsCapture> bears_capture;
    std::vector<std::pair<Seat, NodeId>> bears_dispersals;
    bool bears_moving_from_region = false;
    std::array<bool, max_seats> orbital_draw_preference{};
    std::vector<std::string_view> onboard_free_suits;
    std::array<bool, campus_node_count> onboard_used{};
    std::optional<CardId> downlink_card;
    std::array<bool, campus_node_count> scale_packed{};
    std::array<bool, campus_node_count> scale_deployed{};
    std::optional<ScaleExtract> scale_extraction;
    std::vector<std::pair<std::size_t, Seat>> scale_bounties;
    std::optional<BattlePrompt> swarm_fault_battle;
    std::optional<BattlePrompt> swarm_loot_battle;
    bool swarm_loot_resolved = false;
    std::optional<PendingCopyleft> copyleft;
    std::optional<InterruptContinuation> gnu_interrupt;
    std::optional<GnuResponse> gnu_response;
    std::optional<PendingBattle> battle;
    std::optional<PendingRestore> restore;
    std::optional<PendingStorageHub> storage_hub;
    std::optional<PendingImmediateEffect> immediate_effect;
    std::optional<PendingDamage> damage;
    std::optional<PendingBattleEffects> after_roll;
    std::optional<PendingBeforeRoll> before_roll;
    std::optional<Seat> exchange_giver;
    std::optional<Seat> exchange_recipient;
    std::size_t sync_draws_offered = 0;
    bool drew_this_turn = false;
    bool opened_link_this_turn = false;
    bool used_shuttle = false;
    bool faction_actions = false;
    bool interactive_licenses = false;
    bool manual_casualties = false;
    bool base_effects = false;
    bool timed_effects = false;
    bool persistent_battle_effects = false;
    bool immediate_effects = false;
    bool additional_deck_effects = false;
    bool gnu_distributions = false;
    bool gnu_copyleft = false;
    bool worm_battles = false;
    bool worm_actions = false;

    std::optional<Faction> faction_for(Seat seat) const {
      return standard ? standard->faction_for(seat) : std::nullopt;
    }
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
    std::optional<ServiceType> service = std::nullopt;
    std::size_t amount = 0;
    std::optional<JobColumn> job_column = std::nullopt;
    std::optional<IbmOperator> system_operator = std::nullopt;
    std::optional<CampusLocation> location = std::nullopt;
    std::optional<Module> module = std::nullopt;
    std::optional<Subroutine> subroutine = std::nullopt;
    std::optional<VirusSuit> target = std::nullopt;
    std::optional<LandmarkKind> landmark = std::nullopt;
    std::optional<std::string_view> shown_suit = std::nullopt;
    std::optional<Seat> battle_defender = std::nullopt;
    std::optional<Faction> drafted_faction = std::nullopt;
    std::optional<Seat> affected_seat = std::nullopt;
    std::vector<NodeId> payment_sites{};
    std::optional<BotnetPayload> payload_guess = std::nullopt;
  };

  struct Frame {
    enum class MovementRule { normal, ignore_control, same_suit };
    GameState state;
    std::mt19937 random;
    std::optional<PlayedCommand> play;
    std::vector<Event> events;
    std::optional<Seat> modifier_actor;
    std::optional<AbstractionUse> abstraction;
    std::optional<NodeId> sudo_node;
    bool abstraction_used = false;
    mutable bool sudo_used = false;

    void draw(Seat actor);
    void deal_starting_cards(std::size_t count);
    void begin_faction_draft();
    void setup_bears(const BearsSetup &setup);
    void start_bears_init();
    void start_bears_sync(Seat actor);
    bool advance_bears_phase();
    BearsView view_bears() const;
    CommandStatus check_bears_phase(const Command &command) const;
    CommandStatus bears_action(Seat actor, const BearsAction &action);
    CommandStatus bears_move(Seat actor, const BearsMove &action);
    CommandStatus bears_battle(Seat actor, const BearsBattle &action);
    bool place_persistence(Seat actor, NodeId node, bool in_battle = false);
    void remove_persistence(NodeId node, Seat remover);
    std::size_t bears_cells_at(Seat actor, NodeId node) const;
    std::size_t held_as_asset(Seat actor) const;
    std::vector<RegionId> bears_regions(NodeId node, bool empty_assets) const;
    void finish_bears_combat(const BattlePrompt &battle, std::size_t captured,
                             bool lost_active_cell);
    void start_crowd_init();
    void stand_down_endpoints(Seat actor);
    bool advance_crowd_phase();
    CommandStatus check_crowd_phase(const Command &command) const;
    CommandStatus crowd_action(Seat actor, const CrowdAction &action);
    CommandStatus apply_crowd_exception(Seat actor,
                                        const CrowdException &action);
    CommandStatus respond_crowd_exception(Seat actor,
                                          const CrowdRespondException &action);
    CommandStatus choose_defense_support(const ChooseDefenseSupport &action);
    bool tamper_protected(Seat actor, NodeId node) const;
    std::optional<Seat> crowd_intervention(const BattlePrompt &battle) const;
    std::optional<Seat> crowd_worm_support(const BattlePrompt &battle) const;
    void remove_endpoint(NodeId node, bool enemy);
    std::vector<Casualty> casualty_targets(NodeId node, Seat victim,
                                           bool include_adoption = true) const;
    void remove_ground_station(NodeId node, Seat remover, bool in_battle);
    void add_orbital_cards();
    void start_spacex_init();
    bool advance_spacex_phase();
    SpaceXView view_spacex(Seat viewer) const;
    CommandStatus check_spacex_phase(const Command &command) const;
    CommandStatus spacex_action(Seat actor, const SpaceXAction &action);
    CommandStatus open_starlink(Seat actor, const OpenStarLink &action);
    void reinforce_stations(Seat actor);
    void disrupt_starlinks(Seat enemy);
    std::optional<Seat> orbital_defense(const BattlePrompt &battle) const;
    void discard_interrupt(CardId card);
    CommandStatus compile_orbital_effect(Seat actor, const Card &card,
                                         const CompileChoice *choice);
    CommandStatus allocate_spectrum(Seat actor,
                                    const SpectrumAllocation &action);
    CommandStatus onboard_compile(Seat actor, const OrbitalSyncCompile &action);
    void setup_scale(const ScaleSetup &setup);
    void start_scale_init();
    void start_scale_sync();
    bool advance_scale_phase();
    ScaleView view_scale() const;
    CommandStatus check_scale_phase(const Command &command) const;
    CommandStatus scale_action(Seat seat, const ScaleAction &command);
    CommandStatus run_scale_workflow(Seat actor, const ScaleAction &command);
    void finish_scale_extraction();
    void reconcile_scale_centers();
    void queue_scale_bounties(Seat remover,
                              std::span<const std::size_t> samples);
    bool scale_samples_at(NodeId node) const;
    void start_swarm_init(Seat actor);
    void advance_swarm_init(Seat actor);
    void roll_swarm_overload(Seat actor);
    bool advance_swarm_phase();
    CommandStatus check_swarm_phase(const Command &command) const;
    CommandStatus swarm_action(Seat actor, const SwarmAction &action);
    CommandStatus swarm_battle(Seat actor, const SwarmBattle &action);
    CommandStatus swarm_move_orchestrator(Seat actor,
                                          const SwarmAdvanceMove &move);
    CommandStatus resolve_swarm_fault(Seat actor,
                                      const SwarmFaultTolerance &action);
    void gain_swarm_module(Seat actor, Module module);
    void advance_swarm_loot();
    bool swarm_at(Seat actor, NodeId node) const;
    BotnetView view_botnet(Seat viewer) const;
    void start_botnet_turn();
    void draw_botnet_hand(Seat actor);
    CommandStatus check_botnet_phase(const Command &command) const;
    CommandStatus botnet_action(Seat actor, const BotnetAction &command);
    CommandStatus probe_botnet(Seat actor, const ProbeBotnet &command);
    void remove_botnet_payload(NodeId node, bool probed = false);
    bool botnet_lockout(Seat actor, NodeId node) const;
    bool can_place_at(Seat actor, NodeId node) const;
    void remove_enemy_node_pieces(Seat actor, std::span<const NodeId> nodes,
                                  std::optional<CardId> failed_card,
                                  bool tokens_and_services_only = false);
    void start_att_turn(Seat actor);
    void offer_att_services();
    CommandStatus buy_att_service(Seat actor, const BuyAttService &purchase);
    CommandStatus att_action(Seat actor, const AttAction &command);
    std::size_t att_reserved(Seat actor) const;
    bool att_buyer_has_lease(Seat actor) const;
    std::optional<Seat> att_lessor(Seat actor, Seat opponent) const;
    std::size_t battle_processes(Seat participant, Seat opponent,
                                 NodeId node) const;
    std::size_t leased_losses(Seat victim, Seat opponent, NodeId node,
                              std::size_t hits) const;
    void lose_att_exchange(NodeId node);
    CommandStatus compile_att(Seat actor, const AttCompile &command);
    std::size_t aws_centers(Seat actor, ServiceType type) const;
    std::size_t aws_reserve(Seat actor) const;
    void recruit_aws_cloud(Seat actor, std::size_t count);
    void return_aws_reveals(Seat actor);
    CommandStatus aws_action(Seat actor, const AwsAction &command);
    CommandStatus build_aws(Seat actor, const AwsBuild &build, bool any_suit);
    CommandStatus move_aws_cloud(Seat actor, const AwsCloudMove &movement);
    CommandStatus use_aws_service(Seat actor, const UseAwsService &command);
    void begin_aws_outage();
    CommandStatus choose_aws_outage(Seat actor, const ChooseAwsOutage &choice);
    void discard_aws_outage_card(Seat actor);
    void initialize_faction(Faction faction);
    CommandStatus draft_faction(Seat actor, const DraftFaction &command);
    void draft_landmarks(std::size_t count, bool relocate);
    CommandStatus place_landmark(const PlaceLandmark &command);
    CommandStatus use_landmark(Seat actor, const UseLandmark &command,
                               std::optional<Seat> defender);
    bool faction_present(Seat actor, NodeId node) const;
    std::optional<Seat> nearby_opponent(Seat actor, NodeId node,
                                        std::optional<Seat> chosen) const;
    std::optional<Seat> chosen_opponent(Seat actor,
                                        std::optional<Seat> chosen) const;
    std::optional<Seat> ruler_at(NodeId node) const;
    bool rules_at(Seat actor, NodeId node) const;
    CommandStatus prepare_modifiers(Seat actor,
                                    const ActionModifiers &modifiers);
    std::string_view action_suit(Seat actor, CardId card);
    std::array<bool, campus_node_count> ruled_network(NodeId origin,
                                                      Seat actor) const;
    std::size_t available_processes(Seat actor) const;
    CommandStatus order_storage_hub(const OrderStorageHub &command);
    CommandStatus choose_storage_hub(Seat actor,
                                     const ChooseStorageHub &command);
    void
    finish_battle_losses(NodeId node, SeatCounts losses,
                         std::size_t virus_samples,
                         std::optional<InterruptContinuation> continuation);
    void discard_card(CardId card);
    void discard_to_board(CardId card);
    void draw_source();
    void add_source(CardId card, Seat actor);
    CommandStatus commit_code(const CommitCode &command);
    CommandStatus distribute(const Distribute &command);
    CommandStatus clean_install(const CleanInstall &command);
    CommandStatus train_maintainer(const TrainMaintainer &command);
    CommandStatus gnu_sync_action(const GnuSyncAction &command);
    CommandStatus respond_to_copyleft(const CopyleftResponse &response);
    CommandStatus trim_repo(const TrimRepo &command);
    std::size_t repo_trim_count() const;
    std::vector<GnuResponse> gnu_responses() const;
    void queue_copyleft(Seat actor, NodeId node);
    void resume_gnu_interrupt();
    CommandStatus check_gnu_phase(const Command &command) const;
    bool spend_sources(NodeId node, const std::vector<CardId> &sources);
    void place_adoption(NodeId node);
    void add_maintainer();
    void lose_distribution(NodeId node);
    std::size_t gnu_distributions_on_board() const;
    std::size_t gnu_reserve() const;
    GnuView view_gnu(Seat viewer) const;
    void setup_worm(Seat actor, const WormSetup &setup);
    std::optional<Seat> worm_damage_seat() const;
    std::size_t worm_count() const;
    void stock_abandoned_hosts(bool doubled = false);
    void restock_second_worm();
    std::optional<Module> take_host_module(NodeId node,
                                           std::optional<Module> choice = {});
    void start_worm_init();
    CommandStatus check_worm_phase(const Command &command) const;
    CommandStatus refresh_worm(const WormRefresh &command);
    CommandStatus move_worm(Seat actor, const WormMove &command);
    CommandStatus scan_worm(std::optional<Module> module = {});
    void offer_swarm_host(Seat actor);
    CommandStatus choose_host_module(Seat actor,
                                     const ChooseHostModule &choice);
    CommandStatus respond_to_worm_battle(const WormBattleResponse &choice);
    CommandStatus worm_profile_action(const WormAction &command);
    bool offer_protector(const BattlePrompt &battle);
    bool offer_swift_strike(const BattlePrompt &battle,
                            std::array<std::size_t, 2> rolls,
                            const BattleModifiers &modifiers);
    bool exhaust_coerced(Seat actor, std::optional<Module> required = {});
    void settle_worm_coercion(Seat actor);
    bool pay_worm_module(Seat actor, std::size_t index);
    bool worm_ready(Seat actor, Module type) const;
    CommandStatus run_subroutine(const RunSubroutine &command,
                                 const WormImprovise *improvise = nullptr,
                                 const WormCon *con = nullptr);
    std::size_t worm_ready_track(Seat actor, Module type) const;
    bool exhaust_worm(Seat actor, Module type);
    bool worm_at(Seat actor, NodeId node) const;
    std::size_t worm_exploits(Seat actor) const;
    std::vector<std::size_t> undamaged_worm_modules(Seat actor) const;
    CommandStatus choose_worm_damage(Seat actor,
                                     const ChooseWormDamage &command);
    void damage_worm_modules(Seat actor,
                             const std::vector<std::size_t> &modules);
    std::size_t worm_notoriety(Seat actor, Seat victim, std::size_t processes,
                               std::size_t other_pieces, bool in_battle);
    bool microsoft_present(NodeId node) const;
    CommandStatus aid_worm(const WormAid &command, std::optional<Seat> target);
    CommandStatus repair_worm(const WormRepair &command);
    CommandStatus steal_worm(std::optional<Seat> target);
    CommandStatus salvage_worm(const WormSalvage &command);
    CommandStatus hideout_worm(const WormHideout &command);
    CommandStatus terminate_worm(const WormTerminate &command,
                                 std::optional<Seat> victim);
    CommandStatus trim_worm(const WormTrim &command);
    CommandStatus worm_action(const WormAction &command,
                              std::optional<Seat> target);
    bool worm_module_on_track(Seat actor, std::size_t index) const;
    std::size_t worm_trim_count(Seat actor) const;
    void repair_worm_module(std::size_t index);
    VirusView view_virus() const;
    void start_virus_init();
    void return_virus_reveals();
    CommandStatus check_virus_phase(const Command &command) const;
    CommandStatus virus_action(const VirusAction &command,
                               std::optional<Seat> target);
    CommandStatus virus_run(const VirusRun &command);
    CommandStatus virus_raid(const VirusRaid &command,
                             std::optional<Seat> target);
    CommandStatus virus_convert(const VirusConvert &command,
                                std::optional<Seat> target);
    CommandStatus virus_replace(const VirusReplace &command);
    std::size_t virus_reserve() const;
    std::array<std::size_t, 3> virus_hosts() const;
    bool place_virus_host(NodeId node);
    void lose_virus_host();
    void refill_deck();
    CommandStatus move(Seat actor, const MoveProcesses &command,
                       MovementRule rule = MovementRule::normal);
    CommandStatus move_for_effect(Seat actor, const MoveProcesses &command);
    CommandStatus open_link(Seat actor, const OpenLink &command);
    CommandStatus keep_starting_hand(Seat actor,
                                     const KeepStartingHand &command);
    CommandStatus start_battle(Seat actor, NodeId node,
                               std::optional<Seat> defender = {},
                               std::optional<Seat> instigator = {});
    CommandStatus respond_to_battle(Seat actor, const BattleResponse &response);
    CommandStatus play_exception_handler(Seat actor,
                                         const PlayExceptionHandler &command);
    void roll_battle(const BattlePrompt &prompt);
    void offer_before_roll(const BattlePrompt &battle);
    void advance_before_roll();
    CommandStatus select_before_roll(const SelectBeforeRoll &command);
    CommandStatus respond_watchdog(Seat actor, const ResolveWatchdog &command);
    CommandStatus respond_deployment(Seat actor,
                                     const ResolveDeployment &command);
    CommandStatus settle_battle_card(Seat actor, CardId effect,
                                     std::optional<CardId> payment,
                                     NodeId node);
    void resolve_rolled_battle(const BattlePrompt &prompt,
                               std::array<std::size_t, 2> rolls,
                               const BattleModifiers &modifiers);
    void offer_battle_effects(const BattlePrompt &battle,
                              std::array<std::size_t, 2> rolls);
    CommandStatus order_battle_effects(const OrderBattleEffects &command);
    CommandStatus
    choose_battle_effects(Seat actor, const ChooseBattleEffects &command,
                          const std::optional<CardId> *aggressive = nullptr);
    CommandStatus
    compile(Seat actor, const CompileModule &command,
            const CompileChoice *choice = nullptr, bool free = false,
            std::optional<bool> swarm_keep = {},
            std::optional<std::string_view> orbital_site_suit = {},
            std::optional<BearsCompileMode> bears_compile = {});
    bool can_compile_automatically(Seat actor) const;
    void finish_build_automation(Seat actor);
    void resolve_privilege_claim(Seat actor);
    CommandStatus take_monopoly(Seat actor, const TakeMonopoly &command);
    CommandStatus activate_monopoly(Seat actor, const ActivateMonopoly &command,
                                    bool claim = false);
    CommandStatus claim_monopoly(Seat actor, const ClaimMonopoly &command);
    bool monopoly_wins_at_init(Seat actor) const;
    void collect_crash_dump(Seat owner, std::size_t count);
    void resolve_crash_dumps(Seat actor, CardId card);
    bool can_orchestrate(Seat actor) const;
    CommandStatus orchestrate_battle(Seat actor,
                                     const OrchestrateBattle &command,
                                     std::optional<Seat> defender);
    void finish_orchestration();
    bool battle_pending() const;
    bool battle_responses_pending() const;
    bool can_take_battle(Seat attacker, NodeId node,
                         std::optional<Seat> defender = {}) const;
    void offer_retry_attack();
    void queue_movement_effects(Seat actor, CampusLocation destination);
    void advance_movement_effects();
    CommandStatus resolve_movement_effect(Seat actor,
                                          const ResolveMovementEffect &command,
                                          std::optional<Seat> defender);
    CommandStatus resolve_retry_attack(Seat actor,
                                       const ResolveRetryAttack &command,
                                       std::optional<Seat> defender);
    bool can_batch_move() const;
    CommandStatus batch_move(const BatchMove &command,
                             std::optional<Seat> defender);
    bool offer_batch_processing();
    void discard_batch_processing(CardId card);
    void advance_batch_processing();
    void start_run();
    CommandStatus compile_immediate_choice(Seat actor, const Card &card,
                                           const CompileChoice &choice);
    CommandStatus hijack_process(Seat actor, const HijackProcess &command,
                                 std::optional<Seat> victim);
    CommandStatus use_worker(Seat actor, const UseWorker &command,
                             std::optional<Seat> defender);
    CommandStatus use_dynamic_linking(Seat actor,
                                      const UseDynamicLinking &command,
                                      std::optional<Seat> defender);
    CommandStatus take_card_action(Seat actor, const CardAction &action,
                                   std::optional<Seat> target = {});
    CommandStatus continue_card_action(Seat actor, const CardAction &action,
                                       std::optional<NodeId> override_node,
                                       std::optional<Seat> target = {});
    void score(SeatArray<std::size_t> points);
    void refresh_services(Seat actor);
    void start_turn();
    void finish_init_start();
    void finish_sync_start();
    bool has_effect(Seat actor, Effect effect) const;
    bool compilation_piece_at(Seat actor, NodeId node) const;
    void close_phase_offer();
    CommandStatus end_phase(bool abended = false, bool claimed = false);
    bool before_turn_cleanup() const;
    CommandStatus check_phase(const Command &command) const;
    CommandStatus build(Seat actor, const BuildService &command);
    CommandStatus issue_license(Seat actor, const IssueLicense &command);
    bool place_init_licenses(const PlaceInitLicenses &command);
    CommandStatus roll_out(Seat actor, const RollOut &command);
    bool queue_restore(NodeId node, std::size_t count,
                       std::optional<InterruptContinuation> continuation = {},
                       bool was_replaced = false);
    void finish_interrupt(const InterruptContinuation &continuation);
    CommandStatus restore(const RestoreResponse &response);
    void resolve_node_failure(Seat actor, CardId card, std::string_view suit);
    void advance_immediate_effect();
    CommandStatus choose_restore_node(const ChooseRestoreNode &choice);
    void begin_damage(const BattlePrompt &battle,
                      std::optional<std::array<std::size_t, 2>> rolls,
                      SeatArray<std::size_t> hits,
                      std::optional<InterruptContinuation> continuation = {});
    void advance_damage();
    CommandStatus choose_casualties(const ChooseCasualties &command);
    void add_system_jobs();
    void reset_ibm_turn();
    std::optional<JobColumn> next_job_column() const;
    bool can_place_outside_hq(NodeId node) const;
    std::vector<NodeId> cold_start_nodes() const;
    bool can_start_battle(Seat actor, NodeId node,
                          std::optional<Seat> defender = {}) const;
    std::optional<Seat> battle_defender(Seat actor, NodeId node,
                                        std::optional<Seat> chosen) const;
    CommandStatus validate_move(Seat actor, const MoveProcesses &command,
                                MovementRule rule = MovementRule::normal) const;
    IbmQueueView view_ibm_queue() const;
    CommandStatus submit_job(const SubmitIbmJob &command);
    CommandStatus run_job(const RunIbmJob &command, std::optional<Seat> target);
    CommandStatus cold_start(const ColdStart &command);
    CommandStatus choose_operator(const ChooseIbmOperator &command);
    CommandStatus use_effect(Seat actor, const UseEffect &command,
                             std::optional<Seat> target);
    CommandStatus choose_effect_cards(Seat actor,
                                      const ChooseEffectCards &command);
    CommandStatus begin_exchange(Seat actor, Seat recipient, CardId card);
    CommandStatus exchange_gift(Seat actor, const ExchangeGift &gift);
    void resolve_backbone_telemetry();
    void offer_init_effects();
    CommandStatus select_init_effect(const SelectInitEffect &command);
    void draw_sync_cards(std::size_t draws);
    void abend();
  };

  MatchSession(std::uint32_t seed, std::uint32_t version,
               MatchConfiguration configuration);
  std::uint32_t version_;
  std::uint32_t seed_;
  MatchConfiguration configuration_;
  Revision revision_ = 0;
  std::size_t cursor_ = 0;
  std::vector<Frame> frames_;
};

}  // namespace sudo_game
