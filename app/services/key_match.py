# SPDX-License-Identifier: MPL-2.0
"""Optional Browse suggestions; bit flags are data, never executable settings."""
from app.localization import LocalizedError
from app.runtime.build import module_setting
RULES = module_setting("key-match", "rules")
DEFAULT_RULES = int(RULES.default)

def rules(value=DEFAULT_RULES):
    # Bit 1 was the retired diagonals: a drive that still has it keeps its other bits.
    if type(value) is not int or str(value & ~1) not in dict(RULES.choices):
        raise LocalizedError("error.keyMatchRules")
    return value & ~1

def settings(value=DEFAULT_RULES):
    return {"key-match.rules": str(rules(value))}
