#include "nfc_scanner.h"
#include <nfc/nfc.h>
#include <nfc/nfc_poller.h>
#include <furi.h>
#include <furi_hal.h>

static Nfc* s_nfc = NULL;

// --- Init ---------------------------------------------------------------------
void nfc_scanner_init(BugFinderApp* app) {
    UNUSED(app);
}

// --- Start -------------------------------------------------------------------
bool nfc_scanner_start(BugFinderApp* app) {
    UNUSED(app);
    if(!s_nfc) {
        s_nfc = nfc_alloc();
    }
    return true;
}

// --- Stop --------------------------------------------------------------------
void nfc_scanner_stop(BugFinderApp* app) {
    UNUSED(app);
    if(s_nfc) {
        nfc_free(s_nfc);
        s_nfc = NULL;
    }
}

// --- Poll Tick ----------------------------------------------------------------
bool nfc_scanner_tick(BugFinderApp* app) {
    if(!s_nfc) return false;

    bool tag_detected = false;

    // Allocate poller for ISO14443-3A (the most common NFC tag type)
    NfcPoller* poller = nfc_poller_alloc(s_nfc, NfcProtocolIso14443_3a);
    if(poller) {
        if(nfc_poller_detect(poller)) {
            tag_detected = true;
            
            // Record hit
            SignalHit hit = {
                .type = SignalTypeNFC,
                .strength_dbm = -50, // Approximation for NFC field
                .timestamp_ms = furi_get_tick(),
                .level = AlertHigh,  // Any NFC is a direct hit
            };
            snprintf(hit.description, sizeof(hit.description), "ISO14443-3A Tag detected");
            bug_finder_record_hit(app, &hit);
        }
        nfc_poller_free(poller);
    }

    return tag_detected;
}
