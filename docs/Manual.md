# AutoGrip PS01

[Project website](https://pranav-0406.github.io/Hardware_Hackathon4.0_AutoGrip/)

[YouTube demo](https://youtu.be/DdVladR0qsM) | [GitHub](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip) | [Google Drive](https://drive.google.com/drive/folders/1lYVMyxXHtidvWyE2sO6oIpuB8rSWLiPz?usp=drive_link) | [FirmGen](https://pranav-0406.github.io/Hardware_Hackathon4.0_AutoGrip/evidence/firmgen/gpio-review.html)

The fixed-head design combines three end effectors for electronics assembly. The CAD covers individual parts and earlier alternatives.

![Arm and gripper base, supplied reference](../evidence/arm_base_reference.png)
![Arm with orange pinion, teal rack A and blue rack B](../evidence/arm_gripper_home.png)

## How the system fits together

The ESP32-CAM supplies images for a 96 x 96 RGB classifier trained in Edge Impulse Studio. The operator confirms pickup. The controller compares the destination before and after placement. The default build keeps inference disabled.

| End effector | Workpiece and role | Project material |
|---|---|---|
| Parallel gripper | Move a terminal block or spool between fixtures | Rack and pinion CAD, arm base and placement logic |
| Screwdriver | Align the bit with a terminal screw and fasten it | BO motor tray and coupler concept |
| Soldering iron | Position the tip at a prepared joint | Holder reference and mechanical requirements |

## Team Maverick | Team 18

**SSN College of Engineering**

| Team member | Department |
|---|---|
| Eeshwaranath M | Mechanical Engineering |
| Kamalesh B | Mechanical Engineering |
| Shriram S Syam | Electrical and Electronics Engineering |
| Pranav C K | Information Technology |

# PCB v6 and wiring

The [KiCad project](../hardware/pcb-v6/ps01_v6.kicad_pro) contains a two-layer, 95.1 x 72.1 mm controller board with 1.6 mm nominal thickness. Keep the symbol library, footprint folder and both library tables with the project.

**J1 takes 5 V.** The historical Downloads wiring guide shows a 12 V input with a buck converter. That circuit differs from v6, where J1 feeds the camera and servo rail directly.

## Connector map

| Header | Function | Signal or numbered pad order |
|---|---|---|
| S1 | Base, MG90S | GPIO13 |
| S2 | Shoulder, MG995 | GPIO14 |
| S3 | Elbow, MG90S | GPIO15 |
| S4 | Wrist, MG90S | GPIO2 |
| S5 | Gripper, MG90S | GPIO4, shared with the camera flash LED |
| J1 | Board input | +5 V, GND |
| J5 | Probe switch | GPIO12, GND |
| JP3 | Boot jumper | IO0, GND |
| J8 | GM007 serial | GPIO3, GPIO1, GND |
| J9 | GMOD USB to TTL | NC, GND, GPIO1, GPIO3, NC |

S1 through S5 use signal, +5 V and ground on pins 1, 2 and 3. U1 carries the ESP32-CAM. C1 and C2 are each specified as 220 uF, 50 V. The servo models listed here are the planned fit.

## Serial and camera connections

The project wiring pairs GMOD G with GND, TX with U0R and RX with U0T. JP3 pulls IO0 low at reset for flashing. Normal camera operation uses the jumper open. The camera uses IO0 for its clock. The project reserves GPIO4 for the flash during camera work and leaves S5 disconnected in that mode.

## Drawing and fabrication files

Open the [schematic PDF](PS01-schematic.pdf), [board layout PDF](../hardware/pcb-v6/ps01_v6_layout.pdf), [editable schematic](../hardware/pcb-v6/ps01_v6.kicad_sch), [PCB layout](../hardware/pcb-v6/ps01_v6.kicad_pcb) or [Gerbers and drills](../hardware/pcb-v6/ps01_v6-gerbers.zip). The connector list contains no dedicated heater or screwdriver motor output.

# Arm and parallel gripper

The original SolidWorks arm assembly includes the base, base cover, first arm, second arm, wrist and original Gripper1. Its SG90 models are geometry references. The updated gripper has separate rack fingers and an MG90S pocket.

## Part list for one gripper

| File in mechanical/parallel-gripper/export | Qty | Nominal envelope in mm |
|---|---|---|
| [base.stl](../mechanical/parallel-gripper/export/base.stl) | 1 | 74.5 x 35.2 x 20.2 |
| [pinion.stl](../mechanical/parallel-gripper/export/pinion.stl) | 1 | 21 x 21 x 7.6 |
| [rack_finger_A.stl](../mechanical/parallel-gripper/export/rack_finger_A.stl) | 1 | 43.5 x 14.9 x 27 |
| [rack_finger_B.stl](../mechanical/parallel-gripper/export/rack_finger_B.stl) | 1 | 43.5 x 14.9 x 27 |

The [integrated arm and base](../mechanical/parallel-gripper/export/arm_gripper_base_PRINT.stl) replaces the standalone base when the base is fused to the second arm. Its print envelope is 164.5 x 154.5 x 23 mm. The [arm assembly](../mechanical/parallel-gripper/export/arm_gripper_home.step) contains the integrated base, orange pinion, teal rack A and blue rack B as separate parts. The pivot has a slot in this STEP model and a round hole in the supplied reference.

The [alternate STL preview](../mechanical/parallel-gripper/export/second_armfinal_gripper_home_VIEW_ONLY.stl) uses second_armfinal_with_base.stl. The [standalone gripper](../mechanical/parallel-gripper/export/assembly_home.step) omits the arm. Print moving parts separately.

## Motion and assembly

1. Use the base as the datum. Its pocket locates the servo, with the shaft perpendicular to the rack plane.
2. Place fingers A and B in opposite guides, teeth facing the central pinion. Centre the jaws using the 26 mm home gap in the assembly model.
3. Align the 12-tooth pinion with both racks. Rotation translates the fingers equally in opposite directions. The CAD uses module 1.5 and 25 mm of travel per finger.
4. The [geometry report](../mechanical/parallel-gripper/export/report.txt) lists 1, 26 and 51 mm jaw gaps at relative pinion angles of -80, 0 and +80 degrees. These are CAD positions. The report also records 0.258 to 0.284 cubic mm of tooth overlap per rack.

## Camera support

The stand uses one each of stand_base_post.stl, stand_arm_cradle.stl and stand_strap.stl. The [stand report](../mechanical/parallel-gripper/export/camera_stand_report.txt) places the lens-side frame underside 140 mm above the table. The lens hangs below that plane.

# Screwdriver and soldering iron

## Screwdriver

The screwdriver serves the fastening step. Its mechanical chain runs from a BO geared motor through a shaft coupler to the driver bit. The [OmniGrip design notes](../mechanical/OmniGrip/README.md) describe a side-mounted concept. The rack gripper uses a different base, so the OmniGrip dimensions apply only to that concept.

| Reference component | Function and design detail |
|---|---|
| [04_tray.step](../mechanical/OmniGrip/04_tray.step) | Supports a nominal 23 x 65 x 23 mm straight gearbox |
| [06_coupler.step](../mechanical/OmniGrip/06_coupler.step) | Couples the double-D shaft to a quarter-inch hex bit |
| [Motor envelope](../mechanical/OmniGrip/assembly_with_motor_envelope.step) | Shows the motor relative to the original jaw assembly |
| [drillholder.STL](../mechanical/drillholder.STL) | Separate holder mesh, 20 x 8 x 8 model units. Tool assignment is undocumented. |

The side-driver concept puts the bit axis 45 mm from the jaw centre in wrist coordinates. This offset rotates with the wrist. The concept lists a 25 mm bit and two radial M3 retaining screws. The files do not establish a final motor driver, drive voltage, fastening torque or a combined mount.

## Soldering iron

The iron is the third end effector. Its function is to bring a heated tip to the intended terminal while the workpiece remains fixed. Its useful reference point is the tip, which differs from both the jaw centre and the screwdriver axis.

The project notes report that a holder was sent for printing. The collected sources do not identify a dedicated iron holder by filename. The generic drillholder mesh is retained separately. No clamp diameter, tool offset, heater supply, temperature controller or thermal isolation specification is assigned to that mesh.

## Scope of the controller

The Arduino controller handles visual classification and operator-confirmed placement. It has no command for bit rotation, applied torque, heater power or temperature. The three object classes cannot determine screw tightness, electrical continuity or solder quality.

# Arduino sketch guide

Each sketch is a separate Arduino program. Open its matching .ino file with the companion headers in the same folder. The project uses the AI Thinker ESP32-CAM profile, Arduino-ESP32 3.x and a 115200 baud serial console for the controller. The recorded local board identifier is ps01:esp32:esp32cam:PartitionScheme=huge_app.

## Camera and controller programs

| Sketch | What it does |
|---|---|
| [CameraWebServer](../firmware/CameraWebServer/CameraWebServer.ino) | Streams QVGA images over Wi-Fi. board_config.h selects AI Thinker. The local wifi_private.h supplies ssid and password. |
| [CameraCapture](../firmware/CameraCapture/CameraCapture.ino) | Accepts SNAP followed by a newline. Returns JPEG, a byte count and the binary payload from a converted RGB565 frame. |
| [CameraRGBTest](../firmware/CameraRGBTest/CameraRGBTest.ino) | Captures QVGA JPEGs, flashes GPIO4 and prints frame size about every two seconds. |
| [PS01Controller](../firmware/PS01Controller/PS01Controller.ino) | Main three-class controller with operator checkpoints, frame voting and serial event logs. |
| [PS01Offline](../firmware/PS01Offline/PS01Offline.ino) | Compact three-class s/b/v/r workflow. Requires the exported inference library at compile time. |
| [AutoGrip](../firmware/AutoGrip/AutoGrip.ino) | Historical serial preview for rigid and delicate objects. CameraTest is an empty placeholder. |

## Servo programs

| Sketch | Behaviour on startup and input |
|---|---|
| [ArmSetup](../firmware/ArmSetup/ArmSetup.ino) | Waits for a line. Select 1 to 5 at 1500 us. + and - adjust by 20 us within 1300 to 1700 us. x detaches and s reads J5. |
| [servosweep](../firmware/servosweep/servosweep.ino) | Automatically repeats 1500, 1000 and 2000 us on GPIO13 at 1.5 second intervals. |
| [ServoTest](../firmware/ServoTest/ServoTest.ino) | Automatically initializes five channels at 45 degrees and sweeps each to 135 degrees once. |
| [FiveAxisPose](../firmware/FiveAxisPose/FiveAxisPose.ino) | ESP32Servo sketch from sketch_dec19a. Homes at 90 degrees and loops through constrained poses with two axes moving at once. |

The automatic programs begin moving on startup. Their constants describe bench demonstrations. They do not supply calibrated limits for the assembled arm.

# Three-label controller

The [vision code](../firmware/PS01Controller/Vision.h) maps scores by label name. Each frame must contain all three names exactly once. The top score must reach 0.85 and lead the next by at least 0.20. Three fresh, distinct frames must agree. Invalid values, a missing model or disagreement result in HOLD.

| Model label | Source decision | Destination interpretation |
|---|---|---|
| terminal_block | CONFIRMED_TERMINAL_BLOCK | Matches a selected terminal block |
| solder_spool | CONFIRMED_SOLDER_SPOOL | Matches a selected spool |
| empty | HOLD at source | Required baseline before placement |

## Operator sequence

| Input | Controller response |
|---|---|
| s | Classify the source. Either object selects the parallel gripper for placement. |
| t | Record operator confirmation that the gripper is ready. |
| p | Record operator confirmation that the part has been picked up. |
| b | Observe the destination before release. Only empty advances the cycle. |
| v | After withdrawal, the expected object gives RELEASE_OBSERVED. An empty view gives MISSED_DROP and a different object gives WRONG_CLASS. |
| e / r | e latches a software fault. r resets the cycle and clears the latch. |

The [state machine](../firmware/PS01Controller/Controller.h) allows 60 seconds between steps by default. Serial EVT records carry the cycle number, command, decision, reason, expected and observed labels, probe and actuator status. A matching view establishes visual presence only.

## Model and actuator boundaries

[ModelConfig.h](../firmware/PS01Controller/ModelConfig.h) ships with PS01_HAVE_MODEL set to 0. Vision commands report MODEL_MISSING until a real model is configured. The board adapter reports ACTUATION_DISABLED. The gripper request is a software event. The [servo layer](../firmware/PS01Controller/ServoHal.h) and [calibration slots](../firmware/PS01Controller/Calibration.h) are separate from this decision flow.

# Edge Impulse training and results

## Image pipeline

The OV3660 supplies a 320 x 240 frame. [PrepareImages.py](../tools/PrepareImages.py) crops the centre square from x=40 through 279 and y=0 through 239. Nearest-neighbour resizing produces 96 x 96 RGB input. The controller uses the same pixel centres.

| Class | Training images | Test images |
|---|---|---|
| terminal_block | 50 | 20 |
| solder_spool | 35 | 10 |
| empty | 18 | 13 |
| Total | 103 | 43 |

The local preparation folder contains 146 images. An earlier Studio upload mixed the splits and was discarded. The final Studio split is unconfirmed. The local summary flags 13 near-duplicate pairs between the training and test sets, so fresh empty-fixture images are important for independent evaluation.

1. [Capture WiFi](../Capture%20WiFi.cmd) uses CameraWebServer. [Serial Capture](../Serial%20Capture.cmd) uses CameraCapture. The [collection notes](../EdgeImpulse/training/COLLECTION_QUICKSTART.md) explain class and split selection.
2. [Prepare Photos](../Prepare%20Photos.cmd) produces data/train-96.zip and data/test-96.zip. The [Edge Impulse guide](../EdgeImpulse/training/EDGE_IMPULSE_GUIDE.md) covers RGB transfer learning and Arduino library export.
3. The trained C++ model is attached to this manual. See page 8 for the package contents and Arduino integration notes.

## Quantized model results

An [earlier run](../evidence/edge-impulse/baseline.png) without automatic class weighting recorded 66.7% validation accuracy and missed every empty frame. With class weighting enabled, the [Studio validation screen](../evidence/edge-impulse/validation.png) shows 94.7% accuracy and 0.32 loss for an int8 MobileNetV1 classifier. Its settings show 40 training cycles, a 0.0005 learning rate and a 20% validation split.

The model classified 83.3% of empty validation frames correctly and labelled the remaining 16.7% as solder spools. Both object classes had 100% recall on that validation split. A false spool prediction can affect the placement decision. These figures describe validation within Studio. Independent test results and measured board runtime are unavailable.

See [the training log](../EdgeImpulse/training/README.md) for the screenshots and [the evidence record](../evidence/README.md) for project history.

# Edge Impulse model attachment

The [AutoGrip-PS01 C++ MCU export](../EdgeImpulse/exports/autogrip-ps01-cpp-mcu-v1-impulse-%231.zip) contains the trained classifier and Edge Impulse inference SDK. The original ZIP is embedded in the PDF.

## Retrieve the model

Open the downloaded PDF in a reader that supports embedded files. Open the Attachments panel, select the ZIP below and choose Save Attachment. If your viewer hides attachments, the same file is available in the local project under EdgeImpulse/exports/.

**autogrip-ps01-cpp-mcu-v1-impulse-#1.zip**

| Export property | Value |
|---|---|
| Project | AutoGrip-PS01 |
| Deployment | Version 1, impulse 1 |
| Input | Camera image, 96 x 96 pixels |
| Label order | empty, solder_spool, terminal_block |
| Format | C++ MCU library with compiled model |
| Size | 6,391,534 bytes |

## Inside the ZIP

| Path | Contents |
|---|---|
| README.txt | Project and integration notes |
| CMakeLists.txt | CMake build instructions |
| model-parameters/ | Input dimensions, class names and model settings |
| edge-impulse-sdk/ | Signal processing and inference code |
| tflite-model/ | Compiled model source and headers |

## Arduino integration

The current sketch expects an Edge Impulse Arduino library with an inferencing header. This C++ MCU package uses a different layout. To use the existing sketch, export the same impulse as an Arduino library and run tools/CheckEdgeImpulseExport.py on that Arduino ZIP.

Install the Arduino library, set PS01_MODEL_HEADER to its header name and enable PS01_HAVE_MODEL for the model build. The current firmware still has inference disabled.

# Team Maverick and the prototype

![Team 18 from SSN College of Engineering with AutoGrip](../evidence/prototype/team.jpg)

![ESP32-CAM stand, controller PCB and assembled arm](../evidence/prototype/workbench.jpg)

# Three end effectors

![Side view of the arm](../evidence/prototype/arm.jpg)

![BO motor and gripper](../evidence/prototype/tool-head.jpg)

![Iron support and wiring](../evidence/prototype/wiring.jpg)

The yellow gearmotor sits alongside the servo-driven parallel gripper. A separate support holds the soldering iron at an angle to the gripper. The photographs document the physical arrangement. They do not establish gripping force, fastening torque or thermal performance.

# Project links and demo

The FirmGen chat records a GPIO review and ten planned firmware tasks with dependencies. The public copy uses relative source paths and sequential task numbers. Hardware tests and implementation are outside the scope of this review.

- [YouTube demo](https://youtu.be/DdVladR0qsM)
- [Team photos on Google Drive](https://drive.google.com/drive/folders/1lYVMyxXHtidvWyE2sO6oIpuB8rSWLiPz?usp=drive_link)
- [GitHub repository](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip)
- [FirmGen GPIO review](https://pranav-0406.github.io/Hardware_Hackathon4.0_AutoGrip/evidence/firmgen/gpio-review.html)
- [Project website](https://pranav-0406.github.io/Hardware_Hackathon4.0_AutoGrip/)
- [Arduino firmware](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip/tree/main/firmware)
- [KiCad source and Gerbers](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip/tree/main/hardware/pcb-v6)
- [Gripper CAD and print files](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip/tree/main/mechanical/parallel-gripper/export)
- [Edge Impulse training record](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip/blob/main/EdgeImpulse/training/README.md)
- [Trained model ZIP](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip/raw/refs/heads/main/EdgeImpulse/exports/autogrip-ps01-cpp-mcu-v1-impulse-%231.zip)
- [FirmGen setup screenshot](https://pranav-0406.github.io/Hardware_Hackathon4.0_AutoGrip/evidence/firmgen/project-inputs.png)
- [Project evidence](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip/tree/main/evidence)
