/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronNova.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "UldEncounterGate.h"
#include "YoggSaronSara.h"
#include "YoggSaronState.h"
#include <algorithm>
#include <string_view>

namespace UldYoggSaron
{
namespace
{
using Guardians = std::vector<Creature*>;

constexpr float BLAST_RADIUS = ULDUAR_YOGG_SARON_SHADOW_NOVA_TRIGGER_RADIUS;
constexpr char const* SHADOW_AURA = "shadow resistance aura";

struct Feint
{
    uint32 spellId = 0;
    Unit* target = nullptr;
    bool running = false;
    bool enough = false;
};

Guardians LowGuardians(Player* from, float gate, float radius)
{
    Guardians low = GuardiansAround(from, radius);
    std::erase_if(low, [gate](Creature* guardian) { return guardian->GetHealthPct() > gate; });
    return low;
}

uint32 DamageEach(Unit* target)
{
    return target->GetResistance(SPELL_SCHOOL_SHADOW) >= ULDUAR_YOGG_SARON_NOVA_RESISTED_AT
               ? ULDUAR_YOGG_SARON_NOVA_RESISTED_DAMAGE
               : ULDUAR_YOGG_SARON_NOVA_EXPECTED_DAMAGE;
}

uint32 DamageFrom(Guardians const& low, Unit* target)
{
    auto const reaching = std::ranges::count_if(
        low, [target](Creature* guardian) { return target->GetExactDist2d(guardian) <= BLAST_RADIUS; });
    if (!reaching)
        return 0;

    uint32 const expected = std::min<uint32>(reaching, ULDUAR_YOGG_SARON_NOVA_MAX_CHAIN) * DamageEach(target);
    return target->HasAura(SPELL_SARAS_FERVOR) ? expected * 2 : expected;
}

bool Kills(uint32 expected, Unit* target) { return expected && target->GetHealth() <= expected; }

bool KillsInAChain(Player* bot, Player* member, uint32 expected)
{
    return Kills(expected, member) &&
           (expected >= ULDUAR_YOGG_SARON_NOVA_MAX_CHAIN * DamageEach(member) ||
            member->HasAura(SPELL_SARAS_BLESSING) ||
            YoggSaronGuardianDiedWithin(bot, ULDUAR_YOGG_SARON_P1_NOVA_GAP_MS));
}

uint32 BlastLeftMs(Creature const* guardian)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(guardian);
    if (!state)
        return ULDUAR_YOGG_SARON_NOVA_NOW_DUE_MS;

    auto const gate = state->novaGates.find(guardian->GetGUID());
    uint32 const since = gate != state->novaGates.end() ? getMSTimeDiff(gate->second, getMSTime()) : 0;
    return since < ULDUAR_YOGG_SARON_NOVA_NOW_DUE_MS ? ULDUAR_YOGG_SARON_NOVA_NOW_DUE_MS - since
                                                     : ULDUAR_YOGG_SARON_NOVA_OVERDUE_NEED_MS;
}

uint32 NeedFrom(Guardians const& low, Unit* target)
{
    std::optional<uint32> need;
    for (Creature* guardian : low)
        if (guardian->GetHealthPct() <= ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT &&
            target->GetExactDist2d(guardian) <= BLAST_RADIUS)
            need = std::min(need.value_or(UINT32_MAX), BlastLeftMs(guardian));

    return need.value_or(ULDUAR_YOGG_SARON_NOVA_SOON_WINDOW_MS);
}

Feint FeintFor(Player* bot, uint32 needMs)
{
    Feint feint;
    if (!needMs || bot->getClass() != CLASS_ROGUE || !bot->IsAlive())
        return feint;

    feint.spellId = SpellIdOf(bot, "feint");
    SpellInfo const* info = feint.spellId ? sSpellMgr->GetSpellInfo(feint.spellId) : nullptr;
    if (!info)
        return feint;

    Guardians const low = LowGuardians(bot, ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT, BLAST_RADIUS);
    uint32 const expected = DamageFrom(low, bot);
    feint.enough = bot->GetHealth() > expected - expected * ULDUAR_YOGG_SARON_NOVA_FEINT_CUT_PCT / 100;

    if (Aura const* aura = bot->GetAura(feint.spellId))
    {
        feint.running = aura->GetDuration() < 0 || static_cast<uint32>(aura->GetDuration()) >= needMs;
        return feint;
    }

    if (bot->HasAura(SPELL_CLOAK_OF_SHADOWS) || info->GetMaxDuration() < static_cast<int32>(needMs) ||
        info->CalcPowerCost(bot, info->GetSchoolMask()) > static_cast<int32>(bot->GetPower(POWER_ENERGY)))
        return feint;

    std::vector<Unit*> targets{bot->GetVictim()};
    targets.insert(targets.end(), low.begin(), low.end());
    auto const pick = std::ranges::find_if(targets,
                                           [&](Unit* target)
                                           {
                                               return target && bot->IsWithinMeleeRange(target) &&
                                                      AiOf(bot)->CanCastSpell(feint.spellId, target);
                                           });
    feint.target = pick != targets.end() ? *pick : nullptr;
    return feint;
}

uint32 DamageAfterOwnButton(Guardians const& low, Player* member, uint32 expected)
{
    PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
    if (!memberAI)
        return expected;

    uint32 const needMs = NeedFrom(low, member);
    uint8 cut = BestMagicDefensiveCut(memberAI, member, needMs);
    Feint const feint = FeintFor(member, needMs);
    if (feint.running || feint.target)
        cut = std::max(cut, ULDUAR_YOGG_SARON_NOVA_FEINT_CUT_PCT);

    return expected - expected * cut / 100;
}

std::vector<Player*> BlastTakers(Player* bot)
{
    std::vector<Player*> takers = LivingRaiders(bot);
    std::erase_if(takers, [](Player* member) { return PlayerbotAI::IsRanged(member) || PlayerbotAI::IsHeal(member); });
    return takers;
}

Player* DyingInTheBlast(Player* bot)
{
    Guardians const low = LowGuardians(bot, ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT, ULDUAR_YOGG_SARON_P1_ROOM_RADIUS);
    if (low.empty())
        return nullptr;

    Player* victim = nullptr;
    int64 worst = 0;
    for (Player* member : BlastTakers(bot))
    {
        uint32 const expected = DamageFrom(low, member);
        if (member == bot || bot->GetExactDist2d(member) > sPlayerbotAIConfig.SpellDistance ||
            !KillsInAChain(bot, member, expected))
            continue;

        int64 const margin = int64(member->GetHealth()) - int64(DamageAfterOwnButton(low, member, expected));
        if (margin <= 0 && (!victim || margin < worst))
        {
            victim = member;
            worst = margin;
        }
    }

    return victim;
}

bool SacrificeAffordable(Player* caster, Player* victim)
{
    Guardians const low =
        LowGuardians(caster, ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT, ULDUAR_YOGG_SARON_P1_ROOM_RADIUS);
    uint32 const moved = DamageFrom(low, victim) * ULDUAR_YOGG_SARON_SACRIFICE_TRANSFER_PCT / 100;
    if (caster->GetHealth() > DamageFrom(low, caster) + moved)
        return true;

    return false;
}

Player* ElectedShadowPaladin(Player* bot)
{
    if (bot->getClass() != CLASS_PALADIN || !YoggSaronInPhase1Room(bot))
        return nullptr;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (state && state->roarExpected)
        return nullptr;

    return Lowest(
        Raiders(bot),
        [](Player* member)
        {
            return member->getClass() == CLASS_PALADIN && member->IsAlive() && GET_PLAYERBOT_AI(member) &&
                   member->HasActiveSpell(SPELL_AURA_MASTERY) && SpellIdOf(member, SHADOW_AURA);
        },
        [](Player* member) { return member->GetGUID(); });
}

char const* RaidCover(Player* bot)
{
    PlayerbotAI* botAI = AiOf(bot);
    if (bot->getClass() != CLASS_PALADIN)
        return nullptr;

    if (YoggSaronShadowAuraHeld(bot) && botAI->HasAura(SHADOW_AURA, bot, false, true) &&
        botAI->CanCastSpell("aura mastery", bot))
        return "aura mastery";

    return botAI->CanCastSpell("divine sacrifice", bot) ? "divine sacrifice" : nullptr;
}

uint32 DyingCount(Player* bot)
{
    Guardians const low = LowGuardians(bot, ULDUAR_YOGG_SARON_NOVA_SOON_HEALTH_PCT, ULDUAR_YOGG_SARON_P1_ROOM_RADIUS);
    if (low.empty())
        return 0;

    return static_cast<uint32>(std::ranges::count_if(
        BlastTakers(bot), [&](Player* member) { return KillsInAChain(bot, member, DamageFrom(low, member)); }));
}

struct Button
{
    uint32 spellId = 0;
    Unit* target = nullptr;
};

Button NovaButton(Player* bot)
{
    uint32 const needMs = YoggSaronNovaNeedMs(bot, true);
    Feint const feint = FeintFor(bot, needMs);
    if (!needMs || (feint.running && feint.enough))
        return {};

    if (!feint.target || !feint.enough)
        if (uint32 const spellId = NextMagicDefensive(AiOf(bot), bot, needMs))
            return {spellId, bot};

    return {feint.spellId, feint.target};
}
}

void StampYoggSaronNovaGates(YoggSaronEncounterState& state, Player* bot)
{
    for (Creature const* guardian :
         LowGuardians(bot, ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT, ULDUAR_YOGG_SARON_P1_ROOM_RADIUS))
        state.novaGates.emplace(guardian->GetGUID(), getMSTime());
}

std::vector<Creature*> GetYoggSaronNovaThreats(Player* bot, float radius)
{
    bool const fervor = bot->HasAura(SPELL_SARAS_FERVOR);
    bool const atRange = PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot) || YoggSaronHandoverBackLine(bot) ||
                         YoggSaronNovaFrail(bot);
    if (!fervor && !atRange && (PlayerbotAI::IsTank(bot) || YoggSaronInPhase1(bot)))
        return {};

    Guardians low = LowGuardians(
        bot, fervor ? ULDUAR_YOGG_SARON_FERVOR_NOVA_HEALTH_PCT : ULDUAR_YOGG_SARON_GUARDIAN_NOVA_HEALTH_PCT, radius);
    if (atRange && !fervor)
        std::erase_if(low, [bot](Creature* guardian)
                      { return guardian->GetVictim() != bot && YoggSaronGuardianOnTheStack(guardian); });

    return low;
}

bool YoggSaronFervorNovaNear(Player* bot)
{
    return bot->HasAura(SPELL_SARAS_FERVOR) &&
           !GetYoggSaronNovaThreats(bot, ULDUAR_YOGG_SARON_FERVOR_HOLD_RADIUS).empty();
}

bool YoggSaronNovaFrail(Player* bot)
{
    if (bot->getClass() != CLASS_SHAMAN || PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot) ||
        bot->GetMaxHealth() > DamageEach(bot) || !YoggSaronInPhase1(bot) || YoggSaronHandoverState(bot).clearing)
        return false;

    if (Aura const* rage = bot->GetAura(SPELL_SHAMANISTIC_RAGE))
        return rage->GetDuration() < ULDUAR_YOGG_SARON_NOVA_RAGE_LEAVE_MS;

    return !bot->HasSpell(SPELL_SHAMANISTIC_RAGE) || bot->GetSpellHistory()->HasCooldown(SPELL_SHAMANISTIC_RAGE);
}

uint32 YoggSaronNovaNeedMs(Player* target, bool now)
{
    if (!target || !target->IsAlive())
        return 0;

    Guardians const low = LowGuardians(
        target, now ? ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT : ULDUAR_YOGG_SARON_NOVA_SOON_HEALTH_PCT, BLAST_RADIUS);
    return Kills(DamageFrom(low, target), target) ? NeedFrom(low, target) : 0;
}

bool YoggSaronGuardianDiedWithin(Player* bot, uint32 ms)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && state->lastGuardianDeathMs && getMSTimeDiff(state->lastGuardianDeathMs, getMSTime()) < ms;
}

ObjectGuid NovaGuardian(Player* bot)
{
    Creature* next = Lowest(LowGuardians(bot, ULDUAR_YOGG_SARON_NOVA_SOON_HEALTH_PCT, BLAST_RADIUS),
                            [](Creature*) { return true; }, [](Creature* guardian) { return guardian->GetHealth(); });
    return next ? next->GetGUID() : ObjectGuid::Empty;
}

void AppendYoggSaronTargetExclusions(PlayerbotAI* botAI, GuidSet& exclusions)
{
    if (!BossStateGateLive(botAI, ULD_BOSS_YOGGSARON))
        return;

    auto const order = [](Creature* guardian) { return std::pair(guardian->GetHealth(), guardian->GetGUID()); };
    Guardians const low = LowGuardians(botAI->GetBot(), ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT,
                                       ULDUAR_YOGG_SARON_P1_ROOM_RADIUS);
    for (Creature* guardian : low)
        if (std::ranges::any_of(low,
                                [&](Creature* other)
                                {
                                    return other->GetExactDist2d(guardian) <= ULDUAR_YOGG_SARON_P1_NOVA_CHAIN_RADIUS &&
                                           order(other) < order(guardian);
                                }))
            exclusions.insert(guardian->GetGUID());
}

char const* ReadyExternal(Player* bot, Player* victim)
{
    for (char const* external : {"pain suppression", "guardian spirit", "hand of sacrifice"})
        if (AiOf(bot)->CanCastSpell(external, victim) &&
            bot->IsWithinDistInMap(victim, sPlayerbotAIConfig.SpellDistance) &&
            (std::string_view(external) != "hand of sacrifice" || SacrificeAffordable(bot, victim)))
            return external;

    return nullptr;
}

bool YoggSaronNovaHold(Player* bot)
{
    return YoggSaronInPhase1(bot) || !GuardiansAround(bot, ULDUAR_YOGG_SARON_P1_ROOM_RADIUS).empty();
}

bool YoggSaronShadowAuraHeld(Player* bot) { return ElectedShadowPaladin(bot) == bot; }

bool YoggSaronShadowAuraOtherHeld(Player* bot)
{
    Player* const elected = ElectedShadowPaladin(bot);
    return elected && elected != bot;
}

bool YoggSaronBattleRezHeld(Player* bot)
{
    return YoggSaronInPhase1Room(bot) && !YoggSaronHandoverState(bot).clearing && YoggSaronInPhase1(bot);
}

bool ShadowAuraDue(Player* bot)
{
    return YoggSaronShadowAuraHeld(bot) && !AiOf(bot)->HasAura(SHADOW_AURA, bot, false, true) &&
           AiOf(bot)->CanCastSpell(SHADOW_AURA, bot);
}

bool NovaRaidCoverDue(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN && YoggSaronInPhase1Room(bot) && RaidCover(bot) &&
           DyingCount(bot) >= ULDUAR_YOGG_SARON_NOVA_RAID_COUNT;
}

bool CastNovaRaidCover(Player* bot)
{
    char const* cover = RaidCover(bot);
    if (!cover || !ClaimYoggSaronNovaWindow(bot))
        return false;

    return std::string_view(cover) == "aura mastery" ? AiOf(bot)->CastSpell(cover, bot)
                                                     : AiOf(bot)->DoSpecificAction(cover);
}

bool NovaButtonDue(Player* bot) { return YoggSaronInPhase1Room(bot) && NovaButton(bot).target; }

bool PressNovaButton(Player* bot)
{
    Button const button = NovaButton(bot);
    return button.target && AiOf(bot)->CastSpell(button.spellId, button.target);
}

bool NovaExternalDue(Player* bot)
{
    if ((!PlayerbotAI::IsHeal(bot) && bot->getClass() != CLASS_PALADIN) || !YoggSaronInPhase1Room(bot))
        return false;

    Player* victim = DyingInTheBlast(bot);
    return victim && ReadyExternal(bot, victim);
}

bool CastNovaExternal(Player* bot)
{
    Player* victim = DyingInTheBlast(bot);
    char const* external = victim ? ReadyExternal(bot, victim) : nullptr;
    if (!external || !ClaimYoggSaronNovaExternal(bot))
        return false;

    return AiOf(bot)->CastSpell(external, victim);
}
}
