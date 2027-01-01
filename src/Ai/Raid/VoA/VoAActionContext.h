/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_VOAACTIONCONTEXT_H
#define PLAYERBOTS_VOAACTIONCONTEXT_H

#include "Action.h"
#include "BossAuraActions.h"
#include "NamedObjectContext.h"
#include "PlayerbotAI.h"
#include "VoAActions.h"

class RaidVoAActionContext : public NamedObjectContext<Action>
{
public:
    RaidVoAActionContext()
    {
        Register<EmalonMarkBossAction>("emalon mark boss action");
        Register<EmalonLightingNovaAction>("emalon lighting nova action");
        Register<EmalonOverchargeAction>("emalon overcharge action");
        Register<EmalonFallFromFloorAction>("emalon fall from floor action");
        Register<BossNatureResistanceAction>(
            "emalon nature resistance action", "emalon the storm watcher");
        Register<BossFireResistanceAction>(
            "koralon fire resistance action", "koralon the flame watcher");
    }
};

#endif
