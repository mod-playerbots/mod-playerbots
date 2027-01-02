/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsBallEscape.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "FactionChampionsBallCommon.h"
#include "FactionChampionsBallKite.h"
#include "FactionChampionsCommon.h"
#include "FactionChampionsCrowdControl.h"
#include "FactionChampionsDefenceGrip.h"
#include "FactionChampionsDefenceHazards.h"
#include "FactionChampionsTargets.h"
#include "GameObject.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ToCRaidWide.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr float ESCAPE_MIN_GAIN = 12.0f;
constexpr float BLINK_DIST = 20.0f;
constexpr uint32 SPELL_BLINK = 1953;
constexpr uint32 SPELL_DEMONIC_CIRCLE_TELEPORT = 48020;
constexpr uint32 SPELL_DEMONIC_CIRCLE_IN_RANGE = 62388;
constexpr int32 CIRCLE_REFRESH_MS = 60000;

constexpr float BLINK_FLEE_RADIUS = 15.0f;
constexpr float LANDING_MIN_CLEAR = 12.0f;
constexpr uint32 SPELL_DISENGAGE = 781;
constexpr uint32 SPELL_FROST_TRAP = 13809;
constexpr float FROST_TRAP_SLICK = 10.0f;
constexpr float DISENGAGE_DIST = 15.0f;

SpellInfo const* KnownReady(Player* bot, uint32 spellId)
{
    return spellId && bot->HasSpell(spellId) ? ReadyInstant(bot, spellId) : nullptr;
}

bool InAoe(Unit* champion, Position const& centre, float radius)
{
    return champion->GetExactDist2d(&centre) <= radius + champion->GetCombatReach();
}

bool AoeEscapeClear(PlayerbotAI* botAI, Position const& centre, float radius, bool fear)
{
    Unit* kill = fear ? FactionChampionsKillTarget(botAI) : nullptr;
    for (Unit* champion : FactionChampionsInCombat(botAI))
    {
        if (!InAoe(champion, centre, radius))
            continue;

        if (champion == kill || FactionChampionsHeldByBreakableCc(champion) ||
            FactionChampionsGripGuarded(botAI, champion))
            return false;
    }

    return true;
}

bool FrostTrapClear(PlayerbotAI* botAI, Position const& centre)
{
    for (Unit* champion : FactionChampionsInCombat(botAI))
        if (InAoe(champion, centre, FROST_TRAP_SLICK + DEFAULT_WORLD_OBJECT_SIZE) &&
            (FactionChampionsIced(botAI, champion) || FactionChampionsGripGuarded(botAI, champion)))
            return false;

    return true;
}

bool AoeEscape(PlayerbotAI* botAI, OpenerSpell const& spell, Unit* at, bool fear, FactionChampionsEscapeCast& cast)
{
    Player* bot = botAI->GetBot();
    uint32 const rank = KnownOpenerRank(bot, spell);
    SpellInfo const* info = KnownReady(bot, rank);
    if (!info || !AoeEscapeClear(botAI, at->GetPosition(), SpellRadius(info, bot), fear))
        return false;

    cast.spellId = rank;
    cast.target = at;
    return true;
}
}

bool FactionChampionsEscape(PlayerbotAI* botAI, FactionChampionsEscapeCast& cast)
{
    if (!FactionChampionsStaysPut(botAI))
        return false;

    Player* bot = botAI->GetBot();
    if (bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || bot->HasUnitFlag(UNIT_FLAG_SILENCED))
        return false;

    std::vector<Unit*> melee;
    float sumX = 0.0f;
    float sumY = 0.0f;
    Unit* nearest = nullptr;
    float nearestGap = 0.0f;
    for (Unit* champion : FactionChampionsInCombat(botAI))
    {
        if (!IsFactionChampionMelee(champion->GetEntry()) || champion->GetVictim() != bot ||
            champion->HasUnitState(UNIT_STATE_LOST_CONTROL))
            continue;

        float const gap = bot->GetExactDist2d(champion) - FactionChampionsSwingReach(champion, bot);
        if (gap > 0.0f)
            continue;

        melee.push_back(champion);
        sumX += champion->GetPositionX();
        sumY += champion->GetPositionY();
        if (!nearest || gap < nearestGap)
        {
            nearest = champion;
            nearestGap = gap;
        }
    }

    if (!nearest)
        return false;

    Position const mean(sumX / melee.size(), sumY / melee.size(), bot->GetPositionZ());
    Vec const away = Unit2(bot->GetPositionX() - mean.GetPositionX(), bot->GetPositionY() - mean.GetPositionY());
    cast = FactionChampionsEscapeCast();
    switch (bot->getClass())
    {
        case CLASS_MAGE:
        {
            if (AoeEscape(botAI, FROST_NOVA, bot, false, cast))
                return true;

            if (KnownReady(bot, SPELL_BLINK))
            {
                float fleeX = 0.0f;
                float fleeY = 0.0f;
                uint32 flee = 0;
                for (Unit* champion : FactionChampionsInCombat(botAI))
                {
                    if (!IsFactionChampionMelee(champion->GetEntry()) ||
                        bot->GetExactDist2d(champion) > BLINK_FLEE_RADIUS)
                        continue;

                    ++flee;
                    fleeX += champion->GetPositionX();
                    fleeY += champion->GetPositionY();
                }

                Vec const from =
                    flee ? Unit2(bot->GetPositionX() - fleeX / flee, bot->GetPositionY() - fleeY / flee) : away;
                std::vector<EncounterHelpers::HazardCircle> const hazards = FactionChampionsAoeClearances(botAI);
                float bestClear = LANDING_MIN_CLEAR;
                bool found = false;
                Vec best = from;
                for (float turn : {0.0f, 30.0f, -30.0f, 60.0f, -60.0f, 90.0f, -90.0f})
                {
                    Vec const dir = Rotate(from, turn);
                    Position const landing = Along(bot->GetPosition(), dir, BLINK_DIST);
                    if (!Clear(landing, hazards))
                        continue;

                    float const clear = MeleeClearance(botAI, landing);
                    if (clear >= bestClear)
                    {
                        bestClear = clear;
                        best = dir;
                        found = true;
                    }
                }

                if (found)
                {
                    cast.spellId = SPELL_BLINK;
                    cast.target = bot;
                    cast.face = true;
                    cast.facing = Position::NormalizeOrientation(std::atan2(best.y, best.x));
                    return true;
                }
            }

            if (AoeEscape(botAI, DRAGONS_BREATH, bot, true, cast))
            {
                cast.face = true;
                cast.facing = bot->GetAngle(nearest);
                return true;
            }

            return false;
        }
        case CLASS_WARLOCK:
        {
            if (AoeEscape(botAI, SHADOWFURY, nearest, false, cast))
                return true;

            GameObject* circle = bot->GetGameObject(SPELL_DEMONIC_CIRCLE_SUMMON);
            if (circle && bot->HasAura(SPELL_DEMONIC_CIRCLE_IN_RANGE) &&
                KnownReady(bot, SPELL_DEMONIC_CIRCLE_TELEPORT) &&
                circle->GetExactDist2d(&mean) >= bot->GetExactDist2d(&mean) + ESCAPE_MIN_GAIN &&
                MeleeClearance(botAI, circle->GetPosition()) >= LANDING_MIN_CLEAR &&
                Clear(circle->GetPosition(), FactionChampionsAoeClearances(botAI)))
            {
                cast.spellId = SPELL_DEMONIC_CIRCLE_TELEPORT;
                cast.target = bot;
                return true;
            }

            if (AoeEscape(botAI, HOWL_OF_TERROR, bot, true, cast))
                return true;

            auto const known = std::find_if(DEATH_COIL_RANKS.begin(), DEATH_COIL_RANKS.end(),
                                            [bot](uint32 rank) { return bot->HasSpell(rank); });
            uint32 const coil = known != DEATH_COIL_RANKS.end() ? *known : 0;
            if (KnownReady(bot, coil) && nearest != FactionChampionsKillTarget(botAI) &&
                !FactionChampionsGripGuarded(botAI, nearest))
            {
                cast.spellId = coil;
                cast.target = nearest;
                return true;
            }

            return false;
        }
        case CLASS_PRIEST:
            return AoeEscape(botAI, PSYCHIC_SCREAM, bot, true, cast);
        case CLASS_HUNTER:
        {
            if (KnownReady(bot, SPELL_FROST_TRAP) && FrostTrapClear(botAI, bot->GetPosition()))
            {
                cast.spellId = SPELL_FROST_TRAP;
                cast.target = bot;
                return true;
            }

            if (bot->GetExactDist2d(nearest) > nearest->GetMeleeRange(bot) || !KnownReady(bot, SPELL_DISENGAGE))
                return false;

            float const facing = bot->GetAngle(nearest);
            Position const landing(bot->GetPositionX() - std::cos(facing) * DISENGAGE_DIST,
                                   bot->GetPositionY() - std::sin(facing) * DISENGAGE_DIST, bot->GetPositionZ());
            if (!Clear(landing, FactionChampionsAoeClearances(botAI)))
                return false;

            cast.spellId = SPELL_DISENGAGE;
            cast.target = bot;
            cast.face = true;
            cast.facing = facing;
            return true;
        }
        default:
            return false;
    }
}

bool FactionChampionsCircleDue(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->getClass() != CLASS_WARLOCK || !bot->IsAlive() || bot->IsInCombat() ||
        !bot->HasSpell(SPELL_DEMONIC_CIRCLE_SUMMON) || GetToCStagingBoss(botAI) != ToCStagingBoss::Champions ||
        !IsToCStagingHeld(botAI) || IsToCStagingRestHeld(botAI))
        return false;

    Aura const* circle = bot->GetAura(SPELL_DEMONIC_CIRCLE_SUMMON, bot->GetGUID());
    return !circle || (circle->GetDuration() >= 0 && circle->GetDuration() < CIRCLE_REFRESH_MS);
}
}
