/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "UldDefinitions.h"

#include "BossAuraActions.h"
#include "BossAuraTriggers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Strategy.h"
#include "IgnisActions.h"
#include "UldData.h"
#include "UldEncounterGate.h"
#include "IgnisCommon.h"
#include "IgnisHealing.h"
#include "IgnisKite.h"
#include "IgnisMultipliers.h"
#include "IgnisState.h"
#include "IgnisTriggers.h"

using namespace UldIgnis;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
bool InUlduar(PlayerbotAI* botAI) { return botAI->GetBot()->GetMapId() == ULDUAR_MAP_ID; }

bool IgnisPlacedTank(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (PlayerbotAI::IsMainTank(bot))
    {
        Unit* boss = GetIgnis(botAI);
        return boss && boss->GetVictim() == bot;
    }

    return GetIgnisHeldConstruct(botAI, bot) != nullptr;
}

bool IgnisSlagPotRide(PlayerbotAI* botAI)
{
    return InUlduar(botAI) && IsIgnisSlagPotVictim(botAI->GetBot()) && GetIgnis(botAI);
}

bool IgnisParkedTank(PlayerbotAI* botAI) { return InUlduar(botAI) && IgnisPlacedTank(botAI) && GetIgnis(botAI); }

bool IgnisTankHeld(PlayerbotAI* botAI) { return InUlduar(botAI) && IgnisPlacedTank(botAI) && IsIgnisEngaged(botAI); }

bool IgnisOwnsTargets(PlayerbotAI* botAI) { return InUlduar(botAI) && IsIgnisEngaged(botAI); }

constexpr float ULDUAR_IGNIS_NEAR_RADIUS = 211.0f;

bool NearIgnis(PlayerbotAI* botAI)
{
    return botAI->GetBot()->GetExactDist(ULDUAR_IGNIS_BOSS_ANCHOR) <= ULDUAR_IGNIS_NEAR_RADIUS;
}

void DefineIgnis(EncounterBuilder& e)
{
    e.BetweenPulls(&NearIgnis,
                   [](EncounterBuilder& s)
                   {
                       s.Node(
                           "ignis fire resistance trigger",
                           [](PlayerbotAI* botAI) -> Trigger*
                           { return new BossFireResistanceTrigger(botAI, "ignis the furnace master"); },
                           "ignis fire resistance action",
                           [](PlayerbotAI* botAI) -> Action*
                           { return new BossFireResistanceAction(botAI, "ignis the furnace master"); },
                           ACTION_RAID);
                   });
    e.Node<IgnisScorchedGroundTrigger, IgnisScorchedGroundAction>(ACTION_RAID + 2);

    e.Node<IgnisMainTankPositionTrigger, IgnisMainTankPositionAction>(ACTION_RAID + 4);
    e.Node<IgnisConstructTankTrigger, IgnisConstructTankAction>(ACTION_RAID + 4);
    e.Node<IgnisAttackBrittleConstructTrigger, IgnisAttackBrittleConstructAction>(ACTION_RAID + 3);
    e.Node<IgnisAttackBossTrigger, IgnisAttackBossAction>(ACTION_RAID + 0.5f);
    e.Node<IgnisMoltenConstructAvoidTrigger, IgnisMoltenConstructAvoidAction>(ACTION_EMERGENCY);
    e.Node<IgnisSlagPotHealTrigger, IgnisSlagPotHealAction>(ACTION_EMERGENCY + 1);
    e.Node<IgnisFlameJetsTrigger, IgnisFlameJetsHoldCastAction>(ACTION_EMERGENCY + 2);

    e.Exclusive("ignis", Role::Any, IgnisSlagPotRide);

    e.Block("ignis", Role::Any, IgnisParkedTank, Family::AvoidAoe, {IgnisScorchedGroundAction::Name});

    e.Block("ignis tank movement", Role::Any, IgnisTankHeld,
            Family::Reach | Family::ReachHeal | Family::Charge | Family::Follow | Family::Flee);

    e.OwnTargeting("ignis disable default targeting", Role::Any, IgnisOwnsTargets,
                   Family::DpsAssist | Family::TankAssist | Family::AttackRti);

    e.Multiplier<IgnisFlameJetsHoldCastMultiplier>(Family::Spell);

    e.Tick(&TickIgnis);
}
}

EncounterDefinition const& UldIgnisDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_IGNIS, BossStateGate, &DefineIgnis);
    return definition;
}
