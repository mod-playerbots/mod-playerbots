/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SILENTVALUE_H
#define PLAYERBOTS_SILENTVALUE_H

#include "PlayerbotAIConfig.h"
#include "Value.h"

class PlayerbotAI;

// Silent mode of one bot. Only a choice of a player is saved, so the other bots follow the config default.
class SilentValue : public ManualSetValue<bool>
{
public:
    SilentValue(PlayerbotAI* botAI) : ManualSetValue<bool>(botAI, sPlayerbotAIConfig.SilentByDefault, "silent") {}

    void Set(bool silent) override
    {
        value = silent;
        _chosen = true;
    }

    void Reset() override
    {
        value = defaultValue;
        _chosen = false;
    }

    std::string const Save() override { return !_chosen ? "?" : value ? "on" : "off"; }

    bool Load(std::string const text) override
    {
        Set(text == "on");
        return true;
    }

private:
    bool _chosen = false;
};

#endif
