"""Validate QVGA captures, review them and export Edge Impulse PNG files.

Reads  data/train/<label>/*.jpg and data/test/<label>/*.jpg (never modified).
Writes data/review/ (contact sheets), data/dataset_summary.json,
       data/edge-impulse/train|test/*.png and data/train-96.zip, data/test-96.zip.

Preprocessing is the ESP32 one: centre 240x240 of the 320x240 frame, nearest
neighbour to 96x96 RGB (same pixel centres as sourcePixel in the offline sketch).
"""
import argparse
import io
import json
import os
import shutil
import sys
import zipfile
from collections import Counter
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory

from PIL import Image, ImageDraw, ImageFilter, ImageStat

BOX = (40, 0, 280, 240)
LABELS = ("terminal_block", "solder_spool", "empty")
SPLITS = ("train", "test")
TARGETS = {"train": 80, "test": 20, "trial": 5}
LEGACY_LABELS = ("rigid", "delicate", "other")  # folders kept, never exported
NEAR_BITS = 3  # dHash Hamming distance (of 64) at or below this is "near-identical"


def crop96(photo, box=BOX):
    # Same pixel centres as sourcePixel in the offline sketch.
    return photo.crop(box).resize((96, 96), Image.Resampling.NEAREST)


def dhash(sample):
    """64-bit difference hash of a model crop, for near-duplicate detection."""
    small = sample.convert("L").resize((9, 8), Image.Resampling.BILINEAR)
    px = small.tobytes()
    bits = 0
    for y in range(8):
        for x in range(8):
            bits = (bits << 1) | (px[y * 9 + x] > px[y * 9 + x + 1])
    return bits


def hamming(a, b):
    return bin(a ^ b).count("1")


def quality_warnings(sample):
    """Soft checks on the 96x96 crop. Warnings only: an empty tray is legitimately flat."""
    grey = sample.convert("L")
    mean = ImageStat.Stat(grey).mean[0]
    spread = ImageStat.Stat(grey).stddev[0]
    edges = ImageStat.Stat(grey.filter(ImageFilter.FIND_EDGES)).var[0]
    out = []
    if mean < 25:
        out.append("very dark")
    if mean > 230:
        out.append("overexposed")
    if spread < 6:
        out.append("almost no contrast")
    if edges < 4:
        out.append("very soft or featureless")
    return out


def scan(root, splits=SPLITS, box=BOX):
    """Read every labelled JPEG. Returns (records, problems, warnings, legacy)."""
    records, problems, warnings, legacy = [], [], [], {}
    for split in splits:
        for label_dir in sorted(p for p in (root / split).glob("*") if p.is_dir()):
            label = label_dir.name
            if label.startswith("_"):
                continue
            if label not in LABELS:
                n = sum(1 for _ in label_dir.glob("*.*"))
                if n:
                    legacy[f"{split}/{label}"] = n
                continue
            for path in sorted(label_dir.iterdir()):
                if path.suffix.lower() != ".jpg":
                    if path.is_file():
                        warnings.append(f"ignored non-JPEG file {path}")
                    continue
                if not path.name.startswith(label + "."):
                    problems.append(f"filename must start with '{label}.': {path}")
                    continue
                try:
                    with Image.open(path) as photo:
                        if photo.format != "JPEG" or photo.size != (320, 240):
                            problems.append(f"expected 320x240 JPEG, got {photo.format} {photo.size}: {path}")
                            continue
                        sample = crop96(photo.convert("RGB"), box)
                except OSError as error:
                    problems.append(f"unreadable image {path}: {error}")
                    continue
                for note in quality_warnings(sample):
                    warnings.append(f"{note}: {path}")
                records.append({"path": path, "split": split, "label": label, "sample": sample,
                                "digest": sha256(sample.tobytes()).digest(), "dhash": dhash(sample)})
    return records, problems, warnings, legacy


def find_duplicates(records):
    """Exact crop duplicates and near-duplicates. Returns (errors, skips, near_warnings)."""
    errors, skips, near = [], set(), []
    seen = {}
    for rec in records:
        prev = seen.get(rec["digest"])
        if prev is None:
            seen[rec["digest"]] = rec
        elif prev["path"].parent != rec["path"].parent:
            errors.append(f"identical model crop across splits or labels: {prev['path']} and {rec['path']}")
        else:
            skips.add(rec["path"])
    kept = [r for r in records if r["path"] not in skips]
    for i, a in enumerate(kept):
        for b in kept[i + 1:]:
            if a["digest"] != b["digest"] and hamming(a["dhash"], b["dhash"]) <= NEAR_BITS:
                if a["split"] != b["split"]:
                    near.append(f"near-identical across train/test (leakage risk): {a['path'].name} ~ {b['path'].name}")
                elif a["label"] != b["label"]:
                    near.append(f"near-identical across labels: {a['path'].name} ~ {b['path'].name}")
    return errors, skips, near


def summarise(records, skips):
    table = {s: {l: 0 for l in LABELS} for s in SPLITS}
    for rec in records:
        if rec["path"] not in skips:
            table[rec["split"]][rec["label"]] += 1
    return table


def contact_sheet(records, title, cell=96, cols=10, scale=1):
    rows = max(1, -(-len(records) // cols))
    top = 18
    sheet = Image.new("RGB", (cols * cell * scale, rows * cell * scale + top), (30, 30, 30))
    ImageDraw.Draw(sheet).text((4, 3), f"{title}  ({len(records)} images, exact 96x96 model input)", fill=(255, 255, 255))
    for i, rec in enumerate(records):
        tile = rec["sample"].resize((cell * scale,) * 2, Image.Resampling.NEAREST)
        sheet.paste(tile, ((i % cols) * cell * scale, top + (i // cols) * cell * scale))
    return sheet


def write_reviews(root, records, skips, table, near, warnings, legacy):
    review = root / "review"
    review.mkdir(parents=True, exist_ok=True)
    made = []
    for split in SPLITS:
        for label in LABELS:
            group = [r for r in records if r["split"] == split and r["label"] == label and r["path"] not in skips]
            if group:
                out = review / f"contact_{split}_{label}.png"
                contact_sheet(group, f"{split}/{label}").save(out)
                made.append(out)
    summary = {"targets": TARGETS, "counts": table,
               "legacy_folders_untouched": legacy,
               "near_duplicate_warnings": near, "quality_warnings": warnings}
    (root / "dataset_summary.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    return made


def print_summary(table):
    print(f"\n{'':16}" + "".join(f"{s:>14}" for s in SPLITS))
    for label in LABELS:
        cells = "".join(f"{table[s][label]:>7}/{TARGETS[s]:<6}" for s in SPLITS)
        print(f"{label:16}{cells}")
    print(f"{'total':16}" + "".join(f"{sum(table[s].values()):>7}/{TARGETS[s] * len(LABELS):<6}" for s in SPLITS))


def prepare(root, box=BOX, allow_partial=False, open_review=False):
    left, top, right, bottom = box
    if not (0 <= left < right <= 320 and 0 <= top < bottom <= 240
            and right - left == bottom - top):
        raise ValueError("Choose a square inside 320x240")
    if box != BOX:
        print("Custom crop requires changing the offline sketch and preview too.")
    root.mkdir(parents=True, exist_ok=True)
    records, problems, warnings, legacy = scan(root, box=box)
    errors, skips, near = find_duplicates(records)
    table = summarise(records, skips)
    print_summary(table)
    for key, n in legacy.items():
        print(f"NOTE data/{key} holds {n} files under an obsolete label. Left untouched and not exported.")
    for path in sorted(skips):
        print("Skipped identical crop", path)
    for line in near + warnings:
        print("WARNING", line)
    made = write_reviews(root, records, skips, table, near, warnings, legacy)
    print(f"\nContact sheets: {root / 'review'} ({len(made)} files)")
    if open_review and made and hasattr(os, "startfile"):
        os.startfile(root / "review")  # noqa: S606 - opens a local folder
    if problems or errors:
        raise ValueError("\n  ".join(["Fix these before uploading:"] + problems + errors))
    missing = [f"{s}/{l}" for s in SPLITS for l in LABELS if table[s][l] == 0]
    if missing and not allow_partial:
        raise ValueError("Missing classes: " + ", ".join(missing) + ". No archives updated. "
                         "Use --allow-partial for an interim export.")
    out_root = root / "edge-impulse"
    with TemporaryDirectory(dir=root) as tmp:
        staged = Path(tmp)
        for split in SPLITS:
            (staged / split).mkdir()
            with zipfile.ZipFile(staged / f"{split}-96.zip", "w", zipfile.ZIP_DEFLATED) as archive:
                for rec in records:
                    if rec["split"] != split or rec["path"] in skips:
                        continue
                    buf = io.BytesIO()
                    rec["sample"].save(buf, format="PNG")
                    name = rec["path"].stem + ".png"
                    archive.writestr(name, buf.getvalue())
                    (staged / split / name).write_bytes(buf.getvalue())
        out_root.mkdir(exist_ok=True)
        for split in SPLITS:
            target = out_root / split
            if target.exists():
                shutil.rmtree(target)  # generated PNGs only, never the JPEG photos
            (staged / split).replace(target)
            (staged / f"{split}-96.zip").replace(root / f"{split}-96.zip")
    print("\nUpload-ready folders (extracted PNGs):")
    for split in SPLITS:
        print(f"  {out_root / split}")
    print("Zip archives:")
    for split in SPLITS:
        print(f"  {root / (split + '-96.zip')}")
    print("Crop", box)
    return table


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--crop", nargs=4, type=int, default=BOX)
    parser.add_argument("--allow-partial", action="store_true", help="export even if a class is missing")
    parser.add_argument("--open", action="store_true", help="open the contact sheet folder")
    args = parser.parse_args()
    try:
        prepare(Path(__file__).resolve().parents[1] / "data", tuple(args.crop), args.allow_partial, args.open)
    except (ValueError, OSError) as error:
        raise SystemExit(f"STOP. Do not upload old archives. {error}")
