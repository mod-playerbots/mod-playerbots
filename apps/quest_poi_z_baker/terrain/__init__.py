"""Terrain readers vendored from acore-data for the quest POI Z baker.

The modules under this package mirror acore-data's ``core/terrain`` readers
(same project, open source) with imports adjusted for this self-contained
tool. See ``README.md`` for the source commit and attribution.
"""

from .coords import get_data_paths

__all__ = ["get_data_paths"]
