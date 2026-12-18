/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_GUILDVALUES_H
#define PLAYERBOTS_GUILDVALUES_H

#include <atomic>
#include <map>
#include <mutex>
#include <unordered_set>

#include "ObjectGuid.h"
#include "Value.h"

class PlayerbotAI;

// World-thread snapshot of PetitionMgr data, refreshed from Playerbots::OnUpdate.
class PetitionSnapshot
{
public:
    static PetitionSnapshot& Instance();

    void Refresh();
    void RequestRefresh() const;
    bool GetPetitionType(ObjectGuid petitionGuid, uint8& type) const;
    uint8 GetSignatureCount(ObjectGuid petitionGuid) const;
    std::unordered_set<uint32> GetSignatureAccounts(ObjectGuid petitionGuid) const;
    std::unordered_set<ObjectGuid> GetSignatureCharacters(ObjectGuid petitionGuid) const;

private:
    PetitionSnapshot() = default;

    mutable std::mutex _mutex;
    std::map<ObjectGuid, uint8> _petitionTypes;
    std::map<ObjectGuid, uint8> _signatureCounts;
    std::map<ObjectGuid, std::unordered_set<uint32>> _signatureAccounts;
    std::map<ObjectGuid, std::unordered_set<ObjectGuid>> _signatureCharacters;
    mutable std::atomic<bool> _refreshRequested{false};
    bool _refreshed = false;
    uint32 _lastRefresh = 0;
};

class PetitionSignsValue : public CalculatedValue<uint8>
{
public:
    static constexpr uint32 CheckIntervalMs = 1000;

    PetitionSignsValue(PlayerbotAI* botAI) : CalculatedValue<uint8>(botAI, "petition signs", CheckIntervalMs) {}

    uint8 Calculate();
};

#endif
