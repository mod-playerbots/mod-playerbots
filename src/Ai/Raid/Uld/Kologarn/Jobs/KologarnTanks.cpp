/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "KologarnTanks.h"
#include "EncounterHelpers.h"
#include "ObjectAccessor.h"
#include "PlayerbotAIConfig.h"
#include "SpellAuras.h"
#include <algorithm>
#include <utility>

namespace UldKologarn
{
namespace
{
uint8 CrunchArmorStacks(Unit const* unit)
{
    Aura* aura = unit->GetAura(SPELL_CRUNCH_ARMOR);
    if (!aura)
        aura = unit->GetAura(SPELL_CRUNCH_ARMOR_ALT);

    return aura ? aura->GetStackAmount() : 0;
}

bool InTankPair(Player* player)
{
    if (PlayerbotAI::IsMainTank(player) || PlayerbotAI::IsAssistTankOfIndex(player, 0, true))
        return true;

    if (!PlayerbotAI::IsAssistTankOfIndex(player, 1, true))
        return false;

    Player* mainTank = ObjectAccessor::GetPlayer(*player, PlayerbotAI::GetMainTankGuid(player->GetGroup()));
    return !mainTank || !mainTank->IsAlive();
}

bool IsOffTank(Player* bot)
{
    return Engaged(bot) && bot->IsAlive() && HeldBy(ViewOf(bot).kologarn) != bot && InTankPair(bot);
}

Stand RubbleHoldSpot(Player* bot, Unit* rubble)
{
    float const raidY = ViewOf(bot).kologarn->GetPositionY();
    float const side = rubble->GetPositionY() >= raidY ? 1.0f : -1.0f;
    return {{std::clamp(bot->GetPositionX(), ULDUAR_KOLOGARN_WALKWAY_X_MIN, ULDUAR_KOLOGARN_WALKWAY_X_MAX),
             std::clamp(raidY + side * ULDUAR_KOLOGARN_RUBBLE_HOLD_OFFSET, ULDUAR_KOLOGARN_WALKWAY_Y_MIN,
                        ULDUAR_KOLOGARN_WALKWAY_Y_MAX)},
            sPlayerbotAIConfig.FollowDistance,
            false,
            ULDUAR_KOLOGARN_WALKWAY_Z};
}

bool Taunt(Player* bot) { return AiOf(bot)->DoSpecificAction("taunt spell", Event(), true); }
}

bool KologarnCloseInAction::Execute(Event /*event*/)
{
    if (!_due(bot))
        return false;

    Unit* kologarn = ViewOf(bot).kologarn;
    return CurrentTargetOf(bot) != kologarn ? Attack(kologarn)
                                            : MoveTo(kologarn, 0.0f, MovementPriority::MOVEMENT_COMBAT);
}

bool BodyTankDue(Player* bot)
{
    Unit* kologarn = ViewOf(bot).kologarn;
    return Engaged(bot) && HeldBy(kologarn) == bot &&
           (CurrentTargetOf(bot) != kologarn || !bot->IsWithinMeleeRange(kologarn));
}

bool BodyUncovered(Player* bot)
{
    if (!Engaged(bot) || !bot->IsAlive())
        return false;

    Unit* kologarn = ViewOf(bot).kologarn;
    Unit* victim = kologarn->GetVictim();
    if ((victim && victim->IsAlive() && victim->IsWithinMeleeRange(kologarn)) || bot->IsWithinMeleeRange(kologarn))
        return false;

    return Lowest(
               Raiders(bot), [](Player* member)
               { return member->IsAlive() && (PlayerbotAI::IsTank(member) || PlayerbotAI::IsMelee(member)); },
               [kologarn](Player* member)
               { return std::make_pair(!PlayerbotAI::IsTank(member), member->GetExactDist2d(kologarn)); }) == bot;
}

Unit* OffTankPick(Player* bot)
{
    KologarnView const& view = ViewOf(bot);
    if (!IsOffTank(bot) || !view.rubble.empty())
        return nullptr;

    bool const inTauntRange = bot->GetExactDist2d(view.kologarn) <= ULDUAR_KOLOGARN_TAUNT_RANGE;
    Unit* target = view.rightArm && inTauntRange ? view.rightArm : view.kologarn;
    return CurrentTargetOf(bot) != target ? target : nullptr;
}

Unit* RubbleToHold(Player* bot)
{
    if (!IsOffTank(bot))
        return nullptr;

    return Lowest(
        ViewOf(bot).rubble,
        [bot](Unit* rubble) { return bot->GetExactDist2d(rubble) <= ULDUAR_KOLOGARN_ROOM_SEARCH_RADIUS; },
        [bot](Unit* rubble) { return std::make_pair(rubble->GetVictim() == bot, bot->GetExactDist2d(rubble)); });
}

bool HoldRubble(RaidTankAction& act, Player* bot)
{
    Unit* rubble = RubbleToHold(bot);
    if (!rubble)
        return false;

    if (CurrentTargetOf(bot) != rubble)
        return act.Attack(rubble);

    return (rubble->GetVictim() != bot && Taunt(bot)) || act.Go(RubbleHoldSpot(bot, rubble));
}

bool WaitsForLooseRubble(Player* bot)
{
    Unit* rubble = RubbleToHold(bot);
    return rubble && rubble->GetVictim() != bot && CurrentTargetOf(bot) == rubble;
}

bool SmashSwapDue(Player* bot)
{
    Player* holder = Engaged(bot) ? HeldBy(ViewOf(bot).kologarn) : nullptr;
    if (!holder || holder == bot || !InTankPair(bot) || !InTankPair(holder))
        return false;

    uint8 const stacks = CrunchArmorStacks(holder);
    return stacks >= ULDUAR_KOLOGARN_CRUNCH_ARMOR_SWAP_STACKS && CrunchArmorStacks(bot) < stacks &&
           EncounterHelpers::ClassTauntReady(AiOf(bot));
}

bool SwapOntoBody(RaidTankAction& act, Player* bot)
{
    if (!SmashSwapDue(bot))
        return false;

    Unit* kologarn = ViewOf(bot).kologarn;
    return CurrentTargetOf(bot) != kologarn ? act.Attack(kologarn) : Taunt(bot);
}
}
