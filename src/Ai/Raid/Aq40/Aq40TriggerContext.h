/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ40TRIGGERCONTEXT_H
#define PLAYERBOTS_AQ40TRIGGERCONTEXT_H

#include "Aq40Helpers.h"
#include "Aq40Triggers.h"
#include "NamedObjectContext.h"

class RaidAq40TriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidAq40TriggerContext()
    {
        // General
        Register<Aq40NoEncounterInProgressTrigger>("aq40 no encounter in progress");
        RegisterNamed<Aq40TrackerTrigger>(
            "aq40 should track encounter", Aq40Helpers::Aq40Encounter::None);
        RegisterNamed<Aq40TrackerTrigger>(
            "aq40 should assign add tanks", Aq40Helpers::Aq40Encounter::None);
        Register<Aq40StuckMidairTrigger>("aq40 stuck midair after knockback");
        Register<Aq40TankShouldTauntTrigger>("aq40 tank should taunt assigned target");
        Register<Aq40NoAssignedTargetTrigger>("aq40 no assigned target");
        Register<Aq40RangedShouldHoldBossRangeTrigger>("aq40 ranged should hold boss range");

        // The Prophet Skeram
        RegisterNamed<Aq40TrackerTrigger>(
            "the prophet skeram should assign platforms", Aq40Helpers::Aq40Encounter::Skeram);
        Register<TheProphetSkeramRaidMemberMindControlledTrigger>(
            "the prophet skeram raid member mind controlled");
        Register<TheProphetSkeramShouldMoveToPlatformTrigger>(
            "the prophet skeram should move to platform");
        RegisterNamed<Aq40AssignedTargetTrigger>(
            "the prophet skeram should assign dps priority", Aq40Helpers::Aq40Encounter::Skeram);

        // Bug Trio
        Register<BugTrioPoisonCloudNearbyTrigger>("bug trio poison cloud nearby");
        Register<BugTrioBossesTooCloseTrigger>("bug trio bosses too close");
        RegisterNamed<Aq40AssignedTargetTrigger>(
            "bug trio should assign dps priority", Aq40Helpers::Aq40Encounter::Trio);

        // Battleguard Sartura
        Register<BattleguardSarturaWhirlwindNearbyTrigger>("battleguard sartura whirlwind nearby");
        RegisterNamed<Aq40AssignedTargetTrigger>(
            "battleguard sartura should assign dps priority", Aq40Helpers::Aq40Encounter::Sartura);
        RegisterNamed<Aq40TrackerTrigger>(
            "battleguard sartura should mark kill target", Aq40Helpers::Aq40Encounter::Sartura);

        // Fankriss the Unyielding
        RegisterNamed<Aq40TrackerTrigger>(
            "fankriss the unyielding should swap tanks", Aq40Helpers::Aq40Encounter::Fankriss);
        RegisterNamed<Aq40TrackerTrigger>(
            "fankriss the unyielding should mark kill target",
            Aq40Helpers::Aq40Encounter::Fankriss);
        Register<FankrissTheUnyieldingBossShouldBeTankedTrigger>(
            "fankriss the unyielding boss should be tanked");
        Register<FankrissTheUnyieldingSpawnShouldBeTankedTrigger>(
            "fankriss the unyielding spawn should be tanked");

        // Viscidus
        Register<ViscidusToxinCloudNearbyTrigger>("viscidus toxin cloud nearby");
        Register<ViscidusShouldBeFrozenTrigger>("viscidus should be frozen");
        Register<ViscidusIsFrozenTrigger>("viscidus is frozen");
        Register<ViscidusTankInToxinCloudsTrigger>("viscidus tank in toxin clouds");
        Register<ViscidusMeleeNearToxinCloudsTrigger>("viscidus melee near toxin clouds");
        Register<ViscidusRangedShouldHoldRingTrigger>("viscidus ranged should hold ring");
        RegisterNamed<Aq40AssignedTargetTrigger>(
            "viscidus should assign dps priority", Aq40Helpers::Aq40Encounter::Viscidus);
        Register<ViscidusMeleeNeedsFrostOilTrigger>("viscidus melee needs frost oil");
        Register<ViscidusShamanNeedsCleansingTotemTrigger>("viscidus shaman needs cleansing totem");

        // Princess Huhuran
        RegisterNamed<Aq40TrackerTrigger>(
            "princess huhuran should assign soakers", Aq40Helpers::Aq40Encounter::Huhuran);
        RegisterNamed<Aq40TrackerTrigger>(
            "princess huhuran should swap tanks", Aq40Helpers::Aq40Encounter::Huhuran);
        Register<PrincessHuhuranSoakerTooFarTrigger>("princess huhuran soaker too far");
        Register<PrincessHuhuranRangedShouldSpreadTrigger>("princess huhuran ranged should spread");
        Register<PrincessHuhuranFrenziedTrigger>("princess huhuran frenzied");
        Register<PrincessHuhuranWyvernStingOnTankTrigger>("princess huhuran wyvern sting on tank");
        RegisterNamed<Aq40AssignedTargetTrigger>(
            "princess huhuran should assign dps priority", Aq40Helpers::Aq40Encounter::Huhuran);

        // Twin Emperors
        Register<TwinEmperorsWarlockShouldTakeStartSpotTrigger>(
            "twin emperors warlock should take start spot");
        RegisterNamed<Aq40TrackerTrigger>(
            "twin emperors should assign roles", Aq40Helpers::Aq40Encounter::Twins);
        Register<TwinEmperorsExplodingBugNearbyTrigger>("twin emperors exploding bug nearby");
        Register<TwinEmperorsInBlizzardTrigger>("twin emperors in blizzard");
        Register<EmperorVeklorArcaneBurstRangeTrigger>("emperor vek'lor arcane burst range");
        Register<EmperorVeknilashChoosingTargetAfterTeleportTrigger>(
            "emperor vek'nilash choosing target after teleport");
        Register<TwinEmperorsEmperorCannotReachTargetTrigger>(
            "twin emperors emperor cannot reach target");
        Register<TwinEmperorsNonTankHasEmperorAggroTrigger>(
            "twin emperors non-tank has emperor aggro");
        Register<EmperorVeknilashHittingTankTrigger>("emperor vek'nilash hitting tank");
        Register<EmperorVeklorWarlockTankLowHealthTrigger>(
            "emperor vek'lor warlock tank low health");
        Register<EmperorVeklorHeldByWrongPlayerTrigger>("emperor vek'lor held by wrong player");
        Register<TwinEmperorsTanksShouldHoldPlatformsTrigger>(
            "twin emperors tanks should hold platforms");
        Register<EmperorVeklorWarlockTankOutOfRangeTrigger>(
            "emperor vek'lor warlock tank out of range");
        Register<TwinEmperorsTeleportImminentTrigger>("twin emperors teleport imminent");
        Register<TwinEmperorsDpsShouldPositionTrigger>("twin emperors dps should position");
        Register<TwinEmperorsHealersShouldPositionTrigger>("twin emperors healers should position");
        Register<TwinEmperorsHealerShouldFocusEmperorTargetsTrigger>(
            "twin emperors healer should focus emperor targets");
        Register<TwinEmperorsWarlockPetActiveTrigger>("twin emperors warlock pet active");
        Register<TwinEmperorsWarlockWaitingTrigger>("twin emperors warlock waiting");
        Register<EmperorVeklorShouldBeTankedByWarlockTrigger>(
            "emperor vek'lor should be tanked by warlock");
        Register<EmperorVeklorTankInShoutRangeTrigger>("emperor vek'lor tank in shout range");
        RegisterNamed<Aq40AssignedTargetTrigger>(
            "twin emperors should assign dps priority", Aq40Helpers::Aq40Encounter::Twins);

        // Ouro
        Register<OuroFrontalConeTrigger>("ouro frontal cone");
        Register<OuroDirtMoundNearbyTrigger>("ouro dirt mound nearby");
        RegisterNamed<Aq40TrackerTrigger>(
            "ouro should accept new main tank", Aq40Helpers::Aq40Encounter::Ouro);
        RegisterNamed<Aq40AssignedTargetTrigger>(
            "ouro should assign dps priority", Aq40Helpers::Aq40Encounter::Ouro);

        // C'Thun
        Register<CthunPullerShouldWalkInTrigger>("c'thun puller should walk in");
        Register<CthunRaidShouldTrailPullerTrigger>("c'thun raid should trail puller");
        RegisterNamed<Aq40TrackerTrigger>(
            "eye of c'thun should track dark glare", Aq40Helpers::Aq40Encounter::Cthun);
        RegisterNamed<Aq40TrackerTrigger>(
            "c'thun should assign spots", Aq40Helpers::Aq40Encounter::Cthun);
        RegisterNamed<Aq40TrackerTrigger>(
            "c'thun should assign tentacle killers", Aq40Helpers::Aq40Encounter::Cthun);
        RegisterNamed<Aq40TrackerTrigger>(
            "c'thun should assign giant claw tanks", Aq40Helpers::Aq40Encounter::Cthun);
        Register<CthunOnSpitOutCircleTrigger>("c'thun on spit-out circle");
        Register<CthunShouldLeaveStomachTrigger>("c'thun should leave stomach");
        Register<EyeOfCthunDarkGlareIncomingTrigger>("eye of c'thun dark glare incoming");
        Register<EyeOfCthunPullerHoldingTrigger>("eye of c'thun puller holding");
        Register<EyeOfCthunOutOfAssignedSpotTrigger>("eye of c'thun out of assigned spot");
        Register<CthunOutOfStackTrigger>("c'thun out of stack");
        Register<CthunMeleeShouldCloseInForBurnTrigger>("c'thun melee should close in for burn");
        Register<CthunMeleeOutOfBurnRangeTrigger>("c'thun melee out of burn range");
        Register<CthunHealersShouldDamageCthunTrigger>("c'thun healers should damage c'thun");
        Register<CthunHealersShouldDamageFleshTentaclesTrigger>(
            "c'thun healers should damage flesh tentacles");
        Register<CthunShouldAssignDpsPriorityTrigger>("c'thun should assign dps priority");
    }
};

#endif
