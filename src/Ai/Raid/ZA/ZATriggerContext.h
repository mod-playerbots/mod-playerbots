/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ZATRIGGERCONTEXT_H
#define PLAYERBOTS_ZATRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "ZATriggers.h"

class RaidZulAmanTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidZulAmanTriggerContext()
    {
        // Shared
        Register<ZulAmanNoEncounterInProgressTrigger>("zul'aman no encounter in progress");
        Register<ZulAmanStrangeGongCanBeRungTrigger>("zul'aman strange gong can be rung");

        // Trash
        Register<AmanishiMedicineManSummonedWardTrigger>("amani'shi medicine man summoned ward");

        // Akil'zon <Eagle Avatar>
        RegisterNamed<ZulAmanHunterShouldMisdirectTrigger>(
            "akil'zon hunter should misdirect", ZaHelpers::ZaBosses::DATA_AKILZON);
        Register<AkilzonShouldBeTankedTrigger>("akil'zon should be tanked");
        Register<AkilzonSpreadForStaticDisruptionTrigger>("akil'zon spread for static disruption");
        Register<AkilzonElectricalStormIncomingTrigger>("akil'zon electrical storm incoming");
        Register<AkilzonShouldTrackElectricalStormTrigger>(
            "akil'zon should track electrical storm");

        // Nalorakk <Bear Avatar>
        RegisterNamed<ZulAmanHunterShouldMisdirectTrigger>(
            "nalorakk hunter should misdirect", ZaHelpers::ZaBosses::DATA_NALORAKK);
        Register<NalorakkBothFormsShouldBeTankedTrigger>("nalorakk both forms should be tanked");
        Register<NalorakkSpreadForSurgeTrigger>("nalorakk spread for surge");

        // Jan'alai <Dragonhawk Avatar>
        RegisterNamed<ZulAmanHunterShouldMisdirectTrigger>(
            "jan'alai hunter should misdirect", ZaHelpers::ZaBosses::DATA_JANALAI);
        Register<JanalaiShouldBeTankedTrigger>("jan'alai should be tanked");
        Register<JanalaiSpreadForFlameBreathTrigger>("jan'alai spread for flame breath");
        Register<JanalaiFireBombingTrigger>("jan'alai fire bombing");
        Register<JanalaiAmanishiHatchersSpawnedTrigger>("jan'alai amani'shi hatchers spawned");

        // Halazzi <Lynx Avatar>
        RegisterNamed<ZulAmanHunterShouldMisdirectTrigger>(
            "halazzi hunter should misdirect", ZaHelpers::ZaBosses::DATA_HALAZZI);
        Register<HalazziShouldBeTankedTrigger>("halazzi should be tanked");
        Register<HalazziSpiritLynxHasAppearedTrigger>("halazzi spirit lynx has appeared");
        Register<HalazziShouldFocusAttacksTrigger>("halazzi should focus attacks");

        // Hex Lord Malacrass
        RegisterNamed<ZulAmanHunterShouldMisdirectTrigger>(
            "hex lord malacrass hunter should misdirect",
            ZaHelpers::ZaBosses::DATA_HEX_LORD_MALACRASS);
        Register<HexLordMalacrassShouldPrioritizeAddsTrigger>(
            "hex lord malacrass should prioritize adds");
        Register<HexLordMalacrassChannelingWhirlwindTrigger>(
            "hex lord malacrass channeling whirlwind");
        Register<HexLordMalacrassFreezingTrapPlacedTrigger>(
            "hex lord malacrass freezing trap placed");

        // Zul'jin
        RegisterNamed<ZulAmanHunterShouldMisdirectTrigger>(
            "zul'jin hunter should misdirect", ZaHelpers::ZaBosses::DATA_ZULJIN);
        Register<ZuljinShouldBeTankedTrigger>("zul'jin should be tanked");
        Register<ZuljinChannelingWhirlwindInTrollFormTrigger>(
            "zul'jin channeling whirlwind in troll form");
        Register<ZuljinGrievousThrowOnGroupMemberTrigger>("zul'jin grievous throw on group member");
        Register<ZuljinGrievousThrowOnBotTrigger>("zul'jin grievous throw on bot");
        Register<ZuljinCreepingParalysisInBearFormTrigger>(
            "zul'jin creeping paralysis in bear form");
        Register<ZuljinSummoningCyclonesInEagleFormTrigger>(
            "zul'jin summoning cyclones in eagle form");
        Register<ZuljinSpreadForDragonhawkAoeTrigger>("zul'jin spread for dragonhawk aoe");
    }
};

#endif
