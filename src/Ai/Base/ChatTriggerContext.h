/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_CHATTRIGGERCONTEXT_H
#define PLAYERBOTS_CHATTRIGGERCONTEXT_H

#include "ChatCommandTrigger.h"
#include "NamedObjectContext.h"

class PlayerbotAI;

class ChatTriggerContext : public NamedObjectContext<Trigger>
{
public:
    ChatTriggerContext()
    {
        RegisterNamed<ChatCommandTrigger>("open items");
        RegisterNamed<ChatCommandTrigger>("unlock items");
        RegisterNamed<ChatCommandTrigger>("unlock traded item");
        RegisterNamed<ChatCommandTrigger>("lockpick");
        RegisterNamed<ChatCommandTrigger>("quests");
        RegisterNamed<ChatCommandTrigger>("stats");
        RegisterNamed<ChatCommandTrigger>("leave");
        Register<ChatCommandTrigger>("rep", "reputation");
        RegisterNamed<ChatCommandTrigger>("reputation");
        RegisterNamed<ChatCommandTrigger>("pvp stats");
        RegisterNamed<ChatCommandTrigger>("log");
        RegisterNamed<ChatCommandTrigger>("los");
        RegisterNamed<ChatCommandTrigger>("rpg status");
        RegisterNamed<ChatCommandTrigger>("rpg do quest");
        RegisterNamed<ChatCommandTrigger>("aura");
        RegisterNamed<ChatCommandTrigger>("drop");
        RegisterNamed<ChatCommandTrigger>("share");
        RegisterNamed<ChatCommandTrigger>("q");
        RegisterNamed<ChatCommandTrigger>("ll");
        RegisterNamed<ChatCommandTrigger>("ss");
        Register<ChatCommandTrigger>("loot all", "add all loot");
        RegisterNamed<ChatCommandTrigger>("add all loot");
        RegisterNamed<ChatCommandTrigger>("release");
        RegisterNamed<ChatCommandTrigger>("teleport");
        RegisterNamed<ChatCommandTrigger>("taxi");
        RegisterNamed<ChatCommandTrigger>("repair");
        RegisterNamed<ChatCommandTrigger>("emblems");
        Register<ChatCommandTrigger>("u", "use");
        RegisterNamed<ChatCommandTrigger>("use");
        RegisterNamed<ChatCommandTrigger>("c");
        Register<ChatCommandTrigger>("items", "c");
        Register<ChatCommandTrigger>("inventory", "c");
        Register<ChatCommandTrigger>("inv", "c");
        RegisterNamed<ChatCommandTrigger>("e");
        Register<ChatCommandTrigger>("equip", "e");
        RegisterNamed<ChatCommandTrigger>("ue");
        RegisterNamed<ChatCommandTrigger>("s");
        RegisterNamed<ChatCommandTrigger>("b");
        RegisterNamed<ChatCommandTrigger>("r");
        RegisterNamed<ChatCommandTrigger>("t");
        RegisterNamed<ChatCommandTrigger>("nt");
        RegisterNamed<ChatCommandTrigger>("talents");
        RegisterNamed<ChatCommandTrigger>("spells");
        RegisterNamed<ChatCommandTrigger>("co");
        RegisterNamed<ChatCommandTrigger>("nc");
        RegisterNamed<ChatCommandTrigger>("de");
        RegisterNamed<ChatCommandTrigger>("trainer");
        RegisterNamed<ChatCommandTrigger>("maintenance");
        RegisterNamed<ChatCommandTrigger>("remove glyph");
        RegisterNamed<ChatCommandTrigger>("autogear");
        RegisterNamed<ChatCommandTrigger>("autogear bis");
        RegisterNamed<ChatCommandTrigger>("equip upgrade");
        RegisterNamed<ChatCommandTrigger>("attack");
        RegisterNamed<ChatCommandTrigger>("pull");
        RegisterNamed<ChatCommandTrigger>("pull back");
        RegisterNamed<ChatCommandTrigger>("pull rti");
        RegisterNamed<ChatCommandTrigger>("chat");
        RegisterNamed<ChatCommandTrigger>("accept");
        RegisterNamed<ChatCommandTrigger>("home");
        RegisterNamed<ChatCommandTrigger>("reset botAI");
        RegisterNamed<ChatCommandTrigger>("destroy");
        RegisterNamed<ChatCommandTrigger>("emote");
        RegisterNamed<ChatCommandTrigger>("buff");
        RegisterNamed<ChatCommandTrigger>("help");
        RegisterNamed<ChatCommandTrigger>("gb");
        Register<ChatCommandTrigger>("gbank", "gb");
        RegisterNamed<ChatCommandTrigger>("bank");
        RegisterNamed<ChatCommandTrigger>("follow");
        RegisterNamed<ChatCommandTrigger>("move from group");
        RegisterNamed<ChatCommandTrigger>("stay");
        RegisterNamed<ChatCommandTrigger>("flee");
        RegisterNamed<ChatCommandTrigger>("grind");
        RegisterNamed<ChatCommandTrigger>("tank attack");
        RegisterNamed<ChatCommandTrigger>("talk");
        RegisterNamed<ChatCommandTrigger>("enter vehicle");
        RegisterNamed<ChatCommandTrigger>("leave vehicle");
        RegisterNamed<ChatCommandTrigger>("cast");
        RegisterNamed<ChatCommandTrigger>("castnc");
        RegisterNamed<ChatCommandTrigger>("invite");
        RegisterNamed<ChatCommandTrigger>("lfg");
        RegisterNamed<ChatCommandTrigger>("spell");
        RegisterNamed<ChatCommandTrigger>("rti");
        RegisterNamed<ChatCommandTrigger>("revive");
        RegisterNamed<ChatCommandTrigger>("runaway");
        RegisterNamed<ChatCommandTrigger>("warning");
        RegisterNamed<ChatCommandTrigger>("position");
        RegisterNamed<ChatCommandTrigger>("summon");
        RegisterNamed<ChatCommandTrigger>("ritual");
        RegisterNamed<ChatCommandTrigger>("who");
        RegisterNamed<ChatCommandTrigger>("max dps");
        RegisterNamed<ChatCommandTrigger>("attackers");
        RegisterNamed<ChatCommandTrigger>("target");
        RegisterNamed<ChatCommandTrigger>("target me");
        RegisterNamed<ChatCommandTrigger>("formation");
        RegisterNamed<ChatCommandTrigger>("cancel tree form");
        RegisterNamed<ChatCommandTrigger>("cancel travel form");
        RegisterNamed<ChatCommandTrigger>("cancel bear form");
        RegisterNamed<ChatCommandTrigger>("cancel dire bear form");
        RegisterNamed<ChatCommandTrigger>("cancel cat form");
        RegisterNamed<ChatCommandTrigger>("cancel moonkin form");
        RegisterNamed<ChatCommandTrigger>("cancel aquatic form");
        RegisterNamed<ChatCommandTrigger>("sendmail");
        RegisterNamed<ChatCommandTrigger>("mail");
        RegisterNamed<ChatCommandTrigger>("outfit");
        RegisterNamed<ChatCommandTrigger>("go");
        Register<ChatCommandTrigger>("ready", "ready check");
        RegisterNamed<ChatCommandTrigger>("rebuff");
        RegisterNamed<ChatCommandTrigger>("debug");
        RegisterNamed<ChatCommandTrigger>("cdebug");
        RegisterNamed<ChatCommandTrigger>("cs");
        RegisterNamed<ChatCommandTrigger>("wts");

        // "hire" is not registered because HireAction uses the bot after logging it out, when it
        // is already deleted.
        RegisterNamed<ChatCommandTrigger>("craft");
        RegisterNamed<ChatCommandTrigger>("flag");
        RegisterNamed<ChatCommandTrigger>("range");
        RegisterNamed<ChatCommandTrigger>("ra");
        RegisterNamed<ChatCommandTrigger>("give leader");
        RegisterNamed<ChatCommandTrigger>("cheat");
        RegisterNamed<ChatCommandTrigger>("ginvite");
        RegisterNamed<ChatCommandTrigger>("guild promote");
        RegisterNamed<ChatCommandTrigger>("guild demote");
        RegisterNamed<ChatCommandTrigger>("guild remove");
        RegisterNamed<ChatCommandTrigger>("guild leave");
        RegisterNamed<ChatCommandTrigger>("rtsc");
        RegisterNamed<ChatCommandTrigger>("drink");
        RegisterNamed<ChatCommandTrigger>("eat");
        RegisterNamed<ChatCommandTrigger>("dps");
        RegisterNamed<ChatCommandTrigger>("disperse");
        RegisterNamed<ChatCommandTrigger>("calc");
        RegisterNamed<ChatCommandTrigger>("qi");
        RegisterNamed<ChatCommandTrigger>("wipe");
        RegisterNamed<ChatCommandTrigger>("tame");
        RegisterNamed<ChatCommandTrigger>("glyphs");  // Added for custom Glyphs
        RegisterNamed<ChatCommandTrigger>("glyph equip");  // Added for custom Glyphs
        RegisterNamed<ChatCommandTrigger>("pet");
        RegisterNamed<ChatCommandTrigger>("pet attack");
        RegisterNamed<ChatCommandTrigger>("ritual of souls");
        RegisterNamed<ChatCommandTrigger>("roll");
        RegisterNamed<ChatCommandTrigger>("wait for attack time");
        RegisterNamed<ChatCommandTrigger>("focus heal");
    }
};

#endif
