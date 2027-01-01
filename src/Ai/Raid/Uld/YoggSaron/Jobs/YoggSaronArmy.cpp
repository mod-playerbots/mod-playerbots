/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronArmy.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronGaze.h"
#include "YoggSaronState.h"
#include <algorithm>
#include <tuple>

namespace UldYoggSaron
{
namespace
{
constexpr char const* ARMY = "army of the dead";
constexpr char const* RUNE_WEAPON = "empower rune weapon";
constexpr uint32 SPELL_EMPOWER_RUNE_WEAPON = 47568;

bool IsKnight(Player* player) { return player->getClass() == CLASS_DEATH_KNIGHT; }

bool IsGhoul(Unit const* unit)
{
    return unit && unit->IsAlive() && unit->GetEntry() == NPC_ARMY_OF_THE_DEAD_GHOUL;
}

bool Channelling(Player* knight)
{
    Spell const* channel = knight->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return channel && channel->GetSpellInfo()->Id == SPELL_ARMY_OF_THE_DEAD;
}

bool Ready(Player* knight, uint32 spellId)
{
    return knight->HasSpell(spellId) && !knight->GetSpellHistory()->HasCooldown(spellId);
}

SpellRuneCostEntry const* RuneCostOf(uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    SpellRuneCostEntry const* cost =
        info && info->PowerType == POWER_RUNE ? sSpellRuneCostStore.LookupEntry(info->RuneCostID) : nullptr;
    return cost && !cost->NoRuneCost() ? cost : nullptr;
}

bool RunesUp(Player* knight)
{
    SpellRuneCostEntry const* cost = RuneCostOf(SPELL_ARMY_OF_THE_DEAD);
    if (!cost)
        return true;

    int32 up[NUM_RUNE_TYPES] = {};
    for (uint8 index = 0; index < MAX_RUNES; ++index)
        if (!knight->GetRuneCooldown(index))
            ++up[knight->GetCurrentRune(index)];

    int32 spare = up[RUNE_DEATH];
    for (uint8 type = 0; type < RUNE_DEATH; ++type)
        spare -= std::max(static_cast<int32>(cost->RuneCost[type]) - up[type], 0);

    return spare >= 0;
}

bool CanRaise(Player* member)
{
    return IsYoggSaronBot(member) && IsKnight(member) && !PlayerbotAI::IsTank(member) &&
           Ready(member, SPELL_ARMY_OF_THE_DEAD) && !YoggSaronHelpless(member) && !YoggSaronBeaconBusy(member);
}

char const* SpellToRaise(Player* bot)
{
    if (!YoggSaronArmyElected(bot) || bot->isMoving() || YoggSaronTurnedFromGaze(bot))
        return nullptr;

    char const* spell = RunesUp(bot) ? ARMY : RUNE_WEAPON;
    return AiOf(bot)->CanCastSpell(spell, bot) ? spell : nullptr;
}
}

void YoggSaronElectArmy(YoggSaronEncounterState& state, std::vector<Player*> const& members,
                        YoggSaronArmyTurn::Moment moment)
{
    for (Player* member : members)
        if (IsKnight(member))
        {
            moment.channelling = moment.channelling || Channelling(member);
            moment.ghouls += static_cast<unsigned>(std::ranges::count_if(member->m_Controlled, IsGhoul));
        }

    uint32 const now = getMSTime();
    if (YoggSaronArmyTurn::Due(moment))
        state.army.dueMs = now;
    else if (YoggSaronArmyTurn::ArmyUp(moment))
        state.army.dueMs = 0;

    ObjectGuid const before = state.army.knight;
    Player* pick = nullptr;
    if (YoggSaronArmyTurn::Open(moment) && state.army.dueMs &&
        getMSTimeDiff(state.army.dueMs, now) < YoggSaronArmyTurn::WANTED_MS)
        pick = Lowest(members, CanRaise,
                      [before](Player* member)
                      {
                          return std::make_tuple(!RunesUp(member) && !Ready(member, SPELL_EMPOWER_RUNE_WEAPON),
                                                 before != member->GetGUID(), member->GetGUID());
                      });

    state.army.knight = pick ? pick->GetGUID() : ObjectGuid::Empty;
}

bool YoggSaronArmyElected(Player* bot)
{
    YoggSaronEncounterState const* state = IsKnight(bot) ? YoggSaronStateOf(bot) : nullptr;
    return state && state->army.knight == bot->GetGUID();
}

bool YoggSaronArmyAhead(Player* bot)
{
    return IsKnight(bot) && Ready(bot, SPELL_ARMY_OF_THE_DEAD) && YoggSaronInPhase3(bot);
}

bool YoggSaronSpendsRunes(uint32 spellId) { return RuneCostOf(spellId) != nullptr; }

bool YoggSaronArmyHolds(Unit* guardian) { return IsGhoul(guardian->GetVictim()); }

bool ArmyDue(Player* bot) { return SpellToRaise(bot) != nullptr; }

bool RaiseArmy(Player* bot)
{
    char const* spell = SpellToRaise(bot);
    return spell && AiOf(bot)->CastSpell(spell, bot);
}
}
