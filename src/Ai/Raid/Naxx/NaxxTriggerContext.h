/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NAXXTRIGGERCONTEXT_H
#define PLAYERBOTS_NAXXTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "NaxxTriggers.h"

class RaidNaxxTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidNaxxTriggerContext()
    {
        Register<MutatingInjectionMeleeTrigger>("mutating injection melee");
        Register<MutatingInjectionRangedTrigger>("mutating injection ranged");
        Register<MutatingInjectionRemovedTrigger>("mutating injection removed");
        Register<GrobbulusCloudTrigger>("grobbulus cloud");
        Register<HeiganMeleeTrigger>("heigan melee");
        Register<HeiganRangedTrigger>("heigan ranged");

        Register<ThaddiusPhasePetTrigger>("thaddius phase pet");
        Register<ThaddiusPhasePetLoseAggroTrigger>("thaddius phase pet lose aggro");
        Register<ThaddiusPhaseTransitionTrigger>("thaddius phase transition");
        Register<ThaddiusPhaseThaddiusTrigger>("thaddius phase thaddius");

        Register<RazuviousTankTrigger>("razuvious tank");
        Register<RazuviousNontankTrigger>("razuvious nontank");

        Register<FourHorsemenAttractorsTrigger>("four horsemen attractors");
        Register<FourHorsemenExceptAttractorsTrigger>("four horsemen except attractors");

        Register<SapphironGroundTrigger>("sapphiron ground");
        Register<SapphironFlightTrigger>("sapphiron flight");

        Register<KelthuzadTrigger>("kel'thuzad");

        Register<AnubrekhanTrigger>("anub'rekhan");
        Register<FaerlinaTrigger>("faerlina");
        Register<MaexxnaTrigger>("maexxna");

        Register<GluthTrigger>("gluth");
        Register<GluthMainTankMortalWoundTrigger>("gluth main tank mortal wound");

        Register<LoathebTrigger>("loatheb");
    }
};

#endif
