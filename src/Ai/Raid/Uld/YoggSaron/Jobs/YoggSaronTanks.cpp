/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronTanks.h"
#include "ObjectAccessor.h"
#include "PartyMemberToResurrect.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "YoggSaronAreaTaunt.h"
#include "YoggSaronArmy.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronGaze.h"
#include "YoggSaronNova.h"
#include "YoggSaronPhase3.h"
#include "YoggSaronPile.h"
#include "YoggSaronSara.h"
#include "YoggSaronState.h"
#include "YoggSaronThreatGate.h"
#include <algorithm>
#include <limits>
#include <optional>
#include <tuple>

namespace UldYoggSaron
{
namespace
{
struct LooseGuardian
{
    Unit* guardian = nullptr;
    uint8 tier = 0;
    float distance = 0.0f;
    bool chain = false;
    bool onRaider = false;
};

struct HeldGuardian
{
    Unit* guardian = nullptr;
    float lead = 0.0f;
    float margin = 0.0f;
};

struct PileInSight
{
    std::vector<LooseGuardian> loose;
    std::vector<Unit*> inReach;
    std::vector<Unit*> atSpot;
};

bool IsDesignatedBotTank(Player* bot)
{
    if (PlayerbotAI::IsBotMainTank(bot))
        return true;

    if (!PlayerbotAI::IsTank(bot))
        return false;

    if (!bot->GetGroup())
        return true;

    for (Player* member : Raiders(bot))
        if (member->IsAlive() && IsYoggSaronBot(member) && PlayerbotAI::IsTank(member))
            return member == bot;

    return false;
}

std::vector<Unit*> GuardiansInSight(Player* bot)
{
    float const range = sPlayerbotAIConfig.SightDistance;
    std::vector<Unit*> seen;
    for (Creature* guardian : LivingAround(bot, {NPC_IMMORTAL_GUARDIAN, NPC_MARKED_IMMORTAL_GUARDIAN}, range))
        if (bot->IsWithinDistInMap(guardian, range) && IsYoggSaronHoldableGuardian(guardian) &&
            bot->IsWithinLOSInMap(guardian))
            seen.push_back(guardian);

    return seen;
}

bool IsLoose(Unit* guardian)
{
    Player* victim = HeldBy(guardian);
    return (!victim || !PlayerbotAI::IsTank(victim)) && !YoggSaronArmyHolds(guardian);
}

std::vector<Unit*> PileOn(Player* tank)
{
    std::vector<Unit*> pile;
    for (Unit* attacker : tank->getAttackers())
        if (attacker->GetVictim() == tank && IsYoggSaronHoldableGuardian(attacker))
            pile.push_back(attacker);

    return pile;
}

bool PileHolds(Player* bot, Unit* guardian)
{
    if (YoggSaronArmyHolds(guardian))
        return false;

    Player* victim = HeldBy(guardian);
    return !victim || victim == bot || !PlayerbotAI::IsTank(victim);
}

bool NearSpot(Unit* guardian, Position const& spot)
{
    return guardian->GetExactDist2d(spot) <= ULDUAR_YOGG_SARON_PHASE_3_MELEE_GUARDIAN_RANGE;
}

bool TauntFadesShort(Player* bot, Unit* guardian)
{
    if (YoggSaronBeaconDragging(bot))
        return false;

    Player* holder = HeldBy(guardian);
    if (!holder || holder == bot || !PlayerbotAI::IsTank(holder) || guardian->IsWithinMeleeRange(holder) ||
        bot->GetExactDist2d(guardian) > holder->GetExactDist2d(guardian) + ULDUAR_YOGG_SARON_PHASE_3_STACK_RADIUS)
        return false;

    int32 left = -1;
    for (AuraEffect const* taunt : guardian->GetAuraEffectsByType(SPELL_AURA_MOD_TAUNT))
        if (taunt->GetCasterGUID() == holder->GetGUID())
            left = std::max(left, taunt->GetBase()->GetDuration());

    return left >= 0 && left <= ULDUAR_YOGG_SARON_TAUNT_CHAIN_LEAD_MS;
}

bool DefenseInTime(Player* tank, Unit* guardian)
{
    Unit* victim = guardian->GetVictim();
    return !victim || tank->GetExactDist2d(guardian) <= ULDUAR_YOGG_SARON_TAUNT_RUN_YD ||
           victim->GetExactDist2d(guardian) <= ULDUAR_YOGG_SARON_PILE_SHARE_LAST_YD;
}

bool TauntReady(Player* tank, Unit* guardian)
{
    if (YoggSaronHelpless(tank) || (tank->getClass() == CLASS_PALADIN && !DefenseInTime(tank, guardian)))
        return false;

    auto const ready = [tank](uint32 spell)
    { return spell && tank->HasSpell(spell) && !tank->GetSpellHistory()->HasCooldown(spell); };
    if (ready(YoggSaronTauntSpellId(tank)))
        return true;

    Unit* victim = guardian->GetVictim();
    return tank->getClass() == CLASS_PALADIN && victim && victim != tank && ready(SPELL_PALADIN_RIGHTEOUS_DEFENSE) &&
           tank->IsWithinDistInMap(victim, ULDUAR_YOGG_SARON_RIGHTEOUS_DEFENSE_RANGE);
}

bool OtherTankHasLighterPile(Player* bot, Unit* guardian)
{
    Unit* victim = guardian->GetVictim();
    if (victim && victim->GetExactDist(guardian) <= ULDUAR_YOGG_SARON_PILE_SHARE_LAST_YD)
        return false;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    uint32 const mine = YoggSaronPileWeight(bot);
    return std::ranges::any_of(
        LivingTanks(bot),
        [&](Player* tank)
        {
            if (tank == bot || tank->GetHealthPct() < ULDUAR_YOGG_SARON_TANK_SWAP_PCT || !OnPlatformLevel(tank) ||
                YoggSaronBeaconBusy(tank) ||
                (state && state->tankSwap.from == tank->GetGUID() && YoggSaronTankSwapLive(bot, *state)) ||
                !TauntReady(tank, guardian))
                return false;

            uint32 const theirs = YoggSaronPileWeight(tank);
            return theirs < mine || (theirs == mine && tank->GetGUID() < bot->GetGUID());
        });
}

Player* SwapHolder(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (state && YoggSaronTankSwapLive(bot, *state))
        return state->tankSwap.to == bot->GetGUID() ? ObjectAccessor::GetPlayer(*bot, state->tankSwap.from) : nullptr;

    if (bot->GetHealthPct() < ULDUAR_YOGG_SARON_TANK_SWAP_TAKER_PCT || YoggSaronBeaconDragging(bot) ||
        YoggSaronBeaconReturning(bot))
        return nullptr;

    Player* holder = nullptr;
    uint32 heaviest = YoggSaronPileWeight(bot);
    for (Player* tank : LivingTanks(bot))
    {
        if (tank == bot || tank->GetHealthPct() >= ULDUAR_YOGG_SARON_TANK_SWAP_PCT ||
            YoggSaronGuardiansOn(tank) < ULDUAR_YOGG_SARON_TANK_SWAP_MIN_GUARDIANS)
            continue;

        if (uint32 const weight = YoggSaronPileWeight(tank); weight > heaviest)
        {
            holder = tank;
            heaviest = weight;
        }
    }

    return holder;
}

bool HoldsBackWhileLow(Player* bot)
{
    return bot->GetHealthPct() < ULDUAR_YOGG_SARON_TANK_SWAP_PCT &&
           std::ranges::any_of(LivingTanks(bot),
                               [bot](Player* tank)
                               {
                                   return tank != bot &&
                                          tank->GetHealthPct() >= ULDUAR_YOGG_SARON_TANK_SWAP_TAKER_PCT;
                               });
}

HeldGuardian ThreatOn(Player* tank, Unit* guardian)
{
    float highest = 0.0f;
    for (ThreatReference const* ref : guardian->GetThreatMgr().GetUnsortedThreatList())
    {
        Player* player = ref->GetVictim() ? ref->GetVictim()->ToPlayer() : nullptr;
        if (!player || !PlayerbotAI::IsTank(player))
            highest = std::max(highest, ref->GetThreat());
    }

    float const own = guardian->GetThreatMgr().GetThreat(tank);
    float const alone = own > 0.0f ? std::numeric_limits<float>::max() : 0.0f;
    return {guardian, highest > 0.0f ? own / highest : alone, YoggSaronThreatGate::Margin(own, highest)};
}

Unit* PileTarget(Player* bot, std::vector<Unit*> const& candidates, Unit* current)
{
    std::vector<float> const pile = YoggSaronPileBearings(bot);
    float const facing = bot->GetOrientation();
    Unit* pick = nullptr;
    int pickCovered = -1;
    for (Unit* candidate : candidates)
    {
        std::optional<YoggSaronPile::Facing> const best =
            YoggSaronPile::Best(pile, bot->GetAngle(candidate), std::nullopt, facing);
        int const covered = best ? best->covered : 0;
        if (covered > pickCovered || (covered == pickCovered && candidate == current))
        {
            pick = candidate;
            pickCovered = covered;
        }
    }

    return pick;
}

std::optional<float> TurnToPile(Player* bot)
{
    if (!PlayerbotAI::IsTank(bot) || !YoggSaronInPhase3(bot) || bot->isMoving() || YoggSaronBeaconDragging(bot) ||
        YoggSaronGazeActive(bot))
        return std::nullopt;

    std::vector<float> const pile = YoggSaronPileBearings(bot);
    if (pile.empty())
        return std::nullopt;

    Unit* target = CurrentTargetOf(bot);
    std::optional<float> targetBearing;
    if (target && target != bot && target->IsAlive())
        targetBearing = bot->GetAngle(target);

    float const facing = bot->GetOrientation();
    std::optional<YoggSaronPile::Facing> const best = YoggSaronPile::Best(pile, targetBearing, std::nullopt, facing);
    if (!best || best->covered <= YoggSaronPile::Covered(pile, facing))
        return std::nullopt;

    return Position::NormalizeOrientation(best->heading);
}

PileInSight LookAtPile(Player* bot, Position const& spot)
{
    PileInSight sight;
    for (Unit* guardian : GuardiansInSight(bot))
    {
        bool const loose = IsLoose(guardian);
        if (loose || TauntFadesShort(bot, guardian))
        {
            uint8 const tier = YoggSaronLooseGuardianTier(bot, guardian);
            sight.loose.push_back(
                {guardian, tier, bot->GetDistance(guardian), !loose, loose && HeldBy(guardian) && tier == 1});
        }

        if (!PileHolds(bot, guardian))
            continue;

        if (bot->IsWithinMeleeRange(guardian))
            sight.inReach.push_back(guardian);
        else if (NearSpot(guardian, spot))
            sight.atSpot.push_back(guardian);
    }

    std::ranges::sort(sight.loose, {},
                      [](LooseGuardian const& one)
                      { return std::make_tuple(one.tier, -one.guardian->GetHealthPct(), one.distance); });
    return sight;
}

bool TankTauntOn(Unit* guardian)
{
    return std::ranges::any_of(guardian->GetAuraEffectsByType(SPELL_AURA_MOD_TAUNT),
                               [](AuraEffect const* taunt)
                               {
                                   Unit* caster = taunt->GetCaster();
                                   Player* tank = caster ? caster->ToPlayer() : nullptr;
                                   return tank && PlayerbotAI::IsTank(tank);
                               });
}

bool Defend(Player* bot, Unit* guardian)
{
    Player* victim = HeldBy(guardian);
    return bot->getClass() == CLASS_PALADIN && victim && victim != bot && victim->IsAlive() &&
           !YoggSaronAreaTauntHolder(victim) && DefenseInTime(bot, guardian) &&
           AiOf(bot)->CastSpell("righteous defense", victim);
}

bool TauntLoose(Player* bot, std::vector<LooseGuardian> const& loose, bool raidersOnly)
{
    for (LooseGuardian const& one : loose)
    {
        if (raidersOnly && !one.onRaider)
            continue;

        if (!one.chain && (TankTauntOn(one.guardian) || (!raidersOnly && OtherTankHasLighterPile(bot, one.guardian))))
            continue;

        if (CastYoggSaronTaunt(bot, one.guardian) || (!one.chain && Defend(bot, one.guardian)))
            return true;
    }

    return false;
}

bool TakeFrom(Player* bot, Player* holder)
{
    if (bot->getClass() == CLASS_PALADIN && TryCast(bot, "righteous defense", holder))
        return true;

    std::vector<Unit*> const pile = PileOn(holder);
    auto const healthiest = std::ranges::max_element(pile, {}, [](Unit* one) { return one->GetHealthPct(); });
    return healthiest != pile.end() && CastYoggSaronTaunt(bot, *healthiest);
}

bool LeaveGuardian(YoggSaronFighter& hands, Player* bot, Unit* left)
{
    Unit* next = Lowest(PileOn(bot), [left](Unit* one) { return one != left; },
                        [bot](Unit* one) { return bot->GetExactDist2d(one); });
    if (Creature* yogg = next ? nullptr : LivingYogg(bot); yogg && bot->IsWithinMeleeRange(yogg))
        next = yogg;

    if (!next || !hands.Attack(next))
    {
        bot->AttackStop();
        ClearTarget(bot);
    }

    return true;
}

bool HoldPile(YoggSaronFighter& hands, Player* bot, Position const& spot, PileInSight const& sight, bool shedding)
{
    constexpr float switchLead = ULDUAR_YOGG_SARON_TANK_THREAT_SWITCH_LEAD;
    bool const reached = !sight.inReach.empty();
    Unit* const current = CurrentTargetOf(bot);

    std::vector<HeldGuardian> held;
    for (Unit* guardian : reached ? sight.inReach : sight.atSpot)
        held.push_back(ThreatOn(bot, guardian));

    HeldGuardian const* thin = nullptr;
    bool settling = false;
    for (HeldGuardian const& one : held)
    {
        if (one.guardian->GetVictim() != bot || !YoggSaronThreatGate::Thin(one.margin))
            continue;

        settling = settling || one.guardian == current;
        if (!thin || one.margin < thin->margin)
            thin = &one;
    }

    if (thin && reached && !shedding)
    {
        if (settling)
            return false;

        return hands.Attack(thin->guardian);
    }

    if (held.empty())
    {
        Creature* yogg = LivingYogg(bot);
        if (!IsYoggSaronHoldableGuardian(current) || PileHolds(bot, current) || !yogg ||
            !bot->IsWithinMeleeRange(yogg))
            return false;

        return hands.Attack(yogg);
    }

    HeldGuardian const& weakest = *std::ranges::min_element(held, {}, &HeldGuardian::lead);
    bool const currentHeld =
        IsYoggSaronHoldableGuardian(current) && PileHolds(bot, current) && NearSpot(current, spot);
    float const currentLead = currentHeld ? ThreatOn(bot, current).lead : 0.0f;
    bool const comfortable =
        reached && weakest.lead > switchLead && (!currentHeld || currentLead > switchLead);
    Unit* const hold = comfortable ? PileTarget(bot, sight.inReach, current) : weakest.guardian;
    if (current == hold ||
        (currentHeld && !comfortable && (currentLead <= switchLead || currentLead <= weakest.lead)))
        return false;

    return hands.Attack(hold);
}

bool ControlPhaseThree(YoggSaronFighter& hands, Player* bot)
{
    Unit* const aimed = CurrentTargetOf(bot);
    if (YoggSaronTankLeavesDraggedMark(bot, aimed))
        return LeaveGuardian(hands, bot, aimed);

    if (YoggSaronTankLeavesAreaTaunt(bot, aimed))
        return LeaveGuardian(hands, bot, aimed);

    Position const& spot = YoggSaronPileSpot(bot);
    PileInSight const sight = LookAtPile(bot, spot);

    Player* const holder = SwapHolder(bot);
    if (holder && holder->GetHealthPct() > ULDUAR_YOGG_SARON_TANK_SWAP_DEFER_PCT &&
        TauntLoose(bot, sight.loose, true))
        return true;

    if (holder && TakeFrom(bot, holder))
    {
        ClaimYoggSaronTankSwap(bot, holder);
        return true;
    }

    bool const shedding = YoggSaronTankShedding(bot);
    if (shedding ? bot->GetHealthPct() >= ULDUAR_YOGG_SARON_TANK_SWAP_TAKER_PCT &&
                       TauntLoose(bot, sight.loose, true)
                 : !HoldsBackWhileLow(bot) && TauntLoose(bot, sight.loose, false))
        return true;

    if (bot->GetDistance(spot) > ULDUAR_YOGG_SARON_PHASE_3_STACK_RADIUS && !SanityDue(bot))
        return hands.GoTo(YoggSaronBodyRoute(bot, spot));

    return HoldPile(hands, bot, spot, sight, shedding);
}

bool ControlPhaseOne(YoggSaronFighter& hands, Player* bot)
{
    if (!YoggSaronHandoverState(bot).clearing && EdgeFromMiddle(bot) > ULDUAR_YOGG_SARON_P1_CLOUD_FREE_RADIUS)
        return hands.GoTo(ULDUAR_YOGG_SARON_MIDDLE);

    if (Unit* guardian = YoggSaronPhase1TauntTarget(bot); guardian && CastYoggSaronTaunt(bot, guardian))
        return true;

    Unit* hold = YoggSaronPhase1StackTarget(bot);
    if (!hold || CurrentTargetOf(bot) == hold)
        return false;

    return hands.Attack(hold);
}

Player* LayOnHandsTarget(Player* bot)
{
    if (bot->getClass() != CLASS_PALADIN || !OnPlatformLevel(bot))
        return nullptr;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    auto const claimed = [&](Player* tank)
    {
        if (!state)
            return false;

        auto const claim = state->tankLohClaims.find(tank->GetGUID());
        return claim != state->tankLohClaims.end() && claim->second.first != bot->GetGUID() &&
               getMSTimeDiff(claim->second.second, getMSTime()) < ULDUAR_YOGG_SARON_TANK_LOH_CLAIM_MS;
    };

    return Lowest(
        LivingTanks(bot),
        [&](Player* tank)
        {
            return tank->GetHealthPct() < ULDUAR_YOGG_SARON_TANK_LOH_PCT &&
                   bot->IsWithinDistInMap(tank, ULDUAR_YOGG_SARON_TANK_LOH_RANGE) && !claimed(tank) &&
                   AiOf(bot)->CanCastSpell("lay on hands", tank);
        },
        [](Player* tank) { return tank->GetHealthPct(); });
}

Player* VigilanceTarget(Player* bot)
{
    if (bot->getClass() != CLASS_WARRIOR || !PlayerbotAI::IsTank(bot) || !bot->HasSpell(SPELL_WARRIOR_VIGILANCE) ||
        !YoggSaronInPhase3(bot))
        return nullptr;

    std::vector<Player*> const tanks = LivingTanks(bot);
    if (std::ranges::any_of(tanks, [bot](Player* tank)
                            { return tank != bot && tank->HasAura(SPELL_WARRIOR_VIGILANCE, bot->GetGUID()); }))
        return nullptr;

    return Lowest(
        tanks,
        [bot](Player* tank)
        {
            return tank != bot && !tank->HasAura(SPELL_WARRIOR_VIGILANCE) &&
                   bot->IsWithinDistInMap(tank, ULDUAR_YOGG_SARON_VIGILANCE_RANGE) &&
                   AiOf(bot)->CanCastSpell("vigilance", tank);
        },
        [](Player* tank) { return -static_cast<int32>(tank->getAttackers().size()); });
}

bool RebirthAffordable(Player* bot, SpellInfo const* rebirth)
{
    for (uint32 const form : {SPELL_DRUID_DIRE_BEAR_FORM, SPELL_DRUID_BEAR_FORM})
        if (SpellInfo const* bear = bot->HasSpell(form) ? sSpellMgr->GetSpellInfo(form) : nullptr)
            return static_cast<int32>(bot->GetPower(POWER_MANA)) >=
                   rebirth->CalcPowerCost(bot, rebirth->GetSchoolMask()) +
                       bear->CalcPowerCost(bot, bear->GetSchoolMask());

    return false;
}

bool RebirthTankBusy(Player* bot)
{
    return std::ranges::any_of(bot->getAttackers(),
                               [bot](Unit* attacker)
                               {
                                   return attacker->IsAlive() && attacker->GetVictim() == bot &&
                                          (attacker->GetEntry() == NPC_GUARDIAN_OF_YS ||
                                           attacker->GetEntry() == NPC_CRUSHER_TENTACLE);
                               }) ||
           NearestLiving(bot, NPC_CRUSHER_TENTACLE, ULDUAR_YOGG_SARON_CRUSHER_REACH_TRIGGER_RADIUS);
}

bool Resurrecting(Player* caster, Player* corpse)
{
    Spell const* spell = caster->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return spell && spell->m_targets.GetUnitTargetGUID() == corpse->GetGUID() &&
           (spell->GetSpellInfo()->HasEffect(SPELL_EFFECT_RESURRECT) ||
            spell->GetSpellInfo()->HasEffect(SPELL_EFFECT_RESURRECT_NEW));
}

bool RebirthTakes(Player* bot, Player* corpse)
{
    return corpse->GetMapId() == bot->GetMapId() && corpse->getDeathState() == DeathState::Corpse &&
           !corpse->isResurrectRequested() && !ResurrectBringsBackInsane(corpse, bot) &&
           (corpse->HasPlayerFlag(PLAYER_FLAGS_GHOST) || !corpse->GetUInt32Value(PLAYER_SELF_RES_SPELL)) &&
           bot->GetExactDist(corpse) <= sPlayerbotAIConfig.SpellDistance && bot->IsWithinLOSInMap(corpse);
}

uint32 RebirthRank(Player* corpse)
{
    if (PlayerbotAI::IsTank(corpse))
        return 0;

    if (PlayerbotAI::IsHeal(corpse))
        return 1;

    return PlayerbotAI::IsMelee(corpse) ? 2 : 3;
}

Player* RebirthCorpse(Player* bot)
{
    if (bot->getClass() != CLASS_DRUID || !PlayerbotAI::IsTank(bot) || !YoggSaronInBearForm(bot) ||
        YoggSaronOnBrainLevel(bot) || !YoggSaronInPhase2(bot))
        return nullptr;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    YoggSaronMine const* mine = MineOf(bot);
    if (state && mine && mine->tankRebirthTries &&
        ((mine->tankRebirthTries >= ULDUAR_YOGG_SARON_TANK_REBIRTH_TRIES &&
          mine->tankRebirthPhase2Ms == state->phase2StartMs) ||
         getMSTimeDiff(mine->tankRebirthMs, getMSTime()) < ULDUAR_YOGG_SARON_TANK_REBIRTH_RETRY_MS))
        return nullptr;

    uint32 const spellId = SpellIdOf(bot, "rebirth");
    SpellInfo const* rebirth = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!rebirth || bot->GetSpellHistory()->HasCooldown(spellId) || !RebirthAffordable(bot, rebirth))
        return nullptr;

    std::vector<Player*> const raiders = Raiders(bot);
    if (std::ranges::any_of(raiders,
                            [bot](Player* member)
                            {
                                return member != bot && member->IsAlive() && member->getClass() == CLASS_DRUID &&
                                       PlayerbotAI::IsTank(member) && !YoggSaronInBearForm(member);
                            }))
        return nullptr;

    Player* pick = Lowest(
        raiders, [bot](Player* member) { return member != bot && !member->IsAlive() && RebirthTakes(bot, member); },
        [bot](Player* corpse) { return std::make_pair(RebirthRank(corpse), bot->GetExactDist2d(corpse)); });
    if (!pick || RebirthTankBusy(bot) || !AiOf(bot)->CanCastSpell(spellId, pick) ||
        std::ranges::any_of(raiders,
                            [pick](Player* member) { return member->IsAlive() && Resurrecting(member, pick); }))
        return nullptr;

    return pick;
}
}

std::vector<Player*> LivingTanks(Player* bot)
{
    std::vector<Player*> tanks = LivingRaiders(bot);
    std::erase_if(tanks, [](Player* member) { return !PlayerbotAI::IsTank(member); });
    return tanks;
}

bool IsYoggSaronHoldableGuardian(Unit* unit)
{
    if (!unit || !unit->IsAlive() || !IsImmortalGuardian(unit) || unit->HasAura(SPELL_WEAKENED) ||
        YoggSaronAreaTaunted(unit))
        return false;

    YoggSaronEncounterState const* state = YoggSaronStateOf(unit);
    return !state || !state->beaconDrags.count(unit->GetGUID());
}

bool YoggSaronTankLeavesDraggedMark(Player* bot, Unit* target)
{
    if (!target || !target->IsAlive() || !IsImmortalGuardian(target) || !PlayerbotAI::IsTank(bot) ||
        YoggSaronBeaconDragging(bot))
        return false;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && state->beaconDrags.count(target->GetGUID());
}

bool YoggSaronHoldableGuardianWithin(Player* bot, float radius)
{
    return std::ranges::any_of(LivingAround(bot, {NPC_IMMORTAL_GUARDIAN, NPC_MARKED_IMMORTAL_GUARDIAN}, radius),
                               &IsYoggSaronHoldableGuardian);
}

bool YoggSaronGuardianLoose(Player* bot) { return std::ranges::any_of(GuardiansInSight(bot), &IsLoose); }

bool YoggSaronGuardianThreatAllows(Player* bot, Unit* guardian, bool holding)
{
    Player* tank = YoggSaronAreaTaunted(guardian) || YoggSaronArmyHolds(guardian) ? YoggSaronAreaTauntOwner(guardian)
                                                                                 : HeldBy(guardian);
    if (!tank || !PlayerbotAI::IsTank(tank))
        return std::ranges::none_of(
            Raiders(bot), [](Player* member) { return member->IsAlive() && PlayerbotAI::IsTank(member); });

    return YoggSaronThreatGate::MayHit(guardian->GetThreatMgr().GetThreat(bot),
                                       guardian->GetThreatMgr().GetThreat(tank), holding);
}

uint32 YoggSaronGuardiansOn(Player* tank) { return static_cast<uint32>(PileOn(tank).size()); }

uint32 YoggSaronPileWeight(Player* tank)
{
    uint32 weight = 0;
    for (Unit* guardian : PileOn(tank))
        weight += YoggSaronPile::Weight(static_cast<int>(guardian->GetAuraCount(SPELL_EMPOWERED)));

    return weight;
}

uint32 YoggSaronPileHealedOn(Player* tank)
{
    auto const healedByOther = [](Unit* guardian)
    {
        for (uint32 const spell : {SPELL_EMPOWERING_SHADOWS_25, SPELL_EMPOWERING_SHADOWS_10})
        {
            auto const range = guardian->GetAppliedAuras().equal_range(spell);
            for (auto it = range.first; it != range.second; ++it)
                if (it->second->GetBase()->GetCasterGUID() != guardian->GetGUID())
                    return true;
        }

        return false;
    };

    return static_cast<uint32>(std::ranges::count_if(
        tank->getAttackers(),
        [&](Unit* attacker)
        {
            return attacker->GetVictim() == tank && attacker->IsAlive() && IsImmortalGuardian(attacker) &&
                   healedByOther(attacker);
        }));
}

Position const& YoggSaronPileSpot(Player* tank)
{
    uint8 index = 0;
    for (Player* member : Raiders(tank))
    {
        if (member == tank)
            break;

        if (member->GetMap() == tank->GetMap() && PlayerbotAI::IsTank(member))
            ++index;
    }

    index %= ULDUAR_YOGG_SARON_PHASE_3_PILE_COUNT;
    return ULDUAR_YOGG_SARON_PHASE_3_PILE_SPOTS[index];
}

std::vector<float> YoggSaronPileBearings(Player* bot)
{
    std::vector<float> bearings;
    for (Unit* guardian : PileOn(bot))
        if (guardian->IsWithinMeleeRange(bot))
            bearings.push_back(bot->GetAngle(guardian));

    return bearings;
}

bool YoggSaronTankSwapLive(Player* bot, YoggSaronEncounterState const& state)
{
    YoggSaronEncounterState::TankSwap const& swap = state.tankSwap;
    if (!swap.startMs || getMSTimeDiff(swap.startMs, getMSTime()) >= ULDUAR_YOGG_SARON_TANK_SWAP_MS)
        return false;

    Player* from = ObjectAccessor::GetPlayer(*bot, swap.from);
    Player* to = ObjectAccessor::GetPlayer(*bot, swap.to);
    return from && from->IsAlive() && to && to->IsAlive() && to->GetHealthPct() >= ULDUAR_YOGG_SARON_TANK_SWAP_PCT;
}

void ReleaseYoggSaronTankSwap(YoggSaronEncounterState& state, Player* bot)
{
    if (state.tankSwap.startMs && !YoggSaronTankSwapLive(bot, state))
        state.tankSwap = {};
}

bool YoggSaronTankShedding(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && state->tankSwap.from == bot->GetGUID() && YoggSaronTankSwapLive(bot, *state);
}

bool YoggSaronTankWrathHeld(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN && YoggSaronInPhase3(bot) &&
           ReadyTankDefensive(bot, true, ULDUAR_YOGG_SARON_TANK_WRATH_LOCK_MS);
}

bool YoggSaronTankRebirthOver(Player* bot)
{
    YoggSaronMine const* mine = MineOf(bot);
    return mine && mine->tankRebirthTries && bot->getClass() == CLASS_DRUID && PlayerbotAI::IsTank(bot) &&
           !YoggSaronInBearForm(bot) && !bot->IsNonMeleeSpellCast(false) &&
           getMSTimeDiff(mine->tankRebirthMs, getMSTime()) < ULDUAR_YOGG_SARON_TANK_REBIRTH_FORM_MS;
}

bool CastYoggSaronTaunt(Player* bot, Unit* guardian)
{
    switch (bot->getClass())
    {
        case CLASS_WARRIOR:
            return AiOf(bot)->CastSpell("taunt", guardian);
        case CLASS_PALADIN:
            return AiOf(bot)->CastSpell("hand of reckoning", guardian);
        case CLASS_DEATH_KNIGHT:
            return AiOf(bot)->CastSpell("dark command", guardian);
        case CLASS_DRUID:
            return AiOf(bot)->CastSpell("growl", guardian);
        default:
            return false;
    }
}

bool GuardianControlDue(Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    uint32 const phase = YoggSaronPhase(bot);
    if (phase == 1)
        return IsDesignatedBotTank(bot) && YoggSaronInPhase1Room(bot) &&
               (YoggSaronHandoverState(bot).clearing || !YoggSaronFervorNovaNear(bot)) &&
               (YoggSaronPhase1TauntTarget(bot) || YoggSaronPhase1TankHeldTarget(bot));

    if (phase != 3)
        return false;

    std::vector<Unit*> const guardians = GuardiansInSight(bot);
    if (std::ranges::any_of(guardians, &IsLoose))
        return true;

    Unit* current = CurrentTargetOf(bot);
    if (YoggSaronTankLeavesDraggedMark(bot, current) || YoggSaronTankLeavesAreaTaunt(bot, current) ||
        (IsYoggSaronHoldableGuardian(current) && !PileHolds(bot, current)))
        return true;

    Position const& spot = YoggSaronPileSpot(bot);
    return std::ranges::any_of(guardians,
                               [&](Unit* guardian)
                               {
                                   return TauntFadesShort(bot, guardian) ||
                                          (guardian != current && PileHolds(bot, guardian) &&
                                           NearSpot(guardian, spot));
                               });
}

bool ControlGuardians(YoggSaronFighter& hands, Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    return YoggSaronInPhase1(bot) ? ControlPhaseOne(hands, bot) : ControlPhaseThree(hands, bot);
}

bool TankStrategiesOff(Player* bot)
{
    return YoggSaronInPhase3(bot) && IsDesignatedBotTank(bot) &&
           (AiOf(bot)->HasStrategy("tank face", BOT_STATE_COMBAT) ||
            !AiOf(bot)->HasStrategy("tank assist", BOT_STATE_COMBAT));
}

bool SetTankStrategies(Player* bot)
{
    bool const faces = AiOf(bot)->HasStrategy("tank face", BOT_STATE_COMBAT);
    if (faces)
        AiOf(bot)->ChangeStrategy("-tank face", BOT_STATE_COMBAT);

    bool const assists = AiOf(bot)->HasStrategy("tank assist", BOT_STATE_COMBAT);
    if (!assists)
        AiOf(bot)->ChangeStrategy("+tank assist", BOT_STATE_COMBAT);

    return faces || !assists;
}

bool PileTurnDue(Player* bot) { return TurnToPile(bot).has_value(); }

bool FacePile(Player* bot)
{
    if (std::optional<float> const heading = TurnToPile(bot))
        bot->SetFacingTo(*heading);

    return false;
}

bool VigilanceDue(Player* bot) { return VigilanceTarget(bot) != nullptr; }

bool CastVigilance(Player* bot)
{
    Player* tank = VigilanceTarget(bot);
    return tank && AiOf(bot)->CastSpell("vigilance", tank);
}

bool TankLayOnHandsDue(Player* bot) { return YoggSaronInPhase3(bot) && LayOnHandsTarget(bot); }

bool CastTankLayOnHands(Player* bot)
{
    Player* tank = LayOnHandsTarget(bot);
    return tank && ClaimYoggSaronTankLayOnHands(bot, tank) && AiOf(bot)->CastSpell("lay on hands", tank);
}

bool TankRebirthDue(Player* bot) { return YoggSaronEncounterActive(bot) && RebirthCorpse(bot); }

bool CastTankRebirth(Player* bot)
{
    Player* corpse = RebirthCorpse(bot);
    if (!corpse)
        return false;

    NoteYoggSaronTankRebirth(bot);
    AiOf(bot)->RemoveShapeshift();
    return AiOf(bot)->CastSpell("rebirth", corpse);
}
}
