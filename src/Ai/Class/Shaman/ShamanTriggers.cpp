/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ShamanTriggers.h"
#include "Creature.h"
#include "Group.h"
#include "InstanceScript.h"
#include "ItemTemplate.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "ShamanFearCasters.h"
#include "TotemsShamanStrategy.h"
#include "Unit.h"
#include <algorithm>
#include <ctime>

bool MainHandWeaponNoImbueTrigger::IsActive()
{
    Item* const itemForSpell = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    if (!itemForSpell || itemForSpell->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT))
        return false;

    return true;
}

bool OffHandWeaponNoImbueTrigger::IsActive()
{
    Item* const itemForSpell = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    if (!itemForSpell)
        return false;

    uint32 invType = itemForSpell->GetTemplate()->InventoryType;
    bool allowedType = (invType == INVTYPE_WEAPON) || (invType == INVTYPE_WEAPONOFFHAND);
    if (itemForSpell->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT) || !allowedType)
        return false;

    return true;
}

bool ShockTrigger::IsActive()
{
    return SpellTrigger::IsActive() &&
        !botAI->HasAura("flame shock", GetTarget(), false, true) &&
        !botAI->HasAura("frost shock", GetTarget(), false, true);
}

// Checks if the target's health is above 25%/1500 hp. Returns false if either are true.
// This logic exists to prevent the use of Earth Shock on bosses as an Elemental Shaman.
bool EarthShockExecuteTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    float percent = 100.0f * target->GetHealth() / target->GetMaxHealth();
    if (percent >= 25.0f)
        return false;

    if (target->GetHealth() >= 1500)
        return false;

    return true;
}

bool TotemTrigger::IsActive()
{
    return AI_VALUE(uint8, "attacker count") >= attackerCount &&
        !AI_VALUE2(bool, "has totem", name) &&
        !botAI->HasAura(name, bot);
}

bool WaterWalkingTrigger::IsActive()
{
    return BuffTrigger::IsActive() && AI_VALUE2(bool, "swimming", "self target");
}

bool WaterBreathingTrigger::IsActive()
{
    return BuffTrigger::IsActive() && AI_VALUE2(bool, "swimming", "self target");
}

bool WaterWalkingOnPartyTrigger::IsActive()
{
    return BuffOnPartyTrigger::IsActive() && AI_VALUE2(bool, "swimming", "self target");
}

bool WaterBreathingOnPartyTrigger::IsActive()
{
    return BuffOnPartyTrigger::IsActive() && AI_VALUE2(bool, "swimming", "self target");
}

// Checks if Chain Lightning is on Cooldown, and prevents activation if it is.
// This is to ensure that Elemental Mastery is used on Lava Burst (2.0 second cast),
// and not on Chain Lightning (1.5 second cast with talents).
bool ElementalMasteryTrigger::IsActive()
{
    return bot->GetSpellHistory()->HasCooldown(421);
}

// Checks if Sprit Wolves are out/if Spirit Walk buff is not on the bot/if the cooldown for Spirit Walk is ready.
// There is custom code for the Spirit Walk cooldown (32 seconds), since no working
// code exists in the AC/Playerbots repo for checking if a guardian's spell is on cooldown.
bool SpiritWalkTrigger::IsActive()
{
    constexpr uint32 SPIRIT_WOLF = 29264u;
    constexpr uint32 SPIRIT_WALK_SPELL_ID = 58875u;
    constexpr int COOLDOWN_IN_SECONDS = 32;

    time_t now = time(nullptr);

    if ((now - lastSpiritWalkTime) < COOLDOWN_IN_SECONDS)
        return false;

    for (Unit* unit : bot->m_Controlled)
    {
        Creature* wolf = dynamic_cast<Creature*>(unit);
        if (wolf && wolf->GetEntry() == SPIRIT_WOLF && wolf->IsAlive())
        {
            if (!bot->HasAura(SPIRIT_WALK_SPELL_ID))
            {
                lastSpiritWalkTime = now;
                return true;
            }
        }
    }

    return false;
}

// Fires when Call of the Elements would fill at least 2 totem slots that are empty or out of range.
bool CallOfTheElementsTrigger::IsActive()
{
    if (!botAI->CanCastSpell(SPELL_CALL_OF_THE_ELEMENTS, bot, true))
    {
        return false;
    }

    // The call casts the bar in this order. It skips a totem that the mana left does not cover.
    static std::pair<uint8, uint8> const bar[] = {
        {TOTEM_BAR_SLOT_FIRE, SUMMON_SLOT_TOTEM_FIRE}, {TOTEM_BAR_SLOT_EARTH, SUMMON_SLOT_TOTEM_EARTH},
        {TOTEM_BAR_SLOT_WATER, SUMMON_SLOT_TOTEM_WATER}, {TOTEM_BAR_SLOT_AIR, SUMMON_SLOT_TOTEM_AIR}
    };

    uint32 mana = bot->GetPower(POWER_MANA);
    int emptyCount = 0;

    for (auto const& [button, slot] : bar)
    {
        ActionButton const* action = bot->GetActionButton(button);
        if (!action || action->GetType() != ACTION_BUTTON_SPELL)
            continue;

        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(action->GetAction());
        if (!spellInfo || !bot->HasSpell(spellInfo->Id) || bot->GetSpellHistory()->HasCooldown(spellInfo->Id))
            continue;

        uint32 const cost = spellInfo->CalcPowerCost(bot, spellInfo->GetSchoolMask());
        if (mana < cost)
            continue;

        mana -= cost;

        ObjectGuid const guid = bot->m_SummonSlot[slot];
        Creature* totem = guid.IsEmpty() ? nullptr : bot->GetMap()->GetCreature(guid);
        if (!totem || totem->GetDistance(bot) > 30.0f)
            ++emptyCount;
    }

    return emptyCount >= 2;
}

// Totemic Recall - Prevents the trigger firing under the following circumstances:
// 1. The bot does not have Totemic Recall (level 30).
// 2. The bot is in an instance and any boss encounter is in progress.
// 3. Any group member or their pet is in combat.
// 4. If Mana Tide Totem or Fire Elemental Totem is active and within 30 yards of the bot.
// 5. Finally, if any totem summon slot is not empty, the trigger will fire.
bool TotemicRecallTrigger::IsActive()
{
    if (!bot->HasSpell(SPELL_TOTEMIC_RECALL))
        return false;

    Map* map = bot->GetMap();
    if (map && map->IsDungeon())
    {
        InstanceScript* instance = ((InstanceMap*)map)->GetInstanceScript();
        if (instance)
        {
            for (uint32 i = 0; i < instance->GetEncounterCount(); ++i)
            {
                if (instance->GetBossState(i) == IN_PROGRESS)
                    return false;
            }
        }
    }

    Group* group = bot->GetGroup();
    if (group)
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member)
                continue;

            if (member->IsInCombat())
                return false;

            Pet* pet = member->GetPet();
            if (pet && pet->IsInCombat())
                return false;
        }
    }

    ObjectGuid guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_WATER];
    if (!guid.IsEmpty())
    {
        Creature* totem = bot->GetMap()->GetCreature(guid);
        uint32 currentSpell = 0;
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }

        for (size_t i = 0; i < MANA_TIDE_TOTEM_COUNT; ++i)
        {
            if (currentSpell == MANA_TIDE_TOTEM[i] && totem && totem->GetDistance(bot) <= 30.0f)
                return false;
        }
    }

    guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_FIRE];
    if (!guid.IsEmpty())
    {
        Creature* totem = bot->GetMap()->GetCreature(guid);
        uint32 currentSpell = 0;
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }

        for (size_t i = 0; i < FIRE_ELEMENTAL_TOTEM_COUNT; ++i)
        {
            if (currentSpell == FIRE_ELEMENTAL_TOTEM[i] && totem && totem->GetDistance(bot) <= 30.0f)
                return false;
        }
    }

    return !bot->m_SummonSlot[SUMMON_SLOT_TOTEM_EARTH].IsEmpty() ||
           !bot->m_SummonSlot[SUMMON_SLOT_TOTEM_FIRE].IsEmpty() ||
           !bot->m_SummonSlot[SUMMON_SLOT_TOTEM_WATER].IsEmpty() ||
           !bot->m_SummonSlot[SUMMON_SLOT_TOTEM_AIR].IsEmpty();
}

// Find the active totem strategy for this slot, and return the highest-rank spellId the bot knows for it
static uint32 GetRequiredTotemSpellId(PlayerbotAI* botAI, char const* strategies[],
    uint32 const* spellList[], const size_t spellCounts[], size_t numStrategies)
{
    Player* bot = botAI->GetBot();
    for (size_t i = 0; i < numStrategies; ++i)
    {
        if (botAI->HasStrategy(strategies[i], BOT_STATE_COMBAT))
        {
            // Find the highest-rank spell the bot knows
            for (size_t j = 0; j < spellCounts[i]; ++j)
            {
                if (bot->HasSpell(spellList[i][j]))
                {
                    return spellList[i][j];
                }
            }
        }
    }

    return 0;  // No relevant strategy active, or bot doesn't know any rank
}

constexpr float TOTEM_RANGE = 30.0f;
// A shaman that changed its totem keeps the change up to this distance, so that totems do not swap back and forth.
constexpr float TOTEM_SHARE_KEEP_RANGE = 45.0f;
// If its own totem is still a duplicate, a changed shaman gives up the other only to a source this close.
constexpr float TOTEM_SHARE_YIELD_RANGE = 15.0f;
// A ranged shaman that buffs another party goes over to Tremor Totem when the main tank is farther than this.
constexpr float TOTEM_BUFF_KEEP_RANGE = 35.0f;

// Raid-wide totem buffs do not stack: when an earlier shaman has "own" covered, this shaman places "other".
struct SharedTotem
{
    uint8 slot;
    char const* strategy;
    uint32 const* own;
    size_t ownCount;
    uint32 const* other;
    size_t otherCount;
    bool isOtherRaidWide;
};

static SharedTotem const SHARED_TOTEMS[] = {
    {SUMMON_SLOT_TOTEM_EARTH, "strength of earth", STRENGTH_OF_EARTH_TOTEM, STRENGTH_OF_EARTH_TOTEM_COUNT,
     STONESKIN_TOTEM, STONESKIN_TOTEM_COUNT, true},
    {SUMMON_SLOT_TOTEM_EARTH, "stoneskin", STONESKIN_TOTEM, STONESKIN_TOTEM_COUNT,
     STRENGTH_OF_EARTH_TOTEM, STRENGTH_OF_EARTH_TOTEM_COUNT, true},
    {SUMMON_SLOT_TOTEM_WATER, "mana spring", MANA_SPRING_TOTEM, MANA_SPRING_TOTEM_COUNT,
     HEALING_STREAM_TOTEM, HEALING_STREAM_TOTEM_COUNT, false},
    {SUMMON_SLOT_TOTEM_AIR, "windfury", WINDFURY_TOTEM, WINDFURY_TOTEM_COUNT,
     WRATH_OF_AIR_TOTEM, WRATH_OF_AIR_TOTEM_COUNT, true},
    {SUMMON_SLOT_TOTEM_AIR, "wrath of air", WRATH_OF_AIR_TOTEM, WRATH_OF_AIR_TOTEM_COUNT,
     WINDFURY_TOTEM, WINDFURY_TOTEM_COUNT, true},
};

// The index of the highest rank that the bot knows, or count. The arrays start with the highest rank.
static size_t GetHighestKnownIndex(Player* bot, uint32 const* spells, size_t count)
{
    size_t index = 0;
    while (index < count && !bot->HasSpell(spells[index]))
        ++index;

    return index;
}

static uint32 GetTotemOnBar(Player* player, uint8 slot)
{
    ActionButton const* button = player->GetActionButton(TOTEM_BAR_SLOT_FIRE + slot - SUMMON_SLOT_TOTEM_FIRE);
    return button && button->GetType() == ACTION_BUTTON_SPELL ? button->GetAction() : 0;
}

// The spell of the owner's totem in the slot, if it stands within range of the bot.
static uint32 GetStandingTotem(Player* owner, uint8 slot, Player* bot, float range)
{
    Creature* totem = bot->GetMap()->GetCreature(owner->m_SummonSlot[slot]);
    return totem && totem->GetDistance(bot) <= range ? totem->GetUInt32Value(UNIT_CREATED_BY_SPELL) : 0;
}

// An earlier shaman is a real player with that totem down, or a bot with a lower GUID and that totem on its bar.
static bool IsCoveredByEarlierShaman(Player* bot, uint8 slot, uint32 const* spells, size_t count, float range)
{
    for (GroupReference* ref = bot->GetGroup()->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || member->getClass() != CLASS_SHAMAN || !member->IsInMap(bot) ||
            !member->IsAlive())
            continue;

        uint32 spell = 0;
        if (!GET_PLAYERBOT_AI(member))
            spell = GetStandingTotem(member, slot, bot, range);
        else if (member->GetGUID() < bot->GetGUID() && member->GetDistance(bot) <= range)
            spell = GetTotemOnBar(member, slot);

        if (spell && std::find(spells, spells + count, spell) != spells + count)
            return true;
    }

    return false;
}

static void FindFearCasters(Player* player, bool& isFearFight, bool& isWideFear)
{
    for (auto const& [guid, ref] : player->GetThreatMgr().GetThreatenedByMeList())
    {
        Unit* enemy = ref->GetOwner();
        if (!enemy || !FEAR_CASTERS.contains(enemy->GetEntry()))
            continue;

        isFearFight = true;
        isWideFear = isWideFear || WIDE_FEAR_CASTERS.contains(enemy->GetEntry());
    }
}

static bool HasEarthTotemStrategy(PlayerbotAI* botAI)
{
    return botAI->HasStrategy("strength of earth", BOT_STATE_COMBAT) ||
           botAI->HasStrategy("stoneskin", BOT_STATE_COMBAT) || botAI->HasStrategy("tremor", BOT_STATE_COMBAT) ||
           botAI->HasStrategy("earthbind", BOT_STATE_COMBAT);
}

constexpr uint8 TREMOR_RANK_RANGED = 2;

// A player's choice of "tremor" goes first, then enhancement, because it stands with the tank and melee.
static uint8 GetTremorRank(Player* shaman, PlayerbotAI* shamanAI)
{
    if (shamanAI->HasStrategy("tremor", BOT_STATE_COMBAT))
        return 0;

    return PlayerbotAI::IsMelee(shaman, true) ? 1 : TREMOR_RANK_RANGED;
}

// Strength of Earth and Stoneskin reach the whole raid. If a fear is not wide, a ranged shaman near a living main
// tank of another party keeps the one that no earlier shaman covers.
static bool KeepsEarthBuff(Player* shaman, PlayerbotAI* shamanAI)
{
    if (GetTremorRank(shaman, shamanAI) != TREMOR_RANK_RANGED ||
        (!shamanAI->HasStrategy("strength of earth", BOT_STATE_COMBAT) &&
         !shamanAI->HasStrategy("stoneskin", BOT_STATE_COMBAT)))
        return false;

    Group* group = shaman->GetGroup();
    Player* mainTank = ObjectAccessor::GetPlayer(*shaman, PlayerbotAI::GetMainTankGuid(group));
    if (!mainTank || !mainTank->IsAlive() || group->SameSubGroup(shaman, mainTank))
        return false;

    bool const isTremorOnBar = GetTotemOnBar(shaman, SUMMON_SLOT_TOTEM_EARTH) == SPELL_TREMOR_TOTEM_RANK_1;
    if (shaman->GetDistance(mainTank) > (isTremorOnBar ? TOTEM_RANGE : TOTEM_BUFF_KEEP_RANGE))
        return false;

    float const coverRange = isTremorOnBar ? TOTEM_SHARE_KEEP_RANGE : TOTEM_RANGE;
    auto isCovered = [&](uint32 const* spells, size_t count)
    {
        size_t const index = GetHighestKnownIndex(shaman, spells, count);
        return index == count ||
               IsCoveredByEarlierShaman(shaman, SUMMON_SLOT_TOTEM_EARTH, spells, index + 1, coverRange);
    };
    return !isCovered(STRENGTH_OF_EARTH_TOTEM, STRENGTH_OF_EARTH_TOTEM_COUNT) ||
           !isCovered(STONESKIN_TOTEM, STONESKIN_TOTEM_COUNT);
}

// Tremor Totem only reaches its party, so one bot shaman per party places it: by rank, then the lowest GUID. The
// Tremor Totem of a real player or a held bot relieves the others. If the fear is not wide, a shaman for which
// KeepsEarthBuff is true does not take part.
static bool IsOnTremorDuty(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!bot->GetMap()->IsDungeon() || !bot->HasSpell(SPELL_TREMOR_TOTEM_RANK_1))
        return false;

    std::vector<Player*> shamans;
    bool isFearFight = false;
    bool isWideFear = false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsInMap(bot) || !group->SameSubGroup(bot, member))
            continue;

        FindFearCasters(member, isFearFight, isWideFear);
        if (member != bot && member->getClass() == CLASS_SHAMAN && member->IsAlive())
            shamans.push_back(member);
    }

    if (!isFearFight)
        return false;

    if (!isWideFear && KeepsEarthBuff(bot, botAI))
        return false;

    // Once its Tremor stands, the bot only gives it up to a fighting shaman within totem range.
    bool const isTremorDown =
        GetStandingTotem(bot, SUMMON_SLOT_TOTEM_EARTH, bot, TOTEM_RANGE) == SPELL_TREMOR_TOTEM_RANK_1;
    float const dutyRange = isTremorDown ? TOTEM_RANGE : TOTEM_SHARE_KEEP_RANGE;
    uint8 const botRank = GetTremorRank(bot, botAI);

    for (Player* shaman : shamans)
    {
        PlayerbotAI* shamanAI = GET_PLAYERBOT_AI(shaman);
        // These strategies stop a bot from placing totems or, out of combat, from starting to fight. So only a Tremor
        // Totem that already stands counts.
        auto isHeldIn = [shamanAI](BotState state)
        { return shamanAI->HasStrategy("passive", state) || shamanAI->HasStrategy("move from group", state); };
        bool const isHeld =
            shamanAI && (isHeldIn(BOT_STATE_COMBAT) ||
                         (shamanAI->GetState() == BOT_STATE_NON_COMBAT && isHeldIn(BOT_STATE_NON_COMBAT)));
        if (!shamanAI || isHeld)
        {
            if (GetStandingTotem(shaman, SUMMON_SLOT_TOTEM_EARTH, bot, TOTEM_RANGE) == SPELL_TREMOR_TOTEM_RANK_1)
                return false;
            continue;
        }

        if (!shaman->HasSpell(SPELL_TREMOR_TOTEM_RANK_1) || !HasEarthTotemStrategy(shamanAI))
            continue;

        // A shaman that is not in combat or on its way into it places no totems.
        bool const isFighting = shaman->IsInCombat() || shamanAI->GetState() == BOT_STATE_COMBAT;
        if (!isFighting || shaman->GetDistance(bot) > dutyRange ||
            (!isWideFear && KeepsEarthBuff(shaman, shamanAI)))
            continue;

        uint8 const rank = GetTremorRank(shaman, shamanAI);
        if (rank < botRank || (rank == botRank && shaman->GetGUID() < bot->GetGUID()))
            return false;
    }

    return true;
}

uint32 AssignedTotemValue::Calculate()
{
    Map* map = bot->GetMap();
    if (!map || map->IsBattlegroundOrArena() || !bot->GetGroup())
        return 0;

    uint8 const slot = static_cast<uint8>(std::stoi(getQualifier()));
    if (slot == SUMMON_SLOT_TOTEM_EARTH && IsOnTremorDuty(botAI))
        return SPELL_TREMOR_TOTEM_RANK_1;

    for (SharedTotem const& shared : SHARED_TOTEMS)
    {
        if (shared.slot != slot || !botAI->HasStrategy(shared.strategy, BOT_STATE_COMBAT))
            continue;

        size_t const ownIndex = GetHighestKnownIndex(bot, shared.own, shared.ownCount);
        size_t const otherIndex = GetHighestKnownIndex(bot, shared.other, shared.otherCount);
        if (ownIndex == shared.ownCount || otherIndex == shared.otherCount)
            return 0;

        uint32 const other = shared.other[otherIndex];
        // A lower rank than the bot's own does not cover a totem.
        size_t const ownCount = ownIndex + 1;
        size_t const otherCount = otherIndex + 1;

        bool const isSwitched = GetTotemOnBar(bot, slot) == other;
        float const ownRange = isSwitched ? TOTEM_SHARE_KEEP_RANGE : TOTEM_RANGE;
        if (!IsCoveredByEarlierShaman(bot, slot, shared.own, ownCount, ownRange))
            return 0;

        float const otherRange =
            isSwitched && IsCoveredByEarlierShaman(bot, slot, shared.own, ownCount, TOTEM_RANGE)
                ? TOTEM_SHARE_YIELD_RANGE
                : TOTEM_RANGE;
        if (shared.isOtherRaidWide && IsCoveredByEarlierShaman(bot, slot, shared.other, otherCount, otherRange))
            return 0;

        return other;
    }

    return 0;
}

bool AssignedTotemTrigger::IsActive()
{
    uint32 const assigned = assignedTotem->Get();
    if (!assigned || (assigned == SPELL_TREMOR_TOTEM_RANK_1) != isTremor)
        return false;

    uint32 const standing = GetStandingTotem(bot, slot, bot, TOTEM_RANGE);
    if (standing == MANA_TIDE_TOTEM[0])
        return false;

    return standing != assigned || GetTotemOnBar(bot, slot) != assigned;
}

bool NoEarthTotemTrigger::IsActive()
{
    // Check if the bot has Stoneskin Totem (required level 4) and prevents the trigger firing if it doesn't
    if (!bot->HasSpell(SPELL_STONESKIN_TOTEM_RANK_1))
        return false;

    // AssignedTotemTrigger handles the slot
    if (assignedTotem->Get())
        return false;

    ObjectGuid guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_EARTH];
    Creature* totem = nullptr;
    uint32 currentSpell = 0;
    if (!guid.IsEmpty())
    {
        totem = bot->GetMap()->GetCreature(guid);
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }
    }

    // Define supported earth totem strategies for this slot:
    static char const* names[] = {"strength of earth", "stoneskin", "tremor", "earthbind"};
    static uint32 const* spells[] = {STRENGTH_OF_EARTH_TOTEM, STONESKIN_TOTEM, TREMOR_TOTEM, EARTHBIND_TOTEM};
    static const size_t counts[] = {STRENGTH_OF_EARTH_TOTEM_COUNT, STONESKIN_TOTEM_COUNT, TREMOR_TOTEM_COUNT,
                                    EARTHBIND_TOTEM_COUNT};

    uint32 requiredSpell = GetRequiredTotemSpellId(botAI, names, spells, counts, 4);

    // EXCEPTION: If Stoneclaw Totem is out and in range, consider the slot "occupied" (do not fire the trigger)
    for (size_t i = 0; i < STONECLAW_TOTEM_COUNT; ++i)
    {
        if (currentSpell == STONECLAW_TOTEM[i] && totem && totem->GetDistance(bot) <= 30.0f)
            return false;
    }

    // If no relevant strategy, only care if the slot is empty or totem is too far away
    if (!requiredSpell)
        return guid.IsEmpty() || !totem || totem->GetDistance(bot) > 30.0f;

    // Fire if slot is empty or wrong totem or totem is too far away
    return !currentSpell || currentSpell != requiredSpell || !totem || totem->GetDistance(bot) > 30.0f;
}

bool NoFireTotemTrigger::IsActive()
{
    // Check if the bot has Searing Totem (required level 10) and prevents the trigger firing if it doesn't
    if (!bot->HasSpell(SPELL_SEARING_TOTEM_RANK_1))
        return false;

    ObjectGuid guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_FIRE];
    Creature* totem = nullptr;
    uint32 currentSpell = 0;
    if (!guid.IsEmpty())
    {
        totem = bot->GetMap()->GetCreature(guid);
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }
    }

    // Define supported fire totem strategies for this slot:
    static char const* names[] = {"searing", "magma", "flametongue", "wrath", "frost resistance"};
    static uint32 const* spells[] = {SEARING_TOTEM, MAGMA_TOTEM, FLAMETONGUE_TOTEM, TOTEM_OF_WRATH,
                                     FROST_RESISTANCE_TOTEM};
    static const size_t counts[] = {SEARING_TOTEM_COUNT, MAGMA_TOTEM_COUNT, FLAMETONGUE_TOTEM_COUNT, TOTEM_OF_WRATH_COUNT,
                                    FROST_RESISTANCE_TOTEM_COUNT};

    uint32 requiredSpell = GetRequiredTotemSpellId(botAI, names, spells, counts, 5);

    // EXCEPTION: If Fire Elemental is out and in range, consider the slot "occupied" (do not fire the trigger)
    for (size_t i = 0; i < FIRE_ELEMENTAL_TOTEM_COUNT; ++i)
    {
        if (currentSpell == FIRE_ELEMENTAL_TOTEM[i] && totem && totem->GetDistance(bot) <= 30.0f)
            return false;
    }

    // If no relevant strategy, only care if the slot is empty or totem is too far away
    if (!requiredSpell)
        return guid.IsEmpty() || !totem || totem->GetDistance(bot) > 30.0f;

    // Fire if slot is empty or wrong totem or totem is too far away
    return !currentSpell || currentSpell != requiredSpell || !totem || totem->GetDistance(bot) > 30.0f;
}

bool NoWaterTotemTrigger::IsActive()
{
    // Check if the bot has Healing Stream Totem (required level 20) and prevents the trigger firing if it doesn't
    if (!bot->HasSpell(SPELL_HEALING_STREAM_TOTEM_RANK_1))
        return false;

    // AssignedTotemTrigger handles the slot
    if (assignedTotem->Get())
        return false;

    ObjectGuid guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_WATER];
    Creature* totem = nullptr;
    uint32 currentSpell = 0;
    if (!guid.IsEmpty())
    {
        totem = bot->GetMap()->GetCreature(guid);
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }
    }

    // Define supported water totem strategies for this slot:
    static char const* names[] = {"healing stream", "mana spring", "cleansing", "fire resistance"};
    static uint32 const* spells[] = {HEALING_STREAM_TOTEM, MANA_SPRING_TOTEM, CLEANSING_TOTEM, FIRE_RESISTANCE_TOTEM};
    static const size_t counts[] = {HEALING_STREAM_TOTEM_COUNT, MANA_SPRING_TOTEM_COUNT, CLEANSING_TOTEM_COUNT,
                                    FIRE_RESISTANCE_TOTEM_COUNT};

    uint32 requiredSpell = GetRequiredTotemSpellId(botAI, names, spells, counts, 4);

    // EXCEPTION: If Mana Tide is out and in range, consider the slot "occupied" (do not fire the trigger)
    for (size_t i = 0; i < MANA_TIDE_TOTEM_COUNT; ++i)
    {
        if (currentSpell == MANA_TIDE_TOTEM[i] && totem && totem->GetDistance(bot) <= 30.0f)
            return false;
    }

    // If no relevant strategy, only care if the slot is empty or totem is too far away
    if (!requiredSpell)
    {
        return guid.IsEmpty() || !totem || totem->GetDistance(bot) > 30.0f;
    }

    // Fire if slot is empty or wrong totem or totem is too far away
    return !currentSpell || currentSpell != requiredSpell || !totem || totem->GetDistance(bot) > 30.0f;
}

bool NoAirTotemTrigger::IsActive()
{
    // Check if the bot has Nature Resistance Totem (required level 30) and prevents the trigger firing if it doesn't
    if (!bot->HasSpell(SPELL_NATURE_RESISTANCE_TOTEM_RANK_1))
        return false;

    // AssignedTotemTrigger handles the slot
    if (assignedTotem->Get())
        return false;

    ObjectGuid guid = bot->m_SummonSlot[SUMMON_SLOT_TOTEM_AIR];
    Creature* totem = nullptr;
    uint32 currentSpell = 0;
    if (!guid.IsEmpty())
    {
        totem = bot->GetMap()->GetCreature(guid);
        if (totem)
        {
            currentSpell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
        }
    }

    // Define supported air totem strategies for this slot:
    static char const* names[] = {"wrath of air", "windfury", "nature resistance", "grounding totem"};
    static uint32 const* spells[] = {WRATH_OF_AIR_TOTEM, WINDFURY_TOTEM, NATURE_RESISTANCE_TOTEM, GROUNDING_TOTEM};
    static const size_t counts[] = {WRATH_OF_AIR_TOTEM_COUNT, WINDFURY_TOTEM_COUNT, NATURE_RESISTANCE_TOTEM_COUNT,
                                    GROUNDING_TOTEM_COUNT};

    uint32 requiredSpell = GetRequiredTotemSpellId(botAI, names, spells, counts, 3);

    // If no relevant strategy, only care if the slot is empty or totem is too far away
    if (!requiredSpell)
    {
        return guid.IsEmpty() || !totem || totem->GetDistance(bot) > 30.0f;
    }

    // Fire if slot is empty or wrong totem or totem is too far away
    return !currentSpell || currentSpell != requiredSpell || !totem || totem->GetDistance(bot) > 30.0f;
}

bool SetTotemTrigger::IsActive()
{
   // AssignedTotemTrigger handles the slot
   if (assignedTotem && assignedTotem->Get())
       return false;

   uint32 highestKnownSpell = 0;
   for (size_t i = 0; i < totemSpellIdsCount; ++i)
   {
       const uint32 spellId = totemSpellIds[i];
       if (bot->HasSpell(spellId))
       {
           highestKnownSpell = spellId;
           break;
       }
   }

   if (!highestKnownSpell)
       return false;

   ActionButton const* button = bot->GetActionButton(actionButtonId);
   if (!button || button->GetType() != ACTION_BUTTON_SPELL || button->GetAction() == 0)
       return true;

   if (button->GetAction() != highestKnownSpell)
       return true;

   return false;
}
