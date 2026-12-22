# Quest POI Z baker

Generates `playerbots_quest_poi_z`, the offline-baked walkable `(X, Y, Z)`
quest destination candidates used by `QuestPoiZStore` for objective, turn-in and
explore/area-trigger approaches.

The runtime store is intentionally dumb: it loads the table once at startup and
selects a candidate. This tool contains the reasoning — objective/credit
evidence, navmesh/VMAP validation, reachability, clustering, confidence, rank
and walkable samples — so the table is reproducible instead of opaque.

## Inputs

- `acore_world` database: quest templates and POI blobs, creature/gameobject
  templates and spawns, loot tables, quest item/ender relations, vendors,
  SmartAI/spell/event scripts, conditions, area triggers and `spell_dbc`.
- `acore_playerbots` database: `playerbots_travelnode` for reachability hints
  (optional when `--no-reachability` is used).
- AzerothCore `maps`, `vmaps`, `mmaps` and `Spell.dbc` data.
- Python 3.10+ and `pymysql`, plus the worldserver geometry worker for
  `--native-dir` mode (see below).

Use the tool's own venv; the acore-data venv is not required:

```bash
python3 -m venv apps/quest_poi_z_baker/.venv
apps/quest_poi_z_baker/.venv/bin/pip install -r apps/quest_poi_z_baker/requirements.txt
```

## Run

Full bake (writes SQL and manifest to `--out`):

```bash
export ACORE_DB_PASSWORD=...
apps/quest_poi_z_baker/.venv/bin/python apps/quest_poi_z_baker/quest_poi_z_baker.py --all \
  --out apps/quest_poi_z_baker/data \
  --mmaps /path/to/mmaps \
  --spell-dbc /path/to/Spell.dbc \
  --db-host 127.0.0.1 --db-port 3306 --db-user acore --db-name acore_world
```

Subset (development/debugging; `--out` is required so the committed `data/`
artifact is not overwritten):

```bash
apps/quest_poi_z_baker/.venv/bin/python apps/quest_poi_z_baker/quest_poi_z_baker.py \
  --quests 62,76 --out /tmp/poi-z-bake --mmaps /path/to/mmaps
```

Connection settings also honor `ACORE_DB_HOST`, `ACORE_DB_PORT`,
`ACORE_DB_USER`, `ACORE_DB_PASSWORD` (or `ACORE_DB_PASS`), `ACORE_DB_NAME` and
`ACORE_PLAYERBOTS_DB_NAME`; `--playerbots-db-name` sets the travel-node schema.
`--mmaps` defaults to `ACORE_DATA_PATH/mmaps` (or `DATA_PATH/mmaps`, else the
current directory), with `maps`/`vmaps` taken from its parent when present.
An explicit `--spell-dbc` path must exist; otherwise Spell.dbc is looked up under
the `--mmaps` parent, the data directory, or `ACORE_DATA_PATH`/`DATA_PATH`.
Other options: `--workers`, `--resume`, `--max-quests`, `--no-reachability`,
`--plan-only` and `--native-dir`.

### Native worldserver geometry mode

Geometry-heavy snapping, validation and reachability can run in the running
worldserver through `.playerbots poiz worker <dir>` (in game or the console) or
one batch with `.playerbots poiz geom <request> <response>`. Pass the same
directory as `--native-dir <dir>` to the baker. Requests are line-based
(`MAP`, `RELEASE`, `SNAP`, `VALIDATE`, `FALLBACK`, `REACH`, `PROBE`); see
`.agents/docs/systems/quest-poi-z.md`. The worker answers on the world thread,
so bots pause during a batch. Stop it with `.playerbots poiz worker stop` to
release its map context.

Without `--native-dir`, the Python baker runs multiprocessing geometry workers.
It caches verified reachability hints, memoises path probes, and retries with a
larger search budget only when the cheap probe hits its node cap.

## Output

`data/` contains the committed artifact:

- `playerbots_quest_poi_z.sql` — final XYZ table schema plus truncate and every
  candidate row.
- `manifest.json` — source databases, mmaps path, generation time, script,
  bundle and SQL SHA-256 hashes, and row/quest/key/synthetic counts.

`quest_poi_z_report.csv`, `rejected_clusters.csv`, `summary.json`, and
`map_<id>.json` resume checkpoints are written beside them and are gitignored.
The committed artifact is the final merged bake: the Python base/reach-fix bakes
plus the native WMO-fix bake, 134,607 rows / 8,881 quests / 18,824 objective keys
/ 21,960 synthetic rows / 7,205 rejected clusters / 73 trigger rows. The SQL is
generated data. **Do not hand-edit it.** If the algorithm or source data
changes, rerun the affected bakes, merge the rows, and commit the new SQL and
manifest together; `tests/test_sql.py` verifies the hashes and row counts. The
native worker is stateless per `REACH` request, so a fresh full native pass can
differ slightly from the merged Python reach-hint result; keep the merged
artifact and update the manifest/tests together when rebaking.

## Algorithm

For every quest objective index:

1. Resolve objective/credit evidence from the world database and `Spell.dbc`:
   creature/GO spawns (including difficulty aliases and KillCredit fields),
   kill-credit spells, SmartAI/spell/event script credit chains, item sources
   (quest items, loot tables, vendors, containers, created-item targets),
   area triggers, DB-explored events and quest enders. Objectives with no client
   POI row use synthetic `PoiIdx = 65535`.
2. Cluster evidence at 15 yd so multi-point clusters rank above isolated
   points; still emit every valid cluster and single point. A single actual
   objective (one NPC/GO/item source with count <= 1) collapses to one
   candidate.
3. Snap each cluster point to the mmap navmesh and validate open space with the
   core-parity VMAP/Nav3D floor, ceiling and wall checks (or swim validation at
   water level). Fallback points sampled from a POI polygon when no exact
   evidence exists use WMO-aware snapping: bare ADT terrain under WMO geometry is
   rejected in favor of a WMO-floor navmesh polygon, or rejected.
4. Verify reachability from nearby terrain or travel nodes with the
   core-parity `PathGenerator`, retrying with a deep 40,000-node budget only
   when the cheap 1,024-node probe hits its cap.
5. Rank candidates per `(QuestId, PoiIdx, ObjectiveIndex)` by confidence,
   support, evidence tier, distance, headroom and position.

`Evidence` is a compact `;`-separated list (`support=`, `tier=`, kind, detail)
and `WalkablePoints` stores `x,y,z` samples separated by `;`.

## Import the table

Apply the runtime schema updates from the RPG runtime PR first (or let the SQL's
`CREATE TABLE IF NOT EXISTS` create a fresh table), then import:

```bash
mysql -u acore -p acore_playerbots < apps/quest_poi_z_baker/data/playerbots_quest_poi_z.sql
```

For an existing table, the artifact truncates and replaces its rows.

## Tests

```bash
cd apps/quest_poi_z_baker
.venv/bin/python -m unittest discover -s tests -v
```

The tests need no database or game data; they cover geometry/clustering,
collapse and synthetic filtering, native batch parsing, SQL generation and the
committed SQL/manifest integrity and known quest-62 rows.

## Attribution

`terrain/` is vendored from [acore-data](https://github.com/avirar/acore-data)
at commit `ec5adce865d8d8924da20b09a321cd87bc11e10b` (GPL-2.0): the same
project that originally hosted the baker and `core/terrain`. It contains the
readers needed by the XYZ baker: `coords.py`, `map_reader.py`, `mmap_reader.py`,
`detour_parser.py`, `map_resolver.py`, `nav3d.py`, `nav3d_occupancy.py`,
`path_generator.py`, `detour/` and `vmap/`. Imports were made local/relative to
this self-contained tool. The baker and objective/credit resolver are the same
project's scripts with self-contained database/path configuration, deterministic
output, and manifest generation.
