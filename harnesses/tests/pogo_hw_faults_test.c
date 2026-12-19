#include "pogo_hw_faults.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void clear_fault_env(void) {
    unsetenv("POGO_RTC_FAULT");
    unsetenv("POGO_KEY_FAULT");
    unsetenv("POGO_SRAM_FAULT");
}

int main(void) {
    PogoHWFaults faults;

    clear_fault_env();
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.rtc_mode == POGO_RTC_FAULT_OFF);
    assert(faults.key_mode == POGO_KEY_FAULT_OFF);
    assert(faults.sram_mode == POGO_SRAM_FAULT_OFF);
    assert(pogo_hw_faults_keys(&faults, 0x80u, 0) == 0x80u);
    uint8_t time[7] = {0};
    assert(!pogo_hw_faults_rtc_time(&faults, time));

    /* RTC: deterministic valid date, zero/garbage fills, timeout nack
     * pattern and drift advance. */
    setenv("POGO_RTC_FAULT", "valid", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.rtc_mode == POGO_RTC_FAULT_VALID);
    assert(pogo_hw_faults_rtc_time(&faults, time));
    assert(time[0] == 0x26 && time[1] == 0x12 && time[2] == 0x08 &&
           time[3] == 0x02 && time[4] == 0x10 && time[5] == 0x47 &&
           time[6] == 0x23);

    setenv("POGO_RTC_FAULT", "zero", 1);
    assert(pogo_hw_faults_from_env(&faults));
    memset(time, 0xAA, sizeof(time));
    assert(pogo_hw_faults_rtc_time(&faults, time));
    for (size_t i = 0; i < sizeof(time); ++i) assert(time[i] == 0);

    setenv("POGO_RTC_FAULT", "garbage", 1);
    assert(pogo_hw_faults_from_env(&faults));
    memset(time, 0, sizeof(time));
    assert(pogo_hw_faults_rtc_time(&faults, time));
    for (size_t i = 0; i < sizeof(time); ++i) assert(time[i] == 0xFF);

    setenv("POGO_RTC_FAULT", "timeout", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.rtc_mode == POGO_RTC_FAULT_TIMEOUT);
    assert(pogo_hw_faults_rtc_command(&faults) == 1);
    assert(pogo_hw_faults_rtc_output(&faults) == 1);
    assert(pogo_hw_faults_rtc_command(&faults) == 0);
    assert(pogo_hw_faults_rtc_output(&faults) == 0);
    assert(pogo_hw_faults_rtc_command(&faults) == 1);

    setenv("POGO_RTC_FAULT", "drift:5", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.rtc_mode == POGO_RTC_FAULT_DRIFT && faults.rtc_param == 5);
    assert(pogo_hw_faults_rtc_time(&faults, time));
    uint8_t first[7];
    memcpy(first, time, sizeof(first));
    assert(pogo_hw_faults_rtc_time(&faults, time));
    assert(memcmp(first, time, sizeof(first)) != 0);

    setenv("POGO_RTC_FAULT", "drift:0", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.rtc_mode == POGO_RTC_FAULT_OFF);

    /* Keys: held mask, bounce period, drop, and malformed input. */
    setenv("POGO_KEY_FAULT", "stuck:a+b", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.key_mode == POGO_KEY_FAULT_STUCK);
    assert(faults.key_mask == 0x3u);
    assert(pogo_hw_faults_keys(&faults, 0x4u, 0) == 0x7u);

    setenv("POGO_KEY_FAULT", "bounce:start:3", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.key_mode == POGO_KEY_FAULT_BOUNCE && faults.key_param == 3);
    assert(pogo_hw_faults_keys(&faults, 0, 0) == (1u << 3));
    assert(pogo_hw_faults_keys(&faults, 0, 3) == 0);
    assert(pogo_hw_faults_keys(&faults, 0, 6) == (1u << 3));

    setenv("POGO_KEY_FAULT", "drop", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.key_mode == POGO_KEY_FAULT_DROP);
    assert(pogo_hw_faults_keys(&faults, 0x3FFu, 0) == 0);

    setenv("POGO_KEY_FAULT", "stuck:not-a-key", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.key_mode == POGO_KEY_FAULT_OFF);

    /* SRAM: deterministic corruption, zeroing and garbage, and the
     * read-only mode leaving prepared data intact. */
    uint8_t data[256];
    memset(data, 0x5A, sizeof(data));
    pogo_hw_faults_sram_fill(POGO_SRAM_FAULT_CORRUPT, data, sizeof(data));
    assert(data[0] == (uint8_t)(0x5A ^ 0xFF));
    assert(data[17] == (uint8_t)(0x5A ^ 0xFF));
    assert(data[1] == 0x5A);

    memset(data, 0x5A, sizeof(data));
    pogo_hw_faults_sram_fill(POGO_SRAM_FAULT_ZERO, data, sizeof(data));
    for (size_t i = 0; i < sizeof(data); ++i) assert(data[i] == 0);

    uint8_t other[256];
    pogo_hw_faults_sram_fill(POGO_SRAM_FAULT_GARBAGE, data, sizeof(data));
    pogo_hw_faults_sram_fill(POGO_SRAM_FAULT_GARBAGE, other, sizeof(other));
    assert(memcmp(data, other, sizeof(data)) == 0);

    memset(data, 0x5A, sizeof(data));
    pogo_hw_faults_sram_fill(POGO_SRAM_FAULT_READONLY, data, sizeof(data));
    for (size_t i = 0; i < sizeof(data); ++i) assert(data[i] == 0x5A);

    setenv("POGO_SRAM_FAULT", "readonly", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.sram_mode == POGO_SRAM_FAULT_READONLY);
    setenv("POGO_SRAM_FAULT", "nonsense", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.sram_mode == POGO_SRAM_FAULT_OFF);
    setenv("POGO_SRAM_FAULT", "powerloss", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.sram_mode == POGO_SRAM_FAULT_POWERLOSS && faults.sram_param == 0);
    setenv("POGO_SRAM_FAULT", "powerloss:7", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.sram_mode == POGO_SRAM_FAULT_POWERLOSS && faults.sram_param == 7);
    setenv("POGO_SRAM_FAULT", "powerloss:x", 1);
    assert(pogo_hw_faults_from_env(&faults));
    assert(faults.sram_mode == POGO_SRAM_FAULT_OFF);

    /* Power-loss model: writes before the cut persist, later writes are lost. */
    uint8_t memory[64] = {0};
    uint8_t snapshot[64] = {0};
    PogoHWFaults power = {
        .sram_mode = POGO_SRAM_FAULT_POWERLOSS,
        .sram_param = 2,
        .sram_snapshot = snapshot,
        .sram_snapshot_size = sizeof(snapshot),
    };
    memory[0] = 0x11; /* persisted before the loss */
    pogo_hw_faults_sram_step(&power, memory, sizeof(memory)); /* frame 0 */
    pogo_hw_faults_sram_step(&power, memory, sizeof(memory)); /* frame 1 */
    assert(!power.sram_frozen);
    pogo_hw_faults_sram_step(&power, memory, sizeof(memory)); /* frame 2: cut */
    assert(power.sram_frozen);
    memory[1] = 0x22; /* written after power was lost */
    pogo_hw_faults_sram_step(&power, memory, sizeof(memory)); /* frame 3 */
    assert(memory[0] == 0x11 && memory[1] == 0x00);

    /* Read-only: every frame restores the boot contents. */
    uint8_t ro_snapshot[64] = {0};
    ro_snapshot[0] = 0x33;
    PogoHWFaults readonly = {
        .sram_mode = POGO_SRAM_FAULT_READONLY,
        .sram_snapshot = ro_snapshot,
        .sram_snapshot_size = sizeof(ro_snapshot),
    };
    memory[0] = 0x99;
    assert(pogo_hw_faults_sram_step(&readonly, memory, sizeof(memory)));
    assert(memory[0] == 0x33);

    assert(!strcmp(pogo_hw_faults_rtc_name(POGO_RTC_FAULT_DRIFT), "drift"));
    assert(!strcmp(pogo_hw_faults_key_name(POGO_KEY_FAULT_BOUNCE), "bounce"));
    assert(!strcmp(pogo_hw_faults_sram_name(POGO_SRAM_FAULT_READONLY), "readonly"));
    assert(!strcmp(pogo_hw_faults_sram_name(POGO_SRAM_FAULT_POWERLOSS), "powerloss"));

    clear_fault_env();
    puts("hardware fault options: parse, RTC, key, SRAM helpers passed");
    return 0;
}
