/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonExplosions.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

#include "Action.h"
#include "AiObjectContext.h"
#include "AlgalonBerserk.h"
#include "AlgalonHide.h"
#include "AlgalonStars.h"
#include "AlgalonUnder.h"
#include "Group.h"
#include "Item.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
int32 ExplosionDueMs(AlgalonEncounterState const& state, AlgalonScanUnit const& star, float lowPct)
{
    if (star.healthPct <= lowPct)
        return 0;

    float loss = star.lossPctPerSec;
    auto const left = state.starLeft.find(star.guid);
    if (left != state.starLeft.end())
    {
        uint32 const since = getMSTimeDiff(left->second.first, state.lastTickMs);
        if (since >= ULDUAR_ALGALON_STAR_LOG_STEP_MS)
            loss = std::max(ULDUAR_ALGALON_STAR_DRAIN_PCT_PER_SEC,
                            (left->second.second - star.healthPct) * IN_MILLISECONDS / static_cast<float>(since));
        else
            loss = std::min(loss, ULDUAR_ALGALON_STAR_DROPPED_PCT_PER_SEC);
    }

    return StarDeathAt(star, loss);
}

bool DiesUnder(AlgalonEncounterState const& state, AlgalonScanUnit const& star)
{
    return star.under && star.tickHp && state.lastTickMs &&
           DrainDeathMs(star) <= MsUntil(state.underToMs, state.lastTickMs);
}

bool DiesAfterStrip(AlgalonEncounterState const& state, AlgalonScanUnit const& star)
{
    uint32 const stripMs =
        state.underToMs + static_cast<uint32>(ULDUAR_ALGALON_PHASE_STRIP_MS - ULDUAR_ALGALON_UNDER_TAIL_MS);
    return star.tickHp && state.lastTickMs && UnderFrozen(state, state.lastTickMs) &&
           DrainDeathMs(star) > MsUntil(stripMs, state.lastTickMs);
}
}

AlgalonScanUnit const* ExplodingStar(AlgalonEncounterState const& state, uint32 leadMs, float lowPct, Player* bot)
{
    AlgalonScanUnit const* soonest = nullptr;
    int32 best = std::numeric_limits<int32>::max();
    for (AlgalonScanUnit const& star : state.stars)
    {
        int32 const death = ExplosionDueMs(state, star, lowPct);
        if (death <= static_cast<int32>(leadMs) && death < best && !DiesUnder(state, star) &&
            (!bot || Resolve(bot, star.guid)))
        {
            soonest = &star;
            best = death;
        }
    }

    return soonest;
}

namespace
{
int32 StarDeathMs(AlgalonEncounterState const& state, AlgalonScanUnit const& star)
{
    return (star.under && star.tickHp) || DiesAfterStrip(state, star)
               ? DrainDeathMs(star)
               : ExplosionDueMs(state, star, ULDUAR_ALGALON_EXPLOSION_LOW_PCT);
}

int32 BlastDueMs(AlgalonEncounterState const& state, AlgalonScanUnit const& star, float lowPct)
{
    return DiesAfterStrip(state, star) ? DrainDeathMs(star) : ExplosionDueMs(state, star, lowPct);
}

bool StarCatches(AlgalonEncounterState const& state, Player* member, AlgalonScanUnit const& star)
{
    if (DiesAfterStrip(state, star))
        return InFight(member) && member->GetGUID() != state.bigBangSoaker;

    if (state.bigBangCasting)
        return CaughtOutside(state, member, StarDeathMs(state, star));

    return CanStayOut(member) && !DiesUnder(state, star);
}

template <typename Catches>
AlgalonScanUnit const* CatchingStar(AlgalonEncounterState const& state, Player* bot, uint32 leadMs, float lowPct,
                                    Catches catches)
{
    AlgalonScanUnit const* soonest = nullptr;
    int32 best = std::numeric_limits<int32>::max();
    for (AlgalonScanUnit const& star : state.stars)
    {
        int32 const due = BlastDueMs(state, star, lowPct);
        if (due > static_cast<int32>(leadMs) || due >= best || !Resolve(bot, star.guid) || !catches(star))
            continue;

        soonest = &star;
        best = due;
    }

    return soonest;
}

float StackedHit(AlgalonEncounterState const& state, Player* bot, AlgalonScanUnit const& first, float topRoll,
                 int32 coverMs)
{
    int32 const from = BlastDueMs(state, first, ULDUAR_ALGALON_EXPLOSION_LOW_PCT);
    std::vector<int32> deaths;
    for (AlgalonScanUnit const& star : state.stars)
    {
        int32 const death = BlastDueMs(state, star, ULDUAR_ALGALON_EXPLOSION_LOW_PCT);
        if (death <= from + static_cast<int32>(ULDUAR_ALGALON_EXPLOSION_STACK_MS) && Resolve(bot, star.guid) &&
            (star.guid == first.guid || StarCatches(state, bot, star)))
            deaths.push_back(death);
    }

    if (deaths.empty())
        deaths.push_back(from);

    std::sort(deaths.begin(), deaths.end());
    deaths.resize(std::min<size_t>(deaths.size(), ULDUAR_ALGALON_EXPLOSION_STACK_MAX));
    float hit = 0.0f;
    for (int32 const death : deaths)
        hit += topRoll * (death <= coverMs ? ULDUAR_ALGALON_COVERED_EXPLOSION_FACTOR : 1.0f);

    return hit;
}

uint32 CoverReady(Player* paladin, char const* spell, bool phasedToo)
{
    uint32 const spellId = ExternalSpell(paladin, spell, phasedToo);
    return spellId && ExternalReaches(paladin, spellId, paladin) ? spellId : 0;
}

bool HasDivineGuardian(Player* paladin)
{
    uint8 const spec = paladin->GetActiveSpec();
    return paladin->HasTalent(SPELL_ALGALON_DIVINE_GUARDIAN_RANK_1, spec) ||
           paladin->HasTalent(SPELL_ALGALON_DIVINE_GUARDIAN_RANK_2, spec);
}

bool ExplosionCovered(Group* group, AlgalonEncounterState const& state)
{
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (InFight(member) && member->HasAura(SPELL_ALGALON_DIVINE_GUARDIAN))
            return true;
    }

    Player* auraPaladin = FindGroupMember(group, state.shadowAuraPaladin);
    return auraPaladin && auraPaladin->HasAura(SPELL_ALGALON_AURA_MASTERY);
}

struct PersonalButton
{
    char const* spell;
    uint32 spellId;
    float factor;
    uint32 absorb;
    bool immunity = false;
};

PersonalButton const PERSONAL_BUTTONS[] = {
    {"shadow ward", 0, 1.0f, 3300},
    {"anti magic shell", SPELL_ALGALON_ANTI_MAGIC_SHELL, 0.25f, 0, true},
    {"barkskin", 0, 0.8f, 0},
    {"shamanistic rage", 0, 0.7f, 0},
    {"cloak of shadows", 0, 0.1f, 0, true},
    {"icebound fortitude", 0, 0.7f, 0},
    {"dispersion", 0, 0.1f, 0},
    {"divine protection", 0, 0.5f, 0},
    {"ice block", 0, 0.0f, 0, true},
};

uint32 PersonalButtonId(Player* bot, PersonalButton const& button)
{
    if (button.spellId)
        return bot->HasSpell(button.spellId) ? button.spellId : 0;

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    return botAI ? botAI->GetAiObjectContext()->GetValue<uint32>("spell id", button.spell)->Get() : 0;
}

bool CastHoldsGlobalCooldown(Player* bot, SpellInfo const* info)
{
    Spell const* cast = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    SpellInfo const* casting = cast && cast->getState() == SPELL_STATE_PREPARING ? cast->GetSpellInfo() : nullptr;
    return casting && casting->StartRecoveryTime && casting->StartRecoveryCategory == info->StartRecoveryCategory &&
           bot->GetSpellHistory()->HasGlobalCooldown(info);
}

bool ButtonCastable(PlayerbotAI* botAI, Player* bot, uint32 spellId, SpellInfo const* info)
{
    bool const castGcd = CastHoldsGlobalCooldown(bot, info);
    if (!castGcd && !bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return botAI->CanCastSpell(spellId, bot);

    return !bot->HasUnitState(UNIT_STATE_LOST_CONTROL) && !bot->GetSpellHistory()->HasCooldown(spellId) &&
           (castGcd || !bot->GetSpellHistory()->HasGlobalCooldown(info)) &&
           !(info->ExcludeCasterAuraSpell && bot->HasAura(info->ExcludeCasterAuraSpell));
}

int32 ExplosionCoverMs(Player* bot, Group* group, AlgalonEncounterState const& state)
{
    int32 left = 0;
    if (Aura const* guardian = bot->GetAura(SPELL_ALGALON_DIVINE_GUARDIAN))
        left = guardian->GetDuration();

    Player* auraPaladin = FindGroupMember(group, state.shadowAuraPaladin);
    Aura const* mastery = auraPaladin ? auraPaladin->GetAura(SPELL_ALGALON_AURA_MASTERY) : nullptr;
    if (mastery && bot->IsWithinDistInMap(auraPaladin, ULDUAR_ALGALON_AURA_RANGE))
        left = std::max(left, mastery->GetDuration());

    return left;
}

bool ItemCoolingDown(Player* bot, Item* item)
{
    ItemTemplate const* proto = item->GetTemplate();
    for (uint8 i = 0; i < MAX_ITEM_PROTO_SPELLS; ++i)
        if (proto->Spells[i].SpellTrigger == ITEM_SPELLTRIGGER_ON_USE && proto->Spells[i].SpellId > 0 &&
            bot->GetSpellHistory()->HasCooldown(static_cast<uint32>(proto->Spells[i].SpellId)))
            return true;

    return false;
}

char const* ReadyConsumable(PlayerbotAI* botAI)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    Player* bot = botAI->GetBot();
    for (char const* name : {"healthstone", "healing potion"})
    {
        bool const blocked = !std::strcmp(name, "healthstone") ? bot->isMoving() : bot->GetLastPotionId() != 0;
        if (blocked)
            continue;

        Action* action = context->GetAction(name);
        if (!action || !action->isPossible() || !action->isUseful())
            continue;

        std::vector<Item*> const items = context->GetValue<std::vector<Item*>>("inventory items", name)->Get();
        if (!items.empty() && !ItemCoolingDown(bot, items.front()))
            return name;
    }

    return nullptr;
}
}

AlgalonScanUnit const* HealerFirstStar(AlgalonEncounterState const& state, Group* group, uint32 now)
{
    if (state.phase != AlgalonPhase::One || state.bigBangCasting)
        return nullptr;

    int32 const untilCast =
        state.nextBigBangMs ? MsUntil(state.nextBigBangMs, now) : std::numeric_limits<int32>::max();
    AlgalonScanUnit const* soonest = nullptr;
    int32 best = static_cast<int32>(ULDUAR_ALGALON_HEALER_FIRST_LEAD_MS);
    for (AlgalonScanUnit const& star : state.stars)
    {
        int32 death = StarDeathMs(state, star);
        if (!star.under && star.guid == state.focusStar)
            death = std::min(death, FinishFromMs(state, group, star));

        if (death <= best && death < untilCast)
        {
            soonest = &star;
            best = death;
        }
    }

    return soonest;
}

bool RaidHitWindow(AlgalonEncounterState const& state, uint32 now)
{
    for (uint32 const hit : {state.lastStarDeathMs, state.lastSmashImpactMs})
        if (hit && getMSTimeDiff(hit, now) <= ULDUAR_ALGALON_TANK_WINDOW_TAIL_MS)
            return true;

    if (ExplodingStar(state, ULDUAR_ALGALON_TANK_WINDOW_LEAD_MS))
        return true;

    for (auto const& [marker, seenMs] : state.markerSeenMs)
    {
        int32 const impact = MsUntil(seenMs + ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_MS, now);
        if (impact >= 0 && impact <= static_cast<int32>(ULDUAR_ALGALON_TANK_WINDOW_LEAD_MS))
            return true;
    }

    return false;
}

void BreakSpentIceBlocks(Group* group, AlgalonEncounterState& state)
{
    for (auto pressed = state.personalBlocks.begin(); pressed != state.personalBlocks.end();)
    {
        Player* member = FindGroupMember(group, pressed->first);
        if (!member || !member->HasAura(SPELL_ALGALON_ICE_BLOCK))
        {
            pressed = state.personalBlocks.erase(pressed);
            continue;
        }

        if (state.bigBangCasting || IsAlgalonPhased(member) || FindScanned(state.stars, pressed->second) ||
            ExplodingStar(state, ULDUAR_ALGALON_EXPLOSION_PERSONAL_LEAD_MS + ULDUAR_ALGALON_EXPLOSION_STACK_MS,
                          ULDUAR_ALGALON_EXPLOSION_LOW_PCT, member))
        {
            ++pressed;
            continue;
        }

        member->RemoveAurasDueToSpell(SPELL_ALGALON_ICE_BLOCK);

        pressed = state.personalBlocks.erase(pressed);
    }
}

void BreakPersonalCasts(Group* group, AlgalonEncounterState& state)
{
    if (state.phase != AlgalonPhase::One || state.stars.empty())
        return;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!IsBot(member) || !InFight(member))
            continue;

        Spell const* cast = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!cast || cast->getState() != SPELL_STATE_PREPARING || !memberAI)
            continue;

        AlgalonPersonalPick const pick = GetAlgalonExplosionPersonal(memberAI);
        if (!pick)
            continue;

        memberAI->RequestSpellInterrupt();
        auto const noted = state.personalBreaks.find(member->GetGUID());
        if (noted != state.personalBreaks.end() && noted->second == pick.star)
            continue;

        state.personalBreaks[member->GetGUID()] = pick.star;
    }
}

Player* ExplosionCoverProvider(PlayerbotAI* botAI, AlgalonExplosionCover& cover)
{
    cover = {};
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!state || !group || state->phase != AlgalonPhase::One)
        return nullptr;

    auto const catches = [&](AlgalonScanUnit const& star)
    {
        auto const hit = [&](Player* member) { return StarCatches(*state, member, star); };
        return RaidUnderExplosionLine(bot, group, hit) >= ULDUAR_ALGALON_EXPLOSION_COVER_MIN_UNDER;
    };
    AlgalonScanUnit const* star = CatchingStar(*state, bot, ULDUAR_ALGALON_EXPLOSION_COVER_LEAD_MS,
                                               ULDUAR_ALGALON_EXPLOSION_COVER_HP_PCT, catches);
    if (!star || ExplosionCovered(group, *state) ||
        (star->guid == state->coverStar &&
         getMSTimeDiff(state->coverClaimMs, getMSTime()) < ULDUAR_ALGALON_EXPLOSION_COVER_MS))
        return nullptr;

    bool const phasedToo = DiesAfterStrip(*state, *star);
    Player* auraPaladin = FindGroupMember(group, state->shadowAuraPaladin);
    PlayerbotAI* auraAI = auraPaladin ? GET_PLAYERBOT_AI(auraPaladin) : nullptr;
    if (auraAI && auraAI->HasAura("shadow resistance aura", auraPaladin, false, true) &&
        CoverReady(auraPaladin, "aura mastery", phasedToo))
    {
        cover = {"aura mastery", star->guid};
        return auraPaladin;
    }

    Player* holder = GetAlgalonBossTank(botAI);
    for (bool const holderTurn : {false, true})
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* paladin = ref->GetSource();
            if ((paladin == holder) != holderTurn || !IsBot(paladin) || paladin->getClass() != CLASS_PALADIN ||
                !HasDivineGuardian(paladin) || paladin->GetHealthPct() < ULDUAR_ALGALON_SACRIFICE_MIN_PCT)
                continue;

            if (CoverReady(paladin, "divine sacrifice", phasedToo))
            {
                cover = {"divine sacrifice", star->guid};
                return paladin;
            }
        }
    }

    return nullptr;
}

AlgalonExplosionCover GetAlgalonExplosionCover(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->getClass() != CLASS_PALADIN)
        return {};

    AlgalonExplosionCover cover;
    return ExplosionCoverProvider(botAI, cover) == bot ? cover : AlgalonExplosionCover();
}

AlgalonPersonalPick GetAlgalonExplosionPersonal(PlayerbotAI* botAI)
{
    AlgalonPersonalPick pick;
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!state || !group || state->phase != AlgalonPhase::One || state->swapPair.count(bot->GetGUID()))
        return pick;

    bool const casting = state->bigBangCasting;
    auto const catches = [&](AlgalonScanUnit const& star) { return StarCatches(*state, bot, star); };
    AlgalonScanUnit const* star = CatchingStar(*state, bot, ULDUAR_ALGALON_EXPLOSION_PERSONAL_LEAD_MS,
                                               ULDUAR_ALGALON_EXPLOSION_LOW_PCT, catches);
    if (!star)
        return pick;

    auto const pressed = state->personalStars.find(bot->GetGUID());
    if (pressed != state->personalStars.end() && pressed->second == star->guid)
        return pick;

    float const topRoll = static_cast<float>(
        bot->GetMap()->Is25ManRaid() ? ULDUAR_ALGALON_STAR_EXPLOSION_MAX_25 : ULDUAR_ALGALON_STAR_EXPLOSION_MAX_10);
    float const hit = StackedHit(*state, bot, *star, topRoll, ExplosionCoverMs(bot, group, *state));
    float const health = static_cast<float>(bot->GetHealth());
    if (health > hit)
        return pick;

    pick.star = star->guid;
    std::array<uint32, std::size(PERSONAL_BUTTONS)> spellIds;
    for (size_t i = 0; i < spellIds.size(); ++i)
    {
        spellIds[i] = PersonalButtonId(bot, PERSONAL_BUTTONS[i]);
        if (spellIds[i] && bot->HasAura(spellIds[i]))
            return pick;
    }

    int32 const untilHit = AlgalonMsToBigBangHit(botAI);
    uint32 strongest = 0;
    float strongestLeft = std::numeric_limits<float>::max();
    for (size_t i = 0; i < spellIds.size(); ++i)
    {
        PersonalButton const& button = PERSONAL_BUTTONS[i];
        float const left = hit * button.factor - button.absorb;
        if ((left >= health && left >= strongestLeft) || (casting && button.immunity))
            continue;

        uint32 const spellId = spellIds[i];
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (!info || !CanPay(bot, info) || !ButtonCastable(botAI, bot, spellId, info))
            continue;

        if (!std::strcmp(button.spell, "dispersion") &&
            (state->disperser == bot->GetGUID() || untilHit == 0 ||
             SpellCooldownMs(bot, spellId) > untilHit - ULDUAR_ALGALON_SOAK_DISPERSION_MS))
            continue;

        if (!std::strcmp(button.spell, "divine protection") && AlgalonKeepsFromForbearance(bot))
            continue;

        if (left < health)
        {
            pick.spellId = spellId;
            return pick;
        }

        strongest = spellId;
        strongestLeft = left;
    }

    float const heal = static_cast<float>(ULDUAR_ALGALON_EXPLOSION_CONSUMABLE_HEAL);
    if (static_cast<float>(bot->GetMaxHealth()) - health >= heal && health + heal > hit)
        pick.consumable = ReadyConsumable(botAI);

    if (!pick.consumable)
        pick.spellId = strongest;

    return pick;
}
}
