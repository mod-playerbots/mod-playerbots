/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Threat.h"
#include "EncounterHelpers.h"
#include "GenericSpellActions.h"
#include "UldScripts.h"
#include "WarlockActions.h"
#include "XT002State.h"
#include "XT002Tanks.h"

namespace UldXT002
{
bool ThreatBraked(Player* bot, Unit* xt002)
{
    XT002View& view = ViewOf(bot);
    if (!view.dps)
        return false;

    return Once(view.braked,
                [&]
                {
                    bool brake = false;
                    Player* holder = view.xt002 ? TankRolesOf(bot).holder : TankRolesFor(bot, xt002).holder;
                    if (holder && bot->IsAlive() && xt002->IsAlive() && xt002->IsInCombat() &&
                        xt002->CanHaveThreatList())
                    {
                        float const share = Latched(bot, &XT002State::braked) ? ULDUAR_XT002_THREAT_RELEASE
                                                                              : ULDUAR_XT002_THREAT_CAP;
                        ThreatManager& threat = xt002->GetThreatMgr();
                        brake = threat.GetThreat(bot) >= share * threat.GetThreat(holder);
                    }
                    return Relatch(bot, &XT002State::braked, brake);
                });
}

bool VetoPastHolder(Player* bot, Action* action, RaidSplashCache& splash)
{
    XT002View const& view = ViewOf(bot);
    if (!action || !view.dps || EncounterHelpers::GetDpsHoldValue(bot, action) > 0.0f ||
        dynamic_cast<CastHealingSpellAction*>(action) || dynamic_cast<CastSoulshatterAction*>(action))
        return false;

    Unit* target = action->GetTarget();
    Unit* aimed = target ? target : CurrentTargetOf(bot);
    if (aimed && aimed->GetEntry() == NPC_XT002)
        return ThreatBraked(bot, aimed);

    if (!IsRaidAreaDamage(AiOf(bot), action, splash))
        return false;

    Unit* xt002 = view.xt002;
    if (!xt002 || Submerged(xt002) || !ThreatBraked(bot, xt002))
        return false;

    return xt002->GetExactDist2d(bot) <= ULDUAR_XT002_AREA_THREAT_REACH ||
           (aimed && xt002->GetExactDist2d(aimed) <= ULDUAR_XT002_AREA_THREAT_REACH);
}

Player* RedirectTank(Player* bot)
{
    Unit* xt002 = ViewOf(bot).xt002;
    if ((bot->getClass() != CLASS_HUNTER && bot->getClass() != CLASS_ROGUE) || !xt002 || Submerged(xt002))
        return nullptr;

    XT002TankRoles const& roles = TankRolesOf(bot);
    Player* tank =
        NearestAdd(bot, PB_NPC_XT002_PUMMELLER, ULDUAR_XT002_ADD_LEASH_RADIUS) ? roles.pummeller : roles.holder;
    return tank != bot ? tank : nullptr;
}

bool RedirectThreat(Player* bot)
{
    Player* tank = RedirectTank(bot);
    if (!tank)
        return false;

    PlayerbotAI* botAI = AiOf(bot);
    char const* redirect = bot->getClass() == CLASS_ROGUE ? "tricks of the trade" : "misdirection";
    if (botAI->CanCastSpell(redirect, tank))
        return botAI->CastSpell(redirect, tank);

    Unit* xt002 = ViewOf(bot).xt002;
    return bot->HasAura(SPELL_MISDIRECTION) && botAI->CanCastSpell("steady shot", xt002) &&
           botAI->CastSpell("steady shot", xt002);
}
}
