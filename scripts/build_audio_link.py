# SPDX-License-Identifier: MPL-2.0
"""Build the USB sender and optional Windows output. Keep pairing out of packaging."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[1]


def prepare():
    output = ROOT / "build/live"
    output.mkdir(parents=True, exist_ok=True)
    source = ROOT / "native/audio-link"
    zig = [os.environ["ZIG"]] if "ZIG" in os.environ else [sys.executable, "-m", "ziglang"]
    cc = [*zig, "cc", "-O2", "-Wall", "-Wextra", "-Werror"]
    names = ["sender"]
    with tempfile.TemporaryDirectory(dir=output) as temp:
        stage = Path(temp)
        subprocess.run([*cc, "-target", "arm-linux.3.0.101-musleabi", "-mcpu=cortex_a9",
                        "-mfloat-abi=softfp", "-static", "-s", "-std=gnu11",
                        source / "sender.c", "-o", stage / "sender"], check=True)
        if sys.platform == "win32":
            subprocess.run([*cc, "-target", "x86_64-windows-gnu", "-std=c11",
                            "-shared", source / "wasapi.c", "-o", stage / "wasapi.dll",
                            "-lole32", "-lwinmm"], check=True)
            names.append("wasapi.dll")
        for name in names:
            os.replace(stage / name, output / name)
    return [output / name for name in names]


if __name__ == "__main__":
    prepare()
