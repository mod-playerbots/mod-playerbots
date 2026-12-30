"""Pure-function tests for the quest POI Z baker (no database or game data)."""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

TOOL_DIR = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_DIR))

from quest_poi_z_baker import (  # noqa: E402
    PrefetchContext,
    _build_sql,
    _fallback_raw_samples,
    _native_process_map,
    _process_fallback,
    _process_task,
    assign_points_to_blobs,
    cluster_points,
    filter_synthetic_points,
    is_collapseable,
    point_in_poly,
    polygon_centroid,
    polygon_distance,
)
from quest_poi_z_sources import (  # noqa: E402
    EvidencePoint,
    QuestSourceData,
    TIER_ITEM_LOOT,
    TIER_ITEM_QUESTITEM,
    TIER_SPAWN,
)


class GeometryTests(unittest.TestCase):
    def test_point_in_polygon(self) -> None:
        square = [(0.0, 0.0), (10.0, 0.0), (10.0, 10.0), (0.0, 10.0)]
        self.assertTrue(point_in_poly(5.0, 5.0, square))
        self.assertFalse(point_in_poly(15.0, 5.0, square))
        self.assertFalse(point_in_poly(5.0, 5.0, [(0.0, 0.0), (1.0, 0.0)]))

    def test_polygon_distance(self) -> None:
        square = [(0.0, 0.0), (10.0, 0.0), (10.0, 10.0), (0.0, 10.0)]
        self.assertEqual(polygon_distance(5.0, 5.0, square), 0.0)
        self.assertAlmostEqual(polygon_distance(13.0, 5.0, square), 3.0)
        self.assertAlmostEqual(polygon_distance(0.0, 0.0, [(3.0, 4.0)]), 5.0)
        self.assertAlmostEqual(polygon_distance(1.0, 1.0, [(0.0, 0.0), (4.0, 0.0)]), 1.0)

    def test_polygon_centroid(self) -> None:
        self.assertEqual(polygon_centroid([(0.0, 0.0), (10.0, 0.0), (2.0, 8.0)]), (4.0, 8.0 / 3.0))
        self.assertEqual(polygon_centroid([]), (0.0, 0.0))


class ClusteringTests(unittest.TestCase):
    def test_clusters_by_3d_distance_and_map(self) -> None:
        points = [
            (0, 0.0, 0.0, 10.0),
            (0, 8.0, 0.0, 10.0),
            (0, 40.0, 0.0, 10.0),
            (1, 0.0, 0.0, 10.0),
        ]
        clusters = cluster_points(points, 15.0)
        self.assertEqual(len(clusters), 3)
        sizes = sorted(len(c) for c in clusters)
        self.assertEqual(sizes, [1, 1, 2])

    def test_collapseable_single_target(self) -> None:
        point = EvidencePoint(0, 10.0, 20.0, 30.0, ("creature", 123, 456), TIER_SPAWN, "spawn")
        self.assertTrue(is_collapseable({"type": "npcgo", "count": 1}, [point]))
        self.assertFalse(is_collapseable({"type": "npcgo", "count": 2}, [point]))
        other = EvidencePoint(0, 11.0, 20.0, 30.0, ("creature", 124, 457), TIER_SPAWN, "spawn")
        self.assertFalse(is_collapseable({"type": "npcgo", "count": 1}, [point, other]))
        self.assertTrue(is_collapseable({"type": "item", "count": 1}, [
            EvidencePoint(0, 10.0, 20.0, 30.0, ("item", 999), TIER_ITEM_QUESTITEM, "questitem"),
        ]))

    def test_assign_points_to_blobs(self) -> None:
        square = [(0.0, 0.0), (10.0, 0.0), (10.0, 10.0), (0.0, 10.0)]
        blobs = [(7, 0, square), (8, 1, square)]
        inside = EvidencePoint(0, 5.0, 5.0, 10.0, ("go", 1, 2), TIER_SPAWN, "go-spawn")
        outside = EvidencePoint(0, 100.0, 100.0, 10.0, ("go", 1, 3), TIER_SPAWN, "go-spawn")
        other_map = EvidencePoint(1, 5.0, 5.0, 10.0, ("go", 1, 4), TIER_SPAWN, "go-spawn")
        assigned, unassigned = assign_points_to_blobs([inside, outside, other_map], blobs)
        self.assertEqual([p.source_id[2] for p in assigned[7]], [2])
        self.assertEqual([p.source_id[2] for p in assigned[8]], [4])
        self.assertEqual([p.source_id[2] for p in unassigned], [3])

    def test_filter_synthetic_points(self) -> None:
        low = EvidencePoint(0, 1.0, 1.0, 1.0, ("item", 1), TIER_ITEM_LOOT, "loot")
        high = EvidencePoint(0, 2.0, 2.0, 2.0, ("item", 1), TIER_ITEM_QUESTITEM, "questitem")
        self.assertEqual(filter_synthetic_points({"type": "item"}, [low, high]), [high])
        self.assertEqual(filter_synthetic_points({"type": "item"}, [low]), [])
        self.assertEqual(filter_synthetic_points({"type": "npcgo"}, [low]), [low])

    def test_fallback_raw_samples(self) -> None:
        self.assertEqual(_fallback_raw_samples([]), [])
        self.assertEqual(_fallback_raw_samples([(3.0, 4.0)]), [(3.0, 4.0, "poi-point")])
        square = [(0.0, 0.0), (100.0, 0.0), (100.0, 100.0), (0.0, 100.0)]
        samples = _fallback_raw_samples(square)
        tags = {tag for _x, _y, tag in samples}
        self.assertIn("poi-vertex", tags)
        self.assertIn("poi-centroid", tags)
        self.assertIn("poi-grid", tags)
        self.assertIn((50.0, 50.0, "poi-centroid"), samples)

    def test_fallback_selects_best_headroom_point(self) -> None:
        class FakeContext:
            def snap_fallback_point(self, px, py):
                if px <= 0.0:
                    return (0.0, 0.0, 20.0, 2.6)
                if px >= 10.0:
                    return (1.0, 0.0, 10.0, 50.0)
                return (2.0, 0.0, 11.0, 40.0)

            def is_reachable(self, x, y, z):
                return True, "terrain-near"

        rows, rejects = _process_fallback(FakeContext(), (1, 0, 0), 0, [(0.0, 0.0), (10.0, 0.0)])
        self.assertEqual(rejects, [])
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["z"], 10.0)
        self.assertEqual(rows[0]["headroom"], 50.0)

    def test_process_task_with_prefetch_context(self) -> None:
        task = (
            "clusters",
            (62, 0, 16),
            0,
            [[(0, 10.0, 20.0, 30.0, ("trigger", 88), 100, "trigger", "areatrigger:88")]],
            None,
            False,
        )
        snaps = {PrefetchContext._k3(10.0, 20.0, 30.0): (10.0, 20.0, 30.0, 50.0, 1.0, 0.5)}
        ctx = PrefetchContext(snaps, {}, reach={PrefetchContext._k3(10.0, 20.0, 30.0): (True, "terrain-near")})
        rows, rejects = _process_task(task, ctx)
        self.assertEqual(rejects, [])
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["key"], (62, 0, 16))
        self.assertEqual(rows[0]["evidence"], "support=1;tier=100;trigger;areatrigger:88")
        self.assertEqual(rows[0]["walkable"], [(10.0, 20.0, 30.0)])


class SpellDbcTests(unittest.TestCase):
    def test_explicit_missing_spell_dbc_raises(self) -> None:
        data = object.__new__(QuestSourceData)
        data.spell_dbc_path = TOOL_DIR / "does-not-exist" / "Spell.dbc"
        with self.assertRaises(FileNotFoundError):
            data._find_spell_dbc()

    def test_spell_dbc_found_next_to_mmaps(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            data_root = root / "data"
            (data_root / "dbc").mkdir(parents=True)
            spell_dbc = data_root / "dbc" / "Spell.dbc"
            spell_dbc.write_bytes(b"")
            data = object.__new__(QuestSourceData)
            data.spell_dbc_path = None
            data.data_paths = {
                "maps": root / "other" / "maps",
                "vmaps": root / "other" / "vmaps",
                "mmaps": data_root / "mmaps",
            }
            self.assertEqual(data._find_spell_dbc(), spell_dbc)


class NativeBatchTests(unittest.TestCase):
    class FakeClient:
        def __init__(self, reach_ok=True) -> None:
            self.calls = []
            self.reach_ok = reach_ok

        def run(self, commands):
            self.calls.append(list(commands))
            out = []
            for command in commands[1:]:
                if command.startswith("SNAP "):
                    out.append("OK 10.00 20.00 30.00 50.00 1.00 0.50")
                elif command.startswith("REACH "):
                    out.append("OK terrain-near" if self.reach_ok else "NO unreachable")
                else:
                    out.append("NO")
            return out

    def test_native_batch_protocol(self) -> None:
        client = self.FakeClient()
        task = (
            "clusters",
            (62, 0, 16),
            0,
            [[(0, 10.0, 20.0, 30.0, ("trigger", 88), 100, "trigger", "areatrigger:88")]],
            None,
            False,
        )
        rows, rejects = _native_process_map(0, [task], client, lambda *_args: None)
        self.assertEqual(len(rows), 1)
        self.assertEqual(rejects, [])
        self.assertEqual(rows[0]["z"], 30.0)
        self.assertEqual(client.calls[0][0], "MAP 0")
        self.assertEqual(client.calls[0][1], "SNAP 10.0000 20.0000 30.0000")
        self.assertEqual(client.calls[1][0], "MAP 0")
        self.assertEqual(client.calls[1][1], "REACH 10.00 20.00 30.00")

    def test_native_reject_unreachable(self) -> None:
        client = self.FakeClient(reach_ok=False)
        task = (
            "clusters",
            (62, 0, 16),
            0,
            [[(0, 10.0, 20.0, 30.0, ("trigger", 88), 100, "trigger", "areatrigger:88")]],
            None,
            False,
        )
        rows, rejects = _native_process_map(0, [task], client, lambda *_args: None)
        self.assertEqual(rows, [])
        self.assertEqual(rejects, [((62, 0, 16), 0, "unreachable:unreachable")])


class SqlBuildTests(unittest.TestCase):
    def test_schema_and_rows(self) -> None:
        row = {
            "key": (62, 0, 16),
            "map_id": 0,
            "x": -9843.54,
            "y": 127.53,
            "z": 5.37,
            "rank": 1,
            "confidence": 100,
            "evidence": "support=1;tier=100;trigger;it's",
            "walkable": [(-9843.54, 127.53, 5.37)],
        }
        sql = _build_sql([row])
        self.assertIn("CREATE TABLE IF NOT EXISTS `playerbots_quest_poi_z`", sql)
        self.assertIn("`ObjectiveIndex` SMALLINT NOT NULL DEFAULT -1", sql)
        self.assertIn("`X` FLOAT NULL", sql)
        self.assertIn("`Rank` SMALLINT UNSIGNED NOT NULL DEFAULT 1", sql)
        self.assertIn("TRUNCATE TABLE `playerbots_quest_poi_z`;", sql)
        self.assertIn(
            "(62,0,0,16,0,-9843.54,127.53,5.37,1,100,"
            "'support=1;tier=100;trigger;it''s',1,'-9843.54,127.53,5.37')",
            sql,
        )


if __name__ == "__main__":
    unittest.main()
