/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronPets.h"
#include "CharmInfo.h"
#include "CreatureAI.h"
#include "EncounterHelpers.h"
#include "MotionMaster.h"
#include "Pet.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "UldHardMode.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronState.h"
#include "YoggSaronTentacles.h"
#include <algorithm>
#include <cmath>

namespace UldYoggSaron
{
namespace
{
bool OnPlatformInPhase3(Player* bot) { return !YoggSaronOnBrainLevel(bot) && YoggSaronInPhase3(bot); }

std::vector<Creature*> SwingingCrushers(Player* bot, Creature* center, float radius)
{
    std::vector<Creature*> crushers = LivingAround(bot, center, {NPC_CRUSHER_TENTACLE}, radius);
    std::erase_if(crushers, [bot](Creature* crusher) { return YoggSaronCrusherStunHolds(bot, crusher); });
    return crushers;
}

bool IsSwingingCrusher(Player* bot, Unit* unit)
{
    return unit && unit->IsAlive() && unit->GetEntry() == NPC_CRUSHER_TENTACLE &&
           !YoggSaronCrusherStunHolds(bot, unit);
}

bool TentacleSpent(Unit* tentacle)
{
    if (YoggSaronConstrictorHolding(tentacle) ||
        ULDUAR_YOGG_SARON_PHASE_3_RANGED_SPOT.GetExactDist2d(tentacle) - ULDUAR_YOGG_SARON_PHASE_3_STATION_RADIUS <=
            sPlayerbotAIConfig.SpellDistance)
        return false;

    float const health = tentacle->GetHealthPct();
    return (tentacle->GetEntry() == NPC_CORRUPTOR_TENTACLE && health > ULDUAR_YOGG_SARON_PET_FAR_CORRUPTOR_PCT) ||
           (health > ULDUAR_YOGG_SARON_PET_LEFTOVER_SPENT_PCT && YoggSaronStagedBeaconHealReaches(tentacle));
}

bool LeftoverSpent(Player* bot, Unit* tentacle)
{
    return tentacle && tentacle->IsAlive() &&
           (tentacle->GetEntry() == NPC_CORRUPTOR_TENTACLE || tentacle->GetEntry() == NPC_CONSTRICTOR_TENTACLE) &&
           OnPlatformInPhase3(bot) && !YoggThorimKeeperActive(AiOf(bot)) && TentacleSpent(tentacle);
}

Unit* LeftoverTentacle(Player* bot)
{
    Creature* yogg = OnPlatformInPhase3(bot) ? YoggSaronNearestCreature(bot, NPC_YOGG_SARON) : nullptr;
    if (!yogg)
        return nullptr;

    constexpr float radius = ULDUAR_YOGG_SARON_PET_LEFTOVER_SEARCH_RADIUS;
    bool const thorim = YoggThorimKeeperActive(AiOf(bot));
    std::vector<Creature*> leftovers =
        LivingAround(bot, yogg, {NPC_CORRUPTOR_TENTACLE, NPC_CONSTRICTOR_TENTACLE}, radius);
    std::erase_if(leftovers, [thorim](Creature* tentacle) { return !thorim && TentacleSpent(tentacle); });
    if (leftovers.empty())
        return nullptr;

    std::vector<Creature*> const crushers = SwingingCrushers(bot, yogg, radius);
    return Lowest(
        leftovers,
        [&](Creature* tentacle)
        {
            return std::ranges::none_of(crushers, [tentacle](Creature* crusher)
                                        { return crusher->GetExactDist2d(tentacle) <= ULDUAR_YOGG_SARON_CRUSH_RANGE; });
        },
        [thorim](Creature* tentacle)
        {
            return std::tuple(!YoggSaronConstrictorHolding(tentacle), thorim || !YoggSaronBeaconHealReaches(tentacle),
                              tentacle->GetHealth(), tentacle->GetGUID());
        });
}

Unit* YoggFor(Player* bot, Creature* pet)
{
    if (!pet || !pet->IsPet() || !pet->IsAlive() || !OnPlatformInPhase3(bot) || YoggThorimKeeperActive(AiOf(bot)))
        return nullptr;

    Creature* yogg = LivingYogg(bot);
    if (!yogg || yogg->HasAura(SPELL_SHADOW_BARRIER) || !bot->IsValidAttackTarget(yogg))
        return nullptr;

    float const back = Position::NormalizeOrientation(yogg->GetOrientation() + static_cast<float>(M_PI));
    float const reach = yogg->GetCombatReach() + pet->GetCombatReach();
    Position const behind(yogg->GetPositionX() + reach * std::cos(back), yogg->GetPositionY() + reach * std::sin(back),
                          yogg->GetPositionZ());
    bool const inReach = pet->IsWithinMeleeRange(yogg);
    bool const crushed = std::ranges::any_of(
        SwingingCrushers(bot, yogg, ULDUAR_YOGG_SARON_PET_LEFTOVER_SEARCH_RADIUS),
        [&](Creature* crusher)
        {
            return crusher->GetExactDist2d(behind) <= ULDUAR_YOGG_SARON_CRUSH_RANGE ||
                   (inReach && crusher->GetExactDist2d(pet) <= ULDUAR_YOGG_SARON_CRUSH_RANGE);
        });
    return crushed ? nullptr : yogg;
}

Unit* FallbackTarget(Player* bot, Creature* pet)
{
    constexpr float radius = ULDUAR_YOGG_SARON_PET_TARGET_RADIUS;
    return Lowest(
        LivingAround(bot, pet,
                     {NPC_GUARDIAN_OF_YS, NPC_CONSTRICTOR_TENTACLE, NPC_CORRUPTOR_TENTACLE,
                      NPC_MARKED_IMMORTAL_GUARDIAN, NPC_IMMORTAL_GUARDIAN},
                     radius),
        [&](Creature* candidate)
        { return pet->IsWithinDistInMap(candidate, radius) && !(pet->IsPet() && LeftoverSpent(bot, candidate)); },
        [pet](Creature* candidate) { return pet->GetExactDist2d(candidate); });
}

void Hush(Player* bot, Creature* pet)
{
    // emplace on purpose: a second hush must not save passive as the stance to give back.
    Mine(bot).hushed.emplace(pet->GetGUID(), pet->GetReactState());
    pet->SetReactState(REACT_PASSIVE);
}

void Unhush(Player* bot, Creature* pet)
{
    auto& hushed = Mine(bot).hushed;
    auto const it = hushed.find(pet->GetGUID());
    if (it == hushed.end())
        return;

    pet->SetReactState(ReactStates(it->second));
    hushed.erase(it);
}

void Command(Creature* pet, bool attack)
{
    if (CharmInfo* charm = pet->GetCharmInfo())
        charm->SetIsCommandAttack(attack);
}

void Follow(Player* bot, Creature* pet)
{
    pet->GetMotionMaster()->MoveFollow(bot, PET_FOLLOW_DIST, pet->GetFollowAngle());
}

void GuardPet(Player* bot, Creature* pet, Unit* target, Unit* leftover, bool ownerOnCrusher)
{
    Unit* const wanted = !pet->IsPet() ? nullptr : leftover ? leftover : YoggFor(bot, pet);
    Unit* const victim = pet->GetVictim();
    bool const spent = pet->IsPet() && LeftoverSpent(bot, victim);
    bool const touching = std::ranges::any_of(
        SwingingCrushers(bot, pet, ULDUAR_YOGG_SARON_CRUSH_RANGE),
        [pet](Creature* crusher) { return crusher->GetVictim() == pet || crusher->IsWithinMeleeRange(pet); });
    bool const onCrusher = IsSwingingCrusher(bot, victim);

    if (!touching && !onCrusher && !ownerOnCrusher)
    {
        Unhush(bot, pet);
        if (wanted)
        {
            if (victim != wanted)
                EncounterHelpers::CommandPetAttack(pet, wanted);

            return;
        }

        if (!spent || !pet->AI())
            return;

        Unit* const next = target && !LeftoverSpent(bot, target) ? target : nullptr;
        Command(pet, next != nullptr);
        if (next)
            pet->AI()->AttackStart(next);
        else
        {
            pet->AttackStop();
            Follow(bot, pet);
        }

        return;
    }

    Hush(bot, pet);

    bool const stays = !touching && !spent && victim && victim->IsAlive() && victim->GetEntry() != NPC_CRUSHER_TENTACLE;
    Unit* const elsewhere = wanted ? wanted : stays ? victim : target ? target : FallbackTarget(bot, pet);
    Command(pet, elsewhere != nullptr);

    bool const leaves = touching || onCrusher || (spent && !elsewhere);
    if (leaves)
        pet->AttackStop();

    if (elsewhere && elsewhere != pet->GetVictim() && pet->AI())
        pet->AI()->AttackStart(elsewhere);
    else if (!elsewhere && leaves)
        Follow(bot, pet);
}

char const* SummonSpell(Player* bot)
{
    constexpr std::pair<char const*, char const*> pets[] = {{"felhunter", "summon felhunter"},
                                                            {"felguard", "summon felguard"},
                                                            {"imp", "summon imp"},
                                                            {"voidwalker", "summon voidwalker"},
                                                            {"succubus", "summon succubus"}};
    for (auto const& [strategy, summon] : pets)
        if (AiOf(bot)->HasStrategy(strategy, BOT_STATE_NON_COMBAT))
            return summon;

    return nullptr;
}

bool DamagesWithoutTaunt(SpellInfo const* spell)
{
    bool const damages = std::ranges::any_of(
        std::array{SPELL_EFFECT_SCHOOL_DAMAGE, SPELL_EFFECT_WEAPON_DAMAGE, SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL,
                   SPELL_EFFECT_NORMALIZED_WEAPON_DMG, SPELL_EFFECT_WEAPON_PERCENT_DAMAGE},
        [spell](SpellEffects effect) { return spell->HasEffect(effect); });
    return damages && !spell->HasAura(SPELL_AURA_MOD_TAUNT) && !spell->HasEffect(SPELL_EFFECT_ATTACK_ME) &&
           !spell->HasEffect(SPELL_EFFECT_THREAT);
}

bool SpellSwitchedOff(Pet* pet)
{
    for (auto const& [spellId, petSpell] : pet->m_spells)
    {
        SpellInfo const* spell = petSpell.state == PETSPELL_REMOVED ? nullptr : sSpellMgr->GetSpellInfo(spellId);
        if (spell && spell->IsAutocastable() && DamagesWithoutTaunt(spell) &&
            std::ranges::find(pet->m_autospells, spellId) == pet->m_autospells.end())
            return true;
    }

    return false;
}
}

bool PetGuardDue(Player* bot)
{
    if (bot->m_Controlled.empty() || !YoggSaronEncounterActive(bot))
        return false;

    auto const onCrusher = [](Unit* unit) { return unit && unit->GetEntry() == NPC_CRUSHER_TENTACLE; };
    Unit* target = CurrentTargetOf(bot);
    if (onCrusher(target) && target->IsAlive())
        return true;

    for (Unit* controlled : bot->m_Controlled)
    {
        Creature* creature = controlled->ToCreature();
        Unit* victim = controlled->GetVictim();
        if (onCrusher(victim) || (controlled->IsPet() && LeftoverSpent(bot, victim)))
            return true;

        if (Unit* yogg = YoggFor(bot, creature); yogg && victim != yogg)
            return true;

        if ((creature && creature->HasReactState(REACT_PASSIVE)) ||
            controlled->FindNearestCreature(NPC_CRUSHER_TENTACLE, ULDUAR_YOGG_SARON_CRUSH_RANGE, true))
            return true;
    }

    return bot->GetPet() && LeftoverTentacle(bot);
}

bool GuardPets(Player* bot)
{
    std::vector<Creature*> owned;
    for (Unit* controlled : bot->m_Controlled)
        if (Creature* creature = controlled->ToCreature())
            owned.push_back(creature);

    if (owned.empty())
        return false;

    Unit* target = CurrentTargetOf(bot);
    bool const ownerOnCrusher = IsSwingingCrusher(bot, target);
    if (target && (!target->IsAlive() || target->GetEntry() == NPC_CRUSHER_TENTACLE))
        target = nullptr;

    Unit* const leftover = bot->GetPet() ? LeftoverTentacle(bot) : nullptr;
    for (Creature* pet : owned)
        GuardPet(bot, pet, target, leftover, ownerOnCrusher);

    return false;
}

bool PetSummonDue(Player* bot)
{
    if (bot->getClass() != CLASS_WARLOCK || (bot->GetPet() && bot->GetPet()->IsAlive()) || !OnPlatformInPhase3(bot))
        return false;

    char const* summon = SummonSpell(bot);
    return summon && AiOf(bot)->CanCastSpell(summon, bot);
}

bool SummonPet(Player* bot)
{
    char const* summon = SummonSpell(bot);
    if (!summon)
        return false;

    char const* spell = AiOf(bot)->CanCastSpell("fel domination", bot) ? "fel domination" : summon;
    return AiOf(bot)->CastSpell(spell, bot);
}

bool PetAutocastOff(Player* bot)
{
    if (!YoggSaronEncounterActive(bot))
        return false;

    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsAlive() || !SpellSwitchedOff(pet))
        return false;

    YoggSaronMine& mine = Mine(bot);
    if (pet->GetGUID() == mine.petToggled &&
        getMSTimeDiff(mine.petToggledMs, getMSTime()) < ULDUAR_YOGG_SARON_PET_AUTOCAST_RETRY_MS)
        return false;

    mine.petToggled = pet->GetGUID();
    mine.petToggledMs = getMSTime();
    return true;
}
}
