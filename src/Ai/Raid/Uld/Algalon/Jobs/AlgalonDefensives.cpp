/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonDefensives.h"
#include "AlgalonBerserk.h"
#include "AlgalonExplosions.h"
#include "AlgalonTanks.h"
#include "Creature.h"
#include "PaladinHelper.h"
#include "Playerbots.h"
#include "RaidHumanTankCall.h"
#include "RaidTankDefensive.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "UldTankCall.h"
#include <cstring>

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
bool TankCutRunning(Player* holder)
{
    return RunningTankDefensive(holder, true, 0) || holder->HasAura(SPELL_ALGALON_PAIN_SUPPRESSION) ||
           holder->HasAura(SPELL_ALGALON_HAND_OF_SACRIFICE) || holder->HasAura(SPELL_ALGALON_GUARDIAN_SPIRIT);
}

bool HolderTakesHits(AlgalonEncounterState const& state, Player* holder, uint32 now)
{
    return !state.bigBangCasting && (!BossStillAfterBigBang(state, now) || state.lastSoaker == holder->GetGUID());
}

bool KeptForBigBang(AlgalonEncounterState const& state, Player* bot, Player* holder)
{
    return state.disperser.IsEmpty() && AlgalonLoneHolder(bot) != holder;
}

char const* TankCutReason(AlgalonEncounterState const& state, Player* holder, Player* partner, uint32 now)
{
    bool const swapping = CanStayOut(partner) && SwapDue(state, holder, partner, now);
    if (RaidHitWindow(state, now) && !swapping && holder->GetHealthPct() < ULDUAR_ALGALON_TANK_WINDOW_PCT)
        return "window";

    return holder->GetHealthPct() < ULDUAR_ALGALON_TANK_DEFENSIVE_PCT ? "low" : nullptr;
}

uint32 SacrificeSpell(Player* paladin, Player* holder)
{
    if (paladin == holder || paladin->getClass() != CLASS_PALADIN ||
        paladin->GetHealthPct() < ULDUAR_ALGALON_SACRIFICE_MIN_PCT ||
        ai::paladin::HasAnyPaladinHandFromCaster(holder, paladin))
        return 0;

    return ExternalSpell(paladin, "hand of sacrifice");
}
}

void CallHumanTankCut(Player* bot, Creature* boss, AlgalonEncounterState const& state, uint32 now)
{
    Group* group = bot->GetGroup();
    Player* holder = BossHolder(boss);
    if (!holder || IsBot(holder) || !HolderTakesHits(state, holder, now) ||
        !state.swapPair.count(holder->GetGUID()) || !CanStayOut(holder) || TankCutRunning(holder))
        return;

    char const* why = TankCutReason(state, holder, PairPartner(group, state, holder), now);
    uint32 const spellId = why ? ReadyTankDefensiveSpell(holder, true, 0, 0) : 0;
    if (!spellId ||
        (KeptForBigBang(state, bot, holder) && SpellCooldownMs(holder, spellId) > AlgalonMsToBigBangHit(bot)))
        return;

    if (Player* sender = FindTracker(group))
        CallHumanTankDefensive(
            sender, holder, spellId, 0,
            std::strcmp(why, "window")
                ? UldTankCallReason("uld_tank_call_low", "you are low")
                : UldTankCallReason("uld_tank_call_raid_hits", "stars or meteors are hitting the raid"));
}

AlgalonTankCut GetAlgalonTankCut(Player* bot)
{
    AlgalonTankCut cut;
    AlgalonEncounterState const* state = EngagedState(bot);
    Group* group = bot->GetGroup();
    bool const provider = bot->getClass() == CLASS_PALADIN || bot->getClass() == CLASS_PRIEST;
    bool const asks = state && group && (provider || state->swapPair.count(bot->GetGUID())) && !IsAlgalonPhased(bot);
    Player* holder = asks ? GetAlgalonBossTank(bot) : nullptr;
    if (!holder || !IsAlgalonSwapTank(holder) || !CanStayOut(holder) || (bot != holder && !provider))
        return cut;

    uint32 const now = getMSTime();
    if (!HolderTakesHits(*state, holder, now))
        return cut;

    auto const claimed = [now](uint32 claimMs)
    { return claimMs && getMSTimeDiff(claimMs, now) < ULDUAR_ALGALON_TANK_DEFENSIVE_CLAIM_MS; };

    int32 const untilHit = AlgalonMsToBigBangHit(bot);
    bool const reserved = KeptForBigBang(*state, bot, holder);
    auto const usable = [&](Player* provider, uint32 spellId)
    { return spellId && (!reserved || SpellCooldownMs(provider, spellId) <= untilHit); };

    auto const taken = [&](Player* provider, uint32 spellId, char const* why)
    {
        bool const ready = usable(provider, spellId) && ExternalReaches(provider, spellId, holder);
        if (ready && provider == bot)
            cut = {holder, spellId, why};

        return ready;
    };

    bool const ownReady = IsBot(holder) && !AlgalonKeepsFromForbearance(holder);
    if (holder->GetHealthPct() < ULDUAR_ALGALON_TANK_LAY_ON_HANDS_PCT && !claimed(state->layOnHandsClaimMs))
    {
        if (ownReady && !TankCutRunning(holder) && !claimed(state->tankCutClaimMs) &&
            taken(holder, ExternalSpell(holder, "divine protection"), "low"))
            return cut;

        for (Player* paladin : Bots(group))
            if (paladin != holder && paladin->getClass() == CLASS_PALADIN &&
                taken(paladin, ExternalSpell(paladin, "lay on hands"), "loh"))
                return cut;

        if (ownReady && taken(holder, ExternalSpell(holder, "lay on hands"), "loh"))
            return cut;
    }

    if (TankCutRunning(holder) || claimed(state->tankCutClaimMs))
        return cut;

    Player* partner = PairPartner(group, *state, holder);
    char const* why = TankCutReason(*state, holder, partner, now);
    if (!why)
        return cut;

    Player* coverer = !std::strcmp(why, "window") ? NextExplosionCover(bot).paladin : nullptr;
    if (IsBot(partner) && partner != coverer && taken(partner, SacrificeSpell(partner, holder), why))
        return cut;

    if (ownReady && holder != coverer)
    {
        if (char const* own = ReadyTankDefensive(holder, true, ULDUAR_ALGALON_PREP_GCD_MS))
        {
            uint32 const ownId = SpellIdOf(holder, own);
            SpellInfo const* info = ownId ? sSpellMgr->GetSpellInfo(ownId) : nullptr;
            if (usable(holder, ownId) && info && CanPay(holder, info))
            {
                uint32 const spellId = holder == bot ? NextTankDefensive(AiOf(bot), bot, true) : 0;
                return spellId ? AlgalonTankCut{holder, spellId, why} : cut;
            }
        }
    }

    for (bool const healers : {false, true})
        for (Player* paladin : Bots(group))
            if (paladin->getClass() == CLASS_PALADIN && paladin != partner && paladin != coverer &&
                PlayerbotAI::IsHeal(paladin) == healers && taken(paladin, SacrificeSpell(paladin, holder), why))
                return cut;

    for (char const* spell : {"pain suppression", "guardian spirit"})
        for (Player* priest : Bots(group))
            if (priest->getClass() == CLASS_PRIEST && taken(priest, ExternalSpell(priest, spell), why))
                return cut;

    return cut;
}

bool CastTankCut(Player* bot)
{
    AlgalonTankCut const cut = GetAlgalonTankCut(bot);
    if (!cut.spellId)
        return false;

    StopCasting(bot);
    if (!AiOf(bot)->CastSpell(cut.spellId, cut.target))
        return false;

    ClaimAlgalonTankCut(bot, cut);
    return true;
}
}
