/**
 * Bug Finder — Flipper Zero Counter-Surveillance App
 *
 * Sweeps all on-device radios and sensors for active communication signals:
 *   • Sub-GHz RF (CC1101): 315/433/868/915 MHz bands
 *   • Bluetooth LE: advertising device scanner
 *   • NFC/RFID: proximity tag detection
 *   • Infrared: night-vision camera IR LED detection
 *   • Wi-Fi (ESP32 module): channel power scan (if module present)
 *
 * Target firmware: Unleashed (extended Sub-GHz band support)
 * Build: ./fbt fap_bug_finder
 */

#include "bug_finder.h"
#include "rf_scanner.h"
#include "ble_scanner.h"
#include "nfc_scanner.h"
#include "ir_scanner.h"
#include "views.h"

#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <gui/view_dispatcher.h>
#include <gui/view.h>
#include <input/input.h>
#include <notification/notification.h>
#include <notification/notification_messages.h>

// ─── Notification Sequences ───────────────────────────────────────────────────

// Alert: LED red flash + vibro + 3 beeps
static const NotificationSequence SEQUENCE_ALERT_HIGH = {
    &message_red_255,
    &message_vibro_on,
    &message_note_c5,
    &message_delay_50,
    &message_sound_off,
    &message_delay_50,
    &message_note_c5,
    &message_delay_50,
    &message_sound_off,
    &message_delay_50,
    &message_note_c6,
    &message_delay_100,
    &message_sound_off,
    &message_vibro_off,
    &message_red_0,
    NULL,
};

// Alert medium: orange LED + single vibro + beep
static const NotificationSequence SEQUENCE_ALERT_MEDIUM = {
    &message_green_255,
    &message_red_255,  // orange = red+green
    &message_vibro_on,
    &message_note_a4,
    &message_delay_100,
    &message_sound_off,
    &message_vibro_off,
    &message_red_0,
    &message_green_0,
    NULL,
};

// Scan start: blue LED blink
static const NotificationSequence SEQUENCE_SCAN_START = {
    &message_blue_255,
    &message_delay_500,
    &message_blue_0,
    NULL,
};

// ─── Main Scan Tick (Called from Main Loop) ───────────────────────────────────
void bug_finder_scan_tick(BugFinderApp* app) {
    furi_mutex_acquire(app->state_mutex, FuriWaitForever);

    switch(app->current_mode) {
        case ScanModeRF:
            rf_scanner_tick(app);
            break;

        case ScanModeNFC:
            nfc_scanner_tick(app);
            break;

        case ScanModeIR:
            ir_scanner_tick(app);
            break;

        case ScanModeFull: {
            // Rotate through all scan phases
            static uint8_t phase_tick = 0;
            phase_tick++;

            // RF every tick (fast sweep)
            rf_scanner_tick(app);

            // NFC every 5 ticks
            if(phase_tick % 5 == 0) nfc_scanner_tick(app);

            // IR every 2 ticks
            if(phase_tick % 2 == 0) ir_scanner_tick(app);

            // Progress indicator
            app->sweep_progress_pct = (uint8_t)((phase_tick % 100));
            break;
        }

        default:
            break;
    }

    furi_mutex_release(app->state_mutex);

    // Request UI redraw safely
    if(app->vp) {
        view_port_update(app->vp);
    }
}

// ─── Alert Helpers ────────────────────────────────────────────────────────────
AlertLevel bug_finder_rssi_to_alert(int8_t rssi_dbm, int8_t threshold_dbm) {
    if(rssi_dbm > threshold_dbm + 20) return AlertHigh;
    if(rssi_dbm > threshold_dbm + 10) return AlertMedium;
    return AlertLow;
}

void bug_finder_record_hit(BugFinderApp* app, SignalHit* hit) {
    if(app->hit_count >= MAX_SIGNAL_HITS) {
        // Ring buffer — overwrite oldest
        memmove(&app->hits[0], &app->hits[1],
                sizeof(SignalHit) * (MAX_SIGNAL_HITS - 1));
        app->hit_count = MAX_SIGNAL_HITS - 1;
    }
    memcpy(&app->hits[app->hit_count++], hit, sizeof(SignalHit));
    FURI_LOG_I("BugFinder", "Hit recorded: %s", hit->description);
}

void bug_finder_trigger_alert(BugFinderApp* app, SignalHit* hit) {
    memcpy(&app->last_alert_hit, hit, sizeof(SignalHit));
    app->alert_active = true;
    app->alert_level  = hit->level;

    // Play notification based on alert level
    if(hit->level == AlertHigh) {
        notification_message(app->notifications, &SEQUENCE_ALERT_HIGH);
    } else {
        notification_message(app->notifications, &SEQUENCE_ALERT_MEDIUM);
    }

    FURI_LOG_W("BugFinder", "ALERT: %s [level=%d]", hit->description, hit->level);
}

// ─── Input Processing ────────────────────────────────────────────────────────
static void bug_finder_process_input(BugFinderApp* app, InputEvent* event) {
    if(event->type != InputTypePress && event->type != InputTypeRepeat) return;

    furi_mutex_acquire(app->state_mutex, FuriWaitForever);

    // If user presses Back on the Main Menu, signal app exit
    if(event->key == InputKeyBack && app->current_view == ViewMainMenu) {
        app->running = false;
        furi_mutex_release(app->state_mutex);
        return;
    }

    switch(app->current_view) {

        // ── Main Menu navigation ──────────────────────────────────────────────
        case ViewMainMenu: {
            if(event->key == InputKeyUp   && app->menu_sel > 0)              app->menu_sel--;
            if(event->key == InputKeyDown && app->menu_sel < MENU_ITEM_COUNT - 1) app->menu_sel++;
            if(event->key == InputKeyOk) {
                // Stop any running scan first
                rf_scanner_stop(app);
                ble_scanner_stop(app);
                nfc_scanner_stop(app);
                ir_scanner_stop(app);
                app->rf.peak_rssi = -120;

                switch(app->menu_sel) {
                    case 0:
                        app->current_mode = ScanModeRF;
                        app->current_view = ViewRfScan;
                        rf_scanner_start(app);
                        break;
                    case 1:
                        app->current_mode = ScanModeBLE;
                        app->current_view = ViewBleScan;
                        ble_scanner_start(app);
                        break;
                    case 2:
                        app->current_mode = ScanModeNFC;
                        app->current_view = ViewNfcScan;
                        nfc_scanner_start(app);
                        break;
                    case 3:
                        app->current_mode = ScanModeIR;
                        app->current_view = ViewIrScan;
                        ir_scanner_start(app);
                        break;
                    case 4:
                        app->current_mode = ScanModeFull;
                        app->current_view = ViewFullSweep;
                        app->sweep_running = true;
                        rf_scanner_start(app);
                        ble_scanner_start(app);
                        nfc_scanner_start(app);
                        ir_scanner_start(app);
                        break;
                }
                notification_message(app->notifications, &SEQUENCE_SCAN_START);
            }
            break;
        }

        // ── Alert screen — any key dismisses ─────────────────────────────────
        case ViewAlert:
            if(event->key == InputKeyBack || event->key == InputKeyOk) {
                app->alert_active = false;
                app->current_view = (BugFinderView)((uint8_t)app->current_mode + 1);
            }
            break;

        // ── Scan screens — Back returns to menu, OK toggles scan ─────────────
        default: {
            if(event->key == InputKeyBack) {
                rf_scanner_stop(app);
                ble_scanner_stop(app);
                nfc_scanner_stop(app);
                ir_scanner_stop(app);
                app->sweep_running   = false;
                app->current_view    = ViewMainMenu;
                app->current_mode    = ScanModeRF;
            }
            if(event->key == InputKeyUp && app->current_view == ViewBleScan) {
                if(app->ble.scroll_offset > 0) app->ble.scroll_offset--;
            }
            if(event->key == InputKeyDown && app->current_view == ViewBleScan) {
                if(app->ble.scroll_offset + 3 < app->ble.device_count)
                    app->ble.scroll_offset++;
            }
            // RF threshold adjustment with Left/Right
            if(app->current_view == ViewRfScan) {
                if(event->key == InputKeyLeft  && app->rf.threshold_dbm < -50)
                    app->rf.threshold_dbm += 5;
                if(event->key == InputKeyRight && app->rf.threshold_dbm > -110)
                    app->rf.threshold_dbm -= 5;
            }
            break;
        }
    }

    furi_mutex_release(app->state_mutex);
}

// ─── Input Handler ────────────────────────────────────────────────────────────
static void input_callback(InputEvent* event, void* ctx) {
    BugFinderApp* app = (BugFinderApp*)ctx;
    furi_assert(app);
    if(app->event_queue) {
        furi_message_queue_put(app->event_queue, event, 0);
    }
}

// ─── Draw Callback ────────────────────────────────────────────────────────────
static void draw_callback(Canvas* canvas, void* ctx) {
    BugFinderApp* app = (BugFinderApp*)ctx;
    furi_assert(app);

    if(furi_mutex_acquire(app->state_mutex, 25) != FuriStatusOk) return;

    canvas_clear(canvas);

    // Alert takes priority over all views
    if(app->alert_active) {
        view_draw_alert(canvas, app);
        furi_mutex_release(app->state_mutex);
        return;
    }

    switch(app->current_view) {
        case ViewMainMenu:
            view_draw_main_menu(canvas, app, app->menu_sel);
            break;
        case ViewRfScan:
            view_draw_rf_scan(canvas, app);
            break;
        case ViewBleScan:
            view_draw_ble_scan(canvas, app);
            break;
        case ViewNfcScan:
            view_draw_nfc_scan(canvas, app);
            break;
        case ViewIrScan:
            view_draw_ir_scan(canvas, app);
            break;
        case ViewFullSweep:
            view_draw_full_sweep(canvas, app);
            break;
        default:
            view_draw_main_menu(canvas, app, app->menu_sel);
            break;
    }

    furi_mutex_release(app->state_mutex);
}

// ─── App Alloc ────────────────────────────────────────────────────────────────
BugFinderApp* bug_finder_app_alloc(void) {
    BugFinderApp* app = malloc(sizeof(BugFinderApp));
    memset(app, 0, sizeof(BugFinderApp));
    furi_assert(app);
    memset(app, 0, sizeof(BugFinderApp));

    app->state_mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    furi_assert(app->state_mutex);

    app->event_queue = furi_message_queue_alloc(8, sizeof(InputEvent));
    furi_assert(app->event_queue);

    // Default settings
    app->rf_threshold_dbm  = -85;
    app->ble_threshold_dbm = -70;
    app->audio_alerts      = true;
    app->led_alerts        = true;
    app->vibro_alerts      = true;
    app->current_view      = ViewMainMenu;
    app->current_mode      = ScanModeRF;

    // Init scanner states
    rf_scanner_init(&app->rf);
    app->rf.threshold_dbm = app->rf_threshold_dbm;
    ble_scanner_init(&app->ble);
    nfc_scanner_init(app);
    ir_scanner_init(&app->ir);

    // Open GUI
    app->gui = furi_record_open(RECORD_GUI);
    furi_assert(app->gui);

    // Open notifications
    app->notifications = furi_record_open(RECORD_NOTIFICATION);
    furi_assert(app->notifications);

    // Register draw and input callbacks directly via ViewPort
    app->vp = view_port_alloc();
    view_port_draw_callback_set(app->vp, draw_callback, app);
    view_port_input_callback_set(app->vp, input_callback, app);
    gui_add_view_port(app->gui, app->vp, GuiLayerFullscreen);

    app->running = true;

    FURI_LOG_I("BugFinder", "App allocated successfully");
    return app;
}

// ─── App Free ─────────────────────────────────────────────────────────────────
void bug_finder_app_free(BugFinderApp* app) {
    furi_assert(app);

    // Stop all scanners
    rf_scanner_stop(app);
    ble_scanner_stop(app);
    nfc_scanner_stop(app);
    ir_scanner_stop(app);

    // Remove and free viewport
    if(app->vp) {
        gui_remove_view_port(app->gui, app->vp);
        view_port_free(app->vp);
    }

    // Release records
    furi_record_close(RECORD_GUI);
    furi_record_close(RECORD_NOTIFICATION);

    // Free mutex
    furi_mutex_free(app->state_mutex);
    
    // Free event queue
    if(app->event_queue) {
        furi_message_queue_free(app->event_queue);
    }

    free(app);
    FURI_LOG_I("BugFinder", "App freed");
}

// ─── Entry Point ─────────────────────────────────────────────────────────────
int32_t bug_finder_app(void* p) {
    UNUSED(p);
    FURI_LOG_I("BugFinder", "Starting Bug Finder v%d.%d",
               BUG_FINDER_VERSION_MAJOR, BUG_FINDER_VERSION_MINOR);

    BugFinderApp* app = bug_finder_app_alloc();

    // Event loop
    InputEvent event;
    while(app->running) {
        // Sleep for 50ms (our scan tick rate)
        if(furi_message_queue_get(app->event_queue, &event, furi_ms_to_ticks(50))
           == FuriStatusOk) {
            bug_finder_process_input(app, &event);
        }

        // Perform one scan tick
        bug_finder_scan_tick(app);

        if(furi_hal_power_is_shutdown_requested()) {
            app->running = false;
        }
    }

    bug_finder_app_free(app);

    FURI_LOG_I("BugFinder", "Bug Finder exited cleanly");
    return 0;
}
