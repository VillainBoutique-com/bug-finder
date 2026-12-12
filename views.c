#include "views.h"
#include "rf_scanner.h"
#include "ble_scanner.h"
#include <gui/canvas.h>
#include <gui/elements.h>
#include <furi.h>

// ─── Layout Constants ─────────────────────────────────────────────────────────
#define SCREEN_W    128
#define SCREEN_H    64
#define HEADER_H    12
#define FOOTER_H    10
#define CONTENT_Y   (HEADER_H + 1)
#define CONTENT_H   (SCREEN_H - HEADER_H - FOOTER_H - 2)

// ─── Menu Items ───────────────────────────────────────────────────────────────
static const char* MENU_ITEMS[] = {
    " RF Sweep",
    " BLE Scan",
    " NFC/RFID",
    " IR Scan",
    " FULL SWEEP",
};
#define MENU_ITEM_COUNT 5

// ─── Shared: Header ───────────────────────────────────────────────────────────
void view_draw_header(Canvas* canvas, const char* title, bool scanning) {
    // Black header bar
    canvas_set_color(canvas, ColorBlack);
    canvas_draw_box(canvas, 0, 0, SCREEN_W, HEADER_H);

    // White text
    canvas_set_color(canvas, ColorWhite);
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str(canvas, 3, 9, title);

    // Animated dot in top-right
    if(scanning) {
        uint32_t tick = furi_get_tick();
        uint8_t  phase = (tick / 400) % 3;
        uint8_t  dot_x = SCREEN_W - 10;
        for(uint8_t i = 0; i <= phase; i++) {
            canvas_draw_dot(canvas, dot_x + i * 3, 6);
        }
    }
}

// ─── Shared: RSSI Bar ─────────────────────────────────────────────────────────
void view_draw_rssi_bar(Canvas* canvas, uint8_t x, uint8_t y,
                        uint8_t w, uint8_t h,
                        int8_t rssi_dbm, int8_t threshold_dbm) {
    // Background frame
    canvas_set_color(canvas, ColorBlack);
    canvas_draw_frame(canvas, x, y, w, h);

    // RSSI ranges from -120 to 0 dBm
    int16_t clamped = rssi_dbm < -120 ? -120 : (rssi_dbm > 0 ? 0 : rssi_dbm);
    uint8_t fill    = (uint8_t)(((int32_t)(clamped + 120) * (w - 2)) / 120);

    if(fill > 0) {
        canvas_draw_box(canvas, x + 1, y + 1, fill, h - 2);
    }

    // Threshold marker line
    int16_t thr_clamped = threshold_dbm < -120 ? -120 : threshold_dbm;
    uint8_t thr_x = x + 1 + (uint8_t)(((int32_t)(thr_clamped + 120) * (w - 2)) / 120);
    canvas_set_color(canvas, ColorWhite);
    canvas_draw_line(canvas, thr_x, y + 1, thr_x, y + h - 2);
    canvas_set_color(canvas, ColorBlack);
}

// ─── Shared: Scan Anim Dots ───────────────────────────────────────────────────
void view_draw_scan_anim(Canvas* canvas, uint8_t x, uint8_t y, uint32_t tick) {
    uint8_t phase = (tick / 300) % 4;
    for(uint8_t i = 0; i < 4; i++) {
        if(i <= phase) {
            canvas_draw_disc(canvas, x + i * 6, y, 2);
        } else {
            canvas_draw_circle(canvas, x + i * 6, y, 2);
        }
    }
}

// ─── Main Menu ────────────────────────────────────────────────────────────────
void view_draw_main_menu(Canvas* canvas, BugFinderApp* app, uint8_t selected_idx) {
    UNUSED(app);

    view_draw_header(canvas, "BUG FINDER v1.0", false);

    canvas_set_color(canvas, ColorBlack);
    canvas_set_font(canvas, FontSecondary);

    uint8_t visible_start = (selected_idx >= 3) ? selected_idx - 2 : 0;

    for(uint8_t i = 0; i < 4 && (visible_start + i) < MENU_ITEM_COUNT; i++) {
        uint8_t idx = visible_start + i;
        uint8_t item_y = CONTENT_Y + 2 + i * 12;

        if(idx == selected_idx) {
            // Highlight selected item
            canvas_draw_box(canvas, 0, item_y - 8, SCREEN_W, 11);
            canvas_set_color(canvas, ColorWhite);
            canvas_draw_str(canvas, 4, item_y, MENU_ITEMS[idx]);
            if(idx == 4) {
                // "FULL SWEEP" — draw star indicator
                canvas_draw_str(canvas, SCREEN_W - 10, item_y, "*");
            }
            canvas_set_color(canvas, ColorBlack);
        } else {
            canvas_draw_str(canvas, 4, item_y, MENU_ITEMS[idx]);
        }
    }

    // Footer key hints
    canvas_set_font(canvas, FontKeyboard);
    canvas_draw_str(canvas, 0,  SCREEN_H - 1, "^v:sel  Ok:start");
}

// ─── RF Scan View ─────────────────────────────────────────────────────────────
void view_draw_rf_scan(Canvas* canvas, BugFinderApp* app) {
    view_draw_header(canvas, "RF SWEEP", app->rf.scanning);

    canvas_set_font(canvas, FontSecondary);
    canvas_set_color(canvas, ColorBlack);

    RfScannerState* s = &app->rf;

    if(!s->scanning) {
        canvas_draw_str_aligned(canvas, SCREEN_W / 2, SCREEN_H / 2,
                                AlignCenter, AlignCenter, "Press OK to scan");
        return;
    }

    // Draw per-frequency RSSI bars (mini bars, one per freq)
    uint8_t bar_w = (SCREEN_W - 4) / (s->freq_count > 0 ? s->freq_count : 1);
    if(bar_w < 2) bar_w = 2;
    uint8_t bar_max_h = CONTENT_H - 20;

    for(uint8_t i = 0; i < s->freq_count && i * bar_w < SCREEN_W - 4; i++) {
        int8_t   rssi    = s->freq_table[i].rssi_dbm;
        int16_t  clamped = rssi < -120 ? -120 : (rssi > 0 ? 0 : rssi);
        uint8_t  fill_h  = (uint8_t)(((int32_t)(clamped + 120) * bar_max_h) / 120);
        uint8_t  bx      = 2 + i * bar_w;
        uint8_t  by      = CONTENT_Y + bar_max_h - fill_h + 2;

        // Active frequency highlight
        if(i == s->current_freq_idx) {
            canvas_draw_frame(canvas, bx, CONTENT_Y + 2, bar_w - 1, bar_max_h);
        }
        if(fill_h > 0) {
            canvas_draw_box(canvas, bx, by, bar_w - 1, fill_h);
        }
        // Alert threshold line
        if(s->freq_table[i].active) {
            canvas_draw_box(canvas, bx, CONTENT_Y + 2, bar_w - 1, 2);
        }
    }

    // Peak reading display
    char peak_str[32];
    if(s->peak_freq_hz > 0) {
        uint32_t mhz  = s->peak_freq_hz / 1000000;
        uint32_t kfrac = (s->peak_freq_hz % 1000000) / 1000;
        snprintf(peak_str, sizeof(peak_str),
                 "Peak: %lu.%03lu MHz %ddBm", mhz, kfrac, s->peak_rssi);
    } else {
        snprintf(peak_str, sizeof(peak_str), "Scanning...");
    }
    canvas_draw_str(canvas, 2, CONTENT_Y + bar_max_h + 6, peak_str);

    // Threshold label
    char thr_str[16];
    snprintf(thr_str, sizeof(thr_str), "Thr:%ddBm", s->threshold_dbm);
    canvas_draw_str(canvas, SCREEN_W - 50, SCREEN_H - 1, thr_str);
}

// ─── BLE Scan View ────────────────────────────────────────────────────────────
void view_draw_ble_scan(Canvas* canvas, BugFinderApp* app) {
    view_draw_header(canvas, "BLE SCAN", app->ble.scanning);

    canvas_set_font(canvas, FontSecondary);
    canvas_set_color(canvas, ColorBlack);

    BleScannerState* s = &app->ble;

    if(!s->scanning) {
        canvas_draw_str_aligned(canvas, SCREEN_W / 2, 36,
                                AlignCenter, AlignCenter, "Press OK to scan");
        return;
    }

    if(s->device_count == 0) {
        view_draw_scan_anim(canvas, 40, 36, furi_get_tick());
        canvas_draw_str(canvas, 2, 52, "Scanning for BLE devices...");
        return;
    }

    // List visible devices (3 fit on screen)
    uint8_t visible = 3;
    uint8_t start   = s->scroll_offset;

    for(uint8_t i = 0; i < visible && (start + i) < s->device_count; i++) {
        BleDeviceEntry* e = &s->devices[start + i];
        uint8_t row_y     = CONTENT_Y + 2 + i * 13;

        // Suspicious flag — inverted row
        if(e->suspicious) {
            canvas_draw_box(canvas, 0, row_y - 8, SCREEN_W, 12);
            canvas_set_color(canvas, ColorWhite);
        }

        char line[40];
        snprintf(line, sizeof(line), "%.20s %ddBm%s",
                 e->name, e->rssi, e->suspicious ? " !!!" : "");
        canvas_draw_str(canvas, 2, row_y, line);

        if(e->suspicious) canvas_set_color(canvas, ColorBlack);
    }

    // Scroll indicator
    if(s->device_count > visible) {
        char cnt[8];
        snprintf(cnt, sizeof(cnt), "%d/%d", start + 1, s->device_count);
        canvas_draw_str(canvas, SCREEN_W - 28, SCREEN_H - 1, cnt);
    }
}

// ─── NFC Scan View ────────────────────────────────────────────────────────────
void view_draw_nfc_scan(Canvas* canvas, BugFinderApp* app) {
    view_draw_header(canvas, "NFC/RFID", true);
    canvas_set_font(canvas, FontSecondary);
    canvas_set_color(canvas, ColorBlack);

    // Concentric ring animation
    uint32_t tick  = furi_get_tick();
    uint8_t  phase = (tick / 200) % 4;
    uint8_t  cx    = 20, cy = 38;
    for(uint8_t r = 2; r <= 12; r += 4) {
        if((r / 4) <= phase) {
            canvas_draw_circle(canvas, cx, cy, r);
        }
    }
    canvas_draw_disc(canvas, cx, cy, 2);

    // Hit list (last NFC hit)
    bool found = false;
    for(int8_t i = (int8_t)app->hit_count - 1; i >= 0; i--) {
        if(app->hits[i].type == SignalTypeNFC || app->hits[i].type == SignalTypeRFID) {
            canvas_draw_str(canvas, 35, 30, "TAG FOUND!");
            canvas_draw_str(canvas, 35, 42, app->hits[i].description);
            found = true;
            break;
        }
    }
    if(!found) {
        canvas_draw_str(canvas, 35, 30, "Waiting for");
        canvas_draw_str(canvas, 35, 42, "NFC/RFID tag...");
    }
}

// ─── IR Scan View ─────────────────────────────────────────────────────────────
void view_draw_ir_scan(Canvas* canvas, BugFinderApp* app) {
    view_draw_header(canvas, "IR SCAN", app->ir.scanning);
    canvas_set_font(canvas, FontSecondary);
    canvas_set_color(canvas, ColorBlack);

    // IR pulse strength bar
    uint8_t bar_fill = 0;
    if(app->ir.burst_count > 0) {
        bar_fill = (uint8_t)(app->ir.burst_count > 40 ? 40 : app->ir.burst_count);
        bar_fill = (bar_fill * (SCREEN_W - 20)) / 40;
    }

    canvas_draw_str(canvas, 2, CONTENT_Y + 8, "IR Pulses:");

    canvas_draw_frame(canvas, 2, CONTENT_Y + 12, SCREEN_W - 4, 10);
    if(bar_fill > 0) {
        canvas_draw_box(canvas, 3, CONTENT_Y + 13, bar_fill, 8);
    }

    char count_str[32];
    snprintf(count_str, sizeof(count_str), "%lu pulses/100ms", app->ir.burst_count);
    canvas_draw_str(canvas, 2, CONTENT_Y + 30, count_str);

    if(app->ir.detected) {
        canvas_draw_str(canvas, 2, CONTENT_Y + 42, ">>> IR SOURCE DETECTED! <<<");
    } else {
        canvas_draw_str(canvas, 2, CONTENT_Y + 42, "No IR source (darken room)");
    }
}

// ─── Full Sweep View ──────────────────────────────────────────────────────────
void view_draw_full_sweep(Canvas* canvas, BugFinderApp* app) {
    view_draw_header(canvas, "FULL SWEEP", app->sweep_running);

    canvas_set_font(canvas, FontKeyboard);
    canvas_set_color(canvas, ColorBlack);

    // 4-panel grid: RF | BLE | NFC | IR
    // Each panel is 32×24 pixels
    struct { const char* label; bool active; int8_t rssi; } panels[4] = {
        {"RF",  app->rf.peak_rssi > app->rf.threshold_dbm,  app->rf.peak_rssi},
        {"BLE", app->ble.device_count > 0,                   0},
        {"NFC", false,                                        0},
        {"IR",  app->ir.detected,                            0},
    };

    // Check NFC hit
    for(uint8_t i = 0; i < app->hit_count; i++) {
        if(app->hits[i].type == SignalTypeNFC) {
            panels[2].active = true;
            break;
        }
    }

    for(uint8_t p = 0; p < 4; p++) {
        uint8_t px = (p % 2) * 64;
        uint8_t py = CONTENT_Y + (p / 2) * 24;

        canvas_draw_frame(canvas, px, py, 63, 23);

        if(panels[p].active) {
            // Active = filled box with white text
            canvas_draw_box(canvas, px + 1, py + 1, 61, 21);
            canvas_set_color(canvas, ColorWhite);
        }

        canvas_draw_str(canvas, px + 3, py + 10, panels[p].label);

        if(panels[p].active) {
            canvas_draw_str(canvas, px + 3, py + 19, "DETECTED");
            canvas_set_color(canvas, ColorBlack);
        } else {
            canvas_draw_str(canvas, px + 3, py + 19, "clear");
        }
    }

    // Hit counter
    char hit_str[16];
    snprintf(hit_str, sizeof(hit_str), "Hits: %d", app->hit_count);
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str(canvas, SCREEN_W - 48, SCREEN_H - 1, hit_str);
}

// ─── Alert Screen ─────────────────────────────────────────────────────────────
void view_draw_alert(Canvas* canvas, BugFinderApp* app) {
    uint32_t tick   = furi_get_tick();
    bool     blink  = (tick / 250) % 2 == 0;

    if(blink) {
        // Full white screen flash
        canvas_set_color(canvas, ColorBlack);
        canvas_draw_box(canvas, 0, 0, SCREEN_W, SCREEN_H);
        canvas_set_color(canvas, ColorWhite);
    }

    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str_aligned(canvas, SCREEN_W / 2, 16,
                            AlignCenter, AlignCenter,
                            blink ? "!!! SIGNAL !!!" : "!!! DETECTED !!!");

    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, SCREEN_W / 2, 30,
                            AlignCenter, AlignCenter,
                            app->last_alert_hit.description);

    // Alert level indicator
    const char* level_str = "LOW";
    if(app->last_alert_hit.level == AlertMedium) level_str = "MEDIUM";
    if(app->last_alert_hit.level == AlertHigh)   level_str = "HIGH";

    char level_line[24];
    snprintf(level_line, sizeof(level_line), "THREAT: %s", level_str);
    canvas_draw_str_aligned(canvas, SCREEN_W / 2, 44,
                            AlignCenter, AlignCenter, level_line);

    canvas_set_font(canvas, FontKeyboard);
    canvas_draw_str_aligned(canvas, SCREEN_W / 2, SCREEN_H - 1,
                            AlignCenter, AlignBottom, "Back: dismiss");

    if(blink) canvas_set_color(canvas, ColorBlack);
}
