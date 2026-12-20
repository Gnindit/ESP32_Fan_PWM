Import("env")
import os
import re
from pathlib import Path

version = os.environ.get("FAN_VERSION", "0.1.0-dev")
if not re.fullmatch(r"v?\d{1,5}\.\d{1,5}\.\d{1,5}(?:-dev)?", version):
    raise ValueError("FAN_VERSION must be vMAJOR.MINOR.PATCH or MAJOR.MINOR.PATCH-dev")
public_release = env.GetProjectOption("custom_release_build", "no") == "yes"
output = Path(env.subst("$BUILD_DIR"))
output.mkdir(parents=True, exist_ok=True)
header = output / "build_info.h"
content = '#pragma once\n#define FIRMWARE_VERSION "' + version + '"\n'
content += '#define FIRMWARE_PUBLIC_RELEASE ' + str(int(public_release)) + '\n'
if not header.exists() or header.read_text() != content:
    header.write_text(content)
env.Append(CPPPATH=[str(output)])
if public_release:
    env.Append(CPPDEFINES=["FAN_RELEASE_BUILD"])


def verify_ota_size(source, target, env):
    # PlatformIO's ELF estimate omits sections included in the ESP32 binary.
    image = Path(str(target[0]))
    maximum = 0x140000  # The retained default.csv OTA slot size.
    actual = image.stat().st_size
    if actual > maximum:
        raise RuntimeError(f"OTA image is {actual} bytes, exceeding the {maximum}-byte slot")
    print(f"Actual OTA image: {actual}/{maximum} bytes")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", verify_ota_size)
