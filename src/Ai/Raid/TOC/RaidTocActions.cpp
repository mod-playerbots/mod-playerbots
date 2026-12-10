
#include "RaidTocActions.h"
#include "AiFactory.h"
#include "Event.h"
#include "Playerbots.h"
#include "Position.h"
#include <cmath>

namespace
{
        constexpr uint32 NPC_LIGHTBANE = 34497;
        constexpr uint32 NPC_DARKBANE = 34496;
    constexpr uint32 NPC_LIGHT_ESSENCE_PORTAL = 34568;
    constexpr uint32 NPC_DARK_ESSENCE_PORTAL = 34567;

        constexpr uint32 SPELL_TOUCH_OF_LIGHT = 67297;
        constexpr uint32 SPELL_TOUCH_OF_DARKNESS = 67282;

    constexpr uint32 SPELL_LIGHT_ESSENCE = 65686;
    constexpr uint32 SPELL_LIGHT_ESSENCE_2 = 65811;
    constexpr uint32 SPELL_DARK_ESSENCE = 65684;
    constexpr uint32 SPELL_DARK_ESSENCE_2 = 65827;
}

bool TocTwinValkyrTouchAction::HasLightTouch() const { return bot->HasAura(SPELL_TOUCH_OF_LIGHT); }

bool TocTwinValkyrTouchAction::HasDarkTouch() const { return bot->HasAura(SPELL_TOUCH_OF_DARKNESS); }

bool TocTwinValkyrTouchAction::HasLightEssence() const
{
    return bot->HasAura(SPELL_LIGHT_ESSENCE) || bot->HasAura(SPELL_LIGHT_ESSENCE_2);
}

bool TocTwinValkyrTouchAction::HasDarkEssence() const
{
    return bot->HasAura(SPELL_DARK_ESSENCE) || bot->HasAura(SPELL_DARK_ESSENCE_2);
}

Unit* TocTwinValkyrTouchAction::FindPortal(uint32 entry) const { return bot->FindNearestCreature(entry, 120.0f); }

bool TocTwinValkyrTouchAction::Execute(Event /*event*/)
{
    switch (phase)
    {
        case PHASE_IDLE:
            if (HasLightTouch())
            {
                originalSpot.Relocate(bot->GetPosition());
                cleansingPortalEntry = NPC_LIGHT_ESSENCE_PORTAL;
                originalPortalEntry = NPC_DARK_ESSENCE_PORTAL;
                phase = PHASE_TO_CLEANSING_PORTAL;
            }
            else if (HasDarkTouch())
            {
                originalSpot.Relocate(bot->GetPosition());
                cleansingPortalEntry = NPC_DARK_ESSENCE_PORTAL;
                originalPortalEntry = NPC_LIGHT_ESSENCE_PORTAL;
                phase = PHASE_TO_CLEANSING_PORTAL;
            }
            break;

        case PHASE_TO_CLEANSING_PORTAL:
            if (!HasLightTouch() && !HasDarkTouch())
            {
                phase = PHASE_TO_ORIGINAL_PORTAL;
                break;
            }
            if (Unit* portal = FindPortal(cleansingPortalEntry))
                return MoveNear(portal, 2.0f);
            break;

        case PHASE_TO_ORIGINAL_PORTAL:
            if ((originalPortalEntry == NPC_LIGHT_ESSENCE_PORTAL && HasLightEssence()) ||
                (originalPortalEntry == NPC_DARK_ESSENCE_PORTAL && HasDarkEssence()))
            {
                phase = PHASE_RETURN_TO_SPOT;
                break;
            }
            if (Unit* portal = FindPortal(originalPortalEntry))
                return MoveNear(portal, 2.0f);
            break;

        case PHASE_RETURN_TO_SPOT:
            if (bot->GetDistance(originalSpot.GetPositionX(), originalSpot.GetPositionY(),
                                 originalSpot.GetPositionZ()) > 3.0f)
                return MoveTo(bot->GetMapId(), originalSpot.GetPositionX(), originalSpot.GetPositionY(),
                              originalSpot.GetPositionZ());
            phase = PHASE_IDLE;
            break;
    }

    return false;
}

bool TocTwinValkyrTouchAction::isUseful()
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    if (phase != PHASE_IDLE)
        return true;

    return HasLightTouch() || HasDarkTouch();
}

bool TocOffhealAction::HealerHasTouch() const
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
    {
        Player* member = itr->GetSource();
        if (!member || !member->IsAlive())
            continue;

        if (!PlayerbotAI::IsHeal(member))
            continue;

        if (member->HasAura(SPELL_TOUCH_OF_LIGHT) || member->HasAura(SPELL_TOUCH_OF_DARKNESS))
            return true;
    }

    return false;
}

bool TocOffhealAction::GroupHasBetterOffhealer() const
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
    {
        Player* member = itr->GetSource();
        if (!member || !member->IsAlive() || member == bot)
            continue;

        uint8 const tab = AiFactory::GetPlayerSpecTab(member);

        if (member->getClass() == CLASS_SHAMAN && tab == 0 /* elemental */)
            return true;

        if (member->getClass() == CLASS_DRUID && tab == 0 /* balance */)
            return true;
    }

    return false;
}

bool TocOffhealAction::Execute(Event /*event*/)
{
    if (PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot))
        return false;

    if (bot->getClass() != CLASS_PALADIN && bot->getClass() != CLASS_DRUID)
        return false;

    if (GroupHasBetterOffhealer())
        return false;

    bool const needOffheal = HealerHasTouch();
    bool const hasOffheal = botAI->HasStrategy("offheal", BOT_STATE_COMBAT);

    if (needOffheal && !hasOffheal)
    {
        botAI->ChangeStrategy("+offheal", BOT_STATE_COMBAT);
    }
    else if (!needOffheal && hasOffheal)
    {
        botAI->ChangeStrategy("-offheal", BOT_STATE_COMBAT);
    }

    return true;
}

bool TocOffhealAction::isUseful()
{
    return bot->GetMapId() == 649 && !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot) &&
           (bot->getClass() == CLASS_PALADIN || bot->getClass() == CLASS_DRUID);
}

bool TocIcehowlDodgeAction::Execute(Event /*event*/)
{
    Unit* icehowl = AI_VALUE2(Unit*, "find target", "icehowl");
    if (!icehowl || !icehowl->IsAlive())
        return false;

    constexpr uint32 SPELL_FEROCIOUS_BUTT = 66770;

    if (bot->HasAura(SPELL_FEROCIOUS_BUTT))
    {
        float const toBoss = bot->GetAngle(icehowl);
        float const sideAngle = toBoss + M_PI_2;
        float const dist = 14.0f;
        float const x = bot->GetPositionX() + dist * std::cos(sideAngle);
        float const y = bot->GetPositionY() + dist * std::sin(sideAngle);
        return MoveTo(bot->GetMapId(), x, y, bot->GetPositionZ());
    }

    Player* picked = nullptr;
    float minDist = 9999.0f;
    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
        {
            Player* member = itr->GetSource();
            if (!member || !member->IsAlive() || !member->HasAura(SPELL_FEROCIOUS_BUTT))
                continue;

            float const dist = bot->GetDistance(member);
            if (dist < minDist)
            {
                minDist = dist;
                picked = member;
            }
        }
    }

    if (!picked)
        return false;

    if (minDist >= 20.0f)
        return false;

    return MoveAway(picked, 22.0f);
}

bool TocIcehowlDodgeAction::isUseful()
{
    if (bot->GetMapId() != 649)
        return false;

    constexpr uint32 SPELL_FEROCIOUS_BUTT = 66770;
    return bot->HasAura(SPELL_FEROCIOUS_BUTT);
}

bool TocAnubSubmergeAction::Execute(Event /*event*/)
{
    constexpr float CENTER_X = 752.0f;
    constexpr float CENTER_Y = 137.0f;
    constexpr float OFFSET = 32.0f;

    float targetX = CENTER_X;
        float targetY = CENTER_Y - OFFSET;

    if (PlayerbotAI::IsTank(bot))
    {
                targetY = CENTER_Y + OFFSET;
    }
    else if (PlayerbotAI::IsHeal(bot))
    {
        if (Unit* tank = AI_VALUE(Unit*, "main tank"))
        {
            targetX = tank->GetPositionX();
            targetY = tank->GetPositionY();
        }
        else
        {
            targetY = CENTER_Y + OFFSET;
        }
    }

    if (bot->GetDistance(targetX, targetY, bot->GetPositionZ()) < 6.0f)
        return false;

    return MoveTo(bot->GetMapId(), targetX, targetY, bot->GetPositionZ());
}

bool TocAnubSubmergeAction::isUseful()
{
    if (bot->GetMapId() != 649)
        return false;

    Unit* anub = AI_VALUE2(Unit*, "find target", "anub'arak");
    if (!anub || !anub->IsAlive() || !anub->IsInCombat())
        return false;

    constexpr uint32 SPELL_SUBMERGE = 65981;
    return anub->HasAura(SPELL_SUBMERGE) || anub->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
}

bool TocJaraxxusAddsAction::HasInterruptMelee(Player* player)
{
    if (!PlayerbotAI::IsMelee(player))
        return false;

    switch (player->getClass())
    {
                case CLASS_WARRIOR:
                case CLASS_ROGUE:
                case CLASS_DEATH_KNIGHT:
                case CLASS_PALADIN:
            return true;
        default:
            return false;
    }
}

bool TocJaraxxusAddsAction::Execute(Event /*event*/)
{
    Unit* add = nullptr;
    for (uint32 entry : {34825 /* Nether Portal */, 34813 /* Infernal Volcano */})
    {
        if (Unit* found = bot->FindNearestCreature(entry, 120.0f))
        {
            if (found->IsAlive())
            {
                add = found;
                break;
            }
        }
    }

    if (!add)
        return false;

    if (Group* group = bot->GetGroup())
    {
        ObjectGuid currentSkull = group->GetTargetIcon(7);
        if (currentSkull.IsEmpty() || currentSkull != add->GetGUID())
            group->SetTargetIcon(7, bot->GetGUID(), add->GetGUID());
    }

    return Attack(add);
}

bool TocJaraxxusAddsAction::isUseful()
{
    if (bot->GetMapId() != 649)
        return false;

    if (PlayerbotAI::IsTank(bot))
        return false;

    if (HasInterruptMelee(bot))
        return false;

    Unit* jaraxxus = AI_VALUE2(Unit*, "find target", "lord jaraxxus");
    if (!jaraxxus || !jaraxxus->IsAlive() || !jaraxxus->IsInCombat())
        return false;

    for (uint32 entry : {34825, 34813})
    {
        if (Unit* add = bot->FindNearestCreature(entry, 120.0f))
            if (add->IsAlive())
                return true;
    }

    return false;
}

bool TocBurningBileAction::Execute(Event /*event*/)
{
    static constexpr uint32 PARALYTIC_TOXIN[] = {66823, 67618, 67619, 67620};
    static constexpr uint32 SPELL_BURNING_BITE = 66879;

    if (!bot->HasAura(SPELL_BURNING_BITE))
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    Player* poisoned = nullptr;
    for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
    {
        Player* member = itr->GetSource();
        if (!member || member == bot || !member->IsAlive())
            continue;

        for (uint32 auraId : PARALYTIC_TOXIN)
        {
            if (member->HasAura(auraId))
            {
                poisoned = member;
                break;
            }
        }

        if (poisoned)
            break;
    }

    if (poisoned)
        return MoveNear(poisoned, 2.0f);

    Player* nearest = nullptr;
    float minDist = 99999.0f;
    for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
    {
        Player* member = itr->GetSource();
        if (!member || member == bot || !member->IsAlive())
            continue;

        float const dist = bot->GetDistance(member);
        if (dist < minDist)
        {
            minDist = dist;
            nearest = member;
        }
    }

    if (nearest && minDist < 25.0f)
        return MoveAway(nearest, 25.0f);

    return false;
}

bool TocBurningBileAction::isUseful()
{
    if (bot->GetMapId() != 649)
        return false;

    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* dreadscale = AI_VALUE2(Unit*, "find target", "dreadscale");
    if (!dreadscale || !dreadscale->IsAlive() || !dreadscale->IsInCombat())
        return false;

    static constexpr uint32 SPELL_BURNING_BITE = 66879;
    return bot->HasAura(SPELL_BURNING_BITE);
}
