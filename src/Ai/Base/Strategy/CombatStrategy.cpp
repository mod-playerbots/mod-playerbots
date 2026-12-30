/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "CombatStrategy.h"
#include "Playerbots.h"
#include "Strategy.h"

namespace
{
constexpr uint32 SPELL_ARCANE_TORRENT_ENERGY = 25046;
constexpr uint32 SPELL_ARCANE_TORRENT_MANA = 28730;
constexpr uint32 SPELL_ARCANE_TORRENT_RUNIC_POWER = 50613;
constexpr uint32 SPELL_WAR_STOMP = 20549;
constexpr uint32 SPELL_BERSERKING = 26297;
constexpr uint32 SPELL_EVERY_MAN_FOR_HIMSELF = 59752;
constexpr uint32 SPELL_WILL_OF_THE_FORSAKEN = 7744;
constexpr uint32 SPELL_STONEFORM = 20594;
constexpr uint32 SPELL_ESCAPE_ARTIST = 20589;
}  // namespace

void CombatStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode(
            "enemy looking at non tank",
            {
                NextAction("ice block", ACTION_EMERGENCY - 1),
                NextAction("dispersion", ACTION_EMERGENCY - 1),
                NextAction("icebound fortitude", ACTION_EMERGENCY - 1),
                NextAction("deterrence", ACTION_EMERGENCY - 2),
                NextAction("vanish", ACTION_EMERGENCY - 2),
                NextAction("invisibility", ACTION_EMERGENCY - 2),
                NextAction("feign death", ACTION_EMERGENCY - 2),
                NextAction("evasion", ACTION_EMERGENCY - 4),
                NextAction("barkskin", ACTION_EMERGENCY - 4),
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "enemy out of spell",
            {
                NextAction("reach spell", ACTION_HIGH)
            }
        )
    );
    // drop target relevance 99 (lower than Worldpacket triggers)
    triggers.push_back(
        new TriggerNode(
            "invalid target",
            {
                NextAction("drop target", 99)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "mounted",
            {
                NextAction("check mount state", 54)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "combat stuck",
            {
                NextAction("reset", 1.0f)
            }
        )
    );
    triggers.push_back(
        new TriggerNode(
            "not facing target",
            {
                NextAction("set facing", ACTION_MOVE + 7)
            }
        )
    );
    // The pet-attack trigger is commented out because it was forcing the bot's pet to attack, overriding stay and follow commands.
    // Pets will automatically attack the bot's enemy if they are in "defensive" or "aggressive"
    // stance, or if the master issues an attack command.

    // Racials and on-use trinkets
    Player* bot = botAI->GetBot();

    if (bot->HasSpell(SPELL_ARCANE_TORRENT_MANA))
        triggers.push_back(new TriggerNode("low mana", {NextAction("arcane torrent", ACTION_NORMAL + 5)}));

    if (bot->HasSpell(SPELL_ARCANE_TORRENT_ENERGY))
        triggers.push_back(new TriggerNode("low energy", {NextAction("arcane torrent", ACTION_NORMAL + 5)}));

    // No low runic power trigger exists; this trigger should be modified if one is added
    if (bot->HasSpell(SPELL_ARCANE_TORRENT_RUNIC_POWER))
        triggers.push_back(new TriggerNode("generic boost", {NextAction("arcane torrent", ACTION_NORMAL + 5)}));

    if (bot->HasSpell(SPELL_WAR_STOMP))
        triggers.push_back(new TriggerNode("medium aoe", {NextAction("war stomp", ACTION_NORMAL + 5)}));

    if (bot->HasSpell(SPELL_BERSERKING))
        triggers.push_back(new TriggerNode("generic boost", {NextAction("berserking", ACTION_NORMAL + 5)}));

    if (bot->HasSpell(SPELL_EVERY_MAN_FOR_HIMSELF))
    {
        triggers.push_back(
            new TriggerNode("loss of control", {NextAction("every man for himself", ACTION_EMERGENCY + 1)}));
    }

    if (bot->HasSpell(SPELL_WILL_OF_THE_FORSAKEN))
    {
        triggers.push_back(
            new TriggerNode("fear charm sleep", {NextAction("will of the forsaken", ACTION_EMERGENCY + 1)}));
    }

    if (bot->HasSpell(SPELL_STONEFORM))
        triggers.push_back(new TriggerNode("poison disease bleed", {NextAction("stoneform", ACTION_DISPEL)}));

    if (bot->HasSpell(SPELL_ESCAPE_ARTIST))
        triggers.push_back(new TriggerNode("movement impaired", {NextAction("escape artist", ACTION_EMERGENCY + 1)}));

    if (botAI->HasSpell("blood fury"))
        triggers.push_back(new TriggerNode("generic boost", {NextAction("blood fury", ACTION_NORMAL + 5)}));

    // Currently targets self only
    if (botAI->HasSpell("gift of the naaru"))
        triggers.push_back(new TriggerNode("medium health", {NextAction("gift of the naaru", ACTION_LIGHT_HEAL + 5)}));

    if (botAI->HasSpell("lifeblood"))
        triggers.push_back(new TriggerNode("medium health", {NextAction("lifeblood", ACTION_LIGHT_HEAL + 5)}));

    triggers.push_back(new TriggerNode("generic boost", {NextAction("use trinket", ACTION_NORMAL + 4)}));
}

AvoidAoeStrategy::AvoidAoeStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

std::vector<NextAction> AvoidAoeStrategy::getDefaultActions()
{
    return {
        NextAction("avoid aoe", ACTION_EMERGENCY)
    };
}

void AvoidAoeStrategy::InitTriggers(std::vector<TriggerNode*>& /*triggers*/)
{
}

void AvoidAoeStrategy::InitMultipliers(std::vector<Multiplier*>& /*multipliers*/)
{
}

TankFaceStrategy::TankFaceStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

std::vector<NextAction> TankFaceStrategy::getDefaultActions()
{
    return {
        NextAction("tank face", ACTION_MOVE)
    };
}

void TankFaceStrategy::InitTriggers(std::vector<TriggerNode*>& /*triggers*/)
{
}

std::vector<NextAction> CombatFormationStrategy::getDefaultActions()
{
    return {
        NextAction("combat formation move", ACTION_NORMAL)
    };
}
