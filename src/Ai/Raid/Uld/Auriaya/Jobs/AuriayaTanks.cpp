/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AuriayaTanks.h"

#include "AiObjectContext.h"
#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Unit.h"

#include <algorithm>
#include <vector>

using namespace EncounterHelpers;

namespace UldAuriaya
{
Unit* GetAuriayaLooseSentry(PlayerbotAI* botAI, Player* tank)
{
    enum LooseRank
    {
        ON_NON_TANK,
        OUT_OF_COMBAT,
        ON_OTHER_TANK,
        NOT_LOOSE
    };

    Unit* pick = nullptr;
    LooseRank pickRank = NOT_LOOSE;
    float pickDistance = 0.0f;
    for (Unit* sentry : CollectPossibleTargetsByEntry(botAI->GetBot(), NPC_AURIAYA_SANCTUM_SENTRY))
    {
        Unit* victim = sentry->GetVictim();
        if (victim == tank)
            continue;

        LooseRank rank = ON_NON_TANK;
        if (!victim || !sentry->IsInCombat())
            rank = OUT_OF_COMBAT;
        else if (Player* player = victim->ToPlayer(); player && PlayerbotAI::IsTank(player))
            rank = ON_OTHER_TANK;

        float const distance = tank->GetExactDist2d(sentry);
        if (rank < pickRank || (rank == pickRank && distance < pickDistance))
        {
            pick = sentry;
            pickRank = rank;
            pickDistance = distance;
        }
    }

    return pick;
}

bool InAuriayaSentryTauntReach(Player* tank, Unit* sentry)
{
    return tank->GetExactDist2d(sentry) <= ULDUAR_AURIAYA_SENTRY_TAUNT_REACH && tank->IsWithinLOSInMap(sentry);
}

Unit* GetAuriayaOffTankSentry(Player* bot)
{
    Player* offTank = GetGroupAssistTank(bot, 0);
    if (!offTank || !offTank->IsInMap(bot))
        return nullptr;

    Unit* victim = offTank->GetVictim();
    if (victim && victim->IsAlive() && victim->GetEntry() == NPC_AURIAYA_SANCTUM_SENTRY)
        return victim;

    return GET_PLAYERBOT_AI(offTank) ? GetAuriayaOffTankHoldSentry(offTank) : nullptr;
}

Unit* GetAuriayaOffTankHoldSentry(Player* tank)
{
    Unit* pick = nullptr;
    bool pickOnTank = false;
    float pickDistance = 0.0f;
    for (Unit* sentry : CollectPossibleTargetsByEntry(tank, NPC_AURIAYA_SANCTUM_SENTRY))
    {
        Unit* victim = sentry->GetVictim();
        if (!victim || !sentry->IsInCombat())
            continue;

        bool const onTank = victim == tank;
        float const distance = tank->GetExactDist2d(sentry);
        if (!pick || (onTank && !pickOnTank) || (onTank == pickOnTank && distance < pickDistance))
        {
            pick = sentry;
            pickOnTank = onTank;
            pickDistance = distance;
        }
    }

    return pick;
}

bool AuriayaOffTankHoldsSentries(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return IsAuriayaEngaged(botAI) && PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) &&
           !CollectPossibleTargetsByEntry(bot, NPC_AURIAYA_SANCTUM_SENTRY).empty();
}

bool AuriayaMainTankAlone(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return PlayerbotAI::IsMainTank(bot) && IsAuriayaEngaged(botAI) && !GetGroupAssistTank(bot, 0);
}

Unit* GetAuriayaMainTankSentry(Player* tank)
{
    std::vector<Unit*> const sentries = CollectPossibleTargetsByEntry(tank, NPC_AURIAYA_SANCTUM_SENTRY);
    auto const held = std::count_if(sentries.begin(), sentries.end(),
                                    [tank](Unit* sentry) { return sentry->GetVictim() == tank; });

    Unit* pick = nullptr;
    float pickDistance = ULDUAR_AURIAYA_MAINTANK_TAUNT_REACH;
    if (held < ULDUAR_AURIAYA_MAINTANK_MAX_SENTRIES)
    {
        for (Unit* sentry : sentries)
        {
            Unit* victim = sentry->GetVictim();
            if (!victim || victim == tank || !sentry->IsInCombat())
                continue;

            if (Player* player = victim->ToPlayer(); player && PlayerbotAI::IsTank(player))
                continue;

            float const distance = tank->GetExactDist2d(sentry);
            if (distance <= pickDistance && tank->IsWithinLOSInMap(sentry))
            {
                pick = sentry;
                pickDistance = distance;
            }
        }
    }

    return pick;
}

bool IsAuriayaSentryTauntDue(PlayerbotAI* botAI, Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    if (!IsAuriayaEngaged(botAI))
        return false;

    if (!PlayerbotAI::IsAssistTankOfIndex(bot, 0, true))
        return false;

    Unit* sentry = GetAuriayaLooseSentry(botAI, bot);
    if (!sentry)
        return false;

    return !InAuriayaSentryTauntReach(bot, sentry) || EncounterHelpers::ClassTauntReady(botAI);
}

bool IsAuriayaOffTankTargetDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (!AuriayaOffTankHoldsSentries(botAI))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && target->IsAlive() && target->GetEntry() == NPC_AURIAYA_SANCTUM_SENTRY)
        return false;

    return GetAuriayaOffTankHoldSentry(bot) != nullptr;
}

bool IsAuriayaMainTankSentryDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (!AuriayaMainTankAlone(botAI))
        return false;

    if (AI_VALUE(Unit*, "current target") != GetAuriaya(botAI))
        return true;

    return EncounterHelpers::ClassTauntReady(botAI) && GetAuriayaMainTankSentry(bot);
}
}
