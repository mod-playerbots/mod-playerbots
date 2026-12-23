/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SHAMANFEARCASTERS_H
#define PLAYERBOTS_SHAMANFEARCASTERS_H

#include "Define.h"
#include <unordered_set>

// Dungeon and raid creatures that fear, sleep or seduce players. The list omits creatures that only take control of
// a player (Tremor Totem cannot free that player) and those for which an encounter strategy places Tremor Totem.
inline std::unordered_set<uint32> const FEAR_CASTERS = {
    // Vanilla dungeons
    642,                                       // Deadmines: Sneed's Shredder
    3654, 3669, 3670, 3671, 3673, 3840, 5056,  // Wailing Caverns: Mutanus, lords, Druid of the Fang, Deviate Dreadfang
    14682,                                     // Shadowfang Keep: Sever
    1663,                                      // Stockade: Dextren Ward
    4832,                                      // Blackfathom Deeps: Kelris
    6490,                                      // Scarlet Monastery: Azshir
    4863,                                      // Uldaman: Jadespine Basilisk
    7275,                                      // Zul'Farrak: Sezz'ziz
    5271, 5280, 8657,                          // Sunken Temple: Atal'ai Deathwalker, Nightmare Wyrmkin, Succubus
    12201, 13601,                              // Maraudon: Theradras, Gizlock
    9018, 16059,                               // Blackrock Depths: Gerstahn, Theldren
    10430, 10584, 16080,                       // Blackrock Spire: The Beast, Urok, Mor Grayhoof
    11445, 14324, 14325, 14506,                // Dire Maul: Gordok Captain, Cho'Rush, Kromcrush, Hel'nurath
    10409, 10558, 10812, 10813, 11143,         // Stratholme: Screecher, Forresten, Dathrohan, Balnazzar, Malown
    16102, 16103,                              // Stratholme: Sothos, Spirit of Jarien
    10470, 10502, 10508,                       // Scholomance: Neophyte, Illucia Barov, Ras Frostwhisper
    // Vanilla raids
    11982,                                     // Molten Core: Magmadar
    10184,                                     // Onyxia
    10162, 11583,                              // Blackwing Lair: Victor Nefarius, Nefarian
    11339, 11352, 11359, 11830,                // Zul'Gurub: Shadow Hunter, Berserker, Soulflayer, Priest
    11382, 14517,                              // Zul'Gurub: Mandokir, Jeklik
    15391,                                     // Ruins of Ahn'Qiraj: Qeez
    15246, 15247, 15252, 15311, 15543,         // Temple of Ahn'Qiraj: Mindslayer, Brainwasher, Champion, Warder, Yauj
    // The Burning Crusade dungeons
    17478,                                     // Hellfire Ramparts: Bleeding Hollow Scryer
    17399,                                     // Blood Furnace: Seductress
    16809, 17694,                              // Shattered Halls: O'mrogg, Shadowmoon Darkcaster
    17957, 17801,                              // Slave Pens: Coilfang Champion; Steamvault: Coilfang Siren
    19307, 18373,                              // Mana-Tombs: Nexus Terror; Auchenai Crypts: Maladaar
    18663, 18731, 18796,                       // Shadow Labyrinth: Maiden of Discipline, Hellmaw, Fel Overseer
    17833, 17848, 21104,                       // Old Hillsbrad: Durnholde Warden, Drake; Black Morass: Rift Keeper
    20990, 19513,                              // Mechanar: Physician; Botanica: Fear-Shrieker
    20875, 20912,                              // Arcatraz: Negaton Screamer, Skyriss
    24697,                                     // Magisters' Terrace: Sister of Torment
    // The Burning Crusade raids
    16180, 16461, 16473,                       // Karazhan: Shadikith, Concubine, Spectral Performer
    18831, 21350, 17256,                       // Gruul: Maulgar, Gronn-Priest; Magtheridon: Hellfire Channeler
    21218,                                     // Serpentshrine: Vashj'ir Honor Guard
    22847, 22855, 22959,                       // Black Temple: Primalist, Nightlord, Spellbound Attendant
    23774, 24239, 25370,                       // Zul'Aman: Trainer, Malacrass; Sunwell: Dusk Priest
    // Wrath of the Lich King dungeons
    26796, 26798,                              // The Nexus: Stoutbeard, Kolurg
    26830, 27483,                              // Drak'Tharon: Risen Death Knight, King Dred
    30284, 30414,                              // Ahn'kahet: Bonegrinder, Forgotten One
    28837, 28961,                              // Halls of Lightning: Stormforged Sentinel, Titanium Siegebreaker
    26684, 26696, 26533,                       // Utgarde Pinnacle: Furbolg, Ymirjar Berserker; Stratholme: Mal'Ganis
    34928, 36497,                              // Trial of the Champion: Paletress; Forge of Souls: Bronjahm
    38175,                                     // Halls of Reflection: Ghostly Priest
    // Wrath of the Lich King raids
    33515, 33818,                              // Ulduar: Auriaya, Twilight Adherent
    34441, 34447, 34448, 34450, 34453,         // Trial of the Crusader, Horde: priests, hunter, warlock, warrior
    34466, 34467, 34473, 34474, 34475,         // Trial of the Crusader, Alliance: the same classes
    37534, 37955, 38472, 38485,                // Icecrown: Spinestalker, Lana'thel, Darnavan
    39746                                      // Ruby Sanctum: Zarithrian
};

// The raid creatures above with a fear of 35 yd or more. Tremor Totem removes nothing wider than 10 yd from the others.
inline std::unordered_set<uint32> const WIDE_FEAR_CASTERS = {
    11982, 10184, 11583,                       // Magmadar, Onyxia, Nefarian
    15311, 15543,                              // Temple of Ahn'Qiraj: Warder, Yauj
    22855,                                     // Black Temple: Nightlord
    33515,                                     // Ulduar: Auriaya
    37534, 37955                               // Icecrown: Spinestalker, Lana'thel
};

#endif
