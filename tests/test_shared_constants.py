"""Keep the dataset tool, the frozen offline header and the controller core in step.

Reads headers as text, so no compiler is needed. The C++ side of the same
guarantee is tests/legacy_parity_test.cpp.
"""
import re
import unittest
from pathlib import Path

from tools.PrepareImages import BOX, LABELS

ROOT = Path(__file__).resolve().parents[1]
CORE = ROOT / "firmware" / "PS01Controller" / "Vision.h"
LEGACY = ROOT / "firmware" / "PS01Offline" / "Decision.h"


def constant(text, name):
    match = re.search(r"static const (?:int|float) %s = ([0-9.]+)f?;" % name, text)
    if not match:
        raise AssertionError(f"{name} not found")
    return float(match.group(1))


class SharedConstants(unittest.TestCase):
    def setUp(self):
        self.core = CORE.read_text(encoding="utf-8")
        self.legacy = LEGACY.read_text(encoding="utf-8")

    def test_crop_box_matches_dataset_tool(self):
        x0 = int(constant(self.core, "kCropX0"))
        y0 = int(constant(self.core, "kCropY0"))
        size = int(constant(self.core, "kCropSize"))
        self.assertEqual(BOX, (x0, y0, x0 + size, y0 + size))
        self.assertEqual(int(constant(self.core, "kModelSide")), 96)
        self.assertEqual(int(constant(self.core, "kSrcWidth")), 320)
        self.assertEqual(int(constant(self.core, "kSrcHeight")), 240)

    def test_labels_match_dataset_tool(self):
        for text in (self.core, self.legacy):
            self.assertEqual(set(re.findall(r'strcmp\(s,"([a-z]+)"\)', text)), set(LABELS))
        self.assertEqual(int(constant(self.core, "kLabelCount")), len(LABELS))

    def test_provisional_gates(self):
        self.assertAlmostEqual(constant(self.core, "kMinConfidence"), 0.85)
        self.assertAlmostEqual(constant(self.core, "kMinLead"), 0.20)
        self.assertEqual(int(constant(self.core, "kAgreeFrames")), 3)
        self.assertIn("best>=0.85f && best-second>=0.20f", self.legacy)

    def test_pixel_map_formula_identical(self):
        formula = "((i/96*5+2)/2)*320+40+(i%96*5+2)/2"
        self.assertIn(formula, self.core)
        self.assertIn(formula, self.legacy)


if __name__ == "__main__":
    unittest.main()
