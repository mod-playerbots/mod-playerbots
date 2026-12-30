/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PaladinBuffStrategies.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SharedDefines.h"

namespace
{
    std::string ClassStrategyName(ai::blessing::BlessingAssignmentMode mode, char const* suffix)
    {
        return std::string(ai::blessing::BlessingAssignmentStrategyName(mode)) + "_" + suffix;
    }
}

namespace ai::blessing
{
char const* BlessingAssignmentStrategyName(BlessingAssignmentMode mode)
{
    switch (mode)
    {
        case BLESSING_ASSIGNMENT_AUTO:      return "bauto";
        case BLESSING_ASSIGNMENT_MIGHT:     return "bmight";
        case BLESSING_ASSIGNMENT_WISDOM:    return "bwisdom";
        case BLESSING_ASSIGNMENT_KINGS:     return "bkings";
        case BLESSING_ASSIGNMENT_SANCTUARY: return "bsanc";
        default:                            return "bauto";
    }
}

std::vector<PaladinBlessingClassStrategyDescriptor> const& PaladinBlessingClassStrategies()
{
    static std::vector<PaladinBlessingClassStrategyDescriptor> const descriptors = {
        { CLASS_WARRIOR,      "warrior" },
        { CLASS_PALADIN,      "paladin" },
        { CLASS_HUNTER,       "hunter" },
        { CLASS_ROGUE,        "rogue" },
        { CLASS_PRIEST,       "priest" },
        { CLASS_DEATH_KNIGHT, "deathknight" },
        { CLASS_SHAMAN,       "shaman" },
        { CLASS_MAGE,         "mage" },
        { CLASS_WARLOCK,      "warlock" },
        { CLASS_DRUID,        "druid" }
    };
    return descriptors;
}

BlessingStrategyPreferences GetPaladinBlessingStrategyPreferences(PlayerbotAI* botAI)
{
    BlessingStrategyPreferences preferences;
    if (!botAI)
        return preferences;

    // Master strategies are siblings, so at most one can be present. The AUTO default also
    // keeps legacy paladins with no explicit bauto entry on the historical automatic behaviour.
    for (BlessingAssignmentMode mode : BLESSING_ASSIGNMENT_MODES)
    {
        if (botAI->HasStrategy(BlessingAssignmentStrategyName(mode), BOT_STATE_NON_COMBAT))
        {
            preferences.master = mode;
            break;
        }
    }

    // Each class gets an independent sibling set. Presence of bauto_<class> is intentionally
    // recorded rather than omitted: it overrides a manual master policy for that one class.
    for (PaladinBlessingClassStrategyDescriptor const& descriptor : PaladinBlessingClassStrategies())
    {
        for (BlessingAssignmentMode mode : BLESSING_ASSIGNMENT_MODES)
        {
            if (botAI->HasStrategy(ClassStrategyName(mode, descriptor.suffix), BOT_STATE_NON_COMBAT))
            {
                preferences.classOverrides.push_back({ descriptor.classId, mode });
                break;
            }
        }
    }

    return preferences;
}
}

void PaladinBlessingPolicyStrategy::InitTriggers(std::vector<TriggerNode*>& /*triggers*/)
{
    // Policy markers carry no triggers; the blessing planner reads their presence.
}

void PaladinShadowResistanceStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode("shadow resistance aura",
                        { NextAction("shadow resistance aura", ACTION_NORMAL) }));
}

void PaladinFrostResistanceStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode("frost resistance aura",
                        { NextAction("frost resistance aura", ACTION_NORMAL) }));
}

void PaladinFireResistanceStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode(
        "fire resistance aura", { NextAction("fire resistance aura", ACTION_NORMAL) }));
}

void PaladinBuffArmorStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("devotion aura",
                                       { NextAction("devotion aura", ACTION_NORMAL) }));
}

void PaladinBuffAoeStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode(
        "retribution aura", { NextAction("retribution aura", ACTION_NORMAL) }));
}

void PaladinBuffCastStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode(
        "concentration aura", { NextAction("concentration aura", ACTION_NORMAL) }));
}

void PaladinBuffSpeedStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode(
        "crusader aura", { NextAction("crusader aura", ACTION_NORMAL) }));
}

void PaladinBuffThreatStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode(
        "righteous fury", { NextAction("righteous fury", ACTION_HIGH + 8) }));
}
