/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronTanks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <list>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DBCEnums.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "PartyMemberToResurrect.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "RaidHumanTankCall.h"
#include "RaidInstanceState.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "Unit.h"
#include "Vehicle.h"
#include "WorldSession.h"
#include "YoggSaronPile.h"
#include "YoggSaronCommon.h"
#include "YoggSaronState.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronPhase3.h"

namespace UldYoggSaron
{
bool IsYoggSaronHoldableGuardian(Unit* unit)
{
    if (!unit || !unit->IsAlive())
        return false;

    uint32 const entry = unit->GetEntry();
    if (entry != NPC_IMMORTAL_GUARDIAN && entry != NPC_MARKED_IMMORTAL_GUARDIAN)
        return false;

    if (unit->HasAura(SPELL_WEAKENED))
        return false;

    YoggSaronEncounterState const* state = YoggSaronStateOf(unit);
    return !state || !state->beaconDrags.count(unit->GetGUID());
}

bool YoggSaronTankLeavesDraggedMark(Player* bot, Unit* target)
{
    if (!target || !target->IsAlive() || !PlayerbotAI::IsTank(bot) || YoggSaronBeaconDragging(bot))
        return false;

    uint32 const entry = target->GetEntry();
    if (entry != NPC_IMMORTAL_GUARDIAN && entry != NPC_MARKED_IMMORTAL_GUARDIAN)
        return false;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && state->beaconDrags.count(target->GetGUID());
}

bool YoggSaronHoldableGuardianWithin(Player* bot, float radius)
{
    for (uint32 const entry : {NPC_IMMORTAL_GUARDIAN, NPC_MARKED_IMMORTAL_GUARDIAN})
    {
        std::list<Creature*> guardians;
        bot->GetCreatureListWithEntryInGrid(guardians, entry, radius);
        for (Creature* guardian : guardians)
            if (IsYoggSaronHoldableGuardian(guardian))
                return true;
    }

    return false;
}

namespace
{
struct ImmortalGuardianInRangeCheck
{
    Acore::AnyUnitInObjectRangeCheck inRange;

    bool operator()(Unit* unit)
    {
        uint32 const entry = unit->GetEntry();
        return (entry == NPC_IMMORTAL_GUARDIAN || entry == NPC_MARKED_IMMORTAL_GUARDIAN) && inRange(unit);
    }
};
}

GuidVector GetYoggSaronGuardiansInSight(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    float const range = sPlayerbotAIConfig.SightDistance;

    std::vector<Unit*> found;
    ImmortalGuardianInRangeCheck check{Acore::AnyUnitInObjectRangeCheck(bot, range)};
    Acore::UnitListSearcher<ImmortalGuardianInRangeCheck> searcher(bot, found, check);
    Cell::VisitObjects(bot, searcher, range);

    GuidVector guardians;
    for (Unit* unit : found)
        if (bot->IsWithinLOSInMap(unit))
            guardians.push_back(unit->GetGUID());

    return guardians;
}

bool YoggSaronGuardianLoose(PlayerbotAI* botAI)
{
    return YoggSaronGuardianLoose(botAI, GetYoggSaronGuardiansInSight(botAI));
}

bool YoggSaronGuardianLoose(PlayerbotAI* botAI, GuidVector const& guardians)
{
    for (ObjectGuid const& guid : guardians)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!IsYoggSaronHoldableGuardian(unit))
            continue;

        Player* victim = unit->GetVictim() ? unit->GetVictim()->ToPlayer() : nullptr;
        if (!victim || !PlayerbotAI::IsTank(victim))
            return true;
    }

    return false;
}

bool YoggSaronTauntFadesShort(Player* bot, Unit* guardian)
{
    if (!IsYoggSaronHoldableGuardian(guardian) || YoggSaronBeaconDragging(bot))
        return false;

    Player* holder = guardian->GetVictim() ? guardian->GetVictim()->ToPlayer() : nullptr;
    if (!holder || holder == bot || !PlayerbotAI::IsTank(holder) || guardian->IsWithinMeleeRange(holder))
        return false;

    if (bot->GetExactDist2d(guardian) >
        holder->GetExactDist2d(guardian) + ULDUAR_YOGG_SARON_PHASE_3_STACK_RADIUS)
        return false;

    int32 left = -1;
    for (AuraEffect const* taunt : guardian->GetAuraEffectsByType(SPELL_AURA_MOD_TAUNT))
        if (taunt->GetCasterGUID() == holder->GetGUID())
            left = std::max(left, taunt->GetBase()->GetDuration());

    return left >= 0 && left <= ULDUAR_YOGG_SARON_TAUNT_CHAIN_LEAD_MS;
}

uint32 YoggSaronGuardiansOn(Player* tank)
{
    if (!tank)
        return 0;

    uint32 count = 0;
    for (Unit* attacker : tank->getAttackers())
        if (attacker->GetVictim() == tank && IsYoggSaronHoldableGuardian(attacker))
            ++count;

    return count;
}

uint32 YoggSaronPileWeight(Player* tank)
{
    if (!tank)
        return 0;

    uint32 weight = 0;
    for (Unit* attacker : tank->getAttackers())
        if (attacker->GetVictim() == tank && IsYoggSaronHoldableGuardian(attacker))
            weight += YoggSaronPile::Weight(static_cast<int>(attacker->GetAuraCount(SPELL_EMPOWERED)));

    return weight;
}

uint32 YoggSaronPileHealedOn(Player* tank)
{
    if (!tank)
        return 0;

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

    uint32 count = 0;
    for (Unit* attacker : tank->getAttackers())
    {
        uint32 const entry = attacker->GetEntry();
        if (attacker->GetVictim() == tank && attacker->IsAlive() &&
            (entry == NPC_IMMORTAL_GUARDIAN || entry == NPC_MARKED_IMMORTAL_GUARDIAN) && healedByOther(attacker))
            ++count;
    }

    return count;
}

Position const& YoggSaronPileSpot(Player* tank)
{
    uint8 index = 0;
    if (Group* group = tank->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member == tank)
                break;

            if (member && member->GetMap() == tank->GetMap() && PlayerbotAI::IsTank(member))
                ++index;
        }
    }

    index %= ULDUAR_YOGG_SARON_PHASE_3_PILE_COUNT;

    return ULDUAR_YOGG_SARON_PHASE_3_PILE_SPOTS[index];
}

bool YoggSaronPileHolds(Player* bot, Unit* guardian)
{
    Player* victim = guardian->GetVictim() ? guardian->GetVictim()->ToPlayer() : nullptr;
    return !victim || victim == bot || !PlayerbotAI::IsTank(victim);
}

bool YoggSaronTankTauntReady(Player* tank, Unit* guardian)
{
    if (tank->HasUnitState(UNIT_STATE_CONTROLLED) || tank->IsCharmed() || tank->HasUnitFlag(UNIT_FLAG_SILENCED))
        return false;

    uint32 const taunt = YoggSaronTauntSpellId(tank);
    if (taunt && tank->HasSpell(taunt) && !tank->GetSpellHistory()->HasCooldown(taunt))
        return true;

    Unit* victim = guardian->GetVictim();
    return tank->getClass() == CLASS_PALADIN && victim && victim != tank &&
           tank->HasSpell(SPELL_PALADIN_RIGHTEOUS_DEFENSE) &&
           !tank->GetSpellHistory()->HasCooldown(SPELL_PALADIN_RIGHTEOUS_DEFENSE) &&
           tank->IsWithinDistInMap(victim, ULDUAR_YOGG_SARON_RIGHTEOUS_DEFENSE_RANGE);
}

Player* YoggSaronLighterPile(Player* bot, Unit* guardian)
{
    Unit* victim = guardian->GetVictim();
    Group* group = bot->GetGroup();
    if (!group || (victim && victim->GetExactDist(guardian) <= ULDUAR_YOGG_SARON_PILE_SHARE_LAST_YD))
        return nullptr;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    uint32 const mine = YoggSaronPileWeight(bot);
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || member->GetMap() != bot->GetMap() ||
            !PlayerbotAI::IsTank(member) || member->GetHealthPct() < ULDUAR_YOGG_SARON_TANK_SWAP_PCT ||
            member->GetPositionZ() < ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT ||
            YoggSaronBeaconStageSpot(member) || YoggSaronBeaconDragging(member) || YoggSaronBeaconReturning(member) ||
            (state && state->tankSwap.from == member->GetGUID() && YoggSaronTankSwapLive(bot, *state)) ||
            !YoggSaronTankTauntReady(member, guardian))
            continue;

        uint32 const theirs = YoggSaronPileWeight(member);
        if (theirs < mine || (theirs == mine && member->GetGUID() < bot->GetGUID()))
            return member;
    }

    return nullptr;
}

bool YoggSaronTankSwapLive(Player* bot, YoggSaronEncounterState const& state)
{
    YoggSaronEncounterState::TankSwap const& swap = state.tankSwap;
    if (!swap.startMs)
        return false;

    Player* from = ObjectAccessor::GetPlayer(*bot, swap.from);
    Player* to = ObjectAccessor::GetPlayer(*bot, swap.to);
    return getMSTimeDiff(swap.startMs, getMSTime()) < ULDUAR_YOGG_SARON_TANK_SWAP_MS && from && from->IsAlive() && to &&
           to->IsAlive() && to->GetHealthPct() >= ULDUAR_YOGG_SARON_TANK_SWAP_PCT;
}

void ReleaseYoggSaronTankSwap(YoggSaronEncounterState& state, Player* bot)
{
    if (state.tankSwap.startMs && !YoggSaronTankSwapLive(bot, state))
        state.tankSwap = YoggSaronEncounterState::TankSwap();
}

Player* YoggSaronTankSwapHolder(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (state && YoggSaronTankSwapLive(bot, *state))
        return state->tankSwap.to == bot->GetGUID() ? ObjectAccessor::GetPlayer(*bot, state->tankSwap.from) : nullptr;

    Group* group = bot->GetGroup();
    if (!group || bot->GetHealthPct() < ULDUAR_YOGG_SARON_TANK_SWAP_TAKER_PCT || YoggSaronBeaconDragging(bot) ||
        YoggSaronBeaconReturning(bot))
        return nullptr;

    uint32 const mine = YoggSaronPileWeight(bot);
    Player* holder = nullptr;
    uint32 holderWeight = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || member->GetMap() != bot->GetMap() ||
            !PlayerbotAI::IsTank(member) || member->GetHealthPct() >= ULDUAR_YOGG_SARON_TANK_SWAP_PCT ||
            YoggSaronGuardiansOn(member) < ULDUAR_YOGG_SARON_TANK_SWAP_MIN_GUARDIANS)
            continue;

        uint32 const weight = YoggSaronPileWeight(member);
        if (weight > mine && weight > holderWeight)
        {
            holder = member;
            holderWeight = weight;
        }
    }

    return holder;
}

bool YoggSaronTankShedding(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);

    return state && state->tankSwap.from == bot->GetGUID() && YoggSaronTankSwapLive(bot, *state);
}

bool YoggSaronTankLowHold(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group || bot->GetHealthPct() >= ULDUAR_YOGG_SARON_TANK_SWAP_PCT)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && member->GetMap() == bot->GetMap() &&
            PlayerbotAI::IsTank(member) && member->GetHealthPct() >= ULDUAR_YOGG_SARON_TANK_SWAP_TAKER_PCT)
            return true;
    }

    return false;
}

bool YoggSaronTankWrathHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    return bot->getClass() == CLASS_PALADIN &&
           ReadyTankDefensive(bot, true, ULDUAR_YOGG_SARON_TANK_WRATH_LOCK_MS) && YoggSaronInPhase3(botAI);
}

Player* YoggSaronTankLayOnHandsTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || bot->getClass() != CLASS_PALADIN ||
        bot->GetPositionZ() < ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT)
        return nullptr;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    uint32 const now = getMSTime();

    Player* best = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMap() != bot->GetMap() || !PlayerbotAI::IsTank(member) ||
            member->GetHealthPct() >= ULDUAR_YOGG_SARON_TANK_LOH_PCT ||
            !bot->IsWithinDistInMap(member, ULDUAR_YOGG_SARON_TANK_LOH_RANGE))
            continue;

        if (state)
        {
            auto const claim = state->tankLohClaims.find(member->GetGUID());
            if (claim != state->tankLohClaims.end() && claim->second.first != bot->GetGUID() &&
                getMSTimeDiff(claim->second.second, now) < ULDUAR_YOGG_SARON_TANK_LOH_CLAIM_MS)
                continue;
        }

        if ((!best || member->GetHealthPct() < best->GetHealthPct()) && botAI->CanCastSpell("lay on hands", member))
            best = member;
    }

    return best;
}

Player* YoggSaronVigilanceTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || bot->getClass() != CLASS_WARRIOR || !PlayerbotAI::IsTank(bot) ||
        !bot->HasSpell(SPELL_WARRIOR_VIGILANCE) || !YoggSaronInPhase3(botAI))
        return nullptr;

    Player* best = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || member->GetMap() != bot->GetMap() ||
            !PlayerbotAI::IsTank(member))
            continue;

        if (member->HasAura(SPELL_WARRIOR_VIGILANCE, bot->GetGUID()))
            return nullptr;

        if (member->HasAura(SPELL_WARRIOR_VIGILANCE) ||
            !bot->IsWithinDistInMap(member, ULDUAR_YOGG_SARON_VIGILANCE_RANGE) ||
            !botAI->CanCastSpell("vigilance", member))
            continue;

        if (!best || member->getAttackers().size() > best->getAttackers().size())
            best = member;
    }

    return best;
}

bool YoggSaronGuardianThreatAllows(Player* bot, Unit* guardian, bool holding)
{
    Player* tank = guardian->GetVictim() ? guardian->GetVictim()->ToPlayer() : nullptr;
    if (!tank || !PlayerbotAI::IsTank(tank))
    {
        Group* group = bot->GetGroup();
        if (!group)
            return true;

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member->IsAlive() && PlayerbotAI::IsTank(member))
                return false;
        }

        return true;
    }

    float const share =
        holding ? ULDUAR_YOGG_SARON_GUARDIAN_THREAT_KEEP_SHARE : ULDUAR_YOGG_SARON_GUARDIAN_THREAT_START_SHARE;

    return guardian->GetThreatMgr().GetThreat(bot) < share * guardian->GetThreatMgr().GetThreat(tank);
}

float YoggSaronTankThreatLead(Player* tank, Unit* guardian)
{
    float highest = 0.0f;
    for (ThreatReference const* ref : guardian->GetThreatMgr().GetUnsortedThreatList())
    {
        Player* player = ref->GetVictim() ? ref->GetVictim()->ToPlayer() : nullptr;
        if (player && PlayerbotAI::IsTank(player))
            continue;

        highest = std::max(highest, ref->GetThreat());
    }

    float const own = guardian->GetThreatMgr().GetThreat(tank);
    if (highest <= 0.0f)
        return own > 0.0f ? std::numeric_limits<float>::max() : 0.0f;

    return own / highest;
}

namespace
{
bool YoggSaronRebirthAffordable(Player* bot, SpellInfo const* rebirth)
{
    for (uint32 const form : {SPELL_DRUID_DIRE_BEAR_FORM, SPELL_DRUID_BEAR_FORM})
    {
        SpellInfo const* formInfo = bot->HasSpell(form) ? sSpellMgr->GetSpellInfo(form) : nullptr;
        if (!formInfo)
            continue;

        int32 const cost = rebirth->CalcPowerCost(bot, rebirth->GetSchoolMask()) +
                           formInfo->CalcPowerCost(bot, formInfo->GetSchoolMask());
        return static_cast<int32>(bot->GetPower(POWER_MANA)) >= cost;
    }

    return false;
}

bool YoggSaronRebirthTankBusy(Player* bot)
{
    for (Unit* attacker : bot->getAttackers())
        if (attacker->IsAlive() && attacker->GetVictim() == bot &&
            (attacker->GetEntry() == NPC_GUARDIAN_OF_YS || attacker->GetEntry() == NPC_CRUSHER_TENTACLE))
            return true;

    return bot->FindNearestCreature(NPC_CRUSHER_TENTACLE, ULDUAR_YOGG_SARON_CRUSHER_REACH_TRIGGER_RADIUS, true);
}

bool YoggSaronResurrecting(Player* caster, Player* corpse)
{
    Spell const* spell = caster->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!spell || spell->m_targets.GetUnitTargetGUID() != corpse->GetGUID())
        return false;

    return spell->GetSpellInfo()->HasEffect(SPELL_EFFECT_RESURRECT) ||
           spell->GetSpellInfo()->HasEffect(SPELL_EFFECT_RESURRECT_NEW);
}

bool YoggSaronRebirthTakes(Player* bot, Player* corpse)
{
    if (corpse->GetMapId() != bot->GetMapId() || corpse->getDeathState() != DeathState::Corpse ||
        corpse->isResurrectRequested() || ResurrectBringsBackInsane(corpse, bot))
        return false;

    if (!corpse->HasPlayerFlag(PLAYER_FLAGS_GHOST) && corpse->GetUInt32Value(PLAYER_SELF_RES_SPELL))
        return false;

    return bot->GetExactDist(corpse) <= sPlayerbotAIConfig.SpellDistance && bot->IsWithinLOSInMap(corpse);
}

uint32 YoggSaronRebirthRank(Player* corpse)
{
    if (PlayerbotAI::IsTank(corpse))
        return 0;

    if (PlayerbotAI::IsHeal(corpse))
        return 1;

    return PlayerbotAI::IsMelee(corpse) ? 2 : 3;
}
}

Player* YoggSaronTankRebirthCorpse(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || bot->getClass() != CLASS_DRUID || !PlayerbotAI::IsTank(bot) || !YoggSaronInBearForm(bot) ||
        YoggSaronOnBrainLevel(bot) || !YoggSaronInPhase2(botAI))
        return nullptr;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    YoggSaronMine const* mine = MineOf(bot);
    if (state && mine && mine->tankRebirthTries &&
        ((mine->tankRebirthTries >= ULDUAR_YOGG_SARON_TANK_REBIRTH_TRIES &&
          mine->tankRebirthPhase2Ms == state->phase2StartMs) ||
         getMSTimeDiff(mine->tankRebirthMs, getMSTime()) < ULDUAR_YOGG_SARON_TANK_REBIRTH_RETRY_MS))
        return nullptr;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "rebirth")->Get();
    SpellInfo const* rebirth = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!rebirth || bot->GetSpellHistory()->HasCooldown(spellId) || !YoggSaronRebirthAffordable(bot, rebirth))
        return nullptr;

    Player* pick = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot)
            continue;

        if (member->IsAlive())
        {
            if (member->getClass() == CLASS_DRUID && PlayerbotAI::IsTank(member) && !YoggSaronInBearForm(member))
                return nullptr;

            continue;
        }

        if (!YoggSaronRebirthTakes(bot, member))
            continue;

        uint32 const rank = YoggSaronRebirthRank(member);
        uint32 const pickRank = pick ? YoggSaronRebirthRank(pick) : 0;
        if (!pick || rank < pickRank ||
            (rank == pickRank && bot->GetExactDist2d(member) < bot->GetExactDist2d(pick)))
            pick = member;
    }

    if (!pick || YoggSaronRebirthTankBusy(bot) || !botAI->CanCastSpell(spellId, pick))
        return nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        if (Player* member = ref->GetSource(); member && member->IsAlive() && YoggSaronResurrecting(member, pick))
            return nullptr;

    return pick;
}

bool YoggSaronTankRebirthOver(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronMine const* mine = MineOf(bot);
    return mine && mine->tankRebirthTries && bot->getClass() == CLASS_DRUID && PlayerbotAI::IsTank(bot) &&
           !YoggSaronInBearForm(bot) && !bot->IsNonMeleeSpellCast(false) &&
           getMSTimeDiff(mine->tankRebirthMs, getMSTime()) < ULDUAR_YOGG_SARON_TANK_REBIRTH_FORM_MS;
}

std::vector<float> YoggSaronPileBearings(Player* bot)
{
    std::vector<float> bearings;
    for (Unit* attacker : bot->getAttackers())
        if (attacker->GetVictim() == bot && IsYoggSaronHoldableGuardian(attacker) &&
            attacker->IsWithinMeleeRange(bot))
            bearings.push_back(bot->GetAngle(attacker));

    return bearings;
}

std::optional<YoggSaronPileTurnPlan> YoggSaronPileTurn(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsTank(bot) || !YoggSaronInPhase3(botAI) || bot->isMoving() || YoggSaronBeaconDragging(bot) ||
        YoggSaronGazeActive(botAI))
        return std::nullopt;

    std::vector<float> const pile = YoggSaronPileBearings(bot);
    if (pile.empty())
        return std::nullopt;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    std::optional<float> targetBearing;
    if (target && target != bot && target->IsAlive())
        targetBearing = bot->GetAngle(target);

    float const facing = bot->GetOrientation();
    std::optional<YoggSaronPile::Facing> const best = YoggSaronPile::Best(pile, targetBearing, std::nullopt, facing);
    int const before = YoggSaronPile::Covered(pile, facing);
    if (!best || best->covered <= before)
        return std::nullopt;

    return YoggSaronPileTurnPlan{Position::NormalizeOrientation(best->heading), before, best->covered};
}

Unit* YoggSaronPileTarget(Player* bot, std::vector<Unit*> const& candidates, Unit* current)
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
}
