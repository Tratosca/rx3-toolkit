# SPDX-License-Identifier: MPL-2.0
"""The two-row KEY/STEMS strip, put together from each row's half as the core does."""
from pathlib import Path
from PIL import Image

MODULES = Path(__file__).resolve().parents[1] / "mod/modules"
HALVES = {
    "key-selected": ("key-tab-selected", "stems-tab-none"),
    "stems-selected": ("key-tab-none", "stems-tab-selected"),
    "none-selected": ("key-tab-none", "stems-tab-none"),
}


def strip(name: str, suffix: str = "") -> Image.Image:
    image = Image.new("RGB", (180, 50))
    for x, half in zip((0, 90), HALVES[name]):
        owner = "stems" if half.startswith("stems") else "keyshift"
        data = (MODULES / owner / "assets" / f"{half}{suffix}.rgb565").read_bytes()
        image.paste(Image.frombytes("RGB", (90, 50), data, "raw", "BGR;16"), (x, 0))
    return image
