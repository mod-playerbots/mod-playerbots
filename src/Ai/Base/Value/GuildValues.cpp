/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GuildValues.h"
#include "PetitionMgr.h"
#include "Playerbots.h"
#include "Timer.h"
#include <algorithm>
#include <limits>
#include <utility>

namespace
{
constexpr uint32 PETITION_SNAPSHOT_REFRESH_MS = 100;
}

PetitionSnapshot& PetitionSnapshot::Instance()
{
    static PetitionSnapshot instance;
    return instance;
}

void PetitionSnapshot::Refresh()
{
    bool const requested = _refreshRequested.exchange(false, std::memory_order_relaxed);
    uint32 const now = getMSTime();
    if (_refreshed && now - _lastRefresh < PETITION_SNAPSHOT_REFRESH_MS)
    {
        if (requested)
            _refreshRequested.store(true, std::memory_order_relaxed);
        return;
    }
    if (_refreshed && !requested)
        return;

    _refreshed = true;
    _lastRefresh = now;

    std::map<ObjectGuid, uint8> petitionTypes;
    std::map<ObjectGuid, uint8> signatureCounts;
    std::map<ObjectGuid, std::unordered_set<uint32>> signatureAccounts;

    for (auto const& entry : *sPetitionMgr->GetPetitionStore())
        petitionTypes[entry.first] = entry.second.petitionType;

    for (auto const& entry : *sPetitionMgr->GetSignatureStore())
    {
        auto& accounts = signatureAccounts[entry.first];
        for (auto const& signature : entry.second.signatureMap)
            accounts.insert(signature.second);

        signatureCounts[entry.first] =
            static_cast<uint8>(std::min<size_t>(entry.second.signatureMap.size(), std::numeric_limits<uint8>::max()));
    }

    std::lock_guard<std::mutex> lock(_mutex);
    _petitionTypes = std::move(petitionTypes);
    _signatureCounts = std::move(signatureCounts);
    _signatureAccounts = std::move(signatureAccounts);
}

void PetitionSnapshot::RequestRefresh() const
{
    _refreshRequested.store(true, std::memory_order_relaxed);
}

bool PetitionSnapshot::GetPetitionType(ObjectGuid petitionGuid, uint8& type) const
{
    {
        std::lock_guard<std::mutex> lock(_mutex);
        auto const itr = _petitionTypes.find(petitionGuid);
        if (itr != _petitionTypes.end())
        {
            type = itr->second;
            return true;
        }
    }

    RequestRefresh();
    return false;
}

uint8 PetitionSnapshot::GetSignatureCount(ObjectGuid petitionGuid) const
{
    RequestRefresh();
    std::lock_guard<std::mutex> lock(_mutex);
    auto const itr = _signatureCounts.find(petitionGuid);
    return itr == _signatureCounts.end() ? 0 : itr->second;
}

std::unordered_set<uint32> PetitionSnapshot::GetSignatureAccounts(ObjectGuid petitionGuid) const
{
    RequestRefresh();
    std::lock_guard<std::mutex> lock(_mutex);
    auto const itr = _signatureAccounts.find(petitionGuid);
    if (itr == _signatureAccounts.end())
        return {};

    return itr->second;
}

uint8 PetitionSignsValue::Calculate()
{
    if (bot->GetGuildId())
        return 0;

    std::vector<Item*> petitions = AI_VALUE2(std::vector<Item*>, "inventory items", chat->FormatQItem(5863));
    if (petitions.empty())
        return 0;

    return PetitionSnapshot::Instance().GetSignatureCount(petitions.front()->GetGUID());
}
