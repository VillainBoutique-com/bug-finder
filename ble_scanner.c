#include "ble_scanner.h"
#include <furi_hal_bt.h>
#include <bt/bt_service/bt.h>
#include <extra_beacon.h>

// ─── Known Manufacturers (subset relevant to surveillance cams) ───────────────
typedef struct {
    uint16_t    id;
    const char* name;
} ManufacturerEntry;

static const ManufacturerEntry KNOWN_MANUFACTURERS[] = {
    {0x004C, "Apple"},
    {0x0006, "Microsoft"},
    {0x0075, "Samsung"},
    {0x00E0, "Google"},
    {0x02E5, "Espressif"},  // ESP32 — common in DIY surveillance
    {0x0059, "Nordic Semi"},
    {0x0025, "TI"},
    {0x0499, "Ruuvi"},
    {0x02D0, "Wyze"},       // Known camera manufacturer
    {0x039A, "Blink"},      // Amazon Blink cameras
};

#define KNOWN_MANUFACTURERS_COUNT \
    (sizeof(KNOWN_MANUFACTURERS) / sizeof(KNOWN_MANUFACTURERS[0]))

// Threshold: flag as suspicious if RSSI is stronger than this
#define BLE_SUSPICIOUS_RSSI_THRESHOLD -70

// ─── Init ─────────────────────────────────────────────────────────────────────
void ble_scanner_init(BleScannerState* state) {
    memset(state, 0, sizeof(BleScannerState));
}

// ─── Manufacturer Lookup ─────────────────────────────────────────────────────
const char* ble_manufacturer_lookup(uint16_t id) {
    for(uint8_t i = 0; i < KNOWN_MANUFACTURERS_COUNT; i++) {
        if(KNOWN_MANUFACTURERS[i].id == id) {
            return KNOWN_MANUFACTURERS[i].name;
        }
    }
    return "Unknown";
}

// ─── Suspicion Check ─────────────────────────────────────────────────────────
bool ble_device_is_suspicious(const BleDeviceEntry* entry) {
    // Very close device
    if(entry->rssi > BLE_SUSPICIOUS_RSSI_THRESHOLD) return true;
    // Unknown manufacturer with strong enough signal
    if(entry->manufacturer_id != 0 &&
       strcmp(ble_manufacturer_lookup(entry->manufacturer_id), "Unknown") == 0 &&
       entry->rssi > -80)
        return true;
    // Known camera vendor
    if(entry->manufacturer_id == 0x02D0 || entry->manufacturer_id == 0x039A)
        return true;
    return false;
}

// ─── Advertisement Callback Handler ──────────────────────────────────────────
void ble_scanner_on_adv(BugFinderApp* app,
                         const uint8_t* addr,
                         const char*    name,
                         int8_t         rssi,
                         uint16_t       manufacturer_id) {
    if(!app->ble.scanning) return;

    BleScannerState* s = &app->ble;

    // Check if we already know this device (match by MAC)
    for(uint8_t i = 0; i < s->device_count; i++) {
        if(memcmp(s->devices[i].addr, addr, 6) == 0) {
            // Update existing entry
            s->devices[i].rssi         = rssi;
            s->devices[i].last_seen_ms = furi_get_tick();
            s->devices[i].suspicious   = ble_device_is_suspicious(&s->devices[i]);
            return;
        }
    }

    // New device — add if we have space
    if(s->device_count >= MAX_BLE_DEVICES) {
        // Evict oldest entry
        uint8_t oldest = 0;
        uint32_t oldest_ts = s->devices[0].last_seen_ms;
        for(uint8_t i = 1; i < s->device_count; i++) {
            if(s->devices[i].last_seen_ms < oldest_ts) {
                oldest_ts = s->devices[i].last_seen_ms;
                oldest = i;
            }
        }
        // Shift to overwrite oldest
        memmove(&s->devices[oldest], &s->devices[oldest + 1],
                sizeof(BleDeviceEntry) * (s->device_count - oldest - 1));
        s->device_count--;
    }

    BleDeviceEntry* e = &s->devices[s->device_count++];
    memcpy(e->addr, addr, 6);
    if(name) {
        strncpy(e->name, name, BLE_NAME_MAX_LEN - 1);
        e->name[BLE_NAME_MAX_LEN - 1] = '\0';
    } else {
        snprintf(e->name, BLE_NAME_MAX_LEN, "BLE:%02X%02X%02X%02X%02X%02X",
                 addr[0], addr[1], addr[2], addr[3], addr[4], addr[5]);
    }
    e->rssi            = rssi;
    e->manufacturer_id = manufacturer_id;
    e->last_seen_ms    = furi_get_tick();
    e->suspicious      = ble_device_is_suspicious(e);

    FURI_LOG_I("BugFinder", "BLE: %s rssi=%d suspicious=%d", e->name, rssi, e->suspicious);

    if(e->suspicious) {
        SignalHit h = {0};
        h.type         = SignalTypeBLE;
        h.strength_dbm = rssi;
        h.timestamp_ms = furi_get_tick();
        h.level        = bug_finder_rssi_to_alert(rssi, BLE_SUSPICIOUS_RSSI_THRESHOLD);
        snprintf(h.description, sizeof(h.description),
                 "BLE %s [%s]", e->name,
                 ble_manufacturer_lookup(manufacturer_id));
        bug_finder_record_hit(app, &h);
        bug_finder_trigger_alert(app, &h);
    }
}

// ─── Start ───────────────────────────────────────────────────────────────────
bool ble_scanner_start(BugFinderApp* app) {
    // Ensure BT is initialised
    if(!furi_hal_bt_is_active()) {
        FURI_LOG_W("BugFinder", "BT not active — attempting to start");
        // Request BT start through the service
        Bt* bt = furi_record_open(RECORD_BT);
        if(!bt) {
            FURI_LOG_E("BugFinder", "Cannot access BT service");
            return false;
        }
        furi_record_close(RECORD_BT);
    }
    app->ble.scanning = true;
    FURI_LOG_I("BugFinder", "BLE scanner started");
    return true;
}

// ─── Stop ────────────────────────────────────────────────────────────────────
void ble_scanner_stop(BugFinderApp* app) {
    app->ble.scanning = false;
    FURI_LOG_I("BugFinder", "BLE scanner stopped");
}

// ─── Format for Display ──────────────────────────────────────────────────────
void ble_device_to_str(const BleDeviceEntry* entry, char* buf, size_t buf_size) {
    snprintf(buf, buf_size, "%s %ddbm%s",
             entry->name,
             entry->rssi,
             entry->suspicious ? " !" : "");
}
