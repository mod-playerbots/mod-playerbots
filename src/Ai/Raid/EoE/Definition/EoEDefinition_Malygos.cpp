/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */
#include "EoEDefinitions.h"
#include "EoEEncounter_Adds.h"
#include "EoEEncounter_Drakes.h"
#include "EoEEncounter_Malygos.h"
#include "EoEEncounter_SpeedKill.h"
#include "RaidPrePullSteps.h"
#include "Strategy.h"
#include <algorithm>
#include <cmath>

using namespace EyeOfEternity;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
template <class Row>
class UsefulRow : public Row
{
public:
    template <class... Args>
    UsefulRow(PlayerbotAI* botAI, std::string const& name, bool (*useful)(Player*), Args... args)
        : Row(botAI, name, args...), _useful(useful) {}
    bool isUseful() override { return _useful(this->bot) && Row::isUseful(); }

private:
    bool (*_useful)(Player*);
};

template <class Row, class... Args>
RowAction OnlyIf(bool (*useful)(Player*), Args... args)
{
    return MakeRow<UsefulRow<Row>>(useful, args...);
}

template <uint32 Entry>
bool Rides(Player* bot)
{
    return MountOf(bot, Entry) != nullptr;
}

bool OnPlatform(Player* bot)
{
    MalygosPhase const phase = ViewOf(bot).phase;
    return phase == MalygosPhase::P1 || phase == MalygosPhase::P2 || phase == MalygosPhase::Transition;
}

bool HealersKeepCombatMode(Player* bot) { return OnPlatform(bot) && !ViewOf(bot).speedKill; }

bool HealerLeftCombatMode(Player* bot)
{
    return AiOf(bot)->GetState() == BOT_STATE_NON_COMBAT && bot->IsInCombat() && HealersKeepCombatMode(bot) &&
           PlayerbotAI::IsHeal(bot);
}

bool EnterCombatMode(Player* bot)
{
    AiOf(bot)->ChangeEngine(BOT_STATE_COMBAT);
    return true;
}

bool FightOnPlatform(RaidTankAction& act, Player* bot)
{
    switch (ViewOf(bot).phase)
    {
        case MalygosPhase::P1:
            return FightMalygos(act, bot);
        case MalygosPhase::P2:
            return FightAdds(act, bot);
        default:
            return false;
    }
}

bool SurgePicksDrake(Player* bot) { return InPhase<MalygosPhase::P3>(bot) && IsSurgeTarget(bot); }

bool OffMainTank(Player* bot) { return InPhase<MalygosPhase::P1>(bot) && !AggroOf(bot).mainTank; }
bool OffHeldBoss(Player* bot) { return OffMainTank(bot) && AggroOf(bot).victimIsTank; }
bool HasMalygos(Player* bot) { return InPhase<MalygosPhase::P1>(bot) && AggroOf(bot).victim; }

bool MainTankWaits(Player* bot)
{
    if (!InPhase<MalygosPhase::P1>(bot) || !AggroOf(bot).mainTank)
        return false;

    MalygosAggro const& aggro = AggroOf(bot);
    return aggro.unheld || (ViewOf(bot).speedKill && aggro.victimIsTank && !aggro.victim);
}

bool OnDisk(Player* bot) { return InPhase<MalygosPhase::P2>(bot) && bot->GetVehicle(); }
bool OnFoot(Player* bot) { return InPhase<MalygosPhase::P2>(bot) && !bot->GetVehicle(); }

bool TargetSlides(Player* bot)
{
    Unit* target = InPhase<MalygosPhase::P2>(bot) ? CurrentTargetOf(bot) : nullptr;
    Unit* disk = target ? target->GetVehicleBase() : nullptr;
    return disk && disk->isMoving();
}

bool BehindIsPastEdge(Player* bot)
{
    Unit* target = OnFoot(bot) ? CurrentTargetOf(bot) : nullptr;
    if (!target)
        return false;

    Point const from = At(target);
    float const facing = target->GetOrientation();
    float const side = std::remainder(Bearing(from, At(bot)) - facing, 2.0f * RAID_PI) < 0.0f ? -1.0f : 1.0f;
    float const apart =
        std::max(bot->GetExactDist(target), bot->GetMeleeRange(target) / 2.0f) - bot->GetCombatReach();
    Point const behind = Ahead(from, facing + side * Radians(SET_BEHIND_DEGREES), apart);
    return Distance(behind, MALYGOS_CENTER_POSITION) > MALYGOS_ANTIFALL_RADIUS;
}

bool TargetsAdd(Player* bot)
{
    Unit* target = InPhase<MalygosPhase::P2>(bot) ? CurrentTargetOf(bot) : nullptr;
    return target && target->IsAlive() &&
           (target->GetEntry() == NPC_NEXUS_LORD || target->GetEntry() == NPC_SCION_OF_ETERNITY) &&
           bot->IsWithinCombatRange(target, sPlayerbotAIConfig.SpellDistance + HEALER_ADD_REACH_MARGIN);
}

void TickMalygos(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    ForgetView(bot);
    UpdateThreatBrake(bot);
    TickSpeedKill(bot);
}

void EndMalygosFight(PlayerbotAI* botAI)
{
    ForgetPull(botAI->GetBot());
    EndSpeedKill(botAI->GetBot());
}

bool MalygosGateOpen(PlayerbotAI* botAI, uint32 encounterId)
{
    return BossStateGateOpen(botAI, encounterId) || MountOf(botAI->GetBot(), NPC_WYRMREST_SKYTALON);
}

constexpr EncounterGate MalygosGate{&MalygosGateOpen, &BossStateGateLive, &BossStateGateBetweenPulls};

void DefineMalygos(EncounterBuilder& e)
{
    e.BetweenPulls(&SpeedKillNoticeOpen, [](EncounterBuilder& s) { s.Tick(TickMalygos); });
    e.OnFightEnd(EndMalygosFight);

    RaidRowBuilder rows(e);
    rows.Node("malygos", When(&OnPlatform), "malygos position", Walk(&HoldMalygosSpot), ACTION_MOVE);
    rows.Node("malygos", When(&OnPlatform), "malygos target", Tank(&FightOnPlatform), ACTION_RAID + 1);
    rows.Node("malygos", When(&OnPlatform), "malygos spellsteal", OnlyIf<RaidDoAction>(&OwesSteal, &StealHaste),
              ACTION_RAID + 2);
    rows.Node("malygos healer left combat mode", When(&HealerLeftCombatMode), "malygos healer combat mode",
              Do(&EnterCombatMode), ACTION_EMERGENCY + 4);
    rows.Node("malygos flank", When(&OwesFlank), "malygos position", Walk(&HoldMalygosSpot), ACTION_EMERGENCY + 1);

    rows.Node("malygos power spark", When(&AnyLiveSpark, 200), "malygos pull power spark",
              OnlyIf<RaidDoAction>(&OwesSparkPull, &PullPowerSpark), ACTION_RAID + 3);
    rows.Node("malygos power spark", When(&AnyLiveSpark, 200), "malygos kill power spark",
              OnlyIf<RaidTankAction>(&OwesSparkKill, &KillPowerSpark), ACTION_RAID + 2);
    rows.Node("malygos speed kill burst", When(&OwesBurst), "malygos speed kill burst", Do(&PressBurst),
              ACTION_EMERGENCY + 3);

    rows.Node("malygos summon", When(&SummonForLord, 500), "malygos summon", Do(&SummonOnLord), ACTION_RAID + 3);
    rows.Node("malygos bubble", When(&OwesBubble, 200), "malygos seek bubble", Walk(&SeekBubble),
              ACTION_EMERGENCY + 2);
    rows.Node("malygos surge of power", When(&SurgeUp, 200), "malygos avoid surge of power", AvoidSurge(),
              ACTION_EMERGENCY);
    rows.Node("malygos free disk", When(&OwesDisk, 300), "malygos board disk", BoardDisk(), ACTION_RAID + 4);
    rows.Node("malygos on disk", When(&Rides<NPC_HOVER_DISK>), "malygos ride disk", Tank(&RideDisk), ACTION_RAID + 4);

    rows.Node("malygos drake flight", When(&Rides<NPC_WYRMREST_SKYTALON>), "eoe fly drake", Walk(&FlyDrake),
              ACTION_EMERGENCY);
    rows.Node("malygos drake flight", When(&Rides<NPC_WYRMREST_SKYTALON>), "eoe drake attack", Do(&FightFromDrake),
              ACTION_NORMAL + 5);
    rows.Node("eoe drake surge", When(&SurgePicksDrake), "eoe drake surge shield", Do(&ShieldFromSurge),
              ACTION_EMERGENCY + 5);

    e.Block("malygos", Role::Any, Rule<&OffHeldBoss>, Family::Taunt);
    e.Block("malygos", Role::Any, Rule<&InPhase<MalygosPhase::P1>>,
            Family::Flee | Family::RunAway | Family::Blink | Family::Disengage | Family::Follow);
    e.Block("malygos", Role::Dps, Rule<&InPhase<MalygosPhase::P1>>, Family::DropTarget | Family::DpsAssist);
    e.Block("malygos", Role::Heal, Rule<&HealersKeepCombatMode>, Family::DropTarget);
    e.Block("malygos", Role::Any, Rule<&HasMalygos>, Family::Reach | Family::ReachHeal);
    e.Block("malygos", Role::Any, Rule<&MainTankWaits>, Family::Reach | Family::Charge);
    e.OwnMovement("malygos", Role::Any, Rule<&OffMainTank>, Family::ReachHeal,
                  {"malygos position", "malygos target", "malygos kill power spark"});
    e.Block("malygos", Role::Any, Rule<&OffMainTank>, Family::Charge | Family::TankAssist);

    e.Block("malygos", Role::Any, Rule<&HoldsSummons>, 0, {"force of nature", "army of the dead", "shadowfiend"});
    e.Block("malygos", Role::Any, Rule<&SpeedKillHoldsPetStuns>, 0, {"toggle pet spell"});
    e.LiveMultiplier<RaidVeto>(Family::Spell | Family::Melee, "malygos threat brake", &BrakeVetoes);
    e.Multiplier<RaidVeto>(Family::Spell, "malygos tricks on main tank", &TricksVetoes);
    e.LiveMultiplier<SpeedKillVeto>(Family::AnyAction, "malygos speed kill cooldowns", &HoldsCooldown);
    e.LiveMultiplier<RaidVeto>(Family::Spell | Family::Melee | Family::PetAttack, "malygos speed kill fire",
                               &FireVetoes);
    e.LiveMultiplier<SpeedKillVeto>(Family::Spell, "malygos speed kill duty", &KeepsForDuty);

    e.Block("malygos", Role::Any, Rule<&OnDisk>, Family::Charge);
    e.OwnTargeting("malygos", Role::Dps, Rule<&InPhase<MalygosPhase::P2>>, Family::DpsAssist);
    e.Block("malygos", Role::Any, Rule<&InPhase<MalygosPhase::P2>>, Family::Flee);
    e.Exclusive("malygos", Role::Any, Rule<&OnDisk>, 0, {"malygos ride disk", "malygos target", "leave vehicle"});
    e.Block("malygos", Role::Ranged | Role::Heal, Rule<&OnFoot>, Family::Reach | Family::Follow);
    e.Block("malygos", Role::Any, Rule<&TargetSlides>, Family::SetBehind | Family::TankFace);
    e.Block("malygos", Role::Any, Rule<&BehindIsPastEdge>, Family::SetBehind);
    e.Block("malygos", Role::Any, Rule<&OwesDisk>, Family::Reach | Family::SetBehind);
    e.Block("malygos", Role::Heal, Rule<&TargetsAdd>, Family::DpsAssist);
    e.Multiplier<RaidVeto>(Family::TankAssist, "malygos", &AimsAtScion);

    e.Exclusive("malygos", Role::Any, Rule<&InPhase<MalygosPhase::P3>>, 0, {"eoe fly drake"});
    e.Exclusive("malygos", Role::Any, Rule<&InPhase<MalygosPhase::Transition>>, 0,
                {"malygos position", RaidPrePullStepAction::Name});
}
}

EncounterDefinition const& EoEMalygosDefinition()
{
    static EncounterDefinition const definition(EOE_DATA_MALYGOS, MalygosGate, &DefineMalygos);
    return definition;
}
