#pragma once
#include "bug_finder.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Infrared Scanner — uses the Flipper's IR RX module in raw sampling mode.
 *
 * Hidden cameras with night vision emit bursts of 940nm IR LED light continuously.
 * In a darkened room, these bursts are detectable as repeated signal pulses.
 *
 * This scanner measures:
 *   - Pulse count per sampling window
 *   - Pulse width distribution (cameras emit uniform ~26µs bursts at ~38kHz)
 *   - Repetition rate (typically 30-60 Hz for camera frame rate)
 */

// Init IR scanner state
void ir_scanner_init(IrScannerState* state);

// Start IR RX in raw mode
bool ir_scanner_start(BugFinderApp* app);

// Stop IR scanner
void ir_scanner_stop(BugFinderApp* app);

// Sample IR input — call on timer tick (every 100ms)
// Returns true if an IR source was detected
bool ir_scanner_tick(BugFinderApp* app);

// Raw IR RX callback
void ir_scanner_rx_callback(void* ctx, bool level, uint32_t duration);

#ifdef __cplusplus
}
#endif
