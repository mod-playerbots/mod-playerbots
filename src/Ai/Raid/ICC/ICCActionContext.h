/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ICCACTIONCONTEXT_H
#define PLAYERBOTS_ICCACTIONCONTEXT_H

#include "Action.h"
#include "ICCActions.h"
#include "NamedObjectContext.h"

class RaidIccActionContext : public NamedObjectContext<Action>
{
public:
    RaidIccActionContext()
    {
        Register<IccLmTankPositionAction>("icc lm tank position");
        Register<IccSpikeAction>("icc spike");

        Register<IccDarkReckoningAction>("icc dark reckoning");
        Register<IccRangedPositionLadyDeathwhisperAction>("icc ranged position lady deathwhisper");
        Register<IccAddsLadyDeathwhisperAction>("icc adds lady deathwhisper");
        Register<IccShadeLadyDeathwhisperAction>("icc shade lady deathwhisper");

        Register<IccRottingFrostGiantTankPositionAction>("icc rotting frost giant tank position");
        Register<IccCannonFireAction>("icc cannon fire");
        Register<IccGunshipEnterCannonAction>("icc gunship enter cannon");
        Register<IccGunshipRocketJumpAction>("icc gunship rocket jump");
        Register<IccGunshipRocketPackSetupAction>("icc gunship rocket pack setup");

        Register<IccDbsTankPositionAction>("icc dbs tank position");
        Register<IccAddsDbsAction>("icc adds dbs");

        Register<IccDogsTankPositionAction>("icc dogs tank position");

        Register<IccFestergutGroupPositionAction>("icc festergut group position");
        Register<IccFestergutSporeAction>("icc festergut spore");
        Register<IccFestergutAvoidMalleableGooAction>("icc festergut avoid malleable goo");

        Register<IccRotfaceTankPositionAction>("icc rotface tank position");
        Register<IccRotfaceGroupPositionAction>("icc rotface group position");
        Register<IccRotfaceMoveAwayFromExplosionAction>("icc rotface move away from explosion");
        Register<IccRotfaceAvoidVileGasAction>("icc rotface avoid vile gas");

        Register<IccPutricideMutatedPlagueAction>("icc putricide mutated plague");
        Register<IccPutricideVolatileOozeAction>("icc putricide volatile ooze");
        Register<IccPutricideGasCloudAction>("icc putricide gas cloud");
        Register<IccPutricideGrowingOozePuddleAction>("icc putricide growing ooze puddle");
        Register<IccPutricideAvoidMalleableGooAction>("icc putricide avoid malleable goo");
        Register<IccPutricideAbominationAction>("icc putricide abomination");

        Register<IccBpcKelesethTankAction>("icc bpc keleseth tank");
        Register<IccBpcMainTankAction>("icc bpc main tank");
        Register<IccBpcEmpoweredVortexAction>("icc bpc empowered vortex");
        Register<IccBpcKineticBombAction>("icc bpc kinetic bomb");
        Register<IccBpcBallOfFlameAction>("icc bpc ball of flame");

        Register<IccBqlGroupPositionAction>("icc bql group position");
        Register<IccBqlPactOfDarkfallenAction>("icc bql pact of darkfallen");
        Register<IccBqlVampiricBiteAction>("icc bql vampiric bite");

        Register<IccValkyreSpearAction>("icc valkyre spear");
        Register<IccSisterSvalnaAction>("icc sister svalna");

        Register<IccValithriaGroupAction>("icc valithria group");
        Register<IccValithriaPortalAction>("icc valithria portal");
        Register<IccValithriaHealAction>("icc valithria heal");
        Register<IccValithriaDreamCloudAction>("icc valithria dream cloud");
        Register<IccValithriaZombieKiteAction>("icc valithria zombie kite");

        Register<IccSindragosaGroupPositionAction>("icc sindragosa group position");
        Register<IccSindragosaFrostBeaconAction>("icc sindragosa frost beacon");
        Register<IccSindragosaHotAction>("icc sindragosa hot");
        Register<IccSindragosaBlisteringColdAction>("icc sindragosa blistering cold");
        Register<IccSindragosaUnchainedMagicAction>("icc sindragosa unchained magic");
        Register<IccSindragosaChilledToTheBoneAction>("icc sindragosa chilled to the bone");
        Register<IccSindragosaMysticBuffetAction>("icc sindragosa mystic buffet");
        Register<IccSindragosaFrostBombAction>("icc sindragosa frost bomb");

        Register<IccLichKingShadowTrapAction>("icc lich king shadow trap");
        Register<IccLichKingNecroticPlagueAction>("icc lich king necrotic plague");
        Register<IccLichKingWinterAction>("icc lich king winter");
        Register<IccLichKingAddsAction>("icc lich king adds");
        Register<IccLichKingSpiritBombAction>("icc lich king spirit bomb");
    }
};

#endif
