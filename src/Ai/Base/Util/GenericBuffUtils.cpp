/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GenericBuffUtils.h"
#include "AiObjectContext.h"
#include "BossAuraTriggers.h"
#include "GameTime.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"
#include "Value.h"

namespace ai::buff
{
    bool IsWithinPostLoginBuffGrace(Player* player)
    {
        if (!player)
            return false;

        constexpr uint32 POST_LOGIN_BUFF_GRACE_MS = 5 * IN_MILLISECONDS;
        return getMSTimeDiff(
            player->GetInGameTime(), GameTime::GetGameTimeMS().count()) < POST_LOGIN_BUFF_GRACE_MS;
    }

    bool IsGroupEligibleForBuffMode(Group const* group, AutoPartyBuffMode mode)
    {
        if (!group)
            return false;

        switch (mode)
        {
            case AutoPartyBuffMode::RAID_ONLY:
                return group->isRaidGroup();
            case AutoPartyBuffMode::GROUP_OR_RAID:
                return true;
            case AutoPartyBuffMode::DISABLED:
                return false;
        }

        return false;
    }

    bool BuffBelowRefreshTarget(PlayerbotAI* botAI, Aura* aura, uint32 baseBeforeDuration)
    {
        if (!aura)
            return true;

        return botAI->forceRebuff.BuffBelowRefreshTarget(
            aura->GetDuration(), aura->GetMaxDuration(), baseBeforeDuration);
    }

    static bool HasEnoughSameMapMissingPlayersForGroupVariant(
        Player* bot, PlayerbotAI* botAI, std::string const& baseName,
        std::string const& groupName, SpellInfo const* groupSpellInfo, uint32 requiredCount = 3)
    {
        Group* group = bot->GetGroup();
        if (!group)
            return false;

        uint32 missingCount = 0;
        for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
        {
            Player* member = gref->GetSource();
            if (!member || !member->IsInWorld() || !member->IsAlive() ||
                member->GetMap() != bot->GetMap() || !groupSpellInfo->GetAuraRankForLevel(member->GetLevel()))
            {
                continue;
            }

            if (!BuffBelowRefreshTarget(botAI, botAI->GetAura(baseName, member), 0) ||
                !BuffBelowRefreshTarget(botAI, botAI->GetAura(groupName, member), 0))
                continue;

            if (++missingCount >= requiredCount)
                return true;
        }

        return false;
    }

    static bool IsEligibleGroupForPartyBuffs(Group const* group)
    {
        return IsGroupEligibleForBuffMode(group, sPlayerbotAIConfig.AutoPartyBuffs);
    }

    bool IsGroupVariantEnabled(Player* bot, std::string const& name)
    {
        if (!IsEligibleGroupForPartyBuffs(bot->GetGroup()))
            return false;

        return !GroupVariantFor(name).empty();
    }

    std::string MakeAuraQualifierForBuff(std::string const& name)
    {
        // Paladin
        if (name == "blessing of kings")        return "blessing of kings,greater blessing of kings";
        if (name == "blessing of might")        return "blessing of might,greater blessing of might";
        if (name == "blessing of wisdom")       return "blessing of wisdom,greater blessing of wisdom";
        if (name == "blessing of sanctuary")    return "blessing of sanctuary,greater blessing of sanctuary";
        // Druid
        if (name == "mark of the wild")         return "mark of the wild,gift of the wild";
        // Mage
        if (name == "arcane intellect")         return "arcane intellect,arcane brilliance";
        // Priest
        if (name == "power word: fortitude")    return "power word: fortitude,prayer of fortitude";
        if (name == "divine spirit")            return "divine spirit,prayer of spirit";
        if (name == "shadow protection")        return "shadow protection,prayer of shadow protection";

        return name;
    }

    std::string GroupVariantFor(std::string const& name)
    {
        // Druid
        if (name == "mark of the wild")         return "gift of the wild";
        // Mage
        if (name == "arcane intellect")         return "arcane brilliance";
        // Priest
        if (name == "power word: fortitude")    return "prayer of fortitude";
        if (name == "divine spirit")            return "prayer of spirit";
        if (name == "shadow protection")        return "prayer of shadow protection";

        // Paladin blessings are intentionally not included here because they are
        // coordinated by the auto greater blessing system instead.
        return std::string();
    }

    bool NeedsPostLoginBuffGrace(std::string const& name)
    {
        static char const* const trackedBuffs[] = {
            "mark of the wild",
            "arcane intellect",
            "power word: fortitude",
            "prayer of fortitude",
            "divine spirit",
            "prayer of spirit",
            "shadow protection",
            "prayer of shadow protection",
            "blessing of kings",
            "blessing of might",
            "blessing of wisdom",
            "blessing of sanctuary"
        };

        for (char const* trackedBuff : trackedBuffs)
        {
            if (name.find(trackedBuff) != std::string::npos)
                return true;
        }

        return false;
    }

    bool ShouldDeferPartyBuffEvaluationForRecentLogin(
        Player* bot, Unit* target, std::string const& spell)
    {
        if (!NeedsPostLoginBuffGrace(spell))
            return false;

        if (IsWithinPostLoginBuffGrace(bot))
            return true;

        Player* playerTarget = target ? target->ToPlayer() : nullptr;
        return IsWithinPostLoginBuffGrace(playerTarget);
    }

    bool HasRequiredReagents(Player* bot, uint32 spellId)
    {
        if (!spellId)
            return false;

        if (SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId))
        {
            for (int i = 0; i < MAX_SPELL_REAGENTS; ++i)
            {
                if (info->Reagent[i] > 0)
                {
                    uint32 const itemId = info->Reagent[i];
                    int32 const need = info->ReagentCount[i];
                    if ((int32)bot->GetItemCount(itemId, false) < need)
                        return false;
                }
            }
            return true;
        }
        return false;
    }

    void ClearMissingBuffReagentNotice(PlayerbotAI* botAI, std::string const& groupName)
    {
        if (!botAI || groupName.empty())
            return;

        botAI->GetAiObjectContext()
            ->GetValue<MissingBuffReagentNoticeMap&>("missing buff reagent notice")->Get()
            .erase(groupName);
    }

    bool TryAnnounceMissingBuffReagents(
        PlayerbotAI* botAI, std::string const& baseName, std::string const& groupName)
    {
        if (!sPlayerbotAIConfig.TellWhenMissingBuffReagents)
            return false;

        Player* bot = botAI->GetBot();
        if (bot->InBattleground())
            return false;

        auto const cooldownMs = sPlayerbotAIConfig.MissingBuffReagentMessageCooldown * IN_MILLISECONDS;
        auto const now = GameTime::GetGameTimeMS().count();
        auto& noticeTimes = botAI->GetAiObjectContext()
            ->GetValue<MissingBuffReagentNoticeMap&>("missing buff reagent notice")->Get();
        auto const noticeIt = noticeTimes.find(groupName);

        if (cooldownMs && noticeIt != noticeTimes.end() &&
            getMSTimeDiff(noticeIt->second, now) < cooldownMs)
        {
            return false;
        }

        std::map<std::string, std::string> placeholders = {
            {"%base_spell", baseName},
            {"%group_spell", groupName}
        };

        std::string const message = PlayerbotTextMgr::instance().GetBotTextOrDefault(
            "missing_group_buff_reagent",
            "I am out of reagents for %group_spell and am casting %base_spell instead.",
            placeholders);

        Group* group = bot->GetGroup();
        if (!group)
            return false;

        const bool announced =
            group->isRaidGroup() ? botAI->SayToRaid(message) : botAI->SayToParty(message);

        if (announced)
            noticeTimes[groupName] = now;

        return announced;
    }

    std::string UpgradeToGroupIfAppropriate(
        Player* bot,
        PlayerbotAI* botAI,
        std::string const& baseName,
        std::string* outMissingReagentGroupName)
    {
        if (outMissingReagentGroupName)
            outMissingReagentGroupName->clear();

        if (!IsGroupVariantEnabled(bot, baseName))
            return baseName;

        std::string const groupName = GroupVariantFor(baseName);
        if (groupName.empty())
            return baseName;

        uint32 const groupSpellId = botAI->GetAiObjectContext()
            ->GetValue<uint32>("spell id", groupName)->Get();
        SpellInfo const* groupSpellInfo = sSpellMgr->GetSpellInfo(groupSpellId);
        if (!groupSpellInfo)
            return baseName;

        // Prefer singles until at least three living, in-world group members on the bot's map
        // can receive the group buff and are missing both variants.
        if (!HasEnoughSameMapMissingPlayersForGroupVariant(bot, botAI, baseName, groupName, groupSpellInfo))
            return baseName;

        if (HasRequiredReagents(bot, groupSpellId))
        {
            ClearMissingBuffReagentNotice(botAI, groupName);
            return groupName;
        }

        if (outMissingReagentGroupName)
            *outMissingReagentGroupName = groupName;

        return baseName;
    }

    Unit* FindBossByName(PlayerbotAI* botAI, std::string const& bossName)
    {
        for (ObjectGuid const& guid :
             botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get())
        {
            Unit* unit = botAI->GetUnit(guid);
            if (!unit)
                continue;

            std::wstring wnamepart;
            if (!Utf8toWStr(unit->GetName(), wnamepart))
                continue;

            wstrToLower(wnamepart);
            if (bossName.length() == wnamepart.length() && Utf8FitTo(bossName, wnamepart))
                return unit;
        }

        return nullptr;
    }

    Player* GetNatureResistanceHunter(PlayerbotAI* botAI, Player* bot)
    {
        Group* group = bot ? bot->GetGroup() : nullptr;
        if (!group || !group->isRaidGroup())
            return nullptr;

        static uint32 const ranks[] = {SPELL_ASPECT_OF_THE_WILD_RANK_4, SPELL_ASPECT_OF_THE_WILD_RANK_3,
                                       SPELL_ASPECT_OF_THE_WILD_RANK_2, SPELL_ASPECT_OF_THE_WILD_RANK_1};

        // Eligible only above the mana Aspect of the Viper takes over at, so the role moves on a real mana
        // swing. The last fallback ignores that: the raid's resistance beats one hunter's mana.
        uint32 const viperManaPct = sPlayerbotAIConfig.LowMana / 2;
        Player* auraHolder = nullptr;
        Player* staleHolder = nullptr;
        Player* firstEligible = nullptr;
        Player* firstCandidate = nullptr;

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsAlive() || member->getClass() != CLASS_HUNTER || !member->IsInMap(bot))
                continue;

            // Wild lands on every raid member in range, so only the member's own cast makes it the holder
            bool knows = false;
            bool hasWild = false;
            for (uint32 rank : ranks)
            {
                knows = knows || member->HasActiveSpell(rank);
                hasWild = hasWild || member->HasAura(rank, member->GetGUID());
            }

            if (!knows)
                continue;

            // A real player can't be told to cast it, so they only count while they have it up
            if (!hasWild && !GET_PLAYERBOT_AI(member))
                continue;

            if (!firstCandidate)
                firstCandidate = member;

            if (botAI->HasAura("aspect of the viper", member) || member->GetPowerPct(POWER_MANA) < viperManaPct)
            {
                if (!staleHolder && hasWild)
                    staleHolder = member;

                continue;
            }

            if (!firstEligible)
                firstEligible = member;

            if (!auraHolder && hasWild)
                auraHolder = member;
        }

        if (auraHolder)
            return auraHolder;

        // A holder too low for the role keeps the aura until Viper replaces it, a second copy adds nothing. With
        // nobody else eligible it stays the holder, or the role flips between Wild and Viper every GCD.
        if (staleHolder)
            return firstEligible ? nullptr : staleHolder;

        return firstEligible ? firstEligible : firstCandidate;
    }

    bool HasNatureResistanceDuty(PlayerbotAI* botAI, Player* bot, std::string const& bossName)
    {
        // the pick first, it's cheaper than the boss search
        if (!bot->IsInCombat() || GetNatureResistanceHunter(botAI, bot) != bot)
            return false;

        Unit* boss = FindBossByName(botAI, bossName);
        return boss && boss->IsAlive() && boss->IsInCombat() && !boss->IsFriendlyTo(bot);
    }
}

namespace ai::spell
{
    bool HasSpellOrCategoryCooldown(Player* bot, uint32 spellId)
    {
        // SpellHistory::HasCooldown already checks the spell's own and its category cooldown.
        return bot->GetSpellHistory()->HasCooldown(spellId);
    }
}
