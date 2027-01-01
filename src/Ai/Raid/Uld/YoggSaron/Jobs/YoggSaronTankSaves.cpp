/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronTankSaves.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "UldHardMode.h"
#include "YoggSaronAreaTaunt.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronSaveTurn.h"
#include "YoggSaronState.h"
#include "YoggSaronTanks.h"
#include <algorithm>
#include <limits>
#include <tuple>

namespace UldYoggSaron
{
namespace
{
using YoggSaronSaveTurn::Cover;
using YoggSaronSaveTurn::Need;
using YoggSaronSaveTurn::Pile;
using TankSave = YoggSaronEncounterState::TankSave;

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
    bool cutsDamage;
};

constexpr TankButton TANK_BUTTONS[] = {
    {CLASS_DRUID, "survival instincts", 61336, 61336, false},
    {CLASS_DRUID, "frenzied regeneration", 22842, 22842, false},
    {CLASS_WARRIOR, "shield wall", 871, 871, true},
    {CLASS_WARRIOR, "last stand", 12975, SPELL_LAST_STAND_AURA, false},
    {CLASS_PALADIN, "divine protection", SPELL_DIVINE_PROTECTION, SPELL_DIVINE_PROTECTION, true},
    {CLASS_DEATH_KNIGHT, "icebound fortitude", 48792, 48792, true},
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

constexpr std::string_view RAID_SAVE_NODES[] = {"pain suppression", "pain suppression on party",
                                                "guardian spirit on party"};

struct SaveCall
{
    Player* tank = nullptr;
    RaidSave const* save = nullptr;
};

bool OnPlatform(Player* player) { return player->IsAlive() && OnPlatformLevel(player); }

bool UnderSaveLine(Player* bot)
{
    Creature* yogg = LivingYogg(bot);
    return yogg && yogg->GetHealthPct() < ULDUAR_YOGG_SARON_SAVE_LINE_PCT;
}

bool ButtonReady(Player* tank, TankButton const& row)
{
    if (row.playerClass != tank->getClass() || !tank->HasSpell(row.spellId) ||
        tank->GetSpellHistory()->HasCooldown(row.spellId) ||
        (row.spellId == SPELL_DIVINE_PROTECTION &&
         (tank->HasAura(SPELL_FORBEARANCE) || tank->HasAura(SPELL_AVENGING_WRATH_MARKER))))
        return false;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(row.spellId);
    return info && info->CheckShapeshift(tank->GetShapeshiftForm()) == SPELL_CAST_OK && PowerCovers(tank, info);
}

uint32 ReadyButton(Player* tank)
{
    auto const ready =
        std::ranges::find_if(TANK_BUTTONS, [tank](TankButton const& row) { return ButtonReady(tank, row); });
    return ready != std::end(TANK_BUTTONS) ? ready->spellId : 0;
}

uint32 LeftMs(Player* tank, uint32 auraId)
{
    Aura const* aura = tank->GetAura(auraId);
    if (!aura)
        return 0;

    return aura->GetDuration() < 0 ? std::numeric_limits<uint32>::max() : static_cast<uint32>(aura->GetDuration());
}

Pile PileOf(Player* tank, bool underLine)
{
    Pile pile;
    pile.healthPct = tank->GetHealthPct();
    pile.healed = YoggSaronPileHealedOn(tank);
    pile.underLine = underLine;
    for (Unit* attacker : tank->getAttackers())
        if (attacker->GetVictim() == tank && attacker->IsAlive() && IsImmortalGuardian(attacker) &&
            attacker->IsWithinDistInMap(tank, ULDUAR_YOGG_SARON_SAVE_REACH))
        {
            ++pile.guardians;
            pile.full += attacker->GetHealthPct() >= ULDUAR_YOGG_SARON_SAVE_FULL_PCT;
        }

    return pile;
}

Need NeedOn(Player* tank, bool underLine) { return YoggSaronSaveTurn::NeedOf(PileOf(tank, underLine)); }

uint32 RaidSaveMs(Player* member)
{
    uint32 left = 0;
    for (RaidSave const& row : RAID_SAVES)
        left = std::max(left, LeftMs(member, row.auraId));

    return left;
}

uint32 OwnButtonMs(Player* tank, bool cutsDamage)
{
    uint32 left = 0;
    for (TankButton const& row : TANK_BUTTONS)
        if (row.cutsDamage == cutsDamage)
            left = std::max(left, LeftMs(tank, row.auraId));

    return left;
}

Cover CoverOf(Player* tank, uint32 bareSinceMs, bool underLine)
{
    Cover cover;
    cover.ownMs = OwnButtonMs(tank, true);
    cover.healthMs = OwnButtonMs(tank, false);
    cover.healthCovers = !underLine;
    cover.externalMs = std::max(RaidSaveMs(tank), YoggSaronAreaTauntStarting(tank) ? YoggSaronShoutTurn::RUN_MS : 0);
    cover.ownReady = ReadyButton(tank) != 0;
    cover.bareMs = bareSinceMs ? getMSTimeDiff(bareSinceMs, getMSTime()) : 0;
    return cover;
}

bool ButtonsHeldOn(Player* bot, Player* tank)
{
    if (!YoggSaronSavesOwned(bot))
        return false;

    bool const underLine = UnderSaveLine(bot);
    return YoggSaronSaveTurn::ButtonsHeld(PileOf(tank, underLine), CoverOf(tank, 0, underLine));
}

bool CanGiveSave(Player* member, RaidSave const& row, Player* tank)
{
    if (member->getClass() != row.playerClass || !IsYoggSaronBot(member) || member == tank ||
        member->GetMap() != tank->GetMap() || !OnPlatform(member) || PlayerbotAI::IsTank(member) ||
        YoggSaronHelpless(member) || !AiOf(member))
        return false;

    uint32 const spellId = SpellIdOf(member, row.name);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || !member->HasSpell(spellId) || member->GetSpellHistory()->HasCooldown(spellId) ||
        !PowerCovers(member, info))
        return false;

    if (row.playerClass == CLASS_PALADIN &&
        (member->GetHealthPct() < ULDUAR_YOGG_SARON_SAVE_SACRIFICE_PCT || tank->HasAura(SPELL_DIVINE_SACRIFICE) ||
         YoggSaronBeaconStageSpot(member) || YoggSaronPaladinSacrificeHeld(member)))
        return false;

    return member->IsWithinCombatRange(tank, info->GetMaxRange(true, member)) && member->IsWithinLOSInMap(tank);
}

void ElectSaveCaster(YoggSaronEncounterState& state, TankSave& save, Player* tank, GuidSet const& taken)
{
    uint32 const now = getMSTime();
    if (save.caster && getMSTimeDiff(save.electedMs, now) >= ULDUAR_YOGG_SARON_SAVE_PASS_AFTER_MS)
    {
        state.savesPassed[save.caster] = now;
        save.caster.Clear();
    }

    auto const passed = [&](ObjectGuid guid)
    {
        auto const pass = state.savesPassed.find(guid);
        return pass != state.savesPassed.end() && getMSTimeDiff(pass->second, now) < ULDUAR_YOGG_SARON_SAVE_PASSED_MS;
    };

    using Rank = std::tuple<bool, bool, uint8, ObjectGuid>;
    std::optional<Rank> best;
    for (Player* member : Raiders(tank))
    {
        ObjectGuid const guid = member->GetGUID();
        if (taken.count(guid) || passed(guid))
            continue;

        for (uint8 index = 0; index < std::size(RAID_SAVES); ++index)
        {
            if (!CanGiveSave(member, RAID_SAVES[index], tank))
                continue;

            bool const midCast =
                member->GetCurrentSpell(CURRENT_GENERIC_SPELL) || member->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
            Rank const rank{save.caster != guid || save.external != index, midCast, index, guid};
            if (!best || rank < *best)
                best = rank;
        }
    }

    if (!best)
    {
        save.caster.Clear();
        return;
    }

    auto const& [changed, midCast, index, guid] = *best;
    if (!changed)
        return;

    save.caster = guid;
    save.external = index;
    save.electedMs = now;
}

int32 ManaCost(Player* caster, uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && info->PowerType == POWER_MANA ? info->CalcPowerCost(caster, info->GetSchoolMask()) : 0;
}

std::vector<uint32> DueButtons(Player* bot)
{
    std::vector<uint32> ready;
    if (!PlayerbotAI::IsTank(bot) || !OnPlatform(bot) || bot->getAttackers().empty() || !YoggSaronSavesOwned(bot))
        return ready;

    bool const underLine = UnderSaveLine(bot);
    Need const need = NeedOn(bot, underLine);
    if (need == Need::None || !YoggSaronSaveTurn::OwnDue(need, CoverOf(bot, 0, underLine)))
        return ready;

    for (TankButton const& row : TANK_BUTTONS)
        if (ButtonReady(bot, row) && AiOf(bot)->CanCastSpell(row.spellId, bot))
            ready.push_back(row.spellId);

    return ready;
}

SaveCall CalledSave(Player* bot)
{
    YoggSaronEncounterState const* state = bot->IsAlive() ? YoggSaronStateOf(bot) : nullptr;
    if (!state || state->tankSaves.empty() || !YoggSaronSavesOwned(bot))
        return {};

    auto const call = std::ranges::find_if(
        state->tankSaves, [bot](auto const& entry) { return entry.second.caster == bot->GetGUID(); });
    if (call == state->tankSaves.end())
        return {};

    Player* tank = ObjectAccessor::GetPlayer(*bot, call->first);
    if (!tank || tank->GetMap() != bot->GetMap() || !OnPlatform(tank))
        return {};

    TankSave const& save = call->second;
    RaidSave const& row = RAID_SAVES[save.external];
    bool const underLine = UnderSaveLine(bot);
    Need const need = NeedOn(tank, underLine);
    if (!YoggSaronSaveTurn::ExternalDue(need, CoverOf(tank, save.bareSinceMs, underLine), tank->GetHealthPct()) ||
        !AiOf(bot)->CanCastSpell(SpellIdOf(bot, row.name), tank))
        return {};

    return {tank, &row};
}
}

uint32 YoggSaronTankCutMs(Player* tank) { return std::max(RaidSaveMs(tank), OwnButtonMs(tank, true)); }

void YoggSaronTickTankSaves(YoggSaronEncounterState& state, Player* bot)
{
    uint32 const now = getMSTime();
    if (!bot->GetGroup() || !OnPlatform(bot) ||
        (state.saveScanMs && getMSTimeDiff(state.saveScanMs, now) < ULDUAR_YOGG_SARON_SAVE_SCAN_MS))
        return;

    state.saveScanMs = now;
    if (!YoggSaronSavesOwned(bot))
    {
        state.tankSaves.clear();
        state.savesPassed.clear();
        return;
    }

    struct TankRow
    {
        Player* tank;
        Need need;
        uint32 weight;
    };

    bool const underLine = UnderSaveLine(bot);
    std::vector<TankRow> rows;
    for (Player* tank : LivingTanks(bot))
        if (OnPlatformLevel(tank))
            rows.push_back({tank, NeedOn(tank, underLine), YoggSaronPileWeight(tank)});

    std::erase_if(state.tankSaves,
                  [&rows](auto const& entry)
                  {
                      return std::ranges::none_of(rows, [&entry](TankRow const& row)
                                                  { return row.tank->GetGUID() == entry.first; });
                  });
    std::ranges::sort(rows, {},
                      [](TankRow const& row)
                      {
                          return std::make_tuple(row.need != Need::Low, -static_cast<int64>(row.weight),
                                                 row.tank->GetGUID().GetRawValue());
                      });

    GuidSet taken;
    for (TankRow const& row : rows)
    {
        TankSave& save = state.tankSaves[row.tank->GetGUID()];
        Cover const cover = CoverOf(row.tank, save.bareSinceMs, underLine);
        if (row.need == Need::None || YoggSaronSaveTurn::RunningMs(cover))
            save.bareSinceMs = 0;
        else if (!save.bareSinceMs)
            save.bareSinceMs = now;

        bool const externalDue = YoggSaronSaveTurn::ExternalDue(row.need, cover, row.tank->GetHealthPct());
        if (externalDue)
            ElectSaveCaster(state, save, row.tank, taken);
        else
            save.caster.Clear();

        if (save.caster)
            taken.insert(save.caster);
    }
}

bool YoggSaronSavesOwned(Player* bot) { return YoggSaronInPhase3(bot) && !YoggThorimKeeperActive(AiOf(bot)); }
bool YoggSaronDraggerSaveOpen(Player* member) { return YoggSaronPullsMark(member) && !RaidSaveMs(member); }
bool YoggSaronTankButtonsHeld(Player* bot) { return ButtonsHeldOn(bot, bot); }

bool YoggSaronHoldsTankButton(Player* bot, Player* tank, uint32 spellId)
{
    return PlayerbotAI::IsTank(tank) &&
           std::ranges::any_of(TANK_BUTTONS, [spellId](TankButton const& row) { return row.spellId == spellId; }) &&
           ButtonsHeldOn(bot, tank);
}

bool YoggSaronSaveManaShort(Player* bot)
{
    return (bot->getClass() == CLASS_PRIEST || bot->getClass() == CLASS_PALADIN) && !PlayerbotAI::IsTank(bot) &&
           bot->GetPowerPct(POWER_MANA) <= ULDUAR_YOGG_SARON_SAVE_MANA_CHECK_PCT && YoggSaronSavesOwned(bot);
}

bool YoggSaronOverdrawsSave(Player* bot, uint32 spellId)
{
    int32 const cost = ManaCost(bot, spellId);
    if (cost <= 0)
        return false;

    int32 held = 0;
    for (RaidSave const& row : RAID_SAVES)
    {
        uint32 const saveId = row.playerClass == bot->getClass() ? SpellIdOf(bot, row.name) : 0;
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

bool YoggSaronRaidSaveNode(std::string const& name) { return std::ranges::count(RAID_SAVE_NODES, name) != 0; }

uint32 YoggSaronHumanSaveButton(Player* bot, Player* human)
{
    if (!PlayerbotAI::IsTank(human) || !YoggSaronSavesOwned(bot))
        return 0;

    bool const underLine = UnderSaveLine(bot);
    bool const due = NeedOn(human, underLine) == Need::Line &&
                     YoggSaronSaveTurn::OwnDue(Need::Line, CoverOf(human, 0, underLine));
    return due ? ReadyButton(human) : 0;
}

bool TankSaveDue(Player* bot) { return !DueButtons(bot).empty(); }

bool PressTankSave(Player* bot)
{
    return std::ranges::any_of(DueButtons(bot),
                               [bot](uint32 spellId) { return AiOf(bot)->CastSpell(spellId, bot); });
}

bool RaidSaveDue(Player* bot) { return CalledSave(bot).tank != nullptr; }

bool CastRaidSave(Player* bot)
{
    SaveCall const call = CalledSave(bot);
    return call.tank && AiOf(bot)->CastSpell(call.save->name, call.tank);
}
}
