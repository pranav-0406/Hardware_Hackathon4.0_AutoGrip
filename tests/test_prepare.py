import io
import unittest
import zipfile
from contextlib import redirect_stdout
from pathlib import Path
from tempfile import TemporaryDirectory

from PIL import Image

from tools.PrepareImages import LABELS, SPLITS, crop96, prepare


def photo(path, seed):
    """Synthetic 320x240 JPEG whose model crop differs strongly per seed."""
    img = Image.new("RGB", (320, 240), (seed * 7 % 255, 40, 90))
    for k in range(seed % 5 + 1):
        for x in range(60 + k * 30, 90 + k * 30):
            for y in range(40 + seed % 7 * 10, 90 + seed % 7 * 10):
                img.putpixel((x, y), (255 - seed * 3 % 255, seed * 11 % 255, 200))
    path.parent.mkdir(parents=True, exist_ok=True)
    img.save(path, quality=95)


def build(root, per=2):
    n = 0
    for split in SPLITS:
        for label in LABELS:
            for i in range(per):
                n += 1
                photo(root / split / label / f"{label}.{n:04d}.jpg", n * 13)
    return n


class Dataset(unittest.TestCase):
    def test_mapping(self):
        im = Image.new("I", (320, 240))
        im.putdata(list(range(320 * 240)))
        crop = crop96(im)
        for y in range(96):
            for x in range(96):
                self.assertEqual(crop.getpixel((x, y)), ((y * 5 + 2) // 2) * 320 + 40 + (x * 5 + 2) // 2)

    def test_labels(self):
        self.assertEqual(LABELS, ("terminal_block", "solder_spool", "empty"))

    def run_prepare(self, root, **kw):
        with redirect_stdout(io.StringIO()) as out:
            try:
                prepare(root, **kw)
            finally:
                self.out = out.getvalue()

    def test_export_folders_and_zips(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            build(root)
            self.run_prepare(root)
            with zipfile.ZipFile(root / "test-96.zip") as archive:
                self.assertEqual(len(archive.namelist()), 6)
                self.assertTrue(all(n.split(".")[0] in LABELS for n in archive.namelist()))
                with archive.open(archive.namelist()[0]) as entry, Image.open(entry) as im:
                    self.assertEqual((im.size, im.mode), ((96, 96), "RGB"))
            self.assertEqual(len(list((root / "edge-impulse" / "train").glob("*.png"))), 6)
            self.assertTrue((root / "dataset_summary.json").is_file())
            self.assertTrue(list((root / "review").glob("contact_*.png")))
            self.assertIn(str(root / "edge-impulse" / "train"), self.out)

    def test_cross_split_duplicate_rejected(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            build(root)
            src = next((root / "train" / "solder_spool").glob("*.jpg"))
            (root / "test" / "solder_spool" / "solder_spool.copy.jpg").write_bytes(src.read_bytes())
            with self.assertRaisesRegex(ValueError, "identical model crop"):
                self.run_prepare(root)

    def test_same_folder_duplicate_skipped(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            build(root)
            src = next((root / "train" / "empty").glob("*.jpg"))
            (src.parent / "empty.dup.jpg").write_bytes(src.read_bytes())
            self.run_prepare(root)
            self.assertIn("Skipped identical", self.out)
            self.assertEqual(len(list((root / "edge-impulse" / "train").glob("empty.*"))), 2)

    def test_wrong_size_and_prefix_rejected(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            build(root)
            Image.new("RGB", (640, 480)).save(root / "train" / "empty" / "empty.big.jpg")
            with self.assertRaisesRegex(ValueError, "320x240"):
                self.run_prepare(root)
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            build(root)
            photo(root / "train" / "empty" / "wrongname.jpg", 99)
            with self.assertRaisesRegex(ValueError, "filename must start"):
                self.run_prepare(root)

    def test_missing_class_and_partial(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            build(root)
            for p in (root / "test" / "solder_spool").glob("*.jpg"):
                p.unlink()
            with self.assertRaisesRegex(ValueError, "Missing classes"):
                self.run_prepare(root)
            self.assertFalse((root / "train-96.zip").exists())
            self.run_prepare(root, allow_partial=True)
            self.assertTrue((root / "train-96.zip").exists())

    def test_legacy_folders_preserved_not_exported(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            build(root)
            old = root / "train" / "rigid" / "rigid.1.jpg"
            photo(old, 5)
            before = old.read_bytes()
            self.run_prepare(root)
            self.assertEqual(old.read_bytes(), before)
            self.assertIn("obsolete label", self.out)
            self.assertFalse(list((root / "edge-impulse" / "train").glob("rigid*")))

    def test_originals_untouched(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            build(root)
            files = {p: p.read_bytes() for p in root.glob("*/*/*.jpg")}
            self.run_prepare(root)
            self.assertEqual(files, {p: p.read_bytes() for p in root.glob("*/*/*.jpg")})


if __name__ == "__main__":
    unittest.main()
