/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSShared.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include <algorithm>

namespace ObsidianSanctum
{
namespace
{
constexpr std::size_t PORTAL_SQUAD_HEALERS = 2;

RaidCreatureList creatures({3247.0f, 532.0f, 58.0f, 0.0f}, 250.0f,
                           {NpcId::FlameTsunami, NpcId::TwilightFissure, NpcId::LavaBlaze, NpcId::TwilightWhelp,
                            NpcId::AcolyteOfShadron, NpcId::AcolyteOfVesperon, NpcId::DiscipleOfShadron,
                            NpcId::DiscipleOfVesperon});
}

InstanceScript* OsInstance(Player* bot)
{
    return bot && bot->GetMapId() == OS_MAP_ID ? bot->GetInstanceScript() : nullptr;
}

bool OsFightInProgress(Player* bot, uint32 dataId)
{
    InstanceScript* instance = OsInstance(bot);
    return instance && instance->GetBossState(dataId) == IN_PROGRESS;
}

Creature* OsBoss(Player* bot, uint32 dataId)
{
    InstanceScript* instance = OsInstance(bot);
    Creature* boss = instance ? bot->GetMap()->GetCreature(instance->GetGuidData(dataId)) : nullptr;
    return boss && boss->IsAlive() ? boss : nullptr;
}

Creature* OsBossNear(Player* bot, uint32 dataId, float range)
{
    Creature* boss = OsBoss(bot, dataId);
    return boss && bot->InSamePhase(boss) && bot->IsWithinDist(boss, range) ? boss : nullptr;
}

std::vector<Creature*> OsCreaturesNear(Player* bot, std::vector<uint32> const& entries, float range)
{
    return OsInstance(bot) ? creatures.Near(bot, entries, range) : std::vector<Creature*>();
}

bool HasTwilightShift(Unit const* unit)
{
    return unit && (unit->HasAura(SpellId::TwilightShift) || unit->HasAura(SpellId::TwilightShiftAlt));
}

bool OsTaunt(Player* bot, Unit* target)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    return EncounterHelpers::ClassTauntReady(botAI) && EncounterHelpers::CastClassTaunt(botAI, target);
}

std::string OsTankCallReason(char const* key, char const* text)
{
    return PlayerbotTextMgr::instance().GetBotTextOrDefault(key, text, {});
}

bool OsRedirectWaiting(Player const* bot)
{
    return bot->HasAura(SpellId::Misdirection) || bot->HasAura(SpellId::TricksOfTheTrade);
}

bool OsRedirectRunning(Player const* bot)
{
    return OsRedirectWaiting(bot) || bot->HasAura(SpellId::MisdirectionProc) ||
           bot->HasAura(SpellId::TricksOfTheTradeProc);
}

std::vector<ObjectGuid> OsPortalSquadOf(Player* bot, ObjectGuid lastHealer, std::size_t healersOut)
{
    std::vector<Player*> healers;
    std::vector<Player*> squad;
    Player* secondOffTank = nullptr;
    for (Player* member : LivingRaiders(bot))
    {
        if (!IsDutyBot(member))
            continue;

        if (PlayerbotAI::IsAssistTankOfIndex(member, 1, true))
            secondOffTank = member;
        else if (!PlayerbotAI::IsTank(member))
            (PlayerbotAI::IsHeal(member) ? healers : squad).push_back(member);
    }

    auto const byGuid = [lastHealer](Player const* lhs, Player const* rhs)
    {
        return std::make_pair(lhs->GetGUID() == lastHealer, lhs->GetGUID()) <
               std::make_pair(rhs->GetGUID() == lastHealer, rhs->GetGUID());
    };
    std::sort(healers.begin(), healers.end(), byGuid);
    std::sort(squad.begin(), squad.end(), byGuid);

    std::size_t const out = healers.size() > healersOut ? healersOut : 1;
    std::size_t const in = std::min(PORTAL_SQUAD_HEALERS, healers.size() - std::min(out, healers.size()));
    squad.insert(squad.begin(), healers.begin(), healers.begin() + in);
    if (secondOffTank)
        squad.push_back(secondOffTank);

    std::vector<ObjectGuid> guids;
    for (Player const* member : squad)
        guids.push_back(member->GetGUID());

    return guids;
}

bool OsHealerKeepsCombatMode(Player* bot, uint32 dataId)
{
    if (!bot->IsAlive() || !bot->IsInCombat() || !PlayerbotAI::IsHeal(bot) || !OsFightInProgress(bot, dataId))
        return false;

    // only non-combat mode follows, so a healer who sees no fighter has to go back to it
    std::vector<Player*> const raiders = LivingRaiders(bot);
    return std::any_of(raiders.begin(), raiders.end(),
                       [bot](Player* member)
                       {
                           return member != bot && !PlayerbotAI::IsHeal(member) &&
                                  bot->IsWithinDistInMap(member, sPlayerbotAIConfig.HealDistance) &&
                                  bot->IsWithinLOSInMap(member);
                       });
}

bool OsEnterCombatMode(Player* bot)
{
    AiOf(bot)->ChangeEngine(BOT_STATE_COMBAT);
    return true;
}
}
