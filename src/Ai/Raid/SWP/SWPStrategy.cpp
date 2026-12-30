/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPStrategy.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "SWPEncounter_Felmyst.h"
#include "SWPEncounter_KJ.h"
#include "SWPEncounter_Muru.h"
#include "SWPEncounter_Twins.h"
#include "SWPMultipliers.h"
#include "SWPShared.h"
#include <optional>

using namespace SwpHelpers;
using namespace EncounterHelpers;

void RaidSwpStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // Shared
    triggers.push_back(new TriggerNode("sunwell no encounter in progress",
        { NextAction("sunwell reset encounter states", ACTION_EMERGENCY + 10),
          NextAction("eredar twins announce class roles", ACTION_EMERGENCY + 8),
          NextAction("kil'jaeden announce dragon orb user", ACTION_EMERGENCY + 8) }));

    triggers.push_back(new TriggerNode("sunwell class roles should be assigned",
        { NextAction("sunwell assign class roles", ACTION_EMERGENCY + 9) }));

    triggers.push_back(new TriggerNode("sunwell aura to remove",
        { NextAction("sunwell remove aura", ACTION_EMERGENCY) }));

    // Trash
    triggers.push_back(new TriggerNode("volatile fiend self destructs when near",
        { NextAction("volatile fiend intercept", ACTION_EMERGENCY + 1),
          NextAction("volatile fiend move away", ACTION_EMERGENCY + 1) }));

    triggers.push_back(new TriggerNode("apocalypse guard protected by infernal defense",
        { NextAction("apocalypse guard attack with holy magic", ACTION_RAID) }));

    // Kalecgos
    triggers.push_back(new TriggerNode("kalecgos should communicate boss health",
        { NextAction("kalecgos announce boss health", ACTION_RAID + 5) }));

    triggers.push_back(new TriggerNode("kalecgos hunter should misdirect",
        { NextAction("kalecgos misdirect to main tank", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("kalecgos requires tank rotation",
        { NextAction("kalecgos surface tank position dragon", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kalecgos spectral rift is open",
        { NextAction("kalecgos enter spectral rift", ACTION_EMERGENCY + 1) }));

    triggers.push_back(new TriggerNode("kalecgos ranged should spread on surface",
        { NextAction("kalecgos spread ranged", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kalecgos too many arcane buffet stacks",
        { NextAction("kalecgos remove arcane buffet", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("kalecgos tank in spectral realm",
        { NextAction("kalecgos sathrovarr tank stand with kalec", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kalecgos should manage raid assignments",
        { NextAction("kalecgos update raid assignments", ACTION_EMERGENCY + 8) }));

    triggers.push_back(new TriggerNode("kalecgos dps hold is active",
        { NextAction("kalecgos stop attacking for hold", ACTION_EMERGENCY + 2),
          NextAction("kalecgos select target for hold", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kalecgos assist tank pull hold is active",
        { NextAction("kalecgos assist tank select boss", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kalecgos should manage pet aggression",
        { NextAction("kalecgos set pet stance", ACTION_RAID + 4) }));

    // Brutallus
    triggers.push_back(new TriggerNode("brutallus hunter should misdirect",
        { NextAction("brutallus misdirect to main tank", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("brutallus should be tanked by two",
        { NextAction("brutallus tanks position and swap", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("brutallus melee should stand in place",
        { NextAction("brutallus position melee at rear center", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("brutallus ranged should soak meteor slash",
        { NextAction("brutallus position ranged in two groups", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("brutallus burn on non-tank",
        { NextAction("brutallus remove burn", ACTION_EMERGENCY + 2),
          NextAction("brutallus isolate burn", ACTION_EMERGENCY + 1) }));

    triggers.push_back(new TriggerNode("brutallus is enraged",
        { NextAction("evasion", ACTION_EMERGENCY + 10) }));

    // Felmyst
    triggers.push_back(new TriggerNode("felmyst hunter should misdirect",
        { NextAction("felmyst misdirect to main tank", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("felmyst ground phase should be tanked",
        { NextAction("felmyst tanks position boss on ground", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("felmyst ranged should position to dispel and flee",
        { NextAction("felmyst ranged stack in three groups", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("felmyst melee should stay together",
        { NextAction("felmyst melee stack behind boss", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("felmyst encapsulate on mage or paladin",
        { NextAction("felmyst remove encapsulate", ACTION_EMERGENCY + 7) }));

    triggers.push_back(new TriggerNode("felmyst encapsulate targeting rogue",
        { NextAction("vanish", ACTION_EMERGENCY + 7) }));

    triggers.push_back(new TriggerNode("felmyst near encapsulated player",
        { NextAction("felmyst run away from encapsulated player", ACTION_EMERGENCY + 7) }));

    triggers.push_back(new TriggerNode("felmyst player has gas nova",
        { NextAction("felmyst mass dispel gas nova", ACTION_EMERGENCY + 6),
          NextAction("felmyst move into mass dispel reach", ACTION_EMERGENCY + 5) }));

    triggers.push_back(new TriggerNode("felmyst takeoff is near",
        { NextAction("felmyst move to air group position", ACTION_EMERGENCY + 1) }));

    triggers.push_back(new TriggerNode("felmyst air phase has started",
        { NextAction("felmyst move to air group position", ACTION_EMERGENCY + 1) }));

    triggers.push_back(new TriggerNode("felmyst should avoid demonic vapor trails",
        { NextAction("felmyst avoid demonic vapor", ACTION_EMERGENCY + 2) }));

    triggers.push_back(new TriggerNode("felmyst targeted by demonic vapor",
        { NextAction("felmyst kite demonic vapor", ACTION_EMERGENCY + 10) }));

    triggers.push_back(new TriggerNode("felmyst fog of corruption is active",
        { NextAction("felmyst cc unyielding dead", ACTION_EMERGENCY + 11),
          NextAction("felmyst move to safe fog lane", ACTION_EMERGENCY + 10) }));

    triggers.push_back(new TriggerNode("felmyst melee cannot reach flying boss",
        { NextAction("felmyst melee clear target", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("felmyst player is charmed by fog",
        { NextAction("felmyst kill charmed player", ACTION_EMERGENCY + 9) }));

    triggers.push_back(new TriggerNode("felmyst should hold dps while landing",
        { NextAction("felmyst manage landing dps timer", ACTION_EMERGENCY + 8) }));

    triggers.push_back(new TriggerNode("felmyst landing dps hold is active",
        { NextAction("felmyst stop attacking for landing", ACTION_EMERGENCY + 2),
          NextAction("felmyst select target for hold", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("felmyst should manage pet aggression",
        { NextAction("felmyst set pet stance", ACTION_RAID + 4) }));

    // Eredar Twins
    triggers.push_back(new TriggerNode("eredar twins should leave balcony",
        { NextAction("eredar twins jump from balcony", ACTION_EMERGENCY + 1) }));

    triggers.push_back(new TriggerNode("eredar twins hunter should misdirect",
        { NextAction("eredar twins misdirect to tanks", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("eredar twins sacrolash should be tanked",
        { NextAction("eredar twins position sacrolash tanks", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("eredar twins alythess should be tanked",
        { NextAction("eredar twins alythess tank move out of blaze", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("eredar twins ranged should stack on balcony",
        { NextAction("eredar twins ranged stack at balcony edge", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("eredar twins only alythess remains",
        { NextAction("eredar twins stack behind alythess", ACTION_RAID + 4) }));

    triggers.push_back(new TriggerNode("eredar twins alythess targets non-tank",
        { NextAction("eredar twins step aside from stack", ACTION_EMERGENCY + 2) }));

    triggers.push_back(new TriggerNode("eredar twins too many flame touched stacks",
        { NextAction("eredar twins remove flame sear", ACTION_RAID + 3) }));

    triggers.push_back(new TriggerNode("eredar twins should hold dps at start",
        { NextAction("eredar twins start dps hold timer", ACTION_EMERGENCY + 8) }));

    triggers.push_back(new TriggerNode("eredar twins should focus attacks",
        { NextAction("eredar twins dps prioritize sacrolash", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("eredar twins should manage pet aggression",
        { NextAction("eredar twins set pet stance", ACTION_RAID + 4) }));

    triggers.push_back(new TriggerNode("eredar twins conflagration targeting rogue",
        { NextAction("vanish", ACTION_EMERGENCY + 11) }));

    triggers.push_back(new TriggerNode("eredar twins active conflagration target",
        { NextAction(
            "eredar twins conflagration target move from group", ACTION_EMERGENCY + 10) }));

    triggers.push_back(new TriggerNode("eredar twins conflagration target is stunned",
        { NextAction("eredar twins dispel conflagration target", ACTION_EMERGENCY + 11) }));

    // M'uru
    triggers.push_back(new TriggerNode("m'uru hunter should misdirect",
        { NextAction("m'uru misdirect enemy to tank", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("m'uru entropius should be tanked",
        { NextAction("m'uru main tank pick up entropius", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("m'uru tank is attacking held m'uru",
        { NextAction("m'uru tank stop attacking m'uru", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("m'uru tank has nothing to tank while m'uru is held",
        { NextAction("m'uru tank select m'uru", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("m'uru ranged should stack or spread",
        { NextAction("m'uru position ranged by phase", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("m'uru should hold dps on entropius",
        { NextAction("m'uru start entropius dps hold timer", ACTION_EMERGENCY + 8) }));

    triggers.push_back(new TriggerNode("m'uru should assign dps priority",
        { NextAction("m'uru assign dps priority", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("m'uru void sentinel should be tanked",
        { NextAction("m'uru tanks move sentinel to safe position", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("m'uru entrance should be guarded",
        { NextAction("m'uru second assist tank guard ranged", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("m'uru dark fiends spawned",
        { NextAction("m'uru kill dark fiends with dispel", ACTION_EMERGENCY + 10) }));

    triggers.push_back(new TriggerNode("m'uru darkness is active",
        { NextAction("m'uru melee flee the darkness", ACTION_EMERGENCY + 8) }));

    triggers.push_back(new TriggerNode("m'uru berserker has flurry",
        { NextAction("m'uru cast stun on berserker", ACTION_RAID + 3) }));

    triggers.push_back(new TriggerNode("m'uru berserker can be disarmed",
        { NextAction("m'uru disarm berserker", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("m'uru fury mage casting fel fireball",
        { NextAction("m'uru interrupt fel fireball", ACTION_EMERGENCY + 1) }));

    triggers.push_back(new TriggerNode("m'uru fury mage has spell fury",
        { NextAction("m'uru cast spellsteal on spell fury", ACTION_EMERGENCY + 7) }));

    triggers.push_back(new TriggerNode("m'uru void spawn available for enslave",
        { NextAction("m'uru warlock enslave void spawn", ACTION_RAID + 5) }));

    triggers.push_back(new TriggerNode("m'uru warlock has enslaved void spawn",
        { NextAction("m'uru void spawn cast shadow bolt volley", ACTION_RAID + 4) }));

    triggers.push_back(new TriggerNode("m'uru void zone is near",
        { NextAction("m'uru move clear of void zones and fiends", ACTION_EMERGENCY + 9) }));

    triggers.push_back(new TriggerNode("m'uru dark fiend is near",
        { NextAction("m'uru move clear of void zones and fiends", ACTION_EMERGENCY + 9) }));

    triggers.push_back(new TriggerNode("m'uru the singularity is near",
        { NextAction("m'uru escape the singularity", ACTION_EMERGENCY + 7) }));

    triggers.push_back(new TriggerNode("m'uru should manage pet aggression",
        { NextAction("m'uru set pet stance", ACTION_RAID + 4) }));

    triggers.push_back(new TriggerNode("m'uru pet should switch target",
        { NextAction("m'uru command pet target", ACTION_RAID + 3) }));

    // Kil'jaeden <The Deceiver>
    triggers.push_back(new TriggerNode("kil'jaeden hands of the deceiver are active",
        { NextAction("kil'jaeden control hands of the deceiver", ACTION_EMERGENCY),
          NextAction("kil'jaeden mark hand of the deceiver", ACTION_RAID + 1),
          NextAction("kil'jaeden move holy paladin into stun range", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kil'jaeden hands should be tanked separately",
        { NextAction("kil'jaeden tank assigned hand", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kil'jaeden hunter should misdirect",
        { NextAction("kil'jaeden misdirect hand to tank", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("kil'jaeden should hold dps at start",
        { NextAction("kil'jaeden start dps hold timer", ACTION_EMERGENCY + 8) }));

    triggers.push_back(new TriggerNode("kil'jaeden dps hold is active",
        { NextAction("kil'jaeden select target for hold", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kil'jaeden should be tanked",
        { NextAction("kil'jaeden pick up sinister reflection", ACTION_RAID + 1),
          NextAction("kil'jaeden position and move tanks", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kil'jaeden melee should split into two groups",
        { NextAction("kil'jaeden position melee and avoid armageddons", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kil'jaeden ranged should keep formation",
        { NextAction("kil'jaeden position ranged and avoid armageddons", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("kil'jaeden fire bloom on immunity class",
        { NextAction("kil'jaeden remove fire bloom", ACTION_EMERGENCY + 11) }));

    triggers.push_back(new TriggerNode("kil'jaeden casting darkness of a thousand souls",
        { NextAction("kil'jaeden stack for shield of the blue", ACTION_EMERGENCY + 10) }));

    triggers.push_back(new TriggerNode("kil'jaeden dragon orb is active",
        { NextAction("kil'jaeden use dragon orb", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("kil'jaeden bot controls dragon",
        { NextAction("kil'jaeden dragon buff and protect raid", ACTION_RAID + 3) }));

    triggers.push_back(new TriggerNode("kil'jaeden stale root after dragon",
        { NextAction("kil'jaeden release stale root", ACTION_EMERGENCY + 10) }));
}

void RaidSwpStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    // Shared
    multipliers.push_back(new SunwellNoDrinkingInEncounterMultiplier(botAI));
    multipliers.push_back(new SunwellControlMisdirectionMultiplier(botAI));
    multipliers.push_back(new SunwellDelayDpsCooldownsMultiplier(botAI));
    multipliers.push_back(new SunwellSaveCloakOfShadowsMultiplier(botAI));

    // Trash
    multipliers.push_back(new VolatileFiendRestrictApproachMultiplier(botAI));

    // Kalecgos
    multipliers.push_back(new KalecgosWaitToDecurseMultiplier(botAI));
    multipliers.push_back(new KalecgosControlMovementMultiplier(botAI));
    multipliers.push_back(new KalecgosRestrictTauntMultiplier(botAI));
    multipliers.push_back(new KalecgosSuppressAssistTankPullThreatMultiplier(botAI));
    multipliers.push_back(new KalecgosEnterSpectralRiftMultiplier(botAI));
    multipliers.push_back(new KalecgosHoldDpsMultiplier(botAI));

    // Brutallus
    multipliers.push_back(new BrutallusControlMovementMultiplier(botAI));
    multipliers.push_back(new BrutallusNoKillingSpreeWhenNearbyBurnMultiplier(botAI));
    multipliers.push_back(new BrutallusRestrictTauntMultiplier(botAI));
    multipliers.push_back(new BrutallusNoRebirthWhileBurningMultiplier(botAI));

    // Felmyst
    multipliers.push_back(new FelmystControlMovementMultiplier(botAI));
    multipliers.push_back(new FelmystWaitForLandingDpsMultiplier(botAI));
    multipliers.push_back(new FelmystHoldGroundPositionsMultiplier(botAI));
    multipliers.push_back(new FelmystPrioritizeDemonicVaporAvoidanceMultiplier(botAI));
    multipliers.push_back(new FelmystPrioritizeFogAvoidanceMultiplier(botAI));
    multipliers.push_back(new FelmystFocusAttacksOnCharmedPlayerMultiplier(botAI));
    multipliers.push_back(new FelmystDisableDotsOnAddsMultiplier(botAI));

    // Eredar Twins
    multipliers.push_back(new EredarTwinsDisableDefaultTargetingMultiplier(botAI));
    multipliers.push_back(new EredarTwinsHoldDpsAtStartMultiplier(botAI));
    multipliers.push_back(new EredarTwinsControlThreatMultiplier(botAI));
    multipliers.push_back(new EredarTwinsControlMovementMultiplier(botAI));
    multipliers.push_back(new EredarTwinsIsolateConflagrationMultiplier(botAI));

    // M'uru
    multipliers.push_back(new MuruDisableDefaultTargetingMultiplier(botAI));
    multipliers.push_back(new MuruControlMovementMultiplier(botAI));
    multipliers.push_back(new MuruHoldDpsOnEntropiusMultiplier(botAI));
    multipliers.push_back(new MuruHoldDpsOnMuruMultiplier(botAI));
    multipliers.push_back(new MuruLetMagesStealSpellFuryMultiplier(botAI));
    multipliers.push_back(new MuruHoldCombatThroughTransitionMultiplier(botAI));

    // Kil'jaeden <The Deceiver>
    multipliers.push_back(new KiljaedenSingleTargetHandsMultiplier(botAI));
    multipliers.push_back(new KiljaedenHandsControlThreatMultiplier(botAI));
    multipliers.push_back(new KiljaedenDisableMainTankAssistMultiplier(botAI));
    multipliers.push_back(new KiljaedenHoldDpsAtStartMultiplier(botAI));
    multipliers.push_back(new KiljaedenControlMovementMultiplier(botAI));
    multipliers.push_back(new KiljaedenPrioritizeDarknessProtectionMultiplier(botAI));
    multipliers.push_back(new KiljaedenControlDragonMultiplier(botAI));
}

namespace
{

void AppendVolatileFiendMeleeDpsExclusions(
    PlayerbotAI* botAI, AiObjectContext* context, GuidSet& exclusions)
{
    Player* bot = botAI->GetBot();
    if (PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsTank(bot))
        return;

    for (auto const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (guid.GetEntry() == Id(SwpNpcs::NPC_VOLATILE_FIEND))
            exclusions.insert(guid);
    }
}

void AppendApocalypseGuardInfernalDefenseExclusions(
    PlayerbotAI* botAI, AiObjectContext* context, GuidSet& exclusions)
{
    Player* bot = botAI->GetBot();
    uint8 const botClass = bot->getClass();

    if (PlayerbotAI::IsTank(bot) || botClass == CLASS_PALADIN || botClass == CLASS_PRIEST)
        return;

    for (auto const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_APOCALYPSE_GUARD))
            continue;

        Unit* attacker = botAI->GetUnit(guid);
        if (attacker && attacker->HasAura(Id(SwpSpells::SPELL_INFERNAL_DEFENSE)))
            exclusions.insert(guid);
    }
}

void AppendFelmystAirPhaseMeleeExclusions(Player* bot, GuidSet& exclusions)
{
    if (!PlayerbotAI::IsMelee(bot))
        return;

    Unit* felmyst = GetSwpBoss(bot, SwpBosses::DATA_FELMYST);
    if (felmyst && IsFelmystAirPhaseTargetSuppressed(felmyst))
        exclusions.insert(felmyst->GetGUID());
}

// Ranged can still hit Felmyst after takeoff until she flies away to start the fog phase after the
// second vapor ends. Without this exclusion, ranged will swap to AoEing Unyielding Dead when they
// spawn after the first vapor ends. It is fine if Unyielding Dead are still up when the fog phase
// begins, so DPS during the vapor phase is better spent on Felmyst.
void AppendFelmystTakeoffRangedExclusions(
    PlayerbotAI* botAI, AiObjectContext* context, GuidSet& exclusions)
{
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsRanged(bot))
        return;

    Unit* felmyst = GetSwpBoss(bot, SwpBosses::DATA_FELMYST);
    if (!IsFelmystTakeoffFocusActive(felmyst) || !IsWithinStandardSpellRange(botAI, felmyst))
        return;

    for (auto const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (guid.GetEntry() == Id(SwpNpcs::NPC_UNYIELDING_DEAD))
            exclusions.insert(guid);
    }
}

// Dark Fiends can be killed only by dispels.
void AppendMuruDarkFiendExclusions(AiObjectContext* context, GuidSet& exclusions)
{
    for (auto const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (guid.GetEntry() == Id(SwpNpcs::NPC_DARK_FIEND))
            exclusions.insert(guid);
    }
}

void AppendMuruTankExclusions(
    PlayerbotAI* botAI, AiObjectContext* context, GuidSet& exclusions)
{
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsTank(bot))
        return;

    Unit* muru = GetSwpBoss(bot, SwpBosses::DATA_MURU);
    if (!muru || !IsMuruPhaseActive(muru))
        return;

    bool const isMuruExcluded = IsMuruDarknessActive(muru) || IsMuruHeldForBot(botAI, muru);
    ObjectGuid const muruGuid = muru->GetGUID();

    // Void Spawns have weak melee and mostly spam AoE, so tanks ignore them unless there is nothing
    // else to attack, in which case they go contribute DPS (except for the second assist tank, who
    // always ignores them and instead guards the entrance if only Void Spawns are up).
    GuidVector voidSpawns;
    bool hasOtherTarget = PlayerbotAI::IsAssistTankOfIndex(bot, 1, true);
    for (auto const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        Unit* attacker = botAI->GetUnit(guid);
        if (!attacker)
            continue;

        // A Void Sentinel held by a tank is ignored by other tanks.
        if (attacker->GetEntry() == Id(SwpNpcs::NPC_VOID_SENTINEL))
        {
            if (IsMuruVoidSentinelTankedByOther(bot, attacker))
                exclusions.insert(guid);
            else
                hasOtherTarget = true;
            continue;
        }

        if (isMuruExcluded && guid == muruGuid)
        {
            exclusions.insert(guid);
            continue;
        }

        if (attacker->GetExactDist2d(MURU_STACK_POSITION) > MURU_MAX_TARGET_DISTANCE_FROM_STACK)
        {
            exclusions.insert(guid);
            continue;
        }

        if (attacker->GetEntry() == Id(SwpNpcs::NPC_VOID_SPAWN))
            voidSpawns.push_back(guid);
        else if (!exclusions.contains(guid))
            hasOtherTarget = true;
    }

    if (hasOtherTarget)
        exclusions.insert(voidSpawns.begin(), voidSpawns.end());
}

// If there are 3 tanks, a tank attacks only its assigned Hand while that Hand is alive.
void AppendKiljaedenHandTankExclusions(
    PlayerbotAI* botAI, AiObjectContext* context, GuidSet& exclusions)
{
    if (!PlayerbotAI::IsTank(botAI->GetBot()))
        return;

    Unit* tankedHand = GetKiljaedenTankedHand(botAI);
    if (!tankedHand)
        return;

    ObjectGuid const tankedHandGuid = tankedHand->GetGUID();
    for (auto const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (guid != tankedHandGuid && guid.GetEntry() == Id(SwpNpcs::NPC_HAND_OF_THE_DECEIVER))
            exclusions.insert(guid);
    }
}

// Ranged need to stay in formation due to Fire Bloom and Armageddons, so they cannot try to reach
// Shield Orbs that are out of range. Melee cannot reach Shield Orbs at all, so they also skip them.
void AppendKiljaedenShieldOrbExclusions(
    PlayerbotAI* botAI, AiObjectContext* context, GuidSet& exclusions)
{
    Player* bot = botAI->GetBot();
    bool const isMelee = PlayerbotAI::IsMelee(bot);
    float const standardSpellRange = isMelee ? 0.0f : GetStandardSpellRange(botAI);

    for (auto const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_SHIELD_ORB))
            continue;

        if (isMelee)
        {
            exclusions.insert(guid);
            continue;
        }

        Unit* attacker = botAI->GetUnit(guid);
        if (attacker && !IsWithinStandardSpellRange(bot, attacker, standardSpellRange))
            exclusions.insert(guid);
    }
}

// With one exception, non-tanks do not attack Reflections they cannot hit from where they stand,
// since they need to stay in formation. Demo Locks in Metamorphosis are the sole exception to take
// advantage of their insane AoE damage. However, they (and melee) skip Reflections within 10 yd of
// Kil'jaeden's center, or if reaching them would require crossing his Knockback.
void AppendKiljaedenReflectionExclusions(
    PlayerbotAI* botAI, AiObjectContext* context, GuidSet& exclusions)
{
    Player* bot = botAI->GetBot();
    if (PlayerbotAI::IsTank(bot))
        return;

    bool const isMetamorphosis = bot->getClass() == CLASS_WARLOCK &&
        bot->HasAura(Id(SwpSpells::SPELL_METAMORPHOSIS));
    bool const isMelee = PlayerbotAI::IsMelee(bot);
    float const standardSpellRange =
        isMetamorphosis || isMelee ? 0.0f : GetStandardSpellRange(botAI);

    for (auto const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_SINISTER_REFLECTION))
            continue;

        Unit* attacker = botAI->GetUnit(guid);
        if (!attacker)
            continue;

        bool isExcluded = false;
        if (isMetamorphosis)
            isExcluded = IsMeleeBlockedByKiljaedenKnockback(*bot, *attacker);
        else if (isMelee)
        {
            isExcluded = IsMeleeBlockedByKiljaedenKnockback(*bot, *attacker) ||
                !bot->IsWithinMeleeRange(attacker);
        }
        else
            isExcluded = !IsWithinStandardSpellRange(bot, attacker, standardSpellRange);

        if (isExcluded)
            exclusions.insert(guid);
    }
}

} // end anonymous namespace

void RaidSwpStrategy::AppendTargetExclusions(
    GuidSet& exclusions, TargetValueExclusionType /*type*/)
{
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != MAP_THE_SUNWELL)
        return;

    AiObjectContext* context = botAI->GetAiObjectContext();
    std::optional<uint32> const bossId = GetBossInProgress(bot, MAP_THE_SUNWELL);
    if (!bossId)
    {
        AppendVolatileFiendMeleeDpsExclusions(botAI, context, exclusions);
        AppendApocalypseGuardInfernalDefenseExclusions(botAI, context, exclusions);
        return;
    }

    switch (static_cast<SwpBosses>(*bossId))
    {
        case SwpBosses::DATA_FELMYST:
        {
            AppendFelmystAirPhaseMeleeExclusions(bot, exclusions);
            AppendFelmystTakeoffRangedExclusions(botAI, context, exclusions);
            break;
        }
        case SwpBosses::DATA_MURU:
        {
            AppendMuruDarkFiendExclusions(context, exclusions);
            AppendMuruTankExclusions(botAI, context, exclusions);
            break;
        }
        case SwpBosses::DATA_KILJAEDEN:
        {
            AppendKiljaedenHandTankExclusions(botAI, context, exclusions);
            AppendKiljaedenShieldOrbExclusions(botAI, context, exclusions);
            AppendKiljaedenReflectionExclusions(botAI, context, exclusions);
            break;
        }
        default:
            break;
    }
}
