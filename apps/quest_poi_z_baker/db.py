"""Small MySQL helper for the quest POI Z baker.

The acore-data baker used ``core.api.sql``, which pulls in the whole data
tooling stack. The baker only needs the world and playerbots databases, so this
keeps the tool self-contained with a single pymysql connection per database and
the same dict-row shape.

Connection defaults match a local AzerothCore install; override them with the
``ACORE_DB_*`` environment variables or the ``configure()`` call from the CLI.
"""

from __future__ import annotations

import os
from typing import Any, Dict, List, Optional, Sequence

try:
    import pymysql
    from pymysql.cursors import DictCursor
except ImportError:  # pure baker tests do not need a database
    pymysql = None
    DictCursor = None

DEFAULTS = {
    "host": os.environ.get("ACORE_DB_HOST", "127.0.0.1"),
    "port": int(os.environ.get("ACORE_DB_PORT", "3306")),
    "user": os.environ.get("ACORE_DB_USER", "acore"),
    "password": os.environ.get("ACORE_DB_PASSWORD", os.environ.get("ACORE_DB_PASS", "acore")),
    "database": os.environ.get("ACORE_DB_NAME", "acore_world"),
    "playerbots_database": os.environ.get(
        "ACORE_PLAYERBOTS_DB_NAME", os.environ.get("ACORE_DB_PLAYERBOTS_NAME", "acore_playerbots")
    ),
    "charset": os.environ.get("ACORE_DB_CHARSET", "utf8mb4"),
}

_settings = dict(DEFAULTS)
_connections: Dict[str, Any] = {}


def configure(**kwargs: Any) -> None:
    """Override connection settings before the first query."""
    for key, value in kwargs.items():
        if value is not None:
            _settings[key] = value
    close()


def _connect(database: str) -> pymysql.connections.Connection:
    if pymysql is None:
        raise RuntimeError(
            "pymysql is required to bake; install apps/quest_poi_z_baker/requirements.txt"
        )
    return pymysql.connect(
        host=_settings["host"],
        port=int(_settings["port"]),
        user=_settings["user"],
        password=_settings["password"],
        database=database,
        charset=_settings["charset"],
        cursorclass=DictCursor,
        autocommit=True,
    )


def sql(query: str, params: Sequence[Any] = (), db: Optional[str] = None) -> List[Dict[str, Any]]:
    """Run a query and return dict rows.

    ``db`` is ``None`` for the configured world database or ``"playerbots"``
    for the configured playerbots database.
    """
    if db == "playerbots":
        database = _settings["playerbots_database"]
    else:
        database = db or _settings["database"]

    connection = _connections.get(database)
    if connection is None:
        connection = _connect(database)
        _connections[database] = connection
    else:
        # A full bake can idle between per-map queries. Reconnect if the server
        # dropped the cached connection instead of losing a multi-hour run.
        connection.ping(reconnect=True)
    with connection.cursor() as cursor:
        cursor.execute(query, params)
        return list(cursor.fetchall())


def close() -> None:
    for connection in _connections.values():
        connection.close()
    _connections.clear()
