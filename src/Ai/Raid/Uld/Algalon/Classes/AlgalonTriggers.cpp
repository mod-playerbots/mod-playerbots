/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonTriggers.h"

#include "AlgalonBerserk.h"
#include "AlgalonBigBang.h"
#include "AlgalonBuffs.h"
#include "AlgalonDefensives.h"
#include "AlgalonDodge.h"
#include "AlgalonExplosions.h"
#include "AlgalonHealing.h"
#include "AlgalonHide.h"
#include "AlgalonKiting.h"
#include "AlgalonPositions.h"
#include "AlgalonStars.h"
#include "AlgalonTanks.h"

using namespace UldAlgalon;

bool AlgalonBerserkHoldTrigger::IsActive() { return IsAlgalonBerserkHoldDue(bot); }

bool AlgalonBigBangSoakTrigger::IsActive() { return IsAlgalonBigBangSoakDue(botAI, bot); }

bool AlgalonBigBangExternalTrigger::IsActive() { return IsAlgalonBigBangExternalDue(botAI, bot); }

bool AlgalonSoakerPrepTrigger::IsActive() { return IsAlgalonSoakerPrepDue(botAI, bot); }

bool AlgalonSoakerRescueTrigger::IsActive() { return IsAlgalonSoakerRescueDue(botAI, bot); }

bool AlgalonTankHealCriticalTrigger::IsActive() { return IsAlgalonTankHealCriticalDue(botAI, bot); }

bool AlgalonTankHealTrigger::IsActive() { return IsAlgalonTankHealDue(botAI, bot); }

bool AlgalonHealerFirstTrigger::IsActive() { return IsAlgalonHealerFirstDue(botAI, bot); }

bool AlgalonTankBeaconTrigger::IsActive() { return IsAlgalonTankBeaconDue(botAI, bot); }

bool AlgalonTankDefensiveTrigger::IsActive() { return GetAlgalonTankCut(botAI).spellId != 0; }

bool AlgalonExplosionCoverTrigger::IsActive() { return static_cast<bool>(GetAlgalonExplosionCover(botAI)); }

bool AlgalonExplosionPersonalTrigger::IsActive() { return static_cast<bool>(GetAlgalonExplosionPersonal(botAI)); }

bool AlgalonShadowAuraTrigger::IsActive() { return IsAlgalonShadowAuraDue(botAI, bot); }

bool AlgalonFireTotemTrigger::IsActive() { return IsAlgalonFireTotemDue(botAI, bot); }

bool AlgalonLightJudgeTrigger::IsActive() { return IsAlgalonLightJudgeDue(botAI, bot); }

bool AlgalonBigBangHideTrigger::IsActive() { return GetAlgalonHideRole(bot) == AlgalonHideRole::Run; }

bool AlgalonCosmicSmashTrigger::IsActive() { return IsAlgalonCosmicSmashDue(botAI, bot); }

bool AlgalonLeaveBlackHoleTrigger::IsActive() { return IsAlgalonLeaveBlackHoleDue(botAI, bot); }

bool AlgalonThreatRedirectTrigger::IsActive() { return IsAlgalonThreatRedirectDue(botAI, bot); }

bool AlgalonTankPickupTrigger::IsActive() { return IsAlgalonTankPickupDue(botAI, bot); }

bool AlgalonPhasePunchSwapTrigger::IsActive() { return AlgalonShouldSwap(bot); }

bool AlgalonYieldBossTrigger::IsActive() { return IsAlgalonYieldBossDue(botAI, bot); }

bool AlgalonConstellationTauntTrigger::IsActive() { return IsAlgalonConstellationTauntDue(botAI, bot); }

bool AlgalonOffTankTauntTrigger::IsActive() { return IsAlgalonOffTankTauntDue(botAI, bot); }

bool AlgalonDarkMatterTankTrigger::IsActive() { return IsAlgalonDarkMatterTankDue(botAI, bot); }

bool AlgalonConstellationKiteTrigger::IsActive() { return IsAlgalonConstellationKiteDue(botAI, bot); }

bool AlgalonStarTeamTrigger::IsActive() { return IsAlgalonStarTeamDue(botAI, bot); }

bool AlgalonStarMarkTrigger::IsActive() { return IsAlgalonStarMarkDue(botAI, bot); }

bool AlgalonRebirthFormTrigger::IsActive() { return IsAlgalonRebirthFormDue(botAI, bot); }

bool AlgalonRaidPositionTrigger::IsActive() { return IsAlgalonRaidPositionDue(botAI, bot); }
