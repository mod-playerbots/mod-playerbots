/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironDodges.h"

#include "Creature.h"
#include "EncounterHelpers.h"
#include "MimironCore.h"
#include "MimironHazards.h"
#include "MimironState.h"
#include "MotionMaster.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "Timer.h"
#include "UldHardMode.h"
#include "UldTargets.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldMimiron
{
bool IsMimironFireHoldActive(Player* bot)
{
    if (!bot)
        return false;

    MimironMine const* mine = MineOf(bot);
    return mine && GetMSTimeDiffToNow(mine->fireDodgeMs) < ULDUAR_MIMIRON_FLAMES_HOLD_MS;
}

bool IsMimironNearFrostBomb(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!IsMimironHardModeActive(botAI) || !IsNearMimironRoom(bot))
        return false;

    float const hold = ULDUAR_MIMIRON_FROST_BOMB_CLEARANCE + ULDUAR_MIMIRON_FROST_BOMB_HOLD_MARGIN;
    Creature* bomb = bot->FindNearestCreature(NPC_FROST_BOMB, hold + ULDUAR_MIMIRON_HOLD_SEARCH_PAD);
    return bomb && bot->GetExactDist2d(bomb) < hold;
}

bool IsMimironNearRocket(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!IsNearMimironRoom(bot))
        return false;

    float const hold = ULDUAR_MIMIRON_ROCKET_CLEARANCE + ULDUAR_MIMIRON_ROCKET_HOLD_MARGIN;
    Creature* rocket = bot->FindNearestCreature(NPC_ROCKET_STRIKE_N, hold + ULDUAR_MIMIRON_HOLD_SEARCH_PAD);
    return rocket && bot->GetExactDist2d(rocket) < hold;
}

bool IsMimironNearBombBotBlast(PlayerbotAI* botAI)
{
    MimironBombBotBlast const blast = GetMimironBombBotBlast(
        botAI, botAI->GetBot(), ULDUAR_MIMIRON_BOMB_BOT_BLAST_CLEARANCE + ULDUAR_MIMIRON_BOMB_BOT_HOLD_MARGIN);
    return blast.valid && !blast.chased;
}

bool IsMimironHeldByFire(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!IsMimironHardModeActive(botAI) || !IsNearMimironRoom(bot))
        return false;

    return IsMimironFireHoldActive(bot) ||
           IsMimironSpotInFireBotSpray(GetMimironFirefighterHazards(botAI), bot->GetPosition(),
                                       ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH);
}

bool IsMimironShockBlastDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII);

    if (!boss || !boss->IsAlive())
        return false;

    if (!boss->HasUnitState(UNIT_STATE_CASTING) || !boss->FindCurrentSpellBySpellId(SPELL_SHOCK_BLAST))
        return false;

    if (PlayerbotAI::IsMelee(bot))
        return true;

    return bot->GetExactDist2d(boss) < ULDUAR_MIMIRON_SHOCK_BLAST_SAFE_DIST;
}

bool IsMimironBarrageUp(PlayerbotAI* botAI)
{
    Unit* boss = GetUldUnitByEntry(botAI, NPC_VX001);

    if (!boss || !boss->IsAlive())
        return false;

    return GetMimironSpinningUpSeconds(boss) >= 0.0f ||
           boss->HasAura(SPELL_P3WX2_LASER_BARRAGE_AURA_1) ||
           boss->HasAura(SPELL_P3WX2_LASER_BARRAGE_AURA_2);
}

bool IsMimironRocketDodgeDue(PlayerbotAI* /*botAI*/, Player* bot)
{
    if (!IsNearMimironRoom(bot))
        return false;

    Creature* rocketStrikeN = bot->FindNearestCreature(NPC_ROCKET_STRIKE_N, ULDUAR_MIMIRON_ROOM_SEARCH_RANGE);

    if (!rocketStrikeN)
        return false;

    return bot->GetExactDist2d(rocketStrikeN) <= ULDUAR_MIMIRON_ROCKET_RUN_RADIUS;
}

bool IsMimironMineDodgeDue(PlayerbotAI* botAI, Player* bot)
{
    Position mine;
    if (!GetMimironCloseMine(botAI, bot, mine))
        return false;

    if (PlayerbotAI::IsMelee(bot) && GetMimironRingFocus(botAI) &&
        bot->GetExactDist2d(mine.GetPositionX(), mine.GetPositionY()) >= ULDUAR_MIMIRON_MINE_UNDERFOOT_RADIUS)
        return false;

    if (Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001))
    {
        MimironBarrageWindow const window = GetMimironBarrageWindow(bot, vx001);
        if (window.valid && !IsMimironSpotBarrageSafe(vx001, window, bot->GetPosition(), 0.0f))
            return false;
    }

    return true;
}

bool IsMimironFlamesDodgeDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsMimironHardModeActive(botAI))
        return false;

    if (IsMimironShockBlastDue(botAI, bot))
        return false;

    if (IsMimironRocketDodgeDue(botAI, bot))
        return false;

    if (IsMimironFrostBombDodgeDue(botAI))
        return false;

    if (Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001))
    {
        MimironBarrageWindow const window = GetMimironBarrageWindow(bot, vx001);
        if (window.valid && !IsMimironSpotBarrageSafe(vx001, window, bot->GetPosition(), 0.0f))
            return false;
    }

    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);

    if (IsMimironSpotInFireBotSpray(hazards, bot->GetPosition(), ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH))
        return false;

    uint32 nodes = 0;
    for (Position const& node : hazards.flames)
        if (bot->GetExactDist2d(node.GetPositionX(), node.GetPositionY()) < ULDUAR_MIMIRON_FLAMES_BURN_RADIUS)
            ++nodes;

    if (!nodes)
        return false;

    bool const lowHealth = bot->GetHealthPct() < ULDUAR_MIMIRON_FLAMES_DODGE_HEALTH_PCT;

    if (IsMimironCoreFetchDue(botAI, bot))
        return lowHealth;

    if (nodes >= ULDUAR_MIMIRON_FLAMES_DODGE_NODE_OVERRIDE || lowHealth)
        return true;

    if (bot->isMoving())
        return false;

    return bot->GetHealthPct() < ULDUAR_MIMIRON_FLAMES_PARKED_DODGE_HEALTH_PCT || !GetMimironRingFocus(botAI);
}

bool IsMimironFireBotDodgeDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsMimironHardModeActive(botAI))
        return false;

    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);
    if (IsMimironSpotFireBotSafe(bot, hazards, bot->GetPosition(), ULDUAR_MIMIRON_FIREBOT_SIREN_CLEARANCE,
                                 ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH))
        return false;

    if (IsMimironSpotInFireBotSpray(hazards, bot->GetPosition(), ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH))
        return true;

    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    if (bot->isMoving() && bot->GetMotionMaster()->GetDestination(x, y, z) &&
        IsMimironSpotFireBotSafe(bot, hazards, Position(x, y, z), ULDUAR_MIMIRON_FIREBOT_SIREN_STAND,
                                 ULDUAR_MIMIRON_FIREBOT_SPRAY_STAND_HALF_WIDTH))
        return false;

    return true;
}

bool IsMimironFrostBombDodgeDue(PlayerbotAI* botAI)
{
    if (!IsMimironHardModeActive(botAI))
        return false;

    return botAI->GetBot()->FindNearestCreature(NPC_FROST_BOMB, ULDUAR_MIMIRON_FROST_BOMB_RADIUS, true) != nullptr;
}

Unit* GetMimironPhase4MkII(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !IsMimironPhase4(bot))
        return nullptr;

    Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII);
    if (!leviathanMkII || !leviathanMkII->IsAlive() || leviathanMkII->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
        return nullptr;

    return leviathanMkII;
}

std::optional<float> GetMimironPhase4BombLean(PlayerbotAI* botAI, Player* bot, Unit* frostBomb)
{
    if (!frostBomb)
        return std::nullopt;

    Unit* leviathanMkII = GetMimironPhase4MkII(botAI, bot);
    if (!leviathanMkII || leviathanMkII->HasUnitState(UNIT_STATE_ROOT))
        return std::nullopt;

    Unit* lead = leviathanMkII->GetVictim();
    if (!lead || lead == bot)
        return std::nullopt;

    return frostBomb->GetAngle(lead);
}
}
