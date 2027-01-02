/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SilentAction.h"

#include "Event.h"
#include "PlayerbotRepository.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"

bool SilentAction::Execute(Event event)
{
    std::string const param = event.getParam();
    if (param == "on" || param == "off")
    {
        context->GetValue<bool>("silent")->Set(param == "on");
        PlayerbotRepository::instance().Save(botAI);
    }
    else if (!param.empty() && param != "?")
    {
        botAI->TellError(PlayerbotTextMgr::instance().GetBotTextOrDefault(
            "silent_usage", "Usage: silent on, silent off or silent ?", {}));
        return false;
    }

    bool const silent = AI_VALUE(bool, "silent");
    botAI->TellMaster(PlayerbotTextMgr::instance().GetBotTextOrDefault(
        silent ? "silent_on" : "silent_off", silent ? "Silent mode is on." : "Silent mode is off.", {}));
    return true;
}
