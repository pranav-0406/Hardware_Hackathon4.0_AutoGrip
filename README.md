# AutoGrip PS01

**PCB Cupid Hardware Hackathon 4.0 · PS01 · Vision-guided electronics assembly**

[Project website](https://pranav-0406.github.io/Hardware_Hackathon4.0_AutoGrip/) · [Engineering manual](docs/Manual.md) · [PDF with trained model](docs/PS01-manual.pdf) · [STEP assembly](mechanical/parallel-gripper/export/arm_gripper_home.step) · [PCB schematic](docs/PS01-schematic.pdf) · [Arduino source](firmware/PS01Controller/PS01Controller.ino) · [Evidence](evidence/README.md)

[Watch the demo on YouTube](https://youtu.be/DdVladR0qsM) &nbsp; | &nbsp; [Google Drive photos](https://drive.google.com/drive/folders/1lYVMyxXHtidvWyE2sO6oIpuB8rSWLiPz?usp=drive_link) &nbsp; | &nbsp; [FirmGen chat and task plan](https://pranav-0406.github.io/Hardware_Hackathon4.0_AutoGrip/evidence/firmgen/gpio-review.html)

![Team Maverick with the AutoGrip prototype](evidence/prototype/team.jpg)

## Team Maverick | Team 18

**SSN College of Engineering**

| Team member | Department |
|---|---|
| Eeshwaranath M | Mechanical Engineering |
| Kamalesh B | Mechanical Engineering |
| Shriram S Syam | Electrical and Electronics Engineering |
| Pranav C K | Information Technology |

## Problem and approach

An arm can complete a programmed pick-and-place movement even when the part never reaches the destination. AutoGrip gives small automation teams and robotics labs a way to compare the intended part with what the camera sees after release.

The proposed fixed head combines three end effectors. The **parallel gripper** moves parts, the **screwdriver** fastens terminal screws and the **soldering iron** works on joints. The camera classifies objects in a fixed inspection area. The operator confirms gripper readiness and pickup. The controller requires an empty destination before placement and a matching class after the arm withdraws.

**Current build.** The camera has streamed 320 × 240 frames. The team trained an Edge Impulse classifier and exported its C++ library. The operator-led decision logic runs in the host demo with simulated inputs. The default ESP32-CAM firmware has inference and actuator outputs disabled. Powered three-tool operation remains unverified.

## Prototype and demo

![AutoGrip workbench with ESP32-CAM, controller PCB and three-tool arm](evidence/prototype/workbench.jpg)

| Side view of the arm | BO motor and gripper | Iron support and wiring |
|---|---|---|
| ![Arm](evidence/prototype/arm.jpg) | ![Tool head](evidence/prototype/tool-head.jpg) | ![Wiring](evidence/prototype/wiring.jpg) |

The photographs show the assembled prototype. See the [evidence log](evidence/README.md) for the build records. [Watch the Team 18 walkthrough](https://youtu.be/DdVladR0qsM) or [browse the photo folder](https://drive.google.com/drive/folders/1lYVMyxXHtidvWyE2sO6oIpuB8rSWLiPz?usp=drive_link).

## Mechanical design

| Supplied arm and base | Assembled gripper at the 26 mm home gap |
|---|---|
| ![Base reference](evidence/arm_base_reference.png) | ![Pinion and both rack fingers on the integrated base](evidence/arm_gripper_home.png) |

Open the [four-part STEP assembly](mechanical/parallel-gripper/export/arm_gripper_home.step) to inspect the orange pinion and the teal and blue rack fingers. A [matching STL preview](mechanical/parallel-gripper/export/arm_gripper_home_VIEW_ONLY.stl) is also available. The STEP arm has a slotted pivot detail where the reference shows a round hole. The [alternate STL preview](mechanical/parallel-gripper/export/second_armfinal_gripper_home_VIEW_ONLY.stl) uses the separate second_armfinal base mesh. Keep moving parts separate for printing.

## Vision and results

| Terminal block | Solder spool | Empty fixture |
|---|---|---|
| ![Terminal block camera sample](evidence/edge-impulse/terminal_block.20261219-000250-476269.jpg) | ![Solder spool camera sample](evidence/edge-impulse/solder_spool.20261219-004022-393600.jpg) | ![Empty fixture camera sample](evidence/edge-impulse/empty.20261219-004832-548075.jpg) |

The OV3660 image pipeline takes the centre 240 × 240 square and resizes it to 96 × 96 RGB. Three fresh frames must agree, each with a top score of at least 0.85 and a lead of 0.20 over the runner-up. Both object labels identify candidates for placement. Neither authorizes heating or fastening.

The [first documented trial without automatic class weighting](evidence/edge-impulse/baseline.png) scored 66.7% on validation and missed all empty frames. A [later int8 run with class weighting](evidence/edge-impulse/validation.png) recorded **94.7% validation accuracy** and **0.32 loss**. The displayed confusion matrix shows 16.7% of empty validation images classified as a spool. This matters because a false spool prediction could block the empty baseline or suggest a successful placement. Independent test accuracy and on-board timing remain unreported.

[Training record](EdgeImpulse/training/README.md) · [Trained C++ MCU model v1](EdgeImpulse/exports/autogrip-ps01-cpp-mcu-v1-impulse-%231.zip) · [Deployment notes](EdgeImpulse/training/EDGE_IMPULSE_GUIDE.md)

## Bill of materials and wiring

| Part | Qty | Connection or role |
|---|---:|---|
| PS01 PCB v6 | 1 | J1 takes **5 V** and GND on the shared camera and servo rail |
| AI Thinker ESP32-CAM with OV3660 | 1 | U1, camera and decision controller |
| MG90S | 4 | Base S1 GPIO13, elbow S3 GPIO15, wrist S4 GPIO2, gripper S5 GPIO4 |
| MG995 | 1 | Shoulder S2 GPIO14 |
| 220 µF 50 V capacitors | 2 | C1 and C2 |
| Probe limit switch | 1 | J5 GPIO12 and GND |
| GMOD USB-to-TTL adapter | 1 | J9, G to GND, TX to U0R, RX to U0T |
| Integrated arm base, pinion, rack A and rack B | 1 each | Printed gripper assembly |
| BO gearmotor, coupler and bit | 1 each planned | Screwdriver concept, drive electronics unresolved |
| Iron and insulated holder | 1 each planned | Separate thermal control and supply unresolved |

Servo headers use pin 1 for signal, pin 2 for +5 V and pin 3 for ground. GPIO4 is shared with the camera flash LED. Keep S5 disconnected during camera work. The v6 PCB has no dedicated motor or heater driver. See the [complete pin map and electrical notes](hardware/pcb-v6/README.md).

## Build the prototype

1. **Open the PCB.** Keep the custom footprints and library tables alongside the [KiCad project](hardware/pcb-v6/ps01_v6.kicad_pro). Review the [schematic source](hardware/pcb-v6/ps01_v6.kicad_sch), [layout source](hardware/pcb-v6/ps01_v6.kicad_pcb), [layout PDF](hardware/pcb-v6/ps01_v6_layout.pdf) and [Gerbers with drills](hardware/pcb-v6/ps01_v6-gerbers.zip). The [DRC report](docs/checks/drc.txt) flags a J5 silkscreen overlap.
2. **Prepare the arm.** Print the [integrated base](mechanical/parallel-gripper/export/arm_gripper_base_PRINT.stl), [pinion](mechanical/parallel-gripper/export/pinion.stl), [finger A](mechanical/parallel-gripper/export/rack_finger_A.stl) and [finger B](mechanical/parallel-gripper/export/rack_finger_B.stl) separately. Fit the opposing racks teeth inward and centre the pinion at the 26 mm home gap. Use the [mechanical report](mechanical/parallel-gripper/export/report.txt) for clearances. It records small tooth overlaps in CAD.
3. **Set up the camera.** In Arduino IDE use Arduino-ESP32 3.x, AI Thinker ESP32-CAM, PSRAM and Huge APP. Open [CameraWebServer](firmware/CameraWebServer/CameraWebServer.ino). Copy [the credentials template](firmware/CameraWebServer/wifi_private.h.example) to `wifi_private.h` in that folder and fill it in locally. Close JP3 during reset for flashing, then open it and reset for normal operation. Read the camera address at 115200 baud.
4. **Collect images.** Follow the [capture guide](EdgeImpulse/training/COLLECTION_QUICKSTART.md). The camera sketch and controller are separate builds. Use [CameraCapture](firmware/CameraCapture/CameraCapture.ino) for serial capture instead of Wi-Fi.
5. **Build the controller.** Open [PS01Controller.ino](firmware/PS01Controller/PS01Controller.ino) with its companion headers. The default build returns `MODEL_MISSING` and `HOLD` on vision requests. The included export is a C++ MCU library. The current sketch expects an Arduino library export of the same impulse. Follow [the Arduino export steps](EdgeImpulse/training/EDGE_IMPULSE_GUIDE.md) before changing [ModelConfig.h](firmware/PS01Controller/ModelConfig.h).
6. **Run the placement sequence.** With a model configured, send one command at a time at 115200 baud. Use `s` to classify, `t` to confirm gripper readiness, `p` to confirm pickup, `b` to capture an empty destination and `v` to observe release. Use `e` to latch a software fault and `r` to reset. [ArmSetup](firmware/ArmSetup/ArmSetup.ino) is a separate manual servo sketch. The automatic bench sketches move on startup.

### Reproduce the decision logic without a board

From the repository root in PowerShell with a C++11 compiler available, run

```powershell
g++ -std=c++11 -Wall -Wextra tools/ps01_host_demo.cpp -o tools/ps01_host_demo.exe
.\tools\ps01_host_demo.exe
```

The [host demo](tools/ps01_host_demo.cpp) uses synthetic scores. It exercises both object classes, an occupied destination, missed drops and wrong-class releases. The [controller handoff](firmware/PS01Controller/HANDOFF.md) covers the state machine, tests and event fields.

## FirmGen and design iterations

[![FirmGen project inputs including the schematic and pin map](evidence/firmgen/project-inputs.png)](evidence/firmgen/project-inputs.png)

FirmGen setup included the PS01 schematic, board configuration, README and pin map. The [FirmGen export](https://pranav-0406.github.io/Hardware_Hackathon4.0_AutoGrip/evidence/firmgen/gpio-review.html) contains the GPIO review and ten firmware tasks with dependencies. [Download the HTML file](evidence/firmgen/gpio-review.html). The public copy shortens local file paths and restores sequential task numbering. It records planning only. Separate task-list and iteration screenshots are still missing. The [engineering change log](evidence/README.md) links the actual repository revisions separately.

## Current limitations

- The classifier observes a fixed area. It cannot measure coordinates, grip force, screw torque, joint quality or electrical continuity.
- The [screwdriver tray](mechanical/OmniGrip/04_tray.step), [coupler](mechanical/OmniGrip/06_coupler.step) and [motor envelope](mechanical/OmniGrip/assembly_with_motor_envelope.step) belong to an earlier side-driver concept. The [holder mesh](mechanical/drillholder.STL) has no confirmed tool assignment.
- Mechanical fit, simultaneous servo current, flash-pin sharing, final iron mounting and heat isolation remain open. The [trial log](EdgeImpulse/results/trials.csv) is a template for measured runs.
