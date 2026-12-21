# SPDX-License-Identifier: MPL-2.0
"""Every module the Toolkit shows is documented for the DJ who turns it on.

A module reaches the README in both languages and, unless one line says it
all, a guide in both languages listed in the guide index. A new module fails
here until it has them or until it is exempted below, with the reason.
"""
import json
import unittest
from pathlib import Path


ROOT = Path(__file__).parents[1]
GUIDES = ROOT / "docs" / "guides"

# Module id -> guide file name, shared by every language.
GUIDE = {
    "audio-link": "master-tcp",
    "beatfx-eq": "fx-frequency",
    "browse-columns": "browse",
    "search-latin": "browse",
    "effective-key": "harmonic-mixing",
    "key-match": "harmonic-mixing",
    "key-sync": "harmonic-mixing",
    "keyshift": "harmonic-mixing",
    "logo": "logo",
    "now-playing": "now-playing",
    "samples": "samples",
    "stems": "stems",
    "touch-cue": "touch-cue",
}

NO_GUIDE = {
    "search-beatjump": "the README describes both buttons and the change to holding SEARCH",
    "asshole-mode": "one line in the README says it all",
    "theme-white": "one line in the README says it all",
    "beatjump-32bars": "one line in the README says it all",
    "beatjump-no-quantize": "one line in the README says it all",
    "decoder-sleep": "comes with the Beat Jump modules, nothing to use on its own",
    "logging": "a troubleshooting aid, covered by the README's FAQ",
    "logging-verbose": "a troubleshooting aid, asked for when a report is needed",
    "telnet": "a troubleshooting aid, asked for when a report is needed",
}

NOT_IN_README = {
    "decoder-sleep": "comes with the Beat Jump modules, nothing to turn on",
    "logging-verbose": "a troubleshooting aid, asked for when a report is needed",
    "telnet": "a troubleshooting aid, asked for when a report is needed",
}


def shown_modules():
    for manifest in sorted((ROOT / "mod" / "modules").glob("*/manifest.json")):
        data = json.loads(manifest.read_text(encoding="utf-8"))
        if data.get("category"):
            yield data


class ModuleDocsTest(unittest.TestCase):
    def test_readmes_name_every_module(self):
        readmes = {
            "en": (ROOT / "README.md").read_text(encoding="utf-8").lower(),
            "fr": (ROOT / "README.fr.md").read_text(encoding="utf-8").lower(),
        }
        for module in shown_modules():
            if module["id"] in NOT_IN_README:
                continue
            for lang, text in readmes.items():
                with self.subTest(module=module["id"], lang=lang):
                    self.assertTrue(module["name"][lang].lower() in text,
                                    f"{module['name'][lang]} is missing from the README")

    def test_every_module_has_a_guide_or_a_reason(self):
        index = (GUIDES / "README.md").read_text(encoding="utf-8")
        for module in shown_modules():
            ident = module["id"]
            with self.subTest(module=ident):
                self.assertTrue(ident in GUIDE or ident in NO_GUIDE,
                                "add a guide to GUIDE, or a reason to NO_GUIDE")
            if ident not in GUIDE:
                continue
            for lang in ("en", "fr"):
                guide = GUIDES / lang / f"{GUIDE[ident]}.md"
                with self.subTest(module=ident, lang=lang):
                    self.assertTrue(guide.is_file(), guide)
                    self.assertTrue(module["name"][lang].lower()
                                    in guide.read_text(encoding="utf-8").lower(),
                                    f"{guide.name} never names {module['name'][lang]}")
                    self.assertIn(f"({lang}/{GUIDE[ident]}.md)", index)

    def test_exemptions_name_real_modules(self):
        ids = {module["id"] for module in shown_modules()}
        for table in (GUIDE, NO_GUIDE, NOT_IN_README):
            self.assertLessEqual(set(table), ids)


if __name__ == "__main__":
    unittest.main()
