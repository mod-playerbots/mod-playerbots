/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Healing.h"
#include "PlayerbotAIConfig.h"
#include "SpellAuraEffects.h"
#include "Timer.h"
#include "XT002Tanks.h"

namespace UldXT002
{
namespace
{
struct CarrierHeal
{
    uint8 classId;
    char const* spell;
    char const* unless = nullptr;
    bool ownCopy = false;
};

constexpr CarrierHeal CARRIER_HEALS[] = {
    {CLASS_PRIEST, "power word: shield", "weakened soul"},
    {CLASS_PRIEST, "penance"},
    {CLASS_PRIEST, "flash heal"},
    {CLASS_PRIEST, "renew", "renew", true},
    {CLASS_SHAMAN, "riptide"},
    {CLASS_SHAMAN, "healing wave"},
    {CLASS_SHAMAN, "lesser healing wave"},
    {CLASS_PALADIN, "holy shock"},
    {CLASS_PALADIN, "holy light"},
    {CLASS_PALADIN, "flash of light"},
    {CLASS_DRUID, "rejuvenation", "rejuvenation", true},
    {CLASS_DRUID, "swiftmend"},
    {CLASS_DRUID, "nourish"},
};

struct BombHealLatch
{
    Player* carrier = nullptr;
    bool sent = false;
};

Player* WithGuid(std::vector<Player*> const& players, ObjectGuid guid)
{
    auto const found = std::ranges::find(players, guid, [](Player* player) { return player->GetGUID(); });
    return found != players.end() ? *found : nullptr;
}

bool InHealRange(Player* healer, Player* target)
{
    return healer->GetExactDist2d(target) <= sPlayerbotAIConfig.HealDistance;
}

bool WantsHeal(Player* carrier) { return carrier->GetHealthPct() <= ULDUAR_XT002_BOMB_HEAL_TOP_PCT; }

bool FreeToHeal(Player* healer)
{
    return AiOf(healer) && !healer->HasAura(BombSpell(healer)) && !healer->HasAura(LightSpell(healer));
}

bool BombKills(Player* carrier)
{
    AuraEffect const* blast = carrier->GetAuraEffect(BombSpell(carrier), EFFECT_2);
    if (!blast)
        return false;

    int64 left = carrier->GetHealth();
    for (AuraEffect const* shield : carrier->GetAuraEffectsByType(SPELL_AURA_SCHOOL_ABSORB))
        if (shield->GetMiscValue() & SPELL_SCHOOL_MASK_SHADOW)
            left += std::max(0, shield->GetAmount());

    return blast->GetAmount() * carrier->GetTotalAuraMultiplierByMiscMask(SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN,
                                                                          SPELL_SCHOOL_MASK_SHADOW) >=
           static_cast<float>(left);
}

bool HealsItself(Player* carrier) { return AiOf(carrier) && PlayerbotAI::IsHeal(carrier) && !BombKills(carrier); }

BombHealLatch LatchOf(Player* bot)
{
    XT002State const* state = ViewOf(bot).heal ? StateOf(bot) : nullptr;
    if (!state)
        return {};

    for (auto const& [carrier, healer] : state->bombHeal.healers)
        if (healer == bot->GetGUID())
            return {WithGuid(BombCarriers(bot), carrier), !state->bombHeal.inReach.count(carrier)};

    return {};
}
}

void ElectBuffTank(XT002BuffTankState& state, Player* bot)
{
    Player* holder = ViewOf(bot).engaged ? TankRolesOf(bot).holder : nullptr;
    if (!holder)
        return;

    uint32 const now = getMSTime();
    if (holder->GetGUID() != state.candidate)
    {
        state.candidate = holder->GetGUID();
        state.candidateSinceMs = now;
    }

    bool const stale =
        !state.lastAskedMs || getMSTimeDiff(state.lastAskedMs, now) > ULDUAR_XT002_BUFF_TANK_STALE_MS;
    bool const settled = getMSTimeDiff(state.candidateSinceMs, now) >= ULDUAR_XT002_BUFF_TANK_SETTLE_MS;
    if (stale || (holder->GetGUID() != state.tank &&
                  (settled || !WithGuid(LivingRaiders(bot), state.tank))))
        state.tank = holder->GetGUID();

    state.lastAskedMs = now;
}

Player* BuffTankOf(Player* bot)
{
    XT002State const* state = ViewOf(bot).engaged ? StateOf(bot) : nullptr;
    return state ? WithGuid(LivingRaiders(bot), state->buffTank.tank) : nullptr;
}

Player* HolderBuff::operator()(Player* bot) const
{
    PlayerbotAI* botAI = AiOf(bot);
    if (bot->getClass() != classId || !ViewOf(bot).heal ||
        (discShield && !botAI->HasStrategy("disc", BOT_STATE_COMBAT)))
        return nullptr;

    Player* tank = BuffTankOf(bot);
    if (!tank || botAI->HasAura(spell, tank, false, ownCopy) || (discShield && botAI->HasAura("weakened soul", tank)))
        return nullptr;

    return botAI->CanCastSpell(spell, tank) ? tank : nullptr;
}

void UpdateBombHeals(XT002BombHealState& state, Player* bot)
{
    std::vector<Player*> const& carriers = BombCarriers(bot);
    if (carriers.empty() && state.healers.empty())
        return;

    std::vector<Player*> healers = LivingRaiders(bot);
    std::erase_if(healers, [](Player* member) { return !PlayerbotAI::IsHeal(member); });

    auto const covered = [&](Player* carrier)
    {
        return HealsItself(carrier) ||
               std::ranges::any_of(
                   healers, [carrier](Player* healer) { return healer != carrier && InHealRange(healer, carrier); });
    };

    std::vector<std::pair<ObjectGuid, ObjectGuid>> const latches(state.healers.begin(), state.healers.end());
    for (auto const& [carrierGuid, healerGuid] : latches)
    {
        Player* carrier = WithGuid(carriers, carrierGuid);
        Player* healer = WithGuid(healers, healerGuid);
        bool const over = !carrier || !healer || !FreeToHeal(healer);
        bool const strayed = !over && state.inReach.count(carrierGuid) && !InHealRange(healer, carrier);
        if (over || (strayed && covered(carrier)))
            state.healers.erase(carrierGuid);

        if (over || strayed)
            state.inReach.erase(carrierGuid);
    }

    for (Player* carrier : carriers)
    {
        ObjectGuid const carrierGuid = carrier->GetGUID();
        if (state.healers.count(carrierGuid) || HealsItself(carrier))
            continue;

        bool const reached = covered(carrier);
        if (reached && !WantsHeal(carrier))
            continue;

        Player* healer = NearestTo(carrier, healers,
                                   [&](Player* member)
                                   {
                                       return FreeToHeal(member) && (!reached || InHealRange(member, carrier)) &&
                                              std::ranges::none_of(state.healers, [member](auto const& latch)
                                                                   { return latch.second == member->GetGUID(); });
                                   });
        if (!healer)
            continue;

        if (reached)
            state.inReach.insert(carrierGuid);

        state.healers[carrierGuid] = healer->GetGUID();
    }
}

bool SentToCarrier(Player* bot) { return LatchOf(bot).sent; }

Player* CarrierToReach(Player* bot)
{
    BombHealLatch const latch = LatchOf(bot);
    return latch.sent && latch.carrier && !InHealRange(bot, latch.carrier) ? latch.carrier : nullptr;
}

bool WalkToCarrier(RaidWalkAction& walker, Player* bot)
{
    Player* carrier = CarrierToReach(bot);
    if (!carrier)
        return false;

    std::vector<Point> bombs;
    for (Player* other : BombCarriers(bot))
        bombs.push_back(At(other));

    std::vector<Point> const puddles = Puddles(bot, bot);
    std::vector<std::pair<float, Position>> options;
    for (int step = -ULDUAR_XT002_BOMB_HEAL_BEARING_STEPS; step <= ULDUAR_XT002_BOMB_HEAL_BEARING_STEPS; ++step)
    {
        Point const stand =
            Ahead(At(carrier), Bearing(At(carrier), At(bot)) + Radians(step * ULDUAR_XT002_BOMB_HEAL_BEARING_STEP_DEG),
                  sPlayerbotAIConfig.HealDistance - ULDUAR_XT002_BOMB_HEAL_MARGIN);
        if (Room(bombs, stand) >= ULDUAR_XT002_GRAVITY_BOMB_PULL_RADIUS &&
            Room(puddles, stand) >= ULDUAR_XT002_VOID_ZONE_RADIUS + ULDUAR_XT002_BOMB_CELL_ARRIVED)
            options.emplace_back(Distance(At(bot), stand), Position(stand.x, stand.y, bot->GetPositionZ()));
    }

    return walker.Take(BestFirst(std::move(options)), ULDUAR_XT002_MOVE_CANDIDATE_ATTEMPTS);
}

Player* CarrierToHeal(Player* bot)
{
    XT002View const& view = ViewOf(bot);
    Player* carrier = view.bomb && view.heal ? bot : LatchOf(bot).carrier;
    return carrier && WantsHeal(carrier) && InHealRange(bot, carrier) ? carrier : nullptr;
}

bool HealCarrier(Player* bot)
{
    Player* carrier = CarrierToHeal(bot);
    if (!carrier)
        return false;

    PlayerbotAI* botAI = AiOf(bot);
    return std::ranges::any_of(
        CARRIER_HEALS,
        [&](CarrierHeal const& heal)
        {
            return heal.classId == bot->getClass() &&
                   !(heal.unless && botAI->HasAura(heal.unless, carrier, false, heal.ownCopy)) &&
                   botAI->CanCastSpell(heal.spell, carrier) && botAI->CastSpell(heal.spell, carrier);
        });
}
}
