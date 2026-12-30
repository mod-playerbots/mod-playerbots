# Quest POI Z destinations

`playerbots_quest_poi_z` stores baked walkable `(X, Y, Z)` destinations per quest objective:
`ObjectiveIndex` is `-1` for turn-in, `0-3` RequiredNpcOrGo, `4-9` RequiredItemId, `10-13`
ItemDrop, `16` explore/event. Objectives without a client POI row use `PoiIdx = 65535`.

## Offline baker

The baker and objective evidence resolver live in `apps/quest_poi_z_baker/`:
`quest_poi_z_baker.py` and `quest_poi_z_sources.py`. Outputs are written to
`apps/quest_poi_z_baker/data/` (`playerbots_quest_poi_z.sql` and `manifest.json`).

- `--quests a,b,c` re-bakes only those quests; `--all` bakes all known quests.
- `--resume` reuses per-map checkpoints in `--out`.
- `--native-dir <dir>` sends geometry batches to the worldserver geometry worker below. Use it
  for routine re-bakes: the C++ worker is far faster and uses less RAM than the Python ports.
- Without `--native-dir`, the Python baker runs its own multiprocessing geometry workers. It caches
  verified reachability hints, memoises path probes, and retries with a larger search budget only
  when the cheap probe hits its node cap.

Fallback points (quest POI polygon vertices/centroid/grid, used when no exact spawn/credit
evidence exists) must not land on bare ADT terrain under a WMO. When WMO geometry is above or
near the terrain at that XY, the baker snaps to a WMO-floor navmesh polygon or rejects the sample.

## Worldserver geometry worker

The native worker answers geometry requests using the running worldserver's core maps, VMaps and
MMaps. Commands:

- `.playerbots poiz geom <request.txt> <response.txt>` runs one request synchronously on the world
  thread.
- `.playerbots poiz worker <dir>` watches `<dir>/request.txt` and writes `<dir>/response.txt`.
  `.playerbots poiz worker stop` stops it and releases its map context.

Request files are line-based: `MAP <id>`, `RELEASE`, `SNAP x y z`, `VALIDATE x y z`,
`FALLBACK x y`, `REACH x y z`, `PROBE ax ay az bx by bz`. Each query writes one `OK ...` or `NO ...`
line in order. Batches execute on the world thread through `PlayerbotWorldThreadProcessor`, so bots
pause while a batch runs; keep requests batched per map and run bakes offline.

The worker uses a private Detour query with a 40,000-node pool for long cave routes. The core map
query keeps the runtime default, so the worker does not change bot pathfinding memory.

## Applying a bake

Import `apps/quest_poi_z_baker/data/playerbots_quest_poi_z.sql` into the `acore_playerbots`
database, then restart the worldserver so `QuestPoiZStore` reloads the table. The artifact creates
the final XYZ table if absent; an existing table from the runtime migrations is truncated and
replaced. Re-baked quest rows can also be merged into the live table and the full SQL, report,
rejected-cluster list and summary regenerated with the baker.
