/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYTANKS_H
#define PLAYERBOTS_ULDIRONASSEMBLYTANKS_H

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
class IronAssemblyTankAction : public AttackAction
{
public:
    IronAssemblyTankAction(PlayerbotAI* botAI, std::string const& name) : AttackAction(botAI, name) {}
    bool Execute(Event event) override;

private:
    bool WalkTo(Position const& spot, float tolerance, bool backwards = false);
    bool Step(Position const& spot, bool backwards = false);

    bool _spotReached = false;
    bool _pullingToRune = false;
    bool _stallSeen = false;
    StandingWalk _standing;
};

Player* OtherTankOn(Unit* boss, Player* member);
bool SwappedOut(Player* member, Unit* steelbreaker);
bool TankHolds(Unit* boss, Player* tank);

std::vector<Player*> const& TanksOf(Player* bot);
Unit* AssignedBoss(Player* bot);
std::vector<Position> BrundirStops();
Player* SteelbreakerTank(Player* bot);

Position DesignedSpot(Unit* boss);
std::optional<Position> BossRuneOfPower(Player* bot, Unit* boss);
std::optional<Position> BossTankSpot(Player* bot, Unit* boss);
std::optional<CouncilSpot> const& TankSpotOf(Player* bot);
bool RuneRepaysWalk(Unit* walker, SoakRune const& soak, float distance);
bool RuneReachesFocus(Player* bot, SoakRune const& soak);

bool TankDue(Player* bot);
bool TankWalking(Player* bot);
bool AreaThreatHeld(Player* bot);
Unit* UnheldMember(Player* bot);
bool TauntUnheld(Player* bot);
}

#endif
