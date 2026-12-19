"""Capture tool tests with synthetic JPEGs and a local fake camera. No hardware."""
import http.server
import threading
import time
import unittest
from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory

from PIL import Image

import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import CaptureWiFi as cw  # noqa: E402


def jpeg(seed, size=(320, 240)):
    import random
    rng = random.Random(seed)  # seeded noise: realistic JPEG size, deterministic content
    img = Image.frombytes("RGB", size, rng.randbytes(size[0] * size[1] * 3))
    for x in range(80 + seed % 40, 130 + seed % 40):
        for y in range(50, 120):
            img.putpixel((x, y), (255, seed * 17 % 255, 0))
    buf = BytesIO()
    img.save(buf, "JPEG", quality=90)
    return buf.getvalue()


class Validation(unittest.TestCase):
    def test_good_and_bad(self):
        cw.validate_jpeg(jpeg(1))
        data = jpeg(1)
        for bad in (data[:-2], data[:500], b"x" * 5000, jpeg(1, (640, 480)), data[: len(data) // 2]):
            with self.assertRaises(cw.CameraError):
                cw.validate_jpeg(bad)


class CollectorTests(unittest.TestCase):
    def test_save_duplicate_near_and_undo(self):
        with TemporaryDirectory() as tmp:
            c = cw.Collector(Path(tmp))
            status, path, warns = c.save(jpeg(1), "terminal_block", "trial")
            self.assertEqual((status, warns), ("saved", []))
            self.assertTrue(path.name.startswith("terminal_block.") and path.parent.parent.name == "trial")
            status, msg, _ = c.save(jpeg(1), "empty", "train")
            self.assertEqual(status, "duplicate")
            self.assertIn("Identical", msg)
            self.assertEqual(c.counts()["trial"]["terminal_block"], 1)
            self.assertEqual(c.counts()["train"]["empty"], 0)
            status, path2, _ = c.save(jpeg(2), "solder_spool", "train")
            self.assertEqual(status, "saved")
            moved = c.undo_last()
            self.assertTrue(moved.exists() and not path2.exists())
            self.assertEqual(c.counts()["train"]["solder_spool"], 0)
            self.assertEqual(c.save(jpeg(2), "solder_spool", "train")[0], "saved")  # index cleaned

    def test_unique_names_and_reindex(self):
        with TemporaryDirectory() as tmp:
            c = cw.Collector(Path(tmp))
            names = {c.save(jpeg(s * 3), "solder_spool", "train")[1].name for s in range(1, 6)}
            self.assertEqual(len(names), 5)
            again = cw.Collector(Path(tmp))  # restart sees existing photos
            self.assertEqual(again.save(jpeg(3), "solder_spool", "test")[0], "duplicate")

    def test_rejects_bad_label_and_frame(self):
        with TemporaryDirectory() as tmp:
            c = cw.Collector(Path(tmp))
            with self.assertRaises(ValueError):
                c.save(jpeg(1), "rigid", "train")
            with self.assertRaises(cw.CameraError):
                c.save(b"junk" * 500, "empty", "train")
            self.assertFalse(list(Path(tmp).glob("*/*/*.jpg")))


class FakeCamera:
    frames, served, mode = [], 0, "ok"

    @classmethod
    def start(cls):
        class H(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                cls.served += 1
                if cls.mode == "down":
                    self.send_error(503)
                    return
                data = cls.frames[min(cls.served, len(cls.frames)) - 1]
                if cls.mode == "short":
                    data = data[:-100]
                self.send_response(200)
                self.send_header("Content-Length", str(len(data) if cls.mode != "short" else len(data) + 100))
                self.end_headers()
                self.wfile.write(data)

            def log_message(self, *a):
                pass
        cls.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H)
        threading.Thread(target=cls.server.serve_forever, daemon=True).start()
        return cls.server.server_address[1]


class WorkerTests(unittest.TestCase):
    def test_capture_flushes_and_recovers(self):
        port = FakeCamera.start()
        FakeCamera.frames = [jpeg(i * 7) for i in range(1, 60)]
        FakeCamera.served, FakeCamera.mode = 0, "ok"
        with TemporaryDirectory() as tmp:
            w = cw.Worker(cw.Collector(Path(tmp)), lambda host: cw.Camera("127.0.0.1", port, timeout=2))
            w.start()
            try:
                w.cmds.put(("connect", "127.0.0.1"))
                self.wait(w, "connected")
                before = FakeCamera.served
                w.cmds.put(("capture", "empty", "trial"))
                saved = self.wait(w, "saved")
                self.assertEqual(len(list(Path(tmp, "trial", "empty").glob("*.jpg"))), 1)
                self.assertTrue(saved[3]["trial"]["empty"] == 1)
                FakeCamera.mode = "down"
                err = self.wait(w, "camera_error")
                self.assertGreaterEqual(err[2], 1)
                FakeCamera.mode = "short"
                self.wait(w, "camera_error")
                FakeCamera.mode = "ok"
                self.wait(w, "connected", timeout=15)
            finally:
                w.close()

    def wait(self, w, kind, timeout=10):
        end = time.time() + timeout
        while time.time() < end:
            try:
                msg = w.out.get(timeout=0.2)
            except Exception:
                continue
            if msg[0] == kind:
                return msg
        self.fail(f"no {kind}")


class GuiSmoke(unittest.TestCase):
    def test_gui_manual_capture(self):
        try:
            import tkinter
            tkinter.Tk().destroy()
        except Exception:
            self.skipTest("no display")
        port = FakeCamera.start()
        FakeCamera.frames = [jpeg(i * 5) for i in range(1, 400)]
        FakeCamera.served, FakeCamera.mode = 0, "ok"
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            win, worker, collector, api = cw.run_gui(root, lambda host: cw.Camera("127.0.0.1", port, timeout=2))
            try:
                api["host"].set("127.0.0.1")
                api["connect"]()
                end = time.time() + 8
                while time.time() < end and not list(root.glob("data")):
                    win.update()
                for _ in range(40):
                    win.update()
                    time.sleep(0.05)
                api["manual"]  # countdown default 2 s
                win.nametowidget  # keep linter quiet
                worker.cmds.put(("capture", "empty", "trial"))
                end = time.time() + 8
                while time.time() < end and not list((root / "data" / "trial" / "empty").glob("*.jpg")):
                    win.update()
                    time.sleep(0.05)
                self.assertEqual(len(list((root / "data" / "trial" / "empty").glob("*.jpg"))), 1)
            finally:
                worker.close()
                win.destroy()


if __name__ == "__main__":
    unittest.main()
