/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GruulActions.h"
#include "EncounterHelpers.h"
#include "GruulHelpers.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

using namespace GruulHelpers;
using namespace EncounterHelpers;

// Shared

bool GruulsLairResetEncounterStatesAction::Execute(Event /*event*/)
{
    bool reset = false;

    Action* action = context->GetAction("gruul the dragonkiller spread ranged");
    if (action &&
        static_cast<GruulTheDragonkillerSpreadRangedAction*>(action)->ResetInitialPosition())
    {
        reset = true;
    }

    if (IsMechanicTrackerBot(bot, MAP_GRUULS_LAIR))
    {
        reset |= ClearStrategyTargetIcon(bot, RtiTargetValue::skullIndex, {
            Id(GruulNpcs::NPC_BLINDEYE_THE_SEER),
            Id(GruulNpcs::NPC_OLM_THE_SUMMONER),
            Id(GruulNpcs::NPC_KIGGLER_THE_CRAZED),
            Id(GruulNpcs::NPC_HIGH_KING_MAULGAR),
        });
        reset |= ClearStrategyTargetIcon(
            bot, RtiTargetValue::crossIndex, { Id(GruulNpcs::NPC_KROSH_FIREHAND) });
        GruulResetInstance(bot->GetInstanceId());
    }

    return reset;
}

bool GruulsLairAssignClassRolesAction::Execute(Event /*event*/)
{
    return UpdateGruulClassRoles(botAI);
}

// High King Maulgar <Lord of the Ogres>

bool HighKingMaulgarMeleeTanksPositionBossesAction::Execute(Event /*event*/)
{
    Unit* target = nullptr;
    Position position;
    if (IsMaulgarTank(bot))
    {
        target = GetGruulsLairBoss(bot, GruulBosses::DATA_HIGH_KING_MAULGAR);
        position = MAULGAR_TANK_POSITION;
    }
    else if (IsOlmTank(bot))
    {
        target = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_OLM_THE_SUMMONER);
        position = OLM_TANK_POSITION;
    }
    else if (IsBlindeyeTank(bot))
    {
        target = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_BLINDEYE_THE_SEER);
        position = BLINDEYE_TANK_POSITION;
    }

    if (!target)
        return false;

    if (AI_VALUE(Unit*, "current target") != target)
        return Attack(target);

    if (target->GetVictim() != bot || !bot->IsWithinMeleeRange(target))
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(bot, position, GRUUL_ARRIVAL_DISTANCE, target, moveX, moveY, backwards))
        return false;

    return MoveTo(
        MAP_GRUULS_LAIR, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool HighKingMaulgarMageTankAttackKroshAction::Execute(Event /*event*/)
{
    Unit* krosh = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KROSH_FIREHAND);
    if (!krosh)
        return false;

    if (AttackAndCast(krosh))
        return true;

    if (krosh->GetVictim() != bot)
        return false;

    return MoveToDesiredDistance(krosh);
}

bool HighKingMaulgarMageTankAttackKroshAction::AttackAndCast(Unit* krosh)
{
    constexpr uint32 spellsteal = Id(GruulSpells::SPELL_SPELLSTEAL);
    if (krosh->HasAura(Id(GruulSpells::SPELL_SPELL_SHIELD)) &&
        IsInSpellReach(bot, krosh, spellsteal) && botAI->CanCastSpell(spellsteal, krosh) &&
        botAI->CastSpell(spellsteal, krosh))
    {
        return true;
    }

    if (AI_VALUE(Unit*, "current target") != krosh)
        return Attack(krosh);

    if (bot->HasAura(Id(GruulSpells::SPELL_SPELL_SHIELD)))
        return false;

    uint32 const fireWard = AI_VALUE2(uint32, "spell id", "fire ward");
    return !WouldSpendSpellstealReserve(bot, fireWard) && botAI->CanCastSpell(fireWard, bot) &&
        botAI->CastSpell(fireWard, bot);
}

// The mage tank uses its tank position only if Krosh can be tanked from there without Blast Wave
// hitting the mage. Otherwise, the mage just stays out of Blast Wave.
bool HighKingMaulgarMageTankAttackKroshAction::MoveToDesiredDistance(Unit* krosh)
{
    Position const& position = KROSH_TANK_POSITION;
    float const distanceKroshToPosition = krosh->GetExactDist2d(position);
    constexpr float minDistance = KROSH_BLAST_WAVE_CLEARANCE;
    constexpr float maxDistance = 30.0f;

    if (distanceKroshToPosition > minDistance && distanceKroshToPosition < maxDistance &&
        bot->GetExactDist2d(position) > GRUUL_ARRIVAL_DISTANCE)
    {
        return MoveTo(
            MAP_GRUULS_LAIR, position.GetPositionX(), position.GetPositionY(),
            position.GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_COMBAT,
            true, false);
    }

    float const currentDistance = bot->GetExactDist2d(krosh);
    if (currentDistance >= KROSH_BLAST_WAVE_CLEARANCE)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveAway(krosh, KROSH_BLAST_WAVE_CLEARANCE - currentDistance);
}

// The moonkin tank has no tank position, but Kiggler usually stays close to where he starts.
bool HighKingMaulgarMoonkinTankAttackKigglerAction::Execute(Event /*event*/)
{
    Unit* kiggler = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KIGGLER_THE_CRAZED);
    if (!kiggler)
        return false;

    if (AI_VALUE(Unit*, "current target") != kiggler)
        return Attack(kiggler);

    if (kiggler->GetVictim() != bot)
        return false;

    float const currentDistance = bot->GetExactDist2d(kiggler);
    if (currentDistance >= KIGGLER_ARCANE_EXPLOSION_CLEARANCE)
        return false;

    return MoveAway(kiggler, KIGGLER_ARCANE_EXPLOSION_CLEARANCE - currentDistance);
}

// Kill order: (1) Blindeye, (2) Olm, (3) Krosh (ranged only), (4) Kiggler, and (5) Maulgar
bool HighKingMaulgarAssignDpsPriorityAction::Execute(Event /*event*/)
{
    Unit* target = nullptr;
    Unit* krosh = nullptr;
    if (Unit* blindeye = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_BLINDEYE_THE_SEER))
    {
        target = blindeye;
    }
    else if (Unit* olm = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_OLM_THE_SUMMONER))
    {
        target = olm;
    }
    else if (PlayerbotAI::IsRanged(bot) &&
        (krosh = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KROSH_FIREHAND)))
    {
        target = krosh;
    }
    else if (Unit* kiggler = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KIGGLER_THE_CRAZED))
    {
        target = kiggler;
    }
    else if (Unit* maulgar = GetGruulsLairBoss(bot, GruulBosses::DATA_HIGH_KING_MAULGAR))
    {
        target = maulgar;
    }

    if (!target)
        return false;

    if (target == krosh)
    {
        if (MarkTargetWithCross(bot, target))
            return true;
    }
    else if (MarkTargetWithSkull(bot, target))
    {
        return true;
    }

    return AI_VALUE(Unit*, "current target") != target && Attack(target);
}

bool HighKingMaulgarRunAwayFromWhirlwindAction::Execute(Event /*event*/)
{
    Unit* maulgar = GetGruulsLairBoss(bot, GruulBosses::DATA_HIGH_KING_MAULGAR);
    if (!maulgar)
        return false;

    float const currentDistance = bot->GetExactDist2d(maulgar);
    if (currentDistance >= MAULGAR_WHIRLWIND_CLEARANCE)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveAway(maulgar, MAULGAR_WHIRLWIND_CLEARANCE - currentDistance);
}

bool HighKingMaulgarBackAwayFromKroshAction::Execute(Event /*event*/)
{
    Unit* krosh = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KROSH_FIREHAND);
    if (!krosh)
        return false;

    float const currentDistance = bot->GetExactDist2d(krosh);
    if (currentDistance >= KROSH_BLAST_WAVE_CLEARANCE)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return FleePosition(krosh->GetPosition(), KROSH_BLAST_WAVE_CLEARANCE);
}

bool HighKingMaulgarBanishFelStalkerAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::vector<Unit*> const felStalkers = GetWildFelStalkers(bot);
    std::vector<Player*> warlocks;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && bot->IsInMap(member) &&
            member->getClass() == CLASS_WARLOCK && GET_PLAYERBOT_AI(member))
        {
            warlocks.push_back(member);
        }
    }

    auto const it = std::find(warlocks.begin(), warlocks.end(), bot);
    if (it == warlocks.end())
        return false;

    size_t const warlockIndex = static_cast<size_t>(std::distance(warlocks.begin(), it));
    if (warlockIndex >= felStalkers.size())
        return false;

    Unit* assignedFelStalker = felStalkers[warlockIndex];
    if (botAI->HasAura("banish", assignedFelStalker))
        return false;

    uint32 const banish = AI_VALUE2(uint32, "spell id", "banish");
    return IsInSpellReach(bot, assignedFelStalker, banish) &&
        botAI->CanCastSpell(banish, assignedFelStalker) &&
        botAI->CastSpell(banish, assignedFelStalker);
}

// Each hunter gets one ogre to misdirect, in this order: Blindeye, Olm, Kiggler, and Krosh.
bool HighKingMaulgarMisdirectOgresToTanksAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::vector<Player*> hunters;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && bot->IsInMap(member) &&
            member->getClass() == CLASS_HUNTER && GET_PLAYERBOT_AI(member))
        {
            hunters.push_back(member);
        }

        if (hunters.size() >= 4)
            break;
    }

    int8 hunterIndex = -1;
    for (size_t i = 0; i < hunters.size(); ++i)
    {
        if (hunters[i] == bot)
        {
            hunterIndex = static_cast<int8>(i);
            break;
        }
    }
    if (hunterIndex == -1)
        return false;

    Unit* ogre = nullptr;
    Player* tank = nullptr;
    if (hunterIndex == 0)
    {
        ogre = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_BLINDEYE_THE_SEER);
        tank = GetGroupAssistTank(bot, 1);
    }
    else if (hunterIndex == 1)
    {
        ogre = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_OLM_THE_SUMMONER);
        tank = GetGroupAssistTank(bot, 0);
    }
    else if (hunterIndex == 2)
    {
        ogre = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KIGGLER_THE_CRAZED);
        tank = GetKigglerMoonkinTank(botAI);
    }
    else if (hunterIndex == 3)
    {
        ogre = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KROSH_FIREHAND);
        tank = GetKroshMageTank(botAI);
    }

    if (!ogre || !tank || !tank->IsAlive())
        return false;

    return MisdirectToTank(botAI, ogre, tank);
}

bool HighKingMaulgarCommandPetTargetAction::Execute(Event /*event*/)
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet)
        return false;

    Unit* target = GetMaulgarPetTarget(bot, pet);
    return target && CommandPetAttack(pet, target);
}

bool HighKingMaulgarAnnounceClassRolesAction::Execute(Event /*event*/)
{
    return UpdateMaulgarClassRoleAnnouncement(botAI);
}

bool HighKingMaulgarAnnounceClassRolesAction::isUseful()
{
    return IsMechanicTrackerBot(bot, MAP_GRUULS_LAIR);
}

// Gruul the Dragonkiller

bool GruulTheDragonkillerTanksPositionBossAction::Execute(Event /*event*/)
{
    Unit* gruul = GetGruulsLairBoss(bot, GruulBosses::DATA_GRUUL_THE_DRAGONKILLER);
    if (!gruul)
        return false;

    if (AI_VALUE(Unit*, "current target") != gruul)
        return Attack(gruul);

    if (gruul->GetVictim() != bot || !bot->IsWithinMeleeRange(gruul))
        return false;

    // Gruul keeps running at a victim that moves before he has stopped.
    if (gruul->isMoving())
        return false;

    Position const& position = GRUUL_TANKING_POSITION;
    float const distToPosition = gruul->GetExactDist2d(position);
    if (distToPosition <= GRUUL_BOSS_ARRIVAL_DISTANCE)
        return false;

    float const dragDistance = CONTACT_DISTANCE + gruul->GetCombatReach() +
        bot->GetCombatReach() + GRUUL_DRAG_MARGIN;
    float const ratio = dragDistance / distToPosition;
    float const bossX = gruul->GetPositionX();
    float const bossY = gruul->GetPositionY();
    Position const destination(
        bossX + (position.GetPositionX() - bossX) * ratio,
        bossY + (position.GetPositionY() - bossY) * ratio, bot->GetPositionZ());

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, destination, GRUUL_DRAG_ARRIVAL_DISTANCE, gruul, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_GRUULS_LAIR, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool GruulTheDragonkillerSpreadRangedAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    Position const& position = GRUUL_TANKING_POSITION;

    if (!_initialPosition)
    {
        std::vector<Player*> members;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsAlive() || !bot->IsInMap(member) ||
                !GET_PLAYERBOT_AI(member) || !PlayerbotAI::IsRanged(member))
            {
                continue;
            }

            members.push_back(member);
        }

        if (members.empty())
            return false;

        auto it = std::find(members.begin(), members.end(), bot);
        size_t const botIndex = (it != members.end()) ? std::distance(members.begin(), it) : 0;

        constexpr float minRadius = 25.0f;
        constexpr float maxRadius = 40.0f;
        float const angle = 2.0f * M_PI * botIndex / members.size();
        float const radius = frand(minRadius, maxRadius);
        float const targetX = position.GetPositionX() + radius * std::cos(angle);
        float const targetY = position.GetPositionY() + radius * std::sin(angle);

        _initialPosition = Position(targetX, targetY, position.GetPositionZ());
    }

    if (!_hasReachedInitialPosition)
    {
        float moveX;
        float moveY;
        bool backwards;
        if (!GetStepToPosition(
                bot, *_initialPosition, GRUUL_ARRIVAL_DISTANCE, nullptr, moveX, moveY, backwards))
        {
            _hasReachedInitialPosition = true;
            return false;
        }

        return MoveTo(
            MAP_GRUULS_LAIR, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_COMBAT, true, backwards);
    }

    Player* nearestPlayer = GetNearestPlayerInRadius(bot, GRUUL_RANGED_SPREAD_DISTANCE);
    return nearestPlayer &&
        FleePosition(nearestPlayer->GetPosition(), GRUUL_RANGED_SPREAD_DISTANCE);
}

// Bots have their own Cave In avoidance because avoid aoe reacts only once a bot is already taking
// damage. Further, avoid aoe forgets about hazards as soon as the bot is out of them.
bool GruulTheDragonkillerGetOutOfCaveInAction::Execute(Event /*event*/)
{
    Position pool;
    if (!GetNearestCaveInPosition(botAI, pool))
        return false;

    constexpr uint32 minInterval = 0;
    return FleePosition(pool, CAVE_IN_RADIUS, minInterval);
}

// The bot moves away from all group members within the clearance at once, not just the nearest one.
// Closer members have more effect on the direction it picks.
bool GruulTheDragonkillerShatterSpreadAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    float pushX = 0.0f;
    float pushY = 0.0f;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !bot->IsInMap(member))
            continue;

        float const distance = bot->GetExactDist2d(member);
        if (distance >= GRUUL_SHATTER_CLEARANCE)
            continue;

        float const weight = GRUUL_SHATTER_CLEARANCE - distance;
        float const angle = member->GetAngle(bot);
        pushX += weight * std::cos(angle);
        pushY += weight * std::sin(angle);
    }

    if (pushX == 0.0f && pushY == 0.0f)
        return false;

    float const pushAngle = std::atan2(pushY, pushX);
    constexpr float angleStep = static_cast<float>(M_PI) / 8.0f;
    // If the push direction is blocked, try 22.5° steps to either side, alternating, out to 90°.
    for (int const offset : { 0, 1, -1, 2, -2, 3, -3, 4, -4 })
    {
        float const angle = pushAngle + offset * angleStep;
        Position const destination(
            bot->GetPositionX() + std::cos(angle) * GRUUL_SHATTER_STEP_DISTANCE,
            bot->GetPositionY() + std::sin(angle) * GRUUL_SHATTER_STEP_DISTANCE,
            bot->GetPositionZ());

        if (destination.GetPositionX() < GRUUL_ROOM_MIN_X ||
            !CanMoveStraightTo(bot, destination))
        {
            continue;
        }

        return MoveTo(
            MAP_GRUULS_LAIR, destination.GetPositionX(), destination.GetPositionY(),
            bot->GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_COMBAT,
            true, false);
    }

    return false;
}
