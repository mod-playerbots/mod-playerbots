/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKHEALING_H
#define PLAYERBOTS_TOCANUBARAKHEALING_H

#include "AnubarakCommon.h"

namespace ToCAnubarak
{
bool AnubarakSwarmSavesHeld(PlayerbotAI* botAI);
bool AnubarakSwarmDeterrenceHeld(PlayerbotAI* botAI);
bool AnubarakSwarmWaterShieldHeld(PlayerbotAI* botAI);
uint32 GetAnubarakColdSelfSave(PlayerbotAI* botAI);
bool IsAnubarakColdBubble(uint32 spellId);
bool AnubarakColdBubbleUp(Player* bot);
Player* GetAnubarakBattleResTarget(PlayerbotAI* botAI);

Player* GetAnubarakPenetratingColdHealTarget(PlayerbotAI* botAI);
float AnubarakColdHealPct(Player* member);
bool AnubarakManaHeld(PlayerbotAI* botAI);
bool AnubarakHealWaits(Player* target, uint32 spellId);

struct AnubarakSwarmHealPick
{
    Player* target = nullptr;
    bool urgent = false;
    bool rescue = false;
    bool floor = false;
    bool hot = false;
};
bool CastAnubarakSwarmHot(PlayerbotAI* botAI, Player* member);
bool CastAnubarakSwarmFloor(PlayerbotAI* botAI);
AnubarakSwarmHealPick GetAnubarakSwarmHealPick(PlayerbotAI* botAI);
bool AnubarakSwarmHealWasted(Player* target);
bool CastAnubarakColdCarrierCover(PlayerbotAI* botAI, Player* member);
bool CastAnubarakColdRescue(PlayerbotAI* botAI, Player* member);
bool AnubarakAuraMasteryDue(PlayerbotAI* botAI);
bool AnubarakDivinePleaDue(PlayerbotAI* botAI);
Player* GetAnubarakInnervateTarget(PlayerbotAI* botAI);
bool AnubarakInnervateHealerDue(PlayerbotAI* botAI);
bool AnubarakSelfInnervateHeld(PlayerbotAI* botAI);
bool AnubarakShadowfiendDue(PlayerbotAI* botAI);
bool AnubarakManaTideDue(PlayerbotAI* botAI);
bool AnubarakSwarmShieldsTank(Player* bot, Player* target);

struct AnubarakTankRescue
{
    Player* tank = nullptr;
    char const* spell = nullptr;
};
bool GetAnubarakTankRescue(PlayerbotAI* botAI, AnubarakTankRescue& out);
char const* GetAnubarakLust(PlayerbotAI* botAI);
char const* GetAnubarakManaTopUp(PlayerbotAI* botAI);
bool AnubarakManaTopUpDue(PlayerbotAI* botAI);
Player* GetAnubarakLightJudge(Player* bot);
bool AnubarakLightJudgeDue(PlayerbotAI* botAI);
bool AnubarakSwarmLightHeld(PlayerbotAI* botAI);
bool AnubarakSwarmJudgementHeld(PlayerbotAI* botAI);
bool AnubarakHealingStreamDue(PlayerbotAI* botAI);

char const* SwarmFloorHeal(PlayerbotAI* botAI);
void RefreshLightJudge(Player* bot, AnubarakState* state);
void RefreshSwarmHeals(PlayerbotAI* botAI, AnubarakState* state);
}

#endif
