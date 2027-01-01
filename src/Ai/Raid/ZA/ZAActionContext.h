/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ZAACTIONCONTEXT_H
#define PLAYERBOTS_ZAACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "ZAActions.h"
#include "ZAHelpers.h"

class RaidZulAmanActionContext : public NamedObjectContext<Action>
{
public:
    RaidZulAmanActionContext()
    {
        // Shared
        Register<ZulAmanResetEncounterStatesAction>("zul'aman reset encounter states");
        Register<ZulAmanRingStrangeGongAction>("zul'aman ring strange gong");

        // Trash
        Register<AmanishiMedicineManMarkWardAction>("amani'shi medicine man mark ward");

        // Akil'zon <Eagle Avatar>
        RegisterNamed<ZulAmanMisdirectBossToMainTankAction>(
            "akil'zon misdirect boss to main tank", ZaHelpers::ZaBosses::DATA_AKILZON);
        RegisterNamed<ZulAmanTanksPositionBossAction>(
            "akil'zon tanks position boss", ZaHelpers::ZaBosses::DATA_AKILZON,
            ZaHelpers::AKILZON_TANK_POSITION);
        RegisterNamed<ZulAmanSpreadRangedAction>(
            "akil'zon spread ranged", ZaHelpers::AKILZON_RANGED_SPREAD_DISTANCE);
        Register<AkilzonMoveToEyeOfTheStormAction>("akil'zon move to eye of the storm");
        Register<AkilzonStartElectricalStormTimerAction>("akil'zon start electrical storm timer");

        // Nalorakk <Bear Avatar>
        Register<NalorakkMisdirectBossToFirstAssistTankAction>(
            "nalorakk misdirect boss to first assist tank");
        Register<NalorakkTanksPositionBossAction>("nalorakk tanks position boss");
        RegisterNamed<ZulAmanSpreadRangedAction>(
            "nalorakk spread ranged", ZaHelpers::NALORAKK_RANGED_SPREAD_DISTANCE);

        // Jan'alai <Dragonhawk Avatar>
        RegisterNamed<ZulAmanMisdirectBossToMainTankAction>(
            "jan'alai misdirect boss to main tank", ZaHelpers::ZaBosses::DATA_JANALAI);
        RegisterNamed<ZulAmanTanksPositionBossAction>(
            "jan'alai tanks position boss", ZaHelpers::ZaBosses::DATA_JANALAI,
            ZaHelpers::JANALAI_TANK_POSITION);
        Register<JanalaiSpreadRangedInCircleAction>("jan'alai spread ranged in circle");
        Register<JanalaiAvoidFireBombsAction>("jan'alai avoid fire bombs");
        Register<JanalaiMarkAmanishiHatchersAction>("jan'alai mark amani'shi hatchers");

        // Halazzi <Lynx Avatar>
        RegisterNamed<ZulAmanMisdirectBossToMainTankAction>(
            "halazzi misdirect boss to main tank", ZaHelpers::ZaBosses::DATA_HALAZZI);
        RegisterNamed<ZulAmanTanksPositionBossAction>(
            "halazzi main tank position boss", ZaHelpers::ZaBosses::DATA_HALAZZI,
            ZaHelpers::HALAZZI_TANK_POSITION);
        Register<HalazziFirstAssistTankAttackSpiritLynxAction>(
            "halazzi first assist tank attack spirit lynx");
        Register<HalazziDpsAttackTotemAndBossAction>("halazzi dps attack totem and boss");

        // Hex Lord Malacrass
        RegisterNamed<ZulAmanMisdirectBossToMainTankAction>(
            "hex lord malacrass misdirect boss to main tank",
            ZaHelpers::ZaBosses::DATA_HEX_LORD_MALACRASS);
        Register<HexLordMalacrassMarkTargetAction>("hex lord malacrass mark target");
        RegisterNamed<ZulAmanRunAwayFromWhirlwindAction>(
            "hex lord malacrass run away from whirlwind",
            ZaHelpers::ZaBosses::DATA_HEX_LORD_MALACRASS);
        Register<HexLordMalacrassMoveAwayFromFreezingTrapAction>(
            "hex lord malacrass move away from freezing trap");

        // Zul'jin
        RegisterNamed<ZulAmanMisdirectBossToMainTankAction>(
            "zul'jin misdirect boss to main tank", ZaHelpers::ZaBosses::DATA_ZULJIN);
        RegisterNamed<ZulAmanTanksPositionBossAction>(
            "zul'jin tanks position boss", ZaHelpers::ZaBosses::DATA_ZULJIN,
            ZaHelpers::ZULJIN_TANK_POSITION);
        RegisterNamed<ZulAmanRunAwayFromWhirlwindAction>(
            "zul'jin run away from whirlwind", ZaHelpers::ZaBosses::DATA_ZULJIN);
        Register<ZuljinHealGrievousThrowTargetToFullAction>(
            "zul'jin heal grievous throw target to full");
        Register<ZuljinMassDispelCreepingParalysisAction>("zul'jin mass dispel creeping paralysis");
        Register<ZuljinPositionRangedForCyclonesAction>("zul'jin position ranged for cyclones");
        RegisterNamed<ZulAmanSpreadRangedAction>(
            "zul'jin spread ranged", ZaHelpers::ZULJIN_DRAGONHAWK_RANGED_SPREAD_DISTANCE);
    }
};

#endif
