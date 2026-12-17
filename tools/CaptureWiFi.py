from pathlib import Path
from urllib.request import urlopen
from datetime import datetime
from ipaddress import IPv4Address
from io import BytesIO
from PIL import Image
from PrepareImages import crop96

root = Path(__file__).resolve().parents[1] / "data"
# A local shortcut may provide a default without publishing a network address.
shortcut = root.parent / "Open Camera.url"
default = ""
if shortcut.is_file():
    from urllib.parse import urlsplit
    for line in shortcut.read_text(encoding="utf-8-sig", errors="replace").splitlines():
        if line.startswith("URL="):
            default = urlsplit(line[4:]).hostname or ""
try:
    host = IPv4Address(input(f"Camera IP [{default}]: " if default else "Camera IP: ").strip() or default)
except ValueError:
    raise SystemExit("Enter the camera IPv4 address without http://.")
label = input("Label (empty, rigid, delicate, other): ").strip().lower()
split = input("Split (train or test): ").strip().lower()
if label not in ("empty","rigid","delicate","other") or split not in ("train","test"):
    raise SystemExit("Unknown label or split. Reopen to try again.")
folder = root / split / label
folder.mkdir(exist_ok=True, parents=True)
print("Stop the browser stream first. Saving to",folder)
preview = root / "preview.png"
print("Inspect the first crop in", preview, "before continuing.")
first = True
while input("Reposition object, Enter to capture, q to quit: ").strip().lower() != "q":
    try:
        # Flush stale frames after moving the part.
        for _ in range(3):
            with urlopen(f"http://{host}/capture", timeout=8) as response:
                data = response.read(2000000)
        with Image.open(BytesIO(data)) as photo:
            if photo.format != "JPEG" or photo.size != (320,240):
                print("Set the camera to QVGA (320x240) JPEG and try again.")
                continue
            photo.load()
            crop96(photo.convert("RGB")).save(preview)
        if first:
            if input("Check preview.png. Correct crop and label? [y/N] ").strip().lower() != "y":
                continue
            first = False
        path = folder / f"{label}.{datetime.now():%Y%m%d-%H%M%S-%f}.jpg"
        with path.open("xb") as output:
            output.write(data)
        print("Saved", path.name)
    except (OSError, ValueError) as error:
        print("Capture failed.", error, "Check the camera IP, stream and Wi-Fi.")
