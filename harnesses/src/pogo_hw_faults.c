#include "pogo_hw_faults.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static uint8_t bcd(unsigned value) {
    return (uint8_t)(((value / 10u) % 10u) << 4 | (value % 10u));
}

static int parse_key_list(const char *text, uint32_t *mask) {
    uint32_t parsed = 0;
    if (!text || !*text || !mask) return 0;
    if ((*text >= '0' && *text <= '9')) {
        char *end = NULL;
        unsigned long value = strtoul(text, &end, 0);
        if (!end || *end || value > 0x3FFul) return 0;
        *mask = (uint32_t)value;
        return 1;
    }
    const char *cursor = text;
    while (*cursor) {
        const char *plus = strchr(cursor, '+');
        size_t length = plus ? (size_t)(plus - cursor) : strlen(cursor);
        uint32_t bit = 0;
        if (length == 1 && (cursor[0] == 'A' || cursor[0] == 'a')) bit = 1u << 0;
        else if (length == 1 && (cursor[0] == 'B' || cursor[0] == 'b')) bit = 1u << 1;
        else if (length == 6 && !strncasecmp(cursor, "select", 6)) bit = 1u << 2;
        else if (length == 5 && !strncasecmp(cursor, "start", 5)) bit = 1u << 3;
        else if (length == 5 && !strncasecmp(cursor, "right", 5)) bit = 1u << 4;
        else if (length == 4 && !strncasecmp(cursor, "left", 4)) bit = 1u << 5;
        else if (length == 2 && !strncasecmp(cursor, "up", 2)) bit = 1u << 6;
        else if (length == 4 && !strncasecmp(cursor, "down", 4)) bit = 1u << 7;
        else if (length == 1 && (cursor[0] == 'R' || cursor[0] == 'r')) bit = 1u << 8;
        else if (length == 1 && (cursor[0] == 'L' || cursor[0] == 'l')) bit = 1u << 9;
        if (!bit) return 0;
        parsed |= bit;
        if (!plus) break;
        cursor = plus + 1;
        if (!*cursor) return 0;
    }
    *mask = parsed;
    return 1;
}

static void parse_rtc_fault(PogoHWFaults *faults, const char *value) {
    char name[32];
    const char *colon = strchr(value, ':');
    size_t length = colon ? (size_t)(colon - value) : strlen(value);
    if (length >= sizeof(name)) length = sizeof(name) - 1;
    memcpy(name, value, length);
    name[length] = '\0';

    if (!strcmp(name, "valid")) faults->rtc_mode = POGO_RTC_FAULT_VALID;
    else if (!strcmp(name, "zero")) faults->rtc_mode = POGO_RTC_FAULT_ZERO;
    else if (!strcmp(name, "garbage")) faults->rtc_mode = POGO_RTC_FAULT_GARBAGE;
    else if (!strcmp(name, "timeout")) faults->rtc_mode = POGO_RTC_FAULT_TIMEOUT;
    else if (!strcmp(name, "drift")) {
        faults->rtc_mode = POGO_RTC_FAULT_DRIFT;
        faults->rtc_param = 1;
        if (colon) {
            char *end = NULL;
            unsigned long param = strtoul(colon + 1, &end, 0);
            if (!end || *end || !param || param > 3600ul) {
                fprintf(stderr, "warning: ignoring malformed POGO_RTC_FAULT=%s\n", value);
                faults->rtc_mode = POGO_RTC_FAULT_OFF;
                return;
            }
            faults->rtc_param = (unsigned)param;
        }
    } else {
        fprintf(stderr, "warning: ignoring malformed POGO_RTC_FAULT=%s\n", value);
    }
}

static void parse_key_fault(PogoHWFaults *faults, const char *value) {
    const char *colon = strchr(value, ':');
    if (!strcmp(value, "drop")) {
        faults->key_mode = POGO_KEY_FAULT_DROP;
        return;
    }
    if (!colon) {
        fprintf(stderr, "warning: ignoring malformed POGO_KEY_FAULT=%s\n", value);
        return;
    }
    char name[32];
    size_t length = (size_t)(colon - value);
    if (length >= sizeof(name)) length = sizeof(name) - 1;
    memcpy(name, value, length);
    name[length] = '\0';

    const char *spec = colon + 1;
    const char *period_text = NULL;
    char spec_copy[96];
    if (!strcmp(name, "bounce")) {
        const char *second = strchr(spec, ':');
        if (second) {
            period_text = second + 1;
            size_t n = (size_t)(second - spec);
            if (n >= sizeof(spec_copy)) n = sizeof(spec_copy) - 1;
            memcpy(spec_copy, spec, n);
            spec_copy[n] = '\0';
            spec = spec_copy;
        }
    }
    uint32_t mask = 0;
    if (!parse_key_list(spec, &mask) || !mask) {
        fprintf(stderr, "warning: ignoring malformed POGO_KEY_FAULT=%s\n", value);
        return;
    }
    if (!strcmp(name, "stuck")) faults->key_mode = POGO_KEY_FAULT_STUCK;
    else if (!strcmp(name, "held")) faults->key_mode = POGO_KEY_FAULT_HELD;
    else if (!strcmp(name, "bounce")) {
        faults->key_mode = POGO_KEY_FAULT_BOUNCE;
        faults->key_param = 3;
        if (period_text) {
            char *end = NULL;
            unsigned long period = strtoul(period_text, &end, 0);
            if (!end || *end || !period || period > 3600ul) {
                fprintf(stderr, "warning: ignoring malformed POGO_KEY_FAULT=%s\n", value);
                faults->key_mode = POGO_KEY_FAULT_OFF;
                return;
            }
            faults->key_param = (unsigned)period;
        }
    } else {
        fprintf(stderr, "warning: ignoring malformed POGO_KEY_FAULT=%s\n", value);
        return;
    }
    faults->key_mask = mask;
}

static void parse_sram_fault(PogoHWFaults *faults, const char *value) {
    if (!strcmp(value, "corrupt")) faults->sram_mode = POGO_SRAM_FAULT_CORRUPT;
    else if (!strcmp(value, "zero")) faults->sram_mode = POGO_SRAM_FAULT_ZERO;
    else if (!strcmp(value, "garbage")) faults->sram_mode = POGO_SRAM_FAULT_GARBAGE;
    else if (!strcmp(value, "readonly")) faults->sram_mode = POGO_SRAM_FAULT_READONLY;
    else if (!strncmp(value, "powerloss", 9)) {
        unsigned long frame = 0;
        if (value[9] == ':') {
            char *end = NULL;
            frame = strtoul(value + 10, &end, 0);
            if (!end || *end) {
                fprintf(stderr, "warning: ignoring malformed POGO_SRAM_FAULT=%s\n", value);
                return;
            }
        } else if (value[9]) {
            fprintf(stderr, "warning: ignoring malformed POGO_SRAM_FAULT=%s\n", value);
            return;
        }
        faults->sram_mode = POGO_SRAM_FAULT_POWERLOSS;
        faults->sram_param = (unsigned)frame;
    } else fprintf(stderr, "warning: ignoring malformed POGO_SRAM_FAULT=%s\n", value);
}

int pogo_hw_faults_from_env(PogoHWFaults *faults) {
    if (!faults) return 0;
    memset(faults, 0, sizeof(*faults));
    const char *value = getenv("POGO_RTC_FAULT");
    if (value && *value) parse_rtc_fault(faults, value);
    value = getenv("POGO_KEY_FAULT");
    if (value && *value) parse_key_fault(faults, value);
    value = getenv("POGO_SRAM_FAULT");
    if (value && *value) parse_sram_fault(faults, value);
    pogo_hw_faults_rtc_reset(faults);
    return 1;
}

void pogo_hw_faults_sram_fill(unsigned mode, uint8_t *data, size_t size) {
    if (!data || !size) return;
    switch (mode) {
    case POGO_SRAM_FAULT_CORRUPT: {
        static const size_t offsets[] = {0, 17, 64, 255, 1024, 4096, 8191};
        for (size_t i = 0; i < sizeof(offsets) / sizeof(offsets[0]); ++i) {
            if (offsets[i] < size) data[offsets[i]] ^= 0xFFu;
        }
        break;
    }
    case POGO_SRAM_FAULT_ZERO:
        memset(data, 0, size);
        break;
    case POGO_SRAM_FAULT_GARBAGE: {
        uint32_t state = 0x9E3779B9u;
        for (size_t i = 0; i < size; ++i) {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            data[i] = (uint8_t)state;
        }
        break;
    }
    default:
        break;
    }
}

int pogo_hw_faults_sram_step(PogoHWFaults *faults, uint8_t *data, size_t size) {
    if (!faults || !data || !size || !faults->sram_snapshot ||
        faults->sram_snapshot_size != size) return 0;
    if (faults->sram_mode == POGO_SRAM_FAULT_READONLY) {
        memcpy(data, faults->sram_snapshot, size);
        return 1;
    }
    if (faults->sram_mode != POGO_SRAM_FAULT_POWERLOSS) return 0;
    /* Power is lost at the first boundary at or after sram_param: writes
     * up to that point persist, later writes are lost. */
    if (!faults->sram_frozen && faults->sram_frames >= faults->sram_param) {
        memcpy(faults->sram_snapshot, data, size);
        faults->sram_frozen = 1;
    }
    if (faults->sram_frozen) {
        memcpy(data, faults->sram_snapshot, size);
    }
    ++faults->sram_frames;
    return faults->sram_frozen;
}

void pogo_hw_faults_rtc_reset(PogoHWFaults *faults) {
    if (!faults) return;
    faults->rtc_seconds = 10u * 3600u + 47u * 60u + 23u;
    faults->rtc_commands = 0;
    faults->rtc_nack_active = 0;
}

int pogo_hw_faults_rtc_command(PogoHWFaults *faults) {
    if (!faults) return 0;
    if (faults->rtc_mode != POGO_RTC_FAULT_TIMEOUT) {
        faults->rtc_nack_active = 0;
        return 0;
    }
    ++faults->rtc_commands;
    faults->rtc_nack_active = (faults->rtc_commands & 1u) != 0;
    return faults->rtc_nack_active;
}

int pogo_hw_faults_rtc_output(const PogoHWFaults *faults) {
    return faults ? faults->rtc_nack_active : 0;
}

int pogo_hw_faults_rtc_time(PogoHWFaults *faults, uint8_t time[7]) {
    if (!faults || !time) return 0;
    switch (faults->rtc_mode) {
    case POGO_RTC_FAULT_VALID:
        time[0] = 0x26; /* 2026-12-08, Tuesday, 10:47:23 */
        time[1] = 0x12;
        time[2] = 0x08;
        time[3] = 0x02;
        time[4] = 0x10;
        time[5] = 0x47;
        time[6] = 0x23;
        return 1;
    case POGO_RTC_FAULT_ZERO:
        memset(time, 0, 7);
        return 1;
    case POGO_RTC_FAULT_GARBAGE:
        memset(time, 0xFF, 7);
        return 1;
    case POGO_RTC_FAULT_DRIFT: {
        uint32_t seconds = faults->rtc_seconds;
        unsigned step = faults->rtc_param ? faults->rtc_param : 1;
        faults->rtc_seconds = (uint32_t)((faults->rtc_seconds + step) %
                                         (24u * 3600u));
        time[0] = 0x26;
        time[1] = 0x12;
        time[2] = 0x08;
        time[3] = 0x02;
        time[4] = bcd(seconds / 3600u);
        time[5] = bcd((seconds / 60u) % 60u);
        time[6] = bcd(seconds % 60u);
        return 1;
    }
    default:
        return 0;
    }
}

uint32_t pogo_hw_faults_keys(const PogoHWFaults *faults, uint32_t keys,
                             unsigned long frame) {
    if (!faults) return keys;
    switch (faults->key_mode) {
    case POGO_KEY_FAULT_STUCK:
    case POGO_KEY_FAULT_HELD:
        return keys | faults->key_mask;
    case POGO_KEY_FAULT_BOUNCE: {
        unsigned period = faults->key_param ? faults->key_param : 3;
        if (((frame / period) & 1u) == 0) return keys | faults->key_mask;
        return keys;
    }
    case POGO_KEY_FAULT_DROP:
        return 0;
    default:
        return keys;
    }
}

const char *pogo_hw_faults_rtc_name(unsigned mode) {
    switch (mode) {
    case POGO_RTC_FAULT_VALID: return "valid";
    case POGO_RTC_FAULT_ZERO: return "zero";
    case POGO_RTC_FAULT_GARBAGE: return "garbage";
    case POGO_RTC_FAULT_TIMEOUT: return "timeout";
    case POGO_RTC_FAULT_DRIFT: return "drift";
    default: return "off";
    }
}

const char *pogo_hw_faults_key_name(unsigned mode) {
    switch (mode) {
    case POGO_KEY_FAULT_STUCK: return "stuck";
    case POGO_KEY_FAULT_HELD: return "held";
    case POGO_KEY_FAULT_BOUNCE: return "bounce";
    case POGO_KEY_FAULT_DROP: return "drop";
    default: return "off";
    }
}

const char *pogo_hw_faults_sram_name(unsigned mode) {
    switch (mode) {
    case POGO_SRAM_FAULT_CORRUPT: return "corrupt";
    case POGO_SRAM_FAULT_ZERO: return "zero";
    case POGO_SRAM_FAULT_GARBAGE: return "garbage";
    case POGO_SRAM_FAULT_READONLY: return "readonly";
    case POGO_SRAM_FAULT_POWERLOSS: return "powerloss";
    default: return "off";
    }
}
