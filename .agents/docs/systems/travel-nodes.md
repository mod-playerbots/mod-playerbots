# Travel nodes

The quest POI Z bake and its native worldserver geometry worker are documented in
`quest-poi-z.md`.

The travel graph is in the `acore_playerbots` database: `playerbots_travelnode` (nodes),
`playerbots_travelnode_link` (links) and `playerbots_travelnode_path` (the path points of each link).
Link types: 1 walk, 2 area trigger, 3 transport, 4 flight path, 6 static portal (5 is reserved and not used).

## Reset the walk links

The server generates walk links for each node with `linked = 0` when it starts. To regenerate the walk links,
delete only the walk links and their paths. Keep the nodes: many of them are set by hand from positions taken
in game (docks, lift landings, walk pass points). Keep the links of the other types.

Do these steps with the worldserver stopped:

1. Back up the three tables with `mysqldump`.
2. If a travel node update file in `data/sql/playerbots/updates/` changed after the last start, write its SHA1
   (upper case) into `updates.hash`. If you do not, the startup updater applies the old snapshot again over the
   reset.
3. Delete the walk links and their paths, and unlink every node:

   ```sql
   DELETE p FROM playerbots_travelnode_path p
       JOIN playerbots_travelnode_link l
       ON l.node_id = p.node_id AND l.to_node_id = p.to_node_id AND l.type = 1;
   DELETE FROM playerbots_travelnode_link WHERE type = 1;
   UPDATE playerbots_travelnode SET linked = 0;
   ```

4. Start the worldserver. The generation takes about one hour before "ready".
5. The server saves the path rows after the "Saved" log line. Wait until the count of
   `playerbots_travelnode_path` stops changing before you read or dump the tables.
