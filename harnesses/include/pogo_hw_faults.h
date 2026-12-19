#ifndef POGO_HW_FAULTS_H
#define POGO_HW_FAULTS_H

/* Optional hardware-fault injection shared by both mGBA runners.
 *
 * The DSSMM boot harnesses drive RTC/key/SRAM/NOR/SPI faults through
 * guest-side boot bridges.  Plugins cannot use those bridges, so the
 * equivalent failures are modeled at the runner/model layer here.
 * Defaults are all off and leave the existing runner behavior untouched.
 *
 * Pure helpers live in harnesses/src/pogo_hw_faults.c (host-testable);
 * the mGBA-facing install hooks live in
 * harnesses/src/pogo_hw_faults_mgba.c.
 */

#include <stddef.h>
#include <stdint.h>

struct GBA;
struct mCore;

enum {
    POGO_RTC_FAULT_OFF = 0,
    POGO_RTC_FAULT_VALID = 1,    /* deterministic 2026-12-08 10:47:23 */
    POGO_RTC_FAULT_ZERO = 2,     /* all BCD fields zero */
    POGO_RTC_FAULT_GARBAGE = 3,  /* all BCD fields 0xFF */
    POGO_RTC_FAULT_TIMEOUT = 4,  /* every second command gets no response */
    POGO_RTC_FAULT_DRIFT = 5,    /* clock advances rtc_param seconds per read */
};

enum {
    POGO_KEY_FAULT_OFF = 0,
    POGO_KEY_FAULT_STUCK = 1,   /* key_mask held every frame */
    POGO_KEY_FAULT_HELD = 2,    /* alias for stuck: held from boot */
    POGO_KEY_FAULT_BOUNCE = 3,  /* key_mask toggles every key_param frames */
    POGO_KEY_FAULT_DROP = 4,    /* ignore scripted key events */
};

enum {
    POGO_SRAM_FAULT_OFF = 0,
    POGO_SRAM_FAULT_CORRUPT = 1,   /* deterministic byte flips in the save */
    POGO_SRAM_FAULT_ZERO = 2,      /* all save bytes zero */
    POGO_SRAM_FAULT_GARBAGE = 3,   /* pseudo-random save bytes */
    POGO_SRAM_FAULT_READONLY = 4,  /* writes reappear as the boot contents */
    POGO_SRAM_FAULT_POWERLOSS = 5, /* freeze the save at frame sram_param */
};

typedef struct PogoHWFaults {
    unsigned rtc_mode;
    unsigned rtc_param;
    unsigned key_mode;
    uint32_t key_mask;
    unsigned key_param;
    unsigned sram_mode;
    unsigned sram_param;
    uint8_t *sram_snapshot;
    size_t sram_snapshot_size;
    unsigned long sram_frames; /* frame boundary counter for powerloss */
    int sram_frozen;           /* powerloss snapshot taken */
    /* RTC fault-machine state (see pogo_hw_faults_rtc_*). */
    uint32_t rtc_seconds;
    unsigned rtc_commands;
    int rtc_nack_active;
} PogoHWFaults;

/* Parse POGO_RTC_FAULT / POGO_KEY_FAULT / POGO_SRAM_FAULT.  Malformed
 * values warn and disable that fault class. */
int pogo_hw_faults_from_env(PogoHWFaults *faults);

/* Overlay a key fault on the runner's scripted key mask. */
uint32_t pogo_hw_faults_keys(const PogoHWFaults *faults, uint32_t keys,
                             unsigned long frame);

/* Plain-buffer helper exposed for the host test. */
void pogo_hw_faults_sram_fill(unsigned mode, uint8_t *data, size_t size);

/* One frame-boundary step of the snapshot-backed SRAM faults (readonly,
 * powerloss). Returns 1 when the buffer was restored/frozen. */
int pogo_hw_faults_sram_step(PogoHWFaults *faults, uint8_t *data, size_t size);

/* RTC fault machine (pure; wrapped by the mGBA hooks). */
void pogo_hw_faults_rtc_reset(PogoHWFaults *faults);
int pogo_hw_faults_rtc_command(PogoHWFaults *faults);
int pogo_hw_faults_rtc_output(const PogoHWFaults *faults);
int pogo_hw_faults_rtc_time(PogoHWFaults *faults, uint8_t time[7]);

const char *pogo_hw_faults_rtc_name(unsigned mode);
const char *pogo_hw_faults_key_name(unsigned mode);
const char *pogo_hw_faults_sram_name(unsigned mode);

/* mGBA-facing helpers (pogo_hw_faults_mgba.c).  Only installs the RTC
 * device when a fault mode is selected; off is a no-op. */
int pogo_hw_faults_rtc_install(PogoHWFaults *faults, struct mCore *core);

/* Apply SRAM fault setup after the runner/seed has initialized savedata,
 * restore the read-only snapshot at frame boundaries, and release it. */
int pogo_hw_faults_sram_start(PogoHWFaults *faults, struct GBA *gba);
void pogo_hw_faults_sram_frame(PogoHWFaults *faults, struct GBA *gba);
void pogo_hw_faults_sram_stop(PogoHWFaults *faults);

/* Write the final save image (POGO_SAVE_OUT) for post-run inspection,
 * e.g. after a powerloss fault. Returns 1 on success. */
int pogo_hw_faults_sram_dump(PogoHWFaults *faults, struct GBA *gba,
                             const char *path);

/* Strong implementations of the weak hooks in mgba's gpio.c. */
int pogoRtcFaultCommand(void);
int pogoRtcFaultOutput(void);
int pogoRtcFaultTime(uint8_t time[7]);

#endif
