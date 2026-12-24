/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronRoar.h"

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
#include "YoggSaronCommon.h"
#include "YoggSaronState.h"
#include "YoggSaronBeacon.h"

namespace UldYoggSaron
{
namespace
{
uint32 YoggSaronMsToRoar(YoggSaronEncounterState const& state, uint32 now)
{
    if (!state.phase3StartMs)
        return std::numeric_limits<uint32>::max();

    uint32 const next = state.lastRoarMs ? state.lastRoarMs + ULDUAR_YOGG_SARON_ROAR_PERIOD_MS
                                         : state.phase3StartMs + ULDUAR_YOGG_SARON_ROAR_FIRST_MS;

    return next > now ? next - now : 0;
}
}

bool YoggSaronRoarExpected(PlayerbotAI* botAI)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(botAI->GetBot());
    return state && state->roarExpected;
}

bool YoggSaronRoarCasting(PlayerbotAI* botAI)
{
    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    if (!yogg || !yogg->IsAlive() || !yogg->HasUnitState(UNIT_STATE_CASTING))
        return false;

    Spell* cast = yogg->GetCurrentSpell(CURRENT_GENERIC_SPELL);

    return cast && cast->m_spellInfo->Id == SPELL_DEAFENING_ROAR;
}

Player* YoggSaronRoarPaladin(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    Group* group = bot->GetGroup();
    if (!state || !state->roarExpected || !group)
        return nullptr;

    uint32 const msToRoar = YoggSaronRoarCasting(botAI) ? 0 : YoggSaronMsToRoar(*state, getMSTime());

    struct Candidate
    {
        Player* player;
        bool ready;
        bool dragging;
        bool aura;
    };
    std::vector<Candidate> candidates;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!IsYoggSaronBot(member) || member->getClass() != CLASS_PALADIN || !member->IsAlive() ||
            member->GetMap() != bot->GetMap() ||
            member->GetPositionZ() < ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT ||
            !member->HasSpell(SPELL_AURA_MASTERY) || !member->HasSpell(SPELL_CONCENTRATION_AURA))
            continue;

        candidates.push_back({member, member->GetSpellHistory()->GetRemainingCooldown(SPELL_AURA_MASTERY) <= msToRoar,
                              YoggSaronBeaconDragging(member) || YoggSaronBeaconReturning(member) != nullptr,
                              member->HasAura(SPELL_CONCENTRATION_AURA, member->GetGUID())});
    }

    auto const best = std::min_element(candidates.begin(), candidates.end(),
                                       [](Candidate const& left, Candidate const& right)
                                       {
                                           return std::make_tuple(!left.ready, left.dragging, !left.aura,
                                                                  left.player->GetGUID()) <
                                                  std::make_tuple(!right.ready, right.dragging, !right.aura,
                                                                  right.player->GetGUID());
                                       });

    return best == candidates.end() ? nullptr : best->player;
}

bool YoggSaronRoarAuraHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_PALADIN)
        return false;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state || !state->roarExpected)
        return false;

    if (bot->HasAura(SPELL_AURA_MASTERY, bot->GetGUID()))
        return true;

    uint32 const now = getMSTime();
    bool const casting = YoggSaronRoarCasting(botAI);
    bool const claimed = state->lastRoarMs && state->roarClaimKey == state->lastRoarMs &&
                         getMSTimeDiff(state->lastRoarMs, now) < ULDUAR_YOGG_SARON_ROAR_PERIOD_MS / 2;
    if (casting ? claimed : YoggSaronMsToRoar(*state, now) > ULDUAR_YOGG_SARON_ROAR_PRESWITCH_MS)
        return false;

    return YoggSaronRoarPaladin(botAI) == bot;
}

void YoggSaronTickRoar(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_PALADIN)
        return;

    state.roarExpected = bot->GetMap()->Is25ManRaid() && YoggSaronInPhase3(botAI) &&
                         YoggKeepersFreedCount(botAI) < ULDUAR_YOGG_SARON_KEEPER_COUNT;
    if (!state.roarExpected)
        return;

    uint32 const now = getMSTime();
    if (!state.phase3StartMs)
        state.phase3StartMs = now;

    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    Spell* cast = yogg && yogg->IsAlive() ? yogg->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    if (!cast || cast->m_spellInfo->Id != SPELL_DEAFENING_ROAR)
        return;

    uint32 const elapsed = static_cast<uint32>(std::max(0, cast->GetCastTime() - cast->GetCastTimeRemaining()));
    uint32 const start = now - elapsed;
    // Signed on purpose: a start a few ms early wraps getMSTimeDiff and lets a second paladin press.
    int32 const sinceLast = static_cast<int32>(start - state.lastRoarMs);
    if (!state.lastRoarMs || sinceLast > static_cast<int32>(ULDUAR_YOGG_SARON_ROAR_PERIOD_MS / 2))
        state.lastRoarMs = start;
}
}
