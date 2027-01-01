/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SETHMULTIPLIERS_H
#define PLAYERBOTS_SETHMULTIPLIERS_H

#include "EncounterHelpers.h"
#include "Multiplier.h"
#include "SethShared.h"
#include <string>

// Shared

class SethekkHallsEncounterMultiplier : public Multiplier
{
public:
    SethekkHallsEncounterMultiplier(
        PlayerbotAI* botAI, std::string const& name, SethShared::SethBosses boss)
        : Multiplier(botAI, name), _boss(boss) {}

    float GetValue(Action* action) final
    {
        bool const inProgress = EncounterHelpers::IsBossInProgress(
            bot, MAP_AUCHINDOUN_SETHEKK_HALLS, SethShared::Id(_boss));
        return inProgress ? GetValueInEncounter(action) : 1.0f;
    }

protected:
    virtual float GetValueInEncounter(Action* action) = 0;
    Unit* GetEncounterBoss() { return SethShared::GetSethBoss(bot, _boss); }

private:
    SethShared::SethBosses const _boss;
};

// Trash

class SethekkProphetKeepTremorTotemMultiplier : public Multiplier
{
public:
    SethekkProphetKeepTremorTotemMultiplier(PlayerbotAI* botAI)
        : Multiplier(botAI, "sethekk prophet keep tremor totem") {}
    float GetValue(Action* action) override;
};

// Anzu

class AnzuControlSpellCastingWithSpellBombMultiplier : public Multiplier
{
public:
    AnzuControlSpellCastingWithSpellBombMultiplier(PlayerbotAI* botAI)
        : Multiplier(botAI, "anzu control spell casting with spell bomb") {}
    float GetValue(Action* action) override;
};

// Talon King Ikiss

class TalonKingIkissDelayBloodlustAndHeroismMultiplier : public SethekkHallsEncounterMultiplier
{
public:
    TalonKingIkissDelayBloodlustAndHeroismMultiplier(PlayerbotAI* botAI)
        : SethekkHallsEncounterMultiplier(
            botAI, "talon king ikiss delay bloodlust and heroism",
            SethShared::SethBosses::DATA_IKISS) {}

protected:
    float GetValueInEncounter(Action* action) override;
};

class TalonKingIkissControlMovementMultiplier : public SethekkHallsEncounterMultiplier
{
public:
    TalonKingIkissControlMovementMultiplier(PlayerbotAI* botAI)
        : SethekkHallsEncounterMultiplier(
            botAI, "talon king ikiss control movement", SethShared::SethBosses::DATA_IKISS) {}

protected:
    float GetValueInEncounter(Action* action) override;
};

class TalonKingIkissDontDropTargetMultiplier : public SethekkHallsEncounterMultiplier
{
public:
    TalonKingIkissDontDropTargetMultiplier(PlayerbotAI* botAI)
        : SethekkHallsEncounterMultiplier(
            botAI, "talon king ikiss don't drop target", SethShared::SethBosses::DATA_IKISS) {}

protected:
    float GetValueInEncounter(Action* action) override;
};

#endif
