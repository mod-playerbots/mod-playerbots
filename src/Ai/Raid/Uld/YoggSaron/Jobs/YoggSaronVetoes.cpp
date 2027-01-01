/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronVetoes.h"
#include "EncounterHelpers.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "ReachTargetActions.h"
#include "ShamanActions.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "UldHardMode.h"
#include "YoggSaronArmy.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronBrain.h"
#include "YoggSaronDrag.h"
#include "YoggSaronNova.h"
#include "YoggSaronPhase3.h"
#include "YoggSaronSara.h"
#include "YoggSaronTankSaves.h"
#include "YoggSaronTanks.h"
#include "YoggSaronTentacles.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>
#include <unordered_set>

namespace UldYoggSaron
{
namespace
{
using Move = YoggSaronMove;
using AreaReach = YoggSaronAreaReach;

Move MoveOf(Action* action, std::string const& name)
{
    static std::unordered_map<std::string, Move> const named = {
        {"reach melee", Move::ReachMelee},
        {"reach spell", Move::ReachSpell},
        {"reach party member to heal", Move::ReachHeal},
        {"yogg-saron guardian positioning action", Move::WalkToStack},
        {"yogg-saron phase 1 station action", Move::WalkToStation},
        {"yogg-saron body detour action", Move::BodyDetour},
        {"combat formation move", Move::Formation}};
    if (dynamic_cast<FleeAction*>(action))
        return Move::Flee;

    if (dynamic_cast<SetBehindTargetAction*>(action))
        return Move::SetBehind;

    if (auto const known = named.find(name); known != named.end())
        return known->second;

    return dynamic_cast<ReachTargetAction*>(action) ? Move::Reach : Move::Other;
}

YoggSaronActionKind KindOf(Action* action)
{
    static std::unordered_set<std::string> const areaDamage = {
        "blizzard", "flamestrike", "blast wave", "dragon's breath", "cone of cold", "hurricane", "typhoon",
        "volley", "mind sear", "rain of fire", "seed of corruption", "seed of corruption on attacker",
        "fan of knives", "swipe (cat)", "death and decay", "blood boil", "cleave", "fire nova", "magma totem"};
    static std::unordered_set<std::string> const hitsNeighbour = {"maul", "hammer of the righteous", "heart strike",
                                                                  "avenger's shield"};
    std::string const name = action->getName();
    return {MoveOf(action, name), areaDamage.contains(name), hitsNeighbour.contains(name), YoggSaronRaidSaveNode(name),
            dynamic_cast<CastCallOfTheElementsAction*>(action) != nullptr, std::nullopt};
}

YoggSaronActionKind& Known(Action* action, YoggSaronKinds& known)
{
    return known.kinds.Get(action, [action] { return KindOf(action); });
}

uint32 SpellIdOfAction(Player* bot, Action* action, YoggSaronKinds& known)
{
    RaidSplashCache::Facts& facts = known.splash.Of(action);
    return facts.cast ? facts.spellId.Get(AiOf(bot), facts.cast) : 0;
}

SpellInfo const* SpellOf(Player* bot, Action* action, YoggSaronKinds& known)
{
    uint32 const spellId = SpellIdOfAction(bot, action, known);
    return spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
}

SpellInfo const* HarmfulTrigger(SpellEffectInfo const& effect)
{
    if (!effect.IsAura(SPELL_AURA_PERIODIC_TRIGGER_SPELL) &&
        !effect.IsAura(SPELL_AURA_PERIODIC_TRIGGER_SPELL_WITH_VALUE))
        return nullptr;

    SpellInfo const* triggered = sSpellMgr->GetSpellInfo(effect.TriggerSpell);
    return triggered && !triggered->IsPositive() ? triggered : nullptr;
}

bool HitsNeighbours(Player* bot, Action* action, SpellInfo const* spell, YoggSaronKinds& known)
{
    RaidSplashCache::Facts const& facts = known.splash.Of(action);
    if (facts.heal || (!Known(action, known).hitsNeighbour && !IsRaidAreaDamage(AiOf(bot), action, known.splash)))
        return false;

    return !spell || !spell->IsPositive() || facts.multiTarget || facts.summon ||
           std::ranges::any_of(spell->GetEffects(),
                               [](SpellEffectInfo const& effect) { return HarmfulTrigger(effect) != nullptr; });
}

bool AddAreaOf(SpellInfo const* spell, AreaReach& reach)
{
    bool area = false;
    for (SpellEffectInfo const& effect : spell->GetEffects())
    {
        if (!effect.HasRadius())
            continue;

        uint32 const target = effect.TargetA.GetTarget();
        area = true;
        reach.radius = std::max(reach.radius, effect.CalcRadius());
        reach.lasting = reach.lasting || effect.IsEffect(SPELL_EFFECT_PERSISTENT_AREA_AURA);
        reach.onCaster = reach.onCaster || target == TARGET_SRC_CASTER || target == TARGET_DEST_CASTER ||
                         target == TARGET_UNIT_CONE_ENEMY_24 || target == TARGET_UNIT_CONE_ENEMY_104;
    }

    return area;
}

AreaReach AreaReachOf(SpellInfo const* spell)
{
    AreaReach reach;
    if (spell)
    {
        AddAreaOf(spell, reach);
        for (SpellEffectInfo const& effect : spell->GetEffects())
            if (SpellInfo const* triggered = HarmfulTrigger(effect); triggered && AddAreaOf(triggered, reach))
                reach.lasting = reach.periodic = true;
    }

    if (reach.radius <= 0.0f)
        reach.radius = ULDUAR_YOGG_SARON_PHASE_3_AREA_RADIUS;

    return reach;
}

YoggSaronSplash const& SplashOf(Player* bot, Action* action, YoggSaronKinds& known)
{
    uint32 const spellId = SpellIdOfAction(bot, action, known);
    YoggSaronActionKind& kind = Known(action, known);
    if (!kind.splash || kind.splash->spellId != spellId)
    {
        SpellInfo const* spell = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        bool const hits = HitsNeighbours(bot, action, spell, known);
        AreaReach const reach = AreaReachOf(spell);
        bool const ticks = reach.periodic && !known.splash.Of(action).heal;
        kind.splash = YoggSaronSplash{spellId, hits, kind.areaDamage || hits || ticks, reach};
    }

    return *kind.splash;
}

bool GuardianInReach(Player* bot, AreaReach const& reach, Unit* target)
{
    Unit* centre = reach.onCaster ? bot : target;
    if (!centre)
        return false;

    if (reach.lasting && FromMiddle(centre) + reach.radius + ULDUAR_YOGG_SARON_GUARDIAN_COMBAT_REACH >=
                             ULDUAR_YOGG_SARON_GUARDIAN_SPAWN_MIN_RANGE)
        return true;

    for (Creature* guardian : LivingAround(bot, centre, {NPC_IMMORTAL_GUARDIAN, NPC_MARKED_IMMORTAL_GUARDIAN},
                                           reach.radius + ULDUAR_YOGG_SARON_GUARDIAN_COMBAT_REACH))
        if (centre->GetExactDist2d(guardian) <= reach.radius + guardian->GetCombatReach() &&
            !YoggSaronGuardianThreatAllows(bot, guardian, false))
            return true;

    return false;
}

bool TooFewInArea(Player* bot, Unit* target, bool sear)
{
    bool const thorim = YoggThorimKeeperActive(AiOf(bot));
    float const floorPct =
        thorim ? ULDUAR_YOGG_SARON_GUARDIAN_WEAKENED_PCT : ULDUAR_YOGG_SARON_PHASE_3_GUARDIAN_FLOOR_PCT;
    uint32 worth = 0;
    for (Creature* unit :
         LivingAround(bot, target,
                      {NPC_YOGG_SARON, NPC_IMMORTAL_GUARDIAN, NPC_MARKED_IMMORTAL_GUARDIAN, NPC_CRUSHER_TENTACLE,
                       NPC_CORRUPTOR_TENTACLE, NPC_CONSTRICTOR_TENTACLE},
                      ULDUAR_YOGG_SARON_PHASE_3_AREA_RADIUS + ULDUAR_YOGG_SARON_COMBAT_REACH))
    {
        if ((sear && unit == target) ||
            unit->GetDistance(target->GetPosition()) > ULDUAR_YOGG_SARON_PHASE_3_AREA_RADIUS)
            continue;

        if (IsImmortalGuardian(unit))
        {
            if (!YoggSaronGuardianThreatAllows(bot, unit, false))
                return true;

            if ((unit->GetEntry() == NPC_MARKED_IMMORTAL_GUARDIAN && !thorim) || unit->GetHealthPct() <= floorPct)
                continue;
        }

        ++worth;
    }

    return worth < ULDUAR_YOGG_SARON_PHASE_3_AREA_MIN_WORTH;
}

bool FleeHeld(Player* bot)
{
    if (YoggSaronOnBrainLevel(bot))
        return bot->getClass() != CLASS_HUNTER;

    return (PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot)) &&
           (YoggSaronInPhase1(bot) || YoggSaronBesideDealer(bot));
}

bool SetBehindHeld(Player* bot)
{
    constexpr float spotAngle = 3.0f * static_cast<float>(M_PI) / 5.0f;
    Unit* target = OnPlatformLevel(bot) ? CurrentTargetOf(bot) : nullptr;
    if (!target)
        return false;

    float const distance = EncounterHelpers::GetSetBehindRadius(bot, target);
    Position const& middle = ULDUAR_YOGG_SARON_MIDDLE;
    bool intoRing = false;
    bool pastLeash = false;
    float nearestWalk = std::numeric_limits<float>::max();
    for (float const side : {spotAngle, -spotAngle})
    {
        float const angle = Position::NormalizeOrientation(target->GetOrientation() + side);
        float const x = target->GetPositionX() + std::cos(angle) * distance;
        float const y = target->GetPositionY() + std::sin(angle) * distance;
        intoRing = intoRing || middle.GetExactDist2d(x, y) < ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS ||
                   !YoggSaronRouteClearOfBody(bot, x, y);
        float const walk = bot->GetExactDist2d(x, y);
        if (walk < nearestWalk)
        {
            nearestWalk = walk;
            pastLeash = middle.GetExactDist2d(x, y) - bot->GetCombatReach() > ULDUAR_YOGG_SARON_P1_PILE_LEASH;
        }
    }

    bool const leashed = pastLeash && !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot);
    return (intoRing && YoggSaronPastPhase1(bot)) || (leashed && YoggSaronInPhase1(bot));
}

bool ReachMeetsDeathRay(Player* bot, Action* action, Move move)
{
    if (move == Move::Reach)
        return false;

    Unit* target = action->GetTarget();
    if (!target || target == bot || !target->IsInWorld() || target->GetMap() != bot->GetMap())
        return false;

    float const range = move == Move::ReachMelee ? sPlayerbotAIConfig.MeleeDistance
                                                 : AiOf(bot)->GetRange(move == Move::ReachSpell ? "spell" : "heal");
    float const gap = bot->GetExactDist2d(target);
    float const stop = range + bot->GetCombatReach() + target->GetCombatReach();
    if (gap <= stop)
        return false;

    float const along = (gap - stop) / gap;
    return YoggSaronWalkMeetsDeathRay(
        bot, bot->GetPositionX() + (target->GetPositionX() - bot->GetPositionX()) * along,
        bot->GetPositionY() + (target->GetPositionY() - bot->GetPositionY()) * along);
}

bool ReachesOffStack(Player* bot, Move move)
{
    if (move == Move::Reach || !YoggSaronInPhase1(bot))
        return false;

    if (move == Move::ReachSpell && (PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot)))
        return YoggSaronInPhase1Approach(bot);

    Unit* target = CurrentTargetOf(bot);
    return target && !YoggSaronGuardianOnTheStack(target) && YoggSaronBotTankAlive(bot);
}

bool ReachesSwingingCrusher(Player* bot)
{
    Unit* target = PlayerbotAI::IsMelee(bot) ? CurrentTargetOf(bot) : nullptr;
    return target && target->IsAlive() && target->GetEntry() == NPC_CRUSHER_TENTACLE &&
           !YoggSaronCrusherStunHolds(bot, target);
}

bool GuardianThreatHeld(Player* bot, Unit* target, Action* action, YoggSaronKinds& known)
{
    if (!IsImmortalGuardian(target) || PlayerbotAI::IsTank(bot))
        return false;

    SpellInfo const* spell = SpellOf(bot, action, known);
    return !(spell && spell->HasEffect(SPELL_EFFECT_INTERRUPT_CAST)) &&
           !YoggSaronGuardianThreatAllows(bot, target, target->GetGUID() == bot->GetTarget());
}

bool WalkCrossesCloud(Player* bot, Move move)
{
    if (move == Move::WalkToStation)
    {
        Position const& spot = ULDUAR_YOGG_SARON_P1_RANGED_SPOT;
        return YoggSaronWalkCrossesCloud(bot, spot, &spot, ULDUAR_YOGG_SARON_P1_STATION_CLOUD_RADIUS);
    }

    if (EdgeFromMiddle(bot) <= ULDUAR_YOGG_SARON_P1_LEASH)
        return false;

    if (move != Move::ReachMelee)
        return YoggSaronWalkCrossesCloud(bot, ULDUAR_YOGG_SARON_MIDDLE);

    Unit* target = CurrentTargetOf(bot);
    return target && YoggSaronWalkCrossesCloud(bot, target->GetPosition());
}

bool NovaAtStation(Player* bot)
{
    return std::ranges::any_of(GetYoggSaronNovaThreats(bot, ULDUAR_YOGG_SARON_FERVOR_HOLD_RADIUS),
                               [bot](Creature* guardian)
                               {
                                   return guardian->GetVictim() != bot &&
                                          guardian->GetExactDist2d(ULDUAR_YOGG_SARON_P1_RANGED_SPOT) <
                                              ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS;
                               });
}

bool CanPayTotemBar(Player* bot)
{
    int32 cost = 0;
    for (uint8 slot = TOTEM_BAR_SLOT_FIRE; slot <= TOTEM_BAR_SLOT_AIR; ++slot)
    {
        ActionButton const* button = bot->GetActionButton(slot);
        if (!button || button->GetType() != ACTION_BUTTON_SPELL || !bot->HasSpell(button->GetAction()))
            continue;

        if (SpellInfo const* info = sSpellMgr->GetSpellInfo(button->GetAction()))
            cost += info->CalcPowerCost(bot, info->GetSchoolMask());
    }

    return static_cast<int32>(bot->GetPower(POWER_MANA)) >= cost;
}
}

bool MovementHeld(Player* bot, Action* action, YoggSaronKinds& known)
{
    Move const move = Known(action, known).move;
    if (move == Move::Flee)
        return FleeHeld(bot);

    if ((move == Move::SetBehind || move == Move::ReachMelee) && YoggSaronNovaFrail(bot))
        return true;

    if (move == Move::SetBehind)
        return SetBehindHeld(bot);

    if (move < Move::Reach || move > Move::ReachHeal || !OnPlatformLevel(bot))
        return false;

    if (ReachMeetsDeathRay(bot, action, move))
        return true;

    return move != Move::ReachHeal &&
           (ReachesOffStack(bot, move) || ReachesSwingingCrusher(bot) || YoggSaronHandoverState(bot).clearing ||
            (EdgeFromMiddle(bot) < ULDUAR_YOGG_SARON_BODY_KNOCKBACK_RADIUS && YoggSaronPastPhase1(bot)));
}

bool Phase1AoeHeld(Player* bot, Action* action, YoggSaronKinds& known)
{
    if (YoggSaronOnBrainLevel(bot) || !SplashOf(bot, action, known).hitsNeighbours || PlayerbotAI::IsTank(bot))
        return false;

    return YoggSaronInPhase1(bot) ? YoggSaronPhase1AoeHold(bot) : YoggSaronLeftoverAoeHold(bot);
}

bool Phase1WalkHeld(Player* bot, Action* action, YoggSaronKinds& known)
{
    Move const move = Known(action, known).move;
    if (move == Move::Other || move == Move::Flee || move == Move::Reach || move == Move::ReachHeal ||
        !YoggSaronInPhase1Approach(bot) || !OnPlatformLevel(bot))
        return false;

    if (!YoggSaronInPhase1(bot))
        return !GetYoggSaronNovaThreats(bot, ULDUAR_YOGG_SARON_FERVOR_HOLD_RADIUS).empty();

    if ((move == Move::WalkToStation || (move == Move::WalkToStack && YoggSaronHandoverBackLine(bot))) &&
        NovaAtStation(bot))
        return true;

    if (!YoggSaronFervorNovaNear(bot) &&
        ((move != Move::WalkToStack && move != Move::WalkToStation && move != Move::ReachMelee) ||
         !YoggSaronCloudsCanWake(bot) || !WalkCrossesCloud(bot, move)))
        return false;

    return move != Move::WalkToStack || !YoggSaronHandoverState(bot).clearing;
}

bool IllusionAoeHeld(Player* bot, Action* action, YoggSaronKinds& known)
{
    if (!IsIllusionRoom(YoggSaronRoomOf(bot)))
        return false;

    RaidSplashCache::Facts const& facts = known.splash.Of(action);
    return !facts.heal && (facts.aoeThreat || facts.multiTarget);
}

bool ExitCastHeld(Player* bot, Action* action, YoggSaronKinds& known)
{
    CastSpellAction* cast = known.splash.Of(action).cast;
    return cast && YoggSaronExitHoldsCast(bot, cast->getSpell());
}

bool HeldTargetCast(Player* bot, Action* action, YoggSaronKinds& known)
{
    if (!known.splash.Of(action).cast || bot->GetMapId() != ULDUAR_MAP_ID)
        return false;

    bool const brainDots = YoggSaronOnBrainLevel(bot) && YoggSaronBrainDotHeld(bot);
    bool const hunterHold = !brainDots && YoggSaronBeaconHunterHold(bot);
    if (!brainDots && !hunterHold && !OnPlatformLevel(bot))
        return false;

    Unit* target = action->GetTarget();
    if (!target)
        return false;

    if (hunterHold && target->GetEntry() == NPC_MARKED_IMMORTAL_GUARDIAN)
        return true;

    if (!brainDots)
        return GuardianThreatHeld(bot, target, action, known);

    if (target->GetEntry() != NPC_BRAIN)
        return false;

    if (YoggSaronBrainHeld(bot))
        return true;

    SpellInfo const* spell = SpellOf(bot, action, known);
    return spell && (spell->IsChanneled() || spell->HasAura(SPELL_AURA_PERIODIC_DAMAGE) ||
                     spell->HasAura(SPELL_AURA_PERIODIC_LEECH));
}

bool Phase3AreaHeld(Player* bot, Action* action, YoggSaronKinds& known)
{
    if (bot->GetMapId() != ULDUAR_MAP_ID || !OnPlatformLevel(bot))
        return false;

    YoggSaronSplash const& splash = SplashOf(bot, action, known);
    if (!splash.strikesArea || PlayerbotAI::IsTank(bot) || !YoggSaronInPhase3(bot))
        return false;

    Unit* target = action->GetTarget();
    if (!target || target == bot)
        target = CurrentTargetOf(bot);

    return GuardianInReach(bot, splash.reach, target) ||
           (Known(action, known).areaDamage && target &&
            TooFewInArea(bot, target, action->getName() == "mind sear"));
}

bool CrusherAreaHeld(Player* bot, Action* action, YoggSaronKinds& known)
{
    return bot->GetMapId() == ULDUAR_MAP_ID && OnPlatformLevel(bot) && SplashOf(bot, action, known).hitsNeighbours &&
           YoggSaronPastPhase1(bot) &&
           YoggSaronInSwingingCrusherReach(bot, ULDUAR_YOGG_SARON_CRUSHER_AREA_HOLD_SLACK);
}

bool SaveManaHeld(Player* bot, Action* action, YoggSaronKinds& known)
{
    return YoggSaronSaveManaShort(bot) && known.splash.Of(action).cast &&
           YoggSaronOverdrawsSave(bot, SpellIdOfAction(bot, action, known));
}

bool RaidSaveHeld(Player* bot, Action* action, YoggSaronKinds& known)
{
    if (!Known(action, known).raidSave || !YoggSaronSavesOwned(bot))
        return false;

    Unit* target = action->GetTarget();
    Player* member = target ? target->ToPlayer() : nullptr;
    return !member || !YoggSaronDraggerSaveOpen(member);
}

bool TotemBarHeld(Player* bot, Action* action, YoggSaronKinds& known)
{
    return Known(action, known).totemBar && !CanPayTotemBar(bot);
}

bool ArmyRunesHeld(Player* bot, Action* action, YoggSaronKinds& known)
{
    return YoggSaronArmyElected(bot) && known.splash.Of(action).cast &&
           YoggSaronSpendsRunes(SpellIdOfAction(bot, action, known));
}
}
