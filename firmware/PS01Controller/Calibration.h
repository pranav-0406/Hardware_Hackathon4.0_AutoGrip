#pragma once
// Per-axis calibration slots for ServoHal. EVERY SLOT IS INVALID ON PURPOSE.
// Nothing here is a measurement: mechanical CAD and the assembled arm are not
// available yet, so no limit, start pose, slew rate, direction or tool pose is
// guessed. ServoHal::enable() refuses to run while any slot is invalid.
//
// For each axis, measure on the assembled arm with the servo horn free to move
// and power limited, then record (and review) before setting valid = true:
//   minUs / maxUs  mechanical safe pulse bounds (inside the generic 500..2500 us guard)
//   startUs        pulse the servo will jump to the moment outputs are enabled
//   maxUsPerS      slew limit that the structure and supply tolerate
// Also required before any actuation (ServoHal gates): supply capacity and stall
// current under simultaneous motion, GPIO2/12/15 startup behaviour, and the
// GPIO4 flash-LED / tool-servo (S5) conflict.
#include "ServoHal.h"

namespace ps01 {

inline void loadCalibration(ServoHal &) {
  // Intentionally empty. Call hal.setCalibration(axis, cal) with measured values
  // once they exist; do not add placeholder numbers here.
}

}  // namespace ps01
