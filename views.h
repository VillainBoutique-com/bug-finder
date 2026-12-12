#pragma once
#include "bug_finder.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Views — all Canvas rendering functions for the Bug Finder UI.
 *
 * Screen layout (128×64 OLED):
 *   ┌──────────────────────────────┐
 *   │ [Header bar — 12px high]     │
 *   │  Mode name        ● status   │
 *   ├──────────────────────────────┤
 *   │  [Content area — 48px]       │
 *   │  (varies by view)            │
 *   ├──────────────────────────────┤
 *   │ [Footer — 4px] key hints     │
 *   └──────────────────────────────┘
 */

// ── Main Menu ─────────────────────────────────────────────────────────────────
void view_draw_main_menu(Canvas* canvas, BugFinderApp* app, uint8_t selected_idx);

// ── RF Sweep ──────────────────────────────────────────────────────────────────
// Draws a bar chart of RSSI per frequency + peak indicator
void view_draw_rf_scan(Canvas* canvas, BugFinderApp* app);

// ── BLE Scan ──────────────────────────────────────────────────────────────────
// Scrollable list of discovered BLE devices
void view_draw_ble_scan(Canvas* canvas, BugFinderApp* app);

// ── NFC/RFID Scan ─────────────────────────────────────────────────────────────
// Simple "waiting" animation + tag info on detection
void view_draw_nfc_scan(Canvas* canvas, BugFinderApp* app);

// ── IR Scan ───────────────────────────────────────────────────────────────────
// Pulse strength meter + burst counter
void view_draw_ir_scan(Canvas* canvas, BugFinderApp* app);

// ── Full Sweep ────────────────────────────────────────────────────────────────
// 4-panel dashboard: RF | BLE | NFC | IR status
void view_draw_full_sweep(Canvas* canvas, BugFinderApp* app);

// ── Alert Screen ──────────────────────────────────────────────────────────────
// Full-screen flashing alert with signal type and strength
void view_draw_alert(Canvas* canvas, BugFinderApp* app);

// ── Shared Helpers ────────────────────────────────────────────────────────────
// Draw the 12px header bar
void view_draw_header(Canvas* canvas, const char* title, bool scanning);
// Draw a horizontal RSSI bar (x, y, width, height, dbm_value, threshold_dbm)
void view_draw_rssi_bar(Canvas* canvas, uint8_t x, uint8_t y,
                        uint8_t w, uint8_t h,
                        int8_t rssi_dbm, int8_t threshold_dbm);
// Draw animated scanning dots
void view_draw_scan_anim(Canvas* canvas, uint8_t x, uint8_t y, uint32_t tick);

#ifdef __cplusplus
}
#endif
