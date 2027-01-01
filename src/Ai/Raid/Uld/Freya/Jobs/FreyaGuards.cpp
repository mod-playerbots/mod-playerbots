/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaGuards.h"
#include "DBCStores.h"
#include "FreyaArmy.h"
#include "FreyaDefensives.h"
#include "FreyaHazards.h"
#include "FreyaKite.h"
#include "FreyaLashers.h"
#include "FreyaTargets.h"
#include "FreyaTremor.h"
#include "HunterActions.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellMgr.h"
#include <cmath>
#include <limits>
#include <set>

namespace UldFreya
{
namespace
{
constexpr float BEHIND_ANGLE = float(M_PI) * 3.0f / 5.0f;

SpellInfo const* SpellOf(Player* bot, RaidSplashCache::Facts& facts)
{
    return sSpellMgr->GetSpellInfo(facts.spellId.Get(AiOf(bot), facts.cast));
}

Position ApproachEnd(Player* bot, Unit* target, float angle)
{
    float const reach = sPlayerbotAIConfig.MeleeDistance + bot->GetCombatReach() + target->GetCombatReach();
    return Position(target->GetPositionX() + reach * std::cos(angle), target->GetPositionY() + reach * std::sin(angle),
                    target->GetPositionZ());
}

bool ReachEndsIn(Player* bot, Hazards const& hazards)
{
    Unit* target = CurrentTargetOf(bot);
    return target && !Clear(ApproachEnd(bot, target, target->GetAngle(bot)), hazards);
}

bool BehindEndsIn(Player* bot, Hazards const& hazards)
{
    Unit* target = CurrentTargetOf(bot);
    return target && !(Clear(ApproachEnd(bot, target, target->GetOrientation() + BEHIND_ANGLE), hazards) &&
                       Clear(ApproachEnd(bot, target, target->GetOrientation() - BEHIND_ANGLE), hazards));
}

Hazards Blasts(Player* bot)
{
    return ViewOf(bot).tank
               ? Hazards()
               : LowLashers(bot, std::numeric_limits<float>::max(), ULDUAR_FREYA_DETONATE_RADIUS + 1.0f, true);
}
}

bool FreyaUp(Player* bot) { return ViewOf(bot).freya; }

bool OwnsTargets(Player* bot) { return AiOf(bot)->GetState() == BOT_STATE_COMBAT && FreyaUp(bot); }

bool TargetsLasher(Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    return target && target->GetEntry() == NPC_DETONATING_LASHER;
}

bool TargetsGift(Player* bot) { return TargetedGift(bot); }

bool TargetOnOtherTank(Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    Player* holder = target ? HeldBy(target) : nullptr;
    return holder && holder != bot && PlayerbotAI::IsTank(holder);
}

bool MeleeNearBomb(Player* bot)
{
    return !ViewOf(bot).tank && BombWithin(bot, bot, ULDUAR_FREYA_HAZARD_SEARCH_RADIUS);
}

bool ReachEndsInBlast(Player* bot) { return ReachEndsIn(bot, Blasts(bot)); }
bool BehindEndsInBlast(Player* bot) { return BehindEndsIn(bot, Blasts(bot)); }
bool ReachEndsInKite(Player* bot) { return ReachEndsIn(bot, KiteRing(bot)); }
bool BehindEndsInKite(Player* bot) { return BehindEndsIn(bot, KiteRing(bot)); }

bool VetoTrioFinisher(Player* bot, Action* action, RaidSplashCache& cache)
{
    FreyaView const& view = ViewOf(bot);
    RaidSplashCache::Facts const& facts = cache.Of(action);
    bool const hits = facts.cast ? !facts.heal : dynamic_cast<MeleeAction*>(action) != nullptr;
    return hits && view.freya && view.dps && !view.tank && TrioSuppressed(WaveOf(bot), CurrentTargetOf(bot));
}

bool VetoAoeOnFinishingPack(Player* bot, Action* action, RaidSplashCache& cache)
{
    RaidSplashCache::Facts const& facts = cache.Of(action);
    return facts.aoeThreat && !facts.heal && FreyaUp(bot) && FinishingPackNear(bot);
}

bool VetoExplosiveTrap(Player* bot, Action* action, RaidSplashCache& /*cache*/)
{
    return FreyaUp(bot) && !Lashers(bot).empty() && dynamic_cast<CastExplosiveTrapAction*>(action);
}

bool VetoArmyRunes(Player* bot, Action* action, RaidSplashCache& cache)
{
    RaidSplashCache::Facts& facts = cache.Of(action);
    if (!facts.cast || !ReservesArmyRunes(bot))
        return false;

    SpellInfo const* info = SpellOf(bot, facts);
    SpellRuneCostEntry const* cost = info ? sSpellRuneCostStore.LookupEntry(info->RuneCostID) : nullptr;
    return cost && !cost->NoRuneCost();
}

bool VetoHeldExternal(Player* bot, Action* action, RaidSplashCache& /*cache*/)
{
    static std::set<std::string> const externals = {"pain suppression", "pain suppression on party",
                                                    "guardian spirit on party"};
    if (!ViewOf(bot).heal || !externals.contains(action->getName()) || !HoldsExternals(bot))
        return false;

    Unit* target = action->GetTarget();
    Player* player = target ? target->ToPlayer() : nullptr;
    return !player || !PlayerbotAI::IsMainTank(player);
}

bool VetoCastIntoTremor(Player* bot, Action* action, RaidSplashCache& cache)
{
    Spell* tremor = TremorOf(bot);
    int32 const remainingMs = tremor ? tremor->GetCastTimeRemaining() : 0;
    RaidSplashCache::Facts& facts = cache.Of(action);
    if (remainingMs <= 0 || !facts.cast || dynamic_cast<CastMeleeSpellAction*>(action))
        return false;

    SpellInfo const* info = SpellOf(bot, facts);
    return info && int32(info->CalcCastTime()) + (info->IsChanneled() ? info->GetDuration() : 0) >= remainingMs;
}
}
