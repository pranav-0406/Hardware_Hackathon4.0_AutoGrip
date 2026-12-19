# AutoGrip submission evidence

## Project records

| Area | Available record | What it establishes |
|---|---|---|
| FirmGen | [Schematic and source selection](firmgen/project-inputs.png) | Project inputs and [exported GPIO review](https://pranav-0406.github.io/Hardware_Hackathon4.0_AutoGrip/evidence/firmgen/gpio-review.html) with ten planned tasks. No separate iteration screenshots are available. |
| Mechanical | [Base reference](arm_base_reference.png) and [assembled CAD view](arm_gripper_home.png) | The integrated base, pinion and opposing rack fingers in the design |
| Electronics | [Schematic](../docs/PS01-schematic.pdf) and [board layout](../hardware/pcb-v6/ps01_v6_layout.pdf) | PCB v6 connector assignments and geometry |
| Camera | [Terminal block](edge-impulse/terminal_block.20261219-000250-476269.jpg), [spool](edge-impulse/solder_spool.20261219-004022-393600.jpg), [empty](edge-impulse/empty.20261219-004832-548075.jpg) | Representative camera inputs for the three classes |
| Edge Impulse | [Unweighted](edge-impulse/baseline.png) and [weighted](edge-impulse/validation.png) | Two Studio validation runs |
| Controller | [Host demo](../tools/ps01_host_demo.cpp) and [tests](../tests/controller_test.cpp) | Decision logic with synthetic scores and simulated operator events |

## Engineering change log

These links identify Git commits. They do not represent FirmGen task history.

| Revision | Change |
|---|---|
| [6105200](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip/commit/6105200) | Added PCB v6, camera source and decision tests |
| [0c6ca1a](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip/commit/0c6ca1a) | Added the host controller and export checks |
| [8fc9fa8](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip/commit/8fc9fa8) | Aligned the two controllers and image tools with the three Edge Impulse labels |
| [3a08ff4](https://github.com/pranav-0406/Hardware_Hackathon4.0_AutoGrip/commit/3a08ff4) | Added the integrated arm assembly with the pinion and rack fingers |

## Physical build and walkthrough

[Project website](https://pranav-0406.github.io/Hardware_Hackathon4.0_AutoGrip/) · [Team](prototype/team.jpg) · [Workbench](prototype/workbench.jpg) · [Arm](prototype/arm.jpg) · [Tool head](prototype/tool-head.jpg) · [Wiring](prototype/wiring.jpg)

[Watch the demo](https://youtu.be/DdVladR0qsM) or [open the Google Drive gallery](https://drive.google.com/drive/folders/1lYVMyxXHtidvWyE2sO6oIpuB8rSWLiPz?usp=drive_link). The [trial sheet](../EdgeImpulse/results/trials.csv) is available for physical results. The CAD images and classifier samples above are separate from the hardware photographs.
