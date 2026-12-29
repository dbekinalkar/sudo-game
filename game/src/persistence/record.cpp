#include "record.hpp"

#include <charconv>
#include <concepts>
#include <istream>
#include <limits>
#include <ostream>
#include <string>
#include <tuple>
#include <type_traits>

namespace sudo_game {
namespace {

// A variant tag is its stable position in the command's declaration.
constexpr std::string_view old_magic = "SUDO-MATCH-1";
constexpr std::string_view landmark_magic = "SUDO-MATCH-2";
constexpr std::string_view magic = "SUDO-MATCH-3";
constexpr std::string_view roster_magic = "SUDO-MATCH-4";
constexpr std::string_view draft_magic = "SUDO-MATCH-5";
constexpr std::string_view relocation_magic = "SUDO-MATCH-6";
constexpr std::string_view worm_magic = "SUDO-MATCH-7";
constexpr std::size_t max_vector_size = 100000;
constexpr std::size_t max_values = 4000000;

#define FIELDS(Type, ...)                                                      \
  auto fields([[maybe_unused]] Type &v) {                                      \
    return std::tie(__VA_ARGS__);                                              \
  }

FIELDS(MatchRecord, v.version, v.seed, v.commands, v.cursor, v.mode, v.map,
       v.outage, v.advanced, v.deck, v.revision)
FIELDS(OutageLayout, v.brown, v.dark_green, v.light_green)
FIELDS(AdvancedSeats, v.players, v.eligible)
FIELDS(ActionModifiers, v.abstraction, v.sudo)
FIELDS(AbstractionUse, v.effect, v.card, v.suit)
FIELDS(SudoUse, v.effect, v.payment, v.node)
FIELDS(std::monostate)
FIELDS(BearsSetup, v.profiles, v.regions)
FIELDS(ReadyBearsCell, v.cell, v.region)
FIELDS(BearsMove, v.destination, v.operators)
FIELDS(BearsBattle, v.defender, v.escape)
FIELDS(BearsAcquireModule, v.owner, v.module)
FIELDS(StartBearsOperation, v.operation, v.payments)
FIELDS(FinishBearsOperation)
FIELDS(BearsRecruit, v.node, v.card)
FIELDS(BearsCompile, v.compile, v.choice)
FIELDS(ChooseAssetRelease, v.owner)
FIELDS(ReleaseBearsAssets, v.destination)
FIELDS(ResolveBearsDisperse, v.region)
FIELDS(ChooseBearsCapture, v.region)
FIELDS(ChooseBearsBattleAbility, v.use)
FIELDS(CrowdStrikeSetup, v.home, v.post)
FIELDS(CrowdRecruit, v.card, v.node)
FIELDS(CrowdInstall, v.card, v.node, v.reserves)
FIELDS(CrowdBattle, v.card, v.node, v.defender)
FIELDS(CrowdMove, v.card, v.move)
FIELDS(CrowdReview, v.card, v.mode, v.node, v.destination, v.defender,
       v.reserve_released)
FIELDS(CrowdSecure, v.remove)
FIELDS(CrowdException, v.node)
FIELDS(CrowdRespondException, v.deploy, v.store)
FIELDS(CrowdReleaseReserves, v.count)
FIELDS(ChooseDefenseSupport, v.crowdstrike, v.orbital)
FIELDS(SpaceXSetup, v.home)
FIELDS(SpaceXReinforce)
FIELDS(SpaceXReconnect, v.nodes)
FIELDS(SpaceXEscalate, v.node)
FIELDS(SpaceXDeploy, v.node)
FIELDS(SpaceXDeployMove, v.from, v.processes)
FIELDS(SpaceXFinishDeploy, v.result, v.defender)
FIELDS(SpaceXRetaliate, v.node, v.defender)
FIELDS(SpaceXUplink, v.card, v.root_suit)
FIELDS(OpenStarLink, v.node, v.payment)
FIELDS(DrawFromConstellation, v.enabled)
FIELDS(SpectrumAllocation, v.suit)
FIELDS(OrbitalForcedBattle, v.node, v.defender)
FIELDS(OrbitalSyncCompile, v.card, v.nodes, v.choice)
FIELDS(ScaleSetup, v.home, v.site)
FIELDS(ScaleDeploy, v.node, v.center, v.reverse)
FIELDS(ScalePack, v.center)
FIELDS(ScaleRecruit, v.node, v.card)
FIELDS(ScaleExtract, v.task, v.node, v.sample, v.defender)
FIELDS(ScaleCurate, v.task, v.node, v.samples)
FIELDS(ScaleSchedule, v.cards)
FIELDS(ScaleShiftTask, v.from, v.task, v.to)
FIELDS(ScaleWorkflowMove, v.task, v.move, v.samples)
FIELDS(ScaleReturnSample, v.region)
FIELDS(SwarmSetup, v.home)
FIELDS(ChooseSwarmObjective, v.objective)
FIELDS(SwarmFailover, v.node)
FIELDS(SwarmPlaceOverload, v.card, v.node)
FIELDS(SwarmGrowOverload, v.node)
FIELDS(SwarmRollOverload)
FIELDS(SwarmBuild, v.card, v.node)
FIELDS(SwarmAdvanceMove, v.to, v.processes)
FIELDS(SwarmBattle, v.node, v.defender, v.loot)
FIELDS(SwarmFinishAdvance)
FIELDS(SwarmRackAllocation, v.modules)
FIELDS(SwarmRackReplacement, v.command_track, v.replace)
FIELDS(SwarmLootModule, v.module)
FIELDS(SwarmFaultTolerance, v.nodes)
FIELDS(SwarmCompile, v.compile, v.choice, v.keep)
FIELDS(BotnetSetup, v.ordinary_nodes, v.homeland, v.payload)
FIELDS(PlantBotnetPayload, v.node, v.payload)
FIELDS(FlipBotnetPayload, v.node)
FIELDS(SwapBotnetPayloads, v.first, v.second)
FIELDS(BotnetRecruit, v.payment, v.root_suit, v.sites)
FIELDS(BotnetOvertime)
FIELDS(ProbeBotnet, v.node, v.guess, v.card)
FIELDS(AttSetup, v.nodes, v.prices)
FIELDS(BuyAttService, v.service, v.card, v.worm_modules)
FIELDS(CommitAttCredit, v.payment, v.action)
FIELDS(AttRecruit, v.payment, v.node)
FIELDS(OpenAttExchange, v.node)
FIELDS(SetAttPrices, v.prices)
FIELDS(AttCompile, v.card, v.payments, v.choice, v.sell)
FIELDS(AwsSetup, v.home)
FIELDS(AwsDraftSetup, v.placement, v.extras)
FIELDS(AwsRecruit)
FIELDS(AwsBuild, v.card, v.node, v.center)
FIELDS(AwsConnect, v.card, v.node, v.processes, v.replace)
FIELDS(AwsCloudMove, v.node, v.processes, v.toward_cloud)
FIELDS(AwsEnable, v.service, v.cards)
FIELDS(ChooseAwsOutage, v.service)
FIELDS(UseAwsService, v.service, v.copy, v.step, v.follow_up)
FIELDS(DrawCard)
FIELDS(DiscardCard, v.card)
FIELDS(MoveProcesses, v.from, v.to, v.count, v.shuttle)
FIELDS(EndTurn)
FIELDS(StartBattle, v.node)
FIELDS(BattleResponse, v.interrupt)
FIELDS(CompileModule, v.card, v.nodes)
FIELDS(MicrosoftSetup, v.headquarters, v.services)
FIELDS(IbmSetup, v.home, v.system_operator)
FIELDS(GnuSetup)
FIELDS(WormSetup, v.profile, v.region)
FIELDS(VirusSetup, v.home, v.target)
FIELDS(March, v.first, v.second)
FIELDS(RunAsAdministrator, v.card)
FIELDS(BuildService, v.service, v.node, v.payments)
FIELDS(IssueLicense, v.card, v.node)
FIELDS(RollOut, v.nodes)
FIELDS(RestoreResponse, v.card)
FIELDS(PlaceInitLicenses, v.nodes)
FIELDS(ChooseCasualties, v.pieces)
FIELDS(SubmitIbmJob, v.card, v.column)
FIELDS(RunIbmJob, v.index, v.node, v.move)
FIELDS(ColdStart, v.node)
FIELDS(ChooseIbmOperator, v.choice)
FIELDS(UseEffect, v.card, v.node, v.move)
FIELDS(OrderBattleEffects, v.first)
FIELDS(ChooseBattleEffects, v.cards)
FIELDS(ChooseRestoreNode, v.from)
FIELDS(CommitCode, v.card)
FIELDS(Distribute, v.node, v.sources)
FIELDS(CleanInstall, v.node, v.sources)
FIELDS(TrainMaintainer, v.card)
FIELDS(GnuSyncAction, v.node, v.kind)
FIELDS(CopyleftResponse, v.card)
FIELDS(TrimRepo, v.cards)
FIELDS(OrderGnuResponses, v.first)
FIELDS(WormRefresh, v.modules)
FIELDS(WormMove, v.to, v.hop)
FIELDS(WormScan)
FIELDS(RunSubroutine, v.index, v.draw)
FIELDS(ChooseWormDamage, v.modules)
FIELDS(WormAid, v.payment, v.card, v.take)
FIELDS(WormRepair, v.module)
FIELDS(WormSteal)
FIELDS(WormSalvage, v.card)
FIELDS(WormHideout, v.modules)
FIELDS(WormTerminate, v.target)
FIELDS(WormTrim, v.modules)
FIELDS(WormInstigate, v.attacker, v.defender)
FIELDS(WormBrick)
FIELDS(WormImprovise, v.subroutine, v.draw, v.module, v.cost_slot)
FIELDS(WormJump, v.to)
FIELDS(WormCon, v.subroutine, v.draw, v.modules)
FIELDS(WormDuel, v.victim, v.module)
FIELDS(WormCoerce, v.card, v.type)
FIELDS(WormBattleResponse, v.accept)
FIELDS(ChooseHostModule, v.type)
FIELDS(VirusRun, v.kind, v.card, v.node)
FIELDS(VirusRaid, v.source, v.move, v.battle)
FIELDS(VirusConvert, v.node)
FIELDS(VirusReplace, v.node, v.slot)
FIELDS(OpenLink, v.from, v.to, v.card)
FIELDS(KeepStartingHand, v.cards)
FIELDS(PlaceLandmark, v.node)
FIELDS(UseLandmark, v.kind, v.cards, v.target)
FIELDS(ChooseStorageHub, v.place)
FIELDS(OrderStorageHub, v.first)
FIELDS(ChooseEffectCards, v.effect, v.cards)
FIELDS(ExchangeGift, v.card)
FIELDS(SelectInitEffect, v.card)
FIELDS(CompiledCardTrade, v.gift, v.take)
FIELDS(CompileWithChoice, v.compile, v.choice)
FIELDS(HijackProcess, v.effect, v.payment, v.node)
FIELDS(UseWorker, v.worker, v.payment, v.action)
FIELDS(ChooseAggressiveExecution, v.payment, v.effects)
FIELDS(SelectBeforeRoll, v.card)
FIELDS(ResolveWatchdog, v.payment)
FIELDS(ResolveDeployment, v.move)
FIELDS(PlayExceptionHandler, v.payment)
FIELDS(UseDynamicLinking, v.effect, v.module, v.action)
FIELDS(OrchestrateBattle, v.payment, v.node, v.attacker)
FIELDS(BatchMove, v.move)
FIELDS(ResolveRetryAttack, v.retry)
FIELDS(ResolveMovementEffect, v.card, v.move)
FIELDS(StartTargetedBattle, v.node, v.defender)
FIELDS(TakeMonopoly, v.card, v.payment)
FIELDS(ActivateMonopoly, v.card, v.partner)
FIELDS(ClaimMonopoly, v.card, v.activate)
FIELDS(DraftFaction, v.faction)
FIELDS(TargetedAction, v.target, v.action)
#undef FIELDS

template <bool Reading> class RecordStream {
public:
  using Stream = std::conditional_t<Reading, std::istream, std::ostream>;
  explicit RecordStream(Stream &stream, bool modifiers = true)
      : stream_(stream), modifiers_(modifiers) {
  }

  bool value(PlayedCommand &play) {
    return value(play.actor) && value(play.command) &&
           (!modifiers_ || value(play.modifiers));
  }

  template <typename A, typename B> bool value(std::pair<A, B> &pair) {
    return value(pair.first) && value(pair.second);
  }

  template <typename T>
    requires requires(T &item) { fields(item); }
  bool value(T &item) {
    return std::apply([&](auto &...entry) { return (value(entry) && ...); },
                      fields(item));
  }

  template <std::integral T> bool value(T &item) {
    if (++values_ > max_values)
      return false;
    if constexpr (Reading) {
      std::string token;
      stream_.width(24);
      if (!(stream_ >> token))
        return false;
      std::uint64_t number{};
      const auto end = token.data() + token.size();
      const auto [last, error] = std::from_chars(token.data(), end, number);
      if (error != std::errc{} || last != end ||
          number > static_cast<std::uint64_t>(std::numeric_limits<T>::max()))
        return false;
      item = static_cast<T>(number);
      return true;
    } else {
      return static_cast<bool>(stream_ << static_cast<std::uint64_t>(item)
                                       << ' ');
    }
  }

  template <typename T>
    requires std::is_enum_v<T>
  bool value(T &item) {
    auto number = static_cast<std::underlying_type_t<T>>(item);
    if (!value(number))
      return false;
    if constexpr (Reading)
      item = static_cast<T>(number);
    return true;
  }

  template <typename T> bool value(std::optional<T> &option) {
    bool present = option.has_value();
    if (!value(present))
      return false;
    if constexpr (Reading) {
      if (present)
        option.emplace();
      else
        option.reset();
    }
    return !present || value(*option);
  }

  template <typename T, std::size_t Size>
  bool value(std::array<T, Size> &items) {
    for (auto &item : items) {
      if (!value(item))
        return false;
    }
    return true;
  }

  template <typename T> bool value(std::vector<T> &items) {
    auto size = items.size();
    if (!value(size) || size > max_vector_size)
      return false;
    if constexpr (Reading) {
      items.clear();
      for (std::size_t index = 0; index < size; ++index) {
        T item{};
        if (!value(item))
          return false;
        items.push_back(std::move(item));
      }
    } else {
      for (auto &item : items) {
        if (!value(item))
          return false;
      }
    }
    return true;
  }

  template <typename... T> bool value(std::variant<T...> &choice) {
    auto index = choice.index();
    if (!value(index))
      return false;
    if constexpr (Reading)
      return read_variant(choice, index, std::index_sequence_for<T...>{});
    else
      return std::visit([&](auto &item) { return value(item); }, choice);
  }

private:
  template <std::size_t... Indices, typename Variant>
  bool read_variant(Variant &choice, std::size_t index,
                    std::index_sequence<Indices...>) {
    return ((index == Indices && value(choice.template emplace<Indices>())) ||
            ...);
  }

  Stream &stream_;
  bool modifiers_;
  std::size_t values_ = 0;
};

}  // namespace

bool write_match_record(std::ostream &output, MatchRecord record) {
  if (record.factions && record.draft)
    return false;
  output << (record.worm_pack != WormPack::base   ? worm_magic
             : record.relocate_preplaced_landmark ? relocation_magic
             : record.draft                       ? draft_magic
             : record.factions                    ? roster_magic
                                                  : magic)
         << '\n';
  RecordStream<false> archive(output);
  if (!archive.value(record) || !archive.value(record.landmarks))
    return false;
  if (record.worm_pack != WormPack::base) {
    if (!archive.value(record.factions) || !archive.value(record.draft) ||
        !archive.value(record.relocate_preplaced_landmark) ||
        !archive.value(record.worm_pack))
      return false;
  } else if (record.relocate_preplaced_landmark) {
    if (!archive.value(record.factions) || !archive.value(record.draft))
      return false;
  } else if ((record.factions && !archive.value(*record.factions)) ||
             (record.draft && !archive.value(*record.draft))) {
    return false;
  }
  return static_cast<bool>(output << '\n');
}

std::optional<MatchRecord> read_match_record(std::istream &input) {
  std::string header;
  input.width(24);
  if (!(input >> header) ||
      (header != worm_magic && header != relocation_magic &&
       header != draft_magic && header != roster_magic && header != magic &&
       header != landmark_magic && header != old_magic))
    return std::nullopt;
  MatchRecord record{};
  record.relocate_preplaced_landmark = header == relocation_magic;
  RecordStream<true> archive(
      input, header == worm_magic || record.relocate_preplaced_landmark ||
                 header == draft_magic || header == roster_magic ||
                 header == magic);
  if (!archive.value(record) ||
      (header != old_magic && !archive.value(record.landmarks)) ||
      (header == roster_magic && !archive.value(record.factions.emplace())) ||
      (header == draft_magic && !archive.value(record.draft.emplace())) ||
      (header == relocation_magic &&
       (!archive.value(record.factions) || !archive.value(record.draft))) ||
      (header == worm_magic &&
       (!archive.value(record.factions) || !archive.value(record.draft) ||
        !archive.value(record.relocate_preplaced_landmark) ||
        !archive.value(record.worm_pack))))
    return std::nullopt;
  input >> std::ws;
  if (!input.eof() || input.bad())
    return std::nullopt;
  return record;
}

}  // namespace sudo_game
