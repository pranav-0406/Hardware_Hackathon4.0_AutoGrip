"""Lightweight overhead camera stand for ONE bare AI Thinker ESP32-CAM (lens facing down). CadQuery 2.x.

Run:  python mechanical/parallel-gripper/camera_stand.py   -> export/camera_stand_*.stl + camera_stand_report.txt

Three prints, no supports needed if printed as noted:
  stand_base_post : plate + hollow square post (print upright)
  stand_arm_cradle: flat arm + PCB frame (print flat, frame side up)
  stand_strap     : retaining strap (print flat)
Hardware (assumed, not supplied): 2x M3 x 12 self-tapping screws for the arm joint (from above into the post cap), 2x M2 self-tapping screws for the strap.

ESP32-CAM numbers are NOMINAL (27 x 40.5 x 1.6 mm PCB). Measure your board and the lens height above the
frame. The PCB has no mounting holes, so it rests on a thin rim with its component side down; the rim touches
the board edges. Check that nothing important sits within RIM of the board edge, and adjust.
POST_H is a placeholder: the working height / field of view were not given. Pick it for your pad.
"""
import math
from pathlib import Path
import cadquery as cq

PCB_L, PCB_W, PCB_T = 40.5, 27.0, 1.6          # NOMINAL, measure
CLEAR = 0.4                                     # pocket clearance
RIM = 1.5                                       # rim width under the PCB edge
POST_H = 135.0                                  # table to underside of the arm; chosen for roughly a 100 mm square view (assumed OV3660 field of view, verify)
POST_OUT, POST_WALL = 16.0, 1.6
CAP_T = 5.0
BASE_X0, BASE_X1, BASE_HW, BASE_T = -40.0, 60.0, 35.0, 3.0
ARM_L, ARM_W, ARM_T = 70.0, 16.0, 6.0           # arm from the post axis to the frame
WALL = 2.0


def box(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def cyl(x, y, z0, z1, d):
    return cq.Workplane("XY").workplane(offset=z0).center(x, y).circle(d / 2).extrude(z1 - z0)


def base_post():
    b = box(BASE_X0, BASE_X1, -BASE_HW, BASE_HW, 0, BASE_T)
    for x in (-35.0, 55.0):
        for y in (-29.0, 29.0):
            b = b.cut(cyl(x, y, -1, BASE_T + 1, 4.5))            # table clamp / screw holes
    for x in (-18.0, 28.0):
        b = b.cut(cyl(x, 0, -1, BASE_T + 1, 22.0))                # lightening holes
    h = POST_OUT / 2
    tube = box(-h, h, -h, h, BASE_T, POST_H).cut(box(-h + POST_WALL, h - POST_WALL, -h + POST_WALL, h - POST_WALL, BASE_T, POST_H))
    cap = box(-h, h, -h, h, POST_H, POST_H + CAP_T)
    for x in (-4.0, 4.0):                                          # M3 bolt holes through the cap
        cap = cap.cut(cyl(x, 0, POST_H + 1.0, POST_H + CAP_T + 1, 2.6))   # M3 self-tapping pilot, blind
    body = b.union(tube).union(cap)
    # 45 degree gussets (3 mm) on the four faces, printable without support
    g = 14.0
    for ang in (0, 90, 180, 270):
        tri = (cq.Workplane("XZ").polyline([(h, BASE_T), (h + g, BASE_T), (h, BASE_T + g)]).close().extrude(1.5, both=True))
        body = body.union(tri.rotate((0, 0, 0), (0, 0, 1), ang))
    return body


def arm_cradle():
    arm = box(0, ARM_L, -ARM_W / 2, ARM_W / 2, 0, ARM_T)
    # lightening slots through the arm, leaving a 3 mm rim and cross ribs
    for x in (22.0, 36.0, 50.0):
        arm = arm.cut(box(x, x + 10.0, -ARM_W / 2 + 3, ARM_W / 2 - 3, -1, ARM_T + 1))
    # joint: bolts at x = 8.0 and 16.0 (post axis is at x=0, arm is placed so its first 24 mm sits on the cap)
    arm = arm.cut(cyl(8.0, 0, -1, ARM_T + 1, 3.4)).cut(cyl(16.0, 0, -1, ARM_T + 1, 3.4))
    # PCB frame
    pl, pw = PCB_L + CLEAR, PCB_W + CLEAR
    fx0, fx1 = ARM_L, ARM_L + pl + 2 * WALL
    fy = pw / 2 + WALL
    frame = box(fx0 - 0.01, fx1, -fy, fy, 0, ARM_T)
    frame = frame.cut(box(fx0 + WALL, fx1 + 1, -pw / 2, pw / 2, 3.0, ARM_T + 1))          # pocket, open at the far end
    frame = frame.cut(box(fx0 + WALL + RIM, fx1 - WALL - RIM, -pw / 2 + RIM, pw / 2 - RIM, -1, 4.0))  # opening for components/lens
    # lip over the near PCB edge (overhang 1.5 mm, bridged, sits 0.2 above the PCB)
    lip_z0 = 3.0 + PCB_T + 0.2
    frame = frame.cut(box(fx0 + WALL, fx0 + WALL + 1.5, -pw / 2, pw / 2, 3.0, lip_z0))
    # strap screw pilots at the far end of both side walls
    for sgn in (-1, 1):
        frame = frame.cut(cyl(fx1 - 3.0, sgn * (pw / 2 + WALL / 2), ARM_T - 5, ARM_T + 1, 1.7))
    return arm.union(frame)


def strap():
    pl, pw = PCB_L + CLEAR, PCB_W + CLEAR
    s = box(0, 5.0, -(pw / 2 + WALL), pw / 2 + WALL, 0, 2.0)
    for sgn in (-1, 1):
        s = s.cut(cyl(2.5, sgn * (pw / 2 + WALL / 2), -1, 3, 2.3))
    return s


def place_arm(w):
    return w.translate((-12.0, 0, POST_H + CAP_T))   # arm holes at x=8,16 land on the cap pilots at x=-4,+4


def main():
    out = Path(__file__).resolve().parent / "export"
    out.mkdir(exist_ok=True)
    parts = {"stand_base_post": base_post(), "stand_arm_cradle": arm_cradle(), "stand_strap": strap()}
    lines = []
    tot = 0.0
    for n, w in parts.items():
        cq.exporters.export(w, str(out / (n + ".stl")), tolerance=0.02, angularTolerance=0.1)
        bb = w.val().BoundingBox()
        v = w.val().Volume() / 1000.0
        tot += v
        lines.append("%-17s %.2f cm3  %.1f x %.1f x %.1f mm  (%.1f g solid PLA)" % (n, v, bb.xlen, bb.ylen, bb.zlen, v * 1.24))
    lines.append("total %.1f g at 100%% PLA; with slicer walls/infill expect roughly 40-60%% of that" % (tot * 1.24))
    lines.append("lens-side underside of the frame is at %.0f mm above the table (POST_H %.0f + cap %.0f); lens module hangs below that" % (POST_H + CAP_T, POST_H, CAP_T))
    base, arm = parts["stand_base_post"], place_arm(parts["stand_arm_cradle"])
    hit = base.intersect(arm)
    v = hit.val().Volume() if hit.vals() else 0.0
    lines.append("assembled: base_post x arm interference %.3f mm3; arm tip frame centre at x=%.0f mm from the post axis" % (v, -12.0 + ARM_L + (PCB_L + CLEAR) / 2 + WALL))
    (out / "camera_stand_report.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
