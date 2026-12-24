/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxCommon.h"

#include "Creature.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "UldScripts.h"
#include "VezaxState.h"

#include <algorithm>
#include <cmath>

namespace UldVezax
{
namespace
{
uint8 VezaxSlotRow(uint8 slotIndex)
{
    return static_cast<uint8>((slotIndex % ULDUAR_VEZAX_GROUP_SLOTS) / ULDUAR_VEZAX_CAMP_FILES);
}

uint8 VezaxSlotFile(uint8 slotIndex)
{
    return static_cast<uint8>(slotIndex % ULDUAR_VEZAX_CAMP_FILES);
}

float VezaxSlotTangentialOffset(uint8 slotIndex)
{
    float const fromGroupCentre =
        (static_cast<float>(VezaxSlotFile(slotIndex)) - 0.5f) * ULDUAR_VEZAX_CAMP_FILE_SPACING;
    float const magnitude = ULDUAR_VEZAX_CAMP_GROUP_OFFSET + fromGroupCentre;

    return VezaxSlotIsRightGroup(slotIndex) ? magnitude : -magnitude;
}

float VezaxSlotRadius(uint8 slotIndex)
{
    float const centred =
        static_cast<float>(VezaxSlotRow(slotIndex)) - (ULDUAR_VEZAX_CAMP_ROWS - 1) * 0.5f;

    return ULDUAR_VEZAX_CAMP_RADIUS + centred * ULDUAR_VEZAX_CAMP_ROW_SPACING;
}
}

const Position ULDUAR_VEZAX_ANCHOR = Position(1852.78f, 81.3856f, 342.461f);

Position VezaxCampPosition(Position const& boss, float radius, float tangentialOffset)
{
    float const forward = ULDUAR_VEZAX_ARC_ORIENTATION;
    float const across = ULDUAR_VEZAX_ARC_ORIENTATION + static_cast<float>(M_PI) / 2.0f;

    return Position(
        boss.GetPositionX() + std::cos(forward) * radius + std::cos(across) * tangentialOffset,
        boss.GetPositionY() + std::sin(forward) * radius + std::sin(across) * tangentialOffset,
        boss.GetPositionZ());
}

bool VezaxSlotIsRightGroup(uint8 slotIndex) { return slotIndex >= ULDUAR_VEZAX_GROUP_SLOTS; }

bool TryGetVezaxDodgeSlot(Player* bot, uint8& slotIndex)
{
    VezaxEncounterState const* state = bot ? VezaxStateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state)
        return false;

    auto const assignmentItr = state->slotAssignments.find(bot->GetGUID());
    if (assignmentItr == state->slotAssignments.end())
        return false;

    slotIndex = assignmentItr->second;
    return true;
}

VezaxFloor CheckVezaxFloor(Player* bot, Position const& from, Position& point)
{
    float x = point.GetPositionX();
    float y = point.GetPositionY();
    float z = from.GetPositionZ();

    if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, from.GetPositionX(), from.GetPositionY(),
                                                         from.GetPositionZ(), x, y, z) ||
        std::fabs(z - bot->GetPositionZ()) > ULDUAR_VEZAX_FLOOR_STEP)
        return VezaxFloor::Off;

    bool const clipped = point.GetExactDist2d(x, y) > ULDUAR_VEZAX_FLOOR_CLIP;
    point.Relocate(x, y, z);
    return clipped ? VezaxFloor::Edge : VezaxFloor::On;
}

std::function<bool(float, float)> VezaxFloorFilter(Player* bot)
{
    float const height = bot->GetPositionZ();
    return [bot, height](float x, float y)
    {
        float const ground = bot->GetMapWaterOrGroundLevel(x, y, height);
        return ground > INVALID_HEIGHT && std::fabs(ground - height) <= ULDUAR_VEZAX_FLOOR_STEP;
    };
}

Unit* VezaxAnimusTargetOf(PlayerbotAI* botAI)
{
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    return target && target->IsAlive() && target->GetEntry() == NPC_VEZAX_SARONITE_ANIMUS ? target : nullptr;
}

bool PullVezaxSpotIntoAnimusReach(PlayerbotAI* botAI, Unit* animus, Position& spot)
{
    Player* bot = botAI->GetBot();
    float const reach = botAI->GetRange("spell") + bot->GetCombatReach() + animus->GetCombatReach() -
                        2.0f * ULDUAR_VEZAX_SLOT_TOLERANCE;
    float const toAnimusX = animus->GetPositionX() - spot.GetPositionX();
    float const toAnimusY = animus->GetPositionY() - spot.GetPositionY();
    float const apart = std::hypot(toAnimusX, toAnimusY);
    if (apart <= reach)
        return false;

    float const step = (apart - reach) / apart;
    spot.Relocate(spot.GetPositionX() + toAnimusX * step, spot.GetPositionY() + toAnimusY * step, spot.GetPositionZ());
    return true;
}

void PullVezaxSlotIntoAnimusReach(Player* bot, Unit* vezax, Position& slot)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI || !vezax || PlayerbotAI::IsHeal(bot))
        return;

    Unit* animus = VezaxAnimusTargetOf(botAI);
    if (!animus)
        return;

    PullVezaxSpotIntoAnimusReach(botAI, animus, slot);
}

Unit* GetVezax(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    InstanceScript* instance = bot ? bot->GetInstanceScript() : nullptr;
    if (!instance)
        return nullptr;

    Creature* vezax = instance->GetCreature(ULD_DATA_VEZAX);
    return vezax && vezax->IsAlive() ? vezax : nullptr;
}

bool VezaxEncounterActive(PlayerbotAI* botAI)
{
    Unit* vezax = GetVezax(botAI);
    return vezax && vezax->IsInCombat();
}

bool TryGetVezaxSlotPosition(Player* bot, uint8 slotIndex, Position& position)
{
    if (slotIndex >= ULDUAR_VEZAX_TOTAL_SLOTS)
        return false;

    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    Unit* vezax = botAI ? GetVezax(botAI) : nullptr;
    if (!vezax)
        return false;

    position = VezaxCampPosition(vezax->GetPosition(), VezaxSlotRadius(slotIndex),
                                 VezaxSlotTangentialOffset(slotIndex));
    return true;
}

bool VezaxPlaceOnFloor(Player* bot, Position& point)
{
    if (!bot)
        return false;

    VezaxFloor const floor = CheckVezaxFloor(bot, bot->GetPosition(), point);
    return floor != VezaxFloor::Off;
}

bool VezaxSpellInReach(PlayerbotAI* botAI, Player* bot, char const* spell, Unit* target)
{
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || bot->GetSpellHistory()->HasCooldown(spellId) ||
        info->CheckShapeshift(bot->GetShapeshiftForm()) != SPELL_CAST_OK)
        return false;

    if (info->PowerType < MAX_POWERS &&
        info->CalcPowerCost(bot, info->GetSchoolMask()) > static_cast<int32>(bot->GetPower(Powers(info->PowerType))))
        return false;

    float const maxRange = bot->GetSpellMaxRangeForTarget(target, info);
    if (info->RangeEntry && (info->RangeEntry->Flags & SPELL_RANGE_MELEE))
    {
        float const reach = bot->GetLeewayBonusRange(target) > 0.0f ? MIN_MELEE_REACH : 2.0f * MIN_MELEE_REACH;
        return bot->IsWithinMeleeRange(target, std::max(maxRange - reach, 0.0f));
    }

    return bot->IsWithinCombatRange(target, maxRange);
}
}
