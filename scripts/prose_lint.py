#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Run Vale on what DJs read and fail only on hits that are not in the baseline.

The baseline (.vale/baseline.tsv) records the hits that predate the check, keyed
by file, rule and the text of the line, so a line that is edited loses its
exemption and must then pass. Errors fail, warnings are only printed.

UI strings live in app/localization/*.json, which Vale cannot read. Each string
is copied to a text file as its own paragraph, so a label without a full stop
does not run into the next one, and reports are mapped back to the JSON line.

    scripts/prose_lint.py                    every file in scope
    scripts/prose_lint.py FILE...            only those in scope, for the edit hook
    scripts/prose_lint.py --update-baseline  record every current hit
"""

import collections
import hashlib
import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
BASELINE = ROOT / ".vale" / "baseline.tsv"
SCOPE = ("README.md", "README.fr.md", "docs/guides/en/*.md", "docs/guides/fr/*.md",
         "app/localization/en.json", "app/localization/fr.json")
# A line holding one JSON string value: "key": "value", or a bare list item.
STRING_LINE = re.compile(r'^\s*(?:"(?:[^"\\]|\\.)*"\s*:\s*)?("(?:[^"\\]|\\.)*")\s*,?\s*$')


def in_scope(path):
    return any(path.match(pattern) for pattern in SCOPE)


def text_of(json_path):
    lines = json_path.read_text(encoding="utf-8").splitlines()
    out = []
    for line in lines:
        found = STRING_LINE.match(line)
        # JSON line n becomes text line 2n - 1, followed by a blank line.
        out += [json.loads(found.group(1)).replace("\n", " ") if found else "", ""]
    return "\n".join(out)


def run_vale(paths):
    alerts = []
    with tempfile.TemporaryDirectory() as tmp:
        sources = {}
        for path in paths:
            if path.suffix == ".json":
                # .vale.ini picks the style from the -en/-fr suffix.
                copy = pathlib.Path(tmp) / f"ui-strings-{path.stem}.md"
                copy.write_text(text_of(path), encoding="utf-8")
                sources[str(copy)] = path
            else:
                # Relative, so the path sections in .vale.ini match.
                sources[path.relative_to(ROOT).as_posix()] = path
        result = subprocess.run(["vale", "--output=JSON", "--no-exit", *sources],
                                cwd=ROOT, capture_output=True, text=True)
        if result.returncode != 0:
            sys.exit(f"vale failed:\n{result.stderr or result.stdout}")
        for name, found in json.loads(result.stdout or "{}").items():
            path = sources[name] if name in sources else ROOT / name
            lines = path.read_text(encoding="utf-8").splitlines()
            for alert in found:
                if path.suffix == ".json":
                    alert["Line"] = (alert["Line"] + 1) // 2
                text = lines[alert["Line"] - 1].strip()
                key = (path.relative_to(ROOT).as_posix(), alert["Check"],
                       hashlib.sha1(text.encode()).hexdigest()[:12], " ".join(alert["Match"].split())[:60])
                alerts.append((key, alert))
    return alerts


def main(args):
    if shutil.which("vale") is None:
        sys.exit("vale is not installed: https://vale.sh/docs/install")
    update = "--update-baseline" in args
    files = [a for a in args if a != "--update-baseline"]
    if files and not update:
        paths = [p.resolve() for p in map(pathlib.Path, files)]
        paths = [p for p in paths if p.is_relative_to(ROOT) and in_scope(p.relative_to(ROOT))]
    else:
        paths = sorted(p for pattern in SCOPE for p in ROOT.glob(pattern))
    if not paths:
        return 0
    alerts = run_vale(paths)

    if update:
        rows = sorted("\t".join(key) for key, _ in alerts)
        BASELINE.write_text("# path\tcheck\tline sha1\tmatch\n" + "".join(r + "\n" for r in rows),
                            encoding="utf-8")
        print(f"{len(rows)} hits recorded in {BASELINE.relative_to(ROOT)}")
        return 0

    known = collections.Counter(
        tuple(line.split("\t")) for line in BASELINE.read_text(encoding="utf-8").splitlines()
        if line and not line.startswith("#")) if BASELINE.exists() else collections.Counter()
    errors = 0
    for key, alert in alerts:
        if known[key]:
            known[key] -= 1
            continue
        errors += alert["Severity"] == "error"
        print(f"{key[0]}:{alert['Line']}:{alert['Span'][0]}: {alert['Severity']} "
              f"{alert['Check']}: {alert['Message']}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
