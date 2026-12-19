# AutoGrip PS01 | Vision-guided assembly assistant

AutoGrip is a prototype for PCB Cupid Hardware Hackathon 4.0, problem statement PS01. The intended users are small automation teams and robotics labs.

The three end effectors are a **parallel gripper for pick and place**, a **screwdriver for fastening** and a **soldering iron for joint work**. The recorded concept uses a fixed head. The final mounting arrangement and combined operation still need physical confirmation.

Start with the [engineering manual](docs/Manual.md) or [printable PDF](docs/PS01-manual.pdf). The local source register (`reference/PS01-sources/manifest.csv`) identifies the local copies of downloaded files and recovered sketches. Use the [v6 schematic](docs/PS01-schematic.pdf) and [connector table](hardware/pcb-v6/README.md). **J1 is 5 V. The archived 12 V guide applies to an earlier design.**

## Status

| Area | Current status |
|---|---|
| ESP32-CAM | OV3660 CameraWebServer previously streamed at 320 × 240. The working firmware is retained. |
| Mechanical | The team reports the final gripper and soldering-iron holder STLs have been given for 3D printing. Assembly and physical testing remain to be recorded. |
| Screwdriver | Integrated screwdriver function is planned. Its final mounting, drive, power and physical performance remain to be confirmed. |
| Edge Impulse | Model trained in Edge Impulse Studio. The current controller build has inference disabled. |
| Controller | Three-label operator-led pick and place is implemented. No trained model is enabled. |
| FirmGen | Board identification and project setup are recorded. Task-list screenshots, iteration history, exported chat and demo video remain pending. |

## Final mechanical files

| Supplied arm and base | Assembled gripper at the 26 mm home gap |
|---|---|
| ![Base reference](evidence/arm_base_reference.png) | ![Pinion and both rack fingers on the integrated base](evidence/arm_gripper_home.png) |

Open the [four-part STEP assembly](mechanical/parallel-gripper/export/arm_gripper_home.step) to inspect the orange pinion and the teal and blue rack fingers. A [matching STL preview](mechanical/parallel-gripper/export/arm_gripper_home_VIEW_ONLY.stl) is also available. The STEP arm has a slotted pivot detail where the reference shows a round hole. The [alternate STL preview](mechanical/parallel-gripper/export/second_armfinal_gripper_home_VIEW_ONLY.stl) uses the separate second_armfinal base mesh. Keep moving parts separate for printing.

The final gripper files are in [mechanical/parallel-gripper/export](mechanical/parallel-gripper/export). Printable parts include `base.stl`, `pinion.stl`, `rack_finger_A.stl` and `rack_finger_B.stl`. `arm_gripper_base_PRINT.stl` is a separate exported arm-interface base. Choose the intended assembly before printing. `gripper_assembly_home_VIEW_ONLY.stl` is an assembly preview. STEP models and a camera stand are included.

The separate [holder STL](mechanical/drillholder.STL) is the file identified in the current workspace. Confirm which tool it fits against the actual hardware. The supplied CAD report records pinion-to-rack interference of approximately 0.26–0.28 mm³ at sampled positions. Physical gear motion, tolerances, loads, mounting of all three functions, heated mounting and assembled-arm clearance require verification.

## Hardware and wiring

The [PCB v6 documentation](hardware/pcb-v6/README.md) includes KiCad source, schematic, layout, Gerbers and connector pinout. Ordered components include an ESP32-CAM, four MG90S servos, one MG995 servo, one BO motor, limit switches, relays and a GMOD USB-to-TTL adapter.

The GMOD serial connections are `G` to ESP32-CAM `GND`, `TX` to `U0R`, and `RX` to `U0T`. Confirm GMOD TX uses 3.3 V logic, and confirm VBUS voltage and current capability before using it to supply the camera's 5 V pin. Leave IO0 disconnected for normal camera operation. For flashing, connect IO0 to ground during reset, then remove the jumper and reset to run. The PCB v6 J1 input is 5 V. Servo supply capacity, the GPIO4 flash LED conflict, iron supply and thermal isolation remain unresolved.

## Edge Impulse image classification

The [collection guide](EdgeImpulse/training/COLLECTION_QUICKSTART.md) uses `terminal_block`, `solder_spool` and `empty`. Capture, preparation and the export validator use this three-class dataset. Both controller sketches use the same three labels. Review the near-duplicate warnings in the local dataset summary before deployment. A spool prediction cannot authorize heating or verify a joint.

Training is complete in Edge Impulse Studio. The local dataset snapshot contains 65 training and 35 test images. The exact Studio training split and model metrics are unrecorded. The [deployment guide](EdgeImpulse/training/EDGE_IMPULSE_GUIDE.md) describes exporting the trained model as an Arduino library. The controller expects 96 × 96 RGB input. [ModelConfig.h](firmware/PS01Controller/ModelConfig.h) currently sets `PS01_HAVE_MODEL` to 0. The camera must see the destination after the gripper withdraws for visual release verification.

## Existing software

- [CameraWebServer](firmware/CameraWebServer) contains the camera source. Wi-Fi credentials belong in private local files.
- [PS01Controller handoff](firmware/PS01Controller/HANDOFF.md) documents host checks and a no-model compile. Both object classes use the parallel gripper in the placement workflow.
- [PS01Offline](firmware/PS01Offline) is an earlier serial decision prototype. Neither sketch establishes physical gripping, screw driving or soldering operation.
- Record real captures in the [session log](EdgeImpulse/training/README.md) and physical trials in the [results template](EdgeImpulse/results/trials.csv).

## Next steps

1. Receive and inspect the printed gripper and holder. Check servo horns, fasteners, arm fit, iron fit and terminal-block dimensions.
2. Assemble and move the gripper manually. Check gear engagement, friction and jaw alignment before powered testing.
3. Review and expand the dataset.
4. Export the trained Edge Impulse model and integrate its Arduino library. Measure offline inference on the board.
5. Calibrate pick and place, and record successful and failed releases.
6. Validate the screwdriver's mounting, alignment, drive, power and torque with a prepared fixture. Validate soldering separately, including thermal protection, fume extraction, power and independent inspection or electrical testing of the joint.

## Hackathon submission

The public repository includes the project description, source and PCB documentation. The remaining submission materials are a 1–2 minute demo video showing FirmGen and the board, screenshots of FirmGen's task list and iteration history, and a reviewed FirmGen chat export. Record actual performance and limitations in the [evidence log](evidence/README.md). Keep credentials, private backups and unreviewed personal information out of the public repository.
