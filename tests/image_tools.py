"""Run the bundled Image Tools action against disposable still images."""
import json
import os
import struct
import subprocess
import tempfile
import unittest
import zlib
from pathlib import Path

from PIL import Image, PngImagePlugin

PROGRAM = Path(__file__).resolve().parents[1] / "plugins/bundled/image-tools.py"


class ImageTools(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.base = Path(folder.name)
        self.name = "-test 01 & ✓.png"
        self.source = self.base / self.name
        metadata = PngImagePlugin.PngInfo()
        metadata.add_text("Creator", "Example")
        image = Image.new("RGBA", (200, 100), (0, 0, 0, 0))
        image.paste("red", box=(100, 0, 200, 100))
        image.save(self.source, pnginfo=metadata)
        self.original = self.source.read_bytes()

    def tearDown(self):
        self.assertEqual(self.source.read_bytes(), self.original)

    def invoke(self, command, names=None, fail=False, **options):
        payload = dict(version=1, directory=str(self.base), command=command,
                       selection=[self.name] if names is None else names, inputs=options)
        result = subprocess.run([PROGRAM], text=True, capture_output=True,
                                input=json.dumps(payload), timeout=10)
        if fail:
            self.assertNotEqual(result.returncode, 0)
            self.assertTrue(result.stderr.strip())
            self.assertNotIn("Traceback", result.stderr)
            return result.stderr
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertFalse(result.stderr)
        self.assertTrue(result.stdout.startswith("Created "))
        return result.stdout.strip()

    def test_manifest_defaults(self):
        manifest = json.loads(PROGRAM.with_suffix(".py.json").read_text())
        self.assertEqual({c["id"] for c in manifest["commands"]}, {"convert", "compress", "strip", "resize"})
        for cmd in manifest["commands"]:
            self.assertEqual(cmd["when"], "files")
            self.assertEqual(cmd["result"], "refresh")
            self.assertIn("png", cmd["extensions"])
            self.invoke(cmd["id"], **{i["id"]: i["default"] for i in cmd.get("inputs", [])})

    def test_batch_resize_and_collisions(self):
        nested = self.base / "sub"
        nested.mkdir()
        Image.new("RGB", (11, 14), "blue").save(nested / "tiny.jpg")
        (self.base / f"{self.source.stem}-resized.png").symlink_to(self.source)
        existing = self.base / f"{self.source.stem}-resized (2).png"
        existing.write_bytes(b"keep")
        self.assertEqual(self.invoke("resize", [self.name, "sub/tiny.jpg"], edge=80), "Created 2 image copies")
        self.assertEqual(existing.read_bytes(), b"keep")
        with Image.open(self.base / f"{self.source.stem}-resized (3).png") as pic:
            self.assertEqual(pic.size, (80, 40))
            self.assertEqual(pic.getpixel((5, 5))[3], 0)
        with Image.open(nested / "tiny-resized.jpg") as pic:
            self.assertEqual(pic.size, (11, 14))

    def test_orientation_and_stripping(self):
        tags = Image.Exif()
        tags[274] = 6
        tags[270] = "Private description"
        Image.new("RGB", (30, 60), "red").save(self.base / "camera.jpg", exif=tags)
        self.invoke("strip", ["camera.jpg", self.name])
        with Image.open(self.base / "camera-clean.jpg") as pic:
            self.assertEqual(pic.size, (60, 30))
            self.assertFalse(pic.getexif())
        with Image.open(self.base / f"{self.source.stem}-clean.png") as pic:
            self.assertNotIn("Creator", pic.info)
            self.assertEqual(pic.getpixel((0, 0))[3], 0)

    def test_formats_and_quality(self):
        self.invoke("convert", format="JPEG")
        with Image.open(self.base / f"{self.source.stem}-converted.jpg") as pic:
            self.assertEqual(pic.format, "JPEG")
            self.assertEqual(pic.getpixel((10, 10)), (255, 255, 255))
        self.invoke("convert", format="WebP")
        with Image.open(self.base / f"{self.source.stem}-converted.webp") as pic:
            self.assertEqual(pic.getpixel((10, 10))[3], 0)
        Image.effect_noise((350, 350), 40).save(self.base / "noise.png")
        self.invoke("compress", ["noise.png", self.name], quality=20)
        self.invoke("compress", ["noise.png"], quality=95)
        low = self.base / "noise-compressed.webp"
        self.assertLess(low.stat().st_size, (self.base / "noise-compressed (2).webp").stat().st_size)
        self.assertLess(low.stat().st_size, (self.base / "noise.png").stat().st_size)
        with Image.open(self.base / f"{self.source.stem}-compressed.webp") as pic:
            self.assertEqual(pic.getpixel((0, 0))[3], 0)

    def test_unsupported_or_oversize(self):
        one = Image.new("RGB", (20, 20), "red")
        two = Image.new("RGB", (20, 20), "blue")
        one.save(self.base / "animated.gif", save_all=True, append_images=[two])
        self.assertIn("single-frame", self.invoke("convert", ["animated.gif"], fail=True))
        (self.base / "broken.png").write_bytes(b"bad image")
        self.invoke("convert", ["broken.png"], fail=True)
        # Give the tiny PNG a valid header declaring an oversized image.
        data = bytearray(self.original)
        data[16:24] = struct.pack(">II", 8192, 6000)
        data[29:33] = struct.pack(">I", zlib.crc32(data[12:29]))
        (self.base / "large.png").write_bytes(data)
        self.assertIn("40 MP", self.invoke("convert", ["large.png"], fail=True))
        self.assertFalse(list(self.base.glob("*-converted.*")))

    def test_invalid_input_and_links(self):
        (self.base / "shortcut.png").symlink_to(self.source)
        (self.base / "shortcut").symlink_to(self.base)
        os.mkfifo(self.base / "pipe.png")
        for name in ("shortcut.png", "shortcut/" + self.name, "pipe.png", "../" + self.name, str(self.source)):
            self.invoke("resize", [name], fail=True)
        self.invoke("strip", [], fail=True)
        self.invoke("resize", edge=0, fail=True)
        self.invoke("compress", quality=True, fail=True)
        self.invoke("convert", format="GIF", fail=True)
        self.assertFalse(list(self.base.glob("*-resized.*")))


if __name__ == "__main__":
    unittest.main()
