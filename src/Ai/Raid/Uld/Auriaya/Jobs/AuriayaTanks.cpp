/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AuriayaTanks.h"
#include "DBCStores.h"
#include "EncounterHelpers.h"
#include "PathGenerator.h"
#include "PlayerbotAIConfig.h"
#include "RaidTankDefensive.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>
#include <utility>

using namespace EncounterHelpers;

namespace UldAuriaya
{
namespace
{
enum LooseRank
{
    ON_NON_TANK,
    OUT_OF_COMBAT,
    ON_OTHER_TANK
};

constexpr uint32 SHIELD_WALL = 871;
constexpr uint32 LAST_STAND = 12975;
constexpr uint32 DIVINE_PROTECTION = 498;
constexpr uint32 SURVIVAL_INSTINCTS = 61336;
constexpr uint32 BARKSKIN = 22812;
constexpr uint32 ICEBOUND_FORTITUDE = 48792;
constexpr uint32 VAMPIRIC_BLOOD = 55233;
constexpr uint32 STRONGEST_FIRST[] = {SHIELD_WALL, LAST_STAND,          DIVINE_PROTECTION, SURVIVAL_INSTINCTS,
                                      BARKSKIN,    ICEBOUND_FORTITUDE, VAMPIRIC_BLOOD};

LooseRank RankOf(Creature* sentry)
{
    if (!sentry->GetVictim() || !sentry->IsInCombat())
        return OUT_OF_COMBAT;

    Player* holder = HeldBy(sentry);
    return holder && PlayerbotAI::IsTank(holder) ? ON_OTHER_TANK : ON_NON_TANK;
}

bool IsOffTank(Player* bot) { return Engaged(bot) && PlayerbotAI::IsAssistTankOfIndex(bot, 0, true); }

bool InTauntReach(Player* tank, Unit* sentry)
{
    return tank->GetExactDist2d(sentry) <= ULDUAR_AURIAYA_SENTRY_TAUNT_REACH && tank->IsWithinLOSInMap(sentry);
}

Creature* LooseSentry(Player* tank)
{
    return Lowest(
        Sentries(tank), [tank](Creature* sentry) { return sentry->GetVictim() != tank; },
        [tank](Creature* sentry) { return std::make_pair(RankOf(sentry), tank->GetExactDist2d(sentry)); });
}

Creature* SentryToTaunt(Player* bot)
{
    Creature* sentry = PlayerbotAI::IsTank(bot) && IsOffTank(bot) ? LooseSentry(bot) : nullptr;
    return sentry && (!InTauntReach(bot, sentry) || ClassTauntReady(AiOf(bot))) ? sentry : nullptr;
}

std::optional<Stand> TauntSpot(Player* tank, Unit* sentry)
{
    G3D::Vector3 const at(sentry->GetPositionX(), sentry->GetPositionY(), sentry->GetPositionZ());
    PathGenerator path(tank);
    path.CalculatePath(at.x, at.y, at.z, false);

    // a point below the floor gives a player a straight line that also counts as a normal path
    if (!(path.GetPathType() & PATHFIND_NORMAL) || (path.GetPathType() & PATHFIND_NOT_USING_PATH) ||
        path.GetPath().size() < 2)
        return std::nullopt;

    if (tank->GetExactDist2d(sentry) > ULDUAR_AURIAYA_SENTRY_TAUNT_REACH)
        path.ShortenPathUntilDist(at, ULDUAR_AURIAYA_SENTRY_TAUNT_WALK);

    G3D::Vector3 const& end = path.GetPath().back();
    if (end.z < ULDUAR_AURIAYA_AXIS_Z_PATHING_ISSUE_DETECT)
        return std::nullopt;

    return Stand{{end.x, end.y}, 0.0f, false, end.z};
}

bool Engage(RaidTankAction& act, Player* bot, Unit* target)
{
    CommandPetAttack(AiOf(bot), target);
    return CurrentTargetOf(bot) != target && act.Attack(target);
}

Creature* MainTankSentry(Player* tank)
{
    std::vector<Creature*> const sentries = Sentries(tank);
    bool const full =
        std::ranges::count_if(sentries, [tank](Creature* sentry) { return sentry->GetVictim() == tank; }) >=
        ULDUAR_AURIAYA_MAINTANK_MAX_SENTRIES;
    auto const loose = [&](Creature* sentry)
    {
        return !full && sentry->GetVictim() != tank && RankOf(sentry) == ON_NON_TANK &&
               tank->GetExactDist2d(sentry) <= ULDUAR_AURIAYA_MAINTANK_TAUNT_REACH && tank->IsWithinLOSInMap(sentry);
    };
    return Lowest(sentries, loose, [tank](Creature* sentry) { return tank->GetExactDist2d(sentry); });
}

bool RunesReady(Player* bot, SpellInfo const* info)
{
    SpellRuneCostEntry const* cost = sSpellRuneCostStore.LookupEntry(info->RuneCostID);
    if (!cost)
        return true;

    int32 ready[NUM_RUNE_TYPES] = {};
    for (uint8 i = 0; i < MAX_RUNES; ++i)
        if (!bot->GetRuneCooldown(i))
            ++ready[bot->GetCurrentRune(i)];

    int32 death = ready[RUNE_DEATH];
    for (uint8 type = 0; type < RUNE_DEATH; ++type)
        death -= std::max(0, static_cast<int32>(cost->RuneCost[type]) - ready[type]);

    return death >= 0;
}

bool CanPay(Player* bot, uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info || info->PowerType >= MAX_POWERS)
        return info;

    if (info->PowerType == POWER_RUNE)
        return RunesReady(bot, info);

    return info->CalcPowerCost(bot, info->GetSchoolMask()) <=
           static_cast<int32>(bot->GetPower(Powers(info->PowerType)));
}

uint32 PickBrace(Player* bot)
{
    auto const* const pick = std::ranges::find_if(
        STRONGEST_FIRST, [bot](uint32 brace) { return AiOf(bot)->CanCastSpell(brace, bot) && CanPay(bot, brace); });
    return pick != std::end(STRONGEST_FIRST) ? *pick : 0;
}
}

bool SentryTauntDue(Player* bot) { return SentryToTaunt(bot); }

bool TauntSentry(RaidTankAction& act, Player* bot)
{
    Creature* sentry = SentryToTaunt(bot);
    if (!sentry)
        return false;

    if (!InTauntReach(bot, sentry))
    {
        std::optional<Stand> const spot = TauntSpot(bot, sentry);
        return spot && act.Go(*spot);
    }

    // Read the victim before taunting, the taunt moves it.
    bool const fromTank = RankOf(sentry) == ON_OTHER_TANK;
    if (!CastClassTaunt(AiOf(bot), sentry))
        return false;

    if (!fromTank)
        Engage(act, bot, sentry);

    return true;
}

Unit* HoldSentryOf(Player* tank)
{
    return Lowest(
        Sentries(tank), [](Creature* sentry) { return sentry->GetVictim() && sentry->IsInCombat(); },
        [tank](Creature* sentry)
        { return std::make_pair(sentry->GetVictim() != tank, tank->GetExactDist2d(sentry)); });
}

bool HoldsSentries(Player* bot) { return IsOffTank(bot) && !Sentries(bot).empty(); }

Unit* OffTankPick(Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    bool const onSentry = target && target->IsAlive() && target->GetEntry() == NPC_AURIAYA_SANCTUM_SENTRY;
    return !onSentry && IsOffTank(bot) ? HoldSentryOf(bot) : nullptr;
}

bool MainTankAlone(Player* bot)
{
    return Engaged(bot) && PlayerbotAI::IsMainTank(bot) && !GetGroupAssistTank(bot, 0);
}

bool MainTankSentryDue(Player* bot)
{
    return MainTankAlone(bot) &&
           (CurrentTargetOf(bot) != ViewOf(bot).boss || (ClassTauntReady(AiOf(bot)) && MainTankSentry(bot)));
}

bool HoldHerAndTauntSentry(RaidTankAction& act, Player* bot)
{
    if (!MainTankSentryDue(bot))
        return false;

    bool const taunted = ClassTauntReady(AiOf(bot)) && CastClassTaunt(AiOf(bot), MainTankSentry(bot));
    return Engage(act, bot, ViewOf(bot).boss) || taunted;
}

bool InBearForm(Player* bot)
{
    ShapeshiftForm const form = bot->GetShapeshiftForm();
    return form == FORM_BEAR || form == FORM_DIREBEAR;
}

bool OutOfForm(Player* bot)
{
    return bot->getClass() == CLASS_DRUID && PlayerbotAI::IsTank(bot) && !InBearForm(bot);
}

bool FormUpDue(Player* bot)
{
    return OutOfForm(bot) && !bot->IsInCombat() && !bot->IsMounted() && bot->IsStandState() &&
           bot->GetPowerPct(POWER_MANA) >= sPlayerbotAIConfig.HighMana &&
           bot->GetExactDist(ULDUAR_AURIAYA_MAINTANK_SPOTS[0]) <= ULDUAR_AURIAYA_FORM_UP_RADIUS;
}

bool BraceDue(Player* bot)
{
    if (!IsOffTank(bot) || RunningTankDefensive(bot, true, ULDUAR_AURIAYA_BRACE_LEAD_MS))
        return false;

    bool coming = false;
    for (Creature* sentry : Sentries(bot))
    {
        float const distance = bot->GetExactDist2d(sentry);
        if (sentry->GetVictim() == bot && distance <= ULDUAR_AURIAYA_SENTRY_CONTACT)
            return false;

        coming |= distance <= ULDUAR_AURIAYA_BRACE_RANGE;
    }

    return coming && PickBrace(bot);
}

bool Brace(Player* bot)
{
    uint32 const spellId = PickBrace(bot);
    return spellId && AiOf(bot)->CastSpell(spellId, bot);
}
}
