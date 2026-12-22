#!/usr/bin/env python3
"""Quest objective/credit evidence resolver for the POI destination baker.

Builds, from the world database and Spell.dbc, the set of actual world locations
where a quest objective can be progressed or completed:

* creature/GO spawns for RequiredNpcOrGo slots (including KillCredit fields and
  difficulty-entry aliases);
* kill-credit spells (effects 90/134), SmartAI credit/cast/summon/action-list
  chains, spell scripts and event scripts;
* item sources through creature_questitem/gameobject_questitem, recursive loot
  tables (creature/GO/skinning/pickpocket + reference_loot_template), vendors,
  item_loot containers, created-item spells with target conditions, and item
  use-spell condition targets;
* area triggers, SmartAI/DB-explored events and quest-complete spells;
* quest enders for turn-in POIs.

Nothing in this module modifies the database or server; it is imported by
apps/quest_poi_z_baker/quest_poi_z_baker.py and is safe to run read-only.
"""

from __future__ import annotations

import struct
from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path
from typing import Iterable

from db import sql

QUEST_OBJECTIVES_COUNT = 4
QUEST_ITEM_OBJECTIVES_COUNT = 6
QUEST_SOURCE_ITEM_IDS_COUNT = 4
QUEST_POI_SYNTHETIC_ID = 65535

# ObjectiveIndex semantics (matches the client ComputeBlobQuestObjectives):
#   -1 turn-in, 0..3 RequiredNpcOrGo, 4..9 RequiredItemId,
#   10..13 ItemDrop/source items, 16 exploration/event.
OI_TURNIN = -1
OI_EXPLORE = 16

# Evidence tiers (higher wins before clustering support/proximity bonuses).
TIER_TRIGGER = 100
TIER_SPAWN = 100
TIER_ENDER = 100
TIER_KILLCREDIT_FIELD = 95
TIER_SMART_CREDIT = 92
TIER_SPELL_CREDIT = 90
TIER_ITEM_QUESTITEM = 90
TIER_ITEM_CREATE_TARGET = 90
TIER_ITEM_QUESTLOOT = 85
TIER_ITEM_SPELL_TARGET = 85
TIER_ITEM_CREATE_CARRIER = 82
TIER_VENDOR = 75
TIER_ITEM_CONTAINER = 72
TIER_ITEM_LOOT = 45


@dataclass
class EvidencePoint:
    map_id: int
    x: float
    y: float
    z: float
    source_id: tuple
    tier: int
    kind: str
    details: set = field(default_factory=set)


def _round1(v: float) -> float:
    return round(float(v), 1)


def add_evidence(out: dict, map_id: int, x: float, y: float, z: float,
                 source_id: tuple, tier: int, kind: str, detail: str = "") -> None:
    """Merge one evidence location into ``out`` keyed by position + source."""
    key = (int(map_id), _round1(x), _round1(y), _round1(z), source_id)
    ev = out.get(key)
    if ev is None:
        ev = EvidencePoint(int(map_id), float(x), float(y), float(z), source_id,
                           int(tier), kind)
        ev.details.add(detail) if detail else None
        out[key] = ev
    else:
        if tier > ev.tier:
            ev.tier = int(tier)
            ev.kind = kind
        if detail and len(ev.details) < 3:
            ev.details.add(detail)


def merge_evidence(dst: dict, src: Iterable[EvidencePoint], tier_cap: int | None = None,
                   kind_prefix: str = "") -> None:
    for ev in src:
        tier = ev.tier if tier_cap is None else min(ev.tier, tier_cap)
        detail = f"{kind_prefix}{ev.kind}" if kind_prefix else ""
        add_evidence(dst, ev.map_id, ev.x, ev.y, ev.z, ev.source_id, tier,
                     f"{kind_prefix}{ev.kind}", detail)


def _valid_spawn(s: dict) -> bool:
    return bool(s["spawnMask"]) and bool(s["phaseMask"])


class QuestSourceData:
    """All world/spell data needed to resolve quest objective locations."""

    def __init__(self, spell_dbc_path: str | Path | None = None, data_paths: dict | None = None):
        self.spell_dbc_path = Path(spell_dbc_path) if spell_dbc_path else None
        self.data_paths = data_paths
        self._load_db()
        self._load_spells()
        self._build_loot_indexes()
        self._build_credit_indexes()
        self._item_sources_cache: dict = {}
        self._quest_items_cache: dict = {}

    # ------------------------------------------------------------------ DB load
    def _q(self, query: str, db: str | None = None):
        return sql(query, db=db)

    def _load_db(self) -> None:
        self.quests = {}
        for r in self._q(
            """SELECT q.ID, q.LogTitle, q.QuestType, q.Flags, q.RequiredPlayerKills,
                      q.StartItem, q.AreaDescription, q.RewardMoney,
                      q.RequiredFactionId1, q.RequiredFactionValue1, q.TimeAllowed,
                      q.RequiredNpcOrGo1, q.RequiredNpcOrGo2, q.RequiredNpcOrGo3, q.RequiredNpcOrGo4,
                      q.RequiredNpcOrGoCount1, q.RequiredNpcOrGoCount2, q.RequiredNpcOrGoCount3, q.RequiredNpcOrGoCount4,
                      q.RequiredItemId1, q.RequiredItemId2, q.RequiredItemId3,
                      q.RequiredItemId4, q.RequiredItemId5, q.RequiredItemId6,
                      q.RequiredItemCount1, q.RequiredItemCount2, q.RequiredItemCount3,
                      q.RequiredItemCount4, q.RequiredItemCount5, q.RequiredItemCount6,
                      q.ItemDrop1, q.ItemDrop2, q.ItemDrop3, q.ItemDrop4,
                      q.ItemDropQuantity1, q.ItemDropQuantity2, q.ItemDropQuantity3, q.ItemDropQuantity4,
                      q.ObjectiveText1, q.ObjectiveText2, q.ObjectiveText3, q.ObjectiveText4
               FROM quest_template q"""
        ):
            self.quests[int(r["ID"])] = r
        self.addons = {int(r["ID"]): r for r in self._q(
            "SELECT ID, SpecialFlags, SourceSpellID, ProvidedItemCount FROM quest_template_addon")}

        self.poi_blobs = {}
        for r in self._q(
            "SELECT QuestID, id, ObjectiveIndex, MapID, WorldMapAreaId, Floor, Priority, Flags FROM quest_poi"
        ):
            self.poi_blobs[(int(r["QuestID"]), int(r["id"]))] = {
                "QuestID": int(r["QuestID"]), "id": int(r["id"]),
                "ObjectiveIndex": int(r["ObjectiveIndex"]), "MapID": int(r["MapID"]),
            }
        self.poi_points = defaultdict(list)
        for r in self._q("SELECT QuestID, Idx1, Idx2, X, Y FROM quest_poi_points"):
            self.poi_points[(int(r["QuestID"]), int(r["Idx1"]))].append(
                (int(r["Idx2"]), float(r["X"]), float(r["Y"])))
        for pts in self.poi_points.values():
            pts.sort()

        self.cre_tpl = {}
        for r in self._q(
            """SELECT entry, difficulty_entry_1, difficulty_entry_2, difficulty_entry_3,
                      KillCredit1, KillCredit2, name, lootid, pickpocketloot, skinloot,
                      ScriptName, AIName, flags_extra, unit_flags
               FROM creature_template"""
        ):
            self.cre_tpl[int(r["entry"])] = r
        self.go_tpl = {}
        for r in self._q(
            """SELECT entry, type, name, ScriptName, AIName,
                      Data0, Data1, Data2, Data3, Data4, Data5, Data6, Data7, Data8,
                      Data9, Data10, Data11, Data12, Data13, Data14, Data15, Data16,
                      Data17, Data18, Data19, Data20, Data21, Data22, Data23
               FROM gameobject_template"""
        ):
            self.go_tpl[int(r["entry"])] = r
        self.items = {}
        for r in self._q(
            """SELECT entry, name, class, subclass, startquest,
                      spellid_1, spelltrigger_1, spellid_2, spelltrigger_2,
                      spellid_3, spelltrigger_3, spellid_4, spelltrigger_4,
                      spellid_5, spelltrigger_5, Flags
               FROM item_template"""
        ):
            self.items[int(r["entry"])] = r

        self.cre_spawns = defaultdict(list)
        self.cre_guid = {}
        for r in self._q(
            "SELECT guid, id, map, position_x, position_y, position_z, spawnMask, phaseMask FROM creature"
        ):
            row = {"guid": int(r["guid"]), "entry": int(r["id"]), "map": int(r["map"]),
                   "x": float(r["position_x"]), "y": float(r["position_y"]),
                   "z": float(r["position_z"]), "spawnMask": int(r["spawnMask"]),
                   "phaseMask": int(r["phaseMask"])}
            self.cre_spawns[row["entry"]].append(row)
            self.cre_guid[row["guid"]] = row
        self.go_spawns = defaultdict(list)
        self.go_guid = {}
        for r in self._q(
            "SELECT guid, id, map, position_x, position_y, position_z, spawnMask, phaseMask FROM gameobject"
        ):
            row = {"guid": int(r["guid"]), "entry": int(r["id"]), "map": int(r["map"]),
                   "x": float(r["position_x"]), "y": float(r["position_y"]),
                   "z": float(r["position_z"]), "spawnMask": int(r["spawnMask"]),
                   "phaseMask": int(r["phaseMask"])}
            self.go_spawns[row["entry"]].append(row)
            self.go_guid[row["guid"]] = row

        self.loot = {}
        for table in (
            "creature_loot_template", "gameobject_loot_template", "reference_loot_template",
            "pickpocketing_loot_template", "skinning_loot_template", "item_loot_template",
            "spell_loot_template", "fishing_loot_template", "prospecting_loot_template",
            "milling_loot_template", "disenchant_loot_template",
        ):
            self.loot[table] = [
                (int(r["Entry"]), int(r["Item"]), int(r["Reference"]),
                 int(r["QuestRequired"] or 0))
                for r in self._q(f"SELECT Entry, Item, Reference, QuestRequired FROM {table}")
            ]

        self.cre_questitem = defaultdict(set)
        for r in self._q("SELECT CreatureEntry, ItemId FROM creature_questitem"):
            self.cre_questitem[int(r["ItemId"])].add(int(r["CreatureEntry"]))
        self.go_questitem = defaultdict(set)
        for r in self._q("SELECT GameObjectEntry, ItemId FROM gameobject_questitem"):
            self.go_questitem[int(r["ItemId"])].add(int(r["GameObjectEntry"]))
        self.vendors = defaultdict(set)
        for r in self._q("SELECT entry, item FROM npc_vendor WHERE item<>0"):
            self.vendors[int(r["item"])].add(int(r["entry"]))

        self.cre_ender = defaultdict(set)
        self.go_ender = defaultdict(set)
        for r in self._q("SELECT quest, id FROM creature_questender"):
            self.cre_ender[int(r["quest"])].add(int(r["id"]))
        for r in self._q("SELECT quest, id FROM gameobject_questender"):
            self.go_ender[int(r["quest"])].add(int(r["id"]))

        self.triggers = {}
        for r in self._q("SELECT entry, map, x, y, z, radius FROM areatrigger"):
            self.triggers[int(r["entry"])] = {
                "entry": int(r["entry"]), "map": int(r["map"]),
                "x": float(r["x"]), "y": float(r["y"]), "z": float(r["z"]),
                "radius": float(r["radius"] or 0)}
        self.trig_quest = defaultdict(list)
        for r in self._q("SELECT id, quest FROM areatrigger_involvedrelation"):
            self.trig_quest[int(r["quest"])].append(int(r["id"]))

        self.smart = []
        for r in self._q(
            """SELECT entryorguid, source_type, id, link, event_type, event_param1, event_param2,
                      action_type, action_param1, action_param2, action_param3, action_param4,
                      action_param5, action_param6, target_type, target_param1, target_param2,
                      comment
               FROM smart_scripts"""
        ):
            r["entryorguid"] = int(r["entryorguid"])
            r["source_type"] = int(r["source_type"])
            self.smart.append(r)

        self.spell_scripts = list(self._q(
            "SELECT id, effIndex, delay, command, datalong, datalong2 FROM spell_scripts"))
        self.event_scripts = list(self._q(
            "SELECT id, delay, command, datalong, datalong2 FROM event_scripts"))
        self.conditions = list(self._q(
            """SELECT SourceTypeOrReferenceId, SourceGroup, SourceEntry, SourceId, ElseGroup,
                      ConditionTypeOrReference, ConditionTarget, ConditionValue1,
                      ConditionValue2, ConditionValue3, NegativeCondition
               FROM conditions"""))
        self.spell_dbc_rows = list(self._q(
            """SELECT ID, Effect_1, EffectMiscValue_1, EffectItemType_1, EffectTriggerSpell_1,
                      Effect_2, EffectMiscValue_2, EffectItemType_2, EffectTriggerSpell_2,
                      Effect_3, EffectMiscValue_3, EffectItemType_3, EffectTriggerSpell_3
               FROM spell_dbc"""))
        self.spell_linked = list(self._q(
            "SELECT spell_trigger, spell_effect, type FROM spell_linked_spell"))
        self.cre_tpl_spells = defaultdict(set)
        for r in self._q(
            "SELECT CreatureID, Spell FROM creature_template_spell WHERE Spell IS NOT NULL AND Spell<>0"
        ):
            self.cre_tpl_spells[int(r["CreatureID"])].add(int(r["Spell"]))

        # Difficulty entry groups (spawns can use a difficulty template entry).
        parent = {}
        def find(x):
            parent.setdefault(x, x)
            while parent[x] != x:
                parent[x] = parent[parent[x]]
                x = parent[x]
            return x
        def union(a, b):
            ra, rb = find(a), find(b)
            if ra != rb:
                parent[rb] = ra
        for entry, t in self.cre_tpl.items():
            for f in ("difficulty_entry_1", "difficulty_entry_2", "difficulty_entry_3"):
                d = int(t.get(f) or 0)
                if d and d in self.cre_tpl:
                    union(entry, d)
        groups = defaultdict(set)
        for entry in list(parent) + list(self.cre_tpl):
            groups[find(entry)].add(entry)
        self.diff_group = {e: groups[find(e)] if e in parent else {e}
                           for e in set(parent) | set(self.cre_tpl)}

    # --------------------------------------------------------------- Spell DBC
    def _find_spell_dbc(self) -> Path:
        if self.spell_dbc_path is not None:
            if not self.spell_dbc_path.exists():
                raise FileNotFoundError(f"Spell.dbc not found: {self.spell_dbc_path}")
            return self.spell_dbc_path
        import os
        candidates = []
        env = os.environ.get("ACORE_DATA_PATH") or os.environ.get("DATA_PATH")
        if env:
            candidates += [Path(env) / "dbc" / "Spell.dbc",
                           Path(env) / "Spell.dbc",
                           Path(env).parent / "bin" / "dbc" / "Spell.dbc"]
        bases = []
        data_paths = getattr(self, "data_paths", None)
        if data_paths:
            if data_paths.get("maps"):
                bases.append(Path(data_paths["maps"]).parent)
            if data_paths.get("mmaps"):
                bases.append(Path(data_paths["mmaps"]).parent)
        else:
            from terrain import coords
            bases.append(coords.get_data_paths()["maps"].parent)
        for base in bases:
            candidates += [base / "dbc" / "Spell.dbc", base / "Spell.dbc"]
        for c in candidates:
            if c.exists():
                return c
        raise FileNotFoundError("Spell.dbc not found; pass --spell-dbc or set ACORE_DATA_PATH")

    def _load_spells(self) -> None:
        path = self._find_spell_dbc()
        with open(path, "rb") as f:  # NOSONAR
            sig, nrec, nfield, rsize, ssize = struct.unpack("<4sIIII", f.read(20))
            data = f.read(nrec * rsize)
            strtab = f.read(ssize)
        if sig != b"WDBC":
            raise ValueError(f"{path} is not a WDBC file")
        fields = rsize // 4
        def sname(off):
            if not off or off >= len(strtab):
                return ""
            end = strtab.find(b"\0", off)
            return strtab[off:end if end >= 0 else len(strtab)].decode("utf-8", "replace")
        self.spells = {}
        for i in range(nrec):
            v = struct.unpack_from(f"<{fields}I", data, i * rsize)
            sid = v[0]
            eff = ((v[71], v[110], v[107], v[116], v[86], v[89]),
                   (v[72], v[111], v[108], v[117], v[87], v[90]),
                   (v[73], v[112], v[109], v[118], v[88], v[91]))
            self.spells[sid] = {"name": sname(v[136]), "eff": eff}
        # Apply spell_dbc overrides/additions (AC loads these on top of Spell.dbc).
        for r in self.spell_dbc_rows:
            sid = int(r["ID"])
            eff = []
            for i in (1, 2, 3):
                eff.append((int(r.get(f"Effect_{i}") or 0),
                            int(r.get(f"EffectMiscValue_{i}") or 0),
                            int(r.get(f"EffectItemType_{i}") or 0),
                            int(r.get(f"EffectTriggerSpell_{i}") or 0), 0, 0))
            self.spells[sid] = {"name": self.spells.get(sid, {}).get("name", ""),
                                "eff": tuple(eff)}
        # Spell effect indexes
        self.spell_kc = defaultdict(set)       # credit entry -> spells
        self.spell_qc = defaultdict(set)       # quest id -> spells
        self.spell_create = defaultdict(set)   # item id -> spells
        self.spell_direct_kc = defaultdict(set)     # spell -> credit entries
        self.spell_direct_qc = defaultdict(set)     # spell -> quest ids
        self.spell_direct_items = defaultdict(set)  # spell -> created items
        self.spell_summon_cre = defaultdict(set)
        self.spell_summon_go = defaultdict(set)
        self.spell_send_event = defaultdict(set)
        self.spell_trigger = defaultdict(set)
        for sid, d in self.spells.items():
            for ef, misc, itm, trig, _ta, _tb in d["eff"]:
                if ef in (90, 134) and misc > 0:
                    self.spell_kc[misc].add(sid)
                    self.spell_direct_kc[sid].add(misc)
                elif ef == 16 and misc > 0:
                    self.spell_qc[misc].add(sid)
                    self.spell_direct_qc[sid].add(misc)
                elif ef in (24, 157) and itm > 0:
                    self.spell_create[itm].add(sid)
                    self.spell_direct_items[sid].add(itm)
                elif ef == 28 and misc > 0:
                    self.spell_summon_cre[sid].add(misc)
                elif ef in (50, 76, 104, 105, 106, 107) and misc > 0:
                    self.spell_summon_go[sid].add(misc)
                elif ef == 61 and misc > 0:
                    self.spell_send_event[sid].add(misc)
                if trig:
                    self.spell_trigger[sid].add(trig)
        for r in self.spell_linked:
            self.spell_trigger[abs(int(r["spell_trigger"]))].add(abs(int(r["spell_effect"])))

        # spell_scripts / event_scripts credit commands (7=quest explored, 8=kill credit)
        self.script_cmd_q = defaultdict(set)
        self.script_cmd_kc = defaultdict(set)
        self.event_q = defaultdict(set)
        self.event_kc = defaultdict(set)
        for r in self.spell_scripts:
            sid = int(r["id"]); cmd = int(r["command"]); dl = int(r["datalong"] or 0)
            if cmd == 7 and dl:
                self.script_cmd_q[sid].add(dl)
            elif cmd == 8 and dl:
                self.script_cmd_kc[sid].add(dl)
        for r in self.event_scripts:
            eid = int(r["id"]); cmd = int(r["command"]); dl = int(r["datalong"] or 0)
            if cmd == 7 and dl:
                self.event_q[eid].add(dl)
            elif cmd == 8 and dl:
                self.event_kc[eid].add(dl)

        # Spell conditions -> target entities (where an item/spell is used).
        self.spell_target_cre = defaultdict(set)
        self.spell_target_go = defaultdict(set)
        for c in self.conditions:
            st = int(c["SourceTypeOrReferenceId"] or 0)
            if st not in (13, 17, 18, 21, 24):
                continue
            if int(c["NegativeCondition"] or 0):
                continue
            ct = int(c["ConditionTypeOrReference"] or 0)
            sid = int(c["SourceEntry"] or 0)
            v1 = int(c["ConditionValue1"] or 0)
            v2 = int(c["ConditionValue2"] or 0)
            if ct == 31:
                if v1 == 3 and v2:
                    self.spell_target_cre[sid].add(v2)
                elif v1 == 5 and v2:
                    self.spell_target_go[sid].add(v2)
            elif ct == 29 and v1:
                self.spell_target_cre[sid].add(v1)
            elif ct == 30 and v1:
                self.spell_target_go[sid].add(v1)

        # Spell credit closure through triggers/send-event/scripts/linked spells.
        self._spell_credit_cache = {}
        self._summon_cache = {}

    def _resolve_spell_credit(self, sid: int, stack=frozenset()) -> dict:
        if sid in self._spell_credit_cache:
            return self._spell_credit_cache[sid]
        if sid in stack:
            return {"kc": set(), "qc": set(), "items": set()}
        stack = stack | {sid}
        out = {"kc": set(self.spell_direct_kc.get(sid, ())),
               "qc": set(self.spell_direct_qc.get(sid, ())),
               "items": set(self.spell_direct_items.get(sid, ()))}
        out["kc"] |= self.script_cmd_kc.get(sid, set())
        out["qc"] |= self.script_cmd_q.get(sid, set())
        for eid in self.spell_send_event.get(sid, ()):
            out["kc"] |= self.event_kc.get(eid, set())
            out["qc"] |= self.event_q.get(eid, set())
        for t in self.spell_trigger.get(sid, ()):
            sub = self._resolve_spell_credit(t, stack)
            out["kc"] |= sub["kc"]; out["qc"] |= sub["qc"]; out["items"] |= sub["items"]
        if len(stack) == 1:
            self._spell_credit_cache[sid] = out
        return out

    def _resolve_spell_summons(self, sid: int, stack=frozenset()) -> tuple[set, set]:
        if sid in self._summon_cache:
            return self._summon_cache[sid]
        if sid in stack:
            return set(), set()
        stack = stack | {sid}
        cre = set(self.spell_summon_cre.get(sid, ()))
        go = set(self.spell_summon_go.get(sid, ()))
        for t in self.spell_trigger.get(sid, ()):
            c, g = self._resolve_spell_summons(t, stack)
            cre |= c; go |= g
        if len(stack) == 1:
            self._summon_cache[sid] = (cre, go)
        return cre, go

    # ------------------------------------------------------------- Loot index
    def _build_loot_indexes(self) -> None:
        self.loot_direct = {}
        self.loot_refs = {}
        for table, rows in self.loot.items():
            direct = defaultdict(dict)  # entry -> {item: qreq_bool}
            refs = defaultdict(set)
            for entry, item, ref, qreq in rows:
                if ref:
                    refs[entry].add(abs(ref))
                elif item:
                    direct[entry][item] = bool(direct[entry].get(item) or qreq)
            self.loot_direct[table] = direct
            self.loot_refs[table] = refs
        self._loot_table_cache = {}
        self._ref_cache = {}
        self.item_loot_containers = defaultdict(set)
        for cont in set(self.loot_direct["item_loot_template"]) | set(self.loot_refs["item_loot_template"]):
            for item in self.loot_items("item_loot_template", cont):
                self.item_loot_containers[item].add(cont)

    def _ref_items(self, rid: int, seen=frozenset()) -> dict:
        if (rid, seen) in self._ref_cache:
            return self._ref_cache[(rid, seen)]
        if rid in seen:
            return {}
        out = dict(self.loot_direct["reference_loot_template"].get(rid, {}))
        for ref in self.loot_refs["reference_loot_template"].get(rid, ()):
            for item, q in self._ref_items(ref, seen | {rid}).items():
                out[item] = out.get(item, False) or q
        self._ref_cache[(rid, seen)] = out
        return out

    def loot_items(self, table: str, key: int) -> dict:
        ck = (table, key)
        if ck in self._loot_table_cache:
            return self._loot_table_cache[ck]
        out = dict(self.loot_direct[table].get(key, {}))
        for ref in self.loot_refs[table].get(key, ()):
            for item, q in self._ref_items(ref).items():
                out[item] = out.get(item, False) or q
        self._loot_table_cache[ck] = out
        return out

    # ------------------------------------------------------- SmartAI / credit
    def _build_credit_indexes(self) -> None:
        # Item use-spell credit maps (used both for item objectives and as
        # carriers for kill-credit objectives such as Crow Meat).
        self.spell_carriers = defaultdict(set)
        for entry, it in self.items.items():
            for i in range(1, 6):
                sid = int(it.get(f"spellid_{i}") or 0)
                if sid:
                    self.spell_carriers[sid].add(entry)
        self.created_by_spells = defaultdict(set)
        # populate created_by_spells from spell dump
        for sid, d in self.spells.items():
            for ef, _misc, itm, _trig, _ta, _tb in d["eff"]:
                if ef in (24, 157) and itm > 0:
                    self.created_by_spells[itm].add(sid)
        for r in self.spell_dbc_rows:
            sid = int(r["ID"])
            for i in (1, 2, 3):
                ef = int(r.get(f"Effect_{i}") or 0)
                itm = int(r.get(f"EffectItemType_{i}") or 0)
                if ef in (24, 157) and itm > 0:
                    self.created_by_spells[itm].add(sid)

        self.item_spell_credit = defaultdict(lambda: {
            "kc": set(), "qc": set(), "items": set(), "spells": set()})
        for entry, it in self.items.items():
            for i in range(1, 6):
                sid = int(it.get(f"spellid_{i}") or 0)
                if not sid:
                    continue
                c = self._resolve_spell_credit(sid)
                if c["kc"] or c["qc"] or c["items"]:
                    d = self.item_spell_credit[entry]
                    d["kc"] |= c["kc"]; d["qc"] |= c["qc"]
                    d["items"] |= c["items"]; d["spells"].add(sid)
        # Item spells that summon a creature/GO whose SmartAI itself grants
        # credit (e.g. item 10699 summons Screecher Spirit 8612).
        smart_credit_by_cre = defaultdict(set)
        smart_credit_by_go = defaultdict(set)
        for r in self.smart:
            st = int(r["source_type"]); eog = int(r["entryorguid"])
            if st not in (0, 1) or eog <= 0:
                continue
            p = [int(r.get(f"action_param{i}") or 0) for i in range(1, 7)]
            at = int(r["action_type"])
            creds = []
            if at == 33 and p[0]:
                creds.append(("kc", p[0]))
            elif at in (15, 26) and p[0]:
                creds.append(("q", p[0]))
            elif at == 29 and p[3]:
                creds.append(("kc" if p[4] == 0 else "q", p[3]))
            elif at == 53 and p[3]:
                creds.append(("q", p[3]))
            elif at == 55 and p[1]:
                creds.append(("q", p[1]))
            elif at == 56 and p[0]:
                creds.append(("item", p[0]))
            for kind, val in creds:
                if st == 0:
                    smart_credit_by_cre[eog].add((kind, val))
                else:
                    smart_credit_by_go[eog].add((kind, val))
        for entry, it in self.items.items():
            for i in range(1, 6):
                sid = int(it.get(f"spellid_{i}") or 0)
                if not sid:
                    continue
                sc, sg = self._resolve_spell_summons(sid)
                if not sc and not sg:
                    continue
                d = self.item_spell_credit[entry]
                for c in sc:
                    for kind, val in smart_credit_by_cre.get(c, ()):
                        if kind == "kc": d["kc"].add(val)
                        elif kind == "q": d["qc"].add(val)
                        elif kind == "item": d["items"].add(val)
                for g in sg:
                    for kind, val in smart_credit_by_go.get(g, ()):
                        if kind == "kc": d["kc"].add(val)
                        elif kind == "q": d["qc"].add(val)
                        elif kind == "item": d["items"].add(val)
        self.credit_items_by_kc = defaultdict(set)
        for it, d in self.item_spell_credit.items():
            for k in d["kc"]:
                self.credit_items_by_kc[k].add(it)

        # KillCredit1/2 aliases: killing creature C credits C and its KillCredit fields.
        # Inverse item source indexes (avoid scanning all templates per item).
        self.cre_item_sources = defaultdict(list)  # item -> [(entry, tier, kind)]
        self.go_item_sources = defaultdict(list)
        for entry, t in self.cre_tpl.items():
            for field, table in (("lootid", "creature_loot_template"),
                                 ("pickpocketloot", "pickpocketing_loot_template"),
                                 ("skinloot", "skinning_loot_template")):
                lid = int(t.get(field) or 0)
                if not lid:
                    continue
                for item, qreq in self.loot_items(table, lid).items():
                    if table == "creature_loot_template":
                        tier = TIER_ITEM_QUESTLOOT if qreq else TIER_ITEM_LOOT
                        kind = "questloot" if qreq else "loot"
                    else:
                        tier = 50
                        kind = table.replace("_loot_template", "")
                    self.cre_item_sources[item].append((entry, tier, kind))
        for item, entries in self.cre_questitem.items():
            for entry in entries:
                self.cre_item_sources[item].append((entry, TIER_ITEM_QUESTITEM, "questitem"))
        for entry, g in self.go_tpl.items():
            typ = int(g["type"])
            if typ not in (3, 25):
                continue
            lid = int(g["Data1"] or 0)
            if not lid:
                continue
            for item, qreq in self.loot_items("gameobject_loot_template", lid).items():
                tier = TIER_ITEM_QUESTLOOT if qreq else TIER_ITEM_LOOT
                kind = "go-questloot" if qreq else "go-loot"
                self.go_item_sources[item].append((entry, tier, kind))
        for item, entries in self.go_questitem.items():
            for entry in entries:
                self.go_item_sources[item].append((entry, TIER_ITEM_QUESTITEM, "go-questitem"))

        self.kc_alias = defaultdict(set)
        for entry, t in self.cre_tpl.items():
            for f in ("KillCredit1", "KillCredit2"):
                v = int(t.get(f) or 0)
                if v:
                    self.kc_alias[v].add(entry)

        # SmartAI owner locations: propagate spawn locations through summons
        # (action 12/50, spell summons) and timed action lists (80/87/88).
        rows_by_owner = defaultdict(list)
        for r in self.smart:
            rows_by_owner[(int(r["source_type"]), int(r["entryorguid"]))].append(r)

        def static_locs(stype: int, eog: int):
            out = []
            if stype == 0:
                if eog > 0:
                    for s in self.cre_spawns.get(eog, ()):
                        if _valid_spawn(s):
                            out.append((s["map"], s["x"], s["y"], s["z"], "creature", eog, s["guid"]))
                elif eog < 0:
                    s = self.cre_guid.get(-eog)
                    if s and _valid_spawn(s):
                        out.append((s["map"], s["x"], s["y"], s["z"], "creature", s["entry"], s["guid"]))
            elif stype == 1:
                if eog > 0:
                    for s in self.go_spawns.get(eog, ()):
                        if _valid_spawn(s):
                            out.append((s["map"], s["x"], s["y"], s["z"], "gameobject", eog, s["guid"]))
                elif eog < 0:
                    s = self.go_guid.get(-eog)
                    if s and _valid_spawn(s):
                        out.append((s["map"], s["x"], s["y"], s["z"], "gameobject", s["entry"], s["guid"]))
            elif stype == 2:
                tr = self.triggers.get(eog)
                if tr:
                    out.append((tr["map"], tr["x"], tr["y"], tr["z"], "areatrigger", eog, 0))
            return out

        edges = defaultdict(set)
        for (stype, eog), rows in rows_by_owner.items():
            for r in rows:
                at = int(r["action_type"])
                p = [int(r.get(f"action_param{i}") or 0) for i in range(1, 7)]
                if at == 12 and p[0]:
                    edges[(stype, eog)].add((0, p[0]))
                elif at == 50 and p[0]:
                    edges[(stype, eog)].add((1, p[0]))
                elif at == 80 and p[0]:
                    edges[(stype, eog)].add((9, p[0]))
                elif at == 87:
                    for pid in p:
                        if pid:
                            edges[(stype, eog)].add((9, pid))
                elif at in (11, 85, 86) and p[0]:
                    sc, sg = self._resolve_spell_summons(p[0])
                    for c in sc:
                        edges[(stype, eog)].add((0, c))
                    for g in sg:
                        edges[(stype, eog)].add((1, g))
        # GO template spells that summon credit entities.
        for entry, g in self.go_tpl.items():
            typ = int(g["type"])
            sids = []
            if typ == 6: sids = [int(g["Data3"] or 0)]
            elif typ == 22: sids = [int(g["Data0"] or 0)]
            elif typ == 10: sids = [int(g["Data10"] or 0)]
            elif typ == 24: sids = [int(g["Data1"] or 0)]
            elif typ == 26: sids = [int(g["Data2"] or 0)]
            for sid in sids:
                if not sid:
                    continue
                sc, sg = self._resolve_spell_summons(sid)
                for c in sc:
                    edges[(1, entry)].add((0, c))
                for g2 in sg:
                    edges[(1, entry)].add((1, g2))

        owner_locs = defaultdict(set)
        for key in rows_by_owner:
            for loc in static_locs(*key):
                owner_locs[key].add(loc)
        changed = True
        iters = 0
        while changed and iters < 20:
            changed = False; iters += 1
            for caller, children in edges.items():
                clocs = owner_locs.get(caller)
                if not clocs:
                    continue
                for ch in children:
                    if ch not in rows_by_owner:
                        continue
                    dst = owner_locs[ch]
                    before = len(dst)
                    dst.update(clocs)
                    if len(dst) != before:
                        changed = True

        self.kc_locs = defaultdict(list)   # credit entry -> [(map,x,y,z,evidence,detail)]
        self.quest_locs = defaultdict(list)
        self.item_cast_locs = defaultdict(list)
        self.smart_credit_by_cre = smart_credit_by_cre
        self.smart_credit_by_go = smart_credit_by_go

        def add_loc(dst, locs, evidence, detail):
            for (m, x, y, z, kind, ent, guid) in locs:
                dst.append((int(m), round(float(x), 2), round(float(y), 2),
                            round(float(z), 2), evidence, f"{kind}:{ent}:{guid}"))

        def process_spell(sid, locs, detail):
            if not sid:
                return
            c = self._resolve_spell_credit(sid)
            for k in c["kc"]:
                add_loc(self.kc_locs[k], locs, f"cast-spell:{sid}", detail)
            for q in c["qc"]:
                add_loc(self.quest_locs[q], locs, f"cast-spell:{sid}", detail)
            for it in c["items"]:
                add_loc(self.item_cast_locs[it], locs, f"cast-spell:{sid}", detail)

        for (stype, eog), rows in rows_by_owner.items():
            locs = owner_locs.get((stype, eog))
            if not locs:
                continue
            for r in rows:
                at = int(r["action_type"])
                p = [int(r.get(f"action_param{i}") or 0) for i in range(1, 7)]
                detail = (r.get("comment") or "")[:120]
                if at == 33 and p[0]:
                    add_loc(self.kc_locs[p[0]], locs, "smart:33", detail)
                elif at in (15, 26) and p[0]:
                    add_loc(self.quest_locs[p[0]], locs, f"smart:{at}", detail)
                elif at == 29 and p[3]:
                    if p[4] == 0:
                        add_loc(self.kc_locs[p[3]], locs, "smart:29-follow", detail)
                    else:
                        add_loc(self.quest_locs[p[3]], locs, "smart:29-follow-event", detail)
                elif at == 53 and p[3]:
                    add_loc(self.quest_locs[p[3]], locs, "smart:53-escort", detail)
                elif at == 55 and p[1]:
                    add_loc(self.quest_locs[p[1]], locs, "smart:55-escort", detail)
                elif at == 56 and p[0]:
                    add_loc(self.item_cast_locs[p[0]], locs, "smart:56-additem", detail)
                elif at in (11, 85, 86) and p[0]:
                    process_spell(p[0], locs, detail)

        # GO trap/spellcaster/goober/flag spells and event_scripts.
        for entry, g in self.go_tpl.items():
            typ = int(g["type"])
            sids = []
            if typ == 6: sids = [int(g["Data3"] or 0)]
            elif typ == 22: sids = [int(g["Data0"] or 0)]
            elif typ == 10: sids = [int(g["Data10"] or 0)]
            elif typ == 24: sids = [int(g["Data1"] or 0)]
            elif typ == 26: sids = [int(g["Data2"] or 0)]
            locs = static_locs(1, entry)
            if not locs:
                continue
            for sid in sids:
                process_spell(sid, locs, f"go:{entry}")
            eids = []
            if typ == 10 and int(g["Data2"] or 0):
                eids.append(int(g["Data2"]))
            elif typ == 3 and int(g["Data6"] or 0):
                eids.append(int(g["Data6"]))
            elif typ == 13 and int(g["Data2"] or 0):
                eids.append(int(g["Data2"]))
            for eid in eids:
                for q in self.event_q.get(eid, ()):
                    add_loc(self.quest_locs[q], locs, f"go-event:{eid}", f"go:{entry}")
                for k in self.event_kc.get(eid, ()):
                    add_loc(self.kc_locs[k], locs, f"go-event:{eid}", f"go:{entry}")

        # Creature template spells that themselves credit.
        for entry, sids in self.cre_tpl_spells.items():
            locs = static_locs(0, entry)
            if not locs:
                continue
            for sid in sids:
                process_spell(sid, locs, f"creature:{entry}")

    # ----------------------------------------------------------- Evidence API
    def valid_cre_spawns(self, entry: int):
        return [s for s in self.cre_spawns.get(entry, ()) if _valid_spawn(s)]

    def valid_go_spawns(self, entry: int):
        return [s for s in self.go_spawns.get(entry, ()) if _valid_spawn(s)]

    def quest_items(self, qid: int) -> dict:
        if qid in self._quest_items_cache:
            return self._quest_items_cache[qid]
        r = self.quests.get(qid)
        out = {"start": 0, "required": set(), "drop": set(), "all": set()}
        if r:
            out["start"] = int(r.get("StartItem") or 0)
            for i in range(1, 7):
                v = int(r.get(f"RequiredItemId{i}") or 0)
                if v:
                    out["required"].add(v)
            for i in range(1, 5):
                v = int(r.get(f"ItemDrop{i}") or 0)
                if v:
                    out["drop"].add(v)
            out["all"] = out["required"] | out["drop"] | ({out["start"]} if out["start"] else set())
        self._quest_items_cache[qid] = out
        return out

    @staticmethod
    def _detail_source_id(detail: str, fallback: str):
        if detail and ":" in detail:
            parts = detail.split(":")
            if len(parts) >= 3 and parts[0] in ("creature", "gameobject", "areatrigger"):
                try:
                    ent = int(parts[1]); guid = int(parts[2])
                    if parts[0] == "areatrigger":
                        return ("trigger", ent)
                    return (parts[0], ent, guid)
                except ValueError:
                    pass
        return (fallback, detail or "unknown")

    def credit_locations(self, table, entry: int, kind_prefix: str,
                         default_tier: int) -> list[EvidencePoint]:
        out = []
        for (m, x, y, z, evidence, detail) in table.get(entry, ()):
            sid = self._detail_source_id(detail, kind_prefix)
            tier = default_tier
            if evidence.startswith("go-event") or evidence.startswith("cast-spell"):
                tier = TIER_SPELL_CREDIT
            out.append(EvidencePoint(m, x, y, z, sid, tier, evidence, {detail}))
        return out

    def add_spawns(self, out: dict, cre_entry: int | None, go_entry: int | None,
                   ident_entry: int | None, tier: int, kind: str, detail: str = "") -> None:
        if cre_entry:
            for s in self.valid_cre_spawns(cre_entry):
                entry = ident_entry if ident_entry is not None else cre_entry
                add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                             ("creature", entry, s["guid"]), tier, kind,
                             detail or f"creature:{cre_entry}:{s['guid']}")
        if go_entry:
            for s in self.valid_go_spawns(go_entry):
                entry = ident_entry if ident_entry is not None else go_entry
                add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                             ("go", entry, s["guid"]), tier, kind,
                             detail or f"go:{go_entry}:{s['guid']}")

    def add_condition_targets(self, out: dict, spell_ids: Iterable[int], tier: int,
                              kind: str) -> None:
        for sid in spell_ids:
            for ce in self.spell_target_cre.get(sid, ()):
                for s in self.valid_cre_spawns(ce):
                    add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                                 ("creature", ce, s["guid"]), tier, kind,
                                 f"spell:{sid}:creature:{ce}")
            for ge in self.spell_target_go.get(sid, ()):
                for s in self.valid_go_spawns(ge):
                    add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                                 ("go", ge, s["guid"]), tier, kind,
                                 f"spell:{sid}:go:{ge}")

    def item_sources(self, item_id: int, include_acq: bool = True,
                     depth: int = 0, seen=frozenset()) -> dict:
        ck = (item_id, include_acq, depth)
        if ck in self._item_sources_cache:
            return self._item_sources_cache[ck]
        if depth > 4 or item_id in seen:
            return {}
        seen = seen | {item_id}
        out = {}

        if include_acq:
            for ce, tier, kind in self.cre_item_sources.get(item_id, ()):
                for s in self.valid_cre_spawns(ce):
                    add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                                 ("creature", ce, s["guid"]), tier, kind,
                                 f"creature:{ce}")
            for ge, tier, kind in self.go_item_sources.get(item_id, ()):
                for s in self.valid_go_spawns(ge):
                    add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                                 ("go", ge, s["guid"]), tier, kind, f"go:{ge}")
            # Vendors.
            for ve in self.vendors.get(item_id, ()):
                for s in self.valid_cre_spawns(ve):
                    add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                                 ("creature", ve, s["guid"]), TIER_VENDOR, "vendor",
                                 f"creature:{ve}")
            # Item containers (e.g. Package of Empty Ooze Containers -> jars).
            for cont in self.item_loot_containers.get(item_id, ()):
                sub = self.item_sources(cont, include_acq=True, depth=depth + 1, seen=seen)
                merge_evidence(out, sub.values(), TIER_ITEM_CONTAINER, "itemloot:")

            # Created by spells (filled jars, combined pendants, ...).
            for sid in self.created_by_spells.get(item_id, ()):
                # Conditions on the creation spell name the target(s) (ooze corpse).
                self.add_condition_targets(out, [sid], TIER_ITEM_CREATE_TARGET,
                                           "create-target")
                # Carrier items carrying the creation spell (empty jars, halves).
                for ci in self.spell_carriers.get(sid, ()):
                    if ci == item_id:
                        continue
                    sub = self.item_sources(ci, include_acq=True, depth=depth + 1, seen=seen)
                    merge_evidence(out, sub.values(), TIER_ITEM_CREATE_CARRIER,
                                   "create-carrier:")

        # Use-spell target conditions exist even for StartItem items.
        it = self.items.get(item_id)
        if it:
            spell_ids = []
            for i in range(1, 6):
                sid = int(it.get(f"spellid_{i}") or 0)
                if sid:
                    spell_ids.append(sid)
            self.add_condition_targets(out, spell_ids, TIER_ITEM_SPELL_TARGET,
                                       "item-target")
        # SmartAI/GO/creature cast locations of this item (rare AddItem).
        for (m, x, y, z, evidence, detail) in self.item_cast_locs.get(item_id, ()):
            sid = self._detail_source_id(detail, "itemcast")
            add_evidence(out, m, x, y, z, sid, 70, evidence, detail)
        if depth == 0:
            self._item_sources_cache[ck] = out
        return out

    def _slot_value(self, qid: int, oi: int):
        r = self.quests.get(qid)
        if not r:
            return None
        if 0 <= oi <= 3:
            v = int(r.get(f"RequiredNpcOrGo{oi + 1}") or 0)
            cnt = int(r.get(f"RequiredNpcOrGoCount{oi + 1}") or 0)
            if not v:
                return None
            return {"type": "npcgo", "entry": v, "count": cnt}
        if 4 <= oi <= 9:
            j = oi - 3
            it = int(r.get(f"RequiredItemId{j}") or 0)
            cnt = int(r.get(f"RequiredItemCount{j}") or 0)
            if not it:
                return None
            return {"type": "item", "item": it, "count": cnt}
        if 10 <= oi <= 13:
            j = oi - 9
            it = int(r.get(f"ItemDrop{j}") or 0)
            cnt = int(r.get(f"ItemDropQuantity{j}") or 0) or 1
            if not it:
                return None
            return {"type": "drop", "item": it, "count": cnt}
        if oi == OI_EXPLORE:
            return {"type": "explore"}
        if oi == OI_TURNIN:
            return {"type": "turnin"}
        return None

    def resolve_objective(self, qid: int, oi: int) -> tuple[dict, dict]:
        """Return (evidence_by_key, metadata) for one quest objective index."""
        r = self.quests.get(qid)
        if not r:
            return {}, {}
        out = {}
        meta = {"type": "unknown", "count": 0}
        slot = self._slot_value(qid, oi)
        if not slot:
            return {}, meta
        meta["type"] = slot["type"]
        meta["count"] = slot.get("count", 0)

        if slot["type"] == "npcgo":
            v = slot["entry"]
            if v > 0:
                # Direct entry spawns (difficulty aliases use the same target identity).
                for de in self.diff_group.get(v, {v}):
                    for s in self.valid_cre_spawns(de):
                        add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                                     ("creature", v, s["guid"]), TIER_SPAWN,
                                     "spawn" if de == v else "spawn-difficulty",
                                     f"creature:{de}:{s['guid']}")
                # KillCredit1/2 aliases: other creature entries that credit v.
                for ce in self.kc_alias.get(v, ()):
                    for de in self.diff_group.get(ce, {ce}):
                        for s in self.valid_cre_spawns(de):
                            add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                                         ("creature", ce, s["guid"]),
                                         TIER_KILLCREDIT_FIELD, "killcredit-field",
                                         f"creature:{de}:{s['guid']}")
            else:
                for s in self.valid_go_spawns(-v):
                    add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                                 ("go", -v, s["guid"]), TIER_SPAWN, "go-spawn",
                                 f"go:{-v}:{s['guid']}")
            # SmartAI / spell / script credit locations.
            for ev in self.credit_locations(self.kc_locs, v, "credit", TIER_SMART_CREDIT):
                add_evidence(out, ev.map_id, ev.x, ev.y, ev.z, ev.source_id,
                             ev.tier, ev.kind, next(iter(ev.details), ""))
            # Quest items that carry a credit spell or whose use targets the
            # objective (StartItem acquisitions are excluded unless also required).
            qitems = self.quest_items(qid)
            start = qitems["start"]
            required_or_drop = qitems["required"] | qitems["drop"]
            for it in self.credit_items_by_kc.get(v, ()):
                include_acq = not (it == start and it not in required_or_drop)
                sub = self.item_sources(it, include_acq=include_acq)
                merge_evidence(out, sub.values())
            # Condition targets of all quest items' spells (e.g. quest 55).
            for it in qitems["all"]:
                info = self.items.get(it)
                if not info:
                    continue
                sids = [int(info.get(f"spellid_{i}") or 0) for i in range(1, 6)
                        if int(info.get(f"spellid_{i}") or 0)]
                self.add_condition_targets(out, sids, TIER_ITEM_SPELL_TARGET,
                                           "item-target")

        elif slot["type"] in ("item", "drop"):
            sub = self.item_sources(slot["item"], include_acq=True)
            merge_evidence(out, sub.values())
            # If the item is a StartItem only (no acquisition source), its
            # use-spell condition targets still apply (already merged above).

        elif slot["type"] == "explore":
            # Area triggers attached to the quest.
            for tid in self.trig_quest.get(qid, ()):
                tr = self.triggers.get(tid)
                if tr:
                    add_evidence(out, tr["map"], tr["x"], tr["y"], tr["z"],
                                 ("trigger", tid), TIER_TRIGGER, "trigger",
                                 f"areatrigger:{tid}")
            # SmartAI/GO/spell quest-event locations.
            for (m, x, y, z, evidence, detail) in self.quest_locs.get(qid, ()):
                sid = self._detail_source_id(detail, "questevent")
                add_evidence(out, m, x, y, z, sid, TIER_SMART_CREDIT,
                             evidence, detail)
            # Quest items whose use spell completes the quest (effect 16):
            # only their spell target conditions name a world location; if
            # there are none the quest item is used at a scripted location
            # (the real POI blob fallback below handles it).
            for it in self.quest_items(qid)["all"]:
                d = self.item_spell_credit.get(it)
                if not (d and qid in d["qc"]):
                    continue
                info = self.items.get(it)
                if not info:
                    continue
                sids = [int(info.get(f"spellid_{i}") or 0) for i in range(1, 6)
                        if int(info.get(f"spellid_{i}") or 0)]
                self.add_condition_targets(out, sids, 85, "item-target")
            # Maybe quest itself has spell effect 16 cast by a creature/GO:
            # handled above through quest_locs.

        elif slot["type"] == "turnin":
            for ce in self.cre_ender.get(qid, ()):
                for de in self.diff_group.get(ce, {ce}):
                    for s in self.valid_cre_spawns(de):
                        add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                                     ("creature", ce, s["guid"]), TIER_ENDER,
                                     "ender", f"creature:{de}:{s['guid']}")
            for ge in self.go_ender.get(qid, ()):
                for s in self.valid_go_spawns(ge):
                    add_evidence(out, s["map"], s["x"], s["y"], s["z"],
                                 ("go", ge, s["guid"]), TIER_ENDER, "ender-go",
                                 f"go:{ge}:{s['guid']}")

        return out, meta

    def quest_objective_slots(self, qid: int) -> list[int]:
        r = self.quests.get(qid)
        if not r:
            return []
        slots = []
        for i in range(1, 5):
            if int(r.get(f"RequiredNpcOrGo{i}") or 0):
                slots.append(i - 1)
        for i in range(1, 7):
            if int(r.get(f"RequiredItemId{i}") or 0):
                slots.append(3 + i)
        start_item = int(r.get("StartItem") or 0)
        for i in range(1, 5):
            item = int(r.get(f"ItemDrop{i}") or 0)
            # The client ignores an intermediate item when it is the starting
            # item (ComputeBlobQuestObjectives: itemId != m_startingItemId).
            if item and item != start_item:
                slots.append(9 + i)
        addon = self.addons.get(qid, {})
        if (int(addon.get("SpecialFlags") or 0) & 2
                or (r.get("AreaDescription") or "").strip()
                or self.trig_quest.get(qid)
                or any(int(self.poi_blobs[(q, pid)]["ObjectiveIndex"]) == OI_EXPLORE
                       for (q, pid) in self.poi_blobs if q == qid)):
            slots.append(OI_EXPLORE)
        return slots
