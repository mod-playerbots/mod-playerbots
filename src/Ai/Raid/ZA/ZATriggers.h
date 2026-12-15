/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ZATRIGGERS_H
#define PLAYERBOTS_ZATRIGGERS_H

#include "EncounterHelpers.h"
#include "Trigger.h"
#include "ZAHelpers.h"
#include <string>

// Shared

class ZulAmanEncounterTrigger : public Trigger
{
public:
    ZulAmanEncounterTrigger(
        PlayerbotAI* botAI, std::string const& name, ZaHelpers::ZaBosses boss)
        : Trigger(botAI, name), _boss(boss) {}

    bool IsActive() final
    {
        return EncounterHelpers::IsBossInProgress(
            bot, ZaHelpers::ZA_MAP_ID, ZaHelpers::Id(_boss)) && IsActiveInEncounter();
    }

protected:
    virtual bool IsActiveInEncounter() = 0;
    Unit* GetEncounterBoss() { return ZaHelpers::GetZaBoss(bot, _boss); }

private:
    ZaHelpers::ZaBosses const _boss;
};

class ZulAmanNoEncounterInProgressTrigger : public Trigger
{
public:
    ZulAmanNoEncounterInProgressTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "zul'aman no encounter in progress", 1000) {}
    bool IsActive() override;
};

// This trigger is checked every tick even though the gong is rung only once. With a throttle,
// follow would pull the bot back toward its master between checks, before it reaches the gong.
class ZulAmanStrangeGongCanBeRungTrigger : public Trigger
{
public:
    ZulAmanStrangeGongCanBeRungTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "zul'aman strange gong can be rung") {}
    bool IsActive() override;
};

// Used by every boss.
class ZulAmanHunterShouldMisdirectTrigger : public ZulAmanEncounterTrigger
{
public:
    ZulAmanHunterShouldMisdirectTrigger(
        PlayerbotAI* botAI, std::string const& name, ZaHelpers::ZaBosses boss)
        : ZulAmanEncounterTrigger(botAI, name, boss) {}

protected:
    bool IsActiveInEncounter() override;
};

// Trash

class AmanishiMedicineManSummonedWardTrigger : public Trigger
{
public:
    AmanishiMedicineManSummonedWardTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "amani'shi medicine man summoned ward") {}
    bool IsActive() override;
};

// Akil'zon <Eagle Avatar>

class AkilzonShouldBeTankedTrigger : public ZulAmanEncounterTrigger
{
public:
    AkilzonShouldBeTankedTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "akil'zon should be tanked", ZaHelpers::ZaBosses::DATA_AKILZON) {}

protected:
    bool IsActiveInEncounter() override;
};

class AkilzonSpreadForStaticDisruptionTrigger : public ZulAmanEncounterTrigger
{
public:
    AkilzonSpreadForStaticDisruptionTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "akil'zon spread for static disruption", ZaHelpers::ZaBosses::DATA_AKILZON) {}

protected:
    bool IsActiveInEncounter() override;
};

class AkilzonElectricalStormIncomingTrigger : public ZulAmanEncounterTrigger
{
public:
    AkilzonElectricalStormIncomingTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "akil'zon electrical storm incoming", ZaHelpers::ZaBosses::DATA_AKILZON) {}

protected:
    bool IsActiveInEncounter() override;
};

class AkilzonShouldTrackElectricalStormTrigger : public ZulAmanEncounterTrigger
{
public:
    AkilzonShouldTrackElectricalStormTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "akil'zon should track electrical storm", ZaHelpers::ZaBosses::DATA_AKILZON) {}

protected:
    bool IsActiveInEncounter() override;
};

// Nalorakk <Bear Avatar>

class NalorakkBothFormsShouldBeTankedTrigger : public ZulAmanEncounterTrigger
{
public:
    NalorakkBothFormsShouldBeTankedTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "nalorakk both forms should be tanked", ZaHelpers::ZaBosses::DATA_NALORAKK) {}

protected:
    bool IsActiveInEncounter() override;
};

class NalorakkSpreadForSurgeTrigger : public ZulAmanEncounterTrigger
{
public:
    NalorakkSpreadForSurgeTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "nalorakk spread for surge", ZaHelpers::ZaBosses::DATA_NALORAKK) {}

protected:
    bool IsActiveInEncounter() override;
};

// Jan'alai <Dragonhawk Avatar>

class JanalaiShouldBeTankedTrigger : public ZulAmanEncounterTrigger
{
public:
    JanalaiShouldBeTankedTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "jan'alai should be tanked", ZaHelpers::ZaBosses::DATA_JANALAI) {}

protected:
    bool IsActiveInEncounter() override;
};

class JanalaiSpreadForFlameBreathTrigger : public ZulAmanEncounterTrigger
{
public:
    JanalaiSpreadForFlameBreathTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "jan'alai spread for flame breath", ZaHelpers::ZaBosses::DATA_JANALAI) {}

protected:
    bool IsActiveInEncounter() override;
};

class JanalaiFireBombingTrigger : public ZulAmanEncounterTrigger
{
public:
    JanalaiFireBombingTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "jan'alai fire bombing", ZaHelpers::ZaBosses::DATA_JANALAI) {}

protected:
    bool IsActiveInEncounter() override;
};

class JanalaiAmanishiHatchersSpawnedTrigger : public ZulAmanEncounterTrigger
{
public:
    JanalaiAmanishiHatchersSpawnedTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "jan'alai amani'shi hatchers spawned", ZaHelpers::ZaBosses::DATA_JANALAI) {}

protected:
    bool IsActiveInEncounter() override;
};

// Halazzi <Lynx Avatar>

class HalazziShouldBeTankedTrigger : public ZulAmanEncounterTrigger
{
public:
    HalazziShouldBeTankedTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "halazzi should be tanked", ZaHelpers::ZaBosses::DATA_HALAZZI) {}

protected:
    bool IsActiveInEncounter() override;
};

class HalazziSpiritLynxHasAppearedTrigger : public ZulAmanEncounterTrigger
{
public:
    HalazziSpiritLynxHasAppearedTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "halazzi spirit lynx has appeared", ZaHelpers::ZaBosses::DATA_HALAZZI) {}

protected:
    bool IsActiveInEncounter() override;
};

class HalazziShouldFocusAttacksTrigger : public ZulAmanEncounterTrigger
{
public:
    HalazziShouldFocusAttacksTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "halazzi should focus attacks", ZaHelpers::ZaBosses::DATA_HALAZZI) {}

protected:
    bool IsActiveInEncounter() override;
};

// Hex Lord Malacrass

class HexLordMalacrassShouldPrioritizeAddsTrigger : public ZulAmanEncounterTrigger
{
public:
    HexLordMalacrassShouldPrioritizeAddsTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "hex lord malacrass should prioritize adds",
            ZaHelpers::ZaBosses::DATA_HEX_LORD_MALACRASS) {}

protected:
    bool IsActiveInEncounter() override;
};

class HexLordMalacrassChannelingWhirlwindTrigger : public ZulAmanEncounterTrigger
{
public:
    HexLordMalacrassChannelingWhirlwindTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "hex lord malacrass channeling whirlwind",
            ZaHelpers::ZaBosses::DATA_HEX_LORD_MALACRASS) {}

protected:
    bool IsActiveInEncounter() override;
};

class HexLordMalacrassFreezingTrapPlacedTrigger : public ZulAmanEncounterTrigger
{
public:
    HexLordMalacrassFreezingTrapPlacedTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "hex lord malacrass freezing trap placed",
            ZaHelpers::ZaBosses::DATA_HEX_LORD_MALACRASS) {}

protected:
    bool IsActiveInEncounter() override;
};

// Zul'jin

class ZuljinShouldBeTankedTrigger : public ZulAmanEncounterTrigger
{
public:
    ZuljinShouldBeTankedTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "zul'jin should be tanked", ZaHelpers::ZaBosses::DATA_ZULJIN) {}

protected:
    bool IsActiveInEncounter() override;
};

class ZuljinChannelingWhirlwindInTrollFormTrigger : public ZulAmanEncounterTrigger
{
public:
    ZuljinChannelingWhirlwindInTrollFormTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "zul'jin channeling whirlwind in troll form",
            ZaHelpers::ZaBosses::DATA_ZULJIN) {}

protected:
    bool IsActiveInEncounter() override;
};

class ZuljinGrievousThrowOnGroupMemberTrigger : public ZulAmanEncounterTrigger
{
public:
    ZuljinGrievousThrowOnGroupMemberTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "zul'jin grievous throw on group member", ZaHelpers::ZaBosses::DATA_ZULJIN) {}

protected:
    bool IsActiveInEncounter() override;
};

class ZuljinGrievousThrowOnBotTrigger : public ZulAmanEncounterTrigger
{
public:
    ZuljinGrievousThrowOnBotTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "zul'jin grievous throw on bot", ZaHelpers::ZaBosses::DATA_ZULJIN) {}

protected:
    bool IsActiveInEncounter() override;
};

class ZuljinCreepingParalysisInBearFormTrigger : public ZulAmanEncounterTrigger
{
public:
    ZuljinCreepingParalysisInBearFormTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "zul'jin creeping paralysis in bear form", ZaHelpers::ZaBosses::DATA_ZULJIN) {}

protected:
    bool IsActiveInEncounter() override;
};

class ZuljinSummoningCyclonesInEagleFormTrigger : public ZulAmanEncounterTrigger
{
public:
    ZuljinSummoningCyclonesInEagleFormTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "zul'jin summoning cyclones in eagle form", ZaHelpers::ZaBosses::DATA_ZULJIN) {}

protected:
    bool IsActiveInEncounter() override;
};

class ZuljinSpreadForDragonhawkAoeTrigger : public ZulAmanEncounterTrigger
{
public:
    ZuljinSpreadForDragonhawkAoeTrigger(PlayerbotAI* botAI)
        : ZulAmanEncounterTrigger(
            botAI, "zul'jin spread for dragonhawk aoe", ZaHelpers::ZaBosses::DATA_ZULJIN) {}

protected:
    bool IsActiveInEncounter() override;
};

#endif
