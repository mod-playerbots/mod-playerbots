/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PartyMemberToResurrect.h"
#include "Battleground.h"
#include "Playerbots.h"

class IsTargetOfResurrectSpell : public SpellEntryPredicate
{
public:
    bool Check(SpellInfo const* spellInfo) override
    {
        for (uint8 i = 0; i < 3; ++i)
        {
            if (spellInfo->Effects[i].Effect == SPELL_EFFECT_RESURRECT ||
                spellInfo->Effects[i].Effect == SPELL_EFFECT_RESURRECT_NEW ||
                spellInfo->Effects[i].Effect == SPELL_EFFECT_SELF_RESURRECT)
                return true;
        }

        return false;
    }
};

class FindDeadPlayer : public FindPlayerPredicate
{
public:
    FindDeadPlayer(PartyMemberValue* value, bool battleResurrect)
        : value(value), _battleResurrect(battleResurrect)
    {
    }

    bool Check(Unit* unit) override
    {
        Player* player = unit->ToPlayer();
        if (!player || player->isResurrectRequested() || player->getDeathState() != DeathState::Corpse)
            return false;

        bool const canSelfResurrect = player->GetUInt32Value(PLAYER_SELF_RES_SPELL) != 0;
        if (_battleResurrect && canSelfResurrect)
            return false;

        return !value->IsTargetOfSpellCast(player, predicate);
    }

private:
    PartyMemberValue* value;
    bool _battleResurrect;
    IsTargetOfResurrectSpell predicate;
};

Unit* PartyMemberToResurrect::Calculate()
{
    Battleground* bg = bot->GetBattleground();
    if (bg && !bg->isArena())  // Spirit healers revive the dead in battlegrounds; arenas have none
        return nullptr;

    FindDeadPlayer finder(this, _battleResurrect);
    return FindPartyMember(finder);
}
