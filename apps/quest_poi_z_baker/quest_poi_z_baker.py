#!/usr/bin/env python3
"""Quest POI destination baker (walkable XYZ points).

Replaces the old "Z value per quest_poi_points vertex" bake with real
destination candidates that are:

* tied to objective/credit evidence (spawns, kill-credit chains, item
  sources, spell target conditions, area triggers, quest events);
* located on the mmap navmesh and valid open space (VMAP/Nav3D floor,
  ceiling, walls, enclosure);
* reachable from regular terrain / a travel node (mmap PathGenerator);
* clustered at 15 yd so multi-point clusters rank above isolated points,
  while still emitting every cluster and single-spawn fallback point;
* also emitted for objectives that have no quest_poi row, using the
  synthetic PoiIdx 65535 and the objective index as key.

* WMO-aware fallback snapping: bare ADT terrain under WMO geometry is snapped to a WMO-floor
  navmesh polygon or rejected.

Output: SQL rows for playerbots_quest_poi_z, manifest.json and CSV reports.
Run with --quests for a sample, --all for the complete bake. Pass --native-dir D to send geometry
batches to the worldserver worker (`.playerbots poiz worker D` in game/console) instead of running
the Python geometry workers.
"""

from __future__ import annotations

import argparse
import csv
import datetime
import hashlib
import json
import math
import multiprocessing as mp
import os
import signal
import sys
import time
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path

TOOL_DIR = Path(__file__).resolve().parent
if str(TOOL_DIR) not in sys.path:
    sys.path.insert(0, str(TOOL_DIR))

from db import DEFAULTS, configure, sql  # noqa: E402
from terrain import coords  # noqa: E402
from terrain.path_generator import PathGenerator, UnitProfile  # noqa: E402

from quest_poi_z_sources import (  # noqa: E402
    EvidencePoint, QuestSourceData, QUEST_POI_SYNTHETIC_ID, OI_TURNIN, OI_EXPLORE,
    TIER_TRIGGER, TIER_SPAWN, TIER_ENDER, TIER_ITEM_QUESTITEM, TIER_ITEM_QUESTLOOT,
)

CLUSTER_RADIUS = 15.0
BLOB_BUFFER = 25.0
SYNTHETIC_LOW_TIER = 60
TRAVEL_NODES = {}       # map_id -> list[(x,y,z,id)]
MMAPS_DIR = None
_SKIP_REACH = False


def data_paths() -> dict:
    """Resolve maps/vmaps/mmaps paths, honoring --mmaps when it is passed."""
    paths = dict(coords.get_data_paths())
    if MMAPS_DIR:
        mmaps = Path(MMAPS_DIR)
        paths["mmaps"] = mmaps
        if (mmaps.parent / "maps").is_dir():
            paths["maps"] = mmaps.parent / "maps"
        if (mmaps.parent / "vmaps").is_dir():
            paths["vmaps"] = mmaps.parent / "vmaps"
    return paths

# Geometry -------------------------------------------------------------------

def point_in_poly(x: float, y: float, poly: list[tuple[float, float]]) -> bool:
    if len(poly) < 3:
        return False
    inside = False
    n = len(poly)
    j = n - 1
    for i in range(n):
        xi, yi = poly[i]
        xj, yj = poly[j]
        if ((yi > y) != (yj > y)) and (x < (xj - xi) * (y - yi) / (yj - yi) + xi):
            inside = not inside
        j = i
    return inside


def _seg_dist(px, py, ax, ay, bx, by) -> float:
    dx, dy = bx - ax, by - ay
    if dx == 0 and dy == 0:
        return math.hypot(px - ax, py - ay)
    t = max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy)))
    return math.hypot(px - (ax + t * dx), py - (ay + t * dy))


def polygon_distance(x: float, y: float, poly: list[tuple[float, float]]) -> float:
    if not poly:
        return 1e9
    if point_in_poly(x, y, poly):
        return 0.0
    if len(poly) == 1:
        return math.hypot(x - poly[0][0], y - poly[0][1])
    if len(poly) == 2:
        return _seg_dist(x, y, poly[0][0], poly[0][1], poly[1][0], poly[1][1])
    return min(_seg_dist(x, y, poly[i][0], poly[i][1],
                         poly[(i + 1) % len(poly)][0], poly[(i + 1) % len(poly)][1])
               for i in range(len(poly)))


def polygon_centroid(poly: list[tuple[float, float]]) -> tuple[float, float]:
    if not poly:
        return 0.0, 0.0
    return (sum(p[0] for p in poly) / len(poly),
            sum(p[1] for p in poly) / len(poly))


def cluster_points(points: list[tuple], radius: float = CLUSTER_RADIUS) -> list[list[tuple]]:
    """Cluster (map,x,y,z,...) tuples by 3D distance <= radius (single-linkage)."""
    by_map = defaultdict(list)
    for p in points:
        by_map[int(p[0])].append(p)
    clusters = []
    cell = float(radius)
    for map_id, items in by_map.items():
        n = len(items)
        parent = list(range(n))
        def find(x):
            while parent[x] != x:
                parent[x] = parent[parent[x]]
                x = parent[x]
            return x
        def union(a, b):
            ra, rb = find(a), find(b)
            if ra != rb:
                parent[rb] = ra
        grid = defaultdict(list)
        r2 = radius * radius
        for i, it in enumerate(items):
            x, y, z = float(it[1]), float(it[2]), float(it[3])
            gx, gy, gz = int(x // cell), int(y // cell), int(z // cell)
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    for dz in (-1, 0, 1):
                        for j in grid.get((gx + dx, gy + dy, gz + dz), ()):
                            b = items[j]
                            ddx = x - float(b[1]); ddy = y - float(b[2]); ddz = z - float(b[3])
                            if ddx * ddx + ddy * ddy + ddz * ddz <= r2:
                                union(i, j)
            grid[(gx, gy, gz)].append(i)
        groups = defaultdict(list)
        for i, it in enumerate(items):
            groups[find(i)].append(it)
        clusters.extend(groups.values())
    return clusters


def evidence_point_tuple(ev: EvidencePoint):
    return (ev.map_id, ev.x, ev.y, ev.z, ev.source_id, ev.tier, ev.kind,
            next(iter(ev.details), ""))


# Main-side work planning ----------------------------------------------------

def target_identity(source_id: tuple):
    if not source_id:
        return ("?",)
    if source_id[0] in ("creature", "go") and len(source_id) >= 2:
        return (source_id[0], source_id[1])
    if source_id[0] == "trigger":
        return ("trigger", source_id[1])
    return source_id


def is_collapseable(meta: dict, points: list[EvidencePoint]) -> bool:
    """True for a single actual target (one NPC/GO/source, count<=1)."""
    if not points:
        return False
    typ = meta.get("type")
    if typ not in ("npcgo", "item", "drop"):
        return False
    if int(meta.get("count") or 0) > 1:
        return False
    max_tier = max(p.tier for p in points)
    primary = [p for p in points if p.tier >= max_tier - 5]
    ids = {target_identity(p.source_id) for p in primary}
    return len(ids) <= 1


def blob_best_cluster(clusters, poly):
    def score(cl):
        max_tier = max(float(p[5]) for p in cl)
        support = len(cl)
        cx = sum(float(p[1]) for p in cl) / support
        cy = sum(float(p[2]) for p in cl) / support
        dist = polygon_distance(cx, cy, poly) if poly else 0.0
        return (max_tier, support, -dist)
    return max(clusters, key=score)


def assign_points_to_blobs(points, blobs):
    """Assign evidence points to the nearest same-map blob within the buffer.

    Returns (assigned: dict[pid]->list[point], unassigned: list[point]).
    ``blobs`` is list of (pid, map_id, polygon).
    """
    assigned = defaultdict(list)
    unassigned = []
    # Precompute distances only for same-map blobs.
    for p in points:
        pmap = int(p.map_id)
        best = None
        best_d = 1e9
        for pid, map_id, poly in blobs:
            if int(map_id) != pmap:
                continue
            d = polygon_distance(float(p.x), float(p.y), poly)
            if d < best_d:
                best_d = d
                best = pid
        if best is not None and best_d <= BLOB_BUFFER:
            assigned[best].append(p)
        else:
            unassigned.append(p)
    return assigned, unassigned


# Worker implementation ------------------------------------------------------

_WORKER_D = None
_CTX_CACHE = {}
_CTX_ORDER = []
_CTX_MAX = 1
_TIMEOUT = 2.0


class _Timeout(Exception):
    pass


def _alarm(signum, frame):
    raise _Timeout()


class MapContext:
    def __init__(self, map_id: int):
        from terrain.detour import NavMesh
        from terrain.detour.filter import player_filter
        from terrain.map_resolver import MapResolver
        from terrain.nav3d import Nav3DSearch
        from terrain.path_generator import PathGenerator, UnitProfile
        self.map_id = map_id
        # Parsed tiles cost ~12 MB each on dense maps (433 tiles = 5.3 GB
        # on map 571); cap the cache and reload on demand. Tasks are
        # sorted by navmesh tile below so the working set stays hot.
        paths = data_paths()
        self.nav = NavMesh(map_id, paths["mmaps"], max_tiles=96)
        self.res = MapResolver(map_id, data_paths=paths)
        self.filter = player_filter(headless=True)
        self.search = Nav3DSearch(self.res, cell_size=4.0, clearance=0.5,
                                  margin=0.25, wall_clearance=0.5)
        try:
            liquid = lambda x, y, z: self.res.get_liquid_data(x, y, z, 2.03128)
        except Exception:
            liquid = None
        self._pg_profile = UnitProfile(can_swim=True, can_fly=False, collision_height=2.03128)
        self._pg_liquid = liquid
        # 1024 expansions caps out inside multi-level WMO caves, so long
        # walking routes to interior quest points returned partial paths.
        # Keep the cheap cap first and retry with a deep budget only when the
        # search actually hit the cap.
        self.pg = PathGenerator(
            self.nav, filt=self.filter, profile=self._pg_profile,
            liquid=liquid, max_nodes=1024)
        self.pg_deep = None
        nodes = TRAVEL_NODES.get(map_id, [])
        self.nodes = []
        for (x, y, z, node_id) in nodes:
            # Use the travel-node coordinate directly; PathGenerator snaps the
            # start position to its navmesh polygon. Snapping every node to the
            # mmap upfront is extremely slow on dense maps.
            outdoor = self.is_regular_outdoor(x, y, z)
            self.nodes.append((float(x), float(y), float(z), outdoor, node_id))
        self.node_grid = defaultdict(list)
        for idx, n in enumerate(self.nodes):
            self.node_grid[(int(n[0] // 250), int(n[1] // 250))].append(idx)
        self.has_outdoor_nodes = any(n[3] for n in self.nodes)
        self.reach_cache = {}
        self.valid_cache = {}
        self.reach_hints = defaultdict(list)
        self.is_oob = not self.nav.has_navmesh
        self.skip_reach = _SKIP_REACH

    def _quick_node(self, x, y, z):
        try:
            ref, closest = self.nav.find_nearest_poly((y, z, x), (7.0, 10.0, 7.0), self.filter)
        except Exception:
            return None
        if not ref or closest is None:
            return None
        wx, wy, wz = closest[2], closest[0], closest[1]
        if (wx - x) ** 2 + (wy - y) ** 2 > 49.0 or abs(wz - z) > 12.0:
            return None
        return wx, wy, wz

    def is_regular_outdoor(self, x, y, z):
        """Cheap regular-terrain test: at/above the raw ADT terrain surface."""
        try:
            gh = self.res.get_grid_height(x, y)
            if gh <= -100000.0:
                return False
            return z >= gh - 8.0
        except Exception:
            return False

    def is_swim_point(self, x, y, z):
        try:
            liq = self.res.get_liquid_data(x, y, z, 2.03128)
            if liq is None or liq.level <= -100000.0:
                return False
            # Only treat points at the water surface as swim points; a bridge or
            # dock well above the water must not be snapped down to water level.
            if abs(float(z) - float(liq.level)) > 2.5:
                return False
            pz = min(float(z), float(liq.level) - 0.1)
            return bool(self.search._swim_valid((x, y, pz)))
        except Exception:
            return False

    def validate_point(self, x, y, z):
        """Validate VMAP/Nav3D open space at (x,y,z), snapping Z to floor (or swim level)."""
        key = (round(x, 1), round(y, 1), round(z, 1))
        if key in self.valid_cache:
            return self.valid_cache[key]
        try:
            floor = self.res.get_height(x, y, z + 3.0, True, 50.0)
            if floor > -100000.0 and abs(floor - z) <= 4.0:
                fz = floor + 0.6
                if self.search._air_valid((x, y, fz)):
                    ceiling = self.search._ceiling_z(x, y, fz)
                    headroom = 50.0 if math.isinf(ceiling) else ceiling - floor
                    if headroom >= 2.5:
                        out = (round(x, 2), round(y, 2), round(float(floor), 2),
                               round(float(headroom), 2))
                        self.valid_cache[key] = out
                        return out
            # Lake/ocean navmesh lies at the water surface while the VMAP floor
            # (lake bed) can be much deeper: accept swim-valid water points.
            liq = self.res.get_liquid_data(x, y, z, 2.03128)
            if liq is not None and liq.level > -100000.0 and abs(float(z) - float(liq.level)) <= 2.5:
                pz = min(float(z), float(liq.level) - 0.1)
                if self.search._swim_valid((x, y, pz)):
                    out = (round(x, 2), round(y, 2), round(float(pz), 2), 10.0)
                    self.valid_cache[key] = out
                    return out
            self.valid_cache[key] = None
            return None
        except Exception:
            self.valid_cache[key] = None
            return None

    def snap_to_navmesh(self, tx, ty, tz):
        """Find nearest valid mmap navmesh point to target, with real floor."""
        key = (round(tx, 1), round(ty, 1), round(tz, 1))
        if key in self.reach_cache.get("snap", {}):
            return self.reach_cache["snap"][key]
        snap_cache = self.reach_cache.setdefault("snap", {})
        if self.is_oob:
            snap_cache[key] = None
            return None
        res = None
        for ext in ((5.0, 8.0, 5.0), (10.0, 12.0, 10.0), (20.0, 15.0, 20.0),
                    (35.0, 20.0, 35.0)):
            try:
                ref, closest = self.nav.find_nearest_poly((ty, tz, tx), ext, self.filter)
            except Exception:
                continue
            if not ref or closest is None:
                continue
            wx, wy, wz = closest[2], closest[0], closest[1]
            dist_xy = math.hypot(wx - tx, wy - ty)
            if dist_xy > ext[0] + 1.0:
                continue
            val = self.validate_point(wx, wy, wz)
            if val is None:
                continue
            vx, vy, vz, headroom = val
            d3 = math.sqrt((vx - tx) ** 2 + (vy - ty) ** 2 + (vz - tz) ** 2)
            cand = (vx, vy, vz, headroom, d3, abs(vz - tz))
            if res is None or cand[4] < res[4]:
                res = cand
            if d3 <= 4.0:
                break
        snap_cache[key] = res
        return res

    def _vmap_floor_near(self, x, y, z, tol=4.0):
        """Return the VMAP floor if the point stands on WMO geometry."""
        try:
            vm = self.res.get_vmap_data(x, y, z + min(tol, 3.0))
        except Exception:
            return None
        if not vm:
            return None
        floor = getattr(vm, "floor_z", None)
        if floor is None or floor <= -100000.0:
            return None
        return floor if abs(floor - z) <= tol else None

    def _wmo_heights_above(self, x, y, z, max_height=200.0, max_hits=6):
        """WMO surfaces above z at this XY, highest first."""
        try:
            tree = self.res._tree()
        except Exception:
            return []
        if tree is None:
            return []
        hits = []
        query_z = z + max_height
        for _ in range(max_hits):
            try:
                h = tree.get_height(x, y, query_z, max_height + 5.0)
            except Exception:
                break
            if h is None or not math.isfinite(h) or h <= z + 4.0:
                break
            hits.append(float(h))
            query_z = h - 0.5
        return hits

    def _wmo_context(self, px, py, base, hits):
        """True when WMO geometry sits above the terrain at or near this XY."""
        if hits:
            return True
        for radius in (8.0, 16.0):
            for i in range(8):
                angle = i * math.pi / 4.0
                hx = px + math.cos(angle) * radius
                hy = py + math.sin(angle) * radius
                if self._wmo_heights_above(hx, hy, base):
                    return True
        return False

    def snap_fallback_point(self, px, py):
        """Snap a POI outline/centroid XY to a valid navmesh point.

        Prefers the navmesh floor nearest the raw terrain surface (so a hub
        point above a cave does not pick the cave floor), but searches lower
        floors when no surface navmesh exists (interior/instance blobs).
        When WMO geometry sits above the raw terrain (Stormwind, Orgrimmar,
        ...), the bare terrain plane under the WMO is not a valid floor: snap
        to a WMO-floor navmesh polygon instead, or reject the sample.
        """
        if self.is_oob:
            return None
        key = (round(px, 1), round(py, 1))
        cache = self.reach_cache.setdefault("fallback_snap", {})
        if key in cache:
            return cache[key]
        gh = None
        try:
            gh = self.res.get_grid_height(px, py)
        except Exception:
            pass
        pref_z = gh if (gh is not None and gh > -100000.0) else None
        if pref_z is None:
            try:
                h = self.res.get_height(px, py, 2000.0, True, 4000.0)
                if h > -100000.0:
                    pref_z = h
            except Exception:
                pass
        base = pref_z if pref_z is not None else 0.0
        wmo_hits = self._wmo_heights_above(px, py, base) if pref_z is not None else []
        wmo_context = pref_z is not None and self._wmo_context(px, py, base, wmo_hits)
        if wmo_context:
            z_guesses = []
            for h in wmo_hits:
                z_guesses.extend((h, h - 2.0, h + 1.0))
            for off in (10.0, 20.0, 30.0, 45.0, 60.0, 90.0, 130.0, 180.0, 240.0, 320.0):
                z_guesses.append(base + off)
            for off in (0.0, -10.0, -40.0, -100.0, -200.0, -350.0):
                z_guesses.append(base + off)
            z_guesses.extend((0.0, 500.0))
            ordered = []
            seen_z = set()
            for zc in sorted(z_guesses, key=lambda v: abs(v - base)):
                zk = round(zc, 1)
                if zk in seen_z:
                    continue
                seen_z.add(zk)
                ordered.append(zc)
            for zc in ordered:
                for ext in ((8.0, 20.0, 8.0), (18.0, 45.0, 18.0), (35.0, 120.0, 35.0)):
                    try:
                        ref, closest = self.nav.find_nearest_poly((py, zc, px), ext, self.filter)
                    except Exception:
                        continue
                    if not ref or closest is None:
                        continue
                    wx, wy, wz = closest[2], closest[0], closest[1]
                    val = self.validate_point(wx, wy, wz)
                    if val is None:
                        continue
                    vx, vy, vz, headroom = val
                    if abs(vx - px) > 80.0 or abs(vy - py) > 80.0:
                        continue
                    # A bare terrain polygon under the WMO stays invalid even
                    # when the navmesh has one.
                    if self._vmap_floor_near(vx, vy, vz) is None:
                        break
                    cache[key] = (vx, vy, vz, headroom)
                    return cache[key]
            cache[key] = None
            return None
        z_guesses = []
        for off in (0.0, -10.0, -40.0, -100.0, -200.0, -350.0):
            z_guesses.append(base + off)
        if pref_z is not None:
            z_guesses.append(0.0)
            z_guesses.append(500.0)
        best = None
        for zc in z_guesses:
            for ext in ((8.0, 20.0, 8.0), (18.0, 45.0, 18.0), (35.0, 120.0, 35.0)):
                try:
                    ref, closest = self.nav.find_nearest_poly((py, zc, px), ext, self.filter)
                except Exception:
                    continue
                if not ref or closest is None:
                    continue
                wx, wy, wz = closest[2], closest[0], closest[1]
                val = self.validate_point(wx, wy, wz)
                if val is None:
                    continue
                vx, vy, vz, headroom = val
                if abs(vx - px) > 80.0 or abs(vy - py) > 80.0:
                    continue
                hd = math.hypot(vx - px, vy - py)
                pref_pen = abs(vz - pref_z) if pref_z is not None else 0.0
                score = (pref_pen, hd)
                if best is None or score < best[0]:
                    best = (score, (vx, vy, vz, headroom))
                # A close surface hit is sufficient.
                if pref_z is not None and pref_pen <= 8.0 and hd <= 6.0:
                    cache[key] = best[1]
                    return best[1]
                break
        cache[key] = best[1] if best else None
        return cache[key]

    def _probe_once(self, pg, ax, ay, az, bx, by, bz, timeout):
        # Arm the timeout inside the try and disarm under SIG_IGN: a late
        # SIGALRM delivered while restoring the handler must never escape
        # probe_path and kill the worker (it did, on map 571).
        old = signal.signal(signal.SIGALRM, _alarm)
        try:
            signal.setitimer(signal.ITIMER_REAL, timeout)
            try:
                ok = pg.calculate_path(ax, ay, az, bx, by, bz)
            except _Timeout:
                return None, False
            except Exception:
                return None, False
        finally:
            try:
                signal.signal(signal.SIGALRM, signal.SIG_IGN)
                signal.setitimer(signal.ITIMER_REAL, 0.0)
                signal.signal(signal.SIGALRM, old)
            except _Timeout:
                pass
        exceeded = bool(getattr(pg, "_max_nodes_exceeded", False))
        if not ok:
            return None, exceeded
        ptype = int(pg.path_type)
        pts = pg.path_points
        if not pts or len(pts) < 2:
            return None, exceeded
        end = pts[-1]
        # PATHFIND_INCOMPLETE=4, NOPATH=8, NOT_USING_PATH=16
        if ptype & (4 | 8 | 16):
            # Navmesh water polygons can be an isolated tile/partial path; swimming
            # still reaches a water target if the partial path ends nearby at the
            # same water surface.
            if (ptype & 4) and not (ptype & (8 | 16)) and self.is_swim_point(bx, by, bz):
                if math.hypot(end[0] - bx, end[1] - by) <= 8.0 and abs(end[2] - bz) <= 6.0:
                    return True, False
            return None, exceeded
        if math.hypot(end[0] - bx, end[1] - by) > 3.0 or abs(end[2] - bz) > 6.0:
            return None, exceeded
        return True, False

    def probe_path(self, ax, ay, az, bx, by, bz):
        pkey = (round(ax, 1), round(ay, 1), round(az, 1),
                round(bx, 1), round(by, 1), round(bz, 1))
        probe_cache = self.reach_cache.setdefault("probe", {})
        if pkey in probe_cache:
            return True if probe_cache[pkey] else None
        ok, exceeded = self._probe_once(self.pg, ax, ay, az, bx, by, bz, _TIMEOUT)
        if ok is None and exceeded:
            if self.pg_deep is None:
                self.pg_deep = PathGenerator(
                    self.nav, filt=self.filter, profile=self._pg_profile,
                    liquid=self._pg_liquid, max_nodes=40000)
            # Long cave routes need more time than a normal local probe.
            ok, _ = self._probe_once(self.pg_deep, ax, ay, az, bx, by, bz, _TIMEOUT * 5.0)
        result = bool(ok)
        if len(probe_cache) > 250000:
            probe_cache.clear()
        probe_cache[pkey] = result
        return True if result else None

    def nearest_nodes(self, x, y, z, k=4, outdoor_only=False):
        if not self.node_grid:
            return []
        cx, cy = int(x // 250), int(y // 250)
        found = []
        max_ring = 20
        for ring in range(max_ring + 1):
            for gx in range(cx - ring, cx + ring + 1):
                for gy in range(cy - ring, cy + ring + 1):
                    if ring > 0 and gx != cx - ring and gx != cx + ring and gy != cy - ring and gy != cy + ring:
                        continue
                    for idx in self.node_grid.get((gx, gy), ()):
                        n = self.nodes[idx]
                        if outdoor_only and not n[3]:
                            continue
                        d = math.sqrt((n[0] - x) ** 2 + (n[1] - y) ** 2 + (n[2] - z) ** 2)
                        found.append((d, n))
            if len(found) >= k and ring >= 1:
                break
        found.sort(key=lambda t: t[0])
        return found[:k]

    def _terrain_ref_candidates(self, x, y, z, max_refs=2):
        """Nearby outdoor terrain points (raw XYZ, PathGenerator snaps them)."""
        refs = []
        for radius in (25.0, 50.0, 100.0, 200.0, 400.0):
            for i in range(8):
                ang = i * math.pi / 4.0
                sx = x + math.cos(ang) * radius
                sy = y + math.sin(ang) * radius
                try:
                    gh = self.res.get_grid_height(sx, sy)
                except Exception:
                    continue
                if gh <= -100000.0:
                    continue
                # Reject sample points below the candidate's level when looking
                # for regular terrain near an elevated point.
                if not self.is_regular_outdoor(sx, sy, gh):
                    continue
                refs.append((sx, sy, float(gh)))
                if len(refs) >= max_refs:
                    return refs
        return refs

    def _record_reach_hint(self, x, y, z):
        cell = self.reach_hints[(int(math.floor(x / 128.0)), int(math.floor(y / 128.0)))]
        for hx, hy, hz in cell:
            if (hx - x) ** 2 + (hy - y) ** 2 + (hz - z) ** 2 < 16.0:
                return
        if len(cell) >= 16:
            cell.pop(0)
        cell.append((x, y, z))

    def _nearby_reach_hints(self, x, y, z, limit=2):
        cx, cy = int(math.floor(x / 128.0)), int(math.floor(y / 128.0))
        found = []
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for hx, hy, hz in self.reach_hints.get((cx + dx, cy + dy), ()):
                    d = math.sqrt((hx - x) ** 2 + (hy - y) ** 2 + (hz - z) ** 2)
                    if d <= 450.0:
                        found.append((d, hx, hy, hz))
        found.sort(key=lambda t: t[0])
        return [(hx, hy, hz) for _, hx, hy, hz in found[:limit]]

    def is_reachable(self, x, y, z):
        key = (round(x, 1), round(y, 1), round(z, 1))
        if key in self.reach_cache.get("reach", {}):
            return self.reach_cache["reach"][key]
        rc = self.reach_cache.setdefault("reach", {})
        if self.is_oob:
            rc[key] = (False, "no-navmesh")
            return rc[key]
        if self.skip_reach:
            rc[key] = (True, "skipped")
            return rc[key]
        outdoor_self = self.is_regular_outdoor(x, y, z)
        refs = []
        if not outdoor_self:
            # Reuse nearby already-verified points as short interior probes.
            for hx, hy, hz in self._nearby_reach_hints(x, y, z, 2):
                if self.probe_path(hx, hy, hz, x, y, z):
                    rc[key] = (True, "hint")
                    self._record_reach_hint(x, y, z)
                    return rc[key]
        # Short local terrain probes first for outdoor points, then travel nodes.
        if outdoor_self:
            for tx, ty, tz in self._terrain_ref_candidates(x, y, z, max_refs=2):
                refs.append((tx, ty, tz, "terrain-near"))
            if self.has_outdoor_nodes:
                for d, n in self.nearest_nodes(x, y, z, k=3, outdoor_only=True):
                    refs.append((n[0], n[1], n[2], f"travel-outdoor:{n[4]}"))
        else:
            # Interior / instance travel nodes first: a cave floor node is the
            # right start for an interior point. Nearby outdoor nodes can sit
            # above the cave roof and need a much longer search.
            any_nodes = self.nearest_nodes(x, y, z, k=6, outdoor_only=False)
            for d, n in any_nodes:
                if not n[3]:
                    refs.append((n[0], n[1], n[2], f"travel:{n[4]}"))
            if self.has_outdoor_nodes:
                for d, n in self.nearest_nodes(x, y, z, k=4, outdoor_only=True):
                    refs.append((n[0], n[1], n[2], f"travel-outdoor:{n[4]}"))
            for tx, ty, tz in self._terrain_ref_candidates(x, y, z, max_refs=3):
                refs.append((tx, ty, tz, "terrain"))
            for d, n in any_nodes:
                if n[3]:
                    refs.append((n[0], n[1], n[2], f"travel:{n[4]}"))
        seen_ref = set()
        for rx, ry, rz, label in refs:
            rk = (round(rx, 1), round(ry, 1), round(rz, 1), label)
            if rk in seen_ref:
                continue
            seen_ref.add(rk)
            if (rx - x) ** 2 + (ry - y) ** 2 + (rz - z) ** 2 > 5000.0 ** 2:
                continue
            if self.probe_path(rx, ry, rz, x, y, z):
                rc[key] = (True, label)
                self._record_reach_hint(x, y, z)
                return rc[key]
        rc[key] = (False, "unreachable")
        return rc[key]


def _ctx(map_id: int) -> MapContext:
    ctx = _CTX_CACHE.get(map_id)
    if ctx is not None:
        if map_id in _CTX_ORDER:
            _CTX_ORDER.remove(map_id)
        _CTX_ORDER.append(map_id)
        return ctx
    ctx = MapContext(map_id)
    _CTX_CACHE[map_id] = ctx
    _CTX_ORDER.append(map_id)
    while len(_CTX_ORDER) > _CTX_MAX:
        old = _CTX_ORDER.pop(0)
        _CTX_CACHE.pop(old, None)
    return ctx


def _fallback_raw_samples(poly: list[tuple[float, float]]) -> list[tuple[float, float, str]]:
    """Candidate XY samples from a POI blob polygon (no navmesh sampling yet).

    Uses the blob vertices + centroid, plus a coarse interior grid for large
    polygons so walkable interiors are not missed. Nearby points are later
    clustered at 15 yd (cluster size boosts rank); isolated points are kept.
    """
    if not poly:
        return []
    if len(poly) == 1:
        return [(poly[0][0], poly[0][1], "poi-point")]
    samples = []
    seen = set()
    def add(x, y, tag):
        key = (round(x, 2), round(y, 2))
        if key in seen:
            return
        seen.add(key)
        samples.append((x, y, tag))
    for x, y in poly:
        add(x, y, "poi-vertex")
    cx, cy = polygon_centroid(poly)
    add(cx, cy, "poi-centroid")
    if len(poly) == 2:
        add((poly[0][0] + poly[1][0]) / 2, (poly[0][1] + poly[1][1]) / 2, "poi-mid")
    elif len(poly) >= 3:
        xs = [p[0] for p in poly]; ys = [p[1] for p in poly]
        minx, maxx, miny, maxy = min(xs), max(xs), min(ys), max(ys)
        diag = math.hypot(maxx - minx, maxy - miny)
        if diag > 60.0:
            # 3x3 interior grid, keeping only points inside the polygon.
            for ix in (0.25, 0.5, 0.75):
                for iy in (0.25, 0.5, 0.75):
                    gx = minx + (maxx - minx) * ix
                    gy = miny + (maxy - miny) * iy
                    if point_in_poly(gx, gy, poly):
                        add(gx, gy, "poi-grid")
    return samples


def _process_cluster(ctx: MapContext, task_key, map_id, cl, poly, fallback_if_empty=False):
    """Convert a raw cluster to one validated/reachable candidate row."""
    # cl tuples: (map,x,y,z,source_id,tier,kind,detail)
    cl = sorted(cl, key=lambda p: (-int(p[5]),))
    # Weighted centroid for sorting / fallback.
    target = None
    best_meta = None
    max_tier = max(int(p[5]) for p in cl)
    for p in cl[:8]:
        if int(p[0]) != map_id:
            continue
        got = ctx.snap_to_navmesh(float(p[1]), float(p[2]), float(p[3]))
        if got is None:
            continue
        x, y, z, headroom, d3, dz = got
        # Prefer higher tier first; within same tier nearest snap.
        score = (-int(p[5]), d3)
        if best_meta is None or score < best_meta[0]:
            best_meta = (score, x, y, z, headroom, p)
        if int(p[5]) == max_tier and d3 <= 3.0:
            break
    if best_meta is None:
        return None, "invalid-space"
    _, x, y, z, headroom, chosen = best_meta
    ok, ref = ctx.is_reachable(x, y, z)
    if not ok:
        return None, f"unreachable:{ref}"
    support = len(cl)
    max_tier = max(int(p[5]) for p in cl)
    kinds = sorted({str(p[6]) for p in cl})
    dist = polygon_distance(x, y, poly) if poly else 0.0
    support_bonus = min(25, 4 * max(0, support - 1))
    closeness = 5 if (poly and dist <= 10.0) else (2 if (poly and dist <= 30.0) else 0)
    confidence = max(1, min(100, max_tier + support_bonus + closeness))
    ev = ";".join(kinds[:4])
    detail = ""
    for p in cl[:3]:
        if p[7]:
            detail = str(p[7])[:60]
            break
    evidence = f"support={support};tier={max_tier};{ev}"
    if detail:
        evidence += f";{detail}"
    evidence = evidence[:255]
    row = {
        "key": task_key, "map_id": map_id, "x": x, "y": y, "z": z,
        "confidence": confidence, "evidence": evidence,
        "support": support, "tier": max_tier, "dist": round(dist, 1),
        "headroom": headroom, "source": chosen[7] if len(chosen) > 7 else "",
        "walkable": [(round(x, 2), round(y, 2), round(z, 2))],
    }
    return row, None


def _process_fallback(ctx: MapContext, key, map_id, poly):
    """Build destination rows for a blob with no exact objective evidence."""
    raw = _fallback_raw_samples(poly)
    snapped = []
    rejects = []
    for idx, (px, py, tag) in enumerate(raw):
        got = ctx.snap_fallback_point(px, py)
        if got is None:
            rejects.append((key, map_id, f"fallback-invalid:{tag}"))
            continue
        x, y, z, headroom = got
        snapped.append((round(x, 2), round(y, 2), round(z, 2), headroom, tag, idx))
    if not snapped:
        return [], rejects
    # cluster snapped points at 15 yd 3D
    by_map_pts = [(map_id, s[0], s[1], s[2], ("poi", s[5]), 30, "fallback", s[4]) for s in snapped]
    clusters = cluster_points(by_map_pts, CLUSTER_RADIUS)
    rows = []
    for cl in clusters:
        # choose valid snapped point with best headroom, tie closest to centroid
        cx = sum(float(p[1]) for p in cl) / len(cl)
        cy = sum(float(p[2]) for p in cl) / len(cl)
        best = min(cl, key=lambda p: (-float(p[3]), math.hypot(float(p[1]) - cx, float(p[2]) - cy)))
        # recover headroom from original snapped list (by coords)
        x, y, z = float(best[1]), float(best[2]), float(best[3])
        headroom = 0.0
        for s in snapped:
            if abs(s[0] - x) < 0.02 and abs(s[1] - y) < 0.02 and abs(s[2] - z) < 0.02:
                headroom = s[3]
                break
        ok, ref = ctx.is_reachable(x, y, z)
        if not ok:
            rejects.append((key, map_id, f"unreachable:{ref}"))
            continue
        support = len(cl)
        dist = polygon_distance(x, y, poly)
        confidence = max(1, min(100, 30 + min(25, 4 * max(0, support - 1)) + (5 if dist <= 10 else 0)))
        rows.append({
            "key": key, "map_id": map_id, "x": x, "y": y, "z": z,
            "confidence": confidence,
            "evidence": f"fallback;support={support};tier=30;poi-fallback;{cl[0][7]}",
            "support": support, "tier": 30, "dist": round(dist, 1),
            "headroom": headroom, "source": str(cl[0][7]),
            "walkable": [(round(x, 2), round(y, 2), round(z, 2))],
        })
    return rows, rejects


def _process_task(task, ctx_override=None):
    kind = task[0]
    if kind == "clusters":
        _, key, map_id, raw_clusters, poly, fallback_enabled = task
        ctx = ctx_override if ctx_override is not None else _ctx(map_id)
        rows = []
        rejects = []
        for cl in raw_clusters:
            if int(cl[0][0]) != map_id:
                continue
            row, err = _process_cluster(ctx, key, map_id, cl, poly)
            if row:
                rows.append(row)
            elif err:
                rejects.append((key, map_id, err))
        return rows, rejects
    if kind == "fallback":
        _, key, map_id, poly = task
        ctx = ctx_override if ctx_override is not None else _ctx(map_id)
        return _process_fallback(ctx, key, map_id, poly)
    return [], []


class NativeGeometryClient:
    """File-queue client for the worldserver quest POI Z geometry worker."""

    def __init__(self, directory):
        self.directory = Path(directory)
        self.directory.mkdir(parents=True, exist_ok=True)  # NOSONAR

    def run(self, commands, timeout=600.0):
        req = self.directory / "request.txt"
        res = self.directory / "response.txt"
        if res.exists():
            res.unlink()
        tmp = self.directory / "request.txt.tmp"
        tmp.write_text("\n".join(commands) + "\n")  # NOSONAR
        tmp.replace(req)
        deadline = time.time() + timeout
        while not res.exists():
            if time.time() > deadline:
                raise RuntimeError(
                    "native geometry worker timed out; start it with "
                    f".playerbots poiz worker {self.directory}")
            time.sleep(0.02)
        text = res.read_text()
        res.unlink()
        return text.splitlines()


class PrefetchContext:
    """Drop-in MapContext for one native batch (dry pass collects REACH keys)."""

    def __init__(self, snaps, fallbacks, reach=None, collect=None):
        self.snaps = snaps
        self.fallbacks = fallbacks
        self.reach = reach or {}
        self.collect = collect

    @staticmethod
    def _k3(x, y, z):
        return (round(float(x), 3), round(float(y), 3), round(float(z), 3))

    def snap_to_navmesh(self, tx, ty, tz):
        return self.snaps.get(self._k3(tx, ty, tz))

    def snap_fallback_point(self, px, py):
        key = (round(float(px), 3), round(float(py), 3))
        return self.fallbacks.get(key)

    def is_reachable(self, x, y, z):
        key = self._k3(x, y, z)
        if key in self.reach:
            return self.reach[key]
        if self.collect is not None:
            self.collect.add(key)
        return (False, "unreachable")


def _parse_ok_float(line, count):
    parts = line.split()
    if not parts or parts[0] != "OK" or len(parts) < 1 + count:
        return None
    try:
        return tuple(float(v) for v in parts[1:1 + count])
    except ValueError:
        return None


def _native_process_map(map_id, map_tasks, client, log):
    queries = []
    snap_index = {}
    fallback_index = {}
    for task in map_tasks:
        if task[0] == "clusters":
            _, _key, _mid, raw_clusters, _poly, _fb = task
            for cl in raw_clusters:
                if int(cl[0][0]) != map_id:
                    continue
                ordered = sorted(cl, key=lambda p: (-int(p[5]),))
                for p in ordered[:8]:
                    if int(p[0]) != map_id:
                        continue
                    sk = PrefetchContext._k3(p[1], p[2], p[3])
                    if sk not in snap_index:
                        snap_index[sk] = len(queries)
                        queries.append(f"SNAP {float(p[1]):.4f} {float(p[2]):.4f} {float(p[3]):.4f}")
        elif task[0] == "fallback":
            _, _key, _mid, poly = task
            for px, py, _tag in _fallback_raw_samples(poly):
                fk = (round(float(px), 3), round(float(py), 3))
                if fk not in fallback_index:
                    fallback_index[fk] = len(queries)
                    queries.append(f"FALLBACK {float(px):.4f} {float(py):.4f}")

    snaps = {}
    fallbacks = {}
    if queries:
        lines = client.run([f"MAP {map_id}"] + queries)
        if len(lines) != len(queries):
            raise RuntimeError(f"native geometry response mismatch: {len(lines)} != {len(queries)}")
        for key, idx in snap_index.items():
            val = _parse_ok_float(lines[idx], 6)
            snaps[key] = val
        for key, idx in fallback_index.items():
            val = _parse_ok_float(lines[idx], 4)
            fallbacks[key] = val

    dry_collect = set()
    dry_ctx = PrefetchContext(snaps, fallbacks, collect=dry_collect)
    for task in map_tasks:
        _process_task(task, dry_ctx)

    reach = {}
    if dry_collect:
        keys = sorted(dry_collect)
        cmds = [f"MAP {map_id}"] + [f"REACH {x:.2f} {y:.2f} {z:.2f}" for x, y, z in keys]
        lines = client.run(cmds)
        if len(lines) != len(keys):
            raise RuntimeError(f"native REACH response mismatch: {len(lines)} != {len(keys)}")
        for key, line in zip(keys, lines):
            parts = line.split()
            if parts and parts[0] == "OK":
                reach[key] = (True, " ".join(parts[1:]) or "native")
            else:
                reach[key] = (False, " ".join(parts[1:]) or "unreachable")

    ctx = PrefetchContext(snaps, fallbacks, reach=reach)
    rows, rejects = [], []
    for task in map_tasks:
        r, j = _process_task(task, ctx)
        rows.extend(r)
        rejects.extend(j)
    log(f"native map {map_id}: tasks {len(map_tasks)} rows {len(rows)} rejects {len(rejects)}")
    return rows, rejects


# Main bake planning ---------------------------------------------------------

def filter_synthetic_points(meta: dict, points: list[EvidencePoint]) -> list[EvidencePoint]:
    """Keep only specific, meaningful sources for no-POI item objectives.

    Generic world-drop/crafting material loot (normal loot tier only) can
    have tens of thousands of spawn points and does not name a quest
    destination; the client also has no POI for it. Quest-item / quest-loot /
    spell-target / vendor sources are kept (highest tier class).
    """
    if meta.get("type") not in ("item", "drop"):
        return points
    if not points:
        return []
    max_tier = max(p.tier for p in points)
    if max_tier < 60:
        return []
    keep_tier = max(60, max_tier - 10)
    return [p for p in points if p.tier >= keep_tier]


def load_travel_nodes():
    out = defaultdict(list)
    try:
        rows = sql("SELECT id, map_id, x, y, z FROM playerbots_travelnode", db="playerbots")
        for r in rows:
            out[int(r["map_id"])].append((float(r["x"]), float(r["y"]), float(r["z"]), int(r["id"])))
    except Exception as exc:
        print(f"WARN: could not load travel nodes: {exc}", flush=True)
    return dict(out)


def _build_sql(final_rows) -> str:
    lines = [
        "-- playerbots_quest_poi_z: baked walkable destination candidates for quest POIs.",
        "-- Generated by mod-playerbots/apps/quest_poi_z_baker/quest_poi_z_baker.py.",
        "-- Regenerate with: python3 apps/quest_poi_z_baker/quest_poi_z_baker.py --all \\",
        "--   --out apps/quest_poi_z_baker/data --mmaps <path>",
        "-- Source database and checksums: apps/quest_poi_z_baker/data/manifest.json",
        "CREATE TABLE IF NOT EXISTS `playerbots_quest_poi_z` (",
        "  `Id` INT UNSIGNED NOT NULL AUTO_INCREMENT,",
        "  `QuestId` INT UNSIGNED NOT NULL,",
        "  `PoiIdx` SMALLINT UNSIGNED NOT NULL,",
        "  `ObjectiveIndex` SMALLINT NOT NULL DEFAULT -1,",
        "  `PointIdx` SMALLINT UNSIGNED NOT NULL,",
        "  `MapId` SMALLINT UNSIGNED NOT NULL,",
        "  `X` FLOAT NULL,",
        "  `Y` FLOAT NULL,",
        "  `Z` FLOAT NOT NULL,",
        "  `Rank` SMALLINT UNSIGNED NOT NULL DEFAULT 1,",
        "  `Confidence` TINYINT UNSIGNED NOT NULL DEFAULT 0,",
        "  `Evidence` VARCHAR(255) NOT NULL DEFAULT '',",
        "  `NavmeshOk` TINYINT UNSIGNED NOT NULL DEFAULT 1,",
        "  `WalkablePoints` TEXT NULL,",
        "  PRIMARY KEY (`Id`),",
        "  KEY `idx_quest` (`QuestId`, `PoiIdx`),",
        "  KEY `idx_quest_obj` (`QuestId`, `ObjectiveIndex`)",
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;",
        "TRUNCATE TABLE `playerbots_quest_poi_z`;",
    ]
    insert_rows = []
    for r in final_rows:
        key = r["key"]
        walk = ";".join(f"{p[0]:.2f},{p[1]:.2f},{p[2]:.2f}" for p in r["walkable"])
        ev = r["evidence"].replace("\\", "\\\\").replace("'", "''")
        insert_rows.append(
            f"({key[0]},{key[1]},0,{key[2]},{r['map_id']},"
            f"{r['x']:.2f},{r['y']:.2f},{r['z']:.2f},{r['rank']},"
            f"{r['confidence']},'{ev}',1,'{walk}')")
    for i in range(0, len(insert_rows), 200):
        lines.append(
            "INSERT INTO `playerbots_quest_poi_z` "
            "(`QuestId`,`PoiIdx`,`PointIdx`,`ObjectiveIndex`,`MapId`,`X`,`Y`,`Z`,"
            "`Rank`,`Confidence`,`Evidence`,`NavmeshOk`,`WalkablePoints`) VALUES "
            + ",".join(insert_rows[i:i + 200]) + ";")
    return "\n".join(lines) + "\n"


def _bundle_hash() -> str:
    hasher = hashlib.sha256()
    paths = [Path(__file__), Path(__file__).with_name("quest_poi_z_sources.py"),
             Path(__file__).with_name("db.py")]
    paths += sorted((Path(__file__).parent / "terrain").rglob("*.py"))
    for path in paths:
        hasher.update(path.read_bytes())
    return hasher.hexdigest()


def _write_checkpoint(outdir, map_id, rows, rejects):
    """Persist one completed map's pre-collapse rows/rejects (resume support)."""
    tmp = outdir / f"map_{map_id}.json.tmp"
    tmp.write_text(json.dumps({"rows": rows, "rejects": rejects}))  # NOSONAR
    tmp.replace(outdir / f"map_{map_id}.json")


def _load_checkpoint(outdir, map_id):
    path = outdir / f"map_{map_id}.json"
    if not path.exists():
        return None
    data = json.loads(path.read_text())
    for r in data["rows"]:
        r["key"] = tuple(r["key"])
        r["walkable"] = [tuple(p) for p in r["walkable"]]
    return data["rows"], data["rejects"]


def main() -> None:
    global TRAVEL_NODES, MMAPS_DIR, _SKIP_REACH
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--out", default=None,
                    help="output directory (full bake defaults to apps/quest_poi_z_baker/data; "
                         "required with --quests)")
    ap.add_argument("--quests", default="", help="comma separated quest ids")
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--workers", type=int, default=12)
    ap.add_argument("--spell-dbc", default="")
    ap.add_argument("--mmaps", default="",
                    help="mmaps directory (maps/vmaps default to ACORE_DATA_PATH or its siblings)")
    ap.add_argument("--db-host", default=None)
    ap.add_argument("--db-port", type=int, default=None)
    ap.add_argument("--db-user", default=None)
    ap.add_argument("--db-password", default=None)
    ap.add_argument("--db-name", default=None)
    ap.add_argument("--playerbots-db-name", default=None)
    ap.add_argument("--no-reachability", action="store_true",
                    help="skip reachability (debug / fast prototyping)")
    ap.add_argument("--max-quests", type=int, default=0)
    ap.add_argument("--plan-only", action="store_true")
    ap.add_argument("--resume", action="store_true",
                    help="reuse per-map checkpoint files in --out instead of re-baking them")
    ap.add_argument("--native-dir", default="",
                    help="use worldserver geometry worker watching this directory")
    args = ap.parse_args()
    if args.quests and args.out is None:
        ap.error("pass --out with --quests so the committed data/ artifact is not overwritten")

    t0 = time.time()
    def log(*a):
        print(f"[{time.time() - t0:.0f}s]", *a, flush=True)

    outdir = Path(args.out) if args.out else TOOL_DIR / "data"  # NOSONAR
    outdir.mkdir(parents=True, exist_ok=True)  # NOSONAR
    MMAPS_DIR = args.mmaps or None
    configure(host=args.db_host, port=args.db_port, user=args.db_user,
              password=args.db_password, database=args.db_name,
              playerbots_database=args.playerbots_db_name)

    D = QuestSourceData(args.spell_dbc or None)
    log("source data loaded; quests", len(D.quests))

    TRAVEL_NODES = {} if args.no_reachability else load_travel_nodes()
    log("travel nodes maps", len(TRAVEL_NODES), "total", sum(len(v) for v in TRAVEL_NODES.values()))
    if args.no_reachability:
        _SKIP_REACH = True

    if args.quests:
        quest_ids = [int(x) for x in args.quests.split(",") if x.strip()]
    elif args.all:
        quest_ids = sorted(D.quests)
    else:
        quest_ids = sorted(D.poi_blobs and {q for q, _ in D.poi_blobs} | set(D.quests))
    if args.max_quests:
        quest_ids = quest_ids[:args.max_quests]
    log("baking quests", len(quest_ids))

    # Blobs by quest and objective index.
    blobs_by_qoi = defaultdict(list)  # (qid,oi) -> [(pid,map,poly)]
    oi_by_quest = defaultdict(set)
    for (qid, pid), b in D.poi_blobs.items():
        if qid not in D.quests:
            continue
        oi = b["ObjectiveIndex"]
        pts = D.poi_points.get((qid, pid), [])
        poly = [(x, y) for _idx, x, y in pts]
        # Polygons with zero points still have map info; represent empty.
        blobs_by_qoi[(qid, oi)].append((pid, b["MapID"], poly))
        oi_by_quest[qid].add(oi)

    # Build work tasks.
    tasks = defaultdict(list)  # map_id -> list of task tuples
    planned_rows = 0
    planned_keys = 0
    fallback_tasks = 0
    collapsed = 0
    skip_no_source = 0
    collapse_objectives = set()

    for qid in quest_ids:
        # Objective indices to resolve for this quest: all real POI OIs plus
        # objective slots lacking a real POI row (synthetic).
        real_ois = set(oi_by_quest.get(qid, ()))
        slots = D.quest_objective_slots(qid)
        # Ensure objective indices named by POI rows are resolved too, even if
        # their template slot is empty (POI 10-13 / weird data).
        target_ois = set(real_ois) | set(slots)
        if OI_TURNIN not in real_ois:
            target_ois.add(OI_TURNIN)
        if not target_ois:
            continue
        for oi in sorted(target_ois):
            has_real = oi in real_ois
            if not has_real:
                # Synthetic only for genuine objective slots (or turn-in with
                # static enders) and never for arbitrary empty OIs.
                if oi == OI_TURNIN:
                    pass
                elif oi not in slots:
                    continue
            ev, meta = D.resolve_objective(qid, oi)
            if not ev:
                if has_real:
                    if meta.get("type") == "npcgo" and int(meta.get("count") or 0) <= 1:
                        collapse_objectives.add((qid, oi))
                    # Fallback sampling for real blobs with no exact evidence.
                    for pid, map_id, poly in blobs_by_qoi[(qid, oi)]:
                        if not poly:
                            continue
                        key = (qid, pid, oi)
                        tasks[int(map_id)].append(("fallback", key, int(map_id), poly))
                        planned_keys += 1
                        fallback_tasks += 1
                        planned_rows += 1
                elif oi == OI_TURNIN:
                    pass
                else:
                    skip_no_source += 1
                continue
            points = list(ev.values())
            # Synthetic case: no real POI row for this objective.
            if not has_real:
                if oi == OI_TURNIN and (qid, OI_TURNIN) in blobs_by_qoi:
                    continue
                points = filter_synthetic_points(meta, points)
                if not points:
                    skip_no_source += 1
                    continue
                collapse = is_collapseable(meta, points)
                clusters = cluster_points([evidence_point_tuple(p) for p in points],
                                          CLUSTER_RADIUS)
                key = (qid, QUEST_POI_SYNTHETIC_ID, oi)
                if collapse and clusters:
                    cl = max(clusters, key=lambda c: (max(float(p[5]) for p in c), len(c)))
                    cmap = int(cl[0][0])
                    tasks[cmap].append(("clusters", key, cmap, [cl], None, False))
                    collapsed += 1
                    planned_keys += 1
                    planned_rows += 1
                    continue
                by_map = defaultdict(list)
                for cl in clusters:
                    by_map[int(cl[0][0])].append(cl)
                for map_id, cls in by_map.items():
                    tasks[map_id].append(("clusters", key, int(map_id), cls, None, False))
                    planned_keys += 1
                    planned_rows += len(cls)
                continue

            blobs = blobs_by_qoi[(qid, oi)]
            collapse = is_collapseable(meta, points)
            if not collapse and meta.get("type") == "npcgo" and int(meta.get("count") or 0) <= 1:
                # No static source, but it is a single NPC/GO objective; the
                # fallback path must still emit only one candidate overall.
                collapse = True
            if collapse:
                collapse_objectives.add((qid, oi))
            tuples = [evidence_point_tuple(p) for p in points]

            if collapse:
                clusters = cluster_points(tuples, CLUSTER_RADIUS)
                if clusters:
                    # Choose the best cluster and the blob it belongs to.
                    best_cl = None; best_score = None; best_blob = None
                    for pid, map_id, poly in blobs:
                        for cl in clusters:
                            if int(cl[0][0]) != int(map_id):
                                continue
                            sc = (max(float(p[5]) for p in cl), len(cl),
                                  -polygon_distance(float(cl[0][1]), float(cl[0][2]), poly))
                            if best_score is None or sc > best_score:
                                best_score = sc; best_cl = cl; best_blob = (pid, map_id, poly)
                    if best_cl is None:
                        # Cross-map single target: attach to the nearest blob.
                        cl = max(clusters, key=lambda c: (max(float(p[5]) for p in c), len(c)))
                        pid, map_id, poly = blobs[0]
                        best_cl = cl; best_blob = (pid, map_id, poly)
                    pid, map_id, poly = best_blob
                    cmap = int(best_cl[0][0])
                    tasks[cmap].append(("clusters", (qid, pid, oi), cmap, [best_cl],
                                        poly if cmap == int(map_id) else None,
                                        cmap == int(map_id)))
                    collapsed += 1
                    planned_keys += 1
                    planned_rows += 1
                continue

            # Non-collapseable objective: use evidence inside/near each blob
            # first. Only when a blob has no inside evidence do we fall back to
            # (a) high-tier stale/source evidence or (b) navmesh/POI sampling.
            assigned, unassigned = assign_points_to_blobs(points, blobs)
            any_assigned = any(assigned.values())
            if not any_assigned and unassigned:
                high = [p for p in unassigned if p.tier >= SYNTHETIC_LOW_TIER]
                if high:
                    for p in high:
                        best = min(blobs, key=lambda b: (
                            0 if int(b[1]) == int(p.map_id) else 1,
                            polygon_distance(float(p.x), float(p.y), b[2])))
                        assigned[best[0]].append(p)
                else:
                    unassigned = []

            for pid, map_id, poly in blobs:
                pts_for_blob = assigned.get(pid, [])
                if not pts_for_blob:
                    if poly:
                        tasks[int(map_id)].append(("fallback", (qid, pid, oi),
                                                   int(map_id), poly))
                        planned_keys += 1; planned_rows += 1; fallback_tasks += 1
                    continue
                clusters = cluster_points([evidence_point_tuple(p) for p in pts_for_blob],
                                          CLUSTER_RADIUS)
                by_map = defaultdict(list)
                for cl in clusters:
                    by_map[int(cl[0][0])].append(cl)
                for cmap, cls in by_map.items():
                    tasks[cmap].append(("clusters", (qid, pid, oi), cmap, cls,
                                        poly if cmap == int(map_id) else None,
                                        cmap == int(map_id)))
                    planned_keys += 1
                    planned_rows += len(cls)

    log("planned keys", planned_keys, "rough rows", planned_rows,
        "fallback tasks", fallback_tasks, "collapsed", collapsed,
        "single-objective objectives", len(collapse_objectives),
        "synthetic no-source skipped", skip_no_source,
        "map tasks", {m: len(v) for m, v in sorted(tasks.items())})
    synth_slots = sum(1 for v in tasks.values() for t in v
                      if t[0] == "clusters" and t[1][1] == QUEST_POI_SYNTHETIC_ID)
    log("synthetic task groups", synth_slots)
    if args.plan_only:
        return

    # Execute in parallel map-chunk tasks.
    rows_out = []
    rejects_out = []
    if args.native_dir:
        client = NativeGeometryClient(args.native_dir)
        log("native geometry worker dir", args.native_dir)
        for map_id, map_tasks in sorted(tasks.items()):
            if args.resume:
                loaded = _load_checkpoint(outdir, map_id)
                if loaded is not None:
                    rows_out.extend(loaded[0]); rejects_out.extend(loaded[1])
                    log(f"map {map_id} resumed from checkpoint "
                        f"({len(loaded[0])} rows, {len(loaded[1])} rejects)")
                    continue
            seg_start, rej_start = len(rows_out), len(rejects_out)
            rows, rej = _native_process_map(map_id, map_tasks, client, log)
            rows_out.extend(rows); rejects_out.extend(rej)
            _write_checkpoint(outdir, map_id, rows_out[seg_start:], rejects_out[rej_start:])
    elif args.workers <= 1:
        for map_id, map_tasks in sorted(tasks.items()):
            if args.resume:
                loaded = _load_checkpoint(outdir, map_id)
                if loaded is not None:
                    rows_out.extend(loaded[0]); rejects_out.extend(loaded[1])
                    log(f"map {map_id} resumed from checkpoint "
                        f"({len(loaded[0])} rows, {len(loaded[1])} rejects)")
                    continue
            seg_start, rej_start = len(rows_out), len(rejects_out)
            for i in range(0, len(map_tasks), 16):
                for t in map_tasks[i:i + 16]:
                    rows, rej = _process_task(t)
                    rows_out.extend(rows); rejects_out.extend(rej)
            _write_checkpoint(outdir, map_id, rows_out[seg_start:], rejects_out[rej_start:])
    else:
        # Build chunks of tasks per map (limit pickle size) and run one pool per
        # map: closing the pool releases the map's NavMesh/VMAP caches before
        # the next map loads, keeping the full bake memory-bounded. Sort tasks
        # by navmesh tile (256 yd) so consecutive jobs touch nearby tiles and
        # the capped tile cache stays hot.
        def task_tile(task):
            try:
                if task[0] == "clusters":
                    first = task[3][0][0]
                    return (int(first[1] // 256), int(first[2] // 256))
                if task[0] == "fallback" and task[3]:
                    return (int(task[3][0][0] // 256), int(task[3][0][1] // 256))
            except Exception:
                pass
            return (0, 0)

        jobs_by_map = {}
        for map_id, map_tasks in sorted(tasks.items()):
            map_tasks = sorted(map_tasks, key=task_tile)
            chunk = 12 if len(map_tasks) > 40 else max(1, len(map_tasks))
            jobs_by_map[map_id] = [map_tasks[i:i + chunk]
                                   for i in range(0, len(map_tasks), chunk)]
        ctx = mp.get_context("fork")
        done = 0
        total_jobs = sum(len(v) for v in jobs_by_map.values())
        for map_id, jobs in jobs_by_map.items():
            if args.resume:
                loaded = _load_checkpoint(outdir, map_id)
                if loaded is not None:
                    rows_out.extend(loaded[0]); rejects_out.extend(loaded[1])
                    done += len(jobs)
                    log(f"map {map_id} resumed from checkpoint "
                        f"({len(loaded[0])} rows, {len(loaded[1])} rejects)")
                    continue
            map_start = time.time()
            seg_start, rej_start = len(rows_out), len(rejects_out)
            workers = max(1, min(args.workers, len(jobs)))
            with ctx.Pool(workers) as pool:
                for rows, rej in pool.imap_unordered(_process_job, jobs):
                    rows_out.extend(rows); rejects_out.extend(rej)
                    done += 1
                    if done % 25 == 0 or done == total_jobs:
                        log(f"jobs {done}/{total_jobs} (map {map_id}); "
                            f"rows {len(rows_out)} rejects {len(rejects_out)}")
            _write_checkpoint(outdir, map_id, rows_out[seg_start:], rejects_out[rej_start:])
            log(f"map {map_id} done: jobs {len(jobs)} "
                f"rows {len(rows_out) - seg_start} "
                f"in {time.time() - map_start:.0f}s")

    log("processing done; rows", len(rows_out), "rejects", len(rejects_out))

    # Single-actual-objective guard: collapseable objectives get one candidate
    # across all their POI blobs (fallback blobs included).
    if collapse_objectives and rows_out:
        best_by_obj = {}
        for r in rows_out:
            qid, _pid, oi = r["key"]
            if (qid, oi) not in collapse_objectives:
                continue
            sc = (-r["confidence"], -r["support"], -r["tier"], r["dist"],
                  -r["headroom"], r["map_id"], r["x"], r["y"], r["z"])
            prev = best_by_obj.get((qid, oi))
            if prev is None or sc < prev[0]:
                best_by_obj[(qid, oi)] = (sc, r)
        rows_out = [r for r in rows_out
                    if (r["key"][0], r["key"][2]) not in collapse_objectives
                    or best_by_obj.get((r["key"][0], r["key"][2]), (None, None))[1] is r]

    # Rank rows per key using score ordering. Worker rows have no rank yet.
    def rank_key(r):
        return (-r["confidence"], -r["support"], -r["tier"], r["dist"],
                -r["headroom"], r["map_id"], r["x"], r["y"], r["z"])
    by_key = defaultdict(list)
    for r in rows_out:
        by_key[r["key"]].append(r)
    final_rows = []
    for key, rs in by_key.items():
        rs.sort(key=rank_key)
        for rank, r in enumerate(rs, start=1):
            rr = dict(r)
            rr["rank"] = rank
            final_rows.append(rr)
    # Deterministic order for SQL/report.
    final_rows.sort(key=lambda r: (r["key"][0], r["key"][1], r["key"][2], r["rank"]))

    # Output reports.
    with open(outdir / "quest_poi_z_report.csv", "w", newline="") as f:  # NOSONAR
        w = csv.writer(f)
        w.writerow(["QuestId", "PoiIdx", "ObjectiveIndex", "MapId", "X", "Y", "Z",
                    "Rank", "Confidence", "Support", "Tier", "Evidence"])
        for r in final_rows:
            w.writerow([r["key"][0], r["key"][1], r["key"][2], r["map_id"],
                        round(r["x"], 2), round(r["y"], 2), round(r["z"], 2),
                        r["rank"], r["confidence"], r["support"], r["tier"], r["evidence"]])
    with open(outdir / "rejected_clusters.csv", "w", newline="") as f:  # NOSONAR
        w = csv.writer(f)
        w.writerow(["QuestId", "PoiIdx", "ObjectiveIndex", "MapId", "Reason"])
        for (key, map_id, err) in rejects_out:
            w.writerow([key[0], key[1], key[2], map_id, err])

    sql_path = outdir / "playerbots_quest_poi_z.sql"  # NOSONAR
    sql_path.write_text(_build_sql(final_rows))  # NOSONAR
    sql_bytes = sql_path.read_bytes()

    summary = {
        "quests": len(quest_ids), "keys": len(by_key), "rows": len(final_rows),
        "synthetic_rows": sum(1 for r in final_rows if r["key"][1] == QUEST_POI_SYNTHETIC_ID),
        "rejected_clusters": len(rejects_out),
        "fallback_tasks": fallback_tasks, "collapsed_single_targets": collapsed,
        "maps": dict(sorted({m: sum(1 for r in final_rows if r["map_id"] == m)
                             for m in {r["map_id"] for r in final_rows}}.items())),
        "multi_support_rows": sum(1 for r in final_rows if r["support"] > 1),
    }
    (outdir / "summary.json").write_text(json.dumps(summary, indent=1) + "\n")  # NOSONAR

    pairs = {(r["key"][0], r["key"][1]) for r in final_rows}
    manifest = {
        "generated_by": "apps/quest_poi_z_baker/quest_poi_z_baker.py",
        "generated_at_utc": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "script_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        "bundle_sha256": _bundle_hash(),
        "sql_sha256": hashlib.sha256(sql_bytes).hexdigest(),
        "world_database": args.db_name or DEFAULTS["database"],
        "playerbots_database": args.playerbots_db_name or DEFAULTS["playerbots_database"],
        "mmaps_path": str(data_paths()["mmaps"]),
        "rows": len(final_rows),
        "quests": len({r["key"][0] for r in final_rows}),
        "quest_poi_keys": len(by_key),
        "quest_poi_pairs": len(pairs),
        "synthetic_rows": summary["synthetic_rows"],
        "trigger_rows": sum(1 for r in final_rows if "trigger" in r["evidence"]),
        "rejected_clusters": len(rejects_out),
        "fallback_tasks": fallback_tasks,
        "collapsed_single_targets": collapsed,
    }
    (outdir / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")  # NOSONAR
    log("summary", summary)


def _trim_worker_caches():
    """Bound per-worker Python caches on long bakes (VMAP/NavMesh data stays)."""
    for ctx in _CTX_CACHE.values():
        if len(ctx.valid_cache) > 50000:
            ctx.valid_cache.clear()
        for name in ("snap", "fallback_snap", "reach"):
            cache = ctx.reach_cache.get(name)
            if cache is not None and len(cache) > 50000:
                cache.clear()
        search = ctx.search
        for name in ("_floor_cache", "_ground_cache", "_probe_cache",
                     "_swim_probe_cache", "_height_cache", "_segment_cache"):
            cache = getattr(search, name, None)
            if isinstance(cache, dict) and len(cache) > 50000:
                cache.clear()


def _process_job(job_tasks):
    rows = []
    rejects = []
    for t in job_tasks:
        r, j = _process_task(t)
        rows.extend(r); rejects.extend(j)
    _trim_worker_caches()
    return rows, rejects


if __name__ == "__main__":
    main()
