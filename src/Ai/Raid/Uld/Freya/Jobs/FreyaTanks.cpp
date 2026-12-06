/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaTanks.h"

#include "Creature.h"
#include "FreyaHazards.h"
#include "FreyaTargets.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "UldScripts.h"
#include "Unit.h"

#include <algorithm>
#include <utility>
#include <vector>

using namespace EncounterHelpers;

namespace UldFreya
{
static Unit* GetFreyaTankTrioTarget(FreyaWaveState const& state, Unit* currentTarget)
{
    Unit* best = nullptr;
    for (Unit* member : state.LivingTrio())
    {
        if (FreyaTrioSyncSuppress(state, member))
            continue;

        if (!best || member->GetHealthPct() > best->GetHealthPct())
            best = member;
    }

    if (!best || !currentTarget || currentTarget == best)
        return best;

    for (Unit* member : state.LivingTrio())
    {
        if (member != currentTarget || FreyaTrioSyncSuppress(state, member))
            continue;

        if (best->GetHealthPct() - member->GetHealthPct() < ULDUAR_FREYA_TANK_TRIO_SWITCH_PCT)
            return member;

        break;
    }

    return best;
}

Unit* GetFreyaTankTarget(PlayerbotAI* botAI, FreyaWaveState const& state, Unit* currentTarget)
{
    Player* bot = botAI->GetBot();
    Unit* freya = GetFreyaScanUnitByEntry(botAI, NPC_FREYA);

    if (PlayerbotAI::IsMainTank(bot))
    {
        Unit* storm = state.stormLasher;
        if (storm && storm->IsAlive() && !FreyaTrioSyncSuppress(state, storm) && bot->IsWithinMeleeRange(storm))
            return storm;

        return freya;
    }

    if (!PlayerbotAI::IsAssistTankOfIndex(bot, 0, true))
        return nullptr;

    if (state.snaplasher && state.snaplasher->IsAlive())
        return state.snaplasher;

    if (state.conservator && state.conservator->IsAlive())
        return state.conservator;

    if (Unit* member = GetFreyaTankTrioTarget(state, currentTarget))
        return member;

    if (Unit* lasher = GetFreyaLocalLasherTarget(botAI, state, currentTarget, ULDUAR_FREYA_MELEE_LASHER_RANGE))
        return lasher;

    return freya;
}

Player* GetFreyaLooseLasherVictim(Unit* lasher)
{
    if (!lasher || !lasher->IsAlive() || lasher->GetEntry() != NPC_DETONATING_LASHER)
        return nullptr;

    Unit* victim = lasher->GetVictim();
    Player* player = victim ? victim->ToPlayer() : nullptr;
    if (!player || PlayerbotAI::IsTank(player))
        return nullptr;

    return player;
}

bool TryFreyaLasherPickup(PlayerbotAI* botAI, FreyaWaveState const& state)
{
    Player* bot = botAI->GetBot();

    std::vector<Unit*> loose;
    std::vector<std::pair<Player*, uint32>> hitCounts;
    for (Unit* lasher : state.detonatingLashers)
    {
        Player* victim = GetFreyaLooseLasherVictim(lasher);
        if (!victim)
            continue;

        loose.push_back(lasher);
        auto const counted = std::find_if(hitCounts.begin(), hitCounts.end(),
                                          [victim](auto const& entry) { return entry.first == victim; });
        if (counted == hitCounts.end())
            hitCounts.emplace_back(victim, 1);
        else
            ++counted->second;
    }

    if (loose.empty())
        return false;

    Unit* freya = GetFreyaScanUnitByEntry(botAI, NPC_FREYA);

    Player* rescue = nullptr;
    uint32 mostHits = 0;
    for (auto const& [member, count] : hitCounts)
    {
        if (count > mostHits && (!freya || freya->GetVictim() != member) &&
            bot->GetExactDist2d(member) <= ULDUAR_FREYA_RIGHTEOUS_DEFENSE_RANGE && bot->IsWithinLOSInMap(member))
        {
            rescue = member;
            mostHits = count;
        }
    }

    if (rescue && botAI->CanCastSpell("righteous defense", rescue))
        return botAI->CastSpell("righteous defense", rescue);

    bool const freyaClear =
        !freya || bot->GetExactDist2d(freya) > ULDUAR_FREYA_LASHER_SHOUT_RADIUS + freya->GetCombatReach();
    auto const inShout = [bot](Unit* lasher)
    { return bot->GetExactDist2d(lasher) <= ULDUAR_FREYA_LASHER_SHOUT_RADIUS; };
    if (freyaClear && std::count_if(loose.begin(), loose.end(), inShout) >= 2)
    {
        for (char const* shout : {"challenging shout", "challenging roar"})
        {
            if (botAI->CanCastSpell(shout, bot))
                return botAI->CastSpell(shout, bot);
        }
    }

    if (!ClassTauntReady(botAI))
        return false;

    Unit* nearest = nullptr;
    for (Unit* lasher : loose)
    {
        float const dist = bot->GetExactDist2d(lasher);
        if (dist <= ULDUAR_FREYA_LASHER_TAUNT_RANGE && (!nearest || dist < bot->GetExactDist2d(nearest)) &&
            bot->IsWithinLOSInMap(lasher))
            nearest = lasher;
    }

    return nearest && CastClassTaunt(botAI, nearest);
}

Player* GetFreyaRedirectTank(PlayerbotAI* botAI, Player* bot, Unit*& dumpTarget)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Unit* snaplasher = nullptr;
    Unit* conservator = nullptr;
    Unit* freya = nullptr;
    for (ObjectGuid const& guid : GetFreyaScan(botAI).PossibleTargets())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        switch (unit->GetEntry())
        {
            case NPC_SNAPLASHER:
                if (!snaplasher)
                    snaplasher = unit;
                break;
            case NPC_ANCIENT_CONSERVATOR:
                if (!conservator)
                    conservator = unit;
                break;
            case NPC_FREYA:
                if (!freya)
                    freya = unit;
                break;
            default:
                break;
        }
    }

    if (snaplasher || conservator)
    {
        if (Player* assistTank = GetGroupAssistTank(bot, 0))
        {
            dumpTarget = snaplasher ? snaplasher : conservator;
            return assistTank;
        }
    }

    dumpTarget = freya;

    if (freya)
    {
        if (Unit* victim = freya->GetVictim())
        {
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            {
                Player* member = ref->GetSource();
                if (!member || !member->IsAlive() || member == bot)
                    continue;

                if (PlayerbotAI::IsTank(member) && member == victim)
                    return member;
            }
        }
    }

    return GetGroupMainTank(bot);
}

bool IsFreyaTankAddsDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    return PlayerbotAI::IsMainTank(bot) || PlayerbotAI::IsAssistTankOfIndex(bot, 0, true);
}

bool IsFreyaRedirectThreatDue(PlayerbotAI* botAI, Player* bot)
{
    if (bot->getClass() != CLASS_HUNTER && bot->getClass() != CLASS_ROGUE)
        return false;

    Unit* boss = GetFreyaScan(botAI).Boss();

    return boss && boss->IsAlive();
}

bool IsFreyaTankHoldDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (!PlayerbotAI::IsMainTank(bot) || boss->GetVictim() != bot)
        return false;

    if (boss->GetExactDist2d(&ULDUAR_FREYA_TANK_ANCHOR) <= ULDUAR_FREYA_TANK_LEASH)
        return false;

    std::vector<Position> const bombs = GetFreyaNatureBombPositions(
        bot, bot->GetExactDist2d(&ULDUAR_FREYA_TANK_ANCHOR) + ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS);
    for (Position const& bomb : bombs)
        if (bomb.GetExactDist2d(&ULDUAR_FREYA_TANK_ANCHOR) < ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS)
            return false;

    return !FreyaWalkCrossesNatureBomb(bot->GetPosition(), ULDUAR_FREYA_TANK_ANCHOR, bombs,
                                       ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS);
}
}
