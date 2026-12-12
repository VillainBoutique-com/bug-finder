#pragma once
#include "bug_finder.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * NFC/RFID Scanner — polls for both NFC (13.56 MHz) and low-freq RFID (125 kHz).
 *
 * Detects:
 *   - ISO-14443A/B cards (NFC)
 *   - EM4100 / HID 125kHz RFID tags
 *   - Any proximity-based tags embedded in surveillance hardware
 *
 * Immediate alert on any tag detection — even a single tag read is notable.
 */

// Init NFC scanner state
void nfc_scanner_init(BugFinderApp* app);

// Start NFC polling loop (uses the Flipper NFC HAL)
bool nfc_scanner_start(BugFinderApp* app);

// Stop NFC scanning
void nfc_scanner_stop(BugFinderApp* app);

// Poll for a tag — call on timer tick
// Returns true if a tag was found
bool nfc_scanner_tick(BugFinderApp* app);

// Format UID as hex string
void nfc_uid_to_str(const uint8_t* uid, uint8_t uid_len, char* buf, size_t buf_size);

#ifdef __cplusplus
}
#endif
