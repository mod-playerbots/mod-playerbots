/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BWLStrategy.h"
#include "BWLHelpers.h"
#include "BWLMultipliers.h"
#include "Playerbots.h"
#include "ThreatHelpers.h"
#include <algorithm>

void RaidBwlStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("often", {
        NextAction("bwl check onyxia scale cloak", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl suppression device", {
        NextAction("bwl turn off suppression device", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("bwl razorgore fire resistance", {
        NextAction("bwl razorgore fire resistance", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl razorgore not mind controlled", {
        NextAction("bwl razorgore avoid aoe", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl razorgore not mind controlled", {
        NextAction("bwl razorgore mark boss", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("bwl vaelastrasz fire resistance", {
        NextAction("bwl vaelastrasz fire resistance", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl vaelastrasz positioning", {
        NextAction("rear flank", ACTION_MOVE + 4) }));
    triggers.push_back(new TriggerNode("bwl vaelastrasz burning adrenaline", {
        NextAction("bwl vaelastrasz move away", ACTION_RAID + 5) }));

    triggers.push_back(new TriggerNode("bwl broodlord fire resistance", {
        NextAction("bwl broodlord fire resistance", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl broodlord ranged too close", {
        NextAction("bwl broodlord ranged move away", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("bwl firemaw fire resistance", {
        NextAction("bwl firemaw fire resistance", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl firemaw not victim", {
        NextAction("bwl firemaw avoid breath", ACTION_MOVE + 4) }));
    triggers.push_back(new TriggerNode("bwl ebonroc not victim", {
        NextAction("bwl ebonroc avoid breath", ACTION_MOVE + 4) }));
    triggers.push_back(new TriggerNode("bwl ebonroc shadow tank swap", {NextAction("taunt spell", ACTION_RAID)}));
    triggers.push_back(new TriggerNode("bwl flamegor fire resistance", {
        NextAction("bwl flamegor fire resistance", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl flamegor not victim", {
        NextAction("bwl flamegor avoid breath", ACTION_MOVE + 4) }));

    triggers.push_back(new TriggerNode("bwl chromaggus fire resistance", {
        NextAction("bwl chromaggus fire resistance", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl affliction bronze", {
        NextAction("bwl use hourglass sand", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("bwl nefarian positioning", {
        NextAction("bwl nefarian rear flank", ACTION_MOVE + 4) }));
    triggers.push_back(new TriggerNode("bwl nefarian wild magic", {
        NextAction("ice block", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl nefarian corrupted totem", {
        NextAction("bwl nefarian kill corrupted totem", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("bwl death talon wyrmguard track", {
        NextAction("bwl death talon wyrmguard track", ACTION_PASSTHROUGH + 3) }));
    // As high as the end of the pull itself.
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard pull tagged", {
        NextAction("pull end", ACTION_PASSTHROUGH + 7) }));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard mark", {
        NextAction("bwl death talon wyrmguard mark", ACTION_RAID + 1) }));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard reset", {
        NextAction("bwl death talon wyrmguard reset", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard hold active", {
        NextAction("bwl death talon wyrmguard hold select", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard take", {
        NextAction("bwl death talon wyrmguard take", ACTION_RAID + 1) }));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard pull back", {
        NextAction("bwl death talon wyrmguard pull back", ACTION_RAID + 3) }));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard take position", {
        NextAction("bwl death talon wyrmguard take position", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard bear form", {
        NextAction("dire bear form", ACTION_RAID + 1) }));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard defensive stance", {
        NextAction("defensive stance", ACTION_RAID + 1) }));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard wait follow",
                                       {NextAction("bwl death talon wyrmguard wait follow", ACTION_RAID)}));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard ebonroc call",
                                       {NextAction("bwl death talon wyrmguard ebonroc call", ACTION_RAID)}));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard tank spread", {
        NextAction("bwl death talon wyrmguard tank spread", ACTION_RAID) }));
    triggers.push_back(new TriggerNode("bwl death talon wyrmguard ranged", {
        NextAction("bwl death talon wyrmguard ranged move away", ACTION_RAID) }));
    InitWyrmguardCommandTriggers(triggers);
}

// The reaction engine takes most chat commands first and resets the shared chat trigger.
void RaidBwlStrategy::InitReactionTriggers(std::vector<TriggerNode*>& triggers)
{
    InitWyrmguardCommandTriggers(triggers);
}

// Above the chat commands (100) and below the pull sequence: the release comes before the command it frees.
void RaidBwlStrategy::InitWyrmguardCommandTriggers(std::vector<TriggerNode*>& triggers)
{
    for (char const* command : {"follow", "go", "summon", "flee"})
        triggers.push_back(
            new TriggerNode(command, {NextAction("bwl death talon wyrmguard release", ACTION_PASSTHROUGH + 1)}));
}

void RaidBwlStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new RazorgoreTankMultiplier(botAI));
    multipliers.push_back(new VaelastraszTankMultiplier(botAI));
    multipliers.push_back(new VaelastraszBurningAdrenalineMultiplier(botAI));
    multipliers.push_back(new EbonrocShadowMultiplier(botAI));
    multipliers.push_back(new NefarianCorruptedHealingMultiplier(botAI));
    multipliers.push_back(new NefarianCorruptedTotemMultiplier(botAI));
    multipliers.push_back(new DeathTalonWyrmguardDpsHoldMultiplier(botAI));
    multipliers.push_back(new DeathTalonWyrmguardEbonrocHoldMultiplier(botAI));
    multipliers.push_back(new DeathTalonWyrmguardTankMultiplier(botAI));
    multipliers.push_back(new DeathTalonWyrmguardRaidWaitMultiplier(botAI));
}

void RaidBwlStrategy::AppendWyrmguardTankExclusions(GuidSet& exclusions)
{
    auto const owners = BlackwingLairHelpers::GetWyrmguardOwners(botAI);
    if (owners.empty())
        return;

    // The player's attack order wins. A target that is not valid is not in "attackers".
    AiObjectContext* context = botAI->GetAiObjectContext();
    GuidVector const attackers = AI_VALUE(GuidVector, "attackers");
    Unit const* order = BlackwingLairHelpers::GetAttackOrderTarget(botAI);
    if (order && std::find(attackers.begin(), attackers.end(), order->GetGUID()) != attackers.end())
    {
        exclusions.insert(attackers.begin(), attackers.end());
        exclusions.erase(order->GetGUID());
        return;
    }

    // A tank without its own Wyrmguard attacks the DPS kill target.
    Player* bot = botAI->GetBot();
    bool hasOwn = false;
    std::vector<Unit*> wyrmguards;
    for (auto const& [wyrmguard, owner] : owners)
    {
        hasOwn |= owner == bot;
        wyrmguards.push_back(wyrmguard);
    }

    Unit const* killTarget = hasOwn ? nullptr : BlackwingLairHelpers::GetWyrmguardKillTarget(wyrmguards);
    for (auto const& [wyrmguard, owner] : owners)
    {
        if (wyrmguard != killTarget && owner && owner != bot)
            exclusions.insert(wyrmguard->GetGUID());
    }

    if (!hasOwn)
        return;

    // Krixix and other attackers must not take a tank off its own Wyrmguard.
    for (ObjectGuid const guid : attackers)
    {
        if (std::none_of(wyrmguards.begin(), wyrmguards.end(),
                         [guid](Unit const* wyrmguard) { return wyrmguard->GetGUID() == guid; }))
            exclusions.insert(guid);
    }
}

void RaidBwlStrategy::AppendWyrmguardDpsExclusions(GuidSet& exclusions)
{
    std::vector<Unit*> const wyrmguards = BlackwingLairHelpers::GetWyrmguardAttackers(botAI);
    Unit const* killTarget = BlackwingLairHelpers::GetWyrmguardKillTarget(wyrmguards);
    for (Unit const* wyrmguard : wyrmguards)
    {
        if (wyrmguard != killTarget)
            exclusions.insert(wyrmguard->GetGUID());
    }
}

void RaidBwlStrategy::AppendTargetExclusions(GuidSet& exclusions, TargetValueExclusionType type)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (type == TargetValueExclusionType::DpsTarget || type == TargetValueExclusionType::DebuffTarget)
    {
        // Nefarian is not a target while Bone Constructs are in combat, so DPS clear them first. His tank stays on him.
        Player* bot = botAI->GetBot();
        if (!PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot) &&
            BlackwingLairHelpers::HasBoneConstructAttacker(botAI))
        {
            if (Unit* nefarian = FindThreatTarget(bot, "nefarian"))
                exclusions.insert(nefarian->GetGUID());
        }

        if (type == TargetValueExclusionType::DpsTarget)
            AppendWyrmguardDpsExclusions(exclusions);

        return;
    }

    if (type != TargetValueExclusionType::TankTarget)
        return;

    AppendWyrmguardTankExclusions(exclusions);

    if (Unit* broodlord = FindThreatTarget(botAI->GetBot(), "broodlord lashlayer"))
    {
        Unit* bossVictim = broodlord->GetVictim();
        Player* bossVictimPlayer = bossVictim ? bossVictim->ToPlayer() : nullptr;

        Unit* bot = botAI->GetBot();
        if (!bossVictimPlayer || !PlayerbotAI::IsTank(bossVictimPlayer) || bossVictim == bot)
        {
            // Only the tank actually holding the boss keeps it as its target at all times.
            // All other tanks may switch to non-whelp targets (other branch).
            // This should not happen, if the elites were killed before the encounter, but just in case...
            // If the boss targets a non-tank, all tanks should ignore the adds and attack the boss only.
            for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
            {
                Unit* unit = botAI->GetUnit(guid);
                if (unit != broodlord)
                    exclusions.insert(guid);
            }
        }
        else
        {
            // Prevents the tanks from changing targets to a whelp during the encounter.
            // Tanks should build threat on the boss. DPS handles whelps on their own.
            // Change target if it isn't a whelp (boss or respawned elite NPCs).
            for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
            {
                Unit* unit = botAI->GetUnit(guid);
                if (BlackwingLairHelpers::IsCorruptedWhelp(unit))
                    exclusions.insert(guid);
            }
        }
    }

    if (Unit* nefarian = FindThreatTarget(botAI->GetBot(), "nefarian"))
    {
        // The tank holding Nefarian ignores everything else, e.g. the Bone Constructs he raises at 20%.
        // While no tank holds him (tank died), the main tank, or the first living assist tank, takes him.
        Player* bot = botAI->GetBot();
        Unit* bossVictim = nefarian->GetVictim();
        Player* bossVictimPlayer = bossVictim ? bossVictim->ToPlayer() : nullptr;
        bool holdsBoss = bossVictim == bot;
        if (!holdsBoss && (!bossVictimPlayer || !PlayerbotAI::IsTank(bossVictimPlayer)))
        {
            Unit* mainTank = botAI->GetUnit(PlayerbotAI::GetMainTankGuid(bot->GetGroup()));
            holdsBoss = mainTank && mainTank->IsAlive() ? PlayerbotAI::IsMainTank(bot)
                                                        : PlayerbotAI::IsAssistTankOfIndex(bot, 0, true);
        }

        if (holdsBoss)
        {
            for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
            {
                if (guid != nefarian->GetGUID())
                    exclusions.insert(guid);
            }
        }
        // While a tank holds him, the other tanks stay on the constructs. Loose on the raid, any tank may take him.
        else if (bossVictimPlayer && PlayerbotAI::IsTank(bossVictimPlayer) &&
                 BlackwingLairHelpers::HasBoneConstructAttacker(botAI))
            exclusions.insert(nefarian->GetGUID());
    }
}
