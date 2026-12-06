/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironHazards.h"

#include <algorithm>
#include <cmath>
#include <list>
#include <vector>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Map.h"
#include "MimironTanks.h"
#include "PathGenerator.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidEncounter.h"
#include "ServerFacade.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "UldHardMode.h"
#include "UldTargets.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldMimiron
{
namespace
{
std::list<Creature*> FindMimironFloorUnits(Player* bot, std::vector<uint32> const& entries)
{
    std::list<Creature*> units;
    if (bot)
        bot->GetCreatureListWithEntryInGrid(units, entries, sPlayerbotAIConfig.SightDistance);

    return units;
}

Position MimironOrbitAhead(Position const& now, float seconds)
{
    float const dx = now.GetPositionX() - ULDUAR_MIMIRON_ROOM_CENTER.GetPositionX();
    float const dy = now.GetPositionY() - ULDUAR_MIMIRON_ROOM_CENTER.GetPositionY();
    float const radius = std::sqrt(dx * dx + dy * dy);
    if (radius < 1.0f)
        return now;

    float const turned = -ULDUAR_MIMIRON_DB_TARGET_SPEED * seconds / radius;
    float const c = std::cos(turned);
    float const sn = std::sin(turned);

    return Position(ULDUAR_MIMIRON_ROOM_CENTER.GetPositionX() + dx * c - dy * sn,
                    ULDUAR_MIMIRON_ROOM_CENTER.GetPositionY() + dx * sn + dy * c,
                    now.GetPositionZ());
}

MimironBarrageWindow ReadMimironBarrageWindow(Player* bot, Unit* vx001)
{
    MimironBarrageWindow window;
    if (!bot || !vx001)
        return window;

    float fire = ULDUAR_MIMIRON_BARRAGE_FIRE_SECONDS;
    float const spinning = GetMimironSpinningUpSeconds(vx001);
    if (spinning >= 0.0f)
        window.untilLive = spinning;
    else if (Aura* barrage = vx001->GetAura(SPELL_P3WX2_LASER_BARRAGE_AURA_1))
        fire = static_cast<float>(barrage->GetDuration()) / IN_MILLISECONDS;
    else
        return window;

    window.valid = true;

    Creature* dbTarget = bot->FindNearestCreature(NPC_MIMIRON_DB_TARGET, ULDUAR_MIMIRON_DB_TARGET_SEARCH_RANGE);
    if (!dbTarget)
    {
        window.lead = vx001->GetOrientation();
        return window;
    }

    Position const dbNow = dbTarget->GetPosition();
    Position const ignition = MimironOrbitAhead(dbNow, window.untilLive);
    Position const finish = MimironOrbitAhead(dbNow, window.untilLive + fire);

    window.lead = vx001->GetAngle(ignition.GetPositionX(), ignition.GetPositionY());

    float const tail = vx001->GetAngle(finish.GetPositionX(), finish.GetPositionY());
    window.sweep = Position::NormalizeOrientation(window.lead - tail);
    window.rate = fire > 0.0f ? window.sweep / fire : 0.0f;

    return window;
}

MimironFirefighterHazards ReadMimironFirefighterHazards(PlayerbotAI* botAI)
{
    MimironFirefighterHazards hazards;
    if (!botAI || !IsMimironHardModeActive(botAI))
        return hazards;

    std::vector<Position> spread;
    for (Creature* unit :
         FindMimironFloorUnits(botAI->GetBot(), {NPC_FLAMES_SPREAD, NPC_FROST_BOMB, NPC_EMERGENCY_FIRE_BOT}))
    {
        if (!unit->IsAlive())
            continue;

        switch (unit->GetEntry())
        {
            case NPC_FLAMES_SPREAD:
                spread.push_back(unit->GetPosition());
                if (unit->HasAura(SPELL_MIMIRON_FLAMES_AURA))
                    hazards.flames.push_back(unit->GetPosition());
                break;
            case NPC_FROST_BOMB:
                hazards.bombs.push_back(unit->GetPosition());
                break;
            case NPC_EMERGENCY_FIRE_BOT:
                hazards.fireBots.push_back(unit->GetPosition());
                break;
            default:
                break;
        }
    }

    for (Position const& fireBot : hazards.fireBots)
    {
        hazards.sprayLanes.push_back(fireBot);

        Position const* target = nullptr;
        float targetDist = 0.0f;
        for (Position const& flame : spread)
        {
            float const dist = fireBot.GetExactDist2d(flame.GetPositionX(), flame.GetPositionY());
            if (!target || dist < targetDist)
            {
                target = &flame;
                targetDist = dist;
            }
        }

        if (!target)
            continue;

        float const facing = fireBot.GetAngle(target->GetPositionX(), target->GetPositionY());
        float const walk = std::max(targetDist - ULDUAR_MIMIRON_FIREBOT_SPRAY_REACH, 0.0f);
        hazards.sprayLanes.emplace_back(fireBot.GetPositionX() + walk * std::cos(facing),
                                        fireBot.GetPositionY() + walk * std::sin(facing),
                                        fireBot.GetPositionZ(), facing);
    }

    return hazards;
}

MimironBombBotMarker ReadMimironBombBotMarker(Creature* bombBot)
{
    MimironBombBotMarker marker;
    Unit* const victim = ServerFacade::instance().GetChaseTarget(bombBot);
    marker.victim = victim ? victim->GetGUID() : ObjectGuid::Empty;

    Position const bomb = bombBot->GetPosition();
    Position const centre = victim ? victim->GetPosition() : bomb;
    float const gap = centre.GetExactDist2d(bomb);
    float const share = gap > 0.0f ? std::min(gap, ULDUAR_MIMIRON_BOMB_BOT_DETONATION_REACH) / gap : 0.0f;

    marker.blast.valid = true;
    marker.blast.bomb = bomb;
    marker.blast.centre = centre;
    marker.blast.reach = Position(centre.GetPositionX() + share * (bomb.GetPositionX() - centre.GetPositionX()),
                                  centre.GetPositionY() + share * (bomb.GetPositionY() - centre.GetPositionY()),
                                  centre.GetPositionZ());

    return marker;
}

MimironMarkers ReadMimironMarkers(PlayerbotAI* botAI)
{
    MimironMarkers markers;
    for (Creature* unit :
         FindMimironFloorUnits(botAI->GetBot(), {NPC_PROXIMITY_MINE, NPC_ROCKET_STRIKE_N, NPC_BOMB_BOT}))
    {
        if (!unit->IsAlive())
            continue;

        if (unit->GetEntry() == NPC_PROXIMITY_MINE)
            markers.mines.push_back(unit->GetPosition());
        else if (unit->GetEntry() == NPC_ROCKET_STRIKE_N)
            markers.rockets.push_back(unit->GetPosition());
        else if (unit->GetEntry() == NPC_BOMB_BOT)
            markers.bombBots.push_back(ReadMimironBombBotMarker(unit));
    }

    Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII);
    if (leviathanMkII && leviathanMkII->FindCurrentSpellBySpellId(SPELL_SHOCK_BLAST))
    {
        markers.shock = true;
        markers.shockCentre = leviathanMkII->GetPosition();
    }

    return markers;
}

struct MimironPassReads
{
    PlayerbotAI* botAI = nullptr;
    uint32 passId = 0;

    bool hazardsRead = false;
    MimironFirefighterHazards hazards;

    bool markersRead = false;
    MimironMarkers markers;

    bool burstRead = false;
    MimironRapidBurstWindow burst;

    bool barrageRead = false;
    MimironBarrageWindow barrage;
};

thread_local MimironPassReads mimironPassReads;

MimironPassReads* MimironPassReadsFor(PlayerbotAI* botAI)
{
    uint32 const passId = EncounterTriggerPassId(botAI);
    if (!passId)
        return nullptr;

    if (mimironPassReads.botAI != botAI || mimironPassReads.passId != passId)
    {
        mimironPassReads = MimironPassReads();
        mimironPassReads.botAI = botAI;
        mimironPassReads.passId = passId;
    }

    return &mimironPassReads;
}

bool IsMimironLegClearOf(Position const& from, std::vector<Position> const& nodes, float radius,
                         Position const& dest)
{
    return CountMimironLegHazards(from, nodes, radius, dest) == 0;
}

MimironRapidBurstWindow ReadMimironRapidBurstWindow(PlayerbotAI* botAI, Player* bot, Unit* vx001)
{
    MimironRapidBurstWindow window;
    if (!botAI || !bot || !vx001 || !vx001->IsAlive() || vx001->GetVehicleBase())
        return window;

    std::list<Creature*> aims;
    vx001->GetCreatureListWithEntryInGrid(aims, NPC_BURST_TARGET, ULDUAR_MIMIRON_ROOM_SEARCH_RANGE);
    for (Creature* aim : aims)
    {
        if (aim && aim->HasAura(SPELL_MIMIRON_RAPID_BURST, vx001->GetGUID()))
        {
            window.valid = true;
            window.centreline = vx001->GetAngle(aim->GetPositionX(), aim->GetPositionY());
            return window;
        }
    }

    if (vx001->HasAura(SPELL_MIMIRON_RAPID_BURST))
    {
        window.valid = true;
        window.centreline = vx001->GetOrientation();
    }

    return window;
}

bool IsMimironSirenScreened(Player* bot)
{
    if (!bot || !bot->GetMap()->Is25ManRaid())
        return false;

    if (PlayerbotAI::IsCaster(bot) || PlayerbotAI::IsHeal(bot))
        return true;

    return IsMimironBombTank(GET_PLAYERBOT_AI(bot), bot);
}
}

bool IsMimironSpotMineSafe(Player* bot, Position const& dest, float clearance)
{
    if (!bot)
        return true;

    for (Creature* mine : FindMimironFloorUnits(bot, {NPC_PROXIMITY_MINE}))
    {
        if (!mine->IsAlive())
            continue;

        if (dest.GetExactDist2d(mine->GetPositionX(), mine->GetPositionY()) < clearance)
            return false;
    }

    return true;
}

bool IsMimironSpotFireSafe(MimironFirefighterHazards const& hazards, Position const& dest)
{
    for (Position const& node : hazards.flames)
        if (dest.GetExactDist2d(node.GetPositionX(), node.GetPositionY()) < ULDUAR_MIMIRON_FLAMES_RADIUS)
            return false;

    return true;
}

bool IsMimironSpotBurning(MimironFirefighterHazards const& hazards, Position const& pos)
{
    for (Position const& node : hazards.flames)
        if (pos.GetExactDist2d(node.GetPositionX(), node.GetPositionY()) < ULDUAR_MIMIRON_FLAMES_BURN_RADIUS)
            return true;

    return false;
}

bool IsMimironSpotBombSafe(MimironFirefighterHazards const& hazards, Position const& dest)
{
    for (Position const& bomb : hazards.bombs)
        if (dest.GetExactDist2d(bomb.GetPositionX(), bomb.GetPositionY()) < ULDUAR_MIMIRON_FROST_BOMB_STAND_RADIUS)
            return false;

    return true;
}

bool IsMimironSpotInFireBotSpray(MimironFirefighterHazards const& hazards, Position const& dest,
                                 float halfWidth)
{
    for (Position const& lane : hazards.sprayLanes)
    {
        float const dx = dest.GetPositionX() - lane.GetPositionX();
        float const dy = dest.GetPositionY() - lane.GetPositionY();

        float const facing = lane.GetOrientation();
        float const ahead = dx * std::cos(facing) + dy * std::sin(facing);
        float const side = dy * std::cos(facing) - dx * std::sin(facing);
        if (ahead >= 0.0f && ahead < ULDUAR_MIMIRON_FIREBOT_SPRAY_LENGTH && std::fabs(side) < halfWidth)
            return true;
    }

    return false;
}

bool IsMimironSpotFireBotSafe(Player* bot, MimironFirefighterHazards const& hazards, Position const& dest,
                              float sirenRadius, float sprayHalfWidth)
{
    if (hazards.fireBots.empty())
        return true;

    if (IsMimironSirenScreened(bot))
        for (Position const& fireBot : hazards.fireBots)
            if (dest.GetExactDist2d(fireBot.GetPositionX(), fireBot.GetPositionY()) < sirenRadius)
                return false;

    return !IsMimironSpotInFireBotSpray(hazards, dest, sprayHalfWidth);
}

bool IsMimironSpotShockSafe(PlayerbotAI* botAI, Position const& dest)
{
    Unit* leviathanMkII = botAI ? GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII) : nullptr;
    if (!leviathanMkII || !leviathanMkII->FindCurrentSpellBySpellId(SPELL_SHOCK_BLAST))
        return true;

    return leviathanMkII->GetExactDist2d(dest.GetPositionX(), dest.GetPositionY()) >=
           ULDUAR_MIMIRON_SHOCK_BLAST_SAFE_DIST;
}

bool IsMimironLegShockSafe(Position const& from, Unit* leviathanMkII, Position const& dest)
{
    return !leviathanMkII || IsMimironLegClearOf(from, std::vector<Position>{leviathanMkII->GetPosition()},
                                                 ULDUAR_MIMIRON_SHOCK_BLAST_SAFE_DIST, dest);
}

float GetMimironHolderRadius(PlayerbotAI* botAI, Player* bot)
{
    Unit* leviathanMkII = botAI && bot ? GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII) : nullptr;
    if (!leviathanMkII || leviathanMkII->GetVictim() != bot || !MimironPhase1Active(botAI))
        return 0.0f;

    float const spot = ULDUAR_MIMIRON_ROOM_CENTER.GetExactDist2d(ULDUAR_MIMIRON_PHASE1_TANK_SPOT) +
                       ULDUAR_MIMIRON_HOLDER_RADIUS_SLACK;
    return std::max(spot, bot->GetExactDist2d(ULDUAR_MIMIRON_ROOM_CENTER.GetPositionX(),
                                              ULDUAR_MIMIRON_ROOM_CENTER.GetPositionY()));
}

bool IsMimironSpotHolderSafe(float holderRadius, Position const& dest)
{
    return holderRadius <= 0.0f ||
           ULDUAR_MIMIRON_ROOM_CENTER.GetExactDist2d(dest.GetPositionX(), dest.GetPositionY()) <= holderRadius;
}

bool IsMimironSpotOnFloor(Position const& dest)
{
    return std::fabs(dest.GetPositionZ() - ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ()) <= ULDUAR_MIMIRON_FLOOR_TOLERANCE;
}

Unit* GetMimironUnreachableMech(PlayerbotAI* botAI, Player* bot)
{
    Unit* leviathanMkII = botAI && bot ? GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII) : nullptr;
    Creature* chaser = leviathanMkII ? leviathanMkII->ToCreature() : nullptr;
    if (!chaser || chaser->GetCannotReachTarget() != bot->GetGUID())
        return nullptr;

    return leviathanMkII;
}

MimironMarkers GetMimironMarkers(PlayerbotAI* botAI)
{
    MimironPassReads* pass = MimironPassReadsFor(botAI);
    if (!pass)
        return ReadMimironMarkers(botAI);

    if (!pass->markersRead)
    {
        pass->markers = ReadMimironMarkers(botAI);
        pass->markersRead = true;
    }

    return pass->markers;
}

bool IsMimironSpotStandable(Player* bot, Position const& dest, MimironMarkers const& markers,
                            MimironFirefighterHazards const& hazards)
{
    for (Position const& mine : markers.mines)
        if (dest.GetExactDist2d(mine.GetPositionX(), mine.GetPositionY()) < ULDUAR_MIMIRON_MINE_CLEARANCE)
            return false;

    for (Position const& rocket : markers.rockets)
        if (dest.GetExactDist2d(rocket.GetPositionX(), rocket.GetPositionY()) < ULDUAR_MIMIRON_ROCKET_CLEARANCE)
            return false;

    if (markers.shock && dest.GetExactDist2d(markers.shockCentre.GetPositionX(),
                                             markers.shockCentre.GetPositionY()) <
                             ULDUAR_MIMIRON_SHOCK_BLAST_SAFE_DIST)
        return false;

    for (MimironBombBotMarker const& bombBot : markers.bombBots)
        if ((!bot || bombBot.victim != bot->GetGUID()) &&
            dest.GetExactDist2d(GetMimironBombBotBlastNearest(bombBot.blast, dest)) <
                ULDUAR_MIMIRON_BOMB_BOT_BLAST_CLEARANCE)
            return false;

    return IsMimironSpotFireSafe(hazards, dest) && IsMimironSpotBombSafe(hazards, dest) &&
           IsMimironSpotFireBotSafe(bot, hazards, dest, ULDUAR_MIMIRON_FIREBOT_SIREN_STAND,
                                    ULDUAR_MIMIRON_FIREBOT_SPRAY_STAND_HALF_WIDTH);
}

uint32 CountMimironLegHazards(Position const& from, std::vector<Position> const& nodes, float radius,
                              Position const& dest)
{
    float const fromX = from.GetPositionX();
    float const fromY = from.GetPositionY();
    float const dx = dest.GetPositionX() - fromX;
    float const dy = dest.GetPositionY() - fromY;
    float const lengthSq = dx * dx + dy * dy;
    if (lengthSq <= 0.0f)
        return 0;

    uint32 passed = 0;
    for (Position const& node : nodes)
    {
        float const nx = node.GetPositionX() - fromX;
        float const ny = node.GetPositionY() - fromY;
        if (std::sqrt(nx * nx + ny * ny) < radius)
            continue;

        float const t = std::clamp((nx * dx + ny * dy) / lengthSq, 0.0f, 1.0f);
        float const ox = nx - t * dx;
        float const oy = ny - t * dy;
        if (std::sqrt(ox * ox + oy * oy) < radius)
            ++passed;
    }

    return passed;
}

bool IsMimironLegFireSafe(Position const& from, MimironFirefighterHazards const& hazards,
                          Position const& dest)
{
    return IsMimironLegClearOf(from, hazards.flames, ULDUAR_MIMIRON_FLAMES_BURN_RADIUS, dest);
}

MimironLegBurn MeasureMimironLegBurn(Position const& from, MimironFirefighterHazards const& hazards,
                                     Position const& dest)
{
    MimironLegBurn burn;
    float const fromX = from.GetPositionX();
    float const fromY = from.GetPositionY();
    float const dx = dest.GetPositionX() - fromX;
    float const dy = dest.GetPositionY() - fromY;
    float const length = std::sqrt(dx * dx + dy * dy);
    if (length <= 0.0f)
        return burn;

    float const ux = dx / length;
    float const uy = dy / length;
    float const radius = ULDUAR_MIMIRON_FLAMES_BURN_RADIUS;

    std::vector<std::pair<float, int>> ends;
    for (Position const& node : hazards.flames)
    {
        float const nx = node.GetPositionX() - fromX;
        float const ny = node.GetPositionY() - fromY;
        float const along = nx * ux + ny * uy;
        float const side = ny * ux - nx * uy;
        float const halfSq = radius * radius - side * side;
        if (halfSq <= 0.0f)
            continue;

        float const half = std::sqrt(halfSq);
        float const enter = std::max(along - half, 0.0f);
        float const leave = std::min(along + half, length);
        if (leave <= enter)
            continue;

        ends.emplace_back(enter, 1);
        ends.emplace_back(leave, -1);
    }

    // On a tie leaves sort before enters, so two burns that only touch don't count as stacked.
    std::sort(ends.begin(), ends.end(), [](auto const& a, auto const& b)
              { return a.first != b.first ? a.first < b.first : a.second < b.second; });

    int depth = 0;
    float openedAt = 0.0f;
    for (auto const& [at, step] : ends)
    {
        if (depth == 0 && step > 0)
            openedAt = at;

        depth += step;
        burn.overlap = std::max(burn.overlap, static_cast<uint32>(std::max(depth, 0)));
        if (depth == 0 && step < 0)
            burn.yards += at - openedAt;
    }

    return burn;
}

std::vector<Position> GetMimironMines(PlayerbotAI* botAI)
{
    return botAI ? GetMimironMarkers(botAI).mines : std::vector<Position>();
}

bool GetMimironCloseMine(PlayerbotAI* botAI, Player* bot, Position& mine)
{
    if (!botAI || !bot)
        return false;

    float nearest = ULDUAR_MIMIRON_MINE_TRIGGER_RADIUS;
    bool found = false;
    for (Position const& candidate : GetMimironMarkers(botAI).mines)
    {
        float const dist = bot->GetExactDist2d(candidate.GetPositionX(), candidate.GetPositionY());
        if (dist < nearest)
        {
            nearest = dist;
            mine = candidate;
            found = true;
        }
    }

    return found;
}

bool IsMimironLegMineSafe(Position const& from, std::vector<Position> const& mines, Position const& dest)
{
    return IsMimironLegClearOf(from, mines, ULDUAR_MIMIRON_MINE_LEG_CLEARANCE, dest);
}

bool IsMimironLegRocketSafe(Position const& from, std::vector<Position> const& rockets, Position const& dest)
{
    return IsMimironLegClearOf(from, rockets, ULDUAR_MIMIRON_ROCKET_RUN_RADIUS, dest);
}

bool IsMimironLegBombSafe(Position const& from, MimironFirefighterHazards const& hazards, Position const& dest)
{
    float const fromX = from.GetPositionX();
    float const fromY = from.GetPositionY();
    float const dx = dest.GetPositionX() - fromX;
    float const dy = dest.GetPositionY() - fromY;
    float const lengthSq = dx * dx + dy * dy;
    for (Position const& bomb : hazards.bombs)
    {
        float const bx = bomb.GetPositionX() - fromX;
        float const by = bomb.GetPositionY() - fromY;
        float const t = lengthSq > 0.0f ? std::clamp((bx * dx + by * dy) / lengthSq, 0.0f, 1.0f) : 0.0f;
        float const closest = std::hypot(bx - t * dx, by - t * dy);
        float const limit = std::min(std::hypot(bx, by), ULDUAR_MIMIRON_FROST_BOMB_STAND_RADIUS);
        if (closest < limit)
            return false;
    }

    return true;
}

bool IsMimironPathMineSafe(Player* bot, std::vector<Position> const& mines, Position const& dest)
{
    if (!bot || mines.empty())
        return true;

    Position const from = bot->GetPosition();
    float const midX = 0.5f * (from.GetPositionX() + dest.GetPositionX());
    float const midY = 0.5f * (from.GetPositionY() + dest.GetPositionY());
    float const reach = 0.5f * from.GetExactDist2d(dest.GetPositionX(), dest.GetPositionY()) +
                        ULDUAR_MIMIRON_MINE_LEG_CLEARANCE + ULDUAR_MIMIRON_PATH_BEND_PAD;
    bool const mineNear = std::any_of(mines.begin(), mines.end(), [&](Position const& mine)
                                      { return mine.GetExactDist2d(midX, midY) < reach; });
    if (!mineNear)
        return true;

    PathGenerator path(bot);
    if (!path.CalculatePath(dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ()) ||
        (path.GetPathType() & PATHFIND_NOPATH))
        return true;

    Movement::PointsArray const& points = path.GetPath();
    if (points.size() <= 2)
        return true;

    for (size_t i = 1; i < points.size(); ++i)
    {
        Position const start(points[i - 1].x, points[i - 1].y, points[i - 1].z);
        Position const end(points[i].x, points[i].y, points[i].z);
        if (!IsMimironLegMineSafe(start, mines, end))
            return false;
    }

    return true;
}

MimironBarrageWindow GetMimironBarrageWindow(Player* bot, Unit* vx001)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    MimironPassReads* pass = botAI ? MimironPassReadsFor(botAI) : nullptr;
    if (!pass)
        return ReadMimironBarrageWindow(bot, vx001);

    if (!pass->barrageRead)
    {
        pass->barrage = ReadMimironBarrageWindow(bot, vx001);
        pass->barrageRead = true;
    }

    return pass->barrage;
}

MimironFirefighterHazards GetMimironFirefighterHazards(PlayerbotAI* botAI)
{
    MimironPassReads* pass = MimironPassReadsFor(botAI);
    if (!pass)
        return ReadMimironFirefighterHazards(botAI);

    if (!pass->hazardsRead)
    {
        pass->hazards = ReadMimironFirefighterHazards(botAI);
        pass->hazardsRead = true;
    }

    return pass->hazards;
}

bool IsMimironWalkFireSafe(Player* bot, MimironFirefighterHazards const& hazards, Position const& dest)
{
    return !bot || IsMimironLegFireSafe(bot->GetPosition(), hazards, dest);
}

bool IsMimironWalkMineSafe(Player* bot, std::vector<Position> const& mines, Position const& dest)
{
    if (!bot)
        return true;

    for (Position const& mine : mines)
        if (dest.GetExactDist2d(mine.GetPositionX(), mine.GetPositionY()) < ULDUAR_MIMIRON_MINE_CLEARANCE)
            return false;

    return IsMimironLegMineSafe(bot->GetPosition(), mines, dest);
}

bool IsMimironSpotSafe(Player* bot, Position const& dest)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    if (!botAI)
        return true;

    return IsMimironSpotStandable(bot, dest, GetMimironMarkers(botAI), GetMimironFirefighterHazards(botAI));
}

bool IsMimironSpotRocketSafe(PlayerbotAI* botAI, Position const& dest)
{
    if (!botAI)
        return true;

    MimironMarkers const markers = GetMimironMarkers(botAI);
    for (Position const& rocket : markers.rockets)
        if (dest.GetExactDist2d(rocket.GetPositionX(), rocket.GetPositionY()) < ULDUAR_MIMIRON_ROCKET_CLEARANCE)
            return false;

    return true;
}

MimironBombBotBlast GetMimironBombBotBlast(PlayerbotAI* botAI, Player* bot, float within)
{
    MimironBombBotBlast blast;
    if (!botAI || !bot || !IsNearMimironRoom(bot))
        return blast;

    float nearest = within;
    for (MimironBombBotMarker const& bombBot : GetMimironMarkers(botAI).bombBots)
    {
        if (bombBot.victim == bot->GetGUID())
        {
            if (PlayerbotAI::IsRangedDps(bot) ||
                bot->GetExactDist2d(bombBot.blast.bomb) >= ULDUAR_MIMIRON_BOMB_BOT_RADIUS ||
                IsMimironBombTank(botAI, bot))
                continue;

            blast = bombBot.blast;
            blast.chased = true;
            return blast;
        }

        float const dist = bot->GetExactDist2d(GetMimironBombBotBlastNearest(bombBot.blast, bot->GetPosition()));
        if (dist < nearest)
        {
            nearest = dist;
            blast = bombBot.blast;
        }
    }

    return blast;
}

std::vector<MimironBombBotBlast> GetMimironBombBotBlasts(PlayerbotAI* botAI, Player* bot)
{
    std::vector<MimironBombBotBlast> blasts;
    if (!botAI || !bot)
        return blasts;

    for (MimironBombBotMarker const& bombBot : GetMimironMarkers(botAI).bombBots)
        if (bombBot.victim != bot->GetGUID())
            blasts.push_back(bombBot.blast);

    return blasts;
}

Position GetMimironBombBotBlastNearest(MimironBombBotBlast const& blast, Position const& at)
{
    float const fromX = blast.centre.GetPositionX();
    float const fromY = blast.centre.GetPositionY();
    float const dx = blast.reach.GetPositionX() - fromX;
    float const dy = blast.reach.GetPositionY() - fromY;
    float const lengthSq = dx * dx + dy * dy;
    float t = 0.0f;
    if (lengthSq > 0.0f)
        t = std::clamp(((at.GetPositionX() - fromX) * dx + (at.GetPositionY() - fromY) * dy) / lengthSq, 0.0f, 1.0f);

    return Position(fromX + t * dx, fromY + t * dy, blast.centre.GetPositionZ());
}

bool IsMimironSpotBombBotSafe(std::vector<MimironBombBotBlast> const& blasts, Position const& dest)
{
    for (MimironBombBotBlast const& blast : blasts)
        if (dest.GetExactDist2d(GetMimironBombBotBlastNearest(blast, dest)) < ULDUAR_MIMIRON_BOMB_BOT_BLAST_CLEARANCE)
            return false;

    return true;
}

bool IsMimironSpotBarrageSafe(Unit* vx001, MimironBarrageWindow const& window, Position const& dest,
                              float travelSeconds)
{
    if (!vx001 || !window.valid)
        return true;

    if (vx001->GetExactDist2d(dest.GetPositionX(), dest.GetPositionY()) < ULDUAR_MIMIRON_BARRAGE_BOUNDARY)
        return false;

    float const clearance = ULDUAR_MIMIRON_BARRAGE_HALF_ANGLE + ULDUAR_MIMIRON_BARRAGE_MARGIN;
    float const twoPi = 2.0f * static_cast<float>(M_PI);

    float const rate = window.untilLive > 0.0f ? 0.0f : window.rate;
    float const grown =
        std::min(window.sweep + rate * std::max(travelSeconds, 0.0f), twoPi - 2.0f * clearance);

    float const cw = Position::NormalizeOrientation(
        window.lead - vx001->GetAngle(dest.GetPositionX(), dest.GetPositionY()));

    return cw > grown + clearance && cw < twoPi - clearance;
}

MimironRapidBurstWindow GetMimironRapidBurstWindow(PlayerbotAI* botAI, Player* bot, Unit* vx001)
{
    MimironPassReads* pass = MimironPassReadsFor(botAI);
    if (!pass)
        return ReadMimironRapidBurstWindow(botAI, bot, vx001);

    if (!pass->burstRead)
    {
        pass->burst = ReadMimironRapidBurstWindow(botAI, bot, vx001);
        pass->burstRead = true;
    }

    return pass->burst;
}

bool IsMimironSpotRapidBurstSafe(Unit* vx001, MimironRapidBurstWindow const& window,
                                 Position const& dest)
{
    if (!vx001 || !window.valid)
        return true;

    float const bearing = vx001->GetAngle(dest.GetPositionX(), dest.GetPositionY());
    float off = Position::NormalizeOrientation(bearing - window.centreline);
    if (off > static_cast<float>(M_PI))
        off -= 2.0f * static_cast<float>(M_PI);

    return std::fabs(off) > ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE;
}
}
