"""AutoGrip PS01 photo collector for the ESP32-CAM (Wi-Fi, http://<ip>/capture).

Saves untouched 320x240 JPEGs to data/<train|test|trial>/<label>/ using
label-prefixed names that Edge Impulse can read. Nothing is ever deleted;
"Undo last" moves the file to data/_rejected/.
Close any browser tab streaming from the camera first.
"""
import hashlib
import os
import queue
import threading
import time
from datetime import datetime
from io import BytesIO
from ipaddress import IPv4Address
from pathlib import Path
from urllib.error import URLError
from urllib.parse import urlsplit
from urllib.request import urlopen

from PIL import Image, ImageDraw

from PrepareImages import BOX, LABELS, TARGETS, crop96, dhash, hamming, NEAR_BITS

SPLITS = ("trial", "train", "test")
MAX_FRAME = 500_000
FLUSH_FRAMES = 3  # the camera buffers frames; the last of three is current
HINTS = {
    "terminal_block": "Exactly ONE green 2-position terminal block, alone on the platform. "
                      "Vary position, rotation and light; use the real fixture area.",
    "solder_spool": "Exactly ONE solder wire spool, alone. Vary position, rotation (lying and standing "
                    "as it will be presented) and light.",
    "empty": "Nothing on the platform. Vary the light and add or remove only background shadows.",
}


class CameraError(Exception):
    pass


def validate_jpeg(data):
    """Return a loaded PIL image or raise CameraError. Checks markers, format and size."""
    if not data or len(data) < 1000 or len(data) > MAX_FRAME:
        raise CameraError(f"Bad frame length ({len(data) if data else 0} bytes)")
    if data[:2] != b"\xff\xd8" or data[-2:] != b"\xff\xd9":
        raise CameraError("Incomplete JPEG (missing start or end marker)")
    try:
        with Image.open(BytesIO(data)) as photo:
            photo.load()
            if photo.format != "JPEG":
                raise CameraError(f"Camera sent {photo.format}, not JPEG")
            if photo.size != (320, 240):
                raise CameraError(f"Camera sent {photo.size[0]}x{photo.size[1]}. Set QVGA (320x240) JPEG.")
            return photo.convert("RGB")
    except CameraError:
        raise
    except Exception as error:  # truncated or corrupt data
        raise CameraError(f"Corrupt JPEG: {error}") from error


class Camera:
    def __init__(self, host, port=80, timeout=8):
        self.url = f"http://{host}" + ("" if port == 80 else f":{port}") + "/capture"
        self.timeout = timeout

    def fetch(self):
        try:
            with urlopen(self.url, timeout=self.timeout) as response:
                data = response.read(MAX_FRAME + 1)
                declared = response.headers.get("Content-Length")
        except (OSError, URLError, ValueError) as error:
            raise CameraError(f"No answer from camera ({error})") from error
        if declared and declared.isdigit() and int(declared) != len(data):
            raise CameraError("Frame cut short in transfer")
        validate_jpeg(data)
        return data

    def fetch_fresh(self):
        data = None
        for _ in range(FLUSH_FRAMES):
            data = self.fetch()
        return data


class Collector:
    """Disk side of collection: unique names, duplicate rejection, counts. No GUI."""

    def __init__(self, root):
        self.root = Path(root)
        self.index = []  # dicts: digest, dhash, split, label, name
        self.last = None
        for split in SPLITS:
            for label in LABELS:
                (self.root / split / label).mkdir(parents=True, exist_ok=True)
                for path in sorted((self.root / split / label).glob("*.jpg")):
                    try:
                        with Image.open(path) as photo:
                            sample = crop96(photo.convert("RGB"))
                    except OSError:
                        continue
                    self.index.append(self._entry(sample, split, label, path))

    @staticmethod
    def _entry(sample, split, label, path):
        return {"digest": hashlib.sha256(sample.tobytes()).digest(), "dhash": dhash(sample),
                "split": split, "label": label, "path": path}

    def counts(self):
        return {s: {l: sum(1 for _ in (self.root / s / l).glob("*.jpg")) for l in LABELS} for s in SPLITS}

    def save(self, data, label, split):
        """Returns ("saved", path, warnings) or ("duplicate", message, [])."""
        if label not in LABELS or split not in SPLITS:
            raise ValueError("Unknown label or split")
        photo = validate_jpeg(data)
        sample = crop96(photo)
        entry = self._entry(sample, split, label, None)
        for old in self.index:
            if old["digest"] == entry["digest"]:
                return "duplicate", f"Identical to {old['split']}/{old['label']}/{old['path'].name}. Not saved.", []
        warnings = []
        for old in self.index:
            if hamming(old["dhash"], entry["dhash"]) <= NEAR_BITS:
                where = "other split (leakage risk)" if old["split"] != split else "same split"
                if old["label"] != label:
                    where = f"label {old['label']}"
                warnings.append(f"Looks almost the same as {old['path'].name} ({where}). Move or change the scene.")
                break
        folder = self.root / split / label
        stamp = f"{datetime.now():%Y%m%d-%H%M%S-%f}"
        path = folder / f"{label}.{stamp}.jpg"
        n = 1
        while path.exists():
            path = folder / f"{label}.{stamp}-{n}.jpg"
            n += 1
        part = path.with_suffix(".part")
        part.write_bytes(data)
        os.replace(part, path)
        entry["path"] = path
        self.index.append(entry)
        self.last = entry
        return "saved", path, warnings

    def undo_last(self):
        entry = self.last
        if not entry or not entry["path"].exists():
            return None
        dest = self.root / "_rejected" / entry["split"] / entry["label"]
        dest.mkdir(parents=True, exist_ok=True)
        target = dest / entry["path"].name
        os.replace(entry["path"], target)
        self.index.remove(entry)
        self.last = None
        return target


def default_host(project_root):
    shortcut = project_root / "Open Camera.url"
    if shortcut.is_file():
        for line in shortcut.read_text(encoding="utf-8-sig", errors="replace").splitlines():
            if line.startswith("URL="):
                return urlsplit(line[4:]).hostname or ""
    return ""


class Worker(threading.Thread):
    """Owns the camera and the Collector. GUI talks to it through queues."""

    def __init__(self, collector, camera_factory=Camera):
        super().__init__(daemon=True)
        self.collector, self.factory = collector, camera_factory
        self.cmds, self.out = queue.Queue(), queue.Queue()
        self.stop_event = threading.Event()
        self.camera = None
        self.fails = 0

    def run(self):
        while not self.stop_event.is_set():
            try:
                cmd = self.cmds.get(timeout=0.05)
            except queue.Empty:
                cmd = None
            try:
                if cmd and cmd[0] == "connect":
                    camera = self.factory(cmd[1])
                    self.out.put(("frame", camera.fetch()))
                    self.camera, self.fails = camera, 0
                    self.out.put(("connected", cmd[1]))
                elif cmd and cmd[0] == "capture" and self.camera:
                    self._capture(cmd[1], cmd[2])
                elif cmd and cmd[0] == "undo":
                    self.out.put(("undone", self.collector.undo_last(), self.collector.counts()))
                elif self.camera:
                    self.out.put(("frame", self.camera.fetch()))
                    if self.fails:
                        self.fails = 0
                        self.out.put(("connected", None))
                    time.sleep(0.12)
            except CameraError as error:
                if cmd and cmd[0] == "connect":
                    self.out.put(("connect_failed", str(error)))
                    continue
                self.fails += 1
                self.out.put(("camera_error", str(error), self.fails, cmd[0] if cmd else "preview"))
                self.stop_event.wait(min(5.0, 0.5 * self.fails))

    def _capture(self, label, split):
        data = self.camera.fetch_fresh()
        status, info, warnings = self.collector.save(data, label, split)
        self.out.put(("saved" if status == "saved" else "duplicate", info, warnings, self.collector.counts()))
        self.out.put(("frame", data))

    def close(self):
        self.stop_event.set()
        self.join(timeout=10)


def run_gui(project_root, camera_factory=Camera):
    import tkinter as tk
    from tkinter import ttk, messagebox
    from PIL import ImageTk

    data_root = project_root / "data"
    collector = Collector(data_root)
    worker = Worker(collector, camera_factory)
    worker.start()

    win = tk.Tk()
    win.title("AutoGrip PS01 photo collector")
    state = {"connected": False, "auto": False, "paused": False, "due": 0.0, "left": 0.0,
             "pending": False, "countdown_due": None, "since_ok": time.time()}

    host_var = tk.StringVar(value=default_host(project_root))
    label_var = tk.StringVar(value=LABELS[0])
    split_var = tk.StringVar(value="trial")
    interval_var = tk.IntVar(value=3)
    manual_delay_var = tk.IntVar(value=2)
    status_var = tk.StringVar(value="Enter the camera IP and press Connect.")
    count_var = tk.StringVar()
    timer_var = tk.StringVar(value="")
    hint_var = tk.StringVar()

    frm = ttk.Frame(win, padding=8)
    frm.grid(sticky="nsew")
    ctl = ttk.Frame(frm)
    ctl.grid(row=0, column=0, sticky="n", padx=(0, 10))
    ttk.Label(ctl, text="1. Camera IP").grid(sticky="w")
    ttk.Entry(ctl, textvariable=host_var, width=18).grid(sticky="we")
    connect_btn = ttk.Button(ctl, text="Connect / check camera")
    connect_btn.grid(sticky="we", pady=2)
    ttk.Label(ctl, text="2. Class").grid(sticky="w", pady=(8, 0))
    label_box = ttk.Combobox(ctl, textvariable=label_var, values=LABELS, state="readonly")
    label_box.grid(sticky="we")
    ttk.Label(ctl, textvariable=hint_var, wraplength=230, foreground="#444").grid(sticky="w")
    ttk.Label(ctl, text="3. Set (trial = first 5 per class)").grid(sticky="w", pady=(8, 0))
    split_box = ttk.Combobox(ctl, textvariable=split_var, values=SPLITS, state="readonly")
    split_box.grid(sticky="we")
    ttk.Label(ctl, text="Manual countdown (s)").grid(sticky="w", pady=(8, 0))
    ttk.Spinbox(ctl, from_=0, to=10, textvariable=manual_delay_var, width=5).grid(sticky="w")
    manual_btn = ttk.Button(ctl, text="Capture one photo (Space)")
    manual_btn.grid(sticky="we", pady=2)
    ttk.Label(ctl, text="Auto interval (s, 1-30)").grid(sticky="w", pady=(8, 0))
    ttk.Spinbox(ctl, from_=1, to=30, textvariable=interval_var, width=5).grid(sticky="w")
    auto_btn = ttk.Button(ctl, text="Start auto capture")
    auto_btn.grid(sticky="we", pady=2)
    pause_btn = ttk.Button(ctl, text="Pause", state="disabled")
    pause_btn.grid(sticky="we")
    stop_btn = ttk.Button(ctl, text="Stop collection", state="disabled")
    stop_btn.grid(sticky="we", pady=2)
    undo_btn = ttk.Button(ctl, text="Undo last photo (moves to data/_rejected)")
    undo_btn.grid(sticky="we", pady=(8, 0))
    ttk.Label(ctl, textvariable=timer_var, font=("Segoe UI", 16, "bold")).grid(sticky="w", pady=(8, 0))

    view = ttk.Frame(frm)
    view.grid(row=0, column=1, sticky="n")
    ttk.Label(view, text="Camera 320x240 (box = area the model sees)").grid(row=0, column=0, sticky="w")
    ttk.Label(view, text="Exact 96x96 model input (shown 3x)").grid(row=0, column=1, sticky="w", padx=10)
    orig_lbl = ttk.Label(view)
    orig_lbl.grid(row=1, column=0)
    model_lbl = ttk.Label(view)
    model_lbl.grid(row=1, column=1, padx=10, sticky="n")
    ttk.Label(view, textvariable=count_var, font=("Consolas", 10), justify="left").grid(row=2, column=0, columnspan=2, sticky="w", pady=6)
    log = tk.Text(view, height=9, width=100, state="disabled")
    log.grid(row=3, column=0, columnspan=2)
    ttk.Label(frm, textvariable=status_var, foreground="#064").grid(row=1, column=0, columnspan=2, sticky="w", pady=(6, 0))

    photos = {}

    def say(text):
        log.configure(state="normal")
        log.insert("end", f"{datetime.now():%H:%M:%S}  {text}\n")
        log.see("end")
        log.configure(state="disabled")

    def show_frame(data):
        try:
            with Image.open(BytesIO(data)) as raw:
                raw.load()
                frame = raw.convert("RGB")
        except OSError:
            return
        big = frame.resize((480, 360), Image.Resampling.BILINEAR)
        draw = ImageDraw.Draw(big)
        l, t, r, b = (v * 1.5 for v in BOX)
        draw.rectangle((l, t, r - 1, b - 1), outline=(255, 200, 0), width=2)
        photos["orig"] = ImageTk.PhotoImage(big)
        photos["model"] = ImageTk.PhotoImage(crop96(frame).resize((288, 288), Image.Resampling.NEAREST))
        orig_lbl.configure(image=photos["orig"])
        model_lbl.configure(image=photos["model"])

    def refresh_counts(counts=None):
        counts = counts or collector.counts()
        lines = [f"{'':16}{'trial':>9}{'train':>9}{'test':>9}"]
        for label in LABELS:
            cells = "".join(f"{counts[s][label]:>4}/{TARGETS[s]:<4}" for s in ("trial", "train", "test"))
            mark = " <" if label == label_var.get() else ""
            lines.append(f"{label:16}{cells}{mark}")
        total = sum(sum(counts[s].values()) for s in ("train", "test"))
        lines.append(f"{'train+test total':16}{total}/{(TARGETS['train'] + TARGETS['test']) * len(LABELS)}")
        count_var.set("\n".join(lines))

    def target_reached():
        return collector.counts()[split_var.get()][label_var.get()] >= TARGETS[split_var.get()]

    def set_buttons():
        ok = state["connected"]
        for b in (manual_btn, auto_btn):
            b.configure(state="normal" if ok else "disabled")
        active = state["auto"]
        pause_btn.configure(state="normal" if active else "disabled",
                            text="Resume" if state["paused"] else "Pause")
        stop_btn.configure(state="normal" if (active or state["countdown_due"]) else "disabled")
        auto_btn.configure(state="disabled" if active or not ok else "normal")

    def interval():
        try:
            return max(1, min(30, int(interval_var.get())))
        except (tk.TclError, ValueError):
            return 3

    def send_capture():
        state["pending"] = True
        worker.cmds.put(("capture", label_var.get(), split_var.get()))

    def stop_all(message=None):
        state.update(auto=False, paused=False, countdown_due=None)
        timer_var.set("")
        set_buttons()
        if message:
            say(message)

    def connect():
        try:
            host = str(IPv4Address(host_var.get().strip()))
        except ValueError:
            messagebox.showerror("Camera IP", "Enter the camera IPv4 address without http://")
            return
        status_var.set("Connecting... (close browser camera tabs first)")
        worker.cmds.put(("connect", host))

    def manual():
        if state["pending"] or state["countdown_due"]:
            return
        delay = max(0, min(10, int(manual_delay_var.get() or 0)))
        if delay == 0:
            send_capture()
        else:
            state["countdown_due"] = time.time() + delay
            set_buttons()

    def start_auto():
        if target_reached():
            say(f"{split_var.get()}/{label_var.get()} already has its target. Switch class or set.")
            return
        state.update(auto=True, paused=False, due=time.time() + interval())
        say(f"Auto capture every {interval()} s. Reposition the object during the countdown.")
        set_buttons()

    def toggle_pause():
        if state["paused"]:
            state.update(paused=False, due=time.time() + state["left"])
        else:
            state.update(paused=True, left=max(0.5, state["due"] - time.time()))
            timer_var.set("Paused")
        set_buttons()

    def on_selection_change(_event=None):
        hint_var.set(HINTS[label_var.get()])
        refresh_counts()
        if state["auto"] and not state["paused"]:
            toggle_pause()
            say("Class or set changed: auto capture paused. Press Resume when the scene is ready.")

    def undo():
        worker.cmds.put(("undo",))

    def tick():
        now = time.time()
        if state["countdown_due"]:
            left = state["countdown_due"] - now
            if left <= 0:
                state["countdown_due"] = None
                timer_var.set("")
                send_capture()
                set_buttons()
            else:
                timer_var.set(f"Photo in {left:.1f} s")
        elif state["auto"] and not state["paused"] and not state["pending"]:
            left = state["due"] - now
            if not state["connected"]:
                timer_var.set("Camera lost - waiting")
                state["due"] = now + 1
            elif left <= 0:
                timer_var.set("Capturing...")
                send_capture()
            else:
                timer_var.set(f"Next photo {left:.1f} s")
        win.after(100, tick)

    def pump():
        try:
            while True:
                msg = worker.out.get_nowait()
                kind = msg[0]
                if kind == "frame":
                    show_frame(msg[1])
                elif kind == "connected":
                    state["connected"] = True
                    status_var.set("Camera connected: 320x240 JPEG OK.")
                    if msg[1]:
                        say("Camera connected and image format verified.")
                    else:
                        say("Camera is back.")
                    set_buttons()
                elif kind == "connect_failed":
                    state["connected"] = False
                    status_var.set(f"Not connected: {msg[1]}")
                    say(f"Connect failed: {msg[1]}")
                    set_buttons()
                elif kind == "camera_error":
                    state["connected"] = False
                    state["pending"] = False
                    status_var.set(f"Camera problem ({msg[1]}). Retrying automatically.")
                    if msg[2] in (1, 5) or msg[3] == "capture":
                        say(f"Camera problem: {msg[1]} (retry {msg[2]})")
                    set_buttons()
                elif kind in ("saved", "duplicate"):
                    state["pending"] = False
                    refresh_counts(msg[3])
                    if kind == "saved":
                        say(f"Saved {Path(msg[1]).parent.parent.name}/{Path(msg[1]).parent.name}/{Path(msg[1]).name}")
                        for warning in msg[2]:
                            say("WARNING " + warning)
                    else:
                        say("DUPLICATE " + msg[1])
                    if state["auto"]:
                        if target_reached():
                            stop_all(f"Target reached for {split_var.get()}/{label_var.get()}. Auto capture stopped.")
                        else:
                            state["due"] = time.time() + interval()
                elif kind == "undone":
                    refresh_counts(msg[2])
                    say(f"Moved last photo to {msg[1]}" if msg[1] else "Nothing to undo.")
        except queue.Empty:
            pass
        win.after(60, pump)

    def on_close():
        stop_all()
        status_var.set("Stopping safely...")
        win.update_idletasks()
        worker.close()
        win.destroy()

    connect_btn.configure(command=connect)
    manual_btn.configure(command=manual)
    auto_btn.configure(command=start_auto)
    pause_btn.configure(command=toggle_pause)
    stop_btn.configure(command=lambda: stop_all("Collection stopped. All saved photos are safe."))
    undo_btn.configure(command=undo)
    label_box.bind("<<ComboboxSelected>>", on_selection_change)
    split_box.bind("<<ComboboxSelected>>", on_selection_change)
    win.bind("<space>", lambda e: manual() if state["connected"] and e.widget.winfo_class() not in ("TEntry", "TSpinbox") else None)
    win.protocol("WM_DELETE_WINDOW", on_close)
    hint_var.set(HINTS[label_var.get()])
    refresh_counts()
    set_buttons()
    tick()
    pump()
    return win, worker, collector, {"connect": connect, "manual": manual, "host": host_var}


if __name__ == "__main__":
    window = run_gui(Path(__file__).resolve().parents[1])[0]
    window.mainloop()
