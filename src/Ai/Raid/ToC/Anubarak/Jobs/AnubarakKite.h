/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKKITE_H
#define PLAYERBOTS_TOCANUBARAKKITE_H

#include "AnubarakCommon.h"

namespace ToCAnubarak
{
struct PlanPath
{
    AnubarakPursuit::Point start;
    std::vector<AnubarakPursuit::Point> const* track = nullptr;
    int from = 0;

    AnubarakPursuit::Point At(float t) const
    {
        int const i = from + static_cast<int>(std::lround(t / AnubarakPursuit::TICK_S));
        return (*track)[static_cast<size_t>(std::clamp(i, 0, static_cast<int>(track->size()) - 1))];
    }
};

enum class AnubarakKiteBranch : uint8
{
    None,
    Patch,
    Ring,
    Hold
};

struct AnubarakKiteStand
{
    Position stand;
    ObjectGuid patch;
    AnubarakKiteBranch branch = AnubarakKiteBranch::None;
};

bool GetAnubarakKiteStand(Player* bot, AnubarakKiteStand& out);
AnubarakKiteStage GetAnubarakKiteStage(Player* kiter, AnubarakKiteBoost* boost = nullptr);

bool AnubarakDashRunningOrReady(Player* bot);
bool AnubarakKiteCatHeld(PlayerbotAI* botAI);
bool AnubarakKiteCatDropDue(PlayerbotAI* botAI);
bool AnubarakMainTankKeepsBear(PlayerbotAI* botAI);
bool AnubarakMainTankBearDue(PlayerbotAI* botAI);
bool AnubarakDemonicCircleDue(PlayerbotAI* botAI);
bool GetAnubarakCircleSpot(PlayerbotAI* botAI, Position& spot);

bool AnubarakKiterKeepsMark(Player* bot);

float KiterRunSpeed(Player* kiter);
AnubarakPursuit::Spike PursuitSpike(Creature* spike);
bool SpeedBoostRunning(Player* kiter);
bool ReadySpeedBoost(Player* kiter, AnubarakKiteBoost& out);
bool UnderHandOfProtection(Unit* unit);
float HandLeftS(Unit* kiter);
bool HandReady(Player* paladin);
uint32 OwnImmunitySpell(Player* kiter);
bool HoldsSideBurrower(Player* player);
bool HandKite(KitePlan const& plan);
float CatchLeftS(KitePlan const& plan);
PlanPath PathFrom(KitePlan const& plan, Player* kiter);
bool KitePatchAvailable(Player* kiter, AnubarakState const& state);
KitePlan& PlanKite(Player* kiter, Creature* spike, AnubarakState& state);
void RefreshKiteStage(Player* kiter, Creature* spike, AnubarakState& state);
}

#endif
