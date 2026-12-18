# AutoGrip PS01 | Vision-guided assembly assistant

AutoGrip is a prototype for PCB Cupid Hardware Hackathon 4.0, problem statement PS01. The intended users are small automation teams and robotics labs.

The current design uses **one fixed head with three functions**: a parallel gripper, a screwdriver and a soldering iron. The intended demonstration picks and places a two-position terminal block, positions the screwdriver for fastening, and positions the iron at a prepared terminal. No end-effector exchange is planned. Vision is intended to identify the connector and support release verification. Classification alone cannot establish object coordinates, grip force, screw tightness, solder quality or electrical continuity.

## Status

| Area | Current status |
|---|---|
| ESP32-CAM | OV3660 CameraWebServer previously streamed at 320 × 240. The working firmware is retained. |
| Mechanical | The team reports the final gripper and soldering-iron holder STLs have been given for 3D printing. Assembly and physical testing remain to be recorded. |
| Screwdriver | Integrated screwdriver function is planned. Its final mounting, drive, power and physical performance remain to be confirmed. |
| TinyML | Terminal block is the proposed first product. Image collection, training, deployment and board inference are pending. |
| Controller | The available software prototype needs to be adapted to the fixed head and tested on the board with a real model. |
| FirmGen | Board identification and project setup are recorded. Task-list screenshots, iteration history, exported chat and demo video remain pending. |

## Final mechanical files

The final gripper files are in [mechanical/parallel-gripper/export](mechanical/parallel-gripper/export). Printable parts include `base.stl`, `pinion.stl`, `rack_finger_A.stl` and `rack_finger_B.stl`. `arm_gripper_base_PRINT.stl` is a separate exported arm-interface base. Choose the intended assembly before printing. `gripper_assembly_home_VIEW_ONLY.stl` is an assembly preview. STEP models and a camera stand are included.

The separate [holder STL](mechanical/drillholder.STL) is the file identified in the current workspace. Confirm which tool it fits against the actual hardware. The supplied CAD report records pinion-to-rack interference of approximately 0.26–0.28 mm³ at sampled positions. Physical gear motion, tolerances, loads, mounting of all three functions, heated mounting and assembled-arm clearance require verification.

## Hardware and wiring

The [PCB v6 documentation](hardware/pcb-v6/README.md) includes KiCad source, schematic, layout, Gerbers and connector pinout. Ordered components include an ESP32-CAM, four MG90S servos, one MG995 servo, one BO motor, limit switches, relays and a GMOD USB-to-TTL adapter.

The GMOD serial connections are `G` to ESP32-CAM `GND`, `TX` to `U0R`, and `RX` to `U0T`. Confirm GMOD TX uses 3.3 V logic, and confirm VBUS voltage and current capability before using it to supply the camera's 5 V pin. Leave IO0 disconnected for normal camera operation. For flashing, connect IO0 to ground during reset, then remove the jumper and reset to run. The PCB v6 J1 input is 5 V. Servo supply capacity, the GPIO4 flash LED conflict, iron supply and thermal isolation remain unresolved.

## Dataset and model

The proposed label for the connector is `terminal_block`, with `empty` for a clear inspection area and `other` for representative unsupported or obstructed scenes. Add other classes when their intended actions are defined. Place the part in a known fixture and collect real ESP32-CAM photos at the final viewing angle. Vary position within the fixture, rotation, lighting and physical samples. Inspect the centre 96 × 96 crop before collecting a full dataset. Reserve separate sessions and, where possible, different parts for testing. About 80 training and 20 testing photos per class is an initial target, not an accuracy guarantee.

**Implementation gap:** [CaptureWiFi.py](tools/CaptureWiFi.py), [PrepareImages.py](tools/PrepareImages.py), the controller and [export validator](tools/CheckEdgeImpulseExport.py) do not yet support `terminal_block`. Update and test their label handling consistently before collecting under the new label or deploying a new model. Preserve existing images and labels.

The intended Edge Impulse workflow is image classification with an image processing block and transfer learning. Start at 96 × 96 RGB, evaluate a compact model and review independent test errors. Export a quantized Arduino library and measure memory and inference time on the actual board. The camera must see the destination after the gripper withdraws for visual release verification.

## Existing software

- [CameraWebServer](firmware/CameraWebServer) contains the camera source. Wi-Fi credentials belong in private local files.
- [PS01Controller handoff](firmware/PS01Controller/HANDOFF.md) documents host checks and a no-model compile. The prototype needs a fixed-head workflow and updated class mapping.
- [PS01Offline](firmware/PS01Offline) is an earlier serial decision prototype. Neither sketch establishes physical gripping, screw driving or soldering operation.
- Record real captures in the [session log](TinyML/training/README.md) and physical trials in the [results template](TinyML/results/trials.csv).

## Next steps

1. Receive and inspect the printed gripper and holder. Check servo horns, fasteners, arm fit, iron fit and terminal-block dimensions.
2. Assemble and move the gripper manually. Check gear engagement, friction and jaw alignment before powered testing.
3. Update the capture and controller labels, then collect and review representative images.
4. Train and independently evaluate the Edge Impulse model. Measure offline inference on the board.
5. Calibrate pick and place, and record successful and failed releases.
6. Validate the screwdriver's mounting, alignment, drive, power and torque with a prepared fixture. Validate soldering separately, including thermal protection, fume extraction, power and independent inspection or electrical testing of the joint.

## Hackathon submission

The public repository includes the project description, source and PCB documentation. The remaining submission materials are a 1–2 minute demo video showing FirmGen and the board, screenshots of FirmGen's task list and iteration history, and a reviewed FirmGen chat export. Record actual performance and limitations in the [evidence log](evidence/README.md). Keep credentials, private backups and unreviewed personal information out of the public repository.
