"""Volumetric 3D A* for air (free flight) and swim paths.

Offline counterpart of the C++ Nav3DManager air search in mod-playerbots
(``feat/nav3d-tiles``): a 26-way grid A* over a bounding box, every node
and edge validated against the map collision mesh through ``MapResolver``
(VMAP-aware floor, ADT liquid). Constants mirror the C++ search:
cell 0.5-4.0 yd, final floor clearance 0.5 yd, navigability margin 0.25 yd.

Air: a cell is navigable when it is at least ``clearance`` above the
floor below it. Swim: a cell is navigable when it is inside liquid
(IN_WATER / UNDER_WATER), at most ``surface_slack`` above the liquid
level, and at least ``clearance`` above the floor.

A straight segment is always tried first, so easy flights/swims cost one
sampled validation pass and no search. Long paths are shortcut greedily
afterwards. This module is deliberately dependency-free apart from the
resolver duck type (``get_height`` / ``get_liquid_data``), so unit tests
can drive it with a synthetic heightfield.
"""

from __future__ import annotations

import heapq
import math
from dataclasses import dataclass, field
from typing import Callable, List, Optional, Tuple

from terrain.nav3d_occupancy import OccupancySet

Point = Tuple[float, float, float]

VMAP_INVALID_HEIGHT_VALUE = -200000.0
DEFAULT_COLLISION_HEIGHT = 2.03128

# LiquidData status bits (GridTerrainData.h), as in map_resolver.py.
LIQUID_MAP_IN_WATER = 0x04
LIQUID_MAP_UNDER_WATER = 0x08
LIQUID_SWIMMING = LIQUID_MAP_IN_WATER | LIQUID_MAP_UNDER_WATER


@dataclass
class Nav3DResult:
    ok: bool = False
    points: List[Point] = field(default_factory=list)
    expanded: int = 0
    distance: float = 0.0
    cell_size: float = 0.0
    direct: bool = False
    error: str = ""


def _dist(a: Point, b: Point) -> float:
    return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2)


class Nav3DSearch:
    """Grid A* over (x, y, z) for one medium, bound to one MapResolver."""

    def __init__(self, resolver, cell_size: float = 2.0, clearance: float = 0.5,
                 margin: float = 0.25, max_expansions: int = 200_000,
                 cruise: float = 40.0, surface_slack: float = 0.5, weight: float = 2.0,
                 wall_clearance: float = 1.0, ceiling_clearance: float = 2.5,
                 on_progress=None, tiles_dir=None):
        # 4.0 is the C++ kMaxCellSize; up to 8.0 is allowed here for coarse
        # scouting of multi-thousand-yard routes in pure Python.
        if not 0.5 <= cell_size <= 8.0:
            raise ValueError("cell_size must be in [0.5, 8.0]")
        self.resolver = resolver
        self.cell = float(cell_size)
        self.clearance = float(clearance)
        self.margin = float(margin)
        self.max_expansions = int(max_expansions)
        self.cruise = float(cruise)
        self.surface_slack = float(surface_slack)
        # Weighted A* (C++ tile search uses 2.0): far fewer expansions on
        # open routes at the cost of a slightly longer path.
        self.weight = float(weight)
        # Optional live-visualisation hook: called with (new_visited_world_points,
        # current_world_point_or_None, expanded) as the search progresses.
        self.on_progress = on_progress
        # Horizontal body clearance (yd) for wall probes; 0.6 is the
        # largest playable collision radius, 1.0 rejects narrow slots.
        self.wall_clearance = float(wall_clearance)
        self._floor_cache: dict = {}
        self._ground_cache: dict = {}
        self._probe_cache: dict = {}
        self._swim_probe_cache: dict = {}
        self._height_cache: dict = {}
        self._segment_cache: dict = {}
        self._ignore_m2 = False
        # Prebaked exact-validity occupancy tiles (see nav3d_occupancy.py).
        # Pass tiles_dir="" to disable, or a directory to override the default.
        self._tiles_dir = tiles_dir
        self._occupancy: dict = {}
        # Lattice phase for the search grid; must stay on the occupancy
        # tile lattice (multiples of the tile cell size). The (2, 2, 4)
        # phase keeps the validated Uldis route on the clear side of its
        # tunnel corner instead of grazing the wall clearance margin.
        self._grid_offset = (2.0, 2.0, 4.0)
        # XY detour padding around the endpoints' bounding box; grows on
        # retry when an obstacle spans the narrow straight corridor.
        self._pad = 0.0

    def _height(self, x: float, y: float, z: float, search: float = 400.0) -> float:
        key = (round(x * 2) / 2, round(y * 2) / 2, round(z * 2) / 2, search)
        if key not in self._height_cache:
            try:
                self._height_cache[key] = self.resolver.get_height(x, y, z, True, search)
            except Exception:
                self._height_cache[key] = VMAP_INVALID_HEIGHT_VALUE
        return self._height_cache[key]

    # -- terrain queries (cached) -------------------------------------------------

    def floor_z(self, x: float, y: float, z: float) -> float:
        # Deep search: a cruise-altitude node can be hundreds of yards above
        # the floor below it; a 50yd window would reject every canyon crossing.
        # 0.5yd cache keys: heights change slowly, and segment samples
        # otherwise each miss the cache and re-query the VMAP tree.
        key = (round(x * 2) / 2, round(y * 2) / 2, round(z * 2) / 2)
        if key not in self._floor_cache:
            try:
                self._floor_cache[key] = self._height(x, y, z, 400.0)
            except Exception:
                self._floor_cache[key] = VMAP_INVALID_HEIGHT_VALUE
        return self._floor_cache[key]

    def ground_z(self, x: float, y: float) -> float:
        """Raw terrain/floor height at (x, y), independent of any node z."""
        # 0.5yd keys: ground height changes slowly, and segment samples
        # otherwise each miss the cache and re-query the VMAP tree.
        key = (round(x * 2) / 2, round(y * 2) / 2)
        if key not in self._ground_cache:
            try:
                self._ground_cache[key] = self.resolver.get_height(x, y, 2000.0, True, 4000.0)
            except Exception:
                self._ground_cache[key] = VMAP_INVALID_HEIGHT_VALUE
        return self._ground_cache[key]

    def _lift_air(self, p: Point) -> Point:
        # Floor BELOW the given z (get_floor_height semantics), not the
        # highest obstruction: an endpoint inside a WMO cave must stay in
        # the cave, not be lifted out through the roof.
        try:
            floor = self._height(p[0], p[1], p[2] + DEFAULT_COLLISION_HEIGHT, 50.0)
        except Exception:
            return p
        if floor > VMAP_INVALID_HEIGHT_VALUE / 2 and p[2] < floor + self.clearance + 1.0:
            return (p[0], p[1], floor + self.clearance + 1.0)
        return p

    def _sink_swim(self, p: Point) -> Optional[Point]:
        liq = self.liquid(p[0], p[1], p[2])
        if liq is not None and (liq.status & LIQUID_SWIMMING):
            # Endpoint picked on the floor: lift to the same minimum
            # clearance the search enforces, staying under the surface.
            floor = self.floor_z(p[0], p[1], p[2])
            if floor > VMAP_INVALID_HEIGHT_VALUE / 2 and p[2] - floor < self.margin:
                z = min(floor + self.margin + 0.5, liq.level - 0.1)
                if z > p[2]:
                    return (p[0], p[1], z)
            return p
        # Endpoint picked on the surface / shore: drop just under the level.
        for probe_z in (p[2] - 1.0, p[2] - 3.0, p[2] - 6.0):
            liq = self.liquid(p[0], p[1], probe_z)
            if liq is not None and liq.level > VMAP_INVALID_HEIGHT_VALUE / 2:
                floor = self.floor_z(p[0], p[1], min(probe_z, liq.level - 1.0))
                z = min(probe_z, liq.level - 1.0)
                if floor > VMAP_INVALID_HEIGHT_VALUE / 2 and z - floor < self.margin:
                    z = min(floor + self.margin + 0.5, liq.level - 0.1)
                return (p[0], p[1], z)
        return None

    def liquid(self, x: float, y: float, z: float):
        try:
            return self.resolver.get_liquid_data(x, y, z, DEFAULT_COLLISION_HEIGHT)
        except Exception:
            return None

    # -- validity -----------------------------------------------------------------

    def _occupancy_for(self, medium: str) -> Optional[OccupancySet]:
        if self._tiles_dir == "":
            return None
        if medium not in self._occupancy:
            map_id = getattr(self.resolver, "map_id", None)
            if map_id is None:
                self._occupancy[medium] = None
            else:
                self._occupancy[medium] = OccupancySet(
                    int(map_id), medium, self.cell, self.clearance, self.margin,
                    self.surface_slack, self.wall_clearance, self._tiles_dir)
        return self._occupancy[medium]

    def _ceiling_z(self, x: float, y: float, z: float) -> float:
        """Lowest surface above z (by doubling probes), or +inf if none
        within 300yd. get_height(Z) returns the highest surface below Z,
        so the first probe offset whose result exceeds z+margin brackets
        the lowest surface above z."""
        off = 2.0
        while off <= 300.0:
            try:
                hit = self._height(x, y, z + off, 400.0)
            except Exception:
                return math.inf
            if hit > z + self.margin:
                return hit
            off *= 2.0
        return math.inf

    def _ceiling_z_exact(self, x: float, y: float, z: float) -> float:
        off = 2.0
        while off <= 300.0:
            try:
                hit = self.resolver.get_height(x, y, z + off, True, 400.0)
            except Exception:
                return math.inf
            if hit > z + self.margin:
                return hit
            off *= 2.0
        return math.inf

    def _air_valid_exact(self, p: Point) -> bool:
        """Same test as _air_valid, bypassing the rounded probe cache."""
        x, y, z = p
        try:
            floor = self.resolver.get_height(x, y, z, True, 400.0)
            ceiling = self._ceiling_z_exact(x, y, z)
        except Exception:
            return False
        if floor <= VMAP_INVALID_HEIGHT_VALUE / 2:
            return False
        if z - floor < self.margin or ceiling - z < 2.5:
            return False
        hit_fn = getattr(self.resolver, "get_object_hit_pos", None)
        if hit_fn is not None:
            wc = self.wall_clearance
            for dx, dy in ((1.0, 0.0), (-1.0, 0.0), (0.0, 1.0), (0.0, -1.0)):
                try:
                    if hit_fn(x, y, z, x + dx * wc, y + dy * wc, z)[0]:
                        return False
                except Exception:
                    pass
        try:
            gh = self.resolver.get_grid_height(x, y)
        except Exception:
            gh = VMAP_INVALID_HEIGHT_VALUE
        if gh > VMAP_INVALID_HEIGHT_VALUE / 2 and z < gh - 2.5:
            return ceiling <= z + 300.0
        return True

    def _air_valid(self, p: Point) -> bool:
        # Air volume between solid spans: floor below z and ceiling above
        # z, both with body clearance. This is the only test that rejects
        # points inside a cliff face or rock mass (floor far below, but
        # solid above within body height) while accepting open cave air
        # (floor and ceiling both real, clearance on both sides).
        key = (round(p[0] * 2) / 2, round(p[1] * 2) / 2, round(p[2] * 2) / 2)
        probe = self._probe_cache.get(key)
        if probe is None:
            occ = self._occupancy_for("air")
            if occ is not None:
                baked = occ.lookup(p[0], p[1], p[2])
                if baked is not None:
                    return baked
            try:
                floor = self._height(p[0], p[1], p[2], 400.0)
                ceiling = self._ceiling_z(p[0], p[1], p[2])
            except Exception:
                probe = (VMAP_INVALID_HEIGHT_VALUE, math.inf, True, True)
            else:
                # Horizontal body clearance, cached with the probes: no
                # VMAP surface within wall_clearance in the four cardinal
                # directions. Without this, paths hug tunnel walls and
                # clip on any protrusion the floor/ceiling probes cannot see.
                wall_ok = True
                hit_fn = getattr(self.resolver, "get_object_hit_pos", None)
                if hit_fn is not None:
                    wc = self.wall_clearance
                    for dx, dy in ((1.0, 0.0), (-1.0, 0.0), (0.0, 1.0), (0.0, -1.0)):
                        try:
                            if hit_fn(p[0], p[1], p[2], p[0] + dx * wc, p[1] + dy * wc, p[2])[0]:
                                wall_ok = False
                                break
                        except Exception:
                            pass
                # Below the ADT terrain surface, open air must be
                # enclosed by a surface within 300yd above (a cave roof
                # or a cliff). Without one, the point is inside solid
                # rock mass above a lower chamber's floor, however clear
                # it is of that floor. Above the terrain surface, open
                # sky is fine.
                enclosed = True
                try:
                    gh = self.resolver.get_grid_height(p[0], p[1])
                except Exception:
                    gh = VMAP_INVALID_HEIGHT_VALUE
                if gh > VMAP_INVALID_HEIGHT_VALUE / 2 and p[2] < gh - 2.5:
                    enclosed = ceiling <= p[2] + 300.0
                probe = (floor, ceiling, wall_ok, enclosed)
            self._probe_cache[key] = probe
        floor, ceiling, wall_ok, enclosed = probe
        if floor <= VMAP_INVALID_HEIGHT_VALUE / 2:
            return False
        if p[2] - floor < self.margin or ceiling - p[2] < 2.5:
            return False
        return wall_ok and enclosed

    def _swim_valid(self, p: Point) -> bool:
        key = (round(p[0] * 2) / 2, round(p[1] * 2) / 2, round(p[2] * 2) / 2)
        probe = self._swim_probe_cache.get(key)
        if probe is None:
            occ = self._occupancy_for("swim")
            if occ is not None:
                baked = occ.lookup(p[0], p[1], p[2])
                if baked is not None:
                    return baked
            liq = self.liquid(p[0], p[1], p[2])
            if liq is None or not (liq.status & LIQUID_SWIMMING) \
                    or liq.level <= VMAP_INVALID_HEIGHT_VALUE / 2:
                probe = (False, 0.0, VMAP_INVALID_HEIGHT_VALUE, True, True)
            else:
                floor = self.floor_z(p[0], p[1], p[2])
                # Same horizontal body clearance as air: underwater tunnel
                # walls are invisible to the liquid/floor probes.
                wall_ok = True
                hit_fn = getattr(self.resolver, "get_object_hit_pos", None)
                if hit_fn is not None:
                    wc = min(self.wall_clearance, 0.5)
                    for dx, dy in ((1.0, 0.0), (-1.0, 0.0), (0.0, 1.0), (0.0, -1.0)):
                        try:
                            if hit_fn(p[0], p[1], p[2], p[0] + dx * wc, p[1] + dy * wc, p[2],
                                      ignore_m2=True)[0]:
                                wall_ok = False
                                break
                        except Exception:
                            pass
                # Enclosure: a submerged point below the terrain surface
                # must be under a roof within 300yd (a flooded cave), or it
                # is inside solid rock above a lower pocket of water.
                enclosed = True
                try:
                    gh = self.resolver.get_grid_height(p[0], p[1])
                except Exception:
                    gh = VMAP_INVALID_HEIGHT_VALUE
                if gh > VMAP_INVALID_HEIGHT_VALUE / 2 and p[2] < gh - 2.5:
                    ceiling = self._ceiling_z(p[0], p[1], p[2])
                    enclosed = ceiling <= p[2] + 300.0
                probe = (True, liq.level, floor, wall_ok, enclosed)
            self._swim_probe_cache[key] = probe
        in_water, level, floor, wall_ok, enclosed = probe
        if not in_water or not wall_ok or not enclosed:
            return False
        if floor <= VMAP_INVALID_HEIGHT_VALUE / 2:
            return False
        if p[2] > level + self.surface_slack:
            return False
        return p[2] - floor >= self.margin

    def _segment_valid(self, a: Point, b: Point, valid: Callable[[Point], bool],
                       dense: bool = False) -> bool:
        # Every A* edge is queried from both endpoints (and often from several
        # parents), and the midpoint/wall probes are the expensive part of the
        # search. Memoise per unordered endpoint pair, medium and sampling.
        key = (a, b) if a <= b else (b, a)
        cache_key = (self._ignore_m2, dense, key)
        cached = self._segment_cache.get(cache_key)
        if cached is not None:
            return cached
        ok = self._segment_valid_uncached(a, b, valid, dense)
        self._segment_cache[cache_key] = ok
        return ok

    def _segment_valid_uncached(self, a: Point, b: Point, valid: Callable[[Point], bool],
                                dense: bool = False) -> bool:
        length = _dist(a, b)
        # Long legs sample every 2yd (a cliff face thinner than the cell
        # size can sit between cell-spaced samples). Short grid steps
        # sample the midpoint too: endpoints alone let a step cut a
        # wall corner between two valid cells. Emitted paths use 1yd
        # sampling so the final route passes the strict clearance audit.
        if dense:
            steps = max(1, int(math.ceil(length)))
        else:
            steps = max(1, int(math.ceil(length / 2.0))) if length > 8.0 else 2
        for i in range(1, steps + 1):
            t = i / steps
            if not valid((a[0] + (b[0] - a[0]) * t,
                          a[1] + (b[1] - a[1]) * t,
                          a[2] + (b[2] - a[2]) * t)):
                return False
        # Floor+ceiling probes cannot see a horizontal wall beside the
        # segment. A VMAP raycast (the server's own collision) catches
        # those on every leg, including short grid steps: the midpoint
        # vertical probe alone let 4yd steps slip through the pocket wall.
        hit_fn = getattr(self.resolver, "get_object_hit_pos", None)
        if hit_fn is not None:
            try:
                # Swim ignores M2 doodads (reeds, lily pads) that sit in
                # open water and would block every surface cell.
                if self._ignore_m2:
                    if hit_fn(a[0], a[1], a[2], b[0], b[1], b[2], ignore_m2=True)[0]:
                        return False
                elif hit_fn(a[0], a[1], a[2], b[0], b[1], b[2])[0]:
                    return False
            except Exception:
                pass
        return True

    def _final_valid(self, p: Point, medium: str, exact: bool = False) -> bool:
        """Strict clearance used for the emitted path (C++ PathFloorSafe)."""
        if medium == "air":
            # Strict clearance against the floor, roof probe unchanged.
            if exact:
                try:
                    floor = self.resolver.get_height(p[0], p[1], p[2], True, 400.0)
                except Exception:
                    return False
                return floor > VMAP_INVALID_HEIGHT_VALUE / 2 \
                    and p[2] - floor >= self.clearance and self._air_valid_exact(p)
            floor = self.floor_z(p[0], p[1], p[2])
            return floor > VMAP_INVALID_HEIGHT_VALUE / 2 and p[2] - floor >= self.clearance and self._air_valid(p)
        return self._swim_valid(p)

    # -- public entry points -------------------------------------------------------

    def find_path(self, start: Point, goal: Point, medium: str = "air") -> Nav3DResult:
        if medium not in ("air", "swim"):
            return Nav3DResult(error=f"unknown medium {medium!r}")
        valid = self._air_valid if medium == "air" else self._swim_valid
        self._ignore_m2 = (medium == "swim")
        result = Nav3DResult(cell_size=self.cell)
        start = tuple(float(v) for v in start)
        goal = tuple(float(v) for v in goal)
        if medium == "air":
            start, goal = self._lift_air(start), self._lift_air(goal)
        else:
            sunk_start, sunk_goal = self._sink_swim(start), self._sink_swim(goal)
            if sunk_start is None or sunk_goal is None:
                result.error = "swim endpoint is not in liquid"
                return result
            start, goal = sunk_start, sunk_goal
        if _dist(start, goal) < 1e-6:
            result.ok, result.points = True, [start]
            return result
        strict_valid = (lambda p: self._final_valid(p, medium)) if medium == "air" else valid
        # Straight line first: most open-air and open-water pairs take it.
        if strict_valid(start) and strict_valid(goal) \
                and self._segment_valid(start, goal, strict_valid, dense=True):
            result.ok, result.points, result.direct = True, [start, goal], True
            result.distance = _dist(start, goal)
            return result
        for pad in (0.0, 15.0, 40.0):
            self._pad = pad
            if pad > 0.0:
                # Skip a retry whose padded grid would be huge (a barrier
                # spanning the map is not going to be detoured at 40yd).
                origin, corner = self._grid_origin(start, goal, medium)
                dims = [math.ceil((corner[i] - origin[i]) / self.cell) + 1 for i in range(3)]
                if dims[0] * dims[1] * dims[2] > 150_000:
                    continue
            result = Nav3DResult(cell_size=self.cell)
            self._search(start, goal, medium, valid, result)
            if result.ok:
                return result
        return result

    # -- grid search ---------------------------------------------------------------

    def _grid_origin(self, start: Point, goal: Point, medium: str):
        pad = max(self.cell, self._pad)
        lo_x = min(start[0], goal[0]) - pad
        hi_x = max(start[0], goal[0]) + pad
        lo_y = min(start[1], goal[1]) - pad
        hi_y = max(start[1], goal[1]) + pad
        if medium == "air":
            lo_z = min(start[2], goal[2]) - self.cell
            # If both endpoints are below the terrain surface (in a cave),
            # the route stays underground: cap the ceiling just above the
            # endpoints. Sampling mountain tops along the line would size
            # the grid over the whole sky volume and the search would
            # explore it instead of the shaft.
            def _below_terrain(p):
                try:
                    return self.resolver.get_grid_height(p[0], p[1]) > p[2] + 2.5
                except Exception:
                    return False
            if _below_terrain(start) and _below_terrain(goal):
                hi_z = max(start[2], goal[2]) + self.cruise
            else:
                # Terrain-aware cruise ceiling (C++ equivalent): high
                # enough to clear the tallest floor sampled along the
                # direct line, so a 369yd peak is not searched for with
                # a 40yd ceiling.
                top = max(start[2], goal[2])
                steps = max(1, int(math.ceil(_dist(start, goal) / 10.0)))
                for i in range(steps + 1):
                    t = i / steps
                    g = self.ground_z(start[0] + (goal[0] - start[0]) * t,
                                      start[1] + (goal[1] - start[1]) * t)
                    if g > VMAP_INVALID_HEIGHT_VALUE / 2:
                        top = max(top, g + self.clearance + 2.0)
                hi_z = min(top + self.cruise, max(top, start[2], goal[2]) + self.cruise * 4)
        else:
            # Swim between surface points: search down to the deeper endpoint
            # minus a few cells; liquid validity rejects everything else.
            lo_z = min(start[2], goal[2]) - max(10.0, self.cruise * 0.25)
            hi_z = max(start[2], goal[2]) + self.cell
        # Align the origin to a world-wide lattice (multiples of the cell
        # size plus an optional fixed offset) so prebaked occupancy tiles
        # address the same points across searches, like the C++ .n3t grid.
        ox, oy, oz = self._grid_offset
        lo_x = math.floor((lo_x - ox) / self.cell) * self.cell + ox
        lo_y = math.floor((lo_y - oy) / self.cell) * self.cell + oy
        lo_z = math.floor((lo_z - oz) / self.cell) * self.cell + oz
        return (lo_x, lo_y, lo_z), (hi_x, hi_y, hi_z)

    def _snap(self, p: Point, origin: Tuple[float, float, float],
              valid: Callable[[Point], bool]) -> Optional[Tuple[int, int, int]]:
        """Nearest valid grid cell to p, scanning outward up to 3 cells.

        Prefers a cell whose segment from p is clear (valid + raycast):
        on a WMO deck the nearest valid cell can be inside the structure
        below the deck, trapping the search where it cannot escape.
        """
        base = tuple(int(round((p[i] - origin[i]) / self.cell)) for i in range(3))
        candidates = []
        for radius in range(4):
            for dx in range(-radius, radius + 1):
                for dy in range(-radius, radius + 1):
                    for dz in range(-radius, radius + 1):
                        if max(abs(dx), abs(dy), abs(dz)) != radius:
                            continue
                        cell = (base[0] + dx, base[1] + dy, base[2] + dz)
                        world = (origin[0] + cell[0] * self.cell,
                                 origin[1] + cell[1] * self.cell,
                                 origin[2] + cell[2] * self.cell)
                        if valid(world):
                            candidates.append((_dist(p, world), cell, world))
        if not candidates:
            return None
        candidates.sort(key=lambda item: item[0])
        for _, cell, world in candidates:
            if self._segment_valid(p, world, valid):
                return cell
        return candidates[0][1]

    def _search(self, start: Point, goal: Point, medium: str,
                valid: Callable[[Point], bool], result: Nav3DResult) -> Nav3DResult:
        origin, corner = self._grid_origin(start, goal, medium)
        dims = tuple(max(1, int(math.ceil((corner[i] - origin[i]) / self.cell)) + 1)
                     for i in range(3))
        if max(dims) > 4096:
            result.error = f"grid too large: {dims}"
            return result
        start_cell = self._snap(start, origin, valid)
        goal_cell = self._snap(goal, origin, valid)
        if start_cell is None or goal_cell is None:
            result.error = "start or goal has no valid cell nearby"
            return result
        if start_cell == goal_cell:
            result.ok, result.points = True, [start, goal]
            result.distance = _dist(start, goal)
            return result

        def world_of(cell) -> Point:
            return (origin[0] + cell[0] * self.cell,
                    origin[1] + cell[1] * self.cell,
                    origin[2] + cell[2] * self.cell)

        def in_bounds(cell) -> bool:
            return 0 <= cell[0] < dims[0] and 0 <= cell[1] < dims[1] and 0 <= cell[2] < dims[2]

        g_score: dict = {start_cell: 0.0}
        came_from: dict = {}
        open_heap: List[Tuple[float, int, Tuple[int, int, int]]] = []
        counter = 0
        def _heuristic(a, b):
            # Must use the same vertical damping as the step cost, or the
            # heuristic overestimates and the search thrashes greedily.
            if medium == "air":
                return math.hypot(a[0] - b[0], a[1] - b[1]) + 0.25 * abs(a[2] - b[2])
            return _dist(a, b)
        heapq.heappush(open_heap, (self.weight * _heuristic(world_of(start_cell), goal), counter, start_cell))
        closed = set()
        while open_heap:
            _, _, current = heapq.heappop(open_heap)
            if current in closed:
                continue
            closed.add(current)
            result.expanded += 1
            if self.on_progress is not None:
                self.on_progress([world_of(current)], world_of(current), result.expanded)
            if result.expanded > self.max_expansions:
                result.error = f"expansion budget {self.max_expansions} exceeded"
                return result
            if current == goal_cell:
                cells = [current]
                while cells[-1] in came_from:
                    cells.append(came_from[cells[-1]])
                cells.reverse()
                raw = [world_of(c) for c in cells]
                raw[0], raw[-1] = start, goal
                strict_valid = (lambda p: self._final_valid(p, medium)) if medium == "air" else valid
                smoothed = self._shortcut(raw, strict_valid, dense=True)
                if medium == "air":
                    # Search uses the 0.25 margin for connectivity; lift any
                    # smoothed point below the strict 0.5 clearance. Lifting
                    # only ever increases clearance, so no re-validation needed.
                    smoothed = [smoothed[0]] + [
                        (p[0], p[1], max(p[2], self.floor_z(p[0], p[1], p[2]) + self.clearance + 0.1))
                        if self.floor_z(p[0], p[1], p[2]) > VMAP_INVALID_HEIGHT_VALUE / 2
                        else p
                        for p in smoothed[1:-1]] + [smoothed[-1]]
                # The start->first-cell and last-cell->goal hops were never
                # segment-validated during the search (the search starts at
                # the snapped cells). If any smoothed segment clips, fall
                # back to the raw grid path (every step was validated) with
                # cell endpoints instead of the exact start/goal.
                def _all_valid(pts):
                    return all(self._segment_valid(pts[i - 1], pts[i], strict_valid, dense=True)
                               for i in range(1, len(pts)))
                if not _all_valid(smoothed):
                    # First/last hops (exact start/goal -> first/last cell)
                    # are the usual culprits; retry with snapped cells.
                    alt = list(smoothed)
                    if len(alt) > 1:
                        alt[0], alt[-1] = world_of(start_cell), world_of(goal_cell)
                    if _all_valid(alt):
                        smoothed = alt
                    else:
                        smoothed = [world_of(c) for c in cells]
                # Final 1 yd audit. Raise/lift any air sample that only
                # misses the strict floor clearance; anything that still
                # clips a wall/ceiling rejects the route instead of
                # emitting a path that fails the regression audit.
                repaired, audit_ok = self._repair_final_path(smoothed, medium)
                if not audit_ok:
                    result.error = "final path failed strict clearance audit"
                    return result
                smoothed = repaired
                result.ok, result.points = True, smoothed
                result.distance = sum(_dist(smoothed[i - 1], smoothed[i])
                                      for i in range(1, len(smoothed)))
                return result
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    for dz in (-1, 0, 1):
                        if dx == dy == dz == 0:
                            continue
                        nxt = (current[0] + dx, current[1] + dy, current[2] + dz)
                        if not in_bounds(nxt) or nxt in closed:
                            continue
                        wp = world_of(nxt)
                        cur_wp = world_of(current)
                        step = _dist(cur_wp, wp)
                        if medium == "air":
                            # Cruise preference (C++ AIR-PLAN): damp vertical
                            # movement so the path holds altitude instead of
                            # following every terrain bump.
                            step = math.hypot(cur_wp[0] - wp[0],
                                              cur_wp[1] - wp[1]) \
                                + 0.25 * abs(cur_wp[2] - wp[2])
                        tentative = g_score[current] + step
                        # Check cost before any collision probes: a neighbor
                        # that cannot improve its g-score is skipped without
                        # touching VMAP (the C++ tile search does the same).
                        if tentative >= g_score.get(nxt, math.inf):
                            continue
                        if not valid(wp):
                            continue
                        if not self._segment_valid(cur_wp, wp, valid):
                            continue
                        g_score[nxt] = tentative
                        came_from[nxt] = current
                        counter += 1
                        heapq.heappush(open_heap, (tentative + self.weight * _heuristic(wp, goal), counter, nxt))
        result.error = "no path found"
        return result

    def _repair_final_path(self, path: List[Point], medium: str):
        """Audit emitted legs at 1 yd; lift air floor-clearance misses."""
        current = list(path)
        if not current or not self._final_valid(current[0], medium, exact=True):
            return path, False
        for _ in range(4):
            out: List[Point] = [current[0]]
            bad = False
            for a, b in zip(current, current[1:]):
                length = _dist(a, b)
                steps = max(1, int(math.ceil(length)))
                for i in range(1, steps + 1):
                    t = i / steps
                    p = (a[0] + (b[0] - a[0]) * t,
                         a[1] + (b[1] - a[1]) * t,
                         a[2] + (b[2] - a[2]) * t)
                    if self._final_valid(p, medium, exact=True):
                        if i == steps:
                            out.append(b)
                        continue
                    bad = True
                    if medium != "air" or not self._air_valid_exact(p):
                        return path, False
                    try:
                        floor = self.resolver.get_height(p[0], p[1], p[2], True, 400.0)
                    except Exception:
                        return path, False
                    if floor <= VMAP_INVALID_HEIGHT_VALUE / 2:
                        return path, False
                    lifted = (p[0], p[1], floor + self.clearance + 0.1)
                    if not self._final_valid(lifted, medium, exact=True):
                        return path, False
                    if _dist(out[-1], lifted) > 1e-6:
                        out.append(lifted)
                    if i == steps and _dist(out[-1], b) > 1e-6:
                        out.append(b)
            if not bad:
                return current, True
            current = out
        return path, False

    def _shortcut(self, path: List[Point],
                  valid: Callable[[Point], bool], dense: bool = False) -> List[Point]:
        """Greedy farthest-reachable shortcut over sampled segments."""
        if len(path) <= 2:
            return path
        out = [path[0]]
        i = 0
        while i < len(path) - 1:
            j = len(path) - 1
            while j > i + 1 and not self._segment_valid(path[i], path[j], valid, dense=dense):
                j -= 1
            out.append(path[j])
            i = j
        return out
