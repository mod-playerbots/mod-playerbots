/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */
#include "EoEEncounter_SpeedKill.h"
#include "CharmInfo.h"
#include "EncounterHelpers.h"
#include "EoEEncounter_Adds.h"
#include "EoESpeedKillState.h"
#include "GenericSpellActions.h"
#include "ObjectAccessor.h"
#include "Pet.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "RaidDifficulty.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include <algorithm>
#include <cmath>
#include <limits>

using namespace EncounterHelpers;

namespace EyeOfEternity
{
namespace
{
struct NoticeState
{
    uint32 lookedAt = 0;
    bool seen = false;
    uint8 answer = 0;
    uint32 since = 0;
    bool told = false;
    uint8 toldAnswer = 0;
    bool banishRefused = false;
};

struct MissingText
{
    uint8 bit;
    char const* textKey;
    char const* text;
};

constexpr MissingText MISSING_TEXTS[] = {
    {MISSING_KNIGHT, "eoe_speed_kill_need_knight", "a living Death Knight bot that isn't the main tank"},
    {MISSING_ONE_WARLOCK, "eoe_speed_kill_need_warlock", "one more living Warlock bot"},
    {MISSING_TWO_WARLOCKS, "eoe_speed_kill_need_warlocks", "two living Warlock bots"},
    {MISSING_BANISH, "eoe_speed_kill_need_banish", "a server where Banish works on Power Sparks"},
};

struct BurstCooldown
{
    char const* name;
    bool needsMalygos = false;
    bool fromItem = false;
};

RaidInstanceState<SpeedKill> speedKills;
RaidInstanceState<NoticeState> speedKillNotices;

template <class Describe>
std::string JoinMissing(uint8 missing, char const* gap, Describe const& describe)
{
    std::string list;
    for (MissingText const& text : MISSING_TEXTS)
        if (missing & text.bit)
            list += (list.empty() ? "" : gap) + describe(text);
    return list;
}

uint8 MissingRaid(std::size_t knights, std::size_t warlocks)
{
    uint8 const missing = knights ? 0 : MISSING_KNIGHT;
    if (warlocks >= SPEED_KILL_MIN_WARLOCKS)
        return missing;
    return missing | (warlocks + 1 == SPEED_KILL_MIN_WARLOCKS ? MISSING_ONE_WARLOCK : MISSING_TWO_WARLOCKS);
}

bool IsSpeedKillKnight(Player* member, ObjectGuid mainTank)
{
    return member->IsClass(CLASS_DEATH_KNIGHT) && member->HasSpell(SPELL_DEATH_GRIP) &&
           member->GetGUID() != mainTank;
}

bool IsSpeedKillWarlock(Player* member) { return member->IsClass(CLASS_WARLOCK) && BanishSpell(member); }

void UpdateRoster(Player* bot, SpeedKill& kill, uint32 now)
{
    if (kill.rosterAt && getMSTimeDiff(kill.rosterAt, now) < SPEED_KILL_ROSTER_MS)
        return;

    kill.rosterAt = now;
    kill.knights.clear();
    kill.warlocks.clear();
    kill.helpers.clear();

    std::vector<ObjectGuid> tankKnights;
    ObjectGuid const mainTank = PlayerbotAI::GetMainTankGuid(bot->GetGroup());
    for (Player* member : LivingRaiders(bot))
    {
        if (!GET_PLAYERBOT_AI(member))
            continue;

        if (IsSpeedKillKnight(member, mainTank))
            (PlayerbotAI::IsTank(member) ? tankKnights : kill.knights).push_back(member->GetGUID());
        else if (IsSpeedKillWarlock(member))
            kill.warlocks.push_back(member->GetGUID());
        else if (member->IsClass(CLASS_MAGE) || (member->IsClass(CLASS_PALADIN) && !PlayerbotAI::IsTank(member)))
            kill.helpers.push_back(member->GetGUID());
    }

    if (kill.knights.empty())
        kill.knights = tankKnights;
}

bool HasRaid(SpeedKill& kill, uint32 now)
{
    if (kill.releasedAt)
        return true;

    uint8 missing = MissingRaid(kill.knights.size(), kill.warlocks.size());
    if (!missing)
        kill.shortSince = 0;
    else
    {
        if (!kill.shortSince)
            kill.shortSince = now;
        if (!kill.landedAt)
            return false;
        if (getMSTimeDiff(kill.shortSince, now) < SPEED_KILL_SHORTAGE_MS)
            return true;
    }

    if (kill.banishRefused)
        missing |= MISSING_BANISH;
    if (!missing)
        return true;

    kill.fellBack = true;
    kill.missing = missing;
    kill.orders.clear();
    return false;
}

void PickScionShooters(Player* bot, SpeedKill& kill)
{
    bool second = false;
    for (Player* member : LivingRaiders(bot))
    {
        if (!PlayerbotAI::IsRangedDps(member))
            continue;

        if (second)
            kill.scionFirst.push_back(member->GetGUID());
        second = !second;
    }
}

void UpdateClock(Player* bot, SpeedKill& kill, Unit* boss, uint32 now)
{
    bool const pacified = boss->HasUnitFlag(UNIT_FLAG_PACIFIED);
    bool const untouchable = boss->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
    float const health = boss->GetHealthPct();

    if (!kill.landedAt)
    {
        if (!pacified && !untouchable)
        {
            kill.landedAt = now;
            kill.nextVortexAt = now + MALYGOS_FIRST_VORTEX_MS;
        }
        return;
    }

    if (untouchable)
    {
        kill.over = true;
        if (kill.burnAt)
        {
            kill.addsAt = now;
            PickScionShooters(bot, kill);
        }
        return;
    }

    if (kill.vortex && !pacified)
    {
        kill.vortex = false;
        ++kill.landings;
        kill.nextVortexAt = now + MALYGOS_VORTEX_INTERVAL_MS;
    }
    else if (!kill.vortex && !kill.halfAt && pacified && health >= MALYGOS_PHASE_2_HEALTH_PCT)
    {
        kill.vortex = true;
        kill.nextVortexAt = now;
        kill.waitedVortex = kill.holdAt && getMSTimeDiff(kill.holdAt, now) >= SPEED_KILL_WAITED_VORTEX_MS;
    }

    if (!kill.holdAt && health <= SPEED_KILL_STOP_HEALTH_PCT)
        kill.holdAt = now;
    if (kill.holdAt && health <= SPEED_KILL_TANK_STOP_HEALTH_PCT)
        kill.tankHeld = true;

    if (!kill.halfAt && !kill.vortex && health < MALYGOS_PHASE_2_HEALTH_PCT)
        kill.halfAt = now;
}

void Refresh(Player* bot, SpeedKill& kill, uint32 now)
{
    Unit* boss = GetMalygos(bot);
    if (!boss || !boss->IsInCombat())
    {
        if (kill.engaged)
        {
            kill = SpeedKill();
            kill.refreshedAt = now;
        }
        return;
    }

    kill.engaged = true;
    kill.runs = false;
    if (kill.over || kill.fellBack)
        return;

    UpdateClock(bot, kill, boss, now);
    if (kill.over)
        return;

    UpdateRoster(bot, kill, now);
    if (!HasRaid(kill, now))
        return;

    kill.runs = true;
    if (kill.landedAt)
        PlanSparks(bot, kill, boss, now);
}

bool SpeedKillChosen(Player* bot)
{
    return sPlayerbotAIConfig.MalygosSpeedKill && bot->GetMapId() == EOE_MAP_ID && bot->GetInstanceId() &&
           IsRaid25Man(bot);
}

SpeedKill* AddsAfterBurn(Player* bot)
{
    SpeedKill* kill = ViewOf(bot).burned;
    return kill && getMSTimeDiff(kill->addsAt, getMSTime()) < SPEED_KILL_ADDS_OPEN_MS ? kill : nullptr;
}

AddsHold FollowAdds(Player* bot, bool following)
{
    std::vector<Unit*> const& lords = CreaturesOf(bot, NPC_NEXUS_LORD);
    std::vector<Unit*> const& scions = CreaturesOf(bot, NPC_SCION_OF_ETERNITY);
    float const reach = sPlayerbotAIConfig.SpellDistance - (following ? SPEED_KILL_ADDS_REACH_MARGIN : 0.0f);
    auto const inReach = [bot, reach](Unit* add) { return bot->IsWithinCombatRange(add, reach); };
    auto const apart = [bot](Unit* unit) { return bot->GetExactDist(unit); };
    Unit* add = Lowest(scions.empty() ? lords : scions, [](Unit*) { return true; }, apart);
    if (!add || std::ranges::any_of(scions, inReach) || std::ranges::any_of(lords, inReach))
        return {AddsStep::Stand, {}};

    Point const& center = MALYGOS_CENTER_POSITION;
    float const share = SPEED_KILL_ADDS_RING / std::max(SPEED_KILL_ADDS_RING, Distance(center, At(add)));
    return {AddsStep::Follow,
            {center.x + (add->GetPositionX() - center.x) * share, center.y + (add->GetPositionY() - center.y) * share}};
}

bool IsSpared(SpeedKill const& kill, SparkTrack const& track)
{
    return track.held || !(kill.releasedAt || track.doomed || track.stray);
}

bool IsSparkSpared(SpeedKill const& kill, Unit* spark)
{
    auto const found = kill.sparks.find(spark->GetGUID());
    return found == kill.sparks.end() ? !kill.releasedAt : IsSpared(kill, found->second);
}

std::vector<BurstCooldown> const& BurstCooldowns(Player* bot)
{
    static std::array<std::vector<BurstCooldown>, MAX_CLASSES> const table = []
    {
        std::array<std::vector<BurstCooldown>, MAX_CLASSES> lists;
        lists[CLASS_WARRIOR] = {{"death wish"}, {"recklessness"}};
        lists[CLASS_PALADIN] = {{"avenging wrath"}};
        lists[CLASS_HUNTER] = {{"rapid fire"}, {"bestial wrath", true}, {"kill command", true}, {"readiness"}};
        lists[CLASS_ROGUE] = {{"blade flurry"}, {"adrenaline rush"}, {"cold blood"}};
        lists[CLASS_PRIEST] = {{"power infusion"}};
        lists[CLASS_DEATH_KNIGHT] = {{"hysteria"}, {"unbreakable armor"}, {"empower rune weapon"},
                                     {"dancing rune weapon", true}, {"summon gargoyle", true}};
        lists[CLASS_SHAMAN] = {{"elemental mastery"}};
        // Presence of Mind first, it can't be cast while Arcane Power is up
        lists[CLASS_MAGE] = {{"presence of mind"}, {"arcane power"}, {"icy veins"}, {"combustion"},
                             {"mirror image", true}};
        lists[CLASS_WARLOCK] = {{"metamorphosis"}};
        lists[CLASS_DRUID] = {{"berserk"}, {"starfall", true}};
        for (std::vector<BurstCooldown>& list : lists)
            list.insert(list.end(), {{"berserking"}, {"blood fury"}, {"use trinket", false, true},
                                     {"use tinker", false, true}, {"offensive potion", false, true}});
        return lists;
    }();
    return table[bot->getClass()];
}

uint32 OnUseCooldownMs(Player* bot, ItemTemplate const* proto)
{
    uint32 longest = 0;
    for (auto const& spell : proto->Spells)
    {
        if (spell.SpellId <= 0 || spell.SpellTrigger != ITEM_SPELLTRIGGER_ON_USE)
            continue;

        int32 ms = std::max(spell.SpellCooldown, spell.SpellCategoryCooldown);
        if (ms < 0)
            ms = SpellCooldownMs(bot, static_cast<uint32>(spell.SpellId));
        longest = std::max(longest, static_cast<uint32>(std::max(0, ms)));
    }
    return longest;
}

uint32 CooldownMs(Player* bot, std::string const& action)
{
    constexpr uint32 NEVER_SHORT = std::numeric_limits<uint32>::max();
    if (action == "offensive potion")
        return NEVER_SHORT;

    if (action == "use trinket")
    {
        uint32 longest = 0;
        for (EquipmentSlots const slot : {EQUIPMENT_SLOT_TRINKET1, EQUIPMENT_SLOT_TRINKET2})
            if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                longest = std::max(longest, OnUseCooldownMs(bot, item->GetTemplate()));
        return longest;
    }

    uint32 const spellId = SpellIdOf(bot, action.c_str());
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info)
        return 0;
    return info->IsCooldownStartedOnEvent() ? NEVER_SHORT
                                            : static_cast<uint32>(std::max(0, SpellCooldownMs(bot, spellId)));
}

ActionFacts ReadFacts(Player* bot, Action* action)
{
    static std::set<std::string> const summons = {"feral spirit", "fire elemental totem"};
    static std::set<std::string> const cooldowns = {"dancing rune weapon", "unbreakable armor", "shattering throw"};
    static std::set<std::string> const controls = {"death grip", "chains of ice", "banish", "frost nova",
                                                   "hammer of justice"};
    ActionFacts facts;
    facts.name = action->getName();
    facts.summon = summons.count(facts.name) != 0;
    facts.cooldown = IsDpsCooldownAction(bot, action) || facts.name == "power infusion" ||
                     (cooldowns.count(facts.name) && PlayerbotAI::IsDps(bot));
    facts.control = controls.count(facts.name) != 0;
    facts.cast = dynamic_cast<CastSpellAction*>(action);
    return facts;
}

bool OwesDuty(Player* bot, SpeedKill const& kill, SpellInfo const* info)
{
    auto const found = kill.orders.find(bot->GetGUID());
    bool const ordered = found != kill.orders.end();
    int32 const left = ordered ? std::max(0, Until(found->second.at, getMSTime())) : 0;
    uint32 const busyMs = ordered ? std::max(info->CalcCastTime(bot), info->StartRecoveryTime) : 0;
    if (busyMs && left < static_cast<int32>(busyMs + SPEED_KILL_CAST_MARGIN_MS))
        return true;

    if (!bot->IsClass(CLASS_DEATH_KNIGHT) || info->PowerType != POWER_RUNE || !info->RuneCostID)
        return false;

    bool const collects = kill.landedAt && !kill.releasedAt && IsListed(kill.knights, bot);
    if (!collects && (!ordered || left >= static_cast<int32>(SPEED_KILL_RUNE_LEAD_MS)))
        return false;

    SpellRuneCostEntry const* cost = sSpellRuneCostStore.LookupEntry(info->RuneCostID);
    if (!cost || !cost->RuneCost[RUNE_FROST])
        return false;

    uint8 ready = 0;
    for (uint8 i = 0; i < MAX_RUNES; ++i)
    {
        RuneType const rune = bot->GetCurrentRune(i);
        if ((rune == RUNE_FROST || rune == RUNE_DEATH) && !bot->GetRuneCooldown(i))
            ++ready;
    }
    return ready <= cost->RuneCost[RUNE_FROST];
}

bool ShieldsSparks(Player* bot, SpeedKill const& kill)
{
    return Once(ViewOf(bot).shieldsSparks,
                [&kill]
                {
                    return !kill.releasedAt &&
                           std::ranges::any_of(kill.sparks,
                                               [](auto const& entry)
                                               {
                                                   SparkTrack const& track = entry.second;
                                                   return !track.dead && !track.gone && !track.held && !track.doomed &&
                                                          !track.stray && track.spotDist <= SPEED_KILL_SPLASH_REACH;
                                               });
                });
}

uint8 MissingOnRoster(Player* bot)
{
    std::size_t knights = 0;
    std::size_t warlocks = 0;
    ObjectGuid const mainTank = PlayerbotAI::GetMainTankGuid(bot->GetGroup());
    for (Player* member : Raiders(bot))
    {
        if (!GET_PLAYERBOT_AI(member))
            continue;

        bool const here = member->IsInMap(bot);
        if (here ? IsSpeedKillKnight(member, mainTank)
                 : member->IsClass(CLASS_DEATH_KNIGHT) && member->GetGUID() != mainTank)
            ++knights;
        else if (here ? IsSpeedKillWarlock(member) : member->IsClass(CLASS_WARLOCK))
            ++warlocks;
    }
    return MissingRaid(knights, warlocks);
}

bool StunsSparks(uint32 spellId)
{
    uint32 const first = sSpellMgr->GetFirstSpellInChain(spellId);
    return first == SPELL_FELGUARD_INTERCEPT_RANK_1 || first == SPELL_GHOUL_GNAW || first == SPELL_HUNTER_PET_CHARGE ||
           first == SPELL_HUNTER_PET_SWOOP;
}

void AllowStuns(Unit* controlled, PetStuns& stuns, bool allow)
{
    CharmInfo* charmInfo = controlled->GetCharmInfo();
    Pet* pet = controlled->ToPet();
    bool const guards = !pet && charmInfo && controlled->HasUnitTypeMask(UNIT_MASK_CONTROLLABLE_GUARDIAN);
    std::size_t const known = pet ? pet->m_spells.size() : guards ? MAX_SPELL_CHARM : 0;
    if (stuns.known != known)
    {
        stuns = {known, {}};
        auto const add = [&stuns](uint32 spellId)
        {
            if (StunsSparks(spellId))
                stuns.spells.push_back(spellId);
        };
        if (pet)
            for (auto const& entry : pet->m_spells)
                add(entry.first);
        for (uint8 i = 0; guards && i < MAX_SPELL_CHARM; ++i)
            add(charmInfo->GetCharmSpell(i)->GetAction());
    }

    for (uint32 const spellId : stuns.spells)
    {
        SpellInfo const* info = pet && !pet->HasSpell(spellId) ? nullptr : sSpellMgr->GetSpellInfo(spellId);
        if (!info)
            continue;

        if (pet)
            pet->ToggleAutocast(info, allow);
        else
            charmInfo->ToggleCreatureAutocast(info, allow);
        if (charmInfo)
            charmInfo->SetSpellAutocast(info, allow);
    }
}

void AllowPetStuns(Player* bot, bool allow)
{
    if (IsSelfBot(bot))
        return;

    MalygosMemory& memory = MemoryOf(bot);
    std::unordered_map<ObjectGuid, PetStuns>& stuns = memory.petStuns;
    if (stuns.size() == bot->m_Controlled.size() && memory.petStunsAllowed == allow && memory.petStunsAtMs &&
        GetMSTimeDiffToNow(memory.petStunsAtMs) < SPEED_KILL_PET_STUNS_MS)
        return;

    memory.petStunsAllowed = allow;
    memory.petStunsAtMs = getMSTime();
    if (stuns.size() > bot->m_Controlled.size())
        stuns.clear();

    for (Unit* controlled : bot->m_Controlled)
        AllowStuns(controlled, stuns[controlled->GetGUID()], allow);
}

std::string Text(char const* key, char const* text, std::map<std::string, std::string> const& values = {})
{
    return PlayerbotTextMgr::instance().GetBotTextOrDefault(key, text, values);
}

std::string NoticeText(uint8 answer, bool engaged)
{
    if (!answer)
        return Text("eoe_speed_kill_ready", "Malygos speed kill: we have everyone we need now, so we'll do it.");

    std::map<std::string, std::string> const missing = {
        {"%missing",
         JoinMissing(answer, ", ", [](MissingText const& text) { return Text(text.textKey, text.text); })}};
    return engaged ? Text("eoe_speed_kill_fallback",
                          "Malygos speed kill is off for this pull, we play the normal Phase 1. Missing: %missing.",
                          missing)
                   : Text("eoe_speed_kill_missing",
                          "Malygos speed kill is on, but we can't do it and will play the normal Phase 1. "
                          "Missing: %missing.",
                          missing);
}

void TellRealPlayers(Player* bot, uint32 now)
{
    SpeedKill const& kill = speedKills.For(bot->GetInstanceId());
    if ((kill.engaged && !kill.fellBack) || !IsMechanicTrackerBot(bot, EOE_MAP_ID) || !GetMalygos(bot))
        return;

    NoticeState& notice = speedKillNotices.For(bot->GetInstanceId());
    if (notice.lookedAt && getMSTimeDiff(notice.lookedAt, now) < SPEED_KILL_NOTICE_LOOK_MS)
        return;

    notice.lookedAt = now;
    if (kill.engaged && (kill.missing & MISSING_BANISH))
        notice.banishRefused = true;
    uint8 const answer =
        kill.engaged ? kill.missing : MissingOnRoster(bot) | (notice.banishRefused ? MISSING_BANISH : 0);
    if (!notice.seen || notice.answer != answer)
    {
        notice.seen = true;
        notice.answer = answer;
        notice.since = now;
    }

    if (notice.told ? notice.toldAnswer == answer : !answer)
        return;
    if (!kill.engaged && getMSTimeDiff(notice.since, now) < SPEED_KILL_NOTICE_STABLE_MS)
        return;
    if (AiOf(bot)->GetRealPlayersInGroup().empty() || !AiOf(bot)->SayToRaid(NoticeText(answer, kill.engaged)))
        return;

    notice.told = true;
    notice.toldAnswer = answer;
}

char const* LustToCast(Player* bot)
{
    if (!bot->IsClass(CLASS_SHAMAN) || !SpeedKillReleased(bot) || !bot->IsAlive() || bot->GetVehicle() ||
        bot->HasAura(SPELL_LUST_SATED) || bot->HasAura(SPELL_LUST_EXHAUSTION))
        return nullptr;

    for (char const* lust : {"heroism", "bloodlust"})
        if (AiOf(bot)->CanCastSpell(lust, bot))
            return lust;

    return nullptr;
}

bool BurstOpen(Player* bot)
{
    return SpeedKillReleased(bot) && bot->IsAlive() && !bot->GetVehicle() && IsRaidDpsBot(bot) &&
           (ViewOf(bot).speedKill->burnAt || !PlayerbotAI::IsRanged(bot));
}
}

SpeedKill* FindSpeedKill(Player* bot) { return speedKills.Find(bot->GetInstanceId()); }

SpeedKill* RunningSpeedKill(Player* bot)
{
    if (!SpeedKillChosen(bot))
        return nullptr;

    SpeedKill& kill = speedKills.For(bot->GetInstanceId());
    uint32 const now = getMSTime();
    if (!kill.refreshedAt || getMSTimeDiff(kill.refreshedAt, now) >= SPEED_KILL_PLAN_MS)
    {
        kill.refreshedAt = now;
        Refresh(bot, kill, now);
    }
    return kill.runs ? &kill : nullptr;
}

SpeedKill* BurnedSpeedKill(Player* bot)
{
    SpeedKill* kill = SpeedKillChosen(bot) ? FindSpeedKill(bot) : nullptr;
    return kill && !kill->runs && kill->addsAt ? kill : nullptr;
}

Places const& PlacesOf(Player* bot)
{
    Point const landing = P1LayoutOf(bot).tank;
    Places& places = speedKills.For(bot->GetInstanceId()).places;
    if (places.landing.x == landing.x && places.landing.y == landing.y)
        return places;

    places.landing = landing;
    places.bearing = Bearing(MALYGOS_CENTER_POSITION, landing) + static_cast<float>(M_PI + M_PI_4);
    places.tank = MalygosP1Spot(places.bearing, SPEED_KILL_TANK_OFFSET);
    places.pool = MalygosP1Spot(places.bearing, SPEED_KILL_POOL_OFFSET);
    places.knight = MalygosP1Spot(places.bearing, SPEED_KILL_KNIGHT_OFFSET);
    places.healer = MalygosP1Spot(places.bearing, SPEED_KILL_HEALER_OFFSET);
    places.hunter = MalygosP1Spot(places.bearing, SPEED_KILL_HUNTER_OFFSET);
    places.flank = MalygosP1Spot(places.bearing, 0.0f, SPEED_KILL_FLANK_LATERAL);
    return places;
}

int32 Until(uint32 at, uint32 now) { return static_cast<int32>(at - now); }

bool IsListed(std::vector<ObjectGuid> const& guids, Player* bot)
{
    return std::find(guids.begin(), guids.end(), bot->GetGUID()) != guids.end();
}

Player* ActingMember(Player* bot, ObjectGuid const& guid)
{
    Player* member = guid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, guid);
    return member && member->IsAlive() && !member->GetVehicle() && !IsBreathCarrier(member) ? member : nullptr;
}

bool SpeedKillNoticeOpen(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return SpeedKillChosen(bot) && bot->GetExactDist2d(MALYGOS_CENTER_POSITION.x, MALYGOS_CENTER_POSITION.y) <=
                                       SPEED_KILL_NOTICE_RADIUS;
}

void TickSpeedKill(Player* bot)
{
    if (!SpeedKillChosen(bot))
        return;

    uint32 const now = getMSTime();
    TellRealPlayers(bot, now);
    AllowPetStuns(bot, !SpeedKillHoldsPetStuns(bot));
    SpeedKill* kill = ViewOf(bot).speedKill;
    if (!kill)
        return;

    KeepPulsing(bot, *kill, now);

    Unit* boss = BossOf(bot);
    if (SpeedKillHoldsFire(bot))
    {
        if (std::ranges::any_of(bot->m_Controlled,
                                [boss](Unit* controlled) { return controlled->GetVictim() == boss; }))
            CallBackPets(bot);
    }
    else if (kill->burnAt && boss && PlayerbotAI::IsDps(bot) && bot->GetGuardianPet())
        CommandPetAttack(AiOf(bot), boss);
}

void EndSpeedKill(Player* bot)
{
    if (!bot->GetInstanceId())
        return;

    if (SpeedKill* kill = FindSpeedKill(bot))
        *kill = SpeedKill();
    if (!SpeedKillChosen(bot))
        return;

    for (Player* member : Raiders(bot))
        if (IsDutyBot(member) && member->IsInMap(bot))
            AllowPetStuns(member, true);
}

bool SpeedKillReleased(Player* bot)
{
    SpeedKill const* kill = ViewOf(bot).speedKill;
    return kill && kill->releasedAt;
}

bool SpeedKillOpens(Player* bot)
{
    SpeedKill const* kill = ViewOf(bot).speedKill;
    return kill && kill->landedAt && getMSTimeDiff(kill->landedAt, getMSTime()) < SPEED_KILL_OPENING_MS;
}

bool SpeedKillHoldsPetStuns(Player* bot)
{
    SpeedKill const* kill = ViewOf(bot).speedKill;
    return kill && !kill->burnAt && !IsSelfBot(bot);
}

bool SpeedKillHoldsFire(Player* bot)
{
    SpeedKill const* kill = ViewOf(bot).speedKill;
    return kill && kill->holdAt && !kill->burnAt && (kill->tankHeld || !AggroOf(bot).mainTank);
}

bool SpeedKillStandsStill(Player* bot)
{
    SpeedKill const* kill = ViewOf(bot).speedKill;
    if (!kill)
        return false;

    auto const order = kill->orders.find(bot->GetGUID());
    if (order == kill->orders.end() || order->second.job != Job::Banish ||
        Until(order->second.at, getMSTime()) > static_cast<int32>(SPEED_KILL_STAND_LEAD_MS))
        return false;

    Unit* spark = ObjectAccessor::GetUnit(*bot, order->second.spark);
    return spark && IsInSpellReach(bot, spark, BanishSpell(bot));
}

MalygosP1Hold SpeedKillHold(Player* bot, SpeedKill const& kill, bool intro)
{
    Places const& places = PlacesOf(bot);
    MalygosAggro const& aggro = AggroOf(bot);
    bool const burning = kill.burnAt != 0;
    bool const knight = IsListed(kill.knights, bot);
    auto const order = kill.orders.find(bot->GetGUID());
    bool const forward = order != kill.orders.end() && order->second.forward;
    MalygosP1Hold const duty = {forward ? order->second.stand : places.knight, SPEED_KILL_KNIGHT_TOLERANCE,
                                forward ? MalygosP1Job::Forward : MalygosP1Job::Grip};

    if (aggro.mainTank)
        return {places.tank, SPEED_KILL_TANK_TOLERANCE, MalygosP1Job::Tank};
    if (!intro && IsBreathCarrier(bot))
        return {places.flank, MALYGOS_FLANK_TOLERANCE, MalygosP1Job::Breath};
    if (!intro && aggro.victim && !burning)
        return {places.flank, MALYGOS_FLANK_TOLERANCE, MalygosP1Job::Aggro};
    if (knight && !burning)
        return duty;
    if (!knight && PlayerbotAI::IsTank(bot))
        return {places.flank, MALYGOS_FLANK_TOLERANCE, MalygosP1Job::Flank};
    if (PlayerbotAI::IsHeal(bot))
        return {places.healer, SPEED_KILL_HEALER_TOLERANCE, MalygosP1Job::Stack};
    if (!kill.halfAt && bot->IsClass(CLASS_HUNTER) && PlayerbotAI::IsRangedDps(bot))
        return {places.hunter, SPEED_KILL_HEALER_TOLERANCE, MalygosP1Job::Hunter};
    if (forward)
        return duty;

    Point pool = burning ? kill.burnSpot : places.pool;
    Unit* boss = BossOf(bot);
    float const bossDist = boss ? boss->GetExactDist2d(pool.x, pool.y) : 0.0f;
    bool const swings = !intro && !PlayerbotAI::IsRanged(bot) && (burning ? !kill.halfAt : !kill.holdAt);
    if (swings && bossDist > SPEED_KILL_MELEE_DISTANCE)
    {
        float const furthest = burning ? SPEED_KILL_MELEE_BURN_SLIDE : SPEED_KILL_MELEE_SLIDE;
        float const slide = std::min(bossDist - SPEED_KILL_MELEE_DISTANCE, furthest) / bossDist;
        pool.x += (boss->GetPositionX() - pool.x) * slide;
        pool.y += (boss->GetPositionY() - pool.y) * slide;
    }
    return {pool, SPEED_KILL_POOL_TOLERANCE, MalygosP1Job::Pool};
}

Unit* SpeedKillSpark(Player* bot, SpeedKill const& kill, Unit* current)
{
    if (kill.burnAt && (kill.halfAt || getMSTimeDiff(kill.burnAt, getMSTime()) < SPEED_KILL_BURN_LONG_MS))
        return nullptr;

    std::vector<Unit*> sparks;
    for (auto const& [guid, track] : kill.sparks)
    {
        bool const open = !track.dead && !track.gone && !IsSpared(kill, track);
        Unit* spark = open ? ObjectAccessor::GetUnit(*bot, guid) : nullptr;
        if (!spark || !IsLivePowerSpark(spark) || !SparkInReach(bot, spark, current))
            continue;
        if (spark == current)
            return spark;
        sparks.push_back(spark);
    }
    return sparks.empty() ? nullptr : sparks[bot->GetGUID().GetCounter() % sparks.size()];
}

bool IsLeftBanished(Unit* spark) { return sPlayerbotAIConfig.MalygosSpeedKill && IsHeldByBanish(spark); }

std::optional<AddsHold> SpeedKillAddsHold(Player* bot, bool following)
{
    SpeedKill const* kill = AddsAfterBurn(bot);
    if (!kill)
        return std::nullopt;

    if (PlayerbotAI::IsHeal(bot))
    {
        if (IsSafelySheltered(bot) || !OpenBubbles(bot).empty())
            return std::nullopt;

        return AddsHold{AddsStep::Hold, PlacesOf(bot).healer};
    }

    if (!PlayerbotAI::IsRangedDps(bot))
        return std::nullopt;

    if (!SpeedKillStaysUnsheltered(bot) && !OpenBubbles(bot).empty())
        return std::nullopt;

    float const away = bot->GetExactDist2d(kill->burnSpot.x, kill->burnSpot.y);
    uint32 const walkMs = away > SPEED_KILL_ADDS_TOLERANCE
                              ? static_cast<uint32>(away / SPEED_KILL_RUN_SPEED * IN_MILLISECONDS)
                              : 0;
    bool const pools = CountPools(bot, kill->burnSpot, walkMs + SPEED_KILL_ADDS_POOL_LEFT_MS) != 0;
    return pools ? AddsHold{AddsStep::Hold, kill->burnSpot} : FollowAdds(bot, following);
}

bool SpeedKillStaysUnsheltered(Player* bot)
{
    SpeedKill* kill = AddsAfterBurn(bot);
    if (!kill || bot->GetVehicle() || !PlayerbotAI::IsRangedDps(bot))
        return false;

    ObjectGuid const guid = bot->GetGUID();
    bool const low = bot->GetHealthPct() <
                     (kill->sheltered.count(guid) ? SPEED_KILL_UNSHELTER_HEALTH_PCT : SPEED_KILL_SHELTER_HEALTH_PCT);
    if (low)
        kill->sheltered.insert(guid);
    else
        kill->sheltered.erase(guid);
    return !low;
}

bool SpeedKillAllowsBubble(Player* bot, Unit* bubble)
{
    SpeedKill const* kill = PlayerbotAI::IsHeal(bot) ? AddsAfterBurn(bot) : nullptr;
    return !kill || bubble->GetExactDist2d(kill->burnSpot.x, kill->burnSpot.y) <= SPEED_KILL_HEALER_BUBBLE_REACH;
}

bool SpeedKillTakesScionFirst(Player* bot)
{
    SpeedKill const* kill = AddsAfterBurn(bot);
    return kill && IsListed(kill->scionFirst, bot);
}

bool SpeedKillFinishes(Player* bot)
{
    SpeedKill* kill = ViewOf(bot).burned;
    Unit* boss = kill ? BossOf(bot) : nullptr;
    if (!boss)
        return false;

    if (!kill->finishes && !boss->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
        kill->finishes = boss->GetHealthPct() <= SPEED_KILL_FINISH_HEALTH_PCT;
    return kill->finishes.value_or(false);
}

bool OwesBurst(Player* bot) { return BurstOpen(bot) || LustToCast(bot); }

bool PressBurst(Player* bot)
{
    PlayerbotAI* botAI = AiOf(bot);
    if (char const* lust = LustToCast(bot))
        botAI->CastSpell(lust, bot);

    if (!BurstOpen(bot))
        return false;

    uint32 const now = getMSTime();
    bool const onMalygos = CurrentTargetOf(bot) == BossOf(bot);
    std::map<std::string, uint32>& triedMs = MemoryOf(bot).burstTriedMs;
    for (BurstCooldown const& cooldown : BurstCooldowns(bot))
    {
        if (cooldown.needsMalygos && !onMalygos)
            continue;

        uint32& tried = triedMs[cooldown.name];
        if (tried && getMSTimeDiff(tried, now) < SPEED_KILL_BURST_RETRY_MS)
            continue;

        tried = now;
        uint32 const spellId = cooldown.fromItem ? 0 : SpellIdOf(bot, cooldown.name);
        if (!cooldown.fromItem && (!spellId || bot->GetSpellHistory()->HasCooldown(spellId)))
            continue;

        botAI->DoSpecificAction(cooldown.name, Event(), true);
    }
    return false;
}

bool HoldsCooldown(Player* bot, Action* action, RaidActionCache<ActionFacts>& known)
{
    if (!sPlayerbotAIConfig.MalygosSpeedKill)
        return false;

    ActionFacts& facts = known.Get(action, [&] { return ReadFacts(bot, action); });
    SpeedKill const* kill = facts.summon || facts.cooldown ? ViewOf(bot).speedKill : nullptr;
    if (!kill || facts.summon)
        return kill;
    if (kill->burnAt || (kill->releasedAt && !PlayerbotAI::IsRanged(bot)))
        return false;

    bool const late =
        kill->landedAt && getMSTimeDiff(kill->landedAt, getMSTime()) >= SPEED_KILL_SHORT_COOLDOWN_UNTIL_MS;
    return late || Once(facts.cooldownMs, [&] { return CooldownMs(bot, facts.name); }) > SPEED_KILL_SHORT_COOLDOWN_MS;
}

bool KeepsForDuty(Player* bot, Action* action, RaidActionCache<ActionFacts>& known)
{
    if (!sPlayerbotAIConfig.MalygosSpeedKill)
        return false;

    ActionFacts& facts = known.Get(action, [&] { return ReadFacts(bot, action); });
    SpeedKill const* kill = facts.cast ? ViewOf(bot).speedKill : nullptr;
    if (!kill || facts.control)
        return kill;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(facts.spellId.Get(AiOf(bot), facts.cast));
    return info && OwesDuty(bot, *kill, info);
}

bool FireVetoes(Player* bot, Action* action, RaidSplashCache& splash)
{
    if (!sPlayerbotAIConfig.MalygosSpeedKill || splash.Of(action).heal)
        return false;

    SpeedKill const* kill = ViewOf(bot).speedKill;
    Unit* boss = kill ? BossOf(bot) : nullptr;
    if (!boss)
        return false;

    bool const holdsFire = SpeedKillHoldsFire(bot);
    bool const shields = ShieldsSparks(bot, *kill);
    if (!holdsFire && !shields)
        return false;

    Unit* aimed = AimOf(bot, action);
    if (holdsFire && aimed == boss)
        return !IsTauntAction(bot, action);
    if (aimed && aimed->GetEntry() == NPC_POWER_SPARK && IsSparkSpared(*kill, aimed))
        return true;
    if (!IsRaidAreaDamage(AiOf(bot), action, splash))
        return false;
    if (holdsFire && InAreaThreatReach(bot, boss, aimed))
        return true;

    Point const pool = PlacesOf(bot).pool;
    return shields && (bot->GetExactDist2d(pool.x, pool.y) <= SPEED_KILL_SPLASH_REACH ||
                       (aimed && aimed->GetExactDist2d(pool.x, pool.y) <= SPEED_KILL_SPLASH_REACH));
}
}
