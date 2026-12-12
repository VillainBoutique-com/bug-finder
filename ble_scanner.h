#pragma once
#include "bug_finder.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * BLE Scanner — uses furi_hal_bt to perform GAP advertising scans.
 * Devices with strong RSSI (> -70 dBm) are flagged as suspicious
 * since they are physically close (within ~3-5m).
 *
 * Particularly useful for detecting:
 *   - BLE-enabled hidden cameras (Wyze, Blink, generic spy cams)
 *   - Bluetooth audio transmitters (bug relays)
 *   - Unknown devices broadcasting near you
 */

// Init BLE scanner state
void ble_scanner_init(BleScannerState* state);

// Start BLE advertisement scanning
bool ble_scanner_start(BugFinderApp* app);

// Stop scanning and release BLE hardware
void ble_scanner_stop(BugFinderApp* app);

// Process incoming advertisement packet
// Called from the BLE advertisement callback
void ble_scanner_on_adv(BugFinderApp* app,
                         const uint8_t* addr,
                         const char*    name,
                         int8_t         rssi,
                         uint16_t       manufacturer_id);

// Returns true if the device looks suspicious
bool ble_device_is_suspicious(const BleDeviceEntry* entry);

// Format a BLE device entry for display
void ble_device_to_str(const BleDeviceEntry* entry, char* buf, size_t buf_size);

// Manufacturer ID lookup — returns "Unknown" for unrecognised IDs
const char* ble_manufacturer_lookup(uint16_t id);

#ifdef __cplusplus
}
#endif
