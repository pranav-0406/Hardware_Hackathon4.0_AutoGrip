"""Parametric parallel gripper for ONE MG90S (rack-and-pinion). CadQuery 2.x.

Run:  python mechanical/parallel-gripper/gripper.py
Writes STL per part, an assembly STEP and a report to mechanical/parallel-gripper/export/.

EVERY SERVO NUMBER BELOW IS A NOMINAL FIGURE FROM TYPICAL MG90S LISTINGS, NOT MEASURED ON
YOUR SERVO. Measure with calipers and edit SERVO/FIT before printing. Nothing here is
verified against the real hardware, the arm, or the PS01 mechanical CAD (not supplied yet).

Frame: shaft axis = Z, origin on the shaft axis, z=0 = servo top face. Fingers point +Z
(same direction as the shaft). Racks slide along X; jaws close toward x=0.
"""
import math
from pathlib import Path
import cadquery as cq

# ---- servo (NOMINAL, measure!) -----------------------------------------------------------
SERVO = dict(
    body_l=22.8, body_w=12.2,   # body footprint (l along X)
    ear_total_l=32.5,           # length over mounting ears
    ear_t=2.6,                  # ear thickness
    ear_top_below_top=3.9,      # servo top face to ear top face
    ear_hole_pitch=27.8,        # screw hole spacing along X
    shaft_from_end=5.9,         # shaft axis distance from the end of the body
)
FIT = dict(pocket_clear=0.4, spline_bore=4.6, wall=1.6, screw_pilot=1.7, screw_access=4.2)

# ---- gear / rack (module 1, 12 teeth) -----------------------------------------------------
M, N = 1.5, 12                  # module 1.5 (was 1.0): bigger pinion = more rack travel per degree
R_P = M * N / 2.0                # pitch radius 6.0
PITCH = math.pi * M
BACKLASH = 0.15
Z_DECK0, Z_DECK1 = 1.0, 3.0      # deck plate (servo top is z=0)
Z_GEAR0, Z_GEAR1 = 3.2, 8.2      # pinion tooth layer (5 mm: stronger teeth)
Z_RACK0, Z_RACK1 = 3.0, 8.4
Z_CAP0, Z_CAP1 = 8.7, 10.7
STROKE = 25.0                    # travel per finger (was 15). Needs 25/R_P rad = behaviour printed in the report
S_MIN = 10.0                     # finger post x when closed
S_MAX = S_MIN + STROKE
S_HOME = (S_MIN + S_MAX) / 2
RACK_L = 40.0
RACK_W = 4.5                     # rack bar width (y)
FINGER_Z0, FINGER_Z1 = 11.2, 30.0
JAW_Y = 15.0                     # jaw plate depth in y (each finger)

cx = -(SERVO["body_l"] / 2 - SERVO["shaft_from_end"])  # servo centre on X (shaft at x=0)


def box(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def trapezoid_tooth(xc, y_root, y_tip, w_root, w_tip, z0, z1):
    pts = [(xc - w_root / 2, y_root), (xc + w_root / 2, y_root), (xc + w_tip / 2, y_tip), (xc - w_tip / 2, y_tip)]
    return cq.Workplane("XY").workplane(offset=z0).polyline(pts).close().extrude(z1 - z0)


def pinion():
    r_root, r_tip = R_P - 1.25 * M, R_P + M
    g = cq.Workplane("XY").workplane(offset=Z_GEAR0).circle(r_root + 0.05).extrude(Z_GEAR1 - Z_GEAR0)
    w_root, w_tip = PITCH / 2 + (0.35 - BACKLASH) * M, PITCH / 2 - (0.55 + BACKLASH) * M
    for k in range(N):
        t = trapezoid_tooth(0, r_root, r_tip, w_root, w_tip, Z_GEAR0, Z_GEAR1)
        # tooth drawn pointing +Y; rotate to place it, so one tooth points to -Y and +Y (phase for racks)
        g = g.union(t.rotate((0, 0, 0), (0, 0, 1), k * 360.0 / N))
    hub = cq.Workplane("XY").workplane(offset=0.6).circle(4.5).extrude(Z_GEAR0 - 0.6 + 0.1)
    g = g.union(hub)
    # spline bore from below, 1 mm top skin with an M2 clearance hole; collar relief at the bottom
    bore = cq.Workplane("XY").workplane(offset=0.6).circle(FIT["spline_bore"] / 2).extrude(Z_GEAR1 - 1.0 - 0.6)
    relief = cq.Workplane("XY").workplane(offset=0.6).circle(3.6).extrude(1.6)
    top = cq.Workplane("XY").workplane(offset=Z_GEAR1 - 1.0).circle(1.2).extrude(1.0)
    return g.cut(bore).cut(relief).cut(top)


def rack_local():
    """Rack A at home position (post at x=S_HOME..S_HOME+3.5), on the -Y side."""
    y_out, y_root, y_pitch, y_tip = -(R_P + 1.25 * M + RACK_W), -(R_P + 1.25 * M), -R_P, -(R_P - M)
    body = box(S_HOME - RACK_L, S_HOME, y_out, y_root, Z_RACK0, Z_RACK1)
    w_root, w_tip = 2.1 * M, 1.1 * M  # rack tooth, narrower than the pinion gap
    k0 = int(math.floor((S_HOME - RACK_L) / PITCH)) + 1
    k1 = int(math.floor((S_HOME - 1.0) / PITCH))
    for k in range(k0, k1 + 1):
        xc = k * PITCH + PITCH / 2  # a pinion tooth points at the rack at x=0, so the rack has a gap there at home
        if S_HOME - RACK_L + 1.2 < xc < S_HOME - 1.2:
            body = body.union(trapezoid_tooth(xc, y_root + 0.01, y_tip, w_root, w_tip, Z_RACK0, Z_RACK1))
    # finger: post, bridge over the cap, vertical jaw plate
    post = box(S_HOME, S_HOME + 3.5, y_out, y_root, Z_RACK0, FINGER_Z1)
    bridge = box(S_HOME - 9.5, S_HOME + 3.5, -JAW_Y, -0.5, FINGER_Z0, FINGER_Z0 + 2.0)
    plate = box(S_HOME - 9.5, S_HOME - 7.0, -JAW_Y, -0.5, FINGER_Z0, FINGER_Z1)
    return body.union(post).union(bridge).union(plate)


def base():
    x0, x1 = -(RACK_L - S_MIN) - 4.0, S_MAX + 3.5 + 2.0   # deck covers the full rack travel
    ear_hx = [cx - SERVO["ear_hole_pitch"] / 2, cx + SERVO["ear_hole_pitch"] / 2]
    ear_bottom = -(SERVO["ear_top_below_top"] + SERVO["ear_t"])
    bz0 = ear_bottom - 3.0
    pw, pl = SERVO["body_w"] + FIT["pocket_clear"], SERVO["body_l"] + FIT["pocket_clear"]
    # cradle block under the ears (servo drops through the pocket), side walls up to the deck
    b = box(cx - SERVO["ear_total_l"] / 2 - 2, cx + SERVO["ear_total_l"] / 2 + 2, -(pw / 2 + FIT["wall"]), pw / 2 + FIT["wall"], bz0, ear_bottom)
    for sgn in (-1, 1):
        y0, y1 = (pw / 2, pw / 2 + FIT["wall"]) if sgn > 0 else (-(pw / 2 + FIT["wall"]), -pw / 2)
        b = b.union(box(x0, x1, y0, y1, bz0, Z_DECK0))
    b = b.cut(box(cx - pl / 2, cx + pl / 2, -pw / 2, pw / 2, bz0 - 1, ear_bottom + 1))
    for hx in ear_hx:  # M2 self-tapping pilot holes in the cradle block
        b = b.cut(cq.Workplane("XY").workplane(offset=bz0 - 1).center(hx, 0).circle(FIT["screw_pilot"] / 2).extrude(ear_bottom - bz0 + 1 - 0.0))
    # deck
    DECK_HW = R_P + 1.25 * M + RACK_W + 0.2 + 2.0
    deck = box(x0, x1, -DECK_HW, DECK_HW, Z_DECK0, Z_DECK1)
    deck = deck.cut(cq.Workplane("XY").workplane(offset=Z_DECK0 - 1).circle(5.5).extrude(5))
    for hx in ear_hx:
        deck = deck.cut(cq.Workplane("XY").workplane(offset=Z_DECK0 - 1).center(hx, 0).circle(FIT["screw_access"] / 2).extrude(5))
    b = b.union(deck)
    # rack guides: outer wall + retaining cap near the pinion, mirrored on both sides
    y_root = R_P + 1.25 * M
    for sgn in (-1, 1):
        ya, yb = sorted((sgn * (y_root + RACK_W + 0.2), sgn * DECK_HW))
        b = b.union(box(x0, x1, ya, yb, Z_DECK1, Z_CAP1))
        yc0, yc1 = sorted((sgn * (y_root - 0.25), sgn * DECK_HW))
        b = b.union(box(-9, 9, yc0, yc1, Z_CAP0, Z_CAP1))
    return b


def base_flat():
    """Variant for mounting flush on a flat arm plate (print plate-down, everything rises from the plate).

    The deck IS a 3 mm plate (z_g -9.5..-6.5). The servo drops through a window from above with its ears
    resting on the deck top (shaft up, lower body hanging below the plate), so there is no cradle under the
    deck. Rack channels are raised on shelves (z 1..3) between an inner wall and the outer guide wall.
    """
    x0, x1 = -(RACK_L - S_MIN) - 4.0, S_MAX + 3.5 + 2.0
    ear_hx = [cx - SERVO["ear_hole_pitch"] / 2, cx + SERVO["ear_hole_pitch"] / 2]
    z_top = -(SERVO["ear_top_below_top"] + SERVO["ear_t"])      # ear underside = deck top (-6.5)
    z_bot = z_top - 3.0                                          # deck bottom (-9.5)
    pw, pl = SERVO["body_w"] + FIT["pocket_clear"], SERVO["body_l"] + FIT["pocket_clear"]
    hw = R_P + 1.25 * M + RACK_W + 0.2 + 2.0                     # outer wall outer face (17.575)
    b = box(x0, x1, -hw, hw, z_bot, z_top)
    b = b.cut(box(cx - pl / 2, cx + pl / 2, -pw / 2, pw / 2, z_bot - 1, z_top + 1))   # servo window
    for hx in ear_hx:                                            # M2 self-tapping pilots for the ear screws
        b = b.cut(cyl_(hx, 0, z_top - 2.5, z_top + 1, FIT["screw_pilot"]))
    y_root = R_P + 1.25 * M
    for sgn in (-1, 1):
        def sy(a, c):
            return tuple(sorted((sgn * a, sgn * c)))
        ya, yb = sy(y_root + RACK_W + 0.2, hw)                   # outer guide wall, from the deck up to the cap
        b = b.union(box(x0, x1, ya, yb, z_top, Z_CAP1))
        ya, yb = sy(pw / 2 + 0.2, pw / 2 + 0.2 + FIT["wall"])    # inner wall, deck up to the shelf
        b = b.union(box(x0, x1, ya, yb, z_top, Z_DECK1))
        ya, yb = sy(pw / 2 + 0.2, hw)                            # shelf the racks slide on
        b = b.union(box(x0, x1, ya, yb, Z_DECK0, Z_DECK1))
        ya, yb = sy(y_root - 0.25, hw)                           # retaining cap near the pinion
        b = b.union(box(-9, 9, ya, yb, Z_CAP0, Z_CAP1))
    return b


def cyl_(x, y, z0, z1, d):
    return cq.Workplane("XY").workplane(offset=z0).center(x, y).circle(d / 2).extrude(z1 - z0)


def parts():
    a = rack_local()
    return {"base": base(), "pinion": pinion(), "rack_finger_A": a,
            "rack_finger_B": a.rotate((0, 0, 0), (0, 0, 1), 180)}


def assembly(s):
    p = parts()
    dx = s - S_HOME
    # rack A (at -Y) moving +X turns the pinion counter-clockwise by dx / pitch radius
    pin = p["pinion"].rotate((0, 0, 0), (0, 0, 1), math.degrees(dx / R_P))
    return {"base": p["base"], "pinion": pin,
            "rack_finger_A": p["rack_finger_A"].translate((dx, 0, 0)),
            "rack_finger_B": p["rack_finger_B"].translate((-dx, 0, 0))}


def volume(w):
    return w.val().Volume()


def main():
    out = Path(__file__).resolve().parent / "export"
    out.mkdir(exist_ok=True)
    lines = []
    p = parts()
    total = 0.0
    for name, w in p.items():
        cq.exporters.export(w, str(out / (name + ".stl")), tolerance=0.02, angularTolerance=0.1)
        bb = w.val().BoundingBox()
        v = volume(w) / 1000.0
        total += v
        lines.append("%-14s volume %.2f cm3  bbox %.1f x %.1f x %.1f mm  (%.1f g PLA solid)" %
                     (name, v, bb.xlen, bb.ylen, bb.zlen, v * 1.24))
    lines.append("total solid volume %.2f cm3 = %.1f g at 100%% PLA (slicer infill will be lower)" % (total, total * 1.24))
    # interference check in closed / home / open positions
    names = list(p)
    for s in (S_MIN, S_HOME, S_MAX):
        asm = assembly(s)
        worst = 0.0
        for i in range(len(names)):
            for j in range(i + 1, len(names)):
                inter = asm[names[i]].intersect(asm[names[j]])
                try:
                    v = inter.val().Volume() if inter.vals() else 0.0
                except Exception:
                    v = 0.0
                if v > 1e-3:
                    lines.append("  s=%.1f INTERFERENCE %s x %s : %.3f mm3" % (s, names[i], names[j], v))
                worst = max(worst, v)
        lines.append("s=%.1f jaw inner-face gap %.1f mm (pinion turned %.0f deg from home); max pair interference %.3f mm3" % (s, 2 * (s - 9.5), math.degrees((s - S_HOME) / R_P), worst))
    comp = cq.Assembly()
    for n, w in assembly(S_HOME).items():
        comp.add(w, name=n)
    comp.save(str(out / "assembly_home.step"))
    (out / "report.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
