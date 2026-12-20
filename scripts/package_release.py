#!/usr/bin/env python3
"""Package the credential-free build for the device's GitHub updater."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil


def package(version, build_dir, output):
    if not re.fullmatch(r"v?\d{1,5}\.\d{1,5}\.\d{1,5}", version):
        raise ValueError("Release version must be vMAJOR.MINOR.PATCH")
    build_info = (build_dir / "build_info.h").read_text()
    if "#define FIRMWARE_PUBLIC_RELEASE 1" not in build_info:
        raise ValueError("Only the credential-free release environment may be packaged")
    if '"' + version + '"' not in build_info:
        raise ValueError("Build version and release version differ; rebuild with FAN_VERSION")
    binary = (build_dir / "firmware.bin").read_bytes()
    if len(binary) < 24 or binary[0] != 0xE9 or binary[12:14] != b"\x00\x00":
        raise ValueError("Expected an ESP32 application image")
    if len(binary) > 0x140000:
        raise ValueError("Application does not fit the configured OTA slot")
    output.mkdir(parents=True, exist_ok=True)
    name = "esp32-fan-esp32dev.bin"
    shutil.copyfile(build_dir / "firmware.bin", output / name)
    manifest = dict(schema=1, project="Gnindit/ESP32_Fan_PWM", target="esp32dev", chip="esp32",
                    version=version, asset=name, size=len(binary), sha256=hashlib.sha256(binary).hexdigest())
    (output / "esp32-fan-esp32dev.json").write_text(json.dumps(manifest, indent=2) + "\n")
    (output / "SHA256SUMS").write_text(manifest["sha256"] + "  " + name + "\n")
    print("Packaged", version, "for esp32dev:", len(binary), "bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--version", required=True)
    parser.add_argument("--build-dir", type=Path, default=Path(".pio/build/esp32dev-release"))
    parser.add_argument("--output", type=Path, default=Path("dist"))
    args = parser.parse_args()
    package(args.version, args.build_dir, args.output)
