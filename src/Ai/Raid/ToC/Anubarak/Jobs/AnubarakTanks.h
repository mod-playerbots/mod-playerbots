/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKTANKS_H
#define PLAYERBOTS_TOCANUBARAKTANKS_H

#include "AnubarakCommon.h"

namespace ToCAnubarak
{
enum class AnubarakDragStep : uint8
{
    None,
    Walk,
    Settle
};

struct AnubarakDragLeg
{
    AnubarakDragStep step = AnubarakDragStep::None;
    Position tankSpot;
    bool preStep = false;
};

Creature* GetAnubarakTankPatch(Player* bot, uint8 side);
Position GetAnubarakTankSpot(Player* bot, uint8 side);

Position GetAnubarakBossAnchor(Player* bot);
Position GetAnubarakPickupStand(Player* bot);
Position GetAnubarakPrepullSideStand(Player* bot, uint8 side);
bool GetAnubarakDragAnchor(Player* bot, Position& out);
std::vector<Position> GetAnubarakDragPoints(Player* bot, Creature* boss);
bool GetAnubarakSubmergeSpot(Player* bot, Position& out);
std::vector<Position> GetAnubarakSubmergeDragPoints(Player* bot, Creature* boss, Position const& spot);
AnubarakDragLeg GetAnubarakDragLeg(Player* bot, Creature* boss, Position const& point, bool submerge);
bool GetAnubarakTankStepOut(Player* bot, Creature* boss, Position& out);
bool AnubarakTankPatchLatched(Player* bot);
void RefreshSubmergeSpot(Player* bot, AnubarakState* state);
bool IsAnubarakDragInFlight(PlayerbotAI* botAI);

bool AnubarakTauntWouldSteal(PlayerbotAI* botAI);

struct AnubarakPrepullTanks
{
    ObjectGuid pickup;
    ObjectGuid side[2];
};
AnubarakPrepullTanks GetAnubarakPrepullTanks(Player* bot);

ObjectGuid AnubarakMainTank(Player* bot, Group* group, ObjectGuid const& held);
std::vector<ObjectGuid> RankSideTanks(Player* bot, Group* group, ObjectGuid const& mainTank);

struct AnubarakRangedSide
{
    int8 side = -1;
    bool more = false;
    bool last[2] = {false, false};
    uint8 up[2] = {0, 0};
};
int8 AnubarakWeakerSide(Player* bot, AnubarakState const& state);
uint8 AnubarakSideHeld(Player* bot, AnubarakState const& state, uint8 side);
AnubarakRangedSide GetAnubarakRangedSide(Player* bot, AnubarakState const& state);

int8 HumanOnOtherSpot(Player* bot, ObjectGuid const sides[2], Position const spots[2]);
bool AnubarakSwarmTankDefensiveDue(PlayerbotAI* botAI, Player* bot);
bool AnubarakMainTankHoldsBoss(PlayerbotAI* botAI, Player* bot);
Creature* GetAnubarakDemoralizeTarget(PlayerbotAI* botAI);
}

#endif
