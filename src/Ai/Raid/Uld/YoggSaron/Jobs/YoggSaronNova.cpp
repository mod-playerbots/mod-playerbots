/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronNova.h"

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
#include "YoggSaronBeacon.h"
#include "YoggSaronBrain.h"
#include "YoggSaronCommon.h"
#include "YoggSaronState.h"
#include "YoggSaronSara.h"

namespace UldYoggSaron
{
namespace
{
std::vector<Creature*> YoggSaronLowGuardians(Unit* from, float gate, float radius)
{
    std::list<Creature*> guardians;
    from->GetCreatureListWithEntryInGrid(guardians, NPC_GUARDIAN_OF_YS, radius);

    std::vector<Creature*> low;
    for (Creature* guardian : guardians)
    {
        if (guardian->IsAlive() && guardian->GetHealthPct() <= gate)
            low.push_back(guardian);
    }

    return low;
}

uint32 YoggSaronNovaDamageEach(Unit* target)
{
    return target->GetResistance(SPELL_SCHOOL_SHADOW) >= ULDUAR_YOGG_SARON_NOVA_RESISTED_AT
               ? ULDUAR_YOGG_SARON_NOVA_RESISTED_DAMAGE
               : ULDUAR_YOGG_SARON_NOVA_EXPECTED_DAMAGE;
}

bool YoggSaronNovaChained(Player* bot, Unit* member, uint32 expected)
{
    if (!expected)
        return false;

    return expected >= ULDUAR_YOGG_SARON_NOVA_MAX_CHAIN * YoggSaronNovaDamageEach(member) ||
           member->HasAura(SPELL_SARAS_BLESSING) ||
           YoggSaronGuardianDiedWithin(bot, ULDUAR_YOGG_SARON_P1_NOVA_GAP_MS);
}

uint32 YoggSaronNovaDamageFrom(std::vector<Creature*> const& low, Unit* target)
{
    uint32 count = 0;
    for (Creature* guardian : low)
    {
        if (target->GetExactDist2d(guardian) <= ULDUAR_YOGG_SARON_SHADOW_NOVA_TRIGGER_RADIUS)
            ++count;
    }

    if (!count)
        return 0;

    count = std::min<uint32>(count, ULDUAR_YOGG_SARON_NOVA_MAX_CHAIN);

    uint32 const expected = count * YoggSaronNovaDamageEach(target);

    return target->HasAura(SPELL_SARAS_FERVOR) ? expected * 2 : expected;
}

bool YoggSaronNovaLeavesNothing(uint32 expected, Unit* target)
{
    return expected && target->GetHealth() <= expected;
}

uint32 YoggSaronNovaGateMs(Creature const* guardian, uint32 now)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(guardian);
    if (!state)
        return now;

    auto const gate = state->novaGates.find(guardian->GetGUID());
    return gate != state->novaGates.end() ? gate->second : now;
}

uint32 YoggSaronNovaLeftMs(Creature const* guardian)
{
    uint32 const now = getMSTime();
    uint32 const since = getMSTimeDiff(YoggSaronNovaGateMs(guardian, now), now);

    return since < ULDUAR_YOGG_SARON_NOVA_NOW_DUE_MS ? ULDUAR_YOGG_SARON_NOVA_NOW_DUE_MS - since
                                                     : ULDUAR_YOGG_SARON_NOVA_OVERDUE_NEED_MS;
}

uint32 YoggSaronNovaNeedFrom(std::vector<Creature*> const& low, Unit* target)
{
    uint32 needMs = 0;
    for (Creature const* guardian : low)
    {
        if (guardian->GetHealthPct() > ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT ||
            target->GetExactDist2d(guardian) > ULDUAR_YOGG_SARON_SHADOW_NOVA_TRIGGER_RADIUS)
            continue;

        uint32 const left = YoggSaronNovaLeftMs(guardian);
        if (!needMs || left < needMs)
            needMs = left;
    }

    return needMs ? needMs : ULDUAR_YOGG_SARON_NOVA_SOON_WINDOW_MS;
}

uint32 YoggSaronNovaAfterOwnButton(std::vector<Creature*> const& low, Player* member, uint32 expected)
{
    PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
    if (!memberAI)
        return expected;

    uint32 const needMs = YoggSaronNovaNeedFrom(low, member);
    uint8 cut = BestMagicDefensiveCut(memberAI, member, needMs);
    YoggSaronNovaFeint const feint = YoggSaronNovaFeintFor(memberAI, needMs);
    if (feint.running || feint.target)
        cut = std::max(cut, ULDUAR_YOGG_SARON_NOVA_FEINT_CUT_PCT);

    return expected - expected * cut / 100;
}

bool YoggSaronNovaCandidate(Player* member)
{
    return member && member->IsAlive() && !PlayerbotAI::IsRanged(member) && !PlayerbotAI::IsHeal(member);
}

Player* ElectShadowAuraPaladin(Group* group)
{
    Player* best = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI || !member->IsAlive() || member->getClass() != CLASS_PALADIN ||
            !member->HasActiveSpell(SPELL_AURA_MASTERY) ||
            !memberAI->GetAiObjectContext()->GetValue<uint32>("spell id", "shadow resistance aura")->Get())
            continue;

        if (!best || member->GetGUID() < best->GetGUID())
            best = member;
    }

    return best;
}
}

void StampYoggSaronNovaGates(YoggSaronEncounterState& state, Player* bot)
{
    std::vector<Creature*> const low = YoggSaronLowGuardians(bot, ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT,
                                                             ULDUAR_YOGG_SARON_P1_ROOM_RADIUS);
    uint32 const now = getMSTime();
    for (Creature const* guardian : low)
    {
        if (guardian->GetHealthPct() <= ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT)
            state.novaGates.emplace(guardian->GetGUID(), now);
    }
}

std::vector<Unit*> GetYoggSaronNovaThreats(PlayerbotAI* botAI, float radius)
{
    Player* bot = botAI->GetBot();

    bool const fervor = bot->HasAura(SPELL_SARAS_FERVOR);
    bool const atRange =
        PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot) || YoggSaronHandoverBackLine(botAI);
    if (!fervor && !atRange && (PlayerbotAI::IsTank(bot) || YoggSaronInPhase1(botAI)))
        return {};

    std::list<Creature*> guardians;
    bot->GetCreatureListWithEntryInGrid(guardians, NPC_GUARDIAN_OF_YS, radius);

    std::vector<Creature*> low;
    for (Creature* guardian : guardians)
    {
        if (!guardian->IsAlive())
            continue;

        float const gate = fervor ? ULDUAR_YOGG_SARON_FERVOR_NOVA_HEALTH_PCT
                                  : ULDUAR_YOGG_SARON_GUARDIAN_NOVA_HEALTH_PCT;
        if (guardian->GetHealthPct() > gate)
            continue;

        if (atRange && !fervor && guardian->GetVictim() != bot && YoggSaronGuardianOnTheStack(guardian))
            continue;

        low.push_back(guardian);
    }

    return std::vector<Unit*>(low.begin(), low.end());
}

uint32 YoggSaronNovaDamageOn(Unit* target)
{
    if (!target || !target->IsAlive())
        return 0;

    std::vector<Creature*> const low = YoggSaronLowGuardians(target, ULDUAR_YOGG_SARON_NOVA_SOON_HEALTH_PCT,
                                                             ULDUAR_YOGG_SARON_SHADOW_NOVA_TRIGGER_RADIUS);

    return YoggSaronNovaDamageFrom(low, target);
}

bool YoggSaronNovaWouldHurt(Unit* target)
{
    return YoggSaronNovaLeavesNothing(YoggSaronNovaDamageOn(target), target);
}

uint32 YoggSaronNovaNeedMs(Unit* target, bool now)
{
    if (!target || !target->IsAlive())
        return 0;

    float const gate = now ? ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT
                           : ULDUAR_YOGG_SARON_NOVA_SOON_HEALTH_PCT;
    std::vector<Creature*> const low =
        YoggSaronLowGuardians(target, gate, ULDUAR_YOGG_SARON_SHADOW_NOVA_TRIGGER_RADIUS);
    if (!YoggSaronNovaLeavesNothing(YoggSaronNovaDamageFrom(low, target), target))
        return 0;

    return YoggSaronNovaNeedFrom(low, target);
}

YoggSaronNovaFeint YoggSaronNovaFeintFor(PlayerbotAI* botAI, uint32 needMs)
{
    YoggSaronNovaFeint feint;
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !needMs || bot->getClass() != CLASS_ROGUE || !bot->IsAlive())
        return feint;

    feint.spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "feint")->Get();
    SpellInfo const* info = feint.spellId ? sSpellMgr->GetSpellInfo(feint.spellId) : nullptr;
    if (!info)
        return feint;

    std::vector<Creature*> const low = YoggSaronLowGuardians(bot, ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT,
                                                             ULDUAR_YOGG_SARON_SHADOW_NOVA_TRIGGER_RADIUS);
    uint32 const expected = YoggSaronNovaDamageFrom(low, bot);
    feint.enough = bot->GetHealth() > expected - expected * ULDUAR_YOGG_SARON_NOVA_FEINT_CUT_PCT / 100;

    if (Aura const* aura = bot->GetAura(feint.spellId))
    {
        feint.running = aura->GetDuration() < 0 || static_cast<uint32>(aura->GetDuration()) >= needMs;
        return feint;
    }

    if (bot->HasAura(SPELL_CLOAK_OF_SHADOWS) || info->GetMaxDuration() < static_cast<int32>(needMs) ||
        info->CalcPowerCost(bot, info->GetSchoolMask()) > static_cast<int32>(bot->GetPower(POWER_ENERGY)))
        return feint;

    Unit* victim = bot->GetVictim();
    if (victim && bot->IsWithinMeleeRange(victim) && botAI->CanCastSpell(feint.spellId, victim))
    {
        feint.target = victim;
        return feint;
    }

    for (Creature* guardian : low)
    {
        if (bot->IsWithinMeleeRange(guardian) && botAI->CanCastSpell(feint.spellId, guardian))
        {
            feint.target = guardian;
            break;
        }
    }

    return feint;
}

bool YoggSaronNovaNearby(PlayerbotAI* botAI)
{
    return !YoggSaronLowGuardians(botAI->GetBot(), 100.0f,
                                  ULDUAR_YOGG_SARON_SHADOW_NOVA_TRIGGER_RADIUS).empty();
}

bool YoggSaronNovaHold(PlayerbotAI* botAI)
{
    return YoggSaronInPhase1(botAI) ||
           !YoggSaronLowGuardians(botAI->GetBot(), 100.0f, ULDUAR_YOGG_SARON_P1_ROOM_RADIUS).empty();
}

uint32 YoggSaronNovaHurtCount(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    Group* group = bot->GetGroup();
    if (!group)
        return 0;

    std::vector<Creature*> const low = YoggSaronLowGuardians(bot, ULDUAR_YOGG_SARON_NOVA_SOON_HEALTH_PCT,
                                                             ULDUAR_YOGG_SARON_P1_ROOM_RADIUS);
    if (low.empty())
        return 0;

    uint32 count = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!YoggSaronNovaCandidate(member))
            continue;

        uint32 const expected = YoggSaronNovaDamageFrom(low, member);
        if (YoggSaronNovaChained(bot, member, expected) && YoggSaronNovaLeavesNothing(expected, member))
            ++count;
    }

    return count;
}

bool IsYoggSaronShadowAuraPaladin(Player* bot)
{
    YoggSaronEncounterState const* state = bot ? YoggSaronStateOf(bot) : nullptr;
    if (!bot || bot->getClass() != CLASS_PALADIN || !YoggSaronInPhase1Room(bot) || (state && state->roarExpected))
        return false;

    Group* group = bot->GetGroup();

    return group && ElectShadowAuraPaladin(group) == bot;
}

bool YoggSaronShadowAuraHeld(PlayerbotAI* botAI)
{
    return botAI && IsYoggSaronShadowAuraPaladin(botAI->GetBot());
}

bool YoggSaronShadowAuraOtherHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    YoggSaronEncounterState const* state = bot ? YoggSaronStateOf(bot) : nullptr;
    if (!bot || bot->getClass() != CLASS_PALADIN || !YoggSaronInPhase1Room(bot) || (state && state->roarExpected))
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    Player* const elected = ElectShadowAuraPaladin(group);

    return elected && elected != bot;
}

bool YoggSaronBattleRezHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !YoggSaronInPhase1Room(bot))
        return false;

    return !YoggSaronHandoverState(botAI).clearing && YoggSaronInPhase1(botAI);
}

Unit* YoggSaronFormBlockedRebirth(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    ShapeshiftForm const form = bot->GetShapeshiftForm();
    if (bot->getClass() != CLASS_DRUID || PlayerbotAI::IsTank(bot) || (form != FORM_MOONKIN && form != FORM_CAT) ||
        YoggSaronBattleRezHeld(botAI) || YoggSaronBeaconBearHeld(botAI) || YoggSaronExitHoldsCast(botAI, "rebirth"))
        return nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* corpse = context->GetValue<Unit*>("party member to resurrect")->Get();
    if (!corpse || bot->GetExactDist(corpse) > sPlayerbotAIConfig.SpellDistance)
        return nullptr;

    uint32 const spellId = context->GetValue<uint32>("spell id", "rebirth")->Get();
    SpellInfo const* spellInfo = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!spellInfo || !botAI->CanCastSpell(spellId, corpse) ||
        int32(bot->GetPower(POWER_MANA)) < spellInfo->CalcPowerCost(bot, spellInfo->GetSchoolMask()) ||
        !bot->IsWithinLOSInMap(corpse))
        return nullptr;

    return corpse;
}

char const* YoggSaronNovaRaidCover(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->getClass() != CLASS_PALADIN)
        return nullptr;

    if (IsYoggSaronShadowAuraPaladin(bot) && botAI->HasAura("shadow resistance aura", bot, false, true) &&
        botAI->CanCastSpell("aura mastery", bot))
        return "aura mastery";

    return botAI->CanCastSpell("divine sacrifice", bot) ? "divine sacrifice" : nullptr;
}

Player* YoggSaronNovaVictim(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    std::vector<Creature*> const low = YoggSaronLowGuardians(bot, ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT,
                                                             ULDUAR_YOGG_SARON_P1_ROOM_RADIUS);
    if (low.empty())
        return nullptr;

    Player* victim = nullptr;
    int64 worst = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!YoggSaronNovaCandidate(member) || member == bot)
            continue;

        if (bot->GetExactDist2d(member) > sPlayerbotAIConfig.SpellDistance)
            continue;

        uint32 const expected = YoggSaronNovaDamageFrom(low, member);
        if (!YoggSaronNovaChained(bot, member, expected) || !YoggSaronNovaLeavesNothing(expected, member))
            continue;

        uint32 const after = YoggSaronNovaAfterOwnButton(low, member, expected);
        if (member->GetHealth() > after)
            continue;

        int64 const margin = int64(member->GetHealth()) - int64(after);
        if (!victim || margin < worst)
        {
            victim = member;
            worst = margin;
        }
    }

    return victim;
}

bool YoggSaronSacrificeAffordable(Player* caster, Player* victim)
{
    if (!caster || !victim)
        return false;

    std::vector<Creature*> const low = YoggSaronLowGuardians(caster, ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT,
                                                             ULDUAR_YOGG_SARON_P1_ROOM_RADIUS);
    uint32 const own = YoggSaronNovaDamageFrom(low, caster);
    uint32 const moved = YoggSaronNovaDamageFrom(low, victim) * ULDUAR_YOGG_SARON_SACRIFICE_TRANSFER_PCT / 100;
    if (caster->GetHealth() > own + moved)
        return true;

    return false;
}

ObjectGuid NovaGuardian(Player* bot)
{
    std::vector<Creature*> const low = YoggSaronLowGuardians(bot, ULDUAR_YOGG_SARON_NOVA_SOON_HEALTH_PCT,
                                                             ULDUAR_YOGG_SARON_SHADOW_NOVA_TRIGGER_RADIUS);
    Creature* next = nullptr;
    for (Creature* guardian : low)
    {
        if (!next || guardian->GetHealth() < next->GetHealth())
            next = guardian;
    }

    return next ? next->GetGUID() : ObjectGuid::Empty;
}

void AppendYoggSaronTargetExclusions(PlayerbotAI* botAI, GuidSet& exclusions)
{
    if (!BossStateGateLive(botAI, ULD_BOSS_YOGGSARON))
        return;

    std::vector<Creature*> const low =
        YoggSaronLowGuardians(botAI->GetBot(), ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT,
                              ULDUAR_YOGG_SARON_P1_ROOM_RADIUS);

    for (Creature* guardian : low)
    {
        for (Creature* other : low)
        {
            if (other == guardian ||
                other->GetExactDist2d(guardian) > ULDUAR_YOGG_SARON_P1_NOVA_CHAIN_RADIUS)
                continue;

            if (guardian->GetHealth() > other->GetHealth() ||
                (guardian->GetHealth() == other->GetHealth() && other->GetGUID() < guardian->GetGUID()))
            {
                exclusions.insert(guardian->GetGUID());
                break;
            }
        }
    }
}

bool YoggSaronGuardianDiedWithin(Player* bot, uint32 ms)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && state->lastGuardianDeathMs && getMSTimeDiff(state->lastGuardianDeathMs, getMSTime()) < ms;
}
}
