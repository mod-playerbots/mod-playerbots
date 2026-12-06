/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronPhase3.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <list>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DBCEnums.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectGuid.h"
#include "Pet.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "RaidHumanTankCall.h"
#include "RaidInstanceState.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "Unit.h"
#include "Vehicle.h"
#include "WorldSession.h"
#include "YoggSaronCommon.h"
#include "YoggSaronState.h"
#include "YoggSaronTentacles.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronTanks.h"

namespace UldYoggSaron
{
Position const& YoggSaronPhaseThreeSpot(Player* bot)
{
    if (PlayerbotAI::IsTank(bot))
        return YoggSaronPileSpot(bot);

    if (!PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot))
        return ULDUAR_YOGG_SARON_PHASE_3_MELEE_SPOT;

    float const standbyReach = 40.0f;
    std::list<Creature*> crushers;
    bot->GetCreatureListWithEntryInGrid(crushers, NPC_CRUSHER_TENTACLE,
                                        bot->GetExactDist(&ULDUAR_YOGG_SARON_PHASE_3_RANGED_SPOT) + standbyReach);

    auto const clearance = [&crushers](Position const& spot)
    {
        float nearest = std::numeric_limits<float>::max();
        for (Creature* crusher : crushers)
            if (crusher->IsAlive())
                nearest = std::min(nearest, crusher->GetExactDist2d(spot));

        return nearest;
    };

    Position const* best = &ULDUAR_YOGG_SARON_PHASE_3_RANGED_SPOT;
    float bestClearance = clearance(*best);
    if (bestClearance >= ULDUAR_YOGG_SARON_PHASE_3_RANGED_CRUSHER_CLEARANCE)
        return *best;

    for (Position const& spot : ULDUAR_YOGG_SARON_PHASE_3_RANGED_STANDBY_SPOTS)
    {
        float const spotClearance = clearance(spot);
        if (spotClearance >= ULDUAR_YOGG_SARON_PHASE_3_RANGED_CRUSHER_CLEARANCE)
            return spot;

        if (spotClearance > bestClearance)
        {
            best = &spot;
            bestClearance = spotClearance;
        }
    }

    return *best;
}

bool YoggSaronPhaseThreeStationReaches(Player* bot, Unit* target)
{
    Position const& spot = YoggSaronPhaseThreeSpot(bot);
    float const reach = PlayerbotAI::IsMelee(bot)
                            ? sPlayerbotAIConfig.MeleeDistance + bot->GetCombatReach() + target->GetCombatReach()
                            : sPlayerbotAIConfig.SpellDistance;

    return spot.GetExactDist2d(target->GetPositionX(), target->GetPositionY()) -
               ULDUAR_YOGG_SARON_PHASE_3_STATION_RADIUS <=
           reach;
}

Unit* YoggSaronMortalStrikeTarget(PlayerbotAI* botAI, char const*& reason)
{
    reason = nullptr;
    Player* bot = botAI->GetBot();
    if (YoggSaronOnBrainLevel(bot) || !YoggSaronInPhase3(botAI) || YoggThorimKeeperActive(botAI))
        return nullptr;

    constexpr float searchRadius = 10.0f;
    std::list<Creature*> guardians;
    bot->GetCreatureListWithEntryInGrid(guardians, NPC_IMMORTAL_GUARDIAN, searchRadius);

    bool const gaze = YoggSaronGazeActive(botAI);
    Creature* yogg = gaze ? YoggSaronNearestCreature(botAI, NPC_YOGG_SARON) : nullptr;

    static constexpr char const* reasons[] = {"hot", "drain", "low"};
    Unit* best = nullptr;
    size_t bestTier = 0;
    for (Creature* guardian : guardians)
    {
        if (!guardian->IsAlive() || YoggSaronHealingCut(guardian) || !bot->IsWithinMeleeRange(guardian))
            continue;

        size_t tier = 2;
        if (YoggSaronBeaconHealOn(guardian))
            tier = 0;
        else if (YoggSaronDrainLifeChannelling(guardian))
            tier = 1;
        else if (guardian->GetHealthPct() >= ULDUAR_YOGG_SARON_DRAIN_LIFE_HEALTH_PCT)
            continue;

        if ((gaze && (!yogg || !YoggSaronOutsideGaze(bot, yogg, guardian))) ||
            !YoggSaronGuardianThreatAllows(bot, guardian, guardian->GetGUID() == bot->GetTarget()))
            continue;

        if (!best || std::make_tuple(tier, guardian->GetHealth()) < std::make_tuple(bestTier, best->GetHealth()))
        {
            best = guardian;
            bestTier = tier;
        }
    }

    if (best)
        reason = reasons[bestTier];

    return best;
}

char const* YoggSaronWarlockSummon(PlayerbotAI* botAI)
{
    static constexpr std::pair<char const*, char const*> pets[] = {{"felhunter", "summon felhunter"},
                                                                   {"felguard", "summon felguard"},
                                                                   {"imp", "summon imp"},
                                                                   {"voidwalker", "summon voidwalker"},
                                                                   {"succubus", "summon succubus"}};
    for (auto const& [strategy, summon] : pets)
        if (botAI->HasStrategy(strategy, BOT_STATE_NON_COMBAT))
            return summon;

    return nullptr;
}

namespace
{
bool PetSpellDamages(SpellInfo const* spellInfo)
{
    return spellInfo->HasEffect(SPELL_EFFECT_SCHOOL_DAMAGE) || spellInfo->HasEffect(SPELL_EFFECT_WEAPON_DAMAGE) ||
           spellInfo->HasEffect(SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL) ||
           spellInfo->HasEffect(SPELL_EFFECT_NORMALIZED_WEAPON_DMG) ||
           spellInfo->HasEffect(SPELL_EFFECT_WEAPON_PERCENT_DAMAGE);
}

bool PetSpellTaunts(SpellInfo const* spellInfo)
{
    return spellInfo->HasAura(SPELL_AURA_MOD_TAUNT) || spellInfo->HasEffect(SPELL_EFFECT_ATTACK_ME) ||
           spellInfo->HasEffect(SPELL_EFFECT_THREAT);
}
}

char const* YoggSaronPetAutocastOff(Pet* pet)
{
    char const* off = nullptr;
    bool const alive = pet && pet->IsAlive();
    if (alive)
    {
        for (auto const& [spellId, petSpell] : pet->m_spells)
        {
            if (petSpell.state == PETSPELL_REMOVED)
                continue;

            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
            if (!spellInfo || !spellInfo->IsAutocastable() || !PetSpellDamages(spellInfo) ||
                PetSpellTaunts(spellInfo))
                continue;

            if (std::find(pet->m_autospells.begin(), pet->m_autospells.end(), spellId) == pet->m_autospells.end())
            {
                off = spellInfo->SpellName[0];
                break;
            }
        }
    }

    return off;
}

namespace
{
struct YoggSaronDot
{
    char const* spell;
    bool refreshEarly;
};

std::vector<YoggSaronDot> YoggSaronDotSpells(PlayerbotAI* botAI)
{
    switch (botAI->GetBot()->getClass())
    {
        case CLASS_WARLOCK:
            if (botAI->HasSpell("unstable affliction"))
                return {{"corruption", true}, {"unstable affliction", true}};
            return {{"corruption", true}, {"immolate", true}};
        case CLASS_PRIEST:
            return {{"vampiric touch", true}, {"shadow word: pain", true}, {"devouring plague", false}};
        case CLASS_DRUID:
            return {{"insect swarm", true}, {"moonfire", true}};
        case CLASS_HUNTER:
            return {{"serpent sting", true}};
        case CLASS_MAGE:
            return {{"living bomb", false}};
        case CLASS_SHAMAN:
            return {{"flame shock", true}};
        default:
            return {};
    }
}
}

char const* YoggSaronPhase3YoggDot(PlayerbotAI* botAI, Unit*& yogg)
{
    yogg = nullptr;
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot) || PlayerbotAI::IsTank(bot) ||
        YoggSaronOnBrainLevel(bot) || !YoggSaronInPhase3(botAI))
        return nullptr;

    std::vector<YoggSaronDot> const dots = YoggSaronDotSpells(botAI);
    if (dots.empty())
        return nullptr;

    Creature* boss = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    if (!boss || !boss->IsAlive() || boss->HasAura(SPELL_LUNATIC_GAZE_YS))
        return nullptr;

    for (YoggSaronDot const& dot : dots)
    {
        uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", dot.spell)->Get();
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (!info || !bot->IsWithinCombatRange(boss, info->GetMaxRange(false, bot)))
            continue;

        if (Aura const* aura = boss->GetAura(spellId, bot->GetGUID()))
        {
            int32 const lead = static_cast<int32>(info->CalcCastTime(bot)) + ULDUAR_YOGG_SARON_PHASE_3_DOT_REFRESH_MS;
            if (!dot.refreshEarly || aura->GetDuration() > lead)
                continue;
        }

        if (!bot->IsWithinLOSInMap(boss))
            return nullptr;

        if (!botAI->CanCastSpell(dot.spell, boss))
            continue;

        yogg = boss;
        return dot.spell;
    }

    return nullptr;
}

bool YoggSaronPhase3UnderBurnLine(PlayerbotAI* botAI)
{
    if (!YoggSaronInPhase3(botAI))
        return false;

    Creature* boss = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);

    return boss && boss->IsAlive() && boss->GetHealthPct() < ULDUAR_YOGG_SARON_PHASE_3_BURN_PCT;
}

bool YoggSaronPhase3Burn(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot) || PlayerbotAI::IsTank(bot) ||
        YoggSaronOnBrainLevel(bot) || !YoggSaronInPhase3(botAI))
        return false;

    bool const burn = YoggSaronPhase3UnderBurnLine(botAI);

    return burn;
}

bool YoggSaronGazeActive(PlayerbotAI* botAI)
{
    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);

    return yogg && yogg->IsAlive() && yogg->HasAura(SPELL_LUNATIC_GAZE_YS);
}

bool YoggSaronOutsideGaze(Player* bot, Unit* yogg, Unit* target)
{
    if (!bot || !yogg || !target)
        return false;

    float const pi = static_cast<float>(M_PI);
    float const offset = Position::NormalizeOrientation(bot->GetAngle(target) - bot->GetAngle(yogg));
    float const separation = offset > pi ? 2.0f * pi - offset : offset;

    return separation >= ULDUAR_YOGG_SARON_GAZE_SAFE_SEPARATION;
}

bool YoggSaronPhase3LustWanted(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_SHAMAN || bot->HasAura(SPELL_SATED) || bot->HasAura(SPELL_EXHAUSTION))
        return false;

    if (!YoggSaronInPhase3(botAI))
        return false;

    if (!botAI->CanCastSpell("heroism", bot) && !botAI->CanCastSpell("bloodlust", bot))
        return false;

    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && (member->HasAura(SPELL_HEROISM_SHAMAN) || member->HasAura(SPELL_BLOODLUST_SHAMAN)))
                return false;
        }
    }

    return true;
}

bool YoggSaronPhase3LustReady(PlayerbotAI* botAI)
{
    if (!YoggSaronPhase3UnderBurnLine(botAI))
        return false;

    return true;
}

namespace
{
const std::vector<uint32> yoggSaronPetTargets = {NPC_GUARDIAN_OF_YS, NPC_CONSTRICTOR_TENTACLE,
                                                 NPC_CORRUPTOR_TENTACLE, NPC_MARKED_IMMORTAL_GUARDIAN,
                                                 NPC_IMMORTAL_GUARDIAN};

struct PetTargetInRangeCheck
{
    Acore::AnyUnitInObjectRangeCheck inRange;

    bool operator()(Unit* unit)
    {
        if (!unit->IsAlive())
            return false;

        return std::find(yoggSaronPetTargets.begin(), yoggSaronPetTargets.end(), unit->GetEntry()) !=
                   yoggSaronPetTargets.end() &&
               inRange(unit);
    }
};

bool PetLeftoverSpent(Unit* tentacle)
{
    if (YoggSaronConstrictorHolding(tentacle) ||
        ULDUAR_YOGG_SARON_PHASE_3_RANGED_SPOT.GetExactDist2d(tentacle->GetPositionX(), tentacle->GetPositionY()) -
                ULDUAR_YOGG_SARON_PHASE_3_STATION_RADIUS <=
            sPlayerbotAIConfig.SpellDistance)
        return false;

    float const health = tentacle->GetHealthPct();
    if (tentacle->GetEntry() == NPC_CORRUPTOR_TENTACLE && health > ULDUAR_YOGG_SARON_PET_FAR_CORRUPTOR_PCT)
        return true;

    return YoggSaronStagedBeaconHealReaches(tentacle) && health > ULDUAR_YOGG_SARON_PET_LEFTOVER_SPENT_PCT;
}
}

bool YoggSaronPetLeftoverSpent(PlayerbotAI* botAI, Unit* tentacle)
{
    if (!tentacle || !tentacle->IsAlive() ||
        (tentacle->GetEntry() != NPC_CORRUPTOR_TENTACLE && tentacle->GetEntry() != NPC_CONSTRICTOR_TENTACLE))
        return false;

    if (YoggSaronOnBrainLevel(botAI->GetBot()) || !YoggSaronInPhase3(botAI) || YoggThorimKeeperActive(botAI))
        return false;

    return PetLeftoverSpent(tentacle);
}

Unit* YoggSaronPetFallbackTarget(PlayerbotAI* botAI, Creature* pet)
{
    if (!pet)
        return nullptr;

    std::vector<Unit*> found;
    PetTargetInRangeCheck check{Acore::AnyUnitInObjectRangeCheck(pet, ULDUAR_YOGG_SARON_PET_TARGET_RADIUS)};
    Acore::UnitListSearcher<PetTargetInRangeCheck> searcher(pet, found, check);
    Cell::VisitObjects(pet, searcher, ULDUAR_YOGG_SARON_PET_TARGET_RADIUS);

    Unit* nearest = nullptr;
    float best = 0.0f;
    for (Unit* candidate : found)
    {
        if (pet->IsPet() && YoggSaronPetLeftoverSpent(botAI, candidate))
            continue;

        float const distance = pet->GetExactDist2d(candidate);
        if (!nearest || distance < best)
        {
            nearest = candidate;
            best = distance;
        }
    }

    return nearest;
}

Unit* YoggSaronPhase3PetYogg(PlayerbotAI* botAI, Creature* pet)
{
    Player* bot = botAI->GetBot();
    if (!pet || !pet->IsPet() || !pet->IsAlive() || YoggSaronOnBrainLevel(bot) || !YoggSaronInPhase3(botAI) ||
        YoggThorimKeeperActive(botAI))
        return nullptr;

    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    if (!yogg || !yogg->IsAlive() || yogg->HasAura(SPELL_SHADOW_BARRIER) || !bot->IsValidAttackTarget(yogg))
        return nullptr;

    float const back = Position::NormalizeOrientation(yogg->GetOrientation() + float(M_PI));
    float const reach = yogg->GetCombatReach() + pet->GetCombatReach();
    Position const behind(yogg->GetPositionX() + reach * std::cos(back), yogg->GetPositionY() + reach * std::sin(back),
                          yogg->GetPositionZ());
    bool const inReach = pet->IsWithinMeleeRange(yogg);

    std::list<Creature*> crushers;
    yogg->GetCreatureListWithEntryInGrid(crushers, NPC_CRUSHER_TENTACLE, ULDUAR_YOGG_SARON_PET_LEFTOVER_SEARCH_RADIUS);
    for (Creature* crusher : crushers)
    {
        if (!crusher->IsAlive() || YoggSaronCrusherStunHolds(botAI, crusher))
            continue;

        if (crusher->GetExactDist2d(behind) <= ULDUAR_YOGG_SARON_CRUSH_RANGE ||
            (inReach && crusher->GetExactDist2d(pet) <= ULDUAR_YOGG_SARON_CRUSH_RANGE))
            return nullptr;
    }

    return yogg;
}

Unit* YoggSaronPhase3PetLeftover(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (YoggSaronOnBrainLevel(bot) || !YoggSaronInPhase3(botAI))
        return nullptr;

    bool const thorim = YoggThorimKeeperActive(botAI);

    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    if (!yogg)
        return nullptr;

    std::list<Creature*> leftovers;
    yogg->GetCreatureListWithEntryInGrid(leftovers, {NPC_CORRUPTOR_TENTACLE, NPC_CONSTRICTOR_TENTACLE},
                                         ULDUAR_YOGG_SARON_PET_LEFTOVER_SEARCH_RADIUS);
    if (leftovers.empty())
        return nullptr;

    std::list<Creature*> crushers;
    yogg->GetCreatureListWithEntryInGrid(crushers, NPC_CRUSHER_TENTACLE, ULDUAR_YOGG_SARON_PET_LEFTOVER_SEARCH_RADIUS);

    auto const rank = [thorim](Creature* tentacle)
    {
        return std::make_tuple(!YoggSaronConstrictorHolding(tentacle), thorim || !YoggSaronBeaconHealReaches(tentacle),
                               tentacle->GetHealth(), tentacle->GetGUID());
    };

    Creature* best = nullptr;
    for (Creature* leftover : leftovers)
    {
        if (!leftover->IsAlive() || (!thorim && PetLeftoverSpent(leftover)))
            continue;

        bool const nearCrusher = std::any_of(crushers.begin(), crushers.end(), [botAI, leftover](Creature* crusher)
            {
                return crusher->IsAlive() && !YoggSaronCrusherStunHolds(botAI, crusher) &&
                       crusher->GetExactDist2d(leftover) <= ULDUAR_YOGG_SARON_CRUSH_RANGE;
            });
        if (nearCrusher)
            continue;

        if (!best || rank(leftover) < rank(best))
            best = leftover;
    }

    return best;
}
}
