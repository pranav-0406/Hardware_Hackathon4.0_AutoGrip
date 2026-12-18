"""Attach the flat gripper base (gripper.base_flat) to the end of the wide leg of `second arm.STEP`, one solid.

Run:  python mechanical/parallel-gripper/attach_to_arm.py [path-to-second-arm.STEP]
Writes export/arm_gripper_base.step (arm frame) and export/arm_gripper_base_PRINT.stl (print orientation).

The arm stays FLAT. The base deck is a 3 mm plate that continues the arm plate (x_s 12..15) past the end of the
40 mm wide leg (z_s = -61) with 1 mm overlap, so top and bottom faces are flush. Guide walls, shelves and cap rise from
it on the x_s < 12 side. The servo hangs through a window in the deck (lower body below the plate), so nothing
has to be printed under the plate.
Mapping gripper -> arm (180 deg turn about the (1,0,-1) axis, proper rotation):
  x_s = 5.5 - z_g ,  y_s = -y_g ,  z_s = -94 - x_g
Print orientation (plate on the bed, features rising): X = y_s, Y = -z_s (shifted), Z = 15 - x_s.
"""
import sys
from pathlib import Path
import cadquery as cq
import gripper as g

ARM = sys.argv[1] if len(sys.argv) > 1 else r"C:/Users/Pranav/Downloads/second arm.STEP"
OUT = Path(__file__).resolve().parent / "export"
OVERLAP = 1.0


def rot(wp, axis, angle):
    return wp.rotate((0, 0, 0), axis, angle)


def to_arm_frame(w):
    """(x_g,y_g,z_g) -> (5.5 - z_g, -y_g, -94 - x_g): 180 degrees about (1,0,-1), then a shift."""
    return rot(w, (1, 0, -1), 180).translate((5.5, 0, -94.0))


def to_print_frame(w, zmax):
    """(x_s,y_s,z_s) -> (y_s, -z_s + zmax, 15 - x_s) : Ry(90) then Rz(-90), then a shift."""
    return rot(rot(w, (0, 1, 0), 90), (0, 0, 1), -90).translate((0, zmax, 15.0))


def main():
    arm = cq.importers.importStep(ARM)
    base = to_arm_frame(g.base_flat())
    both = arm.union(base)
    solids = both.solids().size()
    v = both.val()
    lines = ["arm solids %d, base+arm solids %d (must be 1), valid %s" % (arm.solids().size(), solids, v.isValid()),
             "volumes cm3: arm %.2f  base %.2f  combined %.2f" % (arm.val().Volume() / 1000, base.val().Volume() / 1000, v.Volume() / 1000)]
    inter = arm.intersect(base)
    lines.append("overlap volume arm x base %.1f mm3 (the intentional %.0f mm fuse)" % (inter.val().Volume() if inter.vals() else 0.0, OVERLAP))
    for s_ in (g.S_MIN, g.S_HOME, g.S_MAX):
        asm = g.assembly(s_)
        worst = {}
        for n in ("pinion", "rack_finger_A", "rack_finger_B"):
            mv = to_arm_frame(asm[n])
            for other, nm in ((both, "arm+base"),):
                hit = other.intersect(mv)
                worst[n] = hit.val().Volume() if hit.vals() else 0.0
        lines.append("moving parts at s=%.1f vs arm+base interference mm3: %s" % (s_, ", ".join("%s %.2f" % kv for kv in worst.items())))
    bb = base.val().BoundingBox()
    lines.append("base in arm frame: x_s %.1f..%.1f  y_s %.1f..%.1f  z_s %.1f..%.1f (plate bottom plane is x_s=15)" % (bb.xmin, bb.xmax, bb.ymin, bb.ymax, bb.zmin, bb.zmax))
    # print orientation
    ba = both.val().BoundingBox()
    pr = to_print_frame(both, ba.zmax)
    pb = pr.val().BoundingBox()
    lines.append("print orientation bbox X %.1f  Y %.1f  Z %.1f mm; min Z %.2f (must be 0: nothing below the bed)" % (pb.xlen, pb.ylen, pb.zlen, pb.zmin))
    OUT.mkdir(exist_ok=True)
    cq.exporters.export(both, str(OUT / "arm_gripper_base.step"))
    cq.exporters.export(pr, str(OUT / "arm_gripper_base_PRINT.stl"), tolerance=0.02, angularTolerance=0.1)
    (OUT / "arm_gripper_base_report.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
