# AutoGrip · PS01 adaptive gripper vision | PCB Cupid Hardware Hackathon 4.0

[PCB and wiring](hardware/pcb-v6/README.md) · [Board layout](hardware/pcb-v6/ps01_v6_layout.pdf) · [Camera firmware](firmware/CameraWebServer) · [Offline sketch](firmware/PS01Offline) · [Evidence log](evidence/README.md)

A workbench operator needs to pick different parts without choosing the wrong gripper or assuming every drop succeeded. This prototype uses one OV3660 camera to recommend an end effector for a known part, then checks for a visible change at the destination. The intended users are small automation teams and robotics labs.

**Current state** — The ESP32-CAM served a 320×240 JPEG on 17 Dec 2026. The working CameraWebServer is still on the board. Local software tests passed. No labelled captures, trained model, board inference results or motor integration yet. The separate offline sketch makes automatic decisions at operator-triggered checkpoints and prints them over serial. It cannot move the robot.

## System design

```mermaid
flowchart LR
    A[OV3660 QVGA] --> B[96 × 96 RGB crop]
    B --> C[Edge Impulse classifier]
    C --> D{Three confident frames agree?}
    D -->|No| H[HOLD]
    D -->|Yes| E{Object class}
    E -->|Rigid| F[V-jaw]
    E -->|Delicate| G[Flexible tool]
    E -->|Other or empty| H
    F --> V[Check empty destination before drop]
    G --> V
    V --> W{Expected class after drop?}
    V -->|Occupied or uncertain| H
    W -->|Yes| R[Release observed]
    W -->|No| H
```

The diagram shows the intended cycle. Mechanical CAD, arm assembly instructions and motor calibration are pending. The current firmware reports decisions over serial.

## 1. CraftifAI FirmGen progress

FirmGen matched the connected chip to the classic ESP32 target. The AutoGrip_PS01 workspace shows the PS01 controller schematic. Chip detection alone does not establish camera, memory or motor performance. See the [engineering log](evidence/README.md) for the remaining tests and submission evidence.

Proposed next FirmGen task

> Review the PS01 v6 schematic against the GPIO assignments. Map camera clock and servo PWM resources, investigate the GPIO4 conflict and identify boot hazards. Plan an isolated switch debounce test using simulated contact bounce. Specify expected transitions, failure cases and acceptance criteria. Leave the camera and motors untouched.

1. Screenshot the generated task list before editing. Compare its suggested pins, preprocessing and failure handling against the source below.
2. Run a bench test. Give FirmGen the actual error or unexpected result and ask for a targeted change and retest. Save screenshots of the iteration history and measured outcome, including any Live Intelligence deployment phases used.
3. Record what you kept or rejected in [the evidence log](evidence/README.md). The plan above is a prompt suggestion, not an exported conversation.

## 2. Assemble and frame the station

The [final PS01 PCB v6](hardware/pcb-v6/README.md) includes the editable KiCad project, schematic, custom libraries, [layout PDF](hardware/pcb-v6/ps01_v6_layout.pdf), [Gerber and drill ZIP](hardware/pcb-v6/ps01_v6-gerbers.zip) and a connector map. Review the GPIO4 flash LED and S5 tool servo overlap before connecting the arm. The following table covers the vision bench.

| Quantity | Item | Connection or purpose |
|---|---|---|
| 1 | AI Thinker ESP32-CAM with PSRAM and OV3660 | Camera ribbon seated in onboard connector |
| 1 each | GM007 USB adapter, data cable, PC | Seat module in matching adapter orientation with USB disconnected, then connect USB. Last port COM8, serial 115200 |
| 1 each | Stable mount, matte marked pad, diffuse lamp | Keep height, background and exposure conditions reproducible |
| 2 proposed | A V-jaw and B flexible tool | Confirm real tool compatibility before assigning labels. No actuator wiring in this build |
| Several | Known parts, confusing distractors | Include different instances, orientations and lighting sessions |

Onboard camera GPIOs from CameraWebServer/camera_pins.h are D0–D7 = 5, 18, 19, 21, 36, 39, 34, 35. XCLK = 0, PCLK = 22, VSYNC = 25, HREF = 23, SDA = 26, SCL = 27, PWDN = 32, RESET = -1. No extra camera jumpers. Flash LED GPIO 4 stays unused in the offline sketch.

1. Keep the current firmware. On the camera network, open the HTTP address shown in the boot log at 115200. The router client list can also help locate the board. Use **Find Camera Port.cmd** if needed.
2. Point straight down. Put a printed word and a small part at working height. Check focus on **Get Still**. Keep the part inside the middle 240×240 pixels, excluding 40 pixels on each side. Remove hands, faces, clutter and glare. Keep the pad visible after withdrawal.
3. Use QVGA 320×240, XCLK 20 MHz, JPEG quality 10, brightness +1, saturation −2, vertical flip on, mirror off and LED off. These match the observed server settings. Stop Stream before still capture.
4. For the simplest demo, pick from the pad and return to the **same marked pad**. With separate stations, the destination must occupy the same crop at both verification checkpoints. Collect examples from both views. A fixed camera looking only at the source cannot verify a drop elsewhere.

## 3. Collect the dataset

The draft mapping comes from AutoGrip. Test each real part with the team before deciding its class. A photo cannot measure stiffness. If two visually identical parts need different tools, add a visible identifier or exclude both from automatic selection.

| Label | Photograph | Selection |
|---|---|---|
| rigid | Known parts approved for the V-jaw | A |
| delicate | Known parts approved for the flexible tool | B |
| empty | Clear visible pad under varied lighting | HOLD |
| other | Distractors, multiple objects, occlusion, partially visible parts and tool in view | HOLD |

1. From this folder run `python -m pip install -r tools/requirements.txt` if Pillow is missing. Double-click **Capture WiFi.cmd**. Enter the IP, one label and **train**.
2. Press Enter with the scene still. Open `data/preview.png` at high zoom. It shows the actual 96×96 model crop. Confirm with **y** only if framed and labelled correctly. Each capture requests three frames and keeps the last. Reposition the object each time. Press **q** and relaunch to switch classes.
3. Start with 5 training examples per class and inspect them. Then aim for roughly 80 training and 20 test images per class as a starting experiment. Balance backgrounds and lighting across labels. Change physical instances or use an independent session for **test**. Keep consecutive views of one setup together. Keep a session log in [training](TinyML/training/README.md).
4. Review originals under `data/train/<label>` and `data/test/<label>`. Run **Prepare Photos.cmd**. Wait for **Updated train-96.zip and test-96.zip**. Missing classes, bad labels, wrong dimensions and identical crops across labels or splits stop export. Near duplicates still require human review. Never use stale archives after a failed run.
5. Extract each ZIP to a fresh, separate folder. The PNGs use a centre crop and nearest-neighbour sampling to match the microcontroller. Older bilinear exports should be regenerated. Leave the optional custom crop unused for this sketch.

## 4. Train and validate in Edge Impulse

1. Create an image classification project in [Studio](https://studio.edgeimpulse.com/). Under **Data acquisition → Upload data**, select only the extracted training PNGs. Choose **Training** and infer labels from filenames. Check that `rigid.123.png` becomes `rigid`. Repeat for the held-out PNGs with **Testing**. Verify counts against the local report. Upload only reviewed pad images.
2. In **Create impulse**, use 96×96 image input, **Image** processing and **Transfer Learning (Images)**. Save. Choose **RGB**, save parameters and generate features. Inspect examples in mixed clusters for label errors.
3. Start with **MobileNetV1 96×96 0.25**, 20 training cycles, learning rate 0.0005 and 20% validation inside training if available. These are trial settings. Record actual settings, class counts and model version. Use realistic brightness and rotation variation if needed.
4. Review validation mistakes, especially delicate → rigid and other → either tool. Add distinct examples to training. Tune confidence using validation only. Compare float and quantized int8 performance and memory estimates.
5. Freeze the candidate and run **Model testing → Classify all** on the held-out set with int8 selected where offered. Save the confusion matrix, per-class recall and mistakes. If you tune using those outcomes, reserve a fresh final test session. Studio classification accuracy alone cannot validate a release sequence.

See the [Edge Impulse image tutorial](https://docs.edgeimpulse.com/tutorials/end-to-end/image-classification), [transfer learning options](https://docs.edgeimpulse.com/studio/projects/learning-blocks/blocks/transfer-learning-images) and [model testing guide](https://docs.edgeimpulse.com/studio/projects/model-testing).

## 5. Build offline without losing capture

1. Keep CameraWebServer unchanged. Its recovered source copy has not been reflashed. Local `private-backup/` contains cached Arduino binaries and hashes, not a readback of the board. They may embed credentials. Never publish them. To rebuild the server on a fresh checkout, create a private `firmware/CameraWebServer/wifi_private.h` defining `const char *ssid` and `const char *password` with local values.
2. In **Deployment**, build the quantized **Arduino library** ZIP. Keep it in `TinyML/exports/`. Install with Arduino IDE **Sketch → Include Library → Add .ZIP Library**. Record the export version and SHA-256. Keep deployment notes in `TinyML/deployment/`.
3. Open [PS01Offline.ino](firmware/PS01Offline/PS01Offline.ino). Replace `PS01_inferencing.h` with the actual generated header name inside the ZIP. Use the local AI Thinker ESP32-CAM profile `ps01:esp32:esp32cam`, ESP32 core 3.3.13, PSRAM enabled, Huge APP, 115200 upload. This sketch uses the bounded JPEG decoder in that core. Verify before upload. Check flash fit and remaining memory. If memory is tight, try a smaller MobileNet width and repeat testing.
4. Prefer a second matching board. Uploading to the original replaces the running server. Finish data collection and verify a recovery build before changing it. To resume capture, upload CameraWebServer with the private header and original board profile, then check the IP and QVGA still again.
5. Disconnect networking for the demo. Open Serial Monitor at 115200. Test a red card at the centre with **s**, then reset with **r**. In `rgb=RRGGBB` red should exceed blue. Check a blue card too. If reversed, toggle `swapRedBlue`, rebuild and retest. JPEG decoders may differ slightly.

## 6. Run one cycle and test failures

Send one lowercase character at a time. Wait for each result. Each step requires three agreeing frames, score ≥0.85 and lead ≥0.20. These provisional values need validation. A failed check resets the cycle. Allow less than 60 seconds between steps.

| Command | Scene after arm clears | Expected output |
|---|---|---|
| s | One approved object | SELECT_A_V_JAW or SELECT_B_FLEXIBLE |
| b | After pick, before dropping, show empty destination | BASELINE_EMPTY |
| v | After opening tool and retracting, show destination again | RELEASE_OBSERVED only for the selected class |
| r | Cancel at any point | HOLD and reset |

A matching class appearing on a previously empty pad is visual evidence of delivery. Another object of the same class can fool it. It cannot prove identity, grip force or detachment outside the view. Never infer release from an empty source alone. Require independent feedback for physical actuation.

Repeat with both tools, no drop, occupied baseline, wrong class, hand obstruction, new objects, shadows, timeout and missing baseline. Record [real trials](TinyML/results/trials.csv). Report wrong tool selections per known trial, unknown selections per unknown trial, false confirmations per failed drop, missed confirmations per successful drop, HOLD frequency and median/worst step time. Record free heap and PSRAM across repeated cycles. Stop on any false confirmation and investigate before relying on it.

## 7. Reproduce software checks

Run these from the project root in PowerShell with Python, Pillow and g++ installed.

```powershell
python -m unittest discover -s tests
g++ -std=c++11 tests/decision.cpp -o tests/decision.exe
.\tests\decision.exe
```

The Python tests use temporary synthetic images for export, duplicate rejection and all 9,216 sample locations. The C++ assertions exercise the [decision rules](firmware/PS01Offline/Decision.h). Neither measures model accuracy. The ESP32 camera sketch was compile-checked with a temporary model interface only. A real export and board run are pending.

Other source folders remain available. CameraCapture and **Serial Capture.cmd** are an alternative requiring different firmware. CameraRGBTest is a diagnostic and AutoGrip is the older manual serial preview. Leave them off the working camera during collection.

## 8. Hackathon submission

This repository tracks the build and the remaining submission materials.

| README evidence required | Status |
|---|---|
| 1–2 minute demo beginning with FirmGen and showing firmware on the board | Pending video link |
| FirmGen task list, generated plan and iteration history | Pending screenshots |
| FirmGen project chat via Home → Export Chat, rightmost control | Pending reviewed export in evidence/ |
| Problem, users, build, wiring, BOM, limitations and source | Above, final tool hardware still to confirm |
| Test results and measured failure cases | Pending board and Studio runs |

See the [demo timeline and judging checklist](evidence/README.md).
