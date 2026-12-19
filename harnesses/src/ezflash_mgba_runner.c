#include "ezflash_mgba_sd.h"
#include "audio_capture.h"
#include "pogo_hw_faults.h"

#include <mgba/core/config.h>
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/core/timing.h>
#include <mgba/gba/core.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gba/io.h>
#include <mgba/internal/gba/input.h>
#include <mgba-util/image.h>
#include <mgba-util/vfs.h>

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/* Numeric-only flag parsing, matching the SuperCard runner's env_u32:
 * unset/empty/"0" is off, any fully-parsed nonzero number is on, and
 * anything else (e.g. "true") is off with a warning. */
static int env_flag(const char *name) {
    const char *value = getenv(name);
    if (!value || !*value) return 0;
    char *end = NULL;
    unsigned long parsed = strtoul(value, &end, 0);
    if (end && !*end) return parsed != 0;
    fprintf(stderr, "warning: ignoring malformed %s=%s (treating as off)\n", name, value);
    return 0;
}

static int same_file_path(const char *a, const char *b) {
    if (!a || !b) return 0;
    if (strcmp(a, b) == 0) return 1;
    char ra[PATH_MAX], rb[PATH_MAX];
    return realpath(a, ra) && realpath(b, rb) && strcmp(ra, rb) == 0;
}

static void quiet_log(struct mLogger *logger, int category,
                      enum mLogLevel level, const char *format, va_list args) {
    (void)logger; (void)category; (void)level; (void)format; (void)args;
}

typedef struct {
    unsigned long first_frame;
    unsigned long last_frame;
    unsigned first_line;   /* line-scoped events: first VCOUNT, 0..227 */
    int line_scoped;
    uint32_t mask;
} KeyEvent;

/* mGBA increments its frame counter at the start of VBlank (VCOUNT 160), so a
 * frame iteration runs 160..227 then 0..159. Map VCOUNT to a monotonic
 * 0..227 position so line-scoped key events apply in occurrence order. */
static unsigned ez_frame_position(int vcount) {
    return (unsigned)((vcount + 228 - 160) % 228);
}

static int ez_event_in_frame(const KeyEvent *event, unsigned long frame) {
    return event->first_frame <= frame && frame <= event->last_frame;
}

static int ez_line_keys_active(const KeyEvent *events, size_t count,
                               unsigned long frame) {
    for (size_t i = 0; i < count; ++i)
        if (events[i].line_scoped && ez_event_in_frame(&events[i], frame))
            return 1;
    return 0;
}

/* The last line-scoped event at or before the current beam position wins, so
 * a later event can release keys pressed by an earlier one (mask 0). */
static uint32_t ez_line_keys_mask(const KeyEvent *events, size_t count,
                                  unsigned long frame, int vcount) {
    unsigned position = ez_frame_position(vcount);
    unsigned best = 0;
    int have = 0;
    uint32_t mask = 0;
    for (size_t i = 0; i < count; ++i) {
        const KeyEvent *event = &events[i];
        if (!event->line_scoped || !ez_event_in_frame(event, frame))
            continue;
        unsigned event_position = ez_frame_position((int)event->first_line);
        if (event_position <= position && (!have || event_position >= best)) {
            best = event_position;
            have = 1;
            mask = event->mask;
        }
    }
    return mask;
}

static uint32_t env_u32(const char *name, uint32_t fallback) {
    const char *text = getenv(name);
    if (!text || !*text) return fallback;
    char *end = NULL;
    unsigned long value = strtoul(text, &end, 0);
    if (end && !*end && value <= UINT32_MAX) return (uint32_t)value;
    fprintf(stderr, "warning: ignoring malformed %s=%s (using default %u)\n",
            name, text, fallback);
    return fallback;
}

static uint32_t read_le32(const uint8_t *memory, unsigned offset) {
    return (uint32_t)memory[offset] |
           ((uint32_t)memory[offset + 1u] << 8) |
           ((uint32_t)memory[offset + 2u] << 16) |
           ((uint32_t)memory[offset + 3u] << 24);
}

static uint64_t hash_bytes(const uint8_t *memory, unsigned offset,
                           size_t length, size_t mem_size) {
    uint64_t hash = UINT64_C(14695981039346656037);
    if (offset > mem_size || length > mem_size - offset) return 0;
    for (size_t i = 0; i < length; ++i) {
        hash ^= memory[offset + i];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

/* Same span rules as the SuperCard runner: EWRAM, IWRAM, VRAM or palette. */
static uint8_t *plugin_ram_span(struct GBA *gba, uint32_t address, uint32_t size) {
    if (address >= 0x02000000u && size <= 0x40000u &&
        address - 0x02000000u <= 0x40000u - size)
        return (uint8_t *)gba->memory.wram + (address - 0x02000000u);
    if (address >= 0x03000000u && size <= 0x8000u &&
        address - 0x03000000u <= 0x8000u - size)
        return (uint8_t *)gba->memory.iwram + (address - 0x03000000u);
    if (address >= 0x06000000u && size <= 0x18000u &&
        address - 0x06000000u <= 0x18000u - size)
        return (uint8_t *)gba->video.vram + (address - 0x06000000u);
    if (address >= 0x05000000u && size <= 0x400u &&
        address - 0x05000000u <= 0x400u - size)
        return (uint8_t *)gba->video.palette + (address - 0x05000000u);
    return NULL;
}

static void ez_line_keys_apply(const KeyEvent *events, size_t count,
                               unsigned long frame, uint32_t frame_keys,
                               const PogoHWFaults *faults, struct mCore *core,
                               int *vcount, uint32_t *mask, int trace) {
    int current = ((struct GBA *)core->board)->video.vcount;
    if (current == *vcount) return;
    *vcount = current;
    uint32_t next = ez_line_keys_mask(events, count, frame, current);
    if (next == *mask) return;
    *mask = next;
    uint32_t keys = pogo_hw_faults_keys(faults, frame_keys | next, frame);
    core->setKeys(core, keys);
    if (trace)
        printf("key_change frame=%lu vcount=%d keys=0x%03" PRIX32 "\n",
               frame, current, keys);
}

static void apply_sd_fault_env(unsigned *mode, unsigned *param)
{
    const char *s = getenv("POGO_SD_FAULT");
    *mode = POGO_SD_FAULT_NONE;
    *param = 0;
    if (!s || !*s) return;
    if (!strcmp(s, "nocard")) *mode = POGO_SD_FAULT_NOCARD;
    else if (!strcmp(s, "timeout")) *mode = POGO_SD_FAULT_TIMEOUT;
    else if (!strcmp(s, "corrupt")) *mode = POGO_SD_FAULT_CORRUPT;
    else if (!strncmp(s, "periodic:", 9)) {
        *mode = POGO_SD_FAULT_PERIODIC;
        *param = (unsigned)strtoul(s + 9, NULL, 10);
        if (!*param) *param = 16;
    } else {
        fprintf(stderr, "POGO_SD_FAULT must be nocard, timeout, corrupt or periodic:N\n");
    }
}

/* POGO_NOR_FAULT=corrupt|write-fail|erase-fail[:s71|:s98|:both]
 * The default target is both NOR models so save-path faults surface
 * wherever the guest stores data. */
static unsigned apply_nor_fault_env(int *target_s71, int *target_s98)
{
    const char *s = getenv("POGO_NOR_FAULT");
    *target_s71 = 1;
    *target_s98 = 1;
    if (!s || !*s) return POGO_NOR_FAULT_NONE;
    char name[32];
    const char *colon = strchr(s, ':');
    size_t length = colon ? (size_t)(colon - s) : strlen(s);
    if (length >= sizeof(name)) length = sizeof(name) - 1;
    memcpy(name, s, length);
    name[length] = '\0';
    if (colon) {
        if (!strcmp(colon + 1, "s71")) *target_s98 = 0;
        else if (!strcmp(colon + 1, "s98")) *target_s71 = 0;
        else if (!strcmp(colon + 1, "both")) { /* default */ }
        else {
            fprintf(stderr, "POGO_NOR_FAULT target must be s71, s98 or both\n");
            return POGO_NOR_FAULT_NONE;
        }
    }
    if (!strcmp(name, "corrupt")) return POGO_NOR_FAULT_CORRUPT;
    if (!strcmp(name, "write-fail") || !strcmp(name, "writefail"))
        return POGO_NOR_FAULT_WRITE_FAIL;
    if (!strcmp(name, "erase-fail") || !strcmp(name, "erasefail"))
        return POGO_NOR_FAULT_ERASE_FAIL;
    fprintf(stderr,
            "POGO_NOR_FAULT must be corrupt, write-fail or erase-fail[:s71|:s98|:both]\n");
    return POGO_NOR_FAULT_NONE;
}

/* POGO_EZ_STATUS_FAULT=busy[:N] makes each new command report busy for
 * N status polls (default 16), mirroring the boot harness SPI busy flag. */
static void apply_ez_status_fault_env(unsigned *mode, unsigned *param)
{
    const char *s = getenv("POGO_EZ_STATUS_FAULT");
    *mode = POGO_EZ_STATUS_FAULT_NONE;
    *param = 0;
    if (!s || !*s) return;
    if (!strncmp(s, "busy:", 5)) {
        *mode = POGO_EZ_STATUS_FAULT_BUSY;
        *param = (unsigned)strtoul(s + 5, NULL, 10);
        if (!*param) *param = 16;
    } else if (!strcmp(s, "busy")) {
        *mode = POGO_EZ_STATUS_FAULT_BUSY;
        *param = 16;
    } else {
        fputs("POGO_EZ_STATUS_FAULT must be busy or busy:N\n", stderr);
    }
}

int main(int argc, char **argv) {
    if (argc < 4 || argc > 6) {
        fprintf(stderr, "usage: %s <matching-ez-kernel.gba> <frames> <raw-sd-image> [capture.ppm [frame:mask,...]]\n", argv[0]);
        fprintf(stderr, "  key events accept taps (300:0x80), held ranges (300-310:0x80)\n");
        fprintf(stderr, "  or beam-edge changes (300.120:0x80,300.140:0x0)\n");
        return 2;
    }
    char *end = NULL;
    unsigned long frames = strtoul(argv[2], &end, 10);
    if (!end || *end || !frames || frames > 1000000) return 2;
    int plugin_gate = getenv("PLUGIN_GATE_ADDR") || getenv("PLUGIN_GATE_START") ||
                      getenv("PLUGIN_GATE_STOP") || getenv("PLUGIN_STATE_ADDR") ||
                      getenv("PLUGIN_STATE_SIZE");
    uint32_t plugin_gate_addr = env_u32("PLUGIN_GATE_ADDR", 0);
    uint32_t plugin_gate_start = env_u32("PLUGIN_GATE_START", 0);
    uint32_t plugin_gate_stop = env_u32("PLUGIN_GATE_STOP", 0);
    uint32_t plugin_state_addr = env_u32("PLUGIN_STATE_ADDR", 0);
    uint32_t plugin_state_size = env_u32("PLUGIN_STATE_SIZE", 0);
    if (plugin_gate && (!plugin_gate_start || !plugin_gate_stop ||
        plugin_gate_start == plugin_gate_stop || (plugin_gate_addr & 3u) ||
        !plugin_state_size)) {
        fputs("plugin gate requires an aligned address, distinct nonzero "
              "checkpoints, and a state range\n", stderr);
        return 2;
    }
    mLogSetDefaultLogger(&(struct mLogger){.log = quiet_log});
    struct mCore *core = GBACoreCreate();
    EZFlashSDModel model = {0};
    EZFlashPSRAMModel psram = {0};
    EZFlashNORModel nor = {0};
    EZFlashNORModel nor_s98 = {0};
    EZFlashMGBASD adapter = {0};
    PogoHWFaults hw_faults;
    pogo_hw_faults_from_env(&hw_faults);
    unsigned nor_fault_mode = POGO_NOR_FAULT_NONE;
    int nor_fault_s71 = 1, nor_fault_s98 = 1;
    mColor *video = NULL;
    int config_ready = 0;
    AudioWavCapture audio_capture = {0};
    const char *audio_capture_path = getenv("POGO_CAPTURE_AUDIO");
    int audio_require_active = env_flag("POGO_REQUIRE_AUDIO_ACTIVE");
    int audio_require_nonsilent = env_flag("POGO_REQUIRE_NONSILENT_AUDIO");
    int result = 1;
    if (!core || !core->init(core)) goto cleanup;
    mCoreInitConfig(core, NULL);
    config_ready = 1;
    if (!mCoreLoadFile(core, argv[1])) {
        fprintf(stderr, "mGBA could not load kernel %s\n", argv[1]);
        goto cleanup;
    }
    if (!ezflash_sd_model_open(&model, argv[3], 0)) {
        fprintf(stderr, "could not open raw SD image %s\n", argv[3]);
        goto cleanup;
    }
    apply_sd_fault_env(&model.sd_fault_mode, &model.sd_fault_param);
    apply_ez_status_fault_env(&model.status_fault_mode, &model.status_fault_param);
    if (!ezflash_psram_model_init(&psram)) {
        fputs("could not allocate synthetic EZ PSRAM\n", stderr);
        goto cleanup;
    }
    if (!ezflash_nor_model_init(&nor, argv[1])) {
        fputs("could not initialize source-shaped synthetic S71 NOR\n", stderr);
        goto cleanup;
    }
    if (!ezflash_nor_model_init_window(&nor_s98, EZFLASH_S98_NOR_BASE,
                                       0x20000u, NULL, 0xFFFFu)) {
        fputs("could not initialize source-shaped synthetic S98 NOR\n", stderr);
        goto cleanup;
    }
    nor_fault_mode = apply_nor_fault_env(&nor_fault_s71, &nor_fault_s98);
    if (nor_fault_s71) nor.fault_mode = nor_fault_mode;
    if (nor_fault_s98) nor_s98.fault_mode = nor_fault_mode;
    unsigned width = 0, height = 0;
    core->baseVideoSize(core, &width, &height);
    if (!width || !height || !(video = calloc((size_t)width * height, sizeof(*video))))
        goto cleanup;
    core->setVideoBuffer(core, video, width);
    /* Optional real BIOS: mGBA defaults to its HLE BIOS. The image is
     * copyrighted, so it is user-supplied via GBA_BIOS and never tracked;
     * mGBA owns the VFile after a successful load. */
    const char *bios_path = getenv("GBA_BIOS");
    if (bios_path && *bios_path) {
        struct VFile *bios = VFileOpen(bios_path, O_RDONLY);
        if (!bios || !core->loadBIOS(core, bios, 0)) {
            fprintf(stderr, "GBA_BIOS: could not load %s (need a 16 KiB GBA BIOS image)\n",
                    bios_path);
            if (bios) bios->close(bios);
            goto cleanup;
        }
        printf("bios=%s (user-supplied; HLE disabled)\n", bios_path);
    }
    core->reset(core);
    struct GBA *fault_gba = core->board;
    const uint8_t *plugin_gate_word = NULL, *plugin_state = NULL;
    if (plugin_gate) {
        plugin_gate_word = plugin_ram_span(fault_gba, plugin_gate_addr, 4);
        plugin_state = plugin_ram_span(fault_gba, plugin_state_addr, plugin_state_size);
        if (!plugin_gate_word || !plugin_state) {
            fputs("plugin checkpoint and state ranges must each fit within GBA memory\n",
                  stderr);
            goto cleanup;
        }
    }
    int plugin_started = 0, plugin_stopped = 0;
    uint32_t plugin_last_cycles = 0;
    uint64_t plugin_cycles = 0;
    if (!pogo_hw_faults_rtc_install(&hw_faults, core)) {
        fputs("warning: could not install configured RTC fault\n", stderr);
    }
    const char *sram_seed = getenv("POGO_SRAM_SEED");
    if (sram_seed && *sram_seed) {
        struct GBA *seed_gba = core->board;
        GBASavedataForceType(&seed_gba->memory.savedata, GBA_SAVEDATA_SRAM);
        if (!seed_gba->memory.savedata.data) {
            fprintf(stderr, "could not allocate SRAM backing store for seed %s\n", sram_seed);
            result = 2;
            goto cleanup;
        }
        FILE *sf = fopen(sram_seed, "rb");
        if (!sf) {
            fprintf(stderr, "could not open SRAM seed %s\n", sram_seed);
            result = 2;
            goto cleanup;
        }
        size_t got = fread(seed_gba->memory.savedata.data, 1, 0x8000, sf);
        int oversized = got == 0x8000 && fgetc(sf) != EOF;
        int read_error = ferror(sf);
        int close_error = fclose(sf) != 0;
        if (read_error || close_error || oversized) {
            fprintf(stderr, "SRAM seed %s: %s\n", sram_seed,
                    oversized ? "seed exceeds the 0x8000-byte SRAM store"
                              : "read/close failed");
            result = 2;
            goto cleanup;
        }
        fprintf(stderr, "SRAM seed %s: %zu bytes\n", sram_seed, got);
    }
    if (!pogo_hw_faults_sram_start(&hw_faults, fault_gba)) {
        fputs("could not apply configured SRAM fault\n", stderr);
        result = 2;
        goto cleanup;
    }
    int audio_recording = (audio_capture_path && *audio_capture_path) ||
                          audio_require_active || audio_require_nonsilent;
    if (audio_capture_path && *audio_capture_path &&
        (same_file_path(audio_capture_path, argv[1]) ||
         same_file_path(audio_capture_path, argv[3]))) {
        fputs("audio capture path matches kernel/SD image path; refusing to truncate it\n", stderr);
        result = 2;
        goto cleanup;
    }
    if (audio_recording &&
        !audio_capture_begin(core, audio_capture_path, &audio_capture)) goto cleanup;
    if (!ezflash_mgba_sd_attach(&adapter, core, &model, &psram, &nor,
                                &nor_s98)) goto cleanup;
    KeyEvent key_events[64];
    size_t key_count = 0;
    if (argc == 6) {
        char *events = strdup(argv[5]);
        if (!events) goto cleanup;
        char *save = NULL;
        size_t events_len = strlen(events);
        if (!events_len || events[0] == ',' || events[events_len - 1] == ',' ||
            strstr(events, ",,")) {
            fputs("key-event list is empty or has empty entries\n", stderr);
            free(events);
            result = 2;
            goto cleanup;
        }
        for (char *event = strtok_r(events, ",", &save); event;
             event = strtok_r(NULL, ",", &save)) {
            char *colon = strchr(event, ':');
            char *dot = strchr(event, '.');
            char *frame_end = NULL, *last_end = NULL, *mask_end = NULL;
            char *line_end = NULL;
            if (!colon || key_count == 64 || (dot && dot > colon)) {
                free(events);
                goto cleanup;
            }
            *colon = '\0';
            char *mask_text = colon + 1;
            char *dash = strchr(event, '-');
            unsigned long first, last, line = 0;
            int line_scoped = 0;
            if (dash) {
                *dash = '\0';
                if (dot || !event[0] || !dash[1]) { free(events); goto cleanup; }
                first = strtoul(event, &frame_end, 10);
                last = strtoul(dash + 1, &last_end, 10);
            } else {
                if (dot) {
                    *dot++ = '\0';
                    line = strtoul(dot, &line_end, 10);
                    line_scoped = 1;
                }
                first = strtoul(event, &frame_end, 10);
                last = first;
            }
            unsigned long mask = strtoul(mask_text, &mask_end, 0);
            if (!frame_end || frame_end == event || *frame_end ||
                !mask_end || mask_end == mask_text || *mask_end ||
                (dash && (!last_end || last_end == dash + 1 || *last_end)) ||
                (line_scoped && (!line_end || line_end == dot || *line_end ||
                                 line > 227)) ||
                first > last || last >= frames || mask > 0x3FFu) {
                free(events);
                goto cleanup;
            }
            key_events[key_count++] = (KeyEvent) {
                .first_frame = first,
                .last_frame = last,
                .first_line = (unsigned)line,
                .line_scoped = line_scoped,
                .mask = (uint32_t)mask,
            };
        }
        free(events);
    }
    uint32_t frame_start = core->frameCounter(core);
    int trace_pc = getenv("POGO_EZ_TRACE_PC") != NULL;
    int trace_keys = getenv("POGO_TRACE_KEYS") != NULL;
    for (unsigned long frame = 0; frame < frames; ++frame) {
        uint32_t frame_keys = 0;
        for (size_t i = 0; i < key_count; ++i)
            if (!key_events[i].line_scoped &&
                frame >= key_events[i].first_frame &&
                frame <= key_events[i].last_frame)
                frame_keys |= key_events[i].mask;
        int line_keys_active = ez_line_keys_active(key_events, key_count, frame);
        int line_keys_vcount = line_keys_active ?
            ((struct GBA *)core->board)->video.vcount : -1;
        uint32_t line_keys_mask = line_keys_active ?
            ez_line_keys_mask(key_events, key_count, frame, line_keys_vcount) : 0;
        uint32_t keys = pogo_hw_faults_keys(
            &hw_faults, frame_keys | line_keys_mask, frame);
        core->setKeys(core, keys);
        if (trace_keys && line_keys_active)
            printf("key_change frame=%lu vcount=%d keys=0x%03" PRIX32 "\n",
                   frame, line_keys_vcount, keys);
        if (plugin_gate || line_keys_active) {
            uint32_t frame_before = core->frameCounter(core);
            while (core->frameCounter(core) == frame_before && !plugin_stopped) {
                core->step(core);
                if (line_keys_active)
                    ez_line_keys_apply(key_events, key_count, frame, frame_keys,
                                       &hw_faults, core, &line_keys_vcount,
                                       &line_keys_mask, trace_keys);
                if (plugin_gate) {
                    uint32_t checkpoint = read_le32(plugin_gate_word, 0);
                    if (checkpoint != (plugin_started ? plugin_gate_stop
                                                     : plugin_gate_start))
                        continue;
                    uint32_t now = (uint32_t)mTimingCurrentTime(&fault_gba->timing);
                    if (plugin_started) plugin_cycles += now - plugin_last_cycles;
                    printf("plugin_gate edge=%s checkpoint=0x%08" PRIX32
                           " gba_cycles=%" PRIu64 " state=%016" PRIX64
                           " vram=%016" PRIX64 "\n",
                           plugin_started ? "stop" : "start", checkpoint,
                           plugin_cycles,
                           hash_bytes(plugin_state, 0, plugin_state_size,
                                      plugin_state_size),
                           hash_bytes((const uint8_t *)fault_gba->video.vram,
                                      0, 0x18000u, 0x18000u));
                    if (plugin_started) {
                        plugin_stopped = 1;
                    } else {
                        plugin_started = 1;
                        plugin_last_cycles = now;
                    }
                }
            }
            if (plugin_started && !plugin_stopped) {
                /* A frame is shorter than one wrap of the core cycle counter. */
                uint32_t now = (uint32_t)mTimingCurrentTime(&fault_gba->timing);
                plugin_cycles += now - plugin_last_cycles;
                plugin_last_cycles = now;
            }
        } else {
            core->runFrame(core);
        }
        pogo_hw_faults_sram_frame(&hw_faults, fault_gba);
        if (audio_capture.recording && !audio_capture_drain(core, &audio_capture)) {
            audio_capture_abort(&audio_capture);
            goto cleanup;
        }
        if (trace_pc) {
            uint32_t frame_pc = 0;
            (void)core->readRegister(core, "pc", &frame_pc);
            printf("trace frame=%lu pc=0x%08" PRIX32 " sd_commands=%" PRIu64
                   " sd_reads=%" PRIu64 " sd_writes=%" PRIu64
                   " last_lba=%" PRIu32 " last_blocks=%u last_write=%u"
                   " keys=0x%03X keycnt=0x%04X ie=0x%04X if=0x%04X"
                   " ime=0x%04X dispstat=0x%04X vcount=%u"
                   " irq_masked=%u halted=%d\n",
                   frame, frame_pc, model.commands, model.blocks_read,
                   model.blocks_written, model.last_command_sector,
                   model.last_command_blocks, model.last_command_write,
                   ((struct GBA *)core->board)->keysActive,
                   ((struct GBA *)core->board)->memory.io[GBA_REG_KEYCNT / 2u],
                   ((struct GBA *)core->board)->memory.io[GBA_REG_IE / 2u],
                   ((struct GBA *)core->board)->memory.io[GBA_REG_IF / 2u],
                   ((struct GBA *)core->board)->memory.io[GBA_REG_IME / 2u],
                   ((struct GBA *)core->board)->memory.io[GBA_REG_DISPSTAT / 2u],
                   ((struct GBA *)core->board)->memory.io[GBA_REG_VCOUNT / 2u],
                   ((struct GBA *)core->board)->cpu->cpsr.i,
                   ((struct GBA *)core->board)->cpu->halted);
        }
    }
    uint32_t pc = 0;
    (void)core->readRegister(core, "pc", &pc);
    struct GBA *gba = core->board;
    unsigned video_width = 0, video_height = 0;
    const void *pixels = NULL;
    size_t stride = 0;
    core->currentVideoSize(core, &video_width, &video_height);
    core->getPixels(core, &pixels, &stride);
    uint64_t video_hash = UINT64_C(14695981039346656037);
    if (pixels && stride >= video_width) {
        for (unsigned y = 0; y < video_height; ++y) {
            const mColor *row = (const mColor *)pixels + y * stride;
            for (unsigned x = 0; x < video_width; ++x) {
                mColor color = row[x];
                for (unsigned b = 0; b < sizeof(color); ++b) {
                    video_hash ^= (uint8_t)(color >> (b * 8u));
                    video_hash *= UINT64_C(1099511628211);
                }
            }
        }
    }
    if (audio_capture.recording) {
        if (!audio_capture_finish(core, &audio_capture)) goto cleanup;
        audio_capture_print_state(core);
        if (!audio_capture_verify(core, &audio_capture, audio_require_active,
                                  audio_require_nonsilent)) goto cleanup;
    }
    if (argc >= 5 && (same_file_path(argv[4], argv[1]) || same_file_path(argv[4], argv[3]))) {
        fprintf(stderr, "capture path matches kernel/image path; refusing to truncate it\n");
        result = 2;
        goto cleanup;
    }
    if (argc >= 5) {
        FILE *capture = fopen(argv[4], "wb");
        if (!capture || !pixels) {
            if (capture) fclose(capture);
            goto cleanup;
        }
        fprintf(capture, "P6\n%u %u\n255\n", video_width, video_height);
        for (unsigned y = 0; y < video_height; ++y) {
            const mColor *row = (const mColor *)pixels + y * stride;
            for (unsigned x = 0; x < video_width; ++x) {
                mColor color = row[x];
#ifdef COLOR_16_BIT
                uint8_t rgb[3] = {M_R8(color), M_G8(color), M_B8(color)};
#else
                uint8_t rgb[3] = {(uint8_t)color, (uint8_t)(color >> 8),
                                  (uint8_t)(color >> 16)};
#endif
                if (fwrite(rgb, sizeof(rgb), 1, capture) != 1) {
                    fclose(capture);
                    goto cleanup;
                }
            }
        }
        if (fclose(capture)) goto cleanup;
    }
    printf("profile_kernel=%s requested_frames=%lu frame_delta=%" PRIu32
           " pc=0x%08" PRIX32 " commands=%" PRIu64 " blocks_read=%" PRIu64
           " blocks_written=%" PRIu64 " failures=%" PRIu64
           " synthetic_reads=%" PRIu64 " synthetic_writes=%" PRIu64
           " psram_reads=%" PRIu64 " psram_writes=%" PRIu64
           " nor_reads=%" PRIu64 " nor_writes=%" PRIu64
           " nor_s98_reads=%" PRIu64 " nor_s98_writes=%" PRIu64
           " nor_erases=%" PRIu64 " nor_program_words=%" PRIu64
           " nor_s98_erases=%" PRIu64 " nor_s98_program_words=%" PRIu64
           " delegated_reads=%" PRIu64 " delegated_writes=%" PRIu64
           " framebuffer=%ux%u fnv64=%016" PRIX64 " capture=%s"
           " ie=0x%04X if=0x%04X ime=0x%04X dispstat=0x%04X vcount=%u"
           " keycnt=0x%04X keys=0x%03X halted=%d"
           " image=%s status=synthetic-ready-0 timing=UNVERIFIED"
           " sd_fault=%u/%u rtc_fault=%u key_fault=%u/0x%03X sram_fault=%u"
           " nor_fault=%u ez_status_fault=%u/%u\n",
           argv[1], frames, core->frameCounter(core) - frame_start, pc,
           model.commands, model.blocks_read, model.blocks_written, model.failures,
           adapter.synthetic_reads, adapter.synthetic_writes,
           adapter.psram_reads, adapter.psram_writes,
           adapter.nor_reads, adapter.nor_writes,
           adapter.nor_s98_reads, adapter.nor_s98_writes,
           nor.erase_commands, nor.program_words,
           nor_s98.erase_commands, nor_s98.program_words,
           adapter.delegated_reads, adapter.delegated_writes,
           video_width, video_height, video_hash, argc >= 5 ? argv[4] : "(none)",
           gba->memory.io[GBA_REG_IE / 2u], gba->memory.io[GBA_REG_IF / 2u],
           gba->memory.io[GBA_REG_IME / 2u], gba->memory.io[GBA_REG_DISPSTAT / 2u],
           gba->memory.io[GBA_REG_VCOUNT / 2u], gba->memory.io[GBA_REG_KEYCNT / 2u],
           gba->keysActive, gba->cpu->halted,
           argv[3], model.sd_fault_mode, model.sd_fault_param,
           hw_faults.rtc_mode, hw_faults.key_mode, (unsigned)hw_faults.key_mask,
           hw_faults.sram_mode, nor_fault_mode,
           model.status_fault_mode, model.status_fault_param);
    if (getenv("POGO_EZ_TRACE_REGS")) {
        fprintf(stderr, "final_cpu cpsr=0x%08" PRIX32, gba->cpu->cpsr.packed);
        for (unsigned reg = 0; reg < 16; ++reg)
            fprintf(stderr, " r%u=0x%08" PRIX32, reg, gba->cpu->gprs[reg]);
        fputc('\n', stderr);
    }
    const char *trace_word = getenv("POGO_EZ_TRACE_EWRAM");
    if (trace_word) {
        char *address_end = NULL;
        unsigned long address = strtoul(trace_word, &address_end, 0);
        if (!address_end || *address_end || address < 0x02000000u ||
            address > 0x02040000u - 8u || (address & 3u)) {
            fprintf(stderr, "invalid POGO_EZ_TRACE_EWRAM address\n");
            goto cleanup;
        }
        size_t offset = (address - 0x02000000u) / 4u;
        printf("ewram[%08lX]=%08" PRIX32 " ewram[%08lX]=%08" PRIX32 "\n",
               address, gba->memory.wram[offset], address + 4u,
               gba->memory.wram[offset + 1u]);
    }
    int plugin_failed = plugin_gate && (!plugin_started || !plugin_stopped ||
                                        !plugin_cycles);
    if (plugin_failed)
        fputs("plugin replay did not reach both checkpoints\n", stderr);
    result = (model.failures || plugin_failed) ? 1 : 0;
    /* WAITCNT assertion and model-sensitivity probe. mGBA's wait states are a
     * software timing model, not physical ARM7 timing. */
    const char *expect_waitcnt = getenv("POGO_EXPECT_WAITCNT");
    if (expect_waitcnt && *expect_waitcnt) {
        char *end = NULL;
        unsigned long expected = strtoul(expect_waitcnt, &end, 0);
        uint32_t actual = gba->memory.io[GBA_REG_WAITCNT >> 1] & 0x7FFFu;
        int ok = end && !*end && expected <= 0x7FFFu && actual == expected;
        printf("waitcnt_check actual=0x%04" PRIX32 " expected=%s %s\n",
               actual, expect_waitcnt, ok ? "OK" : "FAIL");
        if (!ok) result = 2;
    }
    const char *waitcnt_probe = getenv("POGO_WAITCNT_PROBE");
    if (waitcnt_probe && *waitcnt_probe) {
        char *copy = strdup(waitcnt_probe);
        for (char *token = copy ? strtok(copy, ",") : NULL; token;
             token = strtok(NULL, ",")) {
            char *end = NULL;
            unsigned long value = strtoul(token, &end, 0);
            if (!end || *end || value > 0x7FFFu) {
                fprintf(stderr, "warning: ignoring malformed POGO_WAITCNT_PROBE=%s\n",
                        token);
                continue;
            }
            GBAAdjustWaitstates(gba, (uint16_t)value);
            printf("waitcnt_probe value=0x%04lX rom0_nonseq16=%d rom0_seq16=%d"
                   " active_nonseq16=%d active_seq16=%d\n",
                   value, gba->memory.waitstatesNonseq16[0x08],
                   gba->memory.waitstatesSeq16[0x08],
                   gba->cpu->memory.activeNonseqCycles16,
                   gba->cpu->memory.activeSeqCycles16);
        }
        free(copy);
    }
    const char *save_out = getenv("POGO_SAVE_OUT");
    if (save_out && *save_out &&
        !pogo_hw_faults_sram_dump(&hw_faults, gba, save_out)) {
        fprintf(stderr, "could not write final save image to %s\n", save_out);
        result = 2;
    }
cleanup:
    pogo_hw_faults_sram_stop(&hw_faults);
    if (audio_capture.file) audio_capture_abort(&audio_capture);
    if (adapter.core) ezflash_mgba_sd_detach(&adapter);
    if (model.image) ezflash_sd_model_close(&model);
    ezflash_psram_model_deinit(&psram);
    ezflash_nor_model_deinit(&nor);
    ezflash_nor_model_deinit(&nor_s98);
    free(video);
    if (core) {
        if (config_ready) mCoreConfigDeinit(&core->config);
        core->deinit(core);
    }
    return result;
}
