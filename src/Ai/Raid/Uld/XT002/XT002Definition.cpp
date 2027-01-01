/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"
#include "XT002Carrier.h"
#include "XT002Formation.h"
#include "XT002Guards.h"
#include "XT002Hazards.h"
#include "XT002Healing.h"
#include "XT002Tanks.h"
#include "XT002Targets.h"
#include "XT002Threat.h"

using namespace UldXT002;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr float ULDUAR_XT002_SCRAPYARD_RADIUS = 180.0f;

bool InScrapyard(Player* bot) { return bot->GetExactDist(ULDUAR_XT002_SPAWN) <= ULDUAR_XT002_SCRAPYARD_RADIUS; }
bool OwnsTankBuffs(Player* bot) { return BuffTankOf(bot); }

constexpr HolderBuff BEACON{CLASS_PALADIN, "beacon of light", true};
constexpr HolderBuff SACRED_SHIELD{CLASS_PALADIN, "sacred shield"};
constexpr HolderBuff EARTH_SHIELD{CLASS_SHAMAN, "earth shield"};
constexpr HolderBuff POWER_WORD_SHIELD{CLASS_PRIEST, "power word: shield", false, true};
constexpr HolderBuff RENEW{CLASS_PRIEST, "renew", true};

void DefineXT002(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("xt002 avoid hazard trigger", When(&HazardDodgeDue), "xt002 avoid hazard action",
              Walk(&DodgeHazards, true), ACTION_EMERGENCY);
    rows.Node("xt002 debuff carrier trigger", When(&CarriesDebuff), "xt002 debuff carrier action",
              Walk(&CarryDebuff, true), ACTION_EMERGENCY + 1);
    rows.Node("xt002 pummeller taunt trigger", When(&PummellerToTaunt), "xt002 pummeller taunt action",
              Do(&TauntPummeller), ACTION_RAID + 4);
    rows.Node("xt002 set dps priority trigger", When(&KillOrderDue), "xt002 set dps priority action",
              Tank(&AttackKillOrder), ACTION_RAID + 3);
    rows.Node("xt002 bomb heal trigger", When(&CarrierToReach), "xt002 bomb heal action", Walk(&WalkToCarrier, true),
              ACTION_RAID + 2);
    rows.Node("xt002 bomb carrier heal trigger", When(&CarrierToHeal), "xt002 bomb carrier heal action",
              Do(&HealCarrier), ACTION_RAID + 1.5f);
    rows.Node("xt002 redirect threat trigger", When(&RedirectTank), "xt002 redirect threat action", Do(&RedirectThreat),
              ACTION_RAID + 1);
    rows.Node("xt002 raid position trigger", When(&StandWalkDue), "xt002 raid position action",
              Walk(&WalkToStand), ACTION_RAID);
    rows.Node("xt002 holder beacon trigger", When(BEACON), "xt002 holder beacon action", Cast(BEACON.spell, BEACON),
              ACTION_CRITICAL_HEAL + 7);
    rows.Node("xt002 holder sacred shield trigger", When(SACRED_SHIELD), "xt002 holder sacred shield action",
              Cast(SACRED_SHIELD.spell, SACRED_SHIELD), ACTION_CRITICAL_HEAL + 2);
    rows.Node("xt002 holder earth shield trigger", When(EARTH_SHIELD), "xt002 holder earth shield action",
              Cast(EARTH_SHIELD.spell, EARTH_SHIELD), ACTION_MEDIUM_HEAL + 6);
    rows.Node("xt002 holder power word shield trigger", When(POWER_WORD_SHIELD),
              "xt002 holder power word shield action", Cast(POWER_WORD_SHIELD.spell, POWER_WORD_SHIELD),
              ACTION_MEDIUM_HEAL + 4.5f);
    rows.Node("xt002 holder renew trigger", When(RENEW), "xt002 holder renew action", Cast(RENEW.spell, RENEW),
              ACTION_MEDIUM_HEAL + 4);
    rows.KeepStandingWalk("xt002 standing walk");

    e.BetweenPulls(Rule<&InScrapyard>, [](EncounterBuilder& s) { s.Multiplier<XT002BurstWindow>(Family::AnyAction); });
    e.Multiplier<XT002TargetGuard>(Family::AnyAction);
    e.LiveMultiplier<RaidVeto>(Family::Melee | Family::Spell, "xt002 threat brake", &VetoPastHolder);

    e.Block("xt002 taunt guard", Role::Tank, Rule<&TargetsXT002>, Family::Taunt);
    e.Block("xt002 tank face guard", Role::Tank, Rule<&TargetsXT002>, Family::TankFace);
    e.Block("xt002 home walk", Role::Tank, Rule<&HomeWalkDue>, Family::Reach | Family::Charge);
    e.Block("xt002 hazard behind guard", Role::Melee, Rule<&BehindMeetsHazard>, Family::SetBehind);
    e.Block("xt002 melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});
    e.Block("xt002 class tank buffs", Role::Heal, Rule<&OwnsTankBuffs>, 0,
            {"beacon of light on main tank", "sacred shield on main tank", "earth shield on main tank"});

    e.Tick(&TickXT002);
}
}

EncounterDefinition const& UldXT002Definition()
{
    static EncounterDefinition const definition(ULD_BOSS_XT002, BossStateGate, &DefineXT002);
    return definition;
}
