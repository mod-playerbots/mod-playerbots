/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonExplosions.h"
#include "AlgalonBerserk.h"
#include "AlgalonHide.h"
#include "AlgalonStars.h"
#include "AlgalonUnder.h"
#include "Item.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include <cstring>
#include <iterator>
#include <limits>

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

template <typename Due, typename Allowed>
AlgalonScanUnit const* SoonestStar(AlgalonEncounterState const& state, uint32 leadMs, Due due, Allowed allowed)
{
    return Cheapest(state.stars, due, [&](AlgalonScanUnit const& star)
                    { return due(star) <= static_cast<int32>(leadMs) && allowed(star); });
}

AlgalonScanUnit const* ExplodingStar(AlgalonEncounterState const& state, uint32 leadMs, Player* bot = nullptr)
{
    return SoonestStar(
        state, leadMs, [&](AlgalonScanUnit const& star)
        { return ExplosionDueMs(state, star, ULDUAR_ALGALON_EXPLOSION_LOW_PCT); },
        [&](AlgalonScanUnit const& star) { return !DiesUnder(state, star) && (!bot || Resolve(bot, star.guid)); });
}

int32 BlastDueMs(AlgalonEncounterState const& state, AlgalonScanUnit const& star, float lowPct)
{
    return DiesAfterStrip(state, star) ? DrainDeathMs(star) : ExplosionDueMs(state, star, lowPct);
}

int32 StarDeathMs(AlgalonEncounterState const& state, AlgalonScanUnit const& star)
{
    return star.under && star.tickHp ? DrainDeathMs(star)
                                     : BlastDueMs(state, star, ULDUAR_ALGALON_EXPLOSION_LOW_PCT);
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
    return SoonestStar(
        state, leadMs, [&](AlgalonScanUnit const& star) { return BlastDueMs(state, star, lowPct); },
        [&](AlgalonScanUnit const& star) { return Resolve(bot, star.guid) && catches(star); });
}

float StackedHit(AlgalonEncounterState const& state, Player* bot, AlgalonScanUnit const& first, int32 coverMs)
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
        hit += static_cast<float>(ExplosionMax(bot)) *
               (death <= coverMs ? ULDUAR_ALGALON_COVERED_EXPLOSION_FACTOR : 1.0f);

    return hit;
}

bool CoverReady(Player* paladin, char const* spell, bool phasedToo)
{
    uint32 const spellId = ExternalSpell(paladin, spell, phasedToo);
    return spellId && ExternalReaches(paladin, spellId, paladin);
}

bool HasDivineGuardian(Player* paladin)
{
    uint8 const spec = paladin->GetActiveSpec();
    return paladin->HasTalent(SPELL_ALGALON_DIVINE_GUARDIAN_RANK_1, spec) ||
           paladin->HasTalent(SPELL_ALGALON_DIVINE_GUARDIAN_RANK_2, spec);
}

bool ExplosionCovered(Group* group, Player* auraPaladin)
{
    for (Player* member : Fighters(group))
        if (member->HasAura(SPELL_ALGALON_DIVINE_GUARDIAN))
            return true;

    return auraPaladin && auraPaladin->HasAura(SPELL_ALGALON_AURA_MASTERY);
}

int32 ExplosionCoverMs(Player* bot, Player* auraPaladin)
{
    Aura const* guardian = bot->GetAura(SPELL_ALGALON_DIVINE_GUARDIAN);
    Aura const* mastery = auraPaladin ? auraPaladin->GetAura(SPELL_ALGALON_AURA_MASTERY) : nullptr;
    int32 const left = guardian ? guardian->GetDuration() : 0;
    return mastery && bot->IsWithinDistInMap(auraPaladin, ULDUAR_ALGALON_AURA_RANGE)
               ? std::max(left, mastery->GetDuration())
               : left;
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

    return SpellIdOf(bot, button.spell);
}

bool CastHoldsGlobalCooldown(Player* bot, SpellInfo const* info)
{
    Spell const* cast = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    SpellInfo const* casting = cast && cast->getState() == SPELL_STATE_PREPARING ? cast->GetSpellInfo() : nullptr;
    return casting && casting->StartRecoveryTime && casting->StartRecoveryCategory == info->StartRecoveryCategory &&
           bot->GetSpellHistory()->HasGlobalCooldown(info);
}

bool ButtonCastable(Player* bot, uint32 spellId, SpellInfo const* info)
{
    bool const castGcd = CastHoldsGlobalCooldown(bot, info);
    if (!castGcd && !bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return AiOf(bot)->CanCastSpell(spellId, bot);

    return !bot->HasUnitState(UNIT_STATE_LOST_CONTROL) && !bot->GetSpellHistory()->HasCooldown(spellId) &&
           (castGcd || !bot->GetSpellHistory()->HasGlobalCooldown(info)) &&
           !(info->ExcludeCasterAuraSpell && bot->HasAura(info->ExcludeCasterAuraSpell));
}

bool ButtonFree(AlgalonEncounterState const& state, Player* bot, PersonalButton const& button, uint32 spellId)
{
    if (state.bigBangCasting && button.immunity)
        return false;

    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || !CanPay(bot, info) || !ButtonCastable(bot, spellId, info))
        return false;

    if (!std::strcmp(button.spell, "dispersion"))
    {
        int32 const untilHit = AlgalonMsToBigBangHit(bot);
        return state.disperser != bot->GetGUID() && untilHit != 0 &&
               SpellCooldownMs(bot, spellId) <= untilHit - ULDUAR_ALGALON_SOAK_DISPERSION_MS;
    }

    return std::strcmp(button.spell, "divine protection") || !AlgalonKeepsFromForbearance(bot);
}

bool ItemCoolingDown(Player* bot, Item* item)
{
    auto const& spells = item->GetTemplate()->Spells;
    return std::any_of(std::begin(spells), std::end(spells),
                       [bot](_Spell const& spell)
                       {
                           return spell.SpellTrigger == ITEM_SPELLTRIGGER_ON_USE && spell.SpellId > 0 &&
                                  bot->GetSpellHistory()->HasCooldown(static_cast<uint32>(spell.SpellId));
                       });
}

char const* ReadyConsumable(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    for (char const* name : {"healthstone", "healing potion"})
    {
        if (!std::strcmp(name, "healing potion") && bot->GetLastPotionId())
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

bool AnotherCoverBy(Group* group, Player* spender, uint32 spentId, int32 withinMs)
{
    for (Player* paladin : Fighters(group))
        for (uint32 const spellId : {SPELL_ALGALON_AURA_MASTERY, SPELL_ALGALON_DIVINE_SACRIFICE})
            if (paladin->getClass() == CLASS_PALADIN && IsBot(paladin) && paladin->HasActiveSpell(spellId) &&
                (spellId == SPELL_ALGALON_AURA_MASTERY || HasDivineGuardian(paladin)) &&
                (paladin != spender || spellId != spentId) &&
                static_cast<int32>(paladin->GetSpellHistory()->GetRemainingCooldown(spellId)) <= withinMs)
                return true;

    return false;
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

    return ExplodingStar(state, ULDUAR_ALGALON_TANK_WINDOW_LEAD_MS) ||
           std::any_of(state.markerSeenMs.begin(), state.markerSeenMs.end(),
                       [now](auto const& marker)
                       {
                           int32 const impact = MsUntil(marker.second + ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_MS, now);
                           return impact >= 0 && impact <= static_cast<int32>(ULDUAR_ALGALON_TANK_WINDOW_LEAD_MS);
                       });
}

void BreakSpentIceBlocks(Group* group, AlgalonEncounterState& state)
{
    for (auto pressed = state.personalBlocks.begin(); pressed != state.personalBlocks.end();)
    {
        Player* member = FindGroupMember(group, pressed->first);
        bool const blocked = member && member->HasAura(SPELL_ALGALON_ICE_BLOCK);
        if (blocked &&
            (state.bigBangCasting || IsAlgalonPhased(member) || FindScanned(state.stars, pressed->second) ||
             ExplodingStar(state, ULDUAR_ALGALON_EXPLOSION_PERSONAL_LEAD_MS + ULDUAR_ALGALON_EXPLOSION_STACK_MS,
                           member)))
        {
            ++pressed;
            continue;
        }

        if (blocked)
            member->RemoveAurasDueToSpell(SPELL_ALGALON_ICE_BLOCK);

        pressed = state.personalBlocks.erase(pressed);
    }
}

void BreakPersonalCasts(Group* group, AlgalonEncounterState const& state)
{
    if (state.phase != AlgalonPhase::One || state.stars.empty())
        return;

    for (Player* member : Fighters(group))
    {
        Spell const* cast = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!cast || cast->getState() != SPELL_STATE_PREPARING || !IsBot(member))
            continue;

        if (GetAlgalonExplosionPersonal(member))
            AiOf(member)->RequestSpellInterrupt();
    }
}

AlgalonExplosionCover NextExplosionCover(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    Group* group = bot->GetGroup();
    if (!state || !group || state->phase != AlgalonPhase::One)
        return {};

    auto const catches = [&](AlgalonScanUnit const& star)
    {
        auto const hit = [&](Player* member) { return StarCatches(*state, member, star); };
        return RaidUnderExplosionLine(group, hit) >= ULDUAR_ALGALON_EXPLOSION_COVER_MIN_UNDER;
    };
    AlgalonScanUnit const* star = CatchingStar(*state, bot, ULDUAR_ALGALON_EXPLOSION_COVER_LEAD_MS,
                                               ULDUAR_ALGALON_EXPLOSION_COVER_HP_PCT, catches);
    bool const spare = !star;
    if (spare && !state->bigBangCasting)
        star = CatchingStar(*state, bot, ULDUAR_ALGALON_EXPLOSION_COVER_LEAD_MS, ULDUAR_ALGALON_EXPLOSION_COVER_HP_PCT,
                            [state](AlgalonScanUnit const& candidate)
                            { return !candidate.under && candidate.guid != state->coverStar; });

    Player* auraPaladin = star ? FindGroupMember(group, state->shadowAuraPaladin) : nullptr;
    if (!star || ExplosionCovered(group, auraPaladin) ||
        (star->guid == state->coverStar &&
         getMSTimeDiff(state->coverClaimMs, getMSTime()) < ULDUAR_ALGALON_EXPLOSION_COVER_MS))
        return {};

    auto const able = [&](Player* paladin, char const* spell, uint32 spellId)
    {
        return CoverReady(paladin, spell, DiesAfterStrip(*state, *star)) &&
               (!spare || AnotherCoverBy(group, paladin, spellId, AlgalonMsToBigBangHit(bot)));
    };
    if (IsBot(auraPaladin) && AiOf(auraPaladin)->HasAura("shadow resistance aura", auraPaladin, false, true) &&
        able(auraPaladin, "aura mastery", SPELL_ALGALON_AURA_MASTERY))
        return {auraPaladin, "aura mastery", star->guid};

    Player* holder = GetAlgalonBossTank(bot);
    for (bool const holderTurn : {false, true})
        for (Player* paladin : Bots(group))
            if ((paladin == holder) == holderTurn && paladin->getClass() == CLASS_PALADIN &&
                HasDivineGuardian(paladin) && paladin->GetHealthPct() >= ULDUAR_ALGALON_SACRIFICE_MIN_PCT &&
                able(paladin, "divine sacrifice", SPELL_ALGALON_DIVINE_SACRIFICE))
                return {paladin, "divine sacrifice", star->guid};

    return {};
}

bool IsAlgalonExplosionCoverDue(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN && NextExplosionCover(bot).paladin == bot;
}

bool UseExplosionCover(Player* bot)
{
    AlgalonExplosionCover const cover =
        bot->getClass() == CLASS_PALADIN ? NextExplosionCover(bot) : AlgalonExplosionCover();
    if (cover.paladin != bot || !CastOn(bot, cover.spell, bot))
        return false;

    ClaimAlgalonExplosionCover(bot, cover);
    return true;
}

AlgalonPersonalPick GetAlgalonExplosionPersonal(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    Group* group = bot->GetGroup();
    if (!state || !group || state->phase != AlgalonPhase::One || state->swapPair.count(bot->GetGUID()))
        return {};

    AlgalonScanUnit const* star =
        CatchingStar(*state, bot, ULDUAR_ALGALON_EXPLOSION_PERSONAL_LEAD_MS, ULDUAR_ALGALON_EXPLOSION_LOW_PCT,
                     [&](AlgalonScanUnit const& candidate) { return StarCatches(*state, bot, candidate); });
    auto const pressed = state->personalStars.find(bot->GetGUID());
    if (!star || (pressed != state->personalStars.end() && pressed->second == star->guid))
        return {};

    float const hit =
        StackedHit(*state, bot, *star, ExplosionCoverMs(bot, FindGroupMember(group, state->shadowAuraPaladin)));
    float const health = static_cast<float>(bot->GetHealth());
    if (health > hit)
        return {};

    std::array<uint32, std::size(PERSONAL_BUTTONS)> spellIds;
    for (size_t i = 0; i < spellIds.size(); ++i)
    {
        spellIds[i] = PersonalButtonId(bot, PERSONAL_BUTTONS[i]);
        if (spellIds[i] && bot->HasAura(spellIds[i]))
            return {};
    }

    uint32 strongest = 0;
    float strongestLeft = std::numeric_limits<float>::max();
    for (size_t i = 0; i < spellIds.size(); ++i)
    {
        PersonalButton const& button = PERSONAL_BUTTONS[i];
        float const left = hit * button.factor - button.absorb;
        if ((left >= health && left >= strongestLeft) || !ButtonFree(*state, bot, button, spellIds[i]))
            continue;

        if (left < health)
            return {spellIds[i], nullptr, star->guid};

        strongest = spellIds[i];
        strongestLeft = left;
    }

    float const heal = static_cast<float>(ULDUAR_ALGALON_EXPLOSION_CONSUMABLE_HEAL);
    char const* consumable = static_cast<float>(bot->GetMaxHealth()) - health >= heal && health + heal > hit
                                 ? ReadyConsumable(bot)
                                 : nullptr;
    return {consumable ? 0 : strongest, consumable, star->guid};
}

bool UseExplosionPersonal(Player* bot)
{
    AlgalonPersonalPick const pick = GetAlgalonExplosionPersonal(bot);
    if (!pick || !(pick.consumable ? AiOf(bot)->DoSpecificAction(pick.consumable, Event(), true)
                                   : AiOf(bot)->CastSpell(pick.spellId, bot)))
        return false;

    ClaimAlgalonExplosionPersonal(bot, pick);
    return true;
}

bool StopAndUsePersonal(Player* bot)
{
    if (!GetAlgalonExplosionPersonal(bot))
        return false;

    StopCasting(bot, true);
    return UseExplosionPersonal(bot);
}
}
