/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionHealing.h"

#include "AiObjectContext.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "GroupReference.h"
#include "OSShared.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "SartharionDrakes.h"
#include "SartharionState.h"
#include "SartharionTsunami.h"
#include "SartharionWindows.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellHistory.h"
#include "Value.h"

#include <vector>

namespace OsSartharion
{
namespace
{
constexpr int32 BEACON_REFRESH_MS = 15000;

constexpr int32 WAVE_HOT_LEAD_MS = 7000;
constexpr int32 WAVE_HOT_LEAVE_MS = 3000;
constexpr int32 WAVE_HOT_KEEP_MS = 6000;
constexpr float WAVE_HOT_REACH = 40.0f;
constexpr float WAVE_HOT_MIN_MANA_PCT = 35.0f;

constexpr float GUARDIAN_SPIRIT_REACH = 40.0f;
constexpr int32 GUARDIAN_SPIRIT_REACT_MS = 500;

struct WaveHot
{
    char const* name;
    int32 leadMs;
    int32 keepMs;
    uint8 charges;
};

std::vector<WaveHot> const& WaveHotsOf(Player* bot)
{
    static std::vector<WaveHot> const none;
    static std::vector<WaveHot> const druid = {{"rejuvenation", 6000, WAVE_HOT_KEEP_MS, 0},
                                               {"lifebloom", 1500, 4000, 0},
                                               {"wild growth", 0, 4000, 0},
                                               {"regrowth", WAVE_HOT_LEAD_MS, WAVE_HOT_KEEP_MS, 0}};
    static std::vector<WaveHot> const priest = {{"renew", 4000, WAVE_HOT_KEEP_MS, 0},
                                                {"prayer of mending", 1000, 0, 0}};
    static std::vector<WaveHot> const shaman = {{"earth shield", 6000, WAVE_HOT_KEEP_MS, 4},
                                                {"riptide", 4000, WAVE_HOT_KEEP_MS, 0}};

    switch (bot->getClass())
    {
        case CLASS_DRUID:
            return druid;
        case CLASS_PRIEST:
            return priest;
        case CLASS_SHAMAN:
            return shaman;
        default:
            return none;
    }
}

bool WaveHotWindow(TsunamiForecast const& wave)
{
    if (wave.side == TsunamiWave::None)
        return wave.dueMs <= WAVE_HOT_LEAD_MS;

    return wave.side == TsunamiWave::Right && wave.dueMs >= -WAVE_HOT_LEAVE_MS;
}

bool WaveHotDue(PlayerbotAI* botAI, Player* tank, WaveHot const& hot, TsunamiForecast const& wave)
{
    if (wave.side == TsunamiWave::None && wave.dueMs >= hot.leadMs)
        return false;

    if (Aura const* own = botAI->GetAura(hot.name, tank, true))
        return own->GetDuration() < wave.dueMs + hot.keepMs || own->GetCharges() < hot.charges;

    return !hot.charges || !botAI->GetAura(hot.name, tank);
}

bool HolyPaladin(Player* player)
{
    return player->getClass() == CLASS_PALADIN && player->HasSpell(SPELL_BEACON_OF_LIGHT) &&
           PlayerbotAI::IsHeal(player);
}

bool HoldsBeaconDuty(Player* bot) { return HolyPaladin(bot) && BeaconDutyBot(bot) == bot; }

Player* GuardianSpiritTank(Player* bot)
{
    if (!PlayerbotAI::IsHeal(bot) || !IsOsDutyBot(bot) || !bot->HasSpell(SPELL_GUARDIAN_SPIRIT) ||
        !OnThePlatform(bot))
    {
        return nullptr;
    }

    Player* tank = EncounterHelpers::GetGroupMainTank(bot);
    if (!tank || tank == bot || !tank->IsAlive() || !tank->IsInMap(bot) || !OnThePlatform(tank))
        return nullptr;

    return tank;
}

bool GuardianSpiritDue(Player* bot, Player* tank)
{
    int32 const left = FlameBreathLeftMs(bot);
    if (left < 0 || !UnderGiftAndTorment(tank) || tank->HasAura(SPELL_GUARDIAN_SPIRIT))
        return false;

    if (RunningTankDefensive(tank, false, static_cast<uint32>(left)) || ReadyTankDefensiveSpell(tank, false, 0, 0))
        return false;

    if (ArdentDefenderReady(tank))
        return false;

    return bot->IsWithinCombatRange(tank, GUARDIAN_SPIRIT_REACH) && bot->IsWithinLOSInMap(tank);
}

bool GuardianSpiritYieldsToOffTank(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Player* tank = EncounterHelpers::GetGroupMainTank(bot);
    Player* offTank = GetOffTank(bot);
    if (!tank || !offTank || offTank == tank || !tank->IsAlive() || !offTank->IsAlive() ||
        offTank->GetHealthPct() >= static_cast<float>(sPlayerbotAIConfig.CriticalHealth))
    {
        return false;
    }

    if (botAI->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get() != offTank)
        return false;

    bool const buttoned = RunningTankDefensive(tank, false, 0) || ReadyTankDefensiveSpell(tank, false, 0, 0);
    return buttoned && ArdentDefenderReady(tank);
}

bool CastOutlastsBreath(Player* bot, int32 breathLeftMs)
{
    if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return true;

    Spell* cast = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return cast && cast->getState() == SPELL_STATE_PREPARING &&
           cast->GetCastTimeRemaining() + GUARDIAN_SPIRIT_REACT_MS >= breathLeftMs;
}

Player* BeaconTank(Player* bot)
{
    if (!SartharionStateOf(bot))
        return nullptr;

    Player* tank = EncounterHelpers::GetGroupMainTank(bot);
    return tank && tank != bot && tank->IsInMap(bot) ? tank : nullptr;
}
}

Player* BeaconDutyBot(Player* bot)
{
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!group)
        return nullptr;

    Player* duty = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMapId() != OS_MAP_ID || !IsOsDutyBot(member) ||
            !HolyPaladin(member))
            continue;

        if (!duty || member->GetGUID() < duty->GetGUID())
            duty = member;
    }
    return duty;
}

bool BeaconOnMainTank(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return HoldsBeaconDuty(bot) && BeaconTank(bot);
}

Player* BeaconDueOn(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!HoldsBeaconDuty(bot))
        return nullptr;

    Player* tank = BeaconTank(bot);
    if (!tank)
        return nullptr;

    Aura const* beacon = tank->GetAura(SPELL_BEACON_OF_LIGHT, bot->GetGUID());
    if ((beacon && beacon->GetDuration() >= BEACON_REFRESH_MS) || !OnThePlatform(bot) ||
        !botAI->CanCastSpell(SPELL_BEACON_OF_LIGHT, tank))
    {
        return nullptr;
    }

    return tank;
}

WaveHotCast WaveHotFor(PlayerbotAI* botAI)
{
    WaveHotCast cast;
    Player* bot = botAI->GetBot();
    std::vector<WaveHot> const& hots = WaveHotsOf(bot);
    if (hots.empty() || !PlayerbotAI::IsHeal(bot))
        return cast;

    TsunamiForecast const wave = TsunamiForecastFor(bot);
    if (!WaveHotWindow(wave))
        return cast;

    Player* tank = EncounterHelpers::GetGroupMainTank(bot);
    if (!tank || tank == bot || !tank->IsInMap(bot) || !OnThePlatform(bot) || !OnThePlatform(tank) ||
        bot->GetPowerPct(POWER_MANA) < WAVE_HOT_MIN_MANA_PCT || !bot->IsWithinCombatRange(tank, WAVE_HOT_REACH))
    {
        return cast;
    }

    for (WaveHot const& hot : hots)
    {
        if (!WaveHotDue(botAI, tank, hot, wave))
            continue;

        uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", hot.name)->Get();
        if (!botAI->CanCastSpell(spellId, tank))
            continue;

        cast.tank = tank;
        cast.spellId = spellId;
        break;
    }

    return cast;
}

bool GuardianSpiritKept(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!IsOsDutyBot(bot) || !bot->HasSpell(SPELL_GUARDIAN_SPIRIT) || !LoneOffTankRaid(bot) || ShadronGone(bot) ||
        VesperonGone(bot))
    {
        return false;
    }

    return !GuardianSpiritYieldsToOffTank(botAI);
}

Player* GuardianSpiritDueOn(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Player* tank = GuardianSpiritTank(bot);
    if (!tank || !GuardianSpiritDue(bot, tank) || !botAI->CanCastSpell(SPELL_GUARDIAN_SPIRIT, tank))
        return nullptr;

    return tank;
}

void InterruptForGuardianSpirit(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group || !LoneOffTankRaid(bot))
        return;

    int32 const left = FlameBreathLeftMs(bot);
    if (left < 0)
        return;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI =
            member && member->IsAlive() && member->IsInMap(bot) ? GET_PLAYERBOT_AI(member) : nullptr;
        Player* tank = memberAI ? GuardianSpiritTank(member) : nullptr;
        if (!tank || member->GetSpellHistory()->HasCooldown(SPELL_GUARDIAN_SPIRIT) || !CastOutlastsBreath(member, left))
            continue;

        if (GuardianSpiritDue(member, tank))
            memberAI->RequestSpellInterrupt();
    }
}
}
