/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXBURST_H
#define PLAYERBOTS_ULDVEZAXBURST_H

#include "Define.h"

#include <string>

class PlayerbotAI;

namespace UldVezax
{
enum class VezaxBurstCall : uint8
{
    None,
    Use,
    Hold,
    Wait,
    Animus
};

struct VezaxBurstDecision
{
    VezaxBurstCall call = VezaxBurstCall::None;
    uint32 cooldownMs = 0;
};

VezaxBurstDecision VezaxBurstForAnimus(PlayerbotAI* botAI, std::string const& action);
}

#endif
