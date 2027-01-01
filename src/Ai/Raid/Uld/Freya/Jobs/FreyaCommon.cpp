/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaCommon.h"
#include "GameObject.h"
#include "Playerbots.h"
#include "Spell.h"
#include "UldScripts.h"
#include <algorithm>

namespace UldFreya
{
const Position ULDUAR_FREYA_TANK_ANCHOR = Position(2360.0847f, -43.1235f, 425.333f);

namespace
{
constexpr float CONSERVATORY_LIST_RADIUS = 300.0f;

struct RoomLists
{
    uint32 tick = 0;
    std::unordered_map<uint32, GuidVector> byPhase;
};

RaidTickViews<FreyaView> tickViews;
RaidInstanceState<RoomLists> bombLists;
RaidInstanceState<RoomLists> beamLists;
RaidCreatureList conservatory(ULDUAR_FREYA_TANK_ANCHOR, CONSERVATORY_LIST_RADIUS,
                              {NPC_ANCIENT_CONSERVATOR, NPC_DETONATING_LASHER, NPC_SNAPLASHER, NPC_STORM_LASHER,
                               NPC_ANCIENT_WATER_SPIRIT, NPC_HEALTHY_SPORE, NPC_FREYA_SUN_BEAM,
                               NPC_FREYA_UNSTABLE_SUN_BEAM});

FreyaView Look(Player* bot)
{
    FreyaView view;
    view.tank = PlayerbotAI::IsTank(bot);
    view.heal = PlayerbotAI::IsHeal(bot);
    view.melee = PlayerbotAI::IsMelee(bot);
    view.rangedDps = PlayerbotAI::IsRangedDps(bot);
    view.dps = PlayerbotAI::IsDps(bot);

    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    Unit* freya = AI_VALUE2(Unit*, "find target", "freya");
    view.freya = freya && freya->IsAlive() ? freya : nullptr;
    return view;
}

template <class Find>
GuidVector const& OnceATick(RaidInstanceState<RoomLists>& states, Player* bot, Find const& find)
{
    RoomLists& lists = states.For(bot->GetInstanceId());
    if (lists.tick != WorldTick())
        lists = {WorldTick(), {}};

    auto const [list, missing] = lists.byPhase.try_emplace(bot->GetPhaseMask());
    if (missing)
        list->second = find();

    return list->second;
}

std::vector<Creature*> InSight(Player* bot, std::vector<uint32> const& entries)
{
    if (!bot->GetInstanceId())
        return {};

    std::vector<Creature*> seen = conservatory.All(bot, entries);
    std::erase_if(seen,
                  [bot](Creature* creature)
                  {
                      return !bot->IsWithinDistInMap(creature, sPlayerbotAIConfig.SightDistance) ||
                             !bot->IsWithinLOSInMap(creature);
                  });
    return seen;
}
}

std::vector<Unit*> FreyaWave::Trio() const
{
    std::vector<Unit*> living = {snaplasher, stormLasher, waterSpirit};
    std::erase_if(living, [](Unit* member) { return !member || !member->IsAlive(); });
    return living;
}

bool FreyaWave::TrioLocked() const
{
    return std::ranges::any_of(
        Trio(), [](Unit* member) { return member->GetHealthPct() < ULDUAR_FREYA_TRIO_SYNC_WINDOW_PCT; });
}

bool FreyaWave::TrioReleased() const
{
    std::vector<Unit*> const living = Trio();
    return !living.empty() &&
           std::ranges::none_of(living, [](Unit* member)
                                { return member->GetHealthPct() > ULDUAR_FREYA_TRIO_FLOOR_RELEASE_PCT; });
}

FreyaView& ViewOf(Player* bot) { return tickViews.Of(bot, &Look); }

void ForgetView(Player* bot) { tickViews.Forget(bot); }

std::vector<Unit*> const& Hostiles(Player* bot)
{
    return Once(ViewOf(bot).hostiles,
                [bot]
                {
                    PlayerbotAI* botAI = AiOf(bot);
                    AiObjectContext* context = botAI->GetAiObjectContext();
                    std::vector<Unit*> hostiles;
                    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "possible targets no los"))
                        if (Unit* unit = botAI->GetUnit(guid); unit && unit->IsAlive())
                            hostiles.push_back(unit);

                    return hostiles;
                });
}

Unit* Hostile(Player* bot, uint32 entry)
{
    std::vector<Unit*> const& hostiles = Hostiles(bot);
    auto const found = std::ranges::find(hostiles, entry, [](Unit* unit) { return unit->GetEntry(); });
    return found != hostiles.end() ? *found : nullptr;
}

FreyaWave const& WaveOf(Player* bot)
{
    return Once(ViewOf(bot).wave,
                [bot]
                {
                    FreyaWave wave;
                    std::pair<uint32, Unit**> const wanted[] = {{NPC_EONARS_GIFT, &wave.gift},
                                                                {NPC_ANCIENT_CONSERVATOR, &wave.conservator},
                                                                {NPC_SNAPLASHER, &wave.snaplasher},
                                                                {NPC_STORM_LASHER, &wave.stormLasher},
                                                                {NPC_ANCIENT_WATER_SPIRIT, &wave.waterSpirit}};
                    for (Unit* unit : Hostiles(bot))
                    {
                        uint32 const entry = unit->GetEntry();
                        if (entry == NPC_DETONATING_LASHER)
                            wave.lashers.push_back(unit);

                        for (auto const& [type, mostDamaged] : wanted)
                            if (entry == type && (!*mostDamaged || unit->GetHealth() < (*mostDamaged)->GetHealth()))
                                *mostDamaged = unit;
                    }
                    return wave;
                });
}

std::vector<Unit*> const& Lashers(Player* bot) { return WaveOf(bot).lashers; }

std::vector<Creature*> const& SunBeams(Player* bot)
{
    return Once(ViewOf(bot).beams,
                [bot] { return InSight(bot, {NPC_FREYA_SUN_BEAM, NPC_FREYA_UNSTABLE_SUN_BEAM}); });
}

bool SunBeamWithin(Player* bot, float range)
{
    if (!bot->GetInstanceId())
        return false;

    GuidVector const beams = OnceATick(
        beamLists, bot,
        [bot]
        {
            GuidVector guids;
            for (Creature* beam : conservatory.All(bot, {NPC_FREYA_SUN_BEAM, NPC_FREYA_UNSTABLE_SUN_BEAM}))
                guids.push_back(beam->GetGUID());

            return guids;
        });
    return std::ranges::any_of(beams,
                               [&](ObjectGuid const& guid)
                               {
                                   Creature* beam = bot->GetMap()->GetCreature(guid);
                                   return beam && bot->GetExactDist2d(beam) < range;
                               });
}

std::vector<Creature*> const& Spores(Player* bot)
{
    return Once(ViewOf(bot).spores, [bot] { return InSight(bot, {NPC_HEALTHY_SPORE}); });
}

std::vector<Creature*> CreaturesAround(Player* bot, WorldObject const* from, float range,
                                       std::vector<uint32> const& entries)
{
    std::vector<Creature*> around = conservatory.All(bot, entries);
    std::erase_if(around, [&](Creature* creature) { return !from->IsWithinDist(creature, range, false); });
    return around;
}

std::vector<GameObject*> NatureBombs(Player* bot)
{
    if (!bot->GetInstanceId())
        return {};

    GuidVector const guids = OnceATick(bombLists, bot,
                                       [bot]
                                       {
                                           return EncounterHelpers::FindGameObjectGuidsAround(
                                               bot, ULDUAR_FREYA_TANK_ANCHOR, CONSERVATORY_LIST_RADIUS,
                                               {GOBJECT_NATURE_BOMB});
                                       });
    std::vector<GameObject*> bombs;
    for (ObjectGuid const& guid : guids)
        if (GameObject* bomb = bot->GetMap()->GetGameObject(guid))
            bombs.push_back(bomb);

    return bombs;
}

std::vector<Player*> OthersNear(Player* bot, Position const& centre, float radius)
{
    std::vector<Player*> others = LivingRaiders(bot);
    std::erase_if(others, [&](Player* member) { return member == bot || member->GetExactDist2d(centre) > radius; });
    return others;
}

Player* CampAnchor(Player* bot)
{
    return Once(ViewOf(bot).campAnchor,
                [bot]
                {
                    return Lowest(
                        LivingRaiders(bot),
                        [](Player* member) { return AiOf(member) && PlayerbotAI::IsRangedDps(member); },
                        [](Player* member) { return member->GetGUID().GetRawValue(); });
                });
}

Unit* TargetedGift(Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    return target && target->IsAlive() && target->GetEntry() == NPC_EONARS_GIFT ? target : nullptr;
}

bool ChannelsArmy(Player* player)
{
    Spell const* channel = player->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return channel && channel->GetSpellInfo()->Id == SPELL_ARMY_OF_THE_DEAD;
}

bool CannotWalk(Player* bot) { return bot->HasUnitState(UNIT_STATE_NOT_MOVE) || ChannelsArmy(bot); }
}
