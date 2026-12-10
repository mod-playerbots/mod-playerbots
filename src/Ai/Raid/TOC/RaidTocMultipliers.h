
#ifndef PLAYERBOTS_RAIDTOCMULTIPLIERS_H
#define PLAYERBOTS_RAIDTOCMULTIPLIERS_H

#include "Multiplier.h"

class PlayerbotAI;

class TocStarfallMultiplier : public Multiplier
{
public:
    TocStarfallMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "toc starfall multiplier") {}
    float GetValue(Action* action) override;
};

#endif
