/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTARGETS_H
#define PLAYERBOTS_ULDTARGETS_H

#include "Define.h"
#include "ObjectGuid.h"

class PlayerbotAI;
class Unit;

Unit* GetUldUnitByEntry(PlayerbotAI* botAI, uint32 entry);

// every lookup inside sees the first read, so never open one around code that attacks, moves or casts
class UldTargetReadScope
{
public:
    explicit UldTargetReadScope(PlayerbotAI* botAI);
    ~UldTargetReadScope();

    UldTargetReadScope(UldTargetReadScope const&) = delete;
    UldTargetReadScope& operator=(UldTargetReadScope const&) = delete;

private:
    friend Unit* GetUldUnitByEntry(PlayerbotAI* botAI, uint32 entry);

    static GuidVector const* Shared(PlayerbotAI* botAI);

    PlayerbotAI* _botAI;
    UldTargetReadScope* _outer;
    bool _read = false;
    GuidVector _units;
};

#endif
