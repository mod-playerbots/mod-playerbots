"""Prebaked occupancy tiles for offline Nav3D searches.

The C++ side uses ``.n3t`` tiles to replace per-cell VMAP probes with array
lookups.  This is the Python equivalent: a small voxel grid of exact
``_air_valid`` / ``_swim_valid`` results on a fixed world lattice (multiples
of the search cell size), stored with a JSON header and zlib-compressed bits.

A tile only answers points that land exactly on its lattice.  Arbitrary
points (snap candidates, simulated segment samples, endpoints) return
``None`` and fall back to the full MapResolver validation, so results stay
identical to a live search.
"""

from __future__ import annotations

import json
import math
import os
import struct
import zlib
from pathlib import Path
from typing import Dict, List, Optional, Tuple

MAGIC = b"N3OCC1\x00\x00"
_HEADER_LEN = struct.Struct("<I")

DEFAULT_TILE_DIR = Path(os.environ.get(
    "NAV3D_TILE_PATH", str(Path.home() / "nas" / "nav3d_py")))


class OccupancyTile:
    def __init__(self, header: dict, bits: bytearray):
        self.header = header
        self.map_id = int(header["map_id"])
        self.medium = str(header["medium"])
        self.cell = float(header["cell"])
        self.clearance = float(header.get("clearance", 0.5))
        self.margin = float(header.get("margin", 0.25))
        self.surface_slack = float(header.get("surface_slack", 0.5))
        self.wall_clearance = float(header.get("wall_clearance", 1.0))
        self.origin = tuple(float(v) for v in header["origin"])
        self.size = tuple(int(v) for v in header["size"])
        self.bits = bits

    @classmethod
    def load(cls, path: Path) -> Optional["OccupancyTile"]:
        try:
            data = path.read_bytes()
        except OSError:
            return None
        if len(data) < len(MAGIC) + 4 or data[:len(MAGIC)] != MAGIC:
            return None
        pos = len(MAGIC)
        (header_len,) = _HEADER_LEN.unpack_from(data, pos)
        pos += 4
        try:
            header = json.loads(data[pos:pos + header_len].decode("utf-8"))
            bits = bytearray(zlib.decompress(data[pos + header_len:]))
        except (ValueError, zlib.error, UnicodeDecodeError):
            return None
        nx, ny, nz = (int(v) for v in header["size"])
        if len(bits) != nx * ny * nz:
            return None
        return cls(header, bits)

    def matches(self, map_id: int, medium: str, cell: float, clearance: float,
                margin: float, surface_slack: float, wall_clearance: float) -> bool:
        def close(a: float, b: float) -> bool:
            return abs(a - b) <= 1e-6 * max(1.0, abs(a), abs(b))

        # The tile resolution may be finer than the search cell (e.g. a
        # 2-yd tile answers both 4-yd grid nodes and their midpoints); the
        # exact-lattice check in _index makes any resolution safe.
        return (self.map_id == map_id and self.medium == medium
                and self.cell > 0.0 and close(self.clearance, clearance)
                and close(self.margin, margin)
                and close(self.surface_slack, surface_slack)
                and close(self.wall_clearance, wall_clearance))

    def _index(self, x: float, y: float, z: float) -> Optional[int]:
        cell = self.cell
        ox, oy, oz = self.origin
        nx, ny, nz = self.size
        fx = (x - ox) / cell
        fy = (y - oy) / cell
        fz = (z - oz) / cell
        ix, iy, iz = round(fx), round(fy), round(fz)
        if abs(fx - ix) > 1e-4 or abs(fy - iy) > 1e-4 or abs(fz - iz) > 1e-4:
            return None
        if not (0 <= ix < nx and 0 <= iy < ny and 0 <= iz < nz):
            return None
        return (iz * ny + iy) * nx + ix

    def lookup(self, x: float, y: float, z: float) -> Optional[bool]:
        index = self._index(x, y, z)
        if index is None:
            return None
        return bool(self.bits[index])


class OccupancySet:
    """Lazily loaded occupancy tiles matching one search configuration."""

    def __init__(self, map_id: int, medium: str, cell: float, clearance: float,
                 margin: float, surface_slack: float, wall_clearance: float,
                 tile_dir: Optional[Path] = None):
        self.map_id = map_id
        self.medium = medium
        self.cell = cell
        self.clearance = clearance
        self.margin = margin
        self.surface_slack = surface_slack
        self.wall_clearance = wall_clearance
        self.tile_dir = Path(tile_dir) if tile_dir else DEFAULT_TILE_DIR
        self.tiles: List[OccupancyTile] = []
        self._loaded_key = None
        self._load()

    def _load(self) -> None:
        pattern = f"map{self.map_id:04d}_*.n3o"
        try:
            paths = sorted(self.tile_dir.glob(pattern))
        except OSError:
            paths = []
        for path in paths:
            tile = OccupancyTile.load(path)
            if tile is not None and tile.matches(
                    self.map_id, self.medium, self.cell, self.clearance,
                    self.margin, self.surface_slack, self.wall_clearance):
                self.tiles.append(tile)

    def lookup(self, x: float, y: float, z: float) -> Optional[bool]:
        for tile in self.tiles:
            result = tile.lookup(x, y, z)
            if result is not None:
                return result
        return None


def save_tile(path: Path, header: dict, bits: bytes) -> None:
    raw = json.dumps(header, sort_keys=True).encode("utf-8")
    payload = zlib.compress(bytes(bits), 6)
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "wb") as fh:
        fh.write(MAGIC)
        fh.write(_HEADER_LEN.pack(len(raw)))
        fh.write(raw)
        fh.write(payload)


def tile_filename(map_id: int, medium: str, cell: float, origin: Tuple[float, float, float],
                  size: Tuple[int, int, int]) -> str:
    ox, oy, oz = (int(round(v)) for v in origin)
    nx, ny, nz = size
    return f"map{map_id:04d}_{medium}_c{cell:g}_o{ox}_{oy}_{oz}_{nx}x{ny}x{nz}.n3o"
