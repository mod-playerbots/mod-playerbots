/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TKStrategy.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "TKHelpers.h"
#include "TKMultipliers.h"

using namespace TkHelpers;
using namespace EncounterHelpers;

void RaidTempestKeepStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // Shared
    triggers.push_back(new TriggerNode("tempest keep no encounter in progress",
        { NextAction("tempest keep reset encounter states", ACTION_EMERGENCY + 10),
          NextAction("kael'thas sunstrider announce class roles", ACTION_EMERGENCY + 8) }));

    triggers.push_back(new TriggerNode("tempest keep stuck falling",
        { NextAction("tempest keep clear stale falling flag", ACTION_EMERGENCY + 10) }));

    triggers.push_back(new TriggerNode("tempest keep class roles should be assigned",
        { NextAction("tempest keep assign class roles", ACTION_EMERGENCY + 9) }));

    triggers.push_back(new TriggerNode("tempest keep shaman should protect against fear",
        { NextAction("set tremor totem", ACTION_RAID + 1),
          NextAction("tempest keep set tremor totem", ACTION_RAID) }));

    // Trash
    triggers.push_back(new TriggerNode("crimson hand centurion casting arcane flurry",
        { NextAction("crimson hand centurion cast polymorph", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("bloodwarder marshal casting whirlwind",
        { NextAction("bloodwarder marshal run away from whirlwind", ACTION_EMERGENCY + 1) }));

    // Al'ar <Phoenix God>
    triggers.push_back(new TriggerNode("al'ar hunter should misdirect",
        { NextAction("al'ar misdirect boss to main tank", ACTION_EMERGENCY + 1) }));

    triggers.push_back(new TriggerNode("al'ar flies between platforms",
        { NextAction("al'ar boss tanks move between platforms", ACTION_RAID),
          NextAction("al'ar melee dps move between platforms", ACTION_RAID),
          NextAction("al'ar ranged and ember tank move under platforms", ACTION_RAID + 3) }));

    triggers.push_back(new TriggerNode("al'ar embers should be tanked",
        { NextAction("al'ar assist tanks pick up embers", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("al'ar should assign non-tank target",
        { NextAction("al'ar assign non-tank target", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("al'ar incoming flame quills",
        { NextAction("al'ar jump from platform", ACTION_EMERGENCY + 7) }));

    triggers.push_back(new TriggerNode("al'ar rising from the ashes",
        { NextAction("al'ar move away from rebirth", ACTION_EMERGENCY + 7) }));

    triggers.push_back(new TriggerNode("al'ar in phase 2",
        { NextAction("al'ar swap tanks on boss", ACTION_EMERGENCY + 2),
          NextAction("al'ar avoid flame patches and dive bombs", ACTION_EMERGENCY + 1) }));

    triggers.push_back(new TriggerNode("al'ar should manage phase tracker",
        { NextAction("al'ar manage phase tracker", ACTION_EMERGENCY + 10) }));

    // Void Reaver
    triggers.push_back(new TriggerNode("void reaver should be tanked",
        { NextAction("void reaver tanks position boss", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("void reaver knock away pulls aggro to non-tanks",
        { NextAction("void reaver use aggro dump ability", ACTION_EMERGENCY + 6) }));

    triggers.push_back(new TriggerNode("void reaver ranged should stand back",
        { NextAction("void reaver ranged back off and spread", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("void reaver arcane orb is incoming",
        { NextAction("void reaver avoid arcane orb", ACTION_EMERGENCY + 4) }));

    // High Astromancer Solarian
    triggers.push_back(new TriggerNode("high astromancer solarian should be tanked",
        { NextAction("high astromancer solarian main tank pick up boss", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("high astromancer solarian bot has wrath of the astromancer",
        { NextAction("high astromancer solarian move away from group", ACTION_EMERGENCY + 6) }));

    triggers.push_back(new TriggerNode("high astromancer solarian solarium priests spawned",
        { NextAction("high astromancer solarian target solarium priests", ACTION_RAID + 1) }));

    // Kael'thas Sunstrider <Lord of the Blood Elves>
    triggers.push_back(new TriggerNode("kael'thas sunstrider should wait for thaladred to approach",
        { NextAction("kael'thas sunstrider move to approach waiting position", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider should wait for next enemy",
        { NextAction(
            "kael'thas sunstrider move to next enemy waiting position", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider bear tank should shift",
        { NextAction("dire bear form", ACTION_EMERGENCY + 7) }));

    // Below the legendary weapon looting, so that bots loot their weapons before they wait.
    triggers.push_back(new TriggerNode("kael'thas sunstrider should wait for thaladred to revive",
        { NextAction(
            "kael'thas sunstrider move to revival waiting position", ACTION_NORMAL - 1.0f) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider chased by thaladred",
        { NextAction("kael'thas sunstrider kite thaladred", ACTION_EMERGENCY + 6) }));

    // Below kiting, so that the bot is already running when it uses its speed boost.
    triggers.push_back(new TriggerNode("kael'thas sunstrider thaladred is closing in",
        { NextAction("kael'thas sunstrider use speed boost", ACTION_EMERGENCY + 5) }));

    triggers.push_back(new TriggerNode(
        "kael'thas sunstrider ranged should stand clear of thaladred",
        { NextAction("kael'thas sunstrider ranged move away from thaladred", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode(
        "kael'thas sunstrider sanguinar or telonicus should be tanked",
        { NextAction("kael'thas sunstrider melee tanks position advisors", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider capernian should be tanked by warlock",
        { NextAction("kael'thas sunstrider warlock tank position capernian", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider should stand back from capernian",
        { NextAction(
            "kael'thas sunstrider spread and move away from capernian", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider should hold phase 3 positions",
        { NextAction("kael'thas sunstrider handle advisor roles in phase 3", ACTION_RAID + 1) }));

    // Lower than any standard heal so this action runs only if all default heals failed.
    triggers.push_back(new TriggerNode("kael'thas sunstrider assigned tank should be healed",
        { NextAction("kael'thas sunstrider heal assigned tank", ACTION_LIGHT_HEAL - 1.0f) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider should assign advisor dps priority",
        { NextAction("kael'thas sunstrider assign advisor dps priority", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider should manage advisor dps timer",
        { NextAction("kael'thas sunstrider manage advisor dps timer", ACTION_EMERGENCY + 10) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider legendary weapons are alive",
        { NextAction("kael'thas sunstrider assign legendary weapon dps priority", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider devastation should be tanked",
        { NextAction("kael'thas sunstrider move devastation away", ACTION_EMERGENCY + 1) }));

    // This priority is 42, to be above reach melee and the charges, which go up to 40 and could
    // pull bots back to a weapon that is still alive.
    triggers.push_back(new TriggerNode("kael'thas sunstrider legendary weapons should be looted",
        { NextAction("kael'thas sunstrider loot legendary weapons", ACTION_MOVE + 12) }));

    // Above looting, so that bots equip their first weapon before they go to loot a second one.
    triggers.push_back(new TriggerNode("kael'thas sunstrider legendary weapon should be equipped",
        { NextAction("kael'thas sunstrider equip legendary weapons", ACTION_MOVE + 13) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider legendary weapon should be used",
        { NextAction("kael'thas sunstrider use legendary weapons", ACTION_EMERGENCY + 6) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider hunter should make nether spikes",
        { NextAction("kael'thas sunstrider use legendary weapons", ACTION_EMERGENCY + 6) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider legendary weapons were lost",
        { NextAction("kael'thas sunstrider reequip gear", ACTION_EMERGENCY + 11) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider should record pull",
        { NextAction("kael'thas sunstrider record pull", ACTION_EMERGENCY + 10) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider assist tank pull hold is active",
        { NextAction("kael'thas sunstrider assist tank select boss", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider flame strike is near",
        { NextAction("kael'thas sunstrider avoid flame strike", ACTION_EMERGENCY + 8) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider has entered the fight",
        { NextAction("kael'thas sunstrider tanks position boss", ACTION_RAID),
          NextAction("kael'thas sunstrider assign final phase target", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider raid member is mind controlled",
        { NextAction("kael'thas sunstrider break mind control", ACTION_EMERGENCY + 1) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider in gravity lapse phase",
        { NextAction("kael'thas sunstrider spread out in midair", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("kael'thas sunstrider should manage pet aggression",
        { NextAction("kael'thas sunstrider set pet stance", ACTION_RAID + 3) }));
}

void RaidTempestKeepStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    // Shared
    multipliers.push_back(new TempestKeepDelayDpsCooldownsMultiplier(botAI));
    multipliers.push_back(new TempestKeepPreserveTremorTotemMultiplier(botAI));

    // Trash
    multipliers.push_back(new BloodwarderMarshalAvoidWhirlwindMultiplier(botAI));

    // Al'ar <Phoenix God>
    multipliers.push_back(new AlarSuppressGapClosersMultiplier(botAI));
    multipliers.push_back(new AlarControlMovementMultiplier(botAI));
    multipliers.push_back(new AlarDisableAssistTargetingMultiplier(botAI));
    multipliers.push_back(new AlarStayAwayFromRebirthMultiplier(botAI));
    multipliers.push_back(new AlarControlTauntingMultiplier(botAI));
    multipliers.push_back(new AlarDisableTotemsBelowPlatformsMultiplier(botAI));
    multipliers.push_back(new AlarDisablePaladinTankHealingMultiplier(botAI));

    // Void Reaver
    multipliers.push_back(new VoidReaverMaintainPositionsMultiplier(botAI));

    // High Astromancer Solarian
    multipliers.push_back(new HighAstromancerSolarianDisableMeleeTargetingMultiplier(botAI));
    multipliers.push_back(new HighAstromancerSolarianWrathStayAwayMultiplier(botAI));

    // Kael'thas Sunstrider <Lord of the Blood Elves>
    multipliers.push_back(new KaelthasSunstriderHoldDpsMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderWaitForThaladredToApproachMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderKiteThaladredMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderSaveSpeedBoostsMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderControlMisdirectionMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderDisableWarlockTankSoulshatterMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderKeepDistanceFromCapernianMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderKeepMeleeOffCapernianMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderManageWeaponTankingMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderSuppressEquipUpgradeMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderManageAssistTargetingMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderDisableNonHealerHealingMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderKeepBearTanksInFormMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderDisableDisperseAndTankFaceMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderStayAtWaitingPositionMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderPrepareForPhase3Multiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderSuppressAssistTankPullThreatMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderSuppressAdvisorTankAoeThreatMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderDisableUselessTauntsMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderStaySpreadDuringGravityLapseMultiplier(botAI));
    multipliers.push_back(new KaelthasSunstriderHoldMeleeNearHazardsMultiplier(botAI));
}

namespace
{

// In Al'ar phase 1, the primary ember tank stays off Al'ar so that it is ready for each Ember.
void AppendAlarEmberTankExclusion(Player* bot, GuidSet& exclusions)
{
    Unit* alar = GetTkBoss(bot, TkBosses::DATA_ALAR);
    if (alar && !IsAlarInPhase2(alar->GetInstanceId()) && IsPrimaryEmberTank(bot))
        exclusions.insert(alar->GetGUID());
}

// The main tank holds Devastation, so assist tanks ignore it until it is the last weapon alive. If
// the main tank dies, they can pick it up.
void AppendDevastationAssistTankExclusion(PlayerbotAI* botAI, GuidSet& exclusions)
{
    Player* bot = botAI->GetBot();
    uint32 const phase = GetKaelthasTkPhase(GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER));
    if (phase != PHASE_WEAPONS && phase != PHASE_TRANSITION)
        return;

    // GetGroupMainTank returns only a living main tank.
    if (!PlayerbotAI::IsAssistTank(bot) || !GetGroupMainTank(bot))
        return;

    Unit* axe = GetLegendaryWeapon(botAI, Id(TkNpcs::NPC_DEVASTATION));
    if (!axe)
        return;

    for (LegendaryWeapon const& weapon : LEGENDARY_WEAPONS)
    {
        if (weapon.npc != TkNpcs::NPC_DEVASTATION && GetLegendaryWeapon(botAI, Id(weapon.npc)))
        {
            exclusions.insert(axe->GetGUID());
            return;
        }
    }
}

} // end anonymous namespace

void RaidTempestKeepStrategy::AppendTargetExclusions(
    GuidSet& exclusions, TargetValueExclusionType /*type*/)
{
    AppendAlarEmberTankExclusion(botAI->GetBot(), exclusions);
    AppendDevastationAssistTankExclusion(botAI, exclusions);
}
