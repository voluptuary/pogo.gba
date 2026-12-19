/* Modified by pogo.gba: mGBA-facing install hooks for the shared
 * hardware-fault options (see harnesses/include/pogo_hw_faults.h). */
#include "pogo_hw_faults.h"

#include <mgba/core/core.h>
#include <mgba/internal/gba/cart/gpio.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gba/memory.h>
#include <mgba/internal/gba/savedata.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static PogoHWFaults *active_rtc_faults;

int pogo_hw_faults_rtc_install(PogoHWFaults *faults, struct mCore *core) {
    if (!faults || !core || !core->board) return 0;
    pogo_hw_faults_rtc_reset(faults);
    if (faults->rtc_mode == POGO_RTC_FAULT_OFF) {
        active_rtc_faults = NULL;
        return 1;
    }
    struct GBA *gba = core->board;
    GBAHardwareInitRTC(&gba->memory.hw);
    active_rtc_faults = faults;
    return 1;
}

int pogo_hw_faults_sram_start(PogoHWFaults *faults, struct GBA *gba) {
    if (!faults || !gba || faults->sram_mode == POGO_SRAM_FAULT_OFF) return 1;
    struct GBASavedata *savedata = &gba->memory.savedata;
    GBASavedataForceType(savedata, GBA_SAVEDATA_SRAM);
    if (!savedata->data) return 0;
    size_t size = GBASavedataSize(savedata);
    if (!size) return 0;
    if (faults->sram_mode == POGO_SRAM_FAULT_READONLY ||
        faults->sram_mode == POGO_SRAM_FAULT_POWERLOSS) {
        faults->sram_snapshot = malloc(size);
        if (!faults->sram_snapshot) return 0;
        memcpy(faults->sram_snapshot, savedata->data, size);
        faults->sram_snapshot_size = size;
        faults->sram_frames = 0;
        faults->sram_frozen = 0;
    } else {
        pogo_hw_faults_sram_fill(faults->sram_mode, savedata->data, size);
    }
    return 1;
}

void pogo_hw_faults_sram_frame(PogoHWFaults *faults, struct GBA *gba) {
    if (!faults || !gba || !gba->memory.savedata.data) return;
    size_t size = GBASavedataSize(&gba->memory.savedata);
    pogo_hw_faults_sram_step(faults, gba->memory.savedata.data, size);
}

int pogo_hw_faults_sram_dump(PogoHWFaults *faults, struct GBA *gba,
                             const char *path) {
    if (!gba || !path || !*path) return 0;
    struct GBASavedata *savedata = &gba->memory.savedata;
    size_t size = GBASavedataSize(savedata);
    if (!savedata->data || !size) return 0;
    /* After a simulated power loss only the frozen image persisted. */
    if (faults && faults->sram_mode == POGO_SRAM_FAULT_POWERLOSS &&
        faults->sram_frozen && faults->sram_snapshot &&
        faults->sram_snapshot_size == size) {
        memcpy(savedata->data, faults->sram_snapshot, size);
    }
    FILE *file = fopen(path, "wb");
    if (!file) return 0;
    size_t written = fwrite(savedata->data, 1, size, file);
    int close_failed = fclose(file) != 0;
    return written == size && !close_failed;
}

void pogo_hw_faults_sram_stop(PogoHWFaults *faults) {
    if (!faults) return;
    free(faults->sram_snapshot);
    faults->sram_snapshot = NULL;
    faults->sram_snapshot_size = 0;
}

int pogoRtcFaultCommand(void) {
    if (!active_rtc_faults) return 0;
    return pogo_hw_faults_rtc_command(active_rtc_faults);
}

int pogoRtcFaultOutput(void) {
    return pogo_hw_faults_rtc_output(active_rtc_faults);
}

int pogoRtcFaultTime(uint8_t time[7]) {
    return pogo_hw_faults_rtc_time(active_rtc_faults, time);
}
