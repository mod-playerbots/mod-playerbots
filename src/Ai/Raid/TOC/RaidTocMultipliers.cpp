
#include "RaidTocMultipliers.h"
#include "AiObjectContext.h"
#include "Playerbots.h"

float TocStarfallMultiplier::GetValue(Action* action)
{
    if (action->getName() != "starfall")
        return 1.0f;

    Player* bot = botAI->GetBot();
        if (bot->GetMapId() != 649)
        return 1.0f;

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* anub = context->GetValue<Unit*>("find target", "anub'arak")->Get();
    if (!anub || !anub->IsAlive() || !anub->IsInCombat())
        return 1.0f;

    return anub->GetHealthPct() > 30.0f ? 0.0f : 1.0f;
}
