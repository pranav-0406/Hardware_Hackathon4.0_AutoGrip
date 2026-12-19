"""Place the existing three moving STEP parts on the integrated arm at home."""
from pathlib import Path
import cadquery as cq
import struct
from attach_to_arm import to_arm_frame

OUT = Path(__file__).resolve().parent / "export"
PARTS = {
    "arm_gripper_base": (0.78, 0.82, 0.86),
    "pinion": (1.0, 0.61, 0.12),
    "rack_finger_A": (0.03, 0.55, 0.54),
    "rack_finger_B": (0.12, 0.39, 0.70),
}

def build():
    assembly = cq.Assembly(name="PS01_arm_home")
    for name, rgb in PARTS.items():
        part = cq.importers.importStep(str(OUT / (name + ".step")))
        if name != "arm_gripper_base":
            part = to_arm_frame(part)
        assembly.add(part, name=name, color=cq.Color(*rgb))
    return assembly

def final_mesh():
    # The final STL uses a different arm datum from the STEP design.
    # Its servo axis is at Y=81.25, Z=-7.9 and its deck top is X=25.
    triangle = struct.Struct("<12fH")
    data = (OUT / "second_armfinal_with_base.stl").read_bytes()
    output = bytearray(data)
    for name in list(PARTS)[1:]:
        moving = (OUT / (name + ".stl")).read_bytes()
        for tri in triangle.iter_unpack(moving[84:]):
            points = []
            for j in (3, 6, 9):
                x, y, z = tri[j:j+3]
                points.extend((22 + z, 81.25 + x, -7.9 + y))
            output.extend(triangle.pack(tri[2], tri[0], tri[1], *points, 0))
    struct.pack_into("<I", output, 80, (len(output)-84)//triangle.size)
    (OUT / "second_armfinal_gripper_home_VIEW_ONLY.stl").write_bytes(output)

if __name__ == "__main__":
    arm = build()
    arm.export(str(OUT / "arm_gripper_home.step"))
    cq.exporters.export(arm.toCompound(), str(OUT / "arm_gripper_home_VIEW_ONLY.stl"),
                        tolerance=0.02, angularTolerance=0.1)
    final_mesh()
