/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLY_H
#define PLAYERBOTS_ULDIRONASSEMBLY_H

#include "Define.h"
#include "Position.h"
#include <array>

class PlayerbotAI;
class Unit;

struct IronAssemblyTargets
{
    Unit* steelbreaker = nullptr;
    Unit* molgeim = nullptr;
    Unit* brundir = nullptr;

    std::array<Unit*, 3> All() const { return {steelbreaker, molgeim, brundir}; }
    uint8 AliveCount() const { return (steelbreaker ? 1 : 0) + (molgeim ? 1 : 0) + (brundir ? 1 : 0); }
};

void GatherIronAssemblyTargets(PlayerbotAI* botAI, IronAssemblyTargets& targets);

enum class IronAssemblyStandState : uint8
{
    Hold,
    Walk,
    Nowhere,
};

struct IronAssemblyStand
{
    uint32 atMs = 0;
    uint32 sweptAtMs = 0;
    IronAssemblyStandState state = IronAssemblyStandState::Hold;
    Position goal;
};

class IronAssemblyScan
{
public:
    explicit IronAssemblyScan(PlayerbotAI* /*botAI*/) {}

    IronAssemblyStand casterStand;
    IronAssemblyStand tankStand;
    uint32 openedForMs = 0;
    bool raidSpotReached = false;
};

#endif
