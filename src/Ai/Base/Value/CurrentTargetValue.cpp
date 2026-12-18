/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "CurrentTargetValue.h"
#include "AiObjectContext.h"
#include "Playerbots.h"

CurrentTargetValue* CurrentTargetValue::GetCurrent(AiObjectContext* context)
{
    return static_cast<CurrentTargetValue*>(context->GetValue<Unit*>("current target"));
}

Unit* CurrentTargetValue::Get()
{
    if (selection.IsEmpty())
        return nullptr;

    Unit* unit = ObjectAccessor::GetUnit(*bot, selection);
    if (lastSheep && (!unit || !unit->IsPolymorphed()))
        lastSheep = false;

    return unit;
}

void CurrentTargetValue::Set(Unit* target)
{
    selection = target ? target->GetGUID() : ObjectGuid::Empty;
    lastSheep = false;
}
