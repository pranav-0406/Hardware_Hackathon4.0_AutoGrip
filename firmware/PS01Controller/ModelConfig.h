#pragma once
// Edge Impulse model selection. Default: NO MODEL (every s/b/v step reports MODEL_MISSING and HOLD).
//
// To enable inference AFTER the real trained model ZIP exists:
//  1. Run tools/CheckEdgeImpulseExport.py <zip> and read its report.
//  2. Install the ZIP in the Arduino IDE (Sketch > Include Library > Add .ZIP Library).
//  3. Set PS01_HAVE_MODEL to 1 and PS01_MODEL_HEADER to the exact header name the checker prints.
//  4. Compile first (tools/CheckEdgeImpulseExport.py prints the command), and record flash/RAM.
// Do not enable this with a placeholder or demo model: results would not be real inference.
#define PS01_HAVE_MODEL 0
// #define PS01_MODEL_HEADER <PS01_inferencing.h>   // replace with the real name from the export
