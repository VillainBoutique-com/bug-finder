#pragma once
#include "bug_finder.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * RF Scanner — uses the CC1101 Sub-GHz transceiver to sweep across
 * common bug/surveillance frequencies and report RSSI per band.
 *
 * Supported bands (Unleashed firmware extends the CC1101 to full range):
 *   315 MHz  — US remote controls, older RF bugs
 *   433 MHz  — Most common worldwide bug frequency band
 *   868 MHz  — EU ISM band (GSM bugs, LoRa devices)
 *   915 MHz  — US ISM band (wireless mics, baby monitors)
 */

// Initialize frequency table and reset state
void rf_scanner_init(RfScannerState* state);

// Begin scanning (call once before loop)
bool rf_scanner_start(BugFinderApp* app);

// Stop scanning and release Sub-GHz hardware
void rf_scanner_stop(BugFinderApp* app);

// Advance to next frequency and read RSSI — call on timer tick
// Returns true if a signal above threshold was detected
bool rf_scanner_tick(BugFinderApp* app);

// Get RSSI at current frequency in dBm (converts raw CC1101 value)
int8_t rf_scanner_get_rssi_dbm(void);

// Convert raw CC1101 RSSI byte to dBm per datasheet formula
// RSSI_dBm = (RSSI_dec >= 128) ? (RSSI_dec - 256) / 2 - 74 : RSSI_dec / 2 - 74
int8_t rf_rssi_raw_to_dbm(uint8_t raw);

// Populate frequency table with standard surveillance bands
void rf_scanner_build_freq_table(RfScannerState* state);

// Helper: frequency in Hz to readable string, e.g. "433.92 MHz"
void rf_freq_to_str(uint32_t freq_hz, char* buf, size_t buf_size);

#ifdef __cplusplus
}
#endif
