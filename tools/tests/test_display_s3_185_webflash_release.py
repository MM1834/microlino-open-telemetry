import hashlib
import importlib.util
import pathlib
import tempfile
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
MODULE_PATH = ROOT / "tools" / "package_display_s3_185_webflash_release.py"
SPEC = importlib.util.spec_from_file_location("display_s3_185_packager", MODULE_PATH)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader
SPEC.loader.exec_module(MODULE)


class DisplayS3185WebFlashReleaseTests(unittest.TestCase):
    def test_composes_current_application_with_accepted_factory_prefix(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            base = root / "base.bin"
            application = root / "application.bin"
            output = root / "firmware.factory.bin"
            prefix = bytes([0xE9]) + b"F" * (MODULE.APPLICATION_OFFSET - 1)
            base.write_bytes(prefix + bytes([0xE9]) + b"OLD")
            application.write_bytes(bytes([0xE9]) + b"MOT-DISPLAY-1.85-0.5.1")

            MODULE.compose_factory_image(base, application, output)

            self.assertEqual(prefix, output.read_bytes()[:MODULE.APPLICATION_OFFSET])
            self.assertEqual(
                application.read_bytes(), output.read_bytes()[MODULE.APPLICATION_OFFSET:]
            )

    def test_manifest_is_full_install_and_bound_to_exact_s3_board(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            bootloader = bytes([0xE9]) + b"B" * 31
            partitions = b"P" * 0xC00
            application = bytes([0xE9]) + b"MOT-DISPLAY-1.85-0.4.1-PRE18" + b"A" * 63
            factory = bytearray(b"\xff" * (0x10000 + len(application)))
            factory[:len(bootloader)] = bootloader
            factory[0x8000:0x8000 + len(partitions)] = partitions
            factory[0x10000:] = application
            paths = {}
            for name, content in (
                ("firmware.factory.bin", factory), ("bootloader.bin", bootloader),
                ("partitions.bin", partitions), ("firmware.bin", application),
            ):
                paths[name] = root / name
                paths[name].write_bytes(content)
            manifest = MODULE.build_manifest(
                paths["firmware.factory.bin"], paths["bootloader.bin"],
                paths["partitions.bin"], paths["firmware.bin"],
                "MOT-DISPLAY-1.85-0.4.1-PRE18", "MOT-DISPLAY-1.85-0.4.1-PRE18",
            )
            self.assertEqual("waveshare-esp32-s3-touch-lcd-185c-v2", manifest["target"])
            self.assertEqual("ESP32-S3", manifest["chipFamily"])
            self.assertEqual("factory-install", manifest["installMode"])
            self.assertEqual(0, manifest["writePlan"][0]["offset"])
            self.assertFalse(manifest["factoryErase"])
            self.assertEqual(hashlib.sha256(factory).hexdigest(), manifest["artifact"]["sha256"])

    def test_rejects_wrong_embedded_version(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            bootloader = bytes([0xE9]) + b"B" * 31
            partitions = b"P" * 0xC00
            application = bytes([0xE9]) + b"WRONG"
            factory = bytearray(b"\xff" * (0x10000 + len(application)))
            factory[:len(bootloader)] = bootloader
            factory[0x8000:0x8000 + len(partitions)] = partitions
            factory[0x10000:] = application
            files = []
            for name, content in (
                ("firmware.factory.bin", factory), ("bootloader.bin", bootloader),
                ("partitions.bin", partitions), ("firmware.bin", application),
            ):
                path = root / name
                path.write_bytes(content)
                files.append(path)
            with self.assertRaisesRegex(ValueError, "version marker"):
                MODULE.build_manifest(*files, "PRE18", "MOT-DISPLAY-1.85-0.4.1-PRE18")


if __name__ == "__main__":
    unittest.main()
