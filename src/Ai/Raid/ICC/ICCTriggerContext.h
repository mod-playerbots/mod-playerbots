/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ICCTRIGGERCONTEXT_H
#define PLAYERBOTS_ICCTRIGGERCONTEXT_H

#include "ICCTriggers.h"
#include "NamedObjectContext.h"

class RaidIccTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidIccTriggerContext()
    {
        Register<IccLmTrigger>("icc lm");

        Register<IccDarkReckoningTrigger>("icc dark reckoning");
        Register<IccLadyDeathwhisperTrigger>("icc lady deathwhisper");

        Register<IccRottingFrostGiantTankPositionTrigger>("icc rotting frost giant tank position");
        Register<IccInCannonTrigger>("icc in cannon");
        Register<IccGunshipCannonNearTrigger>("icc gunship cannon near");
        Register<IccGunshipRocketJumpTrigger>("icc gunship rocket jump");
        Register<IccGunshipRocketPackSetupTrigger>("icc gunship rocket pack setup");

        Register<IccDbsTrigger>("icc dbs");
        Register<IccDbsMainTankRuneOfBloodTrigger>("icc dbs main tank rune of blood");

        Register<IccDogsTrigger>("icc dogs");

        Register<IccFestergutGroupPositionTrigger>("icc festergut group position");
        Register<IccFestergutSporeTrigger>("icc festergut spore");
        Register<IccFestergutAvoidMalleableGooTrigger>("icc festergut avoid malleable goo");

        Register<IccRotfaceTankPositionTrigger>("icc rotface tank position");
        Register<IccRotfaceGroupPositionTrigger>("icc rotface group position");
        Register<IccRotfaceMoveAwayFromExplosionTrigger>("icc rotface move away from explosion");
        Register<IccRotfaceAvoidVileGasTrigger>("icc rotface avoid vile gas");

        Register<IccPutricideVolatileOozeTrigger>("icc putricide volatile ooze");
        Register<IccPutricideGasCloudTrigger>("icc putricide gas cloud");
        Register<IccPutricideGrowingOozePuddleTrigger>("icc putricide growing ooze puddle");
        Register<IccPutricideMutatedPlagueTrigger>("icc putricide mutated plague");
        Register<IccPutricideMalleableGooTrigger>("icc putricide malleable goo");
        Register<IccPutricideAbominationTrigger>("icc putricide abomination");

        Register<IccBpcKelesethTankTrigger>("icc bpc keleseth tank");
        Register<IccBpcMainTankTrigger>("icc bpc main tank");
        Register<IccBpcEmpoweredVortexTrigger>("icc bpc empowered vortex");
        Register<IccBpcKineticBombTrigger>("icc bpc kinetic bomb");
        Register<IccBpcBallOfFlameTrigger>("icc bpc ball of flame");

        Register<IccBqlGroupPositionTrigger>("icc bql group position");
        Register<IccBqlPactOfDarkfallenTrigger>("icc bql pact of darkfallen");
        Register<IccBqlVampiricBiteTrigger>("icc bql vampiric bite");

        Register<IccValkyreSpearTrigger>("icc valkyre spear");
        Register<IccSisterSvalnaTrigger>("icc sister svalna");

        Register<IccValithriaGroupTrigger>("icc valithria group");
        Register<IccValithriaPortalTrigger>("icc valithria portal");
        Register<IccValithriaHealTrigger>("icc valithria heal");
        Register<IccValithriaDreamCloudTrigger>("icc valithria dream cloud");
        Register<IccValithriaZombieKiteTrigger>("icc valithria zombie kite");

        Register<IccSindragosaGroupPositionTrigger>("icc sindragosa group position");
        Register<IccSindragosaFrostBeaconTrigger>("icc sindragosa frost beacon");
        Register<IccSindragosaHotTrigger>("icc sindragosa hot");
        Register<IccSindragosaBlisteringColdTrigger>("icc sindragosa blistering cold");
        Register<IccSindragosaUnchainedMagicTrigger>("icc sindragosa unchained magic");
        Register<IccSindragosaChilledToTheBoneTrigger>("icc sindragosa chilled to the bone");
        Register<IccSindragosaMysticBuffetTrigger>("icc sindragosa mystic buffet");
        Register<IccSindragosaFrostBombTrigger>("icc sindragosa frost bomb");

        Register<IccLichKingShadowTrapTrigger>("icc lich king shadow trap");
        Register<IccLichKingNecroticPlagueTrigger>("icc lich king necrotic plague");
        Register<IccLichKingWinterTrigger>("icc lich king winter");
        Register<IccLichKingAddsTrigger>("icc lich king adds");
        Register<IccLichKingSpiritBombTrigger>("icc lich king spirit bomb");
    }
};

#endif
