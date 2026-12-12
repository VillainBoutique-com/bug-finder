#include "rf_scanner.h"
#include <furi_hal_subghz.h>
#include <furi_hal_spi.h>
#include <lib/subghz/subghz_worker.h>
#include <lib/subghz/devices/cc1101_configs.h>

// ─── CC1101 Register Definitions ─────────────────────────────────────────────
#define CC1101_STATUS_RSSI  0x34  // RSSI status register (read-only)
#define CC1101_STROBE_SRX   0x34  // Enter RX mode
#define CC1101_STROBE_SIDLE 0x36  // Enter idle mode

// ─── Frequency Table: Common Surveillance / ISM Bands ────────────────────────
//
// Sources: ETSI EN 300 220, FCC Part 15, common hidden camera frequencies
//
static const uint32_t SURVEILLANCE_FREQS[] = {
    // 315 MHz band (US garage doors, old RF bugs)
    315000000,

    // 433 MHz band — the #1 worldwide RF bug frequency
    // Commercial bugs cluster around 433.075–434.775 MHz
    433075000,
    433920000,  // Most common: 433.92 MHz
    434050000,
    434775000,

    // 868 MHz EU ISM (GSM bugs, LoRa, smart home)
    868000000,
    868300000,
    868350000,
    869525000,

    // 915 MHz US ISM (baby monitors, wireless mics, some cameras)
    902000000,
    904000000,
    915000000,
    916000000,
    920000000,
    925000000,

    // Additional — some specialised bugs
    418000000,
    434420000,
    458687500,
    868950000,
};

#define SURVEILLANCE_FREQS_COUNT (sizeof(SURVEILLANCE_FREQS) / sizeof(SURVEILLANCE_FREQS[0]))

// Dwell time per frequency before reading RSSI (milliseconds)
#define RF_DWELL_MS 12

// ─── Init ─────────────────────────────────────────────────────────────────────
void rf_scanner_init(RfScannerState* state) {
    memset(state, 0, sizeof(RfScannerState));
    state->threshold_dbm = -85;
    state->peak_rssi     = -120;
    rf_scanner_build_freq_table(state);
}

void rf_scanner_build_freq_table(RfScannerState* state) {
    state->freq_count = 0;
    for(uint8_t i = 0;
        i < SURVEILLANCE_FREQS_COUNT && i < RF_FREQ_TABLE_SIZE;
        i++) {
        state->freq_table[i].frequency_hz = SURVEILLANCE_FREQS[i];
        state->freq_table[i].rssi_dbm     = -120;
        state->freq_table[i].active       = false;
        state->freq_count++;
    }
    state->current_freq_idx = 0;
}

// ─── RSSI Conversion (CC1101 Datasheet §18 RSSI) ─────────────────────────────
int8_t rf_rssi_raw_to_dbm(uint8_t raw) {
    int16_t rssi_dec = (raw >= 128) ? (int16_t)(raw - 256) : (int16_t)raw;
    return (int8_t)(rssi_dec / 2 - 74);
}

// ─── Start ───────────────────────────────────────────────────────────────────
bool rf_scanner_start(BugFinderApp* app) {
    // Wake up and initialize radio
    furi_hal_subghz_reset();
    furi_hal_subghz_load_custom_preset(subghz_device_cc1101_preset_ook_650khz_async_regs);
    furi_hal_subghz_idle();
    
    app->rf.scanning = true;
    app->rf.current_freq_idx = 0;
    app->rf.peak_rssi = -120;
    FURI_LOG_I("BugFinder", "RF scanner started, %d frequencies", app->rf.freq_count);
    return true;
}

// ─── Stop ────────────────────────────────────────────────────────────────────
void rf_scanner_stop(BugFinderApp* app) {
    if(app->rf.scanning) {
        furi_hal_subghz_idle();
        furi_hal_subghz_sleep();
        app->rf.scanning = false;
        FURI_LOG_I("BugFinder", "RF scanner stopped");
    }
}

// ─── Read Current RSSI ────────────────────────────────────────────────────────────
int8_t rf_scanner_get_rssi_dbm(void) {
    // furi_hal_subghz_get_rssi() returns float dBm on Unleashed
    float rssi_f = furi_hal_subghz_get_rssi();
    if(rssi_f < -120.0f) rssi_f = -120.0f;
    if(rssi_f > 0.0f)    rssi_f = 0.0f;
    return (int8_t)rssi_f;
}

// ─── Tick (called on timer) ───────────────────────────────────────────────────
bool rf_scanner_tick(BugFinderApp* app) {
    if(!app->rf.scanning || app->rf.freq_count == 0) return false;

    RfScannerState* s = &app->rf;
    RfFrequencyEntry* entry = &s->freq_table[s->current_freq_idx];

    // Set frequency and enter RX
    furi_hal_subghz_set_frequency_and_path(entry->frequency_hz);
    furi_hal_subghz_rx();
    furi_delay_ms(RF_DWELL_MS);

    // Read RSSI
    int8_t rssi = rf_scanner_get_rssi_dbm();
    entry->rssi_dbm = rssi;

    // Return radio to idle so we can change frequency next tick
    furi_hal_subghz_idle();

    // Update rolling history
    s->rssi_history[s->history_head] = rssi;
    s->history_head = (s->history_head + 1) % RF_HISTORY_SIZE;

    // Track peak
    if(rssi > s->peak_rssi) {
        s->peak_rssi    = rssi;
        s->peak_freq_hz = entry->frequency_hz;
    }

    bool hit = false;

    // Check alert threshold
    if(rssi > s->threshold_dbm) {
        entry->active = true;

        SignalHit h = {0};
        h.type          = SignalTypeRF;
        h.strength_dbm  = rssi;
        h.timestamp_ms  = furi_get_tick() * 1000 / furi_kernel_get_tick_frequency();
        h.level         = bug_finder_rssi_to_alert(rssi, s->threshold_dbm);
        rf_freq_to_str(entry->frequency_hz, h.description, sizeof(h.description));

        bug_finder_record_hit(app, &h);
        bug_finder_trigger_alert(app, &h);
        hit = true;
    } else {
        entry->active = false;
    }

    // Advance to next frequency
    s->current_freq_idx = (s->current_freq_idx + 1) % s->freq_count;

    return hit;
}

// ─── Frequency to String ─────────────────────────────────────────────────────
void rf_freq_to_str(uint32_t freq_hz, char* buf, size_t buf_size) {
    uint32_t mhz      = freq_hz / 1000000;
    uint32_t khz_frac = (freq_hz % 1000000) / 1000;
    snprintf(buf, buf_size, "RF %.3lu.%03lu MHz", mhz, khz_frac);
}
