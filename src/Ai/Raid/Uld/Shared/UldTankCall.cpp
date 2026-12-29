/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "UldTankCall.h"

#include "PlayerbotTextMgr.h"

std::string UldTankCallReason(std::string const& textName, std::string const& defaultText, uint32 count)
{
    return PlayerbotTextMgr::instance().GetBotTextOrDefault(textName, defaultText,
                                                            {{"%count", std::to_string(count)}});
}
