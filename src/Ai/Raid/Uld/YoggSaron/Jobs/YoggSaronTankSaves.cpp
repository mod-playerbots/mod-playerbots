/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronTankSaves.h"

#include <algorithm>
#include <iterator>
#include <limits>
#include <string>
#include <tuple>
#include <unordered_set>

#include "AiObjectContext.h"
#include "Creature.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "UldHardMode.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronCommon.h"
#include "YoggSaronSaveTurn.h"
#include "YoggSaronState.h"
#include "YoggSaronTanks.h"

namespace UldYoggSaron
{
namespace
{
using YoggSaronSaveTurn::Cover;
using YoggSaronSaveTurn::Need;
using YoggSaronSaveTurn::Pile;

constexpr uint32 SPELL_LAST_STAND_AURA = 12976;
constexpr uint32 SPELL_DIVINE_PROTECTION = 498;
constexpr uint32 SPELL_DIVINE_SACRIFICE = 64205;
constexpr uint32 SPELL_FORBEARANCE = 25771;
constexpr uint32 SPELL_AVENGING_WRATH_MARKER = 61987;

struct TankButton
{
    uint8 playerClass;
    char const* name;
    uint32 spellId;
    uint32 auraId;
};

constexpr TankButton TANK_BUTTONS[] = {
    {CLASS_DRUID, "survival instincts", 61336, 61336},
    {CLASS_DRUID, "frenzied regeneration", 22842, 22842},
    {CLASS_WARRIOR, "shield wall", 871, 871},
    {CLASS_WARRIOR, "last stand", 12975, SPELL_LAST_STAND_AURA},
    {CLASS_PALADIN, "divine protection", SPELL_DIVINE_PROTECTION, SPELL_DIVINE_PROTECTION},
    {CLASS_DEATH_KNIGHT, "icebound fortitude", 48792, 48792},
};

struct RaidSave
{
    uint8 playerClass;
    char const* name;
    uint32 auraId;
};

constexpr RaidSave RAID_SAVES[] = {
    {CLASS_PRIEST, "pain suppression", 33206},
    {CLASS_PRIEST, "guardian spirit", 47788},
    {CLASS_PALADIN, "hand of sacrifice", 6940},
};

constexpr char const* RAID_SAVE_NODES[] = {"pain suppression", "pain suppression on party",
                                           "guardian spirit on party"};

struct TankRow
{
    Player* tank = nullptr;
    Need need = Need::None;
    uint32 weight = 0;
};

bool OnPlatform(Player* player)
{
    return player->IsAlive() && player->GetPositionZ() >= ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT;
}

bool UnderSaveLine(PlayerbotAI* botAI)
{
    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    return yogg && yogg->IsAlive() && yogg->GetHealthPct() < ULDUAR_YOGG_SARON_SAVE_LINE_PCT;
}

bool CanPaySave(Player* caster, SpellInfo const* info)
{
    if (info->PowerType >= MAX_POWERS || info->PowerType == POWER_RUNE)
        return true;

    return info->CalcPowerCost(caster, info->GetSchoolMask()) <=
           static_cast<int32>(caster->GetPower(Powers(info->PowerType)));
}

bool ButtonReady(Player* tank, TankButton const& row)
{
    if (row.playerClass != tank->getClass() || !tank->HasSpell(row.spellId) ||
        tank->GetSpellHistory()->HasCooldown(row.spellId))
        return false;

    if (row.spellId == SPELL_DIVINE_PROTECTION &&
        (tank->HasAura(SPELL_FORBEARANCE) || tank->HasAura(SPELL_AVENGING_WRATH_MARKER)))
        return false;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(row.spellId);
    return info && info->CheckShapeshift(tank->GetShapeshiftForm()) == SPELL_CAST_OK && CanPaySave(tank, info);
}

uint32 ReadyButton(Player* tank)
{
    for (TankButton const& row : TANK_BUTTONS)
        if (ButtonReady(tank, row))
            return row.spellId;

    return 0;
}

unsigned LeftMs(Player* tank, uint32 auraId)
{
    Aura const* aura = tank->GetAura(auraId);
    if (!aura)
        return 0;

    return aura->GetDuration() < 0 ? std::numeric_limits<unsigned>::max()
                                   : static_cast<unsigned>(aura->GetDuration());
}

Pile PileOf(Player* tank, bool underLine)
{
    Pile pile;
    pile.healthPct = tank->GetHealthPct();
    pile.healed = YoggSaronPileHealedOn(tank);
    pile.underLine = underLine;
    for (Unit* attacker : tank->getAttackers())
    {
        uint32 const entry = attacker->GetEntry();
        if (attacker->GetVictim() != tank || !attacker->IsAlive() ||
            (entry != NPC_IMMORTAL_GUARDIAN && entry != NPC_MARKED_IMMORTAL_GUARDIAN) ||
            !attacker->IsWithinDistInMap(tank, ULDUAR_YOGG_SARON_SAVE_REACH))
            continue;

        ++pile.guardians;
        if (attacker->GetHealthPct() >= ULDUAR_YOGG_SARON_SAVE_FULL_PCT)
            ++pile.full;
    }

    return pile;
}

unsigned RaidSaveMs(Player* member)
{
    unsigned left = 0;
    for (RaidSave const& row : RAID_SAVES)
        left = std::max(left, LeftMs(member, row.auraId));

    return left;
}

Cover CoverOf(Player* tank, uint32 bareSinceMs)
{
    Cover cover;
    for (TankButton const& row : TANK_BUTTONS)
        cover.ownMs = std::max(cover.ownMs, LeftMs(tank, row.auraId));

    cover.externalMs = RaidSaveMs(tank);
    cover.ownReady = ReadyButton(tank) != 0;
    cover.bareMs = bareSinceMs ? getMSTimeDiff(bareSinceMs, getMSTime()) : 0;
    return cover;
}

bool ButtonsHeldOn(PlayerbotAI* botAI, Player* tank)
{
    return YoggSaronSavesOwned(botAI) &&
           YoggSaronSaveTurn::ButtonsHeld(PileOf(tank, UnderSaveLine(botAI)), CoverOf(tank, 0));
}

uint32 SaveSpellId(PlayerbotAI* casterAI, RaidSave const& row)
{
    return casterAI->GetAiObjectContext()->GetValue<uint32>("spell id", row.name)->Get();
}

bool CanGiveSave(Player* member, RaidSave const& row, Player* tank)
{
    if (!IsYoggSaronBot(member) || member == tank || member->GetMap() != tank->GetMap() || !OnPlatform(member) ||
        member->getClass() != row.playerClass || PlayerbotAI::IsTank(member) ||
        member->HasUnitState(UNIT_STATE_CONTROLLED) || member->IsCharmed() ||
        member->HasUnitFlag(UNIT_FLAG_SILENCED))
        return false;

    PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
    uint32 const spellId = memberAI ? SaveSpellId(memberAI, row) : 0;
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || !member->HasSpell(spellId) || member->GetSpellHistory()->HasCooldown(spellId) ||
        !CanPaySave(member, info))
        return false;

    if (row.playerClass == CLASS_PALADIN &&
        (member->GetHealthPct() < ULDUAR_YOGG_SARON_SAVE_SACRIFICE_PCT || tank->HasAura(SPELL_DIVINE_SACRIFICE) ||
         YoggSaronBeaconStageSpot(member) || YoggSaronPaladinSacrificeHeld(memberAI)))
        return false;

    return member->IsWithinCombatRange(tank, info->GetMaxRange(true, member)) && member->IsWithinLOSInMap(tank);
}

bool MidCast(Player* member)
{
    return member->GetCurrentSpell(CURRENT_GENERIC_SPELL) || member->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
}

void ElectSaveCaster(YoggSaronEncounterState& state, YoggSaronEncounterState::TankSave& save, Group* group,
                     Player* tank, std::unordered_set<ObjectGuid> const& taken)
{
    uint32 const now = getMSTime();
    if (save.caster && getMSTimeDiff(save.electedMs, now) >= ULDUAR_YOGG_SARON_SAVE_PASS_AFTER_MS)
    {
        state.savesPassed[save.caster] = now;
        save.caster.Clear();
    }

    auto const passed = [&state, now](ObjectGuid guid)
    {
        auto const it = state.savesPassed.find(guid);
        return it != state.savesPassed.end() && getMSTimeDiff(it->second, now) < ULDUAR_YOGG_SARON_SAVE_PASSED_MS;
    };

    Player* pick = nullptr;
    uint8 pickSave = 0;
    auto pickRank = std::make_tuple(true, true, size_t(0), ObjectGuid::Empty);
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || taken.count(member->GetGUID()) || passed(member->GetGUID()))
            continue;

        for (size_t index = 0; index < std::size(RAID_SAVES); ++index)
        {
            if (member->getClass() != RAID_SAVES[index].playerClass || !CanGiveSave(member, RAID_SAVES[index], tank))
                continue;

            bool const kept = save.caster == member->GetGUID() && save.external == index;
            auto const rank = std::make_tuple(!kept, MidCast(member), index, member->GetGUID());
            if (!pick || rank < pickRank)
            {
                pick = member;
                pickSave = static_cast<uint8>(index);
                pickRank = rank;
            }
        }
    }

    if (!pick)
    {
        save.caster.Clear();
        return;
    }

    if (save.caster == pick->GetGUID() && save.external == pickSave)
        return;

    save.caster = pick->GetGUID();
    save.external = pickSave;
    save.electedMs = now;
}

int32 ManaCost(Player* caster, uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && info->PowerType == POWER_MANA ? info->CalcPowerCost(caster, info->GetSchoolMask()) : 0;
}
}

void YoggSaronTickTankSaves(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    uint32 const now = getMSTime();
    if (!group || !OnPlatform(bot) ||
        (state.saveScanMs && getMSTimeDiff(state.saveScanMs, now) < ULDUAR_YOGG_SARON_SAVE_SCAN_MS))
        return;

    state.saveScanMs = now;
    if (!YoggSaronSavesOwned(botAI))
    {
        state.tankSaves.clear();
        state.savesPassed.clear();
        return;
    }

    bool const underLine = UnderSaveLine(botAI);
    std::vector<TankRow> rows;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->GetMap() == bot->GetMap() && OnPlatform(member) && PlayerbotAI::IsTank(member))
            rows.push_back({member, YoggSaronSaveTurn::NeedOf(PileOf(member, underLine)), YoggSaronPileWeight(member)});
    }

    for (auto it = state.tankSaves.begin(); it != state.tankSaves.end();)
    {
        bool const kept = std::any_of(rows.begin(), rows.end(),
                                      [&it](TankRow const& row) { return row.tank->GetGUID() == it->first; });
        it = kept ? std::next(it) : state.tankSaves.erase(it);
    }

    std::sort(rows.begin(), rows.end(),
              [](TankRow const& left, TankRow const& right)
              {
                  return std::make_tuple(left.need != Need::Low, right.weight, left.tank->GetGUID()) <
                         std::make_tuple(right.need != Need::Low, left.weight, right.tank->GetGUID());
              });

    std::unordered_set<ObjectGuid> taken;
    for (TankRow const& row : rows)
    {
        YoggSaronEncounterState::TankSave& save = state.tankSaves[row.tank->GetGUID()];
        Cover cover = CoverOf(row.tank, save.bareSinceMs);
        if (row.need == Need::None || YoggSaronSaveTurn::RunningMs(cover))
            save.bareSinceMs = 0;
        else if (!save.bareSinceMs)
            save.bareSinceMs = now;

        bool const externalDue = YoggSaronSaveTurn::ExternalDue(row.need, cover, row.tank->GetHealthPct());
        if (externalDue)
            ElectSaveCaster(state, save, group, row.tank, taken);
        else
            save.caster.Clear();

        if (save.caster)
            taken.insert(save.caster);
    }
}

bool YoggSaronSavesOwned(PlayerbotAI* botAI)
{
    return YoggSaronInPhase3(botAI) && !YoggThorimKeeperActive(botAI);
}

bool YoggSaronDraggerSaveOpen(Player* member) { return YoggSaronPullsMark(member) && !RaidSaveMs(member); }

bool YoggSaronTankButtonsHeld(PlayerbotAI* botAI) { return ButtonsHeldOn(botAI, botAI->GetBot()); }

bool YoggSaronHoldsTankButton(PlayerbotAI* botAI, Player* tank, uint32 spellId)
{
    return PlayerbotAI::IsTank(tank) &&
           std::any_of(std::begin(TANK_BUTTONS), std::end(TANK_BUTTONS),
                       [spellId](TankButton const& row) { return row.spellId == spellId; }) &&
           ButtonsHeldOn(botAI, tank);
}

bool YoggSaronSaveManaShort(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return (bot->getClass() == CLASS_PRIEST || bot->getClass() == CLASS_PALADIN) && !PlayerbotAI::IsTank(bot) &&
           bot->GetPowerPct(POWER_MANA) <= ULDUAR_YOGG_SARON_SAVE_MANA_CHECK_PCT && YoggSaronSavesOwned(botAI);
}

bool YoggSaronOverdrawsSave(PlayerbotAI* botAI, uint32 spellId)
{
    Player* bot = botAI->GetBot();
    int32 const cost = ManaCost(bot, spellId);
    if (cost <= 0)
        return false;

    int32 held = 0;
    for (RaidSave const& row : RAID_SAVES)
    {
        uint32 const saveId = row.playerClass == bot->getClass() ? SaveSpellId(botAI, row) : 0;
        if (saveId && saveId != spellId && bot->HasSpell(saveId) && !bot->GetSpellHistory()->HasCooldown(saveId))
            held = std::max(held, ManaCost(bot, saveId));
    }

    return held > 0 && static_cast<int32>(bot->GetPower(POWER_MANA)) < cost + held;
}

std::vector<std::string> YoggSaronTankButtonNames()
{
    std::vector<std::string> names;
    for (TankButton const& row : TANK_BUTTONS)
        names.push_back(row.name);

    return names;
}

bool YoggSaronRaidSaveNode(std::string const& name)
{
    return std::find(std::begin(RAID_SAVE_NODES), std::end(RAID_SAVE_NODES), name) != std::end(RAID_SAVE_NODES);
}

std::vector<uint32> YoggSaronTankSaveButtons(PlayerbotAI* botAI)
{
    std::vector<uint32> ready;
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsTank(bot) || !OnPlatform(bot) || bot->getAttackers().empty() || !YoggSaronSavesOwned(botAI))
        return ready;

    Need const need = YoggSaronSaveTurn::NeedOf(PileOf(bot, UnderSaveLine(botAI)));
    if (need == Need::None || !YoggSaronSaveTurn::OwnDue(need, CoverOf(bot, 0)))
        return ready;

    for (TankButton const& row : TANK_BUTTONS)
        if (ButtonReady(bot, row) && botAI->CanCastSpell(row.spellId, bot))
            ready.push_back(row.spellId);

    return ready;
}

bool CastYoggSaronTankSave(PlayerbotAI* botAI, std::vector<uint32> const& spellIds)
{
    Player* bot = botAI->GetBot();
    for (uint32 const spellId : spellIds)
        if (botAI->CastSpell(spellId, bot))
            return true;

    return false;
}

Player* YoggSaronRaidSaveTarget(PlayerbotAI* botAI, char const*& spell)
{
    spell = nullptr;
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = bot->IsAlive() ? YoggSaronStateOf(bot) : nullptr;
    if (!state || state->tankSaves.empty() || !YoggSaronSavesOwned(botAI))
        return nullptr;

    for (auto const& [guid, save] : state->tankSaves)
    {
        if (save.caster != bot->GetGUID())
            continue;

        Player* tank = ObjectAccessor::GetPlayer(*bot, guid);
        if (!tank || tank->GetMap() != bot->GetMap() || !OnPlatform(tank))
            return nullptr;

        RaidSave const& row = RAID_SAVES[save.external];
        Need const need = YoggSaronSaveTurn::NeedOf(PileOf(tank, UnderSaveLine(botAI)));
        if (!YoggSaronSaveTurn::ExternalDue(need, CoverOf(tank, save.bareSinceMs), tank->GetHealthPct()) ||
            !botAI->CanCastSpell(SaveSpellId(botAI, row), tank))
            return nullptr;

        spell = row.name;
        return tank;
    }

    return nullptr;
}

bool CastYoggSaronRaidSave(PlayerbotAI* botAI, Player* tank, char const* spell)
{
    return botAI->CastSpell(spell, tank);
}

uint32 YoggSaronHumanSaveButton(PlayerbotAI* botAI, Player* human)
{
    if (!PlayerbotAI::IsTank(human) || !YoggSaronSavesOwned(botAI))
        return 0;

    Need const need = YoggSaronSaveTurn::NeedOf(PileOf(human, UnderSaveLine(botAI)));
    return need == Need::Line && YoggSaronSaveTurn::OwnDue(need, CoverOf(human, 0)) ? ReadyButton(human) : 0;
}
}
