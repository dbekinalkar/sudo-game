#include "commands.hpp"

#include <algorithm>
#include <sstream>

namespace sudo_game {
namespace {

std::size_t seat_number(Seat seat) {
  return seat_index(seat) + 1;
}

std::string waiting_for(Seat seat) {
  return "Waiting for seat " + std::to_string(seat_number(seat)) + ".";
}

}  // namespace

std::string available_commands(const PlayerView &view) {
  const auto only = [&](Seat seat, std::string commands) {
    return view.viewer == seat ? commands : waiting_for(seat);
  };
  const auto faction =
      view.standard ? view.standard->faction_for(view.viewer) : std::nullopt;
  if (view.winner)
    return "Match complete.";
  if (view.landmark_setup) {
    const auto [placer, kind] = *view.landmark_setup;
    return only(placer, "Place " + std::string(landmark_name(kind)) +
                            " with place-landmark NODE");
  }
  if (view.draft && !view.draft->pending_placement) {
    std::string choices = "draft FACTION";
    for (const auto &card : view.draft->pool) {
      choices += "  |  " + std::string(faction_name(card.faction));
      if (card.worm_profile)
        choices +=
            " (" + std::string(worm_profile_name(*card.worm_profile)) + ")";
      if (card.locked)
        choices += " locked";
    }
    return only(view.draft->seat, choices);
  }
  if (view.standard && view.standard->waiting) {
    const auto seat = *view.standard->waiting;
    switch (view.standard->faction_for(seat).value()) {
    case Faction::microsoft:
      return only(seat, "setup-microsoft HQ LICENSE BUILD UPDATE");
    case Faction::ibm:
      return only(seat, "setup-ibm NODE compiler|provisioning|strike|salvage");
    case Faction::gnu:
      return only(seat, "setup-gnu");
    case Faction::worm_two:
    case Faction::worm: {
      std::string choices;
      const auto profiles =
          view.draft ? std::vector{*view.draft->pending_placement->worm_profile}
                     : worm_profiles(view.worm_pack);
      for (const auto profile : profiles) {
        if (std::ranges::any_of(view.worms, [&](const auto &worm) {
              return worm && worm->setup && worm->setup->profile == profile;
            }))
          continue;
        if (!choices.empty())
          choices += '|';
        choices += worm_profile_name(profile);
      }
      return only(seat, "setup-worm " + choices + " REGION");
    }
    case Faction::virus:
      return only(seat, "setup-virus NODE Compute|Storage|Network");
    case Faction::bears:
      return only(seat,
                  "setup-bears PROFILE REGION PROFILE REGION PROFILE REGION");
    case Faction::crowdstrike:
      return only(seat, "setup-crowdstrike HOME POST");
    case Faction::spacex:
      return only(seat, "setup-spacex NODE");
    case Faction::scale:
      return only(seat, "setup-scale HOME EDGE_NODE");
    case Faction::swarm:
      return only(seat, "setup-swarm NODE");
    case Faction::botnet:
      return only(seat,
                  view.draft
                      ? "setup-botnet COMPUTE STORAGE NETWORK HOMELAND PAYLOAD"
                      : "setup-botnet COMPUTE STORAGE NETWORK");
    case Faction::att:
      return only(seat, "setup-att NODE NODE NODE NODE DATA TRANSIT LEASE");
    case Faction::aws:
      return only(seat, view.draft ? "setup-aws HOME [EXTRA_NODE ...]"
                                   : "setup-aws NODE");
    case Faction::count:
      break;
    }
  }
  if (view.starting_hands_ready) {
    return (*view.starting_hands_ready)[seat_index(view.viewer)]
               ? "Waiting for the remaining seats to select starting hands."
               : "keep CARD_ID CARD_ID CARD_ID";
  }
  if (view.bears) {
    const auto &bears = *view.bears;
    const auto owner = view.standard->seat_for(Faction::bears).value();
    const auto regions = [&](std::string line,
                             std::span<const RegionId> choices) {
      for (const auto region : choices)
        line += " | " + std::string(view.map.location_name(region));
      return line;
    };
    if (bears.choosing_battle_ability)
      return only(owner, "Cell ability | bears ability use|pass");
    if (bears.disperse_responder)
      return only(
          *bears.disperse_responder,
          regions("Disperse | bears disperse REGION", bears.disperse_regions));
    if (!bears.capture_regions.empty())
      return only(owner, regions("Capture | bears capture REGION",
                                 bears.capture_regions));
    if (bears.release)
      return only(*bears.release, "Asset recovery | bears release NODE|pass");
  }
  if (view.crowdstrike && view.crowdstrike->exception)
    return only(*view.standard->seat_for(Faction::crowdstrike),
                "Exception | crowd respond pass|store|COUNT");
  if (view.defense_support) {
    const auto &choice = *view.defense_support;
    return only(choice.defender,
                "support-losses CROWDSTRIKE_COUNT ORBITAL_COUNT" +
                    std::string(" | Hits ") + std::to_string(choice.hits) +
                    " | CrowdStrike " + std::to_string(choice.crowdstrike) +
                    " | Orbital " + std::to_string(choice.orbital));
  }
  if (view.scale && view.scale->bounty_responder)
    return only(*view.scale->bounty_responder, "Bounty | scale bounty REGION");
  if (view.swarm_fault_responder)
    return only(*view.swarm_fault_responder,
                "Fault Tolerance | swarm fault [NODE ...]");
  if (view.exchange_giver)
    return only(*view.exchange_giver, "Peer-to-Peer Exchange | gift CARD_ID");
  if (view.aws && !view.aws->outage.empty()) {
    std::string choices = "aws-outage SERVICE_INDEX | Eligible";
    for (const auto service : view.aws->outage) {
      const auto index = static_cast<std::size_t>(service);
      choices += " " + std::to_string(index + 1) + " " +
                 std::string(aws_catalog[index].name);
    }
    return only(view.standard->seat_for(Faction::aws).value(), choices);
  }
  if (view.storage_hub) {
    const auto &hub = *view.storage_hub;
    if (!hub.responder)
      return only(view.active, "Storage Hub | storage-order SEAT");
    return only(*hub.responder, "storage-hub  |  pass");
  }
  if (view.gnu && !view.gnu->response_choices.empty()) {
    if (view.gnu->response_choices.size() > 1)
      return only(view.active,
                  "gnu-order restore|copyleft|repo (choices in view)");
    if (view.gnu->response_choices.front() == GnuResponse::repo)
      return only(view.standard->seat_for(Faction::gnu).value(),
                  "trim-repo CARD_ID ... (number in view)");
    if (view.gnu->response_choices.front() == GnuResponse::copyleft)
      return only(view.gnu->copyleft_actor.value(),
                  "Copyleft at " +
                      std::string(view.map.node(*view.gnu->copyleft).name) +
                      "  |  copyleft CARD_ID  |  copyleft reveal");
  }
  if (view.worm_battle) {
    const auto &choice = *view.worm_battle;
    return only(choice.responder, choice.ability == WormBattleAbility::protector
                                      ? "Protector | worm-battle yes|no"
                                      : "Swift Strike | worm-battle yes|no");
  }
  if (view.host_module)
    return only(view.host_module->responder,
                "Abandoned host | host MODULE_ID|pass");
  if (view.worm_damage_responder)
    return only(*view.worm_damage_responder,
                "worm-damage INDEX ... (module indices in view)");
  if (view.before_roll) {
    const auto &prompt = *view.before_roll;
    if (prompt.selected) {
      const auto [card, owner] = *prompt.selected;
      const auto effect = card_by_id(card).effect->effect;
      return only(owner,
                  effect == Effect::watchdog
                      ? "Watchdog | watchdog return|PAYMENT_ID"
                      : "Rapid Deployment | deploy FROM TO COUNT | pass");
    }
    std::string commands = "pre-roll CARD_ID";
    for (const auto &option : prompt.pending)
      commands += "  |  " + std::to_string(option.card) + " " +
                  std::string(card_by_id(option.card).face.name);
    return only(view.active, commands);
  }
  if (view.battle_effects) {
    const auto &prompt = *view.battle_effects;
    std::ostringstream choices;
    choices << view.map.node(prompt.node).name << " rolled " << prompt.rolls[0]
            << '/' << prompt.rolls[1] << "  |  ";
    if (!prompt.responder)
      return only(view.active, choices.str() + "effect-order SEAT");
    choices << (prompt.aggressive == prompt.responder
                    ? "aggressive return|PAYMENT_ID [OTHER_EFFECT_ID ...] ("
                    : "pass  |  effects CARD_ID ... (");
    for (const auto id : prompt.available[seat_index(*prompt.responder)])
      choices << ' ' << id;
    choices << " )";
    return only(*prompt.responder, choices.str());
  }
  if (view.casualties)
    return only(view.casualties->victim,
                "casualties PIECE ... (labels in view)");
  if (view.restore)
    return only(view.standard->seat_for(Faction::microsoft).value(),
                "Restore from " +
                    std::string(view.map.node(view.restore->from).name) +
                    "  |  pass  |  restore CARD_ID");
  if (!view.restore_order.empty())
    return only(view.active, "restore-next NODE (choices in view)");
  if (view.battle)
    return only(view.battle->responder(),
                "Battle at " +
                    std::string(view.map.node(view.battle->node).name) +
                    "  |  pass  |  interrupt CARD_ID" +
                    (view.battle->exception_handler_available
                         ? "  |  exception spend|PAYMENT_ID"
                         : ""));
  if (view.retry_attack)
    return only(view.retry_attack->attacker,
                "Retry Attack | retry-attack | pass");
  if (view.movement_effect) {
    const auto &prompt = *view.movement_effect;
    std::string commands;
    for (const auto card : prompt.cards) {
      if (card_by_id(card).effect->effect == Effect::follow_up_execution)
        commands += "follow-up " + std::to_string(card) + "  |  ";
      else
        commands +=
            "pipeline " + std::to_string(card) +
            (worm_faction(faction) ? " worm NODE  |  " : " FROM TO COUNT  |  ");
    }
    return only(prompt.actor, commands + "pass");
  }
  if (view.viewer != view.active)
    return waiting_for(view.active);
  if (!view.turn)
    return "move FROM TO COUNT  |  battle NODE [DEFENDER_SEAT]  |  compile "
           "CARD_ID NODE ...\n"
           "draw  |  discard CARD_ID  |  end";
  if (view.turn->phase_offer) {
    switch (*view.turn->phase_offer) {
    case Effect::spectrum_allocation:
      return "Spectrum Allocation | spectrum Compute|Storage|Network";
    case Effect::privilege_claim:
      return "Privilege Claim | claim-monopoly CARD_ID [activate]";
    case Effect::build_automation:
      return "Build Automation | compile CARD_ID [at NODE | trade GIFT_ID "
             "TAKE_ID]\n"
             "end to reveal if you cannot compile";
    case Effect::remote_orchestration:
      return "Remote Orchestration | orchestrate PAYMENT_ID NODE "
             "ATTACKER_SEAT\n"
             "end if no battle is possible";
    case Effect::batch_processing:
      return worm_faction(faction) ? "Batch Processing | batch worm NODE"
                                   : "Batch Processing | batch FROM TO COUNT";
    case Effect::data_synchronization:
    case Effect::free_trial:
      return "use CARD_ID  |  end to pass";
    case Effect::zero_day:
    case Effect::data_broker:
      return "effect-cards EFFECT_ID CARD_ID ...  |  end to pass";
    case Effect::interrupt_handler:
      return "discard-pile  |  effect-cards EFFECT_ID INTERRUPT_ID  |  end";
    case Effect::cron_job:
      return "use CARD_ID NODE  |  end to pass";
    default:
      return "use CARD_ID FROM TO COUNT  |  end to pass";
    }
  }
  if (view.att && view.att->purchases_left) {
    const auto &carrier = *view.att;
    std::string prompt = "AT&T services (" +
                         std::to_string(*carrier.purchases_left) + " left)\n";
    prompt += "buy-att data CARD_ID (" + std::to_string(carrier.prices[0]) +
              ")  |  buy-att transit (" + std::to_string(carrier.prices[1]) +
              ")";
    if (worm_faction(faction)) {
      prompt += "  |  include WORM_MODULE_INDEX ... for payment";
      if (view.worm && view.worm->setup &&
          view.worm->setup->profile == WormProfile::jailor)
        prompt +=
            "\ncoerce CARD_ID MODULE_ID  |  use coerce as one payment index";
    } else
      prompt +=
          "  |  buy-att lease (" + std::to_string(carrier.prices[2]) + ")";
    return prompt + "  |  end to continue Init";
  }
  if (!view.onboard_suits.empty())
    return "Onboard | onboard CARD_ID NODE ...  |  end to continue Sync";
  if (view.downlink_card)
    return "Downlink | compile " + std::to_string(*view.downlink_card);
  if (faction == Faction::bears && view.bears) {
    const auto &bears = *view.bears;
    switch (view.turn->phase) {
    case Phase::init:
      return bears.active ? "end to begin Operations"
                          : "bears ready CELL_INDEX [REGION] (see view)";
    case Phase::run:
      if (bears.operation == BearsOperation::bootstrap)
        return "bears compile CARD_ID NODE ...  |  bears finish";
      if (bears.operation == BearsOperation::dash)
        return "bears move NODE|REGION OPERATORS  |  bears finish";
      if (bears.operation)
        return "bears battle [DEFENDER_SEAT [ESCAPE_REGION]]  |  bears move "
               "NODE|REGION OPERATORS";
      return "bears move NODE|REGION OPERATORS  |  bears battle "
             "[DEFENDER_SEAT]\n"
             "bears compile CARD_ID NODE ...  |  bears take SEAT MODULE_INDEX\n"
             "bears op dash|assault|skirmish|escape|mobilize|cache|bootstrap "
             "ARSENAL_INDEX ...  |  end";
    case Phase::sync:
      if (!bears.release_candidates.empty())
        return "bears release-seat SEAT";
      if (bears.sync == BearsSyncStep::recruit)
        return "bears recruit NODE CARD_ID  |  end to Reset";
      if (bears.sync == BearsSyncStep::reset)
        return "end to resolve Reset";
      return view.hand.size() > 5 ? "discard CARD_ID" : "end";
    }
  }
  if (faction == Faction::crowdstrike && view.crowdstrike) {
    const auto &crowd = *view.crowdstrike;
    switch (view.turn->phase) {
    case Phase::init:
      return "crowd move CARD_ID FROM TO COUNT  |  crowd recruit CARD_ID NODE\n"
             "crowd battle CARD_ID NODE [DEFENDER_SEAT]  |  crowd install "
             "CARD_ID NODE [RESERVES]  |  end";
    case Phase::run:
      return "Stand Down complete | end to begin Sync";
    case Phase::sync:
      switch (crowd.sync) {
      case CrowdSyncStep::review:
        return crowd.revealed.empty()
                   ? "end to begin Compile or Draw"
                   : "crowd review CARD_ID return|enforce NODE|release NODE "
                     "reserve|score|evict NODE DEST [DEFENDER]";
      case CrowdSyncStep::compile_or_draw:
        return "compile CARD_ID NODE ...  |  end";
      case CrowdSyncStep::secure:
        return "crowd secure [REMOVE_NODE ...]  |  end to keep all Endpoints";
      case CrowdSyncStep::cleanup:
        return view.hand.size() > 5 ? "discard CARD_ID" : "end";
      }
    }
  }
  if (faction == Faction::spacex && view.spacex) {
    const auto &space = *view.spacex;
    switch (view.turn->phase) {
    case Phase::init:
      if (space.init == SpaceXInitStep::compile)
        return "compile CARD_ID NODE ...  |  end";
      if (space.init == SpaceXInitStep::reinforce_or_reconnect)
        return "spacex reinforce  |  spacex reconnect [NODE ...]";
      return "end to begin Run";
    case Phase::run:
      if (space.deployment)
        return "spacex move FROM COUNT  |  spacex finish pass|station|battle "
               "[DEFENDER_SEAT]";
      return view.turn->actions_spent >= 3
                 ? "end to begin Sync"
                 : "spacex deploy NODE  |  spacex escalate NODE  |  end";
    case Phase::sync:
      if (space.sync == SpaceXSyncStep::retaliate) {
        if (space.retaliation_sites.empty())
          return "end to begin Uplink";
        std::string choices = "spacex retaliate NODE [DEFENDER_SEAT]";
        for (const auto site : space.retaliation_sites)
          choices += " | " + std::string(view.map.node(site).name);
        return choices;
      }
      if (space.sync == SpaceXSyncStep::uplink)
        return "spacex uplink CARD_ID [Compute|Storage|Network]  |  end to "
               "draw";
      return view.hand.size() > 5 ? "discard CARD_ID" : "end";
    }
  }
  if (faction == Faction::scale && view.scale) {
    const auto &scale = *view.scale;
    if (view.turn->phase == Phase::init) {
      switch (scale.init) {
      case ScaleInitStep::deploy:
        return "scale deploy NODE CENTER front|back  |  end to begin Pack";
      case ScaleInitStep::pack:
        return "scale pack CENTER  |  end to begin Recruit";
      case ScaleInitStep::recruit:
        return "scale recruit NODE CARD_ID  |  end to begin Run";
      }
    }
    if (view.turn->phase == Phase::sync) {
      if (scale.sync_drew)
        return view.hand.size() > 5 ? "discard CARD_ID" : "end";
      return scale.scheduled
                 ? "end to draw"
                 : "scale schedule CARD_ID move|extract|curate ...  |  "
                   "scale shift FROM_COLUMN TASK_INDEX TO_COLUMN  |  end";
    }
    if (!scale.workflow_column)
      return "compile CARD_ID NODE ...  |  end to begin Workflow";
    switch (*scale.workflow_column) {
    case ScaleColumn::move:
      return "scale move TASK FROM TO COUNT [SAMPLE ...]  |  end";
    case ScaleColumn::extract:
      return "scale extract TASK NODE [SAMPLE|- [DEFENDER_SEAT]]  |  end";
    case ScaleColumn::curate:
      return "scale move TASK FROM TO COUNT [SAMPLE ...]  |  scale curate TASK "
             "NODE SAMPLE ...  |  end";
    }
  }
  if (faction == Faction::swarm && view.swarm) {
    const auto &swarm = *view.swarm;
    if (swarm.loot)
      return "Loot | swarm take MODULE_INDEX (see market)";
    if (!swarm.pending_modules.empty())
      return "Rack full | swarm replace command|capacity [RACK_POSITION]";
    if (!swarm.growth_sites.empty()) {
      std::string choices = "Overload | swarm grow NODE";
      for (const auto node : swarm.growth_sites)
        choices += " " + std::string(view.map.node(node).name);
      return choices;
    }
    if (view.turn->phase == Phase::init) {
      if (!swarm.orchestrator)
        return "Failover | swarm failover NODE";
      if (swarm.choosing_objective) {
        std::string choices = "swarm objective INDEX";
        for (std::size_t i = 0; i < swarm_objectives.size(); ++i) {
          const auto module = swarm_objectives[i].module;
          if (static_cast<SwarmObjective>(i) != swarm.objective &&
              (!module || (std::ranges::find(swarm.command, *module) ==
                               swarm.command.end() &&
                           std::ranges::find(swarm.capacity, *module) ==
                               swarm.capacity.end())))
            choices += " | " + std::to_string(i + 1) + " " +
                       std::string(swarm_objectives[i].name);
        }
        return choices;
      }
      return swarm.objective == SwarmObjective::resource_allocation
                 ? "swarm allocate MODULE_INDEX ...  |  end"
                 : "end to begin Run";
    }
    if (view.turn->phase == Phase::sync) {
      if (swarm.sync_drew)
        return view.hand.size() > 5 ? "discard CARD_ID" : "end";
      return swarm.throughput_rolls
                 ? "swarm roll  |  swarm overload CARD_ID NODE  |  end to "
                   "score and draw"
                 : "swarm overload CARD_ID NODE  |  end to score and draw";
    }
    switch (swarm.step) {
    case SwarmRunStep::compile:
      return "swarm compile keep|score CARD_ID NODE ...  |  end";
    case SwarmRunStep::command:
      return "move FROM TO COUNT  |  swarm build CARD_ID NODE  |  "
             "swarm battle|loot NODE [DEFENDER_SEAT]  |  end";
    case SwarmRunStep::advance:
      return "swarm advance NODE PROCESS_COUNT  |  swarm battle|loot NODE "
             "[DEFENDER_SEAT]  |  "
             "swarm next to finish this Advance  |  end";
    }
  }
  if (faction == Faction::botnet && view.botnet) {
    const auto &botnet = *view.botnet;
    if (view.turn->phase == Phase::init) {
      switch (botnet.init) {
      case BotnetInitStep::compile:
        return "compile CARD_ID NODE ...  |  end to begin Flip";
      case BotnetInitStep::flip:
        return "botnet flip NODE  |  end to begin Recruit";
      case BotnetInitStep::recruit:
        return botnet.recruited
                   ? "end to begin Run"
                   : "botnet recruit CARD_ID [Compute|Storage|Network] [NODE "
                     "...]  |  end";
      }
    }
    if (view.turn->phase == Phase::sync) {
      if (botnet.sync_resolved)
        return view.hand.size() > 5 ? "discard CARD_ID" : "end";
      if (!botnet.overtime)
        return "botnet overtime to take one extra action  |  end to draw";
      if (view.turn->actions_spent)
        return "end to finish Overtime";
    } else if (view.turn->actions_spent >= 3) {
      return "end to begin Sync";
    }
    return "botnet plant NODE ddos|lockout|blackmail|phishing  |  botnet swap "
           "NODE NODE\n"
           "move FROM TO COUNT  |  battle NODE [DEFENDER_SEAT]  |  end";
  }
  if (faction == Faction::att && view.att) {
    switch (view.turn->phase) {
    case Phase::init:
      return "end to begin Run";
    case Phase::run:
      return "att move OWNER_SEAT FROM TO COUNT  |  att battle OWNER_SEAT NODE "
             "[DEFENDER_SEAT]\n"
             "att recruit OWNER_SEAT NODE  |  att exchange NODE  |  att draw "
             "OWNER_SEAT\n"
             "att compile|sell CARD_ID OWNER_SEAT:SUIT ...  |  end";
    case Phase::sync:
      return view.hand.size() > 5 ? "discard CARD_ID"
                                  : "att prices DATA TRANSIT LEASE  |  end";
    }
  }
  if (!view.turn->init_effects.empty()) {
    std::string commands = "init-order CARD_ID";
    for (const auto card : view.turn->init_effects)
      commands += "  |  " + std::to_string(card) + " " +
                  std::string(card_by_id(card).face.name);
    return commands;
  }
  if (faction == Faction::aws && view.aws) {
    switch (view.turn->phase) {
    case Phase::init:
      return "end to open Console";
    case Phase::run:
      if (view.aws->step == AwsRunStep::console) {
        if (view.turn->actions_spent >= view.turn->action_limit)
          return "end to advance to Managed Services";
        return "aws-build CARD_ID NODE data|billing  |  aws-recruit  |  "
               "aws-transfer NODE COUNT in|out\n"
               "aws-connect CARD_ID NODE COUNT [REPLACE_NODE]  |  "
               "move FROM TO COUNT  |  battle NODE [DEFENDER_SEAT]  |  end";
      }
      if (view.aws->step == AwsRunStep::services) {
        std::string actions;
        for (std::size_t i = 0; i < aws_catalog.size(); ++i) {
          if (!view.aws->enabled[i] || view.aws->used[i])
            continue;
          constexpr std::array<std::string_view, aws_catalog.size()> syntax{
              " build NODE CARD_ID data|billing",
              " battle NODE [DEFENDER_SEAT]",
              " move FROM TO COUNT | transfer NODE COUNT in|out",
              " move FROM TO COUNT | transfer NODE COUNT in|out | battle NODE "
              "[DEFENDER_SEAT]",
              " spend CARD_ID ...",
              " COPY_INDEX [COPIED_ACTION ...]",
              "",
              "",
              ""};
          actions += std::string(aws_catalog[i].name) + ": aws-service " +
                     std::to_string(i + 1) + std::string(syntax[i]) + "\n";
        }
        if (view.aws->follow_up) {
          const auto service = view.aws->follow_up->service;
          actions += "Optional second ECS action: aws-service " +
                     std::to_string(static_cast<std::size_t>(service) + 1) +
                     (service == AwsService::lambda ? " 4" : "") +
                     (view.aws->follow_up->battle
                          ? " again battle NODE [DEFENDER_SEAT]\n"
                          : " again move FROM TO COUNT | again transfer NODE "
                            "COUNT in|out\n");
        }
        return actions + "end to advance to Enable";
      }
      return "aws-enable SERVICE_INDEX CARD_ID ...  |  end";
    case Phase::sync:
      if (!view.aws->sync_drew)
        return "compile CARD_ID NODE ...  |  end to draw";
      return view.hand.size() > 5 ? "discard CARD_ID" : "end";
    }
  }
  if (view.turn->awaiting_licenses)
    return "licenses NODE ...";
  std::string compile = "compile CARD_ID NODE ...";
  for (const auto &card : view.hand) {
    if (!card.effect)
      continue;
    if (card.effect->effect == Effect::process_fork)
      compile +=
          "\ncompile " + std::to_string(card.id) + " NODE NODE at DESTINATION";
    if (card.effect->effect == Effect::package_theft)
      compile += "\ncompile " + std::to_string(card.id) +
                 " NODE trade GIFT_ID TAKE_ID";
  }
  std::string run_effects;
  if (view.turn->phase == Phase::run) {
    if (!view.available_monopolies.empty())
      run_effects += "take-monopoly CARD_ID PAYMENT_ID\n";
    const auto seat = seat_index(view.viewer);
    if (view.scores[seat] >= 10 && !view.active_monopolies[seat] &&
        std::ranges::any_of(view.hand, [](const Card &card) {
          return card.monopoly.has_value();
        })) {
      if (!worm_faction(faction))
        run_effects += "activate-monopoly CARD_ID\n";
      else if (view.turn_order.count == 4)
        run_effects += "activate-monopoly CARD_ID COALITION_SEAT\n";
    }
    for (const auto &card : view.play_areas[seat_index(view.viewer)]) {
      if (card.effect->effect == Effect::process_hijacking)
        run_effects +=
            "hijack " + std::to_string(card.id) + " PAYMENT_ID NODE\n";
      if (card.effect->effect == Effect::worker)
        run_effects += "worker " + std::to_string(card.id) +
                       " PAYMENT_ID move FROM TO COUNT | battle NODE\n";
      if (card.effect->effect == Effect::dynamic_linking &&
          !worm_faction(faction))
        run_effects += "link-module " + std::to_string(card.id) +
                       " MODULE_INDEX move FROM TO COUNT | battle NODE\n";
    }
  }
  if (faction == Faction::gnu) {
    switch (view.turn->phase) {
    case Phase::init:
      return "clean-install NODE SOURCE_ID SOURCE_ID  |  use CARD_ID\n"
             "distribute NODE SOURCE_ID ...  |  end";
    case Phase::run:
      return run_effects + compile +
             "  |  commit CARD_ID  |  train CARD_ID\n"
             "use CARD_ID [NODE]  |  end";
    case Phase::sync:
      if (!view.gnu->sync_drew) {
        if (view.turn->actions_spent >= view.gnu->maintainers)
          return "end to draw";
        return "move FROM TO COUNT  |  battle NODE [DEFENDER_SEAT]\n"
               "recruit NODE  |  organize NODE  |  end to draw";
      }
      break;
    }
  }
  if (worm_faction(faction)) {
    if (view.turn->phase == Phase::init) {
      if (view.worm->refresh_pending)
        return "refresh INDEX ... (module indices in view)";
      return view.worm->hopped ? "end" : "hop NODE|REGION  |  end";
    }
    if (view.turn->phase == Phase::run) {
      constexpr std::array specials{
          "steal",
          "salvage CARD_ID",
          "hideout [INDEX ...]",
          "instigate ATTACKER DEFENDER",
          "Protector during battle",
          "brick",
          "improvise SUBROUTINE score|draw MODULE_INDEX COST_SLOT",
          "jump NODE",
          "Swift Strike during battle",
          "con SUBROUTINE score|draw MODULE_INDEX MODULE_INDEX",
          "duel SEAT MODULE_INDEX",
          "coerce CARD_ID MODULE_ID"};
      const auto special =
          specials.at(static_cast<std::size_t>(view.worm->setup->profile));
      return run_effects +
             "worm-move NODE  |  scan  |  battle NODE [DEFENDER_SEAT]  |  "
             "terminate [PIECE]\n"
             "subroutine INDEX score|draw  |  aid INDEX CARD_ID "
             "[MODULE_ID]\n" +
             compile + "  |  repair INDEX  |  " + special + "  |  end";
    }
    if (view.worm->trim_required && view.hand.size() <= 5)
      return "trim-worm INDEX ... (module indices in view)";
  }
  if (faction == Faction::virus) {
    switch (view.turn->phase) {
    case Phase::init:
      return "raid NODE  |  raid FROM TO COUNT [battle]  |  convert NODE\n"
             "replace NODE SLOT  |  end";
    case Phase::run:
      return run_effects + "infect CARD_ID NODE  |  replicate CARD_ID NODE\n"
                           "virus-score CARD_ID  |  store CARD_ID  |  end";
    case Phase::sync:
      if (!view.virus->sync_drew)
        return compile + "  |  end to draw";
      break;
    }
  }
  if (view.turn->phase == Phase::sync)
    return view.hand.size() > 5 ? "discard CARD_ID (down to five)" : "end";
  if (faction == Faction::ibm && view.ibm_queue) {
    const auto &queue = *view.ibm_queue;
    if (queue.choosing_operator)
      return "operator NAME (choices in view)";
    if (view.turn->phase == Phase::init) {
      if (!queue.cold_start_nodes.empty() &&
          (queue.submitted || view.hand.empty()))
        return "cold-start NODE (choices in view)";
      return "submit CARD_ID recruit|move|battle|build  |  use CARD_ID  |  end";
    }
    if (queue.running)
      return run_effects +
             (queue.next_column
                  ? "job INDEX [NODE | FROM TO COUNT] (current column in jobs)"
                  : "end");
    return run_effects + compile +
           "  |  use CARD_ID [NODE]  |  end to start "
           "jobs";
  }
  if (view.turn->phase == Phase::init)
    return "use CARD_ID  |  end";
  if (view.turn->actions_spent >= view.turn->action_limit)
    return run_effects + "admin CARD_ID  |  use CARD_ID [NODE]  |  end";
  const auto start =
      view.turn->actions_spent == 0 && view.turn->action_limit == 3
          ? compile + "  |  "
          : std::string{};
  return run_effects + start +
         "use CARD_ID [NODE]  |  admin CARD_ID\n"
         "march FROM TO COUNT [FROM TO COUNT]  |  battle NODE [DEFENDER_SEAT]\n"
         "build TYPE NODE [PAYMENT ...]  |  issue CARD_ID NODE  |  roll-out  | "
         " end";
}

}  // namespace sudo_game
