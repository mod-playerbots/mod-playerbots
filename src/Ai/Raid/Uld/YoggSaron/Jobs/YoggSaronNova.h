/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONNOVA_H
#define PLAYERBOTS_YOGGSARONNOVA_H

#include <vector>

#include "ObjectGuid.h"
#include "YoggSaronCommon.h"
#include "YoggSaronState.h"

class Creature;
class GameObject;
class Player;
class PlayerbotAI;
class Spell;
class Unit;

namespace UldYoggSaron
{
std::vector<Unit*> GetYoggSaronNovaThreats(PlayerbotAI* botAI, float radius);

uint32 YoggSaronNovaDamageOn(Unit* target);

bool YoggSaronNovaWouldHurt(Unit* target);

uint32 YoggSaronNovaNeedMs(Unit* target, bool now);

struct YoggSaronNovaFeint
{
    uint32 spellId = 0;
    Unit* target = nullptr;
    bool running = false;
    bool enough = false;
};

YoggSaronNovaFeint YoggSaronNovaFeintFor(PlayerbotAI* botAI, uint32 needMs);

bool YoggSaronNovaNearby(PlayerbotAI* botAI);

bool YoggSaronNovaHold(PlayerbotAI* botAI);

uint32 YoggSaronNovaHurtCount(PlayerbotAI* botAI);

bool IsYoggSaronShadowAuraPaladin(Player* bot);

bool YoggSaronShadowAuraHeld(PlayerbotAI* botAI);

bool YoggSaronShadowAuraOtherHeld(PlayerbotAI* botAI);

char const* YoggSaronNovaRaidCover(PlayerbotAI* botAI);

bool YoggSaronBattleRezHeld(PlayerbotAI* botAI);

Unit* YoggSaronFormBlockedRebirth(PlayerbotAI* botAI);

Player* YoggSaronNovaVictim(PlayerbotAI* botAI);

bool YoggSaronSacrificeAffordable(Player* caster, Player* victim);

ObjectGuid NovaGuardian(Player* bot);

void AppendYoggSaronTargetExclusions(PlayerbotAI* botAI, GuidSet& exclusions);

bool YoggSaronGuardianDiedWithin(Player* bot, uint32 ms);

void StampYoggSaronNovaGates(YoggSaronEncounterState& state, Player* bot);
}

#endif
