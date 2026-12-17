"""Validate QVGA captures and export PNG files for Edge Impulse."""
import argparse
import io
import zipfile
from collections import Counter
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
from PIL import Image

BOX = (40, 0, 280, 240)
LABELS = ("rigid", "delicate", "empty", "other")


def crop96(photo, box=BOX):
    # Same pixel centres as sourcePixel in the offline sketch.
    return photo.crop(box).resize((96, 96), Image.Resampling.NEAREST)


def prepare(root, box=BOX):
    left, top, right, bottom = box
    if not (0 <= left < right <= 320 and 0 <= top < bottom <= 240
            and right-left == bottom-top):
        raise ValueError("Choose a square inside 320x240")
    if box != BOX:
        print("Custom crop requires changing the offline sketch and preview too.")
    seen = {}
    root.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=root) as tmp:
        for split in ("train", "test"):
            counts = Counter()
            with zipfile.ZipFile(Path(tmp)/f"{split}-96.zip", "w") as archive:
                for path in sorted((root/split).glob("*/*.jpg")):
                    label = path.parent.name
                    if label not in LABELS or not path.name.startswith(label+"."):
                        raise ValueError(f"Check label and filename in {path}")
                    with Image.open(path) as photo:
                        if photo.size != (320, 240) or photo.format != "JPEG":
                            raise ValueError(f"Expected QVGA JPEG in {path}")
                        sample = crop96(photo.convert("RGB"), box)
                    digest = sha256(sample.tobytes()).digest()
                    if digest in seen:
                        prev = seen[digest]
                        if prev.parent != path.parent:
                            raise ValueError(f"Duplicate across splits or labels: {prev} and {path}")
                        print("Skipped identical crop", path)
                        continue
                    seen[digest] = path
                    buf = io.BytesIO()
                    sample.save(buf, format="PNG")
                    archive.writestr(path.stem+".png", buf.getvalue())
                    counts[label] += 1
            print(split, {label: counts[label] for label in LABELS})
            if len(counts) != len(LABELS):
                raise ValueError(f"Missing classes in {split}. No archives updated.")
        for archive in Path(tmp).glob("*.zip"):
            archive.replace(root/archive.name)
    print("Updated train-96.zip and test-96.zip", box)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--crop", nargs=4, type=int, default=BOX)
    try:
        prepare(Path(__file__).resolve().parents[1]/"data", tuple(parser.parse_args().crop))
    except (ValueError, OSError) as error:
        raise SystemExit(f"STOP. Do not upload old archives. {error}")
