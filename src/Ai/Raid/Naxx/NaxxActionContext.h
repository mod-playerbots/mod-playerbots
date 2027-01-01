/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NAXXACTIONCONTEXT_H
#define PLAYERBOTS_NAXXACTIONCONTEXT_H

#include "Action.h"
#include "NamedObjectContext.h"
#include "NaxxActions.h"

class RaidNaxxActionContext : public NamedObjectContext<Action>
{
public:
    RaidNaxxActionContext()
    {
        Register<GrobbulusGoBehindAction>("grobbulus go behind the boss");
        Register<GrobbulusRotateAction>("rotate grobbulus");
        Register<GrobbulusMoveCenterAction>("grobbulus move center");
        Register<GrobbulusMoveAwayAction>("grobbulus move away");

        Register<HeiganDanceAction>("heigan dance melee", false);
        Register<HeiganDanceAction>("heigan dance ranged", true);
        Register<ThaddiusAttackNearestPetAction>("thaddius attack nearest pet");
        Register<ThaddiusMoveToPlatformAction>("thaddius move to platform");
        Register<ThaddiusMovePolarityAction>("thaddius move polarity");

        Register<RazuviousUseObedienceCrystalAction>("razuvious use obedience crystal");
        Register<RazuviousTargetAction>("razuvious target");

        Register<FourHorsemenAttractAlternativelyAction>("four horsemen attract alternatively");
        Register<FourHorsemenAttackInOrderAction>("four horsemen attack in order");

        Register<SapphironGroundPositionAction>("sapphiron ground position");
        Register<SapphironFlightPositionAction>("sapphiron flight position");

        Register<KelthuzadChooseTargetAction>("kel'thuzad choose target");
        Register<KelthuzadPositionAction>("kel'thuzad position");

        Register<AnubrekhanChooseTargetAction>("anub'rekhan choose target");
        Register<AnubrekhanPositionAction>("anub'rekhan position");

        Register<GluthChooseTargetAction>("gluth choose target");
        Register<GluthPositionAction>("gluth position");
        Register<GluthSlowdownAction>("gluth slowdown");

        Register<LoathebPositionAction>("loatheb position");
        Register<LoathebChooseTargetAction>("loatheb choose target");
    }
};

#endif
