# SPDX-License-Identifier: MPL-2.0
"""Native semantic field IDs; configuration is inert, strictly validated data."""
from app.localization import LocalizedError
from app.runtime.build import module_setting
COLUMN = module_setting("browse-columns", "column")
FIELDS = tuple(int(word) for word, _ in COLUMN.choices)
DEFAULT_FIELD = int(COLUMN.default)

def field(value=DEFAULT_FIELD):
    if type(value) is not int or value not in FIELDS:
        raise LocalizedError("error.browseColumn")
    return value

def settings(value=DEFAULT_FIELD):
    return {"browse-columns.column": str(field(value))}
