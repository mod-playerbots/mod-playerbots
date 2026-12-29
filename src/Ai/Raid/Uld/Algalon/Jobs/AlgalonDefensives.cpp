/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonDefensives.h"

#include <cstring>

#include "AiObjectContext.h"
#include "AlgalonBerserk.h"
#include "AlgalonExplosions.h"
#include "AlgalonTanks.h"
#include "Creature.h"
#include "Group.h"
#include "PaladinHelper.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidHumanTankCall.h"
#include "RaidTankDefensive.h"
#include "SharedDefines.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "UldTankCall.h"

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

char const* TankCutReason(AlgalonEncounterState const& state, Player* holder, Player* partner, uint32 now)
{
    bool const swapping = partner && CanStayOut(partner) && SwapDue(state, holder, partner, now);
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

void CallHumanTankCut(Group* group, PlayerbotAI* botAI, Creature* boss, AlgalonEncounterState const& state,
                      uint32 now)
{
    Player* holder = BossHolder(boss);
    if (state.bigBangCasting || !holder || IsBot(holder) || !state.swapPair.count(holder->GetGUID()) ||
        !CanStayOut(holder) || TankCutRunning(holder))
        return;

    if (state.lastBigBangEndMs && getMSTimeDiff(state.lastBigBangEndMs, now) < ULDUAR_ALGALON_BIG_BANG_STILL_MS &&
        state.lastSoaker != holder->GetGUID())
        return;

    char const* why = TankCutReason(state, holder, PairPartner(group, state, holder), now);
    uint32 const spellId = why ? ReadyTankDefensiveSpell(holder, true, 0, 0) : 0;
    if (!spellId)
        return;

    bool const reserved = state.disperser.IsEmpty() && AlgalonLoneHolder(botAI) != holder;
    if (reserved && SpellCooldownMs(holder, spellId) > AlgalonMsToBigBangHit(botAI))
        return;

    if (Player* sender = FindTracker(group))
        CallHumanTankDefensive(sender, holder, spellId, 0,
                               std::strcmp(why, "window")
                                   ? UldTankCallReason("uld_tank_call_low", "you are low")
                                   : UldTankCallReason("uld_tank_call_raid_hits",
                                                       "stars or meteors are hitting the raid"));
}

AlgalonTankCut GetAlgalonTankCut(PlayerbotAI* botAI)
{
    AlgalonTankCut const none;
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!state || !group || !state->engaged || IsAlgalonPhased(bot))
        return none;

    Player* holder = GetAlgalonBossTank(botAI);
    if (!holder || !IsAlgalonSwapTank(holder) || !CanStayOut(holder) ||
        (bot != holder && bot->getClass() != CLASS_PALADIN && bot->getClass() != CLASS_PRIEST))
        return none;

    uint32 const now = getMSTime();
    if (state->bigBangCasting ||
        (state->lastBigBangEndMs && getMSTimeDiff(state->lastBigBangEndMs, now) < ULDUAR_ALGALON_BIG_BANG_STILL_MS &&
         state->lastSoaker != holder->GetGUID()))
        return none;

    auto const claimed = [now](uint32 claimMs)
    { return claimMs && getMSTimeDiff(claimMs, now) < ULDUAR_ALGALON_TANK_DEFENSIVE_CLAIM_MS; };

    int32 const untilHit = AlgalonMsToBigBangHit(botAI);
    bool const reserved = state->disperser.IsEmpty() && AlgalonLoneHolder(botAI) != holder;
    auto const usable = [&](Player* provider, uint32 spellId)
    { return spellId && (!reserved || SpellCooldownMs(provider, spellId) <= untilHit); };

    auto const ready = [&](Player* provider, uint32 spellId, Player* target)
    { return usable(provider, spellId) && ExternalReaches(provider, spellId, target) ? spellId : 0; };

    bool const ownReady = IsBot(holder) && !AlgalonKeepsFromForbearance(holder);
    if (holder->GetHealthPct() < ULDUAR_ALGALON_TANK_LAY_ON_HANDS_PCT && !claimed(state->layOnHandsClaimMs))
    {
        if (ownReady && !TankCutRunning(holder) && !claimed(state->tankCutClaimMs))
        {
            if (uint32 const spellId = ready(holder, ExternalSpell(holder, "divine protection"), holder))
                return holder == bot ? AlgalonTankCut{holder, spellId, "low"} : none;
        }

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* paladin = ref->GetSource();
            if (paladin == holder || !IsBot(paladin) || paladin->getClass() != CLASS_PALADIN)
                continue;

            if (uint32 const spellId = ready(paladin, ExternalSpell(paladin, "lay on hands"), holder))
                return paladin == bot ? AlgalonTankCut{holder, spellId, "loh"} : none;
        }

        if (ownReady)
        {
            if (uint32 const spellId = ready(holder, ExternalSpell(holder, "lay on hands"), holder))
                return holder == bot ? AlgalonTankCut{holder, spellId, "loh"} : none;
        }
    }

    if (TankCutRunning(holder) || claimed(state->tankCutClaimMs))
        return none;

    Player* partner = PairPartner(group, *state, holder);
    char const* why = TankCutReason(*state, holder, partner, now);
    if (!why)
        return none;

    auto const turn = [&](Player* provider, uint32 spellId)
    { return provider == bot ? AlgalonTankCut{holder, spellId, why} : none; };

    AlgalonExplosionCover cover;
    Player* coverer = !std::strcmp(why, "window") ? ExplosionCoverProvider(botAI, cover) : nullptr;

    if (IsBot(partner) && partner != coverer)
    {
        if (uint32 const spellId = ready(partner, SacrificeSpell(partner, holder), holder))
            return turn(partner, spellId);
    }

    if (ownReady && holder != coverer)
    {
        if (char const* own = ReadyTankDefensive(holder, true, ULDUAR_ALGALON_PREP_GCD_MS))
        {
            PlayerbotAI* holderAI = GET_PLAYERBOT_AI(holder);
            uint32 const ownId = holderAI->GetAiObjectContext()->GetValue<uint32>("spell id", own)->Get();
            SpellInfo const* info = ownId ? sSpellMgr->GetSpellInfo(ownId) : nullptr;
            if (usable(holder, ownId) && info && CanPay(holder, info))
            {
                uint32 const spellId = holder == bot ? NextTankDefensive(botAI, bot, true) : 0;
                return spellId ? AlgalonTankCut{holder, spellId, why} : none;
            }
        }
    }

    for (bool const healers : {false, true})
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* paladin = ref->GetSource();
            if (!paladin || paladin->getClass() != CLASS_PALADIN || paladin == partner || paladin == coverer ||
                !IsBot(paladin) || PlayerbotAI::IsHeal(paladin) != healers)
                continue;

            if (uint32 const spellId = ready(paladin, SacrificeSpell(paladin, holder), holder))
                return turn(paladin, spellId);
        }
    }

    for (char const* spell : {"pain suppression", "guardian spirit"})
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* priest = ref->GetSource();
            if (!priest || priest->getClass() != CLASS_PRIEST || !IsBot(priest))
                continue;

            if (uint32 const spellId = ready(priest, ExternalSpell(priest, spell), holder))
                return turn(priest, spellId);
        }
    }

    return none;
}
}
