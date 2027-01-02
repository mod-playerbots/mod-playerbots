/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_DUNGEONSTRATEGYCONTEXT_H
#define PLAYERBOTS_DUNGEONSTRATEGYCONTEXT_H

#include "ACStrategy.h"
#include "AKStrategy.h"
#include "ANStrategy.h"
#include "CoSStrategy.h"
#include "DTKStrategy.h"
#include "FoSStrategy.h"
#include "GDStrategy.h"
#include "HoLStrategy.h"
#include "HoSStrategy.h"
#include "MaraStrategy.h"
#include "MechStrategy.h"
#include "MgTStrategy.h"
#include "NexStrategy.h"
#include "OCStrategy.h"
#include "PoSStrategy.h"
#include "RampStrategy.h"
#include "SethStrategy.h"
#include "Strategy.h"
#include "TOCStrategy.h"
#include "UBStrategy.h"
#include "UKStrategy.h"
#include "UPStrategy.h"
#include "VHStrategy.h"

class DungeonStrategyContext : public NamedObjectContext<Strategy>
{
public:
    DungeonStrategyContext() : NamedObjectContext<Strategy>(false, true)
    {
        // Vanilla
        Register<VanillaDungeonMaraudonStrategy>("maraudon");  // Maraudon

        // Burning Crusade
        Register<TbcDungeonAuchenaiCryptsStrategy>("tbc-ac");  // Auchindoun: Auchenai Crypts
        Register<TbcDungeonSethekkHallsStrategy>("tbc-seth");  // Auchindoun: Sethekk Halls
        Register<TbcDungeonMechanarStrategy>("tbc-mech");  // Tempest Keep: The Mechanar
        Register<TbcDungeonUnderbogStrategy>("tbc-ub");  // Coilfang Reservoir: The Underbog
        Register<TbcDungeonMagistersTerraceStrategy>("tbc-mgt");  // Magisters' Terrace
        // Hellfire Citadel: Hellfire Ramparts
        Register<TbcDungeonHellfireRampartsStrategy>("tbc-ramp");

        // Wrath of the Lich King
        Register<WotlkDungeonUKStrategy>("wotlk-uk");  // Utgarde Keep
        Register<WotlkDungeonNexStrategy>("wotlk-nex");  // The Nexus
        Register<WotlkDungeonANStrategy>("wotlk-an");  // Azjol-Nerub
        Register<WotlkDungeonOKStrategy>("wotlk-ok");  // Ahn'kahet: The Old Kingdom
        Register<WotlkDungeonDTKStrategy>("wotlk-dtk");  // Drak'Tharon Keep
        Register<WotlkDungeonVHStrategy>("wotlk-vh");  // The Violet Hold
        Register<WotlkDungeonGDStrategy>("wotlk-gd");  // Gundrak
        Register<WotlkDungeonHoSStrategy>("wotlk-hos");  // Halls of Stone
        Register<WotlkDungeonHoLStrategy>("wotlk-hol");  // Halls of Lightning
        Register<WotlkDungeonOccStrategy>("wotlk-occ");  // The Oculus
        Register<WotlkDungeonUPStrategy>("wotlk-up");  // Utgarde Pinnacle
        Register<WotlkDungeonCoSStrategy>("wotlk-cos");  // The Culling of Stratholme
        Register<WotlkDungeonToCStrategy>("wotlk-toc");  // Trial of the Champion
        Register<WotlkDungeonPoSStrategy>("wotlk-pos");  // Pit of Saron
        Register<WotlkDungeonFoSStrategy>("wotlk-fos");  // The Forge of Souls
    }
};

#endif
