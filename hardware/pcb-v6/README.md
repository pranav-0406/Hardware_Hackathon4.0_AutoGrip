# PS01 controller PCB v6

Open [the project](ps01_v6.kicad_pro) in KiCad with the local library tables and custom footprints alongside it. See the [schematic](ps01_v6.kicad_sch), [board](ps01_v6.kicad_pcb), [layout PDF](ps01_v6_layout.pdf) and [Gerbers and drills](ps01_v6-gerbers.zip).

Source extracted from `PS01 KiCad project FINAL.zip`. The separate `PS01 gerbers FINAL_1.zip` was copied unchanged under a shorter name. All ten entries match the embedded manufacturing files after normalizing export timestamps. The job file reports KiCad 10.0.9, two copper layers, 95.1 × 72.1 mm and 1.6 mm thickness. Archive comparison does not establish electrical correctness. The [ERC report](../../docs/checks/erc.txt) lists zero messages. The [DRC report](../../docs/checks/drc.txt) lists one silkscreen clearance warning between J5 and the ESP32-CAM text, with zero unconnected pads. Review the ignored checks in both reports. Fabrication and assembly remain unverified. See the [schematic PDF](../../docs/PS01-schematic.pdf). **Use 5 V at J1. Disregard the archived 12 V wiring diagram for v6.**

## PCB connections

Listed by numbered pad in the board file. Servo headers use pin 1 for signal, 2 for +5V and 3 for ground. Wrist and tool assignments follow the silkscreen.

| Reference | Function | GPIO or pin order | Planned part |
|---|---|---|---|
| S1 | Base | GPIO13 | MG90S |
| S2 | Shoulder | GPIO14 | MG995 |
| S3 | Elbow | GPIO15 | MG90S |
| S4 | Wrist | GPIO2 | MG90S |
| S5 | Tool | GPIO4 | MG90S |
| J5 | Probe limit switch | GPIO12, GND | Two-pin header |
| J1 | Supply | +5V, GND | Two-pin header |
| JP3 | Boot jumper | IO0, GND | Two-pin header |
| J8 | GM007 serial | GPIO3, GPIO1, GND | Three-pin header |
| J9 | GMOD USB-TTL | NC, GND, GPIO1, GPIO3, NC | Custom footprint |
| U1 | Controller | See schematic | ESP32-CAM with OV3660 |
| C1, C2 | Supply capacitors | +5V, GND | 220 µF 50 V each, 10 mm diameter, 5 mm pitch |

## Integration checks

- S5 shares GPIO4 with the AI Thinker flash LED defined in CameraWebServer. Leave the tool servo disconnected during camera streaming tests. Resolve the shared signal and verify behaviour before enabling tool motion.
- J1, U1 and all five servo headers share +5V. Document the actual supply, wiring and measured voltage during simultaneous movement. The PCB files alone cannot establish available current.
- Confirm the actual servo models, motion limits, switch behaviour at startup, adapter orientation and tool mechanism on the assembled hardware. Record any revisions here. No motor control is implemented in PS01Offline yet.
