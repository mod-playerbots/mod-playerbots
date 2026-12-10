
#include "RaidTocStrategy.h"
#include "Playerbots.h"
#include "RaidTocMultipliers.h"
#include "RaidTocTriggers.h"

void RaidTocStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode(
        "toc twin valkyr fight",
        { NextAction("toc twin valkyr touch", ACTION_EMERGENCY) }));

    triggers.push_back(new TriggerNode(
        "toc twin valkyr fight",
        { NextAction("toc offheal", ACTION_NORMAL) }));

    triggers.push_back(new TriggerNode(
        "toc champions chased",
        { NextAction("runaway", ACTION_EMERGENCY + 1) }));

    triggers.push_back(new TriggerNode(
        "toc icehowl charge",
        { NextAction("toc icehowl dodge", ACTION_EMERGENCY + 2) }));

    triggers.push_back(new TriggerNode(
        "toc gormok tank swap",
        { NextAction("taunt spell", ACTION_EMERGENCY) }));

    triggers.push_back(new TriggerNode(
        "toc burning bile",
        { NextAction("toc burning bile", ACTION_EMERGENCY) }));

    triggers.push_back(new TriggerNode(
        "toc anub submerge",
        { NextAction("toc anub submerge move", ACTION_EMERGENCY + 3) }));

    triggers.push_back(new TriggerNode(
        "toc jaraxxus adds",
        { NextAction("toc jaraxxus adds", ACTION_RAID + 5) }));

    triggers.push_back(new TriggerNode(
        "toc jaraxxus nether power",
        {
            NextAction("shield wall", ACTION_EMERGENCY),
            NextAction("icebound fortitude", ACTION_EMERGENCY),
            NextAction("divine protection", ACTION_EMERGENCY),
            NextAction("barkskin", ACTION_EMERGENCY),
            NextAction("survival instincts", ACTION_EMERGENCY),
        }));
}

void RaidTocStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new TocStarfallMultiplier(botAI));
}
