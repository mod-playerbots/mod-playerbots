/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakSideTanks.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "AnubarakBurrowers.h"
#include "AnubarakCommon.h"
#include "AnubarakHands.h"
#include "AnubarakPhases.h"
#include "AnubarakSends.h"
#include "AnubarakStands.h"
#include "AnubarakTanks.h"
#include "Creature.h"
#include "DBCStores.h"
#include "Map.h"
#include "Player.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCData.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
constexpr float ANUBARAK_SIDE_SHOUT_RADIUS = 10.0f;

constexpr float ANUBARAK_FRENZY_APART = 14.0f;

static bool TauntedBy(Unit* unit, Player* tank)
{
    for (AuraEffect const* effect : unit->GetAuraEffectsByType(SPELL_AURA_MOD_TAUNT))
        if (effect->GetCasterGUID() == tank->GetGUID())
            return true;

    return false;
}

enum class SideAoeShape : uint8
{
    Caster,
    Point,
    Disease,
    Bounce,
    CasterChain,
};

struct SideAoeSpell
{
    char const* name;
    SideAoeShape shape;
    float radius;
    uint8 targets;
    bool ground;
};

static constexpr SideAoeSpell SIDE_AOE_SPELLS[] = {
    {"death and decay", SideAoeShape::Point, 10.0f, 0, true},
    {"consecration", SideAoeShape::Caster, 8.0f, 0, true},
    {"blood boil", SideAoeShape::Caster, 10.0f, 0, false},
    {"thunder clap", SideAoeShape::Caster, 8.0f, 0, false},
    {"swipe (bear)", SideAoeShape::Caster, 8.0f, 0, false},
    {"holy wrath", SideAoeShape::Caster, 10.0f, 0, false},
    {"hammer of the righteous", SideAoeShape::Bounce, 10.0f, 3, false},
    {"heart strike", SideAoeShape::CasterChain, 10.0f, 2, false},
    {"cleave", SideAoeShape::CasterChain, 10.0f, 2, false},
    {"avenger's shield", SideAoeShape::Bounce, 7.5f, 3, false},
    {"pestilence", SideAoeShape::Disease, 10.0f, 0, false},
};

constexpr float ANUBARAK_SIDE_AOE_GROUND_MARGIN = 3.0f;
constexpr float ANUBARAK_SIDE_AOE_NEAR = 15.0f;
constexpr float ANUBARAK_SIDE_AOE_SHIFTS[] = {0.0f, 2.0f, 4.0f, 6.0f};
constexpr float ANUBARAK_SIDE_AOE_RANGED = 30.0f;
constexpr float ANUBARAK_SIDE_AOE_OTHER_REACH = 10.0f;
constexpr float ANUBARAK_SIDE_AOE_HOLD_REACH = 3.0f;

bool AtSideTankHold(Player* bot, uint8 side)
{
    return Dist2d(bot->GetPosition(), GetAnubarakSideTankHold(bot, side)) <= ANUBARAK_SIDE_AOE_HOLD_REACH;
}

enum class SideAoeKind : uint8
{
    Own,
    Other,
    Boss,
    Scarab,
};

struct SideAoeUnit
{
    Unit* unit;
    SideAoeKind kind;
};

struct SideAoeHits
{
    uint8 own = 0;
    bool other = false;
    bool boss = false;
};

enum class SideAoeVerdict : uint8
{
    Pass,
    Own,
    Other,
    Cap,
};

static std::vector<SideAoeUnit> SideAoeUnits(Player* bot, AnubarakState const& state, uint8 side)
{
    std::vector<SideAoeUnit> units;
    std::unordered_map<ObjectGuid, uint8> const& owners = BurrowerOwners(bot, state);
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
    {
        if (burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            continue;

        auto const owner = owners.find(burrower->GetGUID());
        units.push_back(
            {burrower, owner != owners.end() && owner->second == side ? SideAoeKind::Own : SideAoeKind::Other});
    }

    for (Creature* scarab : ResolveAlive(bot, state.scarabs))
        units.push_back({scarab, SideAoeKind::Scarab});

    Creature* boss = GetAnubarak(bot);
    if (boss && !boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
        units.push_back({boss, SideAoeKind::Boss});

    return units;
}

static bool InsideArea(Position const& centre, Unit* unit, float radius)
{
    return Dist2d(centre, unit->GetPosition()) <= radius + unit->GetCombatReach();
}

static void Tally(SideAoeHits& hits, SideAoeKind kind)
{
    hits.own += kind == SideAoeKind::Own ? 1 : 0;
    hits.other = hits.other || kind == SideAoeKind::Other;
    hits.boss = hits.boss || kind == SideAoeKind::Boss;
}

static SideAoeHits AreaHits(std::vector<SideAoeUnit> const& units, Position const& centre, float radius, bool ground)
{
    float const margin = ground ? ANUBARAK_SIDE_AOE_GROUND_MARGIN : 0.0f;
    SideAoeHits hits;
    for (SideAoeUnit const& unit : units)
        if (InsideArea(centre, unit.unit, unit.kind == SideAoeKind::Own ? radius : radius + margin))
            Tally(hits, unit.kind);

    return hits;
}

static SideAoeHits ChainHits(Player* bot, std::vector<SideAoeUnit> const& units, Unit* first, float jump,
                             uint8 targets, bool fromCaster)
{
    std::vector<Unit*> hit = {first};
    SideAoeHits hits;
    for (SideAoeUnit const& unit : units)
        if (unit.unit == first)
            Tally(hits, unit.kind);

    while (hit.size() < targets)
    {
        Unit* from = fromCaster ? static_cast<Unit*>(bot) : hit.back();
        SideAoeUnit const* next = nullptr;
        float best = 0.0f;
        for (SideAoeUnit const& unit : units)
        {
            if (std::find(hit.begin(), hit.end(), unit.unit) != hit.end() ||
                (fromCaster && !bot->HasInArc(static_cast<float>(M_PI), unit.unit)))
                continue;

            float const dist = Dist2d(from->GetPosition(), unit.unit->GetPosition());
            if (dist > jump + from->GetCombatReach() + unit.unit->GetCombatReach() || (next && dist >= best))
                continue;

            next = &unit;
            best = dist;
        }

        if (!next)
            break;

        hit.push_back(next->unit);
        Tally(hits, next->kind);
    }

    return hits;
}

static SideAoeVerdict JudgeHits(SideAoeHits const& hits, bool capped, bool needOwn)
{
    if (hits.other)
        return SideAoeVerdict::Other;

    if (needOwn && hits.own < ANUBARAK_BURROWERS_PER_SIDE)
        return SideAoeVerdict::Own;

    return hits.boss && capped ? SideAoeVerdict::Cap : SideAoeVerdict::Pass;
}

static SideAoeSpell const* FindSideAoeSpell(std::string const& name)
{
    for (SideAoeSpell const& spell : SIDE_AOE_SPELLS)
        if (name == spell.name)
            return &spell;

    return nullptr;
}

static float SideAoeRadius(Player* bot, uint32 spellId, SideAoeSpell const& spell)
{
    if (spell.shape == SideAoeShape::Bounce || spell.shape == SideAoeShape::CasterChain)
        return spell.radius;

    float radius = 0.0f;
    if (SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId))
        for (SpellEffectInfo const& effect : info->Effects)
            if (effect.HasRadius())
                radius = std::max(radius, effect.CalcRadius(bot));

    return radius > 0.0f ? radius : spell.radius;
}

static bool Diseased(PlayerbotAI* botAI, Unit* target)
{
    return botAI->GetAura("blood plague", target, true) || botAI->GetAura("frost fever", target, true);
}

static SideAoeHits SideAoeCastHits(PlayerbotAI* botAI, SideAoeSpell const& spell, uint32 spellId, Unit* target,
                                   Position const& centre, std::vector<SideAoeUnit> const& units)
{
    Player* bot = botAI->GetBot();
    float const radius = SideAoeRadius(bot, spellId, spell);
    switch (spell.shape)
    {
        case SideAoeShape::Caster:
            return AreaHits(units, bot->GetPosition(), radius, spell.ground);
        case SideAoeShape::Point:
            return AreaHits(units, centre, radius, spell.ground);
        case SideAoeShape::Disease:
            return AreaHits(units, target->GetPosition(), radius, false);
        case SideAoeShape::Bounce:
            return ChainHits(bot, units, target, radius, spell.targets, false);
        default:
            return ChainHits(bot, units, target, radius, spell.targets, true);
    }
}

static bool SideAoeInReach(Player* bot, SideAoeSpell const& spell, Unit* target, Position const& centre)
{
    switch (spell.shape)
    {
        case SideAoeShape::Caster:
            return true;
        case SideAoeShape::Point:
            return Dist2d(bot->GetPosition(), centre) <= ANUBARAK_SIDE_AOE_RANGED;
        default:
            return spell.radius < 10.0f ? bot->IsWithinCombatRange(target, ANUBARAK_SIDE_AOE_RANGED) &&
                                              bot->IsWithinLOSInMap(target)
                                        : bot->IsWithinMeleeRange(target);
    }
}

static uint32 QueuedSwingSpell(Player* bot)
{
    Spell* queued = bot->GetCurrentSpell(CURRENT_MELEE_SPELL);
    return queued ? queued->m_spellInfo->Id : 0;
}

static bool SideAoeRunesReady(Player* bot, uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    SpellRuneCostEntry const* cost =
        info && info->PowerType == POWER_RUNE ? sSpellRuneCostStore.LookupEntry(info->RuneCostID) : nullptr;
    if (!cost || cost->NoRuneCost())
        return true;

    // RuneCost is in RuneType order, same as Spell::CheckRuneCost reads it
    int32 need[RUNE_DEATH];
    for (uint8 type = 0; type < RUNE_DEATH; ++type)
        need[type] = static_cast<int32>(cost->RuneCost[type]);

    int32 death = 0;
    for (uint8 i = 0; i < MAX_RUNES; ++i)
    {
        if (bot->GetRuneCooldown(i))
            continue;

        RuneType const rune = bot->GetCurrentRune(i);
        if (rune == RUNE_DEATH)
            ++death;
        else if (rune < RUNE_DEATH && need[rune] > 0)
            --need[rune];
    }

    int32 shortBy = 0;
    for (int32 left : need)
        shortBy += std::max(left, 0);

    return shortBy <= death;
}
}

Position GetAnubarakSideTankHold(Player* bot, uint8 side)
{
    AnubarakState const* state = StateOf(GET_PLAYERBOT_AI(bot));
    if (state)
        for (GripDuty const& duty : state->gripDuties)
            if (duty.dk == bot->GetGUID() && duty.side == side)
                return duty.stand;

    Position send;
    if (state && GetAnubarakSendStand(bot, *state, side, send) != AnubarakSendStand::None)
        return send;

    Creature* patch = GetAnubarakTankPatch(bot, side);
    if (!patch)
        return GetAnubarakTankSpot(bot, side);

    Position const centre = patch->GetPosition();
    for (Creature* burrower : GetAnubarakBurrowers(bot))
        if (burrower->GetVictim() == bot && !burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) &&
            !UnitOnPermafrost(burrower))
            return centre;

    Position const anchor = GetAnubarakBossAnchor(bot);
    Vec2 const toward = Delta(centre, anchor);
    float const length = Length(toward);
    if (length < ANUBARAK_SIDE_TANK_RIM)
        return centre;

    Vec2 const dir = {toward.x / length, toward.y / length};
    Creature* other = GetAnubarakTankPatch(bot, 1 - side);
    if (!other)
        return Offset(centre, dir, ANUBARAK_SIDE_TANK_RIM);

    Position const otherCentre = other->GetPosition();
    Vec2 const otherToward = Delta(otherCentre, anchor);
    float const otherLength = Length(otherToward);
    Vec2 const otherDir = otherLength > 0.1f ? Vec2{otherToward.x / otherLength, otherToward.y / otherLength}
                                             : Vec2{-dir.x, -dir.y};
    Creature* boss = GetAnubarak(bot);
    Position const lean = state && state->raidPointValid ? state->raidPoint : boss ? boss->GetPosition() : anchor;
    AnubarakPursuit::HoldDirs const dirs =
        AnubarakPursuit::SideHoldDirs(ToPoint(centre), ToPoint(otherCentre), {dir.x, dir.y}, {otherDir.x, otherDir.y},
                                      ToPoint(lean), ANUBARAK_SIDE_TANK_RIM, ANUBARAK_FRENZY_APART);
    if (!dirs.turned)
        return Offset(centre, dir, ANUBARAK_SIDE_TANK_RIM);

    Position valid;
    return OnFloor(bot, Offset(centre, {dirs.a.x, dirs.a.y}, ANUBARAK_SIDE_TANK_RIM), valid) ? valid : centre;
}

bool AnubarakSideTankBacksUp(Player* bot, Position const& hold)
{
    bool const leads = AnubarakLeadsBurrowers(bot);
    std::vector<AnubarakPursuit::Point> onTank;
    for (Creature* burrower : GetAnubarakBurrowers(bot))
    {
        if (burrower->GetVictim() != bot || burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            continue;

        if (!leads && !UnitOnPermafrost(burrower))
            return false;

        if (bot->GetExactDist2d(burrower) <= ANUBARAK_SIDE_BACKUP_REACH)
            onTank.push_back(ToPoint(burrower->GetPosition()));
    }

    return AnubarakPursuit::BackUpKeepsFront(ToPoint(bot->GetPosition()), ToPoint(hold), onTank);
}

bool AnubarakSideTankNeedsDefensive(Player* bot)
{
    return bot && bot->IsAlive() && GetAnubarakBurrowerTankSide(bot) >= 0 &&
           (bot->GetAuraCount(sSpellMgr->GetSpellIdForDifficulty(SPELL_EXPOSE_WEAKNESS, bot)) >=
                ANUBARAK_SIDE_DEFENSIVE_STACKS ||
            bot->GetHealthPct() < ANUBARAK_SIDE_DEFENSIVE_PCT);
}

static bool SideTankEarlyWave(PlayerbotAI* botAI)
{
    AnubarakState const* state = StateOf(botAI);
    return state && state->phaseValue == AnubarakPhase::Surface && !AnubarakLateWaveLanded(*state);
}

bool AnubarakSideTankKeepsLongDefensives(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive() || !AnubarakEngaged(botAI) || !AnubarakHeroic(bot) ||
        GetAnubarakBurrowerTankSide(bot) < 0)
        return false;

    float const line = SideTankEarlyWave(botAI) ? ANUBARAK_SIDE_EARLY_WAVE_KEEP_PCT : ANUBARAK_SIDE_DEFENSIVE_PCT;
    return bot->GetHealthPct() >= line;
}

bool AnubarakSideTankKeepsDefensive(PlayerbotAI* botAI, uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return info && AnubarakSideTankKeepsLongDefensives(botAI) &&
           std::max(info->RecoveryTime, info->CategoryRecoveryTime) >= ANUBARAK_SIDE_DEFENSIVE_KEEP_COOLDOWN_MS;
}

bool AnubarakSideTankDefensiveKept(PlayerbotAI* botAI, uint32 spellId)
{
    return AnubarakSideTankKeepsDefensive(botAI, spellId);
}

AnubarakBurrowerPick GetAnubarakBurrowerPick(PlayerbotAI* botAI)
{
    AnubarakBurrowerPick pick;
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    int8 const side = GetAnubarakBurrowerTankSide(bot);
    AnubarakState const* state = side >= 0 ? StateOf(botAI) : nullptr;
    if (!state)
        return pick;

    pick.side = static_cast<uint8>(side);
    pick.hold = GetAnubarakSideTankHold(bot, pick.side);

    std::unordered_map<ObjectGuid, uint8> const& owners = BurrowerOwners(bot, *state);
    Unit* current = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    std::unordered_map<Player*, uint8> onMember;
    std::unordered_map<Player*, uint8> allOnMember;
    std::unordered_map<Player*, float> farOnMember;
    uint8 heldCount = 0;
    bool looseOnHealer = false;
    float looseDist = 0.0f;
    for (Creature* burrower : GetAnubarakBurrowers(bot))
    {
        if (burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || AnubarakCastsUnder(bot, *state, burrower))
            continue;

        if (burrower->GetVictim() == bot)
        {
            ++heldCount;
            bool const taunted = TauntedBy(burrower, bot);
            if (!pick.held || (taunted && !pick.heldTaunted) || (taunted == pick.heldTaunted && burrower == current))
            {
                pick.held = burrower;
                pick.heldTaunted = taunted;
            }

            continue;
        }

        Player* victim = burrower->GetVictim() ? burrower->GetVictim()->ToPlayer() : nullptr;
        if (victim)
            ++allOnMember[victim];

        auto const owner = owners.find(burrower->GetGUID());
        if (owner == owners.end() || owner->second != pick.side)
        {
            if (bot->GetExactDist2d(burrower) <= ANUBARAK_SIDE_SHOUT_RADIUS)
                pick.otherNear = true;

            continue;
        }

        if (victim)
        {
            ++onMember[victim];
            float& farthest = farOnMember[victim];
            farthest = std::max(farthest, bot->GetExactDist2d(burrower));
        }

        if (bot->GetExactDist2d(burrower) <= ANUBARAK_SIDE_SHOUT_RADIUS)
            ++pick.looseNear;

        bool const onHealer = victim && PlayerbotAI::IsHeal(victim);
        float const dist = Dist2d(burrower->GetPosition(), pick.hold);
        if (!pick.loose || (onHealer && !looseOnHealer) || (onHealer == looseOnHealer && dist < looseDist))
        {
            pick.loose = burrower;
            looseOnHealer = onHealer;
            looseDist = dist;
        }
    }

    bool const swarm = state->phaseValue == AnubarakPhase::Swarm;
    uint8 most = 0;
    for (auto const& [member, count] : onMember)
    {
        bool const rescue = !swarm && member->GetHealthPct() < ANUBARAK_TAUNT_RESCUE_PCT;
        uint8 const taken = rescue ? count : allOnMember[member];
        if (GetAnubarakBurrowerTankSide(member) >= 0 || heldCount + taken > ANUBARAK_BURROWERS_PER_SIDE)
            continue;

        if (count > most || (count == most && pick.rescue && member->GetGUID() < pick.rescue->GetGUID()))
        {
            pick.rescue = member;
            pick.rescueFar = farOnMember[member];
            most = count;
        }
    }

    return pick;
}

bool AnubarakSideTankBossCapped(Player* bot)
{
    AnubarakMine* mine = bot && StateOf(GET_PLAYERBOT_AI(bot)) ? Mine(bot) : nullptr;
    if (!mine || GetAnubarakBurrowerTankSide(bot) < 0)
        return false;

    ThreatCapLatch& cap = mine->sideBossCap;
    uint32 const now = getMSTime();
    if (cap.memoValid && cap.memoMs == now)
        return cap.value;

    cap.memoValid = true;
    cap.memoMs = now;
    cap.value = false;
    Creature* boss = GetAnubarak(bot);
    Unit* victim = boss ? boss->GetVictim() : nullptr;
    if (!victim || victim == bot)
        return false;

    float const own = boss->GetThreatMgr().GetThreat(bot);
    float const held = boss->GetThreatMgr().GetThreat(victim);
    if (!cap.capped && own > 0.0f && own >= ANUBARAK_SIDE_BOSS_CAP * held)
        cap.capped = true;
    else if (cap.capped && own < ANUBARAK_SIDE_BOSS_RELEASE * held)
        cap.capped = false;

    cap.value = cap.capped;
    return cap.value;
}

bool GetAnubarakSideTankAoe(PlayerbotAI* botAI, AnubarakSideTankAoe& out)
{
    out = AnubarakSideTankAoe();
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    int8 const side = bot ? GetAnubarakBurrowerTankSide(bot) : -1;
    AnubarakState const* state = side >= 0 ? StateOf(botAI) : nullptr;
    if (!state || (state->phaseValue != AnubarakPhase::Surface && state->phaseValue != AnubarakPhase::Swarm) ||
        bot->HasAura(SPELL_MARK))
        return false;

    std::vector<SideAoeUnit> const units = SideAoeUnits(bot, *state, static_cast<uint8>(side));
    Unit* current = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    std::vector<Unit*> own;
    for (SideAoeUnit const& unit : units)
        if (unit.kind == SideAoeKind::Own && bot->GetExactDist2d(unit.unit) <= ANUBARAK_SIDE_AOE_NEAR)
            own.push_back(unit.unit);

    std::sort(own.begin(), own.end(), [bot, current](Unit* a, Unit* b)
              {
                  if ((a == current) != (b == current))
                      return a == current;
                  return bot->GetExactDist2d(a) < bot->GetExactDist2d(b);
              });

    if (own.size() >= ANUBARAK_BURROWERS_PER_SIDE)
    {
        bool const capped = AnubarakSideTankBossCapped(bot);
        Creature* boss = GetAnubarak(bot);
        Position const mid((own[0]->GetPositionX() + own[1]->GetPositionX()) / 2.0f,
                           (own[0]->GetPositionY() + own[1]->GetPositionY()) / 2.0f, own[0]->GetPositionZ());
        Vec2 away = boss ? Delta(boss->GetPosition(), mid) : Vec2{0.0f, 0.0f};
        float const length = Length(away);
        away = length > 0.01f ? Vec2{away.x / length, away.y / length} : Vec2{0.0f, 0.0f};

        bool const atHold = AtSideTankHold(bot, static_cast<uint8>(side));
        for (SideAoeSpell const& spell : SIDE_AOE_SPELLS)
        {
            uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell.name)->Get();
            if (!spellId || !bot->HasSpell(spellId))
                continue;

            if (std::strcmp(spell.name, "holy wrath") == 0 &&
                AnubarakGoingUnderNear(bot, bot->GetPosition(), spell.radius))
                continue;

            if (spell.ground && !atHold)
                continue;

            if (!SideAoeRunesReady(bot, spellId))
                continue;

            if (QueuedSwingSpell(bot) == spellId)
                continue;

            std::vector<std::pair<Unit*, Position>> tries;
            if (spell.shape == SideAoeShape::Point)
                for (float shift : ANUBARAK_SIDE_AOE_SHIFTS)
                    tries.emplace_back(own[0], Offset(mid, away, shift));
            else if (spell.shape == SideAoeShape::Caster)
                tries.emplace_back(own[0], bot->GetPosition());
            else
                for (Unit* target : own)
                    if (spell.shape != SideAoeShape::Disease || Diseased(botAI, target))
                        tries.emplace_back(target, target->GetPosition());

            for (auto const& [target, centre] : tries)
            {
                if (!SideAoeInReach(bot, spell, target, centre) || !botAI->CanCastSpell(spell.name, target))
                    continue;

                SideAoeVerdict const verdict =
                    JudgeHits(SideAoeCastHits(botAI, spell, spellId, target, centre, units), capped, true);
                if (verdict == SideAoeVerdict::Pass)
                {
                    out.spell = spell.name;
                    out.target = target;
                    out.point = spell.shape == SideAoeShape::Point;
                    out.pos = centre;
                    return true;
                }
            }
        }
    }

    return false;
}

bool AnubarakSideTankAreaAllowed(PlayerbotAI* botAI, std::string const& spellName, Unit* target, bool area)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    int8 const side = bot ? GetAnubarakBurrowerTankSide(bot) : -1;
    AnubarakState const* state = side >= 0 ? StateOf(botAI) : nullptr;
    if (!state)
        return true;

    if (spellName == "heroic strike")
    {
        uint32 const cleave = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "cleave")->Get();
        return !cleave || QueuedSwingSpell(bot) != cleave;
    }

    SideAoeSpell const* spell = FindSideAoeSpell(spellName);
    if (!spell && !area)
        return true;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spellName)->Get();
    if (spell && spell->ground &&
        (!AtSideTankHold(bot, static_cast<uint8>(side)) || !SideAoeRunesReady(bot, spellId)))
        return false;

    std::vector<SideAoeUnit> const units = SideAoeUnits(bot, *state, static_cast<uint8>(side));
    Unit* aimed =
        target && target != bot ? target : botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!spell)
        return std::none_of(units.begin(), units.end(), [&](SideAoeUnit const& unit)
                            {
                                return unit.kind == SideAoeKind::Other &&
                                       (InsideArea(bot->GetPosition(), unit.unit, ANUBARAK_SIDE_AOE_OTHER_REACH) ||
                                        (aimed &&
                                         InsideArea(aimed->GetPosition(), unit.unit, ANUBARAK_SIDE_AOE_OTHER_REACH)));
                            });

    if (!aimed && spell->shape != SideAoeShape::Caster)
        return true;

    if (spell->shape == SideAoeShape::Disease && !Diseased(botAI, aimed))
        return true;

    Position const centre = aimed ? aimed->GetPosition() : bot->GetPosition();
    return JudgeHits(SideAoeCastHits(botAI, *spell, spellId, aimed ? aimed : bot, centre, units),
                     AnubarakSideTankBossCapped(bot), false) == SideAoeVerdict::Pass;
}

bool AnubarakBurrowerStillRuns(Creature* burrower)
{
    Unit* victim = burrower ? burrower->GetVictim() : nullptr;
    return burrower && (!victim || !burrower->IsWithinMeleeRange(victim));
}

bool AnubarakSideTankSwarmLeash(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !AnubarakEngaged(botAI) || GetAnubarakPhase(botAI) != AnubarakPhase::Swarm)
        return false;

    int8 const side = GetAnubarakBurrowerTankSide(bot);
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (side < 0 || !target || target->GetEntry() != static_cast<uint32>(ToCNpcs::NPC_NERUBIAN_BURROWER))
        return false;

    if (target->GetVictim() == bot || AnubarakBurrowerStillRuns(target->ToCreature()))
        return true;

    Position const hold = GetAnubarakSideTankHold(bot, static_cast<uint8>(side));
    return target->GetExactDist2d(hold.GetPositionX(), hold.GetPositionY()) > ANUBARAK_TAUNT_ARRIVE;
}

Creature* GetAnubarakScarabToPickUp(Player* bot)
{
    AnubarakState const* state = SweepOf(bot);
    if (!state)
        return nullptr;

    bool const heroic = AnubarakHeroic(bot);
    bool const ownOnly = heroic && state->phaseValue == AnubarakPhase::Submerged && IsAnubarakPickupTank(bot);
    bool const healersOnly = heroic && GetAnubarakBurrowerTankSide(bot) >= 0;
    Creature* nearest = nullptr;
    float nearestDist = ANUBARAK_SCARAB_PICKUP_RANGE;
    for (Creature* scarab : ResolveAlive(bot, state->scarabs))
    {
        if (scarab->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || scarab->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
            continue;

        Unit* victim = scarab->GetVictim();
        if (!victim || (victim == bot) != ownOnly)
            continue;

        Player* victimPlayer = victim->ToPlayer();
        if (!ownOnly && ((victimPlayer && IsAnubarakTankPlayer(victimPlayer)) ||
                         (healersOnly && !(victimPlayer && PlayerbotAI::IsHeal(victimPlayer)))))
            continue;

        float const dist = bot->GetExactDist2d(scarab);
        if (dist <= nearestDist)
        {
            nearest = scarab;
            nearestDist = dist;
        }
    }

    return nearest;
}

bool AnubarakBurrowerPickupDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AnubarakEngaged(botAI))
        return false;

    if (IsAnubarakPickupTank(bot) && IsAnubarakSurfaced(GetAnubarakPhase(botAI)))
        return false;

    return static_cast<bool>(GetAnubarakBurrowerPick(botAI));
}

bool AnubarakSideTankReadyDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AnubarakEngaged(botAI) || GetAnubarakBurrowerTankSide(bot) < 0 || bot->HasAura(SPELL_MARK))
        return false;

    if (IsAnubarakPickupTank(bot) && IsAnubarakSurfaced(GetAnubarakPhase(botAI)))
        return false;

    return !GetAnubarakBurrowerPick(botAI) && !AnubarakGathers(botAI) && !IsAnubarakEscort(botAI);
}

bool AnubarakSideTankDefensiveDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AnubarakEngaged(botAI) || !AnubarakSideTankNeedsDefensive(bot))
        return false;

    uint32 const defensive = NextTankDefensive(botAI, bot, GetAnubarakPhase(botAI) != AnubarakPhase::Swarm);
    return defensive && !AnubarakSideTankDefensiveKept(botAI, defensive);
}

bool AnubarakScarabPickupDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AnubarakEngaged(botAI) || !IsAnubarakTankPlayer(bot))
        return false;

    AnubarakPhase const phase = GetAnubarakPhase(botAI);
    if (IsAnubarakPickupTank(bot) && phase != AnubarakPhase::Submerged)
        return false;

    bool const heroic = bot->GetMap()->IsHeroic();
    if (GetAnubarakBurrowerTankSide(bot) >= 0 &&
        ((!IsAnubarakSurfaced(phase) && !heroic) || AnubarakWaveImminent(botAI) || bot->HasAura(SPELL_MARK) ||
         IsAnubarakEscort(botAI)))
        return false;

    if (GetAnubarakBurrowerPick(botAI))
        return false;

    return GetAnubarakScarabToPickUp(bot) != nullptr;
}
}
