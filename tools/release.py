"""Build the firmware and refresh what the web flasher in docs/ serves: release.py <version>

Needs arduino-cli on the PATH, or its location in the ARDUINO_CLI environment variable.
"""
import json
import os
import subprocess
import sys
from pathlib import Path

if len(sys.argv) != 2:
    sys.exit(__doc__)
root = Path(__file__).resolve().parent.parent
build, docs = root / "build" / "fw", root / "docs"
cli = os.environ.get("ARDUINO_CLI", "arduino-cli")
# Asserts embed source paths; keep the builder's home folder out of a public download.
# --clean, because cached objects would still have it.
trim = f"-fmacro-prefix-map={Path.home()}=~"
subprocess.run([cli, "compile", "--clean", "--profile", "cardputer", "--output-dir", str(build),
                "--build-property", f"compiler.cpp.extra_flags={trim}",
                "--build-property", f"compiler.c.extra_flags={trim}", str(root)], check=True)

if str(Path.home()).encode() in (build / "Hedgehog.ino.merged.bin").read_bytes():
    sys.exit("the firmware still contains your home folder path")

# The merged image is the whole flash, padded with 0xFF.
image = (build / "Hedgehog.ino.merged.bin").read_bytes().rstrip(b"\xff")
image += b"\xff" * (-len(image) % 4096)

# The save lives between these two addresses. The web flasher writes around it, so updating keeps it.
SAVE, AFTER_SAVE = 0x9000, 0xE000
if image[SAVE:AFTER_SAVE].strip(b"\xff"):
    sys.exit("the save area is not empty: has the partition table changed?")

out = docs / "firmware"
out.mkdir(parents=True, exist_ok=True)
(out / "hedgehog.bin").write_bytes(image)  # everything in one file, for other flashing tools
(out / "boot.bin").write_bytes(image[:SAVE])
(out / "game.bin").write_bytes(image[AFTER_SAVE:])
manifest = {
    "name": "Hedgehog",
    "version": sys.argv[1],
    "new_install_prompt_erase": True,
    "builds": [{
        "chipFamily": "ESP32-S3",
        "parts": [
            {"path": "firmware/boot.bin", "offset": 0},
            {"path": "firmware/game.bin", "offset": AFTER_SAVE},
        ],
    }],
}
(docs / "manifest.json").write_bytes((json.dumps(manifest, indent=2) + "\n").encode())
print(f"docs/ now has version {sys.argv[1]}, {len(image) // 1024} KB")
