/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SILENTSTRATEGY_H
#define PLAYERBOTS_SILENTSTRATEGY_H

#include "Strategy.h"

class PlayerbotAI;

// The bot sends its TellMaster, TellError, say, yell, party and raid lines only when it answers a player.
// PlayerbotAI::IsSilenced and SayAction::isUseful do the checks. The strategy does not stop PlayerbotAI::Whisper,
// direct Player::Say and Yell calls, or guild, world and channel chat.
class SilentStrategy : public Strategy
{
public:
    SilentStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    std::string const getName() override { return "silent"; }
    bool SilencesChat() const override { return true; }
};

#endif
