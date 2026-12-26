/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ZGTRIGGERS_H
#define PLAYERBOTS_ZGTRIGGERS_H

#include "EncounterHelpers.h"
#include "Trigger.h"
#include "ZGHelpers.h"
#include <string>

class ZulGurubEncounterTrigger : public Trigger
{
public:
    ZulGurubEncounterTrigger(PlayerbotAI* botAI, std::string const name, ZulGurubHelpers::ZulGurubBosses boss,
                             int32 checkInterval = 1)
        : Trigger(botAI, name, checkInterval), _boss(boss)
    {
    }

    bool IsActive() final
    {
        return EncounterHelpers::IsBossInProgress(bot, MAP_ZUL_GURUB, static_cast<uint32>(_boss)) &&
               IsActiveInEncounter();
    }

protected:
    virtual bool IsActiveInEncounter() = 0;

private:
    ZulGurubHelpers::ZulGurubBosses const _boss;
};

class BloodlordMandokirThreateningGazeTrigger : public ZulGurubEncounterTrigger
{
public:
    BloodlordMandokirThreateningGazeTrigger(PlayerbotAI* botAI)
        : ZulGurubEncounterTrigger(botAI, "bloodlord mandokir threatening gaze",
                                   ZulGurubHelpers::ZulGurubBosses::DATA_MANDOKIR)
    {
    }

protected:
    bool IsActiveInEncounter() override;
};

#endif
