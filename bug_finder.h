#pragma once

#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <gui/view_dispatcher.h>
#include <gui/modules/submenu.h>
#include <gui/modules/popup.h>
#include <gui/modules/variable_item_list.h>
#include <notification/notification.h>
#include <notification/notification_messages.h>
#include <lib/subghz/subghz_tx_rx_worker.h>

#ifdef __cplusplus
extern "C" {
#endif

// ─── App Version ────────────────────────────────────────────────────────────
#define BUG_FINDER_VERSION_MAJOR 1
#define BUG_FINDER_VERSION_MINOR 0

// ─── View IDs ────────────────────────────────────────────────────────────────
typedef enum {
    ViewMainMenu = 0,
    ViewRfScan,
    ViewBleScan,
    ViewNfcScan,
    ViewIrScan,
    ViewWifiScan,
    ViewFullSweep,
    ViewAlert,
    ViewCount,
} BugFinderView;

// ─── Scan Modes ──────────────────────────────────────────────────────────────
typedef enum {
    ScanModeRF = 0,
    ScanModeBLE,
    ScanModeNFC,
    ScanModeIR,
    ScanModeWifi,
    ScanModeFull,
} ScanMode;

// ─── Signal Types ────────────────────────────────────────────────────────────
typedef enum {
    SignalTypeRF = 0,
    SignalTypeBLE,
    SignalTypeNFC,
    SignalTypeRFID,
    SignalTypeIR,
    SignalTypeWifi,
} SignalType;

// ─── Menu ───────────────────────────────────────────────────────────────────
#define MENU_ITEM_COUNT 5

// ─── Alert Levels ────────────────────────────────────────────────────────────
typedef enum {
    AlertNone = 0,
    AlertLow,      // -90 to -80 dBm
    AlertMedium,   // -80 to -70 dBm
    AlertHigh,     // > -70 dBm (very close)
} AlertLevel;

// ─── RF Frequency Entry ──────────────────────────────────────────────────────
typedef struct {
    uint32_t frequency_hz;
    int8_t   rssi_dbm;
    bool     active;
} RfFrequencyEntry;

// ─── BLE Device Entry ────────────────────────────────────────────────────────
#define BLE_NAME_MAX_LEN 32
typedef struct {
    uint8_t  addr[6];
    char     name[BLE_NAME_MAX_LEN];
    int8_t   rssi;
    uint16_t manufacturer_id;
    uint32_t last_seen_ms;
    bool     suspicious;  // RSSI > -70 dBm or unknown manufacturer
} BleDeviceEntry;

// ─── Signal Hit Record ───────────────────────────────────────────────────────
#define MAX_SIGNAL_HITS 32
typedef struct {
    SignalType type;
    char       description[64];
    int8_t     strength_dbm;
    uint32_t   timestamp_ms;
    AlertLevel level;
} SignalHit;

// ─── RF Scanner State ────────────────────────────────────────────────────────
#define RF_FREQ_TABLE_SIZE 64
#define RF_HISTORY_SIZE    20
typedef struct {
    RfFrequencyEntry freq_table[RF_FREQ_TABLE_SIZE];
    uint8_t          freq_count;
    uint8_t          current_freq_idx;
    int8_t           rssi_history[RF_HISTORY_SIZE];
    uint8_t          history_head;
    int8_t           peak_rssi;
    uint32_t         peak_freq_hz;
    int8_t           threshold_dbm;  // Alert threshold, default -85
    bool             scanning;
} RfScannerState;

// ─── BLE Scanner State ───────────────────────────────────────────────────────
#define MAX_BLE_DEVICES 16
typedef struct {
    BleDeviceEntry devices[MAX_BLE_DEVICES];
    uint8_t        device_count;
    uint8_t        scroll_offset;
    bool           scanning;
} BleScannerState;

// ─── IR Scanner State ────────────────────────────────────────────────────────
typedef struct {
    uint32_t burst_count;
    uint32_t last_burst_us;
    bool     detected;
    bool     scanning;
} IrScannerState;

// ─── App State ───────────────────────────────────────────────────────────────
typedef struct {
    // Core
    Gui*             gui;
    ViewPort*        vp;
    ViewDispatcher*  view_dispatcher;
    NotificationApp* notifications;
    FuriMutex*       state_mutex;
    FuriMessageQueue* event_queue;
    bool             running;

    // Current mode
    ScanMode         current_mode;
    BugFinderView    current_view;
    uint8_t          menu_sel;

    // Sub-state per scanner
    RfScannerState   rf;
    BleScannerState  ble;
    IrScannerState   ir;

    // Unified hit log
    SignalHit        hits[MAX_SIGNAL_HITS];
    uint8_t          hit_count;
    uint8_t          hit_scroll;

    // Alert state
    AlertLevel       alert_level;
    SignalHit        last_alert_hit;
    bool             alert_active;
    uint8_t          alert_blink_phase;

    // Full sweep tracking
    ScanMode         sweep_phase;
    bool             sweep_running;
    uint8_t          sweep_progress_pct;

    // Settings
    int8_t           rf_threshold_dbm;  // default -85
    int8_t           ble_threshold_dbm; // default -70
    bool             audio_alerts;
    bool             led_alerts;
    bool             vibro_alerts;
} BugFinderApp;

// ─── Prototypes ──────────────────────────────────────────────────────────────
BugFinderApp* bug_finder_app_alloc(void);
void          bug_finder_app_free(BugFinderApp* app);
void          bug_finder_record_hit(BugFinderApp* app, SignalHit* hit);
void          bug_finder_trigger_alert(BugFinderApp* app, SignalHit* hit);
AlertLevel    bug_finder_rssi_to_alert(int8_t rssi_dbm, int8_t threshold_dbm);

#ifdef __cplusplus
}
#endif
