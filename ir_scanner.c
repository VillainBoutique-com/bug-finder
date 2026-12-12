#include "ir_scanner.h"
#include <furi_hal_infrared.h>
#include <infrared/worker/infrared_worker.h>

// Camera IR LEDs typically pulse at:
//   - 38 kHz carrier frequency → ~26 µs half-period
//   - Frame rate repetition: 25–60 Hz
//   - Minimum burst count over 100ms window to classify as camera: 3

#define IR_SAMPLE_WINDOW_MS     100
#define IR_MIN_PULSE_WIDTH_US   10      // Below this = noise
#define IR_MAX_PULSE_WIDTH_US   5000    // Above this = remote control, not camera
#define IR_MIN_BURSTS_TO_ALERT  3       // Min bursts in window to alert

// Per-tick counters — updated by RX callback
static volatile uint32_t ir_pulse_count     = 0;
static volatile uint32_t ir_last_pulse_us   = 0;
static volatile bool     ir_callback_active = false;

// ─── Init ─────────────────────────────────────────────────────────────────────
void ir_scanner_init(IrScannerState* state) {
    memset(state, 0, sizeof(IrScannerState));
}

// ─── RX Callback (ISR context) ────────────────────────────────────────────────
void ir_scanner_rx_callback(void* ctx, bool level, uint32_t duration) {
    UNUSED(ctx);

    // We're interested in falling edges (end of pulse)
    if(!level && ir_callback_active) {
        if(duration >= IR_MIN_PULSE_WIDTH_US &&
           duration <= IR_MAX_PULSE_WIDTH_US) {
            ir_pulse_count++;
            ir_last_pulse_us = duration;
        }
    }
}

// ─── Start ───────────────────────────────────────────────────────────────────
bool ir_scanner_start(BugFinderApp* app) {
    ir_pulse_count     = 0;
    ir_last_pulse_us   = 0;
    ir_callback_active = true;

    // Set IR RX pin and attach raw callback
    furi_hal_infrared_async_rx_set_capture_isr_callback(ir_scanner_rx_callback, app);
    furi_hal_infrared_async_rx_start();

    app->ir.scanning = true;
    FURI_LOG_I("BugFinder", "IR scanner started");
    return true;
}

// ─── Stop ────────────────────────────────────────────────────────────────────
void ir_scanner_stop(BugFinderApp* app) {
    if(!app->ir.scanning) return;
    
    ir_callback_active = false;
    furi_hal_infrared_async_rx_stop();
    furi_hal_infrared_async_rx_set_capture_isr_callback(NULL, NULL);
    app->ir.scanning = false;
    FURI_LOG_I("BugFinder", "IR scanner stopped");
}

// ─── Tick (called every IR_SAMPLE_WINDOW_MS) ─────────────────────────────────
bool ir_scanner_tick(BugFinderApp* app) {
    if(!app->ir.scanning) return false;

    // Snapshot and reset counter atomically
    uint32_t count = ir_pulse_count;
    ir_pulse_count = 0;

    app->ir.burst_count    = count;
    app->ir.last_burst_us  = ir_last_pulse_us;

    bool detected = (count >= IR_MIN_BURSTS_TO_ALERT);
    app->ir.detected = detected;

    if(detected) {
        FURI_LOG_I("BugFinder", "IR bursts detected: %lu in %dms", count, IR_SAMPLE_WINDOW_MS);

        SignalHit h = {0};
        h.type         = SignalTypeIR;
        h.strength_dbm = 0;
        h.timestamp_ms = furi_get_tick();
        h.level        = (count > 10) ? AlertHigh : AlertMedium;
        snprintf(h.description, sizeof(h.description),
                 "IR source: %lu pulses/100ms", count);

        bug_finder_record_hit(app, &h);
        bug_finder_trigger_alert(app, &h);
    }

    return detected;
}
