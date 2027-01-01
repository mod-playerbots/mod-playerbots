/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SETHTRIGGERS_H
#define PLAYERBOTS_SETHTRIGGERS_H

#include "EncounterHelpers.h"
#include "SethShared.h"
#include "Trigger.h"
#include <string>

// Shared

class SethekkHallsEncounterTrigger : public Trigger
{
public:
    SethekkHallsEncounterTrigger(
        PlayerbotAI* botAI, std::string const& name, SethShared::SethBosses boss)
        : Trigger(botAI, name), _boss(boss) {}

    bool IsActive() final
    {
        return EncounterHelpers::IsBossInProgress(
            bot, MAP_AUCHINDOUN_SETHEKK_HALLS, SethShared::Id(_boss)) && IsActiveInEncounter();
    }

protected:
    virtual bool IsActiveInEncounter() = 0;
    Unit* GetEncounterBoss() { return SethShared::GetSethBoss(bot, _boss); }

private:
    SethShared::SethBosses const _boss;
};

class SethekkHallsNoEncounterInProgressTrigger : public Trigger
{
public:
    SethekkHallsNoEncounterInProgressTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "sethekk halls no encounter in progress", 1000) {}
    bool IsActive() override;
};

// Trash

class TimeLostControllerDropsCharmingTotemTrigger : public Trigger
{
public:
    TimeLostControllerDropsCharmingTotemTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "time-lost controller drops charming totem") {}
    bool IsActive() override;
};

class SethekkProphetCastsFearTrigger : public Trigger
{
public:
    SethekkProphetCastsFearTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "sethekk prophet casts fear") {}
    bool IsActive() override;
};

// Darkweaver Syth

class DarkweaverSythBossSummonsElementalsTrigger : public SethekkHallsEncounterTrigger
{
public:
    DarkweaverSythBossSummonsElementalsTrigger(PlayerbotAI* botAI)
        : SethekkHallsEncounterTrigger(
            botAI, "darkweaver syth boss summons elementals",
            SethShared::SethBosses::DATA_DARKWEAVER_SYTH) {}

protected:
    bool IsActiveInEncounter() override;
};

// Anzu

class AnzuEncounterHasTwoPhasesTrigger : public SethekkHallsEncounterTrigger
{
public:
    AnzuEncounterHasTwoPhasesTrigger(PlayerbotAI* botAI)
        : SethekkHallsEncounterTrigger(
            botAI, "anzu encounter has two phases", SethShared::SethBosses::DATA_ANZU) {}

protected:
    bool IsActiveInEncounter() override;
};

class AnzuBirdSpiritsProvideBuffsTrigger : public SethekkHallsEncounterTrigger
{
public:
    AnzuBirdSpiritsProvideBuffsTrigger(PlayerbotAI* botAI)
        : SethekkHallsEncounterTrigger(
            botAI, "anzu bird spirits provide buffs", SethShared::SethBosses::DATA_ANZU) {}

protected:
    bool IsActiveInEncounter() override;
};

// Talon King Ikiss

class TalonKingIkissShouldBeTankedTrigger : public SethekkHallsEncounterTrigger
{
public:
    TalonKingIkissShouldBeTankedTrigger(PlayerbotAI* botAI)
        : SethekkHallsEncounterTrigger(
            botAI, "talon king ikiss should be tanked", SethShared::SethBosses::DATA_IKISS) {}

protected:
    bool IsActiveInEncounter() override;
};

class TalonKingIkissRangedShouldStayNearTankTrigger : public SethekkHallsEncounterTrigger
{
public:
    TalonKingIkissRangedShouldStayNearTankTrigger(PlayerbotAI* botAI)
        : SethekkHallsEncounterTrigger(
            botAI, "talon king ikiss ranged should stay near tank",
            SethShared::SethBosses::DATA_IKISS) {}

protected:
    bool IsActiveInEncounter() override;
};

class TalonKingIkissBossCastingArcaneExplosionTrigger : public SethekkHallsEncounterTrigger
{
public:
    TalonKingIkissBossCastingArcaneExplosionTrigger(PlayerbotAI* botAI)
        : SethekkHallsEncounterTrigger(
            botAI, "talon king ikiss boss casting arcane explosion",
            SethShared::SethBosses::DATA_IKISS) {}

protected:
    bool IsActiveInEncounter() override;
};

class TalonKingIkissOutOfLosTrigger : public SethekkHallsEncounterTrigger
{
public:
    TalonKingIkissOutOfLosTrigger(PlayerbotAI* botAI)
        : SethekkHallsEncounterTrigger(
            botAI, "talon king ikiss out of los", SethShared::SethBosses::DATA_IKISS) {}

protected:
    bool IsActiveInEncounter() override;
};

#endif
