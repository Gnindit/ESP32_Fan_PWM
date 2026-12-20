import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

spec = importlib.util.spec_from_file_location("package_release", Path(__file__).parents[1] / "scripts/package_release.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class ReleasePackaging(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.build = Path(self.temp.name) / "build"
        self.build.mkdir()
        self.output = Path(self.temp.name) / "out"
        self.binary = bytes([0xE9]) + bytes(127)
        (self.build / "firmware.bin").write_bytes(self.binary)
        (self.build / "build_info.h").write_text('#define FIRMWARE_VERSION "v1.2.3"\n#define FIRMWARE_PUBLIC_RELEASE 1\n')

    def test_manifest_matches_binary(self):
        module.package("v1.2.3", self.build, self.output)
        manifest = json.loads((self.output / "esp32-fan-esp32dev.json").read_text())
        self.assertEqual(manifest["version"], "v1.2.3")
        self.assertEqual(manifest["size"], len(self.binary))
        self.assertEqual(manifest["sha256"], hashlib.sha256(self.binary).hexdigest())
        self.assertEqual((self.output / manifest["asset"]).read_bytes(), self.binary)
        self.assertEqual(manifest["target"], "esp32dev")

    def test_local_build_rejected(self):
        (self.build / "build_info.h").write_text('#define FIRMWARE_VERSION "v1.2.3"\n#define FIRMWARE_PUBLIC_RELEASE 0\n')
        with self.assertRaises(ValueError):
            module.package("v1.2.3", self.build, self.output)

    def test_wrong_version_rejected(self):
        for version in ["v1.2.4", "v1.2.3-rc1", "../../test"]:
            with self.assertRaises(ValueError):
                module.package(version, self.build, self.output)

    def test_wrong_chip_factory_and_oversized_rejected(self):
        for data in [b"not an app", bytes(128), self.binary[:12] + bytes([9]) + self.binary[13:], self.binary + bytes(0x140000)]:
            (self.build / "firmware.bin").write_bytes(data)
            with self.assertRaises(ValueError):
                module.package("v1.2.3", self.build, self.output)
