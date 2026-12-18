"""Tests the export checker against SYNTHETIC zips built here. Not a real model."""
import tempfile
import unittest
import zipfile
from pathlib import Path

from tools.CheckEdgeImpulseExport import inspect

META = """#define EI_CLASSIFIER_INPUT_WIDTH {w}
#define EI_CLASSIFIER_INPUT_HEIGHT {w}
#define EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE {f}
#define EI_CLASSIFIER_LABEL_COUNT {n}
#define EI_CLASSIFIER_TFLITE_INPUT_QUANTIZED {q}
#define EI_CLASSIFIER_LABELS {{ {labels} }}
"""


def make(tmp, w=96, f=9216, labels=("rigid", "delicate", "empty", "other"), q=1, header=True):
    path = Path(tmp) / "x.zip"
    with zipfile.ZipFile(path, "w") as z:
        if header:
            z.writestr("lib/src/PS01_inferencing.h", "// synthetic")
        z.writestr("lib/src/model-parameters/model_metadata.h",
                   META.format(w=w, f=f, n=len(labels), q=q, labels=", ".join('"%s"' % l for l in labels)))
    return path


class Checker(unittest.TestCase):
    def check(self, **kw):
        with tempfile.TemporaryDirectory() as tmp:
            return inspect(make(tmp, **kw))

    def test_matching_export(self):
        r = self.check()
        self.assertEqual(r["problems"], [])
        self.assertEqual(r["header"], "PS01_inferencing.h")

    def test_rejections(self):
        self.assertTrue(self.check(w=64)["problems"])
        self.assertTrue(self.check(f=3072)["problems"])
        self.assertTrue(self.check(labels=("rigid", "delicate", "empty"))["problems"])
        self.assertTrue(self.check(labels=("rigid", "delicate", "empty", "bolt"))["problems"])
        self.assertTrue(self.check(header=False)["problems"])

    def test_float_model_is_noted_not_failed(self):
        r = self.check(q=0)
        self.assertEqual(r["problems"], [])
        self.assertTrue(r["notes"])


if __name__ == "__main__":
    unittest.main()
