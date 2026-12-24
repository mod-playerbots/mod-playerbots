/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionDefensives.h"

#include "BossAuraTriggers.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "GroupReference.h"
#include "OSShared.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidCombatHelpers.h"
#include "RaidHumanTankCall.h"
#include "RaidTankDefensive.h"
#include "SartharionDrakes.h"
#include "SartharionHealing.h"
#include "SartharionState.h"
#include "SartharionWindows.h"
#include "SpellHistory.h"
#include "Unit.h"

#include <algorithm>
#include <vector>

namespace OsSartharion
{
namespace
{
constexpr uint32 SPELL_SHIELD_WALL = 871;

constexpr float REALM_DEFENSIVE_PCT = 80.0f;
constexpr float OFF_TANK_TWO_DRAKES_PCT = 60.0f;
constexpr uint32 FIRE_AURA_FROM_MS = 60000;
constexpr float FIRE_AURA_LOST_RANGE = 39.0f;
constexpr float FIRE_AURA_BACK_RANGE = 36.5f;

std::size_t HoldsDrakes(Player* tank)
{
    std::vector<Unit*> const drakes = LandedDrakes(tank);
    return std::count_if(drakes.begin(), drakes.end(),
                         [tank](Unit const* drake) { return drake->GetVictim() == tank; });
}

bool HoldsFireAura(Player* player)
{
    return player->GetAuraOfRankedSpell(SPELL_FIRE_RESISTANCE_AURA_RANK_1, player->GetGUID()) != nullptr;
}

bool OtherFireAuraReaches(Player* bot, float range)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && member->IsInMap(bot) &&
            member->getClass() == CLASS_PALADIN && OnThePlatform(member) && HoldsFireAura(member) &&
            bot->GetExactDist2d(member) <= range)
        {
            return true;
        }
    }
    return false;
}

bool IsHumanTank(Player* tank) { return tank && tank->IsAlive() && !IsOsDutyBot(tank); }

uint32 ReadyMainTankButton(Player* tank)
{
    if (!UnderGiftAndTorment(tank) || !tank->HasSpell(SPELL_SHIELD_WALL))
        return ReadyTankDefensiveSpell(tank, false, 0, 0);

    if (tank->HasAura(SPELL_SHIELD_WALL))
        return 0;

    return tank->GetSpellHistory()->HasCooldown(SPELL_SHIELD_WALL) ? ReadyTankDefensiveSpell(tank, false, 0, 0)
                                                                    : SPELL_SHIELD_WALL;
}
}

uint8 SartharionResistSchools(PlayerbotAI* botAI, uint8 /*previous*/)
{
    Player* bot = botAI->GetBot();
    return LoneOffTankRaid(bot) && BeaconDutyBot(bot) ? RAID_RESIST_FIRE : 0;
}

bool SartharionResistPaladinHolding(PlayerbotAI* botAI)
{
    return IsRaidResistPaladinHolding(botAI, SARTHARION_RESIST_AURA);
}

bool MainTankFireAuraDuty(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_PALADIN || !LoneOffTankRaid(bot) || !IsOsDutyBot(bot) ||
        EncounterElapsedMs(bot) < FIRE_AURA_FROM_MS || !PlayerbotAI::IsMainTank(bot) || ShadronGone(bot))
    {
        return false;
    }

    return !OtherFireAuraReaches(bot, HoldsFireAura(bot) ? FIRE_AURA_BACK_RANGE : FIRE_AURA_LOST_RANGE);
}

bool MainTankFireAuraMissing(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return MainTankFireAuraDuty(botAI) && !HoldsFireAura(bot) && botAI->CanCastSpell("fire resistance aura", bot);
}

uint32 NextMainTankButton(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    bool const wallUp = bot->HasAura(SPELL_SHIELD_WALL);
    if (!UnderGiftAndTorment(bot) || (!wallUp && !botAI->CanCastSpell(SPELL_SHIELD_WALL, bot)))
        return NextTankDefensive(botAI, bot);

    return wallUp ? 0 : SPELL_SHIELD_WALL;
}

bool RealmDefensiveWindowOpen(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return HasTwilightShift(bot) && UnderTwilightTorment(bot) && LoneOffTankRaid(bot) && IsRaidDpsBot(bot) &&
           bot->GetHealthPct() < REALM_DEFENSIVE_PCT;
}

bool HealerHoldsDamage(Player* bot)
{
    return PlayerbotAI::IsHeal(bot) && UnderTwilightTorment(bot) && LoneOffTankRaid(bot);
}

bool OffTankCooldownWindowOpen(Player* bot)
{
    if (!bot || !HoldsDrakeBesides(bot, nullptr))
        return false;

    bool const twoDrakes = LoneOffTankRaid(bot) && HoldsDrakes(bot) >= 2;
    return bot->GetHealthPct() < (twoDrakes ? OFF_TANK_TWO_DRAKES_PCT : OFF_TANK_COOLDOWN_PCT);
}

void CallHumanTanks(Player* sender)
{
    Player* mainTank = EncounterHelpers::GetGroupMainTank(sender);
    if (IsHumanTank(mainTank) && OnThePlatform(mainTank))
    {
        TankCooldownWindow const window = MainTankCooldownWindow(mainTank);
        uint32 const spellId = MainTankButtonDue(mainTank, window) ? ReadyMainTankButton(mainTank) : 0;
        if (spellId)
        {
            char const* why = "you are low";
            if (window == TankCooldownWindow::GiftWave)
                why = "a wave under Gift of Twilight";
            else if (window == TankCooldownWindow::TormentWave)
                why = "a wave under Twilight Torment";
            else if (window == TankCooldownWindow::GiftAndTorment)
                why = "Gift of Twilight and Twilight Torment";
            CallHumanTankDefensive(sender, mainTank, spellId, 0, why);
        }
    }

    Player* offTank = GetOffTank(sender);
    if (IsHumanTank(offTank) && offTank != mainTank && OffTankCooldownWindowOpen(offTank))
    {
        if (uint32 const spellId = ReadyTankDefensiveSpell(offTank, false, 0, 0))
            CallHumanTankDefensive(sender, offTank, spellId, 0, "you are low on a drake");
    }
}
}
