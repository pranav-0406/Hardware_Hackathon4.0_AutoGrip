import unittest
import zipfile
from pathlib import Path
from tempfile import TemporaryDirectory
from PIL import Image
from tools.PrepareImages import prepare, crop96, LABELS


class Dataset(unittest.TestCase):
    def test_mapping(self):
        im = Image.new("I", (320, 240))
        im.putdata(list(range(320*240)))
        crop = crop96(im)
        for y in range(96):
            for x in range(96):
                self.assertEqual(crop.getpixel((x,y)), ((y*5+2)//2)*320+40+(x*5+2)//2)

    def test_export_and_leakage(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            for i, split in enumerate(("train","test")):
                for j, label in enumerate(LABELS):
                    folder = root/split/label
                    folder.mkdir(parents=True)
                    Image.new("RGB",(320,240),(i*100,j*50,0)).save(folder/f"{label}.1.jpg")
            prepare(root)
            with zipfile.ZipFile(root/"test-96.zip") as archive:
                self.assertEqual(len(archive.namelist()),4)
                with archive.open("empty.1.png") as entry, Image.open(entry) as photo:
                    self.assertEqual(photo.size,(96,96))
                    self.assertEqual(photo.mode,"RGB")
            (root/"test/rigid/rigid.2.jpg").write_bytes((root/"train/rigid/rigid.1.jpg").read_bytes())
            with self.assertRaisesRegex(ValueError,"Duplicate"):
                prepare(root)
