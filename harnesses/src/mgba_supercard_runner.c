#include "supercard_mgba_bus.h"
#include "pogo_hw_faults.h"

#include <mgba/core/config.h>
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/core/timing.h>
#include <mgba/gba/core.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gba/io.h>
#include <mgba/internal/gba/input.h>
#include "audio_capture.h"
#include <mgba-util/image.h>
#include <mgba-util/vfs.h>

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>

/* True when two paths name the same file (string-equal, or both resolve
 * via realpath). Used to refuse output paths that would truncate the
 * kernel or SD image inputs. */
static int same_file_path(const char *a, const char *b) {
    if (!a || !b) return 0;
    if (strcmp(a, b) == 0) return 1;
    char ra[PATH_MAX], rb[PATH_MAX];
    return realpath(a, ra) && realpath(b, rb) && strcmp(ra, rb) == 0;
}

typedef struct SuperCardKeyEvent {
    unsigned long first_frame;
    unsigned long last_frame;
    unsigned first_line;   /* line-scoped events: first VCOUNT, 0..227 */
    int line_scoped;
    uint32_t mask;
} SuperCardKeyEvent;

/* mGBA increments its frame counter at the start of VBlank (VCOUNT 160), so a
 * frame iteration runs 160..227 then 0..159. Map VCOUNT to a monotonic
 * 0..227 position so line-scoped key events apply in occurrence order. */
static unsigned sc_frame_position(int vcount) {
    return (unsigned)((vcount + 228 - 160) % 228);
}

static int sc_event_in_frame(const SuperCardKeyEvent *event, unsigned long frame) {
    return event->first_frame <= frame && frame <= event->last_frame;
}

static int sc_line_keys_active(const SuperCardKeyEvent *events, size_t count,
                               unsigned long frame) {
    for (size_t i = 0; i < count; ++i)
        if (events[i].line_scoped && sc_event_in_frame(&events[i], frame))
            return 1;
    return 0;
}

/* The last line-scoped event at or before the current beam position wins, so
 * a later event can release keys pressed by an earlier one (mask 0). */
static uint32_t sc_line_keys_mask(const SuperCardKeyEvent *events, size_t count,
                                  unsigned long frame, int vcount) {
    unsigned position = sc_frame_position(vcount);
    unsigned best = 0;
    int have = 0;
    uint32_t mask = 0;
    for (size_t i = 0; i < count; ++i) {
        const SuperCardKeyEvent *event = &events[i];
        if (!event->line_scoped || !sc_event_in_frame(event, frame))
            continue;
        unsigned event_position = sc_frame_position((int)event->first_line);
        if (event_position <= position && (!have || event_position >= best)) {
            best = event_position;
            have = 1;
            mask = event->mask;
        }
    }
    return mask;
}

/* Apply a line-scoped key change after stepping the core. Only updates the
 * key state when the effective mask changes. */
static void sc_line_keys_apply(const SuperCardKeyEvent *events, size_t count,
                               unsigned long frame, uint32_t frame_keys,
                               const PogoHWFaults *faults, struct mCore *core,
                               int *vcount, uint32_t *mask, int trace) {
    int current = ((struct GBA *)core->board)->video.vcount;
    if (current == *vcount) return;
    *vcount = current;
    uint32_t next = sc_line_keys_mask(events, count, frame, current);
    if (next == *mask) return;
    *mask = next;
    uint32_t keys = pogo_hw_faults_keys(faults, frame_keys | next, frame);
    core->setKeys(core, keys);
    if (trace)
        printf("key_change frame=%lu vcount=%d keys=0x%03" PRIX32 "\n",
               frame, current, keys);
}

#define GUEST_PC_PROFILE_SLOTS 4096u
typedef struct GuestPcSample {
    uint32_t pc;
    uint64_t samples;
} GuestPcSample;

static GuestPcSample guest_pc_profile[GUEST_PC_PROFILE_SLOTS];

static void guest_pc_sample(uint32_t pc) {
    unsigned slot=(pc ^ (pc >> 11) ^ (pc >> 19)) & (GUEST_PC_PROFILE_SLOTS-1u);
    for(unsigned probe=0;probe<GUEST_PC_PROFILE_SLOTS;++probe) {
        GuestPcSample *entry=&guest_pc_profile[(slot+probe)&(GUEST_PC_PROFILE_SLOTS-1u)];
        if(!entry->samples || entry->pc==pc) {
            entry->pc=pc;
            ++entry->samples;
            return;
        }
    }
}

/* Consecutive guest opcode-pair transitions, counted while precise
 * stepping observes every guest PC change. Opcodes are read back from
 * the plugin's cart window copy (POGO_ATARI_ROM_OFFSET) or RAM window,
 * matching the a26 fast_exec_read mapping ((pc & 0x1000) ? rom : ram). */
static uint32_t guest_opcode_pairs[65536];
static uint64_t guest_opcode_pair_total;

static void guest_opcode_pair_report(void) {
    unsigned limit = 32;
    const char *top = getenv("POGO_PROFILE_GUEST_TOP");
    if (top) {
        char *end = NULL;
        unsigned long v = strtoul(top, &end, 10);
        if (end && *end == '\0' && v > 0u && v <= 65536u) limit = (unsigned)v;
    }
    for (unsigned rank = 0; rank < limit; ++rank) {
        unsigned best = 65536u;
        for (unsigned i = 0; i < 65536u; ++i) {
            if (guest_opcode_pairs[i] &&
               (best == 65536u ||
                guest_opcode_pairs[i] > guest_opcode_pairs[best])) best = i;
        }
        if (best == 65536u) break;
        printf("guest_opcode_pair rank=%u pair=%02X->%02X count=%" PRIu32
               " share=%.3f%%\n",
               rank + 1u, best >> 8, best & 0xFFu, guest_opcode_pairs[best],
               guest_opcode_pair_total ?
                   100.0 * (double)guest_opcode_pairs[best] /
                       (double)guest_opcode_pair_total :
                   0.0);
        guest_opcode_pairs[best] = 0;
    }
    printf("guest_opcode_pairs total=%" PRIu64 "\n",
           guest_opcode_pair_total);
}

static void guest_pc_report(uint64_t total) {
    unsigned limit=24;
    const char *top=getenv("POGO_PROFILE_GUEST_TOP");
    if(top) {
        char *end=NULL;
        unsigned long v=strtoul(top,&end,10);
        if(end&&*end=='\0'&&v>0u&&v<=GUEST_PC_PROFILE_SLOTS) limit=(unsigned)v;
    }
    for(unsigned rank=0;rank<limit;++rank) {
        unsigned best=GUEST_PC_PROFILE_SLOTS;
        for(unsigned i=0;i<GUEST_PC_PROFILE_SLOTS;++i) {
            if(guest_pc_profile[i].samples &&
               (best==GUEST_PC_PROFILE_SLOTS ||
                guest_pc_profile[i].samples>guest_pc_profile[best].samples)) best=i;
        }
        if(best==GUEST_PC_PROFILE_SLOTS) break;
        printf("guest_pc_sample rank=%u pc=0x%08" PRIX32 " samples=%" PRIu64
               " share=%.2f%%\n",
               rank+1u,guest_pc_profile[best].pc,guest_pc_profile[best].samples,
               total?100.0*(double)guest_pc_profile[best].samples/(double)total:0.0);
        guest_pc_profile[best].samples=0;
    }
}

static void quiet_log(struct mLogger *logger, int category,
                      enum mLogLevel level, const char *format, va_list args) {
    (void) logger;
    (void) category;
    (void) level;
    (void) format;
    (void) args;
}

static struct mLogger silent_logger = {.log = quiet_log, .filter = NULL};

static const char *supercard_board_name(SuperCardBoard board) {
    switch (board) {
    case SUPERCARD_BOARD_SD: return "sd";
    case SUPERCARD_BOARD_CHIS: return "chis";
    case SUPERCARD_BOARD_LITE:
    default: return "lite";
    }
}

static int parse_supercard_board(const char *name, SuperCardBoard *board) {
    if (!name || strcmp(name, "lite") == 0) {
        *board = SUPERCARD_BOARD_LITE;
        return 1;
    }
    if (strcmp(name, "sd") == 0) {
        *board = SUPERCARD_BOARD_SD;
        return 1;
    }
    if (strcmp(name, "chis") == 0) {
        *board = SUPERCARD_BOARD_CHIS;
        return 1;
    }
    return 0;
}

static const char *pc_region(uint32_t pc) {
    if (pc < 0x00004000u) return "bios";
    if (pc >= 0x02000000u && pc < 0x03000000u) return "ewram";
    if (pc >= 0x03000000u && pc < 0x04000000u) return "iwram";
    if (pc >= 0x08000000u && pc < 0x0E000000u) return "cartridge";
    return "other";
}

static uint32_t read_le32(const uint8_t *memory, unsigned offset) {
    return (uint32_t)memory[offset] |
           ((uint32_t)memory[offset + 1u] << 8) |
           ((uint32_t)memory[offset + 2u] << 16) |
           ((uint32_t)memory[offset + 3u] << 24);
}

static uint64_t hash_bytes(const uint8_t *memory, unsigned offset, size_t length, size_t mem_size) {
    uint64_t hash=UINT64_C(14695981039346656037);
    if (offset > mem_size || length > mem_size - offset) return 0;
    for(size_t i=0;i<length;++i) {
        hash^=memory[offset+i];
        hash*=UINT64_C(1099511628211);
    }
    return hash;
}

static uint64_t hash_ewram(const struct GBA *gba, uint32_t address, size_t length) {
    const uint32_t base = 0x02000000u;
    if (address < base || address - base > 0x40000u - length) return 0;
    return hash_bytes((const uint8_t *)gba->memory.wram, address - base, length, 0x40000u);
}

static uint64_t hash_atari_riot(const struct GBA *gba, uint32_t address) {
    return hash_ewram(gba, address, 0x298u);
}

static uint64_t hash_tia_non_audio_writes(const uint8_t *memory,
                                          unsigned offset, size_t mem_size) {
    uint64_t hash=UINT64_C(14695981039346656037);
    if (offset > mem_size) return hash;
    for(size_t i=0;i<45u && offset + i < mem_size;++i) {
        if(i>=0x15u && i<0x1Bu) continue;
        hash^=memory[offset+i];
        hash*=UINT64_C(1099511628211);
    }
    return hash;
}

static void trace_tia_write_registers(const char *edge, const uint8_t *memory,
                                      unsigned offset, size_t mem_size) {
    printf("atari_tia_registers edge=%s values=", edge);
    for(size_t i=0;i<45u;++i) printf("%02" PRIX8, offset + i < mem_size ? memory[offset+i] : 0);
    putchar('\n');
}

static unsigned env_offset(const char *name, unsigned fallback) {
    const char *text = getenv(name);
    if (!text || !*text) {
        return fallback;
    }
    char *end = NULL;
    unsigned long value = strtoul(text, &end, 0);
    if (end && !*end && value <= 0x7FFCu) return (unsigned)value;
    fprintf(stderr, "warning: ignoring malformed %s=%s (using default)\n", name, text);
    return fallback;
}

static uint32_t env_u32(const char *name, uint32_t fallback) {
    const char *text=getenv(name);
    if(!text || !*text) return fallback;
    char *end=NULL;
    unsigned long value=strtoul(text,&end,0);
    if (end && !*end && value<=UINT32_MAX) return (uint32_t)value;
    fprintf(stderr, "warning: ignoring malformed %s=%s (using default %u)\n", name, text, fallback);
    return fallback;
}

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

static int capture_frame(struct mCore *core, const char *path,
                         uint64_t *hash_out, unsigned *width_out,
                         unsigned *height_out) {
    unsigned width = 0, height = 0;
    const void *pixels = NULL;
    size_t stride = 0;
    core->currentVideoSize(core, &width, &height);
    core->getPixels(core, &pixels, &stride);
    if (!pixels || !width || !height || stride < width) {
        return 0;
    }
    uint64_t hash = UINT64_C(14695981039346656037);
    for (unsigned y = 0; y < height; ++y) {
        const mColor *row = (const mColor *)pixels + y * stride;
        for (unsigned x = 0; x < width; ++x) {
            mColor color = row[x];
            for (unsigned byte = 0; byte < sizeof(color); ++byte) {
                hash ^= (uint8_t)(color >> (byte * 8u));
                hash *= UINT64_C(1099511628211);
            }
        }
    }
    if (path) {
        FILE *file = fopen(path, "wb");
        if (!file) {
            return 0;
        }
        fprintf(file, "P6\n%u %u\n255\n", width, height);
        for (unsigned y = 0; y < height; ++y) {
            const mColor *row = (const mColor *)pixels + y * stride;
            for (unsigned x = 0; x < width; ++x) {
                mColor color = row[x];
#ifdef COLOR_16_BIT
                uint8_t rgb[3] = {M_R8(color), M_G8(color), M_B8(color)};
#else
                uint8_t rgb[3] = {(uint8_t)color, (uint8_t)(color >> 8),
                                   (uint8_t)(color >> 16)};
#endif
                if (fwrite(rgb, sizeof(rgb), 1, file) != 1) {
                    fclose(file);
                    return 0;
                }
            }
        }
        if (fclose(file) != 0) {
            return 0;
        }
    }
    *hash_out = hash;
    *width_out = width;
    *height_out = height;
    return 1;
}

static int stage_kernel_in_sdram(const char *path, SuperCardModel *model) {
    FILE *file = fopen(path, "rb");
    if (!file) {
        return 0;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return 0;
    }
    long length = ftell(file);
    if (length <= 0 || (uint64_t)length > model->sdram_size ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }
    size_t read_count = fread(model->sdram, 1, (size_t)length, file);
    int close_result = fclose(file);
    return read_count == (size_t)length && close_result == 0;
}

static PogoHWFaults *cleanup_hw_faults;
static AudioWavCapture *cleanup_audio_capture;

static void cleanup(struct mCore *core, SuperCardMGBABus *bus,
                    SuperCardModel *model, int config_initialized) {
    /* Error paths after capture_begin leave the WAV open otherwise
     * (the EZ runner aborts it in its cleanup too). */
    if (cleanup_audio_capture && cleanup_audio_capture->file)
        audio_capture_abort(cleanup_audio_capture);
    if (cleanup_hw_faults) {
        pogo_hw_faults_sram_stop(cleanup_hw_faults);
        cleanup_hw_faults = NULL;
    }
    if (bus->core) {
        supercard_mgba_bus_detach(bus);
    }
    if (core) {
        if (config_initialized) {
            mCoreConfigDeinit(&core->config);
        }
        core->deinit(core);
    }
    free(model->cart);
    free(model->sdram);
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

int main(int argc, char **argv) {
    mLogSetDefaultLogger(&silent_logger);
    if (argc < 2 || argc > 6) {
        fprintf(stderr, "usage: %s <gba-image> [frames [sd-image [capture.ppm [key-events]]]]\n"
                        "  key-events: comma-separated frame:mask taps or first-last:mask holds\n"
                        "    e.g. 1800:0x1 or 1800-1810:0x1\n"
                        "    frame.line:mask changes keys at a VCOUNT within the frame\n"
                        "    e.g. 1800.120:0x1,1800.140:0x0 (press at line 120, release at 140)\n"
                        "  POGO_SUPERCARD_BOARD: lite (default), sd, or chis\n"
                        "  Plugin checkpoints: PLUGIN_GATE_ADDR, PLUGIN_GATE_START, PLUGIN_GATE_STOP,\n"
                        "    PLUGIN_STATE_ADDR, PLUGIN_STATE_SIZE (see harnesses/README.md)\n", argv[0]);
        return 2;
    }
    char *end = NULL;
    unsigned long frames = argc >= 3 ? strtoul(argv[2], &end, 10) : 300;
    if ((argc >= 3 && (errno || !end || *end)) || frames == 0 || frames > 1000000) {
        fputs("frame count must be in 1..1000000\n", stderr);
        return 2;
    }
    int plugin_gate = getenv("PLUGIN_GATE_ADDR") || getenv("PLUGIN_GATE_START") ||
                      getenv("PLUGIN_GATE_STOP") || getenv("PLUGIN_STATE_ADDR") ||
                      getenv("PLUGIN_STATE_SIZE");
    PogoHWFaults hw_faults;
    pogo_hw_faults_from_env(&hw_faults);
    cleanup_hw_faults = &hw_faults;
    uint32_t plugin_gate_addr = env_u32("PLUGIN_GATE_ADDR", 0);
    uint32_t plugin_gate_start = env_u32("PLUGIN_GATE_START", 0);
    uint32_t plugin_gate_stop = env_u32("PLUGIN_GATE_STOP", 0);
    uint32_t plugin_state_addr = env_u32("PLUGIN_STATE_ADDR", 0);
    uint32_t plugin_state_size = env_u32("PLUGIN_STATE_SIZE", 0);
    if (plugin_gate && (!plugin_gate_start || !plugin_gate_stop ||
        plugin_gate_start == plugin_gate_stop || (plugin_gate_addr & 3u) ||
        !plugin_state_size || getenv("POGO_STOP_ATARI_TV_COUNTER"))) {
        fputs("plugin gate requires an aligned address, distinct nonzero checkpoints, "
              "a state range, and no Atari gate\n", stderr);
        return 2;
    }

    SuperCardModel model = {0};
    if (!parse_supercard_board(getenv("POGO_SUPERCARD_BOARD"), &model.board)) {
        fputs("POGO_SUPERCARD_BOARD must be lite, sd, or chis\n", stderr);
        return 2;
    }
    supercard_reset(&model);
    apply_sd_fault_env(&model.sd_fault_mode, &model.sd_fault_param);
    model.sd_strict = env_u32("POGO_SD_STRICT", 0) != 0;
    model.sdram_size = 0x02000000u;
    model.sdram = calloc(1, model.sdram_size);
    if (!model.sdram) {
        fputs("could not allocate 32 MiB SuperCard SDRAM\n", stderr);
        return 1;
    }
    if (argc >= 4) {
        model.sd_path = argv[3];
    }

    struct mCore *core = GBACoreCreate();
    SuperCardMGBABus bus = {0};
    bus.rom_write_window_start = 0;
    bus.rom_write_window_end = UINT32_MAX;
    {
        const char *window = getenv("POGO_ROM_WRITE_WINDOW");
        if (window) {
            unsigned long lo = strtoul(window, NULL, 10);
            const char *colon = strchr(window, ':');
            unsigned long hi = colon ? strtoul(colon + 1, NULL, 10) : 0;
            if (colon && hi > lo && hi <= UINT32_MAX) {
                bus.rom_write_window_start = (uint32_t)lo;
                bus.rom_write_window_end = (uint32_t)hi;
            }
        }
    }
    int config_initialized = 0;
    if (!core || !core->init(core)) {
        fputs("mGBA GBA core initialization failed\n", stderr);
        if (core) {
            core->deinit(core);
        }
        free(model.sdram);
        return 1;
    }
    mCoreInitConfig(core, NULL);
    config_initialized = 1;
    const char *audio_capture_path = getenv("POGO_CAPTURE_AUDIO");
    int audio_require_active = env_u32("POGO_REQUIRE_AUDIO_ACTIVE", 0) != 0;
    int audio_require_nonsilent = env_u32("POGO_REQUIRE_NONSILENT_AUDIO", 0) != 0;

    if (!mCoreLoadFile(core, argv[1])) {
        fprintf(stderr, "mGBA could not load %s\n", argv[1]);
        cleanup(core, &bus, &model, config_initialized);
        return 1;
    }
    if (!stage_kernel_in_sdram(argv[1], &model)) {
        fprintf(stderr, "could not stage kernel image into SuperCard SDRAM: %s\n",
                argv[1]);
        cleanup(core, &bus, &model, config_initialized);
        return 1;
    }
    if (!supercard_mgba_bus_attach(&bus, core, &model)) {
        fputs("could not attach SuperCard memory hooks\n", stderr);
        cleanup(core, &bus, &model, config_initialized);
        return 1;
    }

    unsigned base_width = 0, base_height = 0;
    core->baseVideoSize(core, &base_width, &base_height);
    mColor *video_buffer = calloc((size_t)base_width * base_height,
                                  sizeof(*video_buffer));
    if (!video_buffer || !base_width || !base_height) {
        fputs("could not allocate mGBA video buffer\n", stderr);
        free(video_buffer);
        cleanup(core, &bus, &model, config_initialized);
        return 1;
    }
    core->setVideoBuffer(core, video_buffer, base_width);

    struct GBA *gba = core->board;
    const uint8_t *plugin_gate_word = NULL, *plugin_state = NULL;
    if (plugin_gate) {
        plugin_gate_word = plugin_ram_span(gba, plugin_gate_addr, 4);
        plugin_state = plugin_ram_span(gba, plugin_state_addr, plugin_state_size);
        if (!plugin_gate_word || !plugin_state) {
            fputs("plugin checkpoint and state ranges must each fit within GBA EWRAM or IWRAM\n", stderr);
            free(video_buffer);
            cleanup(core, &bus, &model, config_initialized);
            return 2;
        }
    }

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
            free(video_buffer);
            cleanup(core, &bus, &model, config_initialized);
            return 2;
        }
        printf("bios=%s (user-supplied; HLE disabled)\n", bios_path);
    }
    core->reset(core);
    if (!pogo_hw_faults_rtc_install(&hw_faults, core)) {
        fputs("warning: could not install configured RTC fault\n", stderr);
    }
    AudioWavCapture audio_capture = {0};
    int audio_recording = (audio_capture_path && *audio_capture_path) ||
                          audio_require_active || audio_require_nonsilent;
    if (audio_capture_path && *audio_capture_path &&
        (same_file_path(audio_capture_path, argv[1]) ||
         same_file_path(audio_capture_path, model.sd_path))) {
        fputs("audio capture path matches kernel/SD image path; refusing to truncate it\n", stderr);
        free(video_buffer);
        cleanup(core, &bus, &model, config_initialized);
        return 2;
    }
    if (audio_recording &&
        !audio_capture_begin(core, audio_capture_path, &audio_capture)) {
        free(video_buffer);
        cleanup(core, &bus, &model, config_initialized);
        return 1;
    }
    cleanup_audio_capture = &audio_capture;
    uint32_t start_frame = core->frameCounter(core);
    /* Optional GBA SRAM seed image (POGO_SRAM_SEED): copied into the
       emulated SRAM backing store before the run so plugin save-load
       paths can be exercised with prepared save data. */
    const char *sram_seed = getenv("POGO_SRAM_SEED");
    if (sram_seed && *sram_seed) {
        /* Short seeds keep mGBA's 0xFF fill above the copied prefix. */
        GBASavedataForceType(&gba->memory.savedata, GBA_SAVEDATA_SRAM);
        if (!gba->memory.savedata.data) {
            fprintf(stderr, "could not allocate SRAM backing store for seed %s\n", sram_seed);
            free(video_buffer);
            cleanup(core, &bus, &model, config_initialized);
            return 2;
        }
        FILE *sf = fopen(sram_seed, "rb");
        if (!sf) {
            fprintf(stderr, "could not open SRAM seed %s\n", sram_seed);
            free(video_buffer);
            cleanup(core, &bus, &model, config_initialized);
            return 2;
        }
        size_t want = 0x8000;
        size_t got = fread(gba->memory.savedata.data, 1, want, sf);
        int oversized = got == want && fgetc(sf) != EOF;
        int read_error = ferror(sf);
        int close_error = fclose(sf) != 0;
        if (read_error || close_error || oversized) {
            fprintf(stderr, "SRAM seed %s: %s\n", sram_seed,
                    oversized ? "seed exceeds the 0x8000-byte SRAM store"
                              : "read/close failed");
            free(video_buffer);
            cleanup(core, &bus, &model, config_initialized);
            return 2;
        }
        fprintf(stderr, "SRAM seed %s: %zu bytes\n", sram_seed, got);
    }
    SuperCardKeyEvent events[64];
    size_t event_count = 0;
    if (argc == 6) {
        char *event_list = strdup(argv[5]);
        if (!event_list) {
            fputs("could not allocate key-event list\n", stderr);
            free(video_buffer);
            cleanup(core, &bus, &model, config_initialized);
            return 1;
        }
        char *save = NULL;
        size_t event_list_len = strlen(event_list);
        if (!event_list_len || event_list[0] == ',' ||
            event_list[event_list_len - 1] == ',' || strstr(event_list, ",,")) {
            free(event_list);
            fputs("key-event list is empty or has empty entries\n", stderr);
            free(video_buffer);
            cleanup(core, &bus, &model, config_initialized);
            return 2;
        }
        for (char *event = strtok_r(event_list, ",", &save); event;
             event = strtok_r(NULL, ",", &save)) {
            char *colon = strchr(event, ':');
            char *range = strchr(event, '-');
            char *line_mark = strchr(event, '.');
            char *first_end = NULL, *last_end = NULL, *mask_end = NULL;
            char *line_end = NULL;
            if (!colon || event_count == 64 || (range && range > colon) ||
                (line_mark && (line_mark > colon || range))) {
                free(event_list);
                fputs("invalid key-event list (maximum 64 frame, range or line entries)\n", stderr);
                free(video_buffer);
                cleanup(core, &bus, &model, config_initialized);
                return 2;
            }
            *colon++ = '\0';
            unsigned long first_frame, last_frame, first_line = 0;
            int line_scoped = 0;
            errno = 0;
            if (range) {
                *range++ = '\0';
                first_frame = strtoul(event, &first_end, 10);
                last_frame = strtoul(range, &last_end, 10);
            } else {
                if (line_mark) {
                    *line_mark++ = '\0';
                    first_line = strtoul(line_mark, &line_end, 10);
                    line_scoped = 1;
                }
                first_frame = strtoul(event, &first_end, 10);
                last_frame = first_frame;
                last_end = first_end;
            }
            unsigned long mask = strtoul(colon, &mask_end, 0);
            if (errno || !first_end || *first_end || !last_end || *last_end ||
                (line_scoped && (!line_end || *line_end || line_end == line_mark ||
                                 first_line > 227)) ||
                !mask_end || *mask_end || first_end == event ||
                last_end == range || mask_end == colon || first_frame > last_frame ||
                last_frame >= frames || mask > 0x3FFu) {
                free(event_list);
                fputs("key event range/mask is out of range or malformed\n", stderr);
                free(video_buffer);
                cleanup(core, &bus, &model, config_initialized);
                return 2;
            }
            events[event_count++] = (SuperCardKeyEvent) {
                .first_frame = first_frame,
                .last_frame = last_frame,
                .first_line = (unsigned)first_line,
                .line_scoped = line_scoped,
                .mask = (uint32_t)mask,
            };
        }
        free(event_list);
    }
    const char *previous_region = NULL;
    int trace_first_bios = getenv("POGO_TRACE_FIRST_BIOS") != NULL;
    int trace_pc_frames = getenv("POGO_TRACE_PC_FRAMES") != NULL;
    int trace_reset_tail = getenv("POGO_TRACE_RESET_TAIL") != NULL;
    int trace_atari_globals = getenv("POGO_TRACE_ATARI_GLOBALS") != NULL;
    uint32_t atari_loop_start = env_u32("POGO_ATARI_LOOP_START", 0);
    uint32_t atari_loop_end = env_u32("POGO_ATARI_LOOP_END", 0);
    int trace_atari_start = getenv("POGO_TRACE_ATARI_START") != NULL;
    int profile_guest_pc = getenv("POGO_PROFILE_GUEST_PC") != NULL;
    int profile_guest_pairs = getenv("POGO_PROFILE_GUEST_PAIRS") != NULL;
    int step_atari_gate = profile_guest_pc || profile_guest_pairs ||
        env_u32("POGO_STEP_ATARI_GATE", 0) != 0;
    unsigned atari_rom_offset = env_offset("POGO_ATARI_ROM_OFFSET", 0x6000u);
    int profile_guest_pages = getenv("POGO_PROFILE_GUEST_PAGES") != NULL;
    int trace_atari_state = getenv("POGO_TRACE_ATARI_STATE") != NULL;
    int trace_atari_tia_registers =
        getenv("POGO_TRACE_ATARI_TIA_REGISTERS") != NULL;
    int trace_indexed_video = getenv("POGO_TRACE_ATARI_INDEXED_VIDEO") != NULL;
    unsigned atari_ram_offset=env_offset("POGO_ATARI_RAM_OFFSET",0x65B0u);
    unsigned atari_tia_read_offset=env_offset("POGO_ATARI_TIA_READ_OFFSET",0x64A0u);
    unsigned atari_tia_write_offset=env_offset("POGO_ATARI_TIA_WRITE_OFFSET",0x6938u);
    uint32_t atari_riot_read_addr=env_u32("POGO_ATARI_RIOT_READ_ADDR",0);
    uint32_t atari_riot_write_addr=env_u32("POGO_ATARI_RIOT_WRITE_ADDR",0);
    uint32_t atari_bscreen_addr=env_u32("POGO_ATARI_BSCREEN_ADDR",0x02000000u);
    unsigned atari_a_offset=env_offset("POGO_ATARI_A_OFFSET",0x5F4Cu);
    unsigned atari_x_offset=env_offset("POGO_ATARI_X_OFFSET",0x5F62u);
    unsigned atari_y_offset=env_offset("POGO_ATARI_Y_OFFSET",0x5F40u);
    unsigned atari_sp_offset=env_offset("POGO_ATARI_SP_OFFSET",0x5F64u);
    unsigned atari_sr_offset=env_offset("POGO_ATARI_SR_OFFSET",0x5F63u);
    unsigned long atari_trace_interval = 0;
    const char *atari_interval_text = getenv("POGO_TRACE_ATARI_INTERVAL");
    if (trace_atari_globals) {
        atari_trace_interval = atari_interval_text ?
            strtoul(atari_interval_text, NULL, 10) : 1ul;
        if (!atari_trace_interval) {
            atari_trace_interval = 1ul;
        }
    }
    unsigned atari_pc_offset = env_offset("POGO_ATARI_PC_OFFSET", 0x6220u);
    unsigned atari_clk_offset = env_offset("POGO_ATARI_CLK_OFFSET", 0x6214u);
    unsigned atari_clkcount_offset = env_offset("POGO_ATARI_CLKCOUNT_OFFSET", 0x608Cu);
    unsigned atari_tv_counter_offset = env_offset("POGO_ATARI_TV_COUNTER_OFFSET", 0x609Cu);
    unsigned atari_ebeamy_offset = env_offset("POGO_ATARI_EBEAMY_OFFSET", 0x6C2Cu);
    unsigned atari_hbeam_offset = env_offset("POGO_ATARI_HBEAM_OFFSET", 0x68F8u);
    unsigned atari_vbeam_offset = env_offset("POGO_ATARI_VBEAM_OFFSET", 0x6904u);
    unsigned atari_pace_offset = env_offset("POGO_ATARI_PACE_OFFSET", 0x7EE0u);
    unsigned long stop_atari_tv_counter = 0;
    uint32_t stop_atari_cpu_pc=env_u32("POGO_STOP_ATARI_CPU_PC",0);
    uint32_t stop_atari_clk=env_u32("POGO_STOP_ATARI_CLK",0);
    const char *stop_tv_text = getenv("POGO_STOP_ATARI_TV_COUNTER");
    if (stop_tv_text && *stop_tv_text) {
        char *end = NULL;
        unsigned long value = strtoul(stop_tv_text, &end, 0);
        if (end && !*end && value <= UINT32_MAX) {
            stop_atari_tv_counter = value;
        }
    }
    unsigned long start_atari_tv_counter = 0;
    const char *start_tv_text = getenv("POGO_START_ATARI_TV_COUNTER");
    uint32_t start_atari_cpu_pc=env_u32("POGO_START_ATARI_CPU_PC",0);
    uint32_t start_atari_clk=env_u32("POGO_START_ATARI_CLK",0);
    if (start_tv_text && *start_tv_text) {
        char *end = NULL;
        unsigned long value = strtoul(start_tv_text, &end, 0);
        if (end && !*end && value <= UINT32_MAX) {
            start_atari_tv_counter = value;
        }
    }
    int reset_tail_traced = 0;
    int pc_frame_window = 0;
    int first_bios_traced = 0;
    int atari_counter_started = 0;
    int precise_atari_stop = 0;
    int atari_measurement_started = 0;
    uint32_t atari_stop_cycles = 0;
    uint32_t gba_cycles_start = (uint32_t)mTimingCurrentTime(&gba->timing);
    uint32_t atari_start_cycles = 0;
    if (!start_atari_tv_counter) {
        atari_measurement_started = 1;
        atari_start_cycles = gba_cycles_start;
    }
    uint32_t atari_last_tv_counter = 0;
    uint64_t atari_display_calls = 0;
    uint64_t atari_rendered_calls = 0;
    uint32_t guest_pc_steps = 0;
    uint32_t guest_pair_prev_pc = UINT32_MAX;
    unsigned guest_pair_prev_op = 0;
    int guest_pair_prev_valid = 0;
    int atari_start_candidate_traced=0;
    uint32_t min_atari_iwram_sp = UINT32_MAX;
    int plugin_started = 0, plugin_stopped = 0;
    uint32_t plugin_last_cycles = 0;
    uint64_t plugin_cycles = 0;
    if (!pogo_hw_faults_sram_start(&hw_faults, gba)) {
        fputs("could not apply configured SRAM fault\n", stderr);
        free(video_buffer);
        cleanup(core, &bus, &model, config_initialized);
        return 2;
    }
    int trace_keys = getenv("POGO_TRACE_KEYS") != NULL;
    /* Optional per-frame framebuffer hash trace (POGO_FRAME_HASH_FILE), used
     * for replay comparisons such as savestate round-trips. */
    FILE *frame_hash_file = NULL;
    const char *frame_hash_path = getenv("POGO_FRAME_HASH_FILE");
    if (frame_hash_path && *frame_hash_path) {
        if (same_file_path(frame_hash_path, argv[1]) ||
            same_file_path(frame_hash_path, model.sd_path)) {
            fputs("frame hash path matches kernel/SD image path; refusing to truncate it\n",
                  stderr);
            free(video_buffer);
            cleanup(core, &bus, &model, config_initialized);
            return 2;
        }
        frame_hash_file = fopen(frame_hash_path, "w");
        if (!frame_hash_file) {
            fprintf(stderr, "could not open frame hash output %s\n", frame_hash_path);
            free(video_buffer);
            cleanup(core, &bus, &model, config_initialized);
            return 2;
        }
    }
    for (unsigned long i = 0; i < frames; ++i) {
        pogo_hw_faults_sram_frame(&hw_faults, gba);
        bus.frame_index = (uint32_t)i;
        uint32_t frame_keys = 0;
        for (size_t event = 0; event < event_count; ++event) {
            if (!events[event].line_scoped &&
                events[event].first_frame <= i && i <= events[event].last_frame) {
                frame_keys |= events[event].mask;
            }
        }
        int line_keys_active = sc_line_keys_active(events, event_count, i);
        int line_keys_vcount = line_keys_active ? gba->video.vcount : -1;
        uint32_t line_keys_mask = line_keys_active ?
            sc_line_keys_mask(events, event_count, i, line_keys_vcount) : 0;
        uint32_t keys = pogo_hw_faults_keys(
            &hw_faults, frame_keys | line_keys_mask, i);
        core->setKeys(core, keys);
        if (trace_keys && line_keys_active)
            printf("key_change frame=%lu vcount=%d keys=0x%03" PRIX32 "\n",
                   i, line_keys_vcount, keys);
        if (plugin_gate) {
            uint32_t frame_before = core->frameCounter(core);
            while (!plugin_stopped && core->frameCounter(core) == frame_before) {
                core->step(core);
                if (line_keys_active)
                    sc_line_keys_apply(events, event_count, i, frame_keys,
                                       &hw_faults, core, &line_keys_vcount,
                                       &line_keys_mask, trace_keys);
                uint32_t checkpoint = read_le32(plugin_gate_word, 0);
                if (checkpoint != (plugin_started ? plugin_gate_stop : plugin_gate_start))
                    continue;
                uint32_t now = (uint32_t)mTimingCurrentTime(&gba->timing);
                if (plugin_started) plugin_cycles += now - plugin_last_cycles;
                printf("plugin_gate edge=%s checkpoint=0x%08" PRIX32
                       " gba_cycles=%" PRIu64 " state=%016" PRIX64 " vram=%016" PRIX64 "\n",
                       plugin_started ? "stop" : "start", checkpoint,
                       plugin_cycles,
                       hash_bytes(plugin_state, 0, plugin_state_size, plugin_state_size),
                       hash_bytes((const uint8_t *)gba->video.vram, 0, 0x18000u, 0x18000u));
                if (plugin_started) {
                    plugin_stopped = 1;
                } else {
                    plugin_started = 1;
                    plugin_last_cycles = now;
                }
            }
            if (plugin_started && !plugin_stopped) {
                /* A frame is shorter than one wrap of the core cycle counter. */
                uint32_t now = (uint32_t)mTimingCurrentTime(&gba->timing);
                plugin_cycles += now - plugin_last_cycles;
                plugin_last_cycles = now;
            }
        } else if (stop_atari_tv_counter) {
            uint32_t frame_before = core->frameCounter(core);
            const uint8_t *iwram = (const uint8_t *)gba->memory.iwram;
            while (core->frameCounter(core) == frame_before) {
                if (profile_guest_pc) {
                    int32_t sampled_pc=-1;
                    uint32_t sample_tv=read_le32(iwram,atari_tv_counter_offset);
                    if(atari_measurement_started && sample_tv<stop_atari_tv_counter &&
                       (++guest_pc_steps & 31u)==0 &&
                       core->readRegister(core,"pc",&sampled_pc))
                        guest_pc_sample(profile_guest_pages ?
                            ((uint32_t)sampled_pc & ~0xFFu) : (uint32_t)sampled_pc);
                }
                if (step_atari_gate || line_keys_active) {
                    core->step(core);
                } else {
                    core->runLoop(core);
                }
                if (line_keys_active)
                    sc_line_keys_apply(events, event_count, i, frame_keys,
                                       &hw_faults, core, &line_keys_vcount,
                                       &line_keys_mask, trace_keys);
                int32_t atari_pc = (int32_t)(read_le32(
                    iwram, atari_pc_offset) & 0xFFFFu);
                { static uint32_t trace_guest_n;
                  uint32_t period = env_u32("POGO_TRACE_GUEST_PC_PERIOD", 0);
                  uint32_t tclk = read_le32(iwram, atari_clk_offset);
                  if (period && tclk >= env_u32("POGO_TRACE_GUEST_CLK_MIN", 0) &&
                      tclk <= env_u32("POGO_TRACE_GUEST_CLK_MAX", 0xFFFFFFFFu) &&
                      (++trace_guest_n % period) == 0) {
                      int32_t gba_pc = -1;
                      core->readRegister(core, "pc", &gba_pc);
                      printf("guest_trace pc=0x%04" PRIX32 " clk=%" PRIu32
                             " gba_pc=0x%08" PRIX32 "\n",
                             (uint32_t)atari_pc,
                             read_le32(iwram, atari_clk_offset),
                             (uint32_t)gba_pc);
                  } }
                if (profile_guest_pairs && atari_measurement_started &&
                    (uint32_t)atari_pc != guest_pair_prev_pc) {
                    if ((atari_pc & 0x1000) && guest_pair_prev_valid) {
                        unsigned cur_op =
                            (atari_rom_offset + (atari_pc & 0xFFFu) < 0x8000u ? iwram[atari_rom_offset + (atari_pc & 0xFFFu)] : 0);
                        ++guest_opcode_pairs[(guest_pair_prev_op << 8) |
                                               cur_op];
                        ++guest_opcode_pair_total;
                    }
                    guest_pair_prev_valid = (atari_pc & 0x1000) != 0;
                    if (guest_pair_prev_valid)
                        guest_pair_prev_op =
                            (atari_rom_offset + (atari_pc & 0xFFFu) < 0x8000u ? iwram[atari_rom_offset + (atari_pc & 0xFFFu)] : 0);
                    guest_pair_prev_pc = (uint32_t)atari_pc;
                }
                uint32_t atari_clk = read_le32(iwram, atari_clk_offset);
                uint32_t gba_now = (uint32_t)mTimingCurrentTime(&gba->timing);
                uint32_t atari_tv_counter = read_le32(
                    iwram, atari_tv_counter_offset);
                if(trace_atari_start && !atari_start_candidate_traced &&
                   atari_tv_counter>=start_atari_tv_counter &&
                   atari_tv_counter<=start_atari_tv_counter+1u) {
                    atari_start_candidate_traced=1;
                    printf("atari_start_candidate frame=%lu tv=%" PRIu32
                           " cpu_pc=0x%04" PRIX32 " clk=%" PRIu32
                           " requested_tv=%lu requested_pc=0x%04" PRIX32
                           " requested_clk=%" PRIu32 "\n",
                           i+1u,atari_tv_counter,(uint32_t)atari_pc,atari_clk,
                           start_atari_tv_counter,start_atari_cpu_pc,start_atari_clk);
                }
                if (!atari_measurement_started &&
                    start_atari_tv_counter &&
                    atari_tv_counter >= start_atari_tv_counter &&
                    atari_tv_counter <= start_atari_tv_counter + 1u &&
                    atari_pc >= 0xF000u &&
                    (uint64_t)atari_clk < (uint64_t)start_atari_clk + 10000000u &&
                    (!start_atari_cpu_pc || atari_pc==start_atari_cpu_pc) &&
                    (!start_atari_clk || atari_clk>=start_atari_clk)) {
                    atari_measurement_started = 1;
                    atari_start_cycles = gba_now;
                    printf("atari_start precise=1 frame=%lu gba_cycles=%" PRIu32
                           " cpu_pc=0x%04" PRIX32 " clk=%" PRIu32
                           " tv_counter=%" PRIu32 "\n",
                           i + 1u,
                           atari_start_cycles - gba_cycles_start,
                           (uint32_t)atari_pc, atari_clk, atari_tv_counter);
                     if(trace_atari_state) printf("atari_video_state edge=start bscreen=%016" PRIX64 " vram=%016" PRIX64 "\n", hash_ewram(gba, atari_bscreen_addr, 62000), hash_bytes((const uint8_t*)gba->video.vram,0,0x18000,0x18000u));
                    if(trace_atari_state) printf("atari_state edge=start ram=%016" PRIX64 " tia_read=%016" PRIX64 " tia_write=%016" PRIX64 " tia_video_write=%016" PRIX64 " tia_audio_write=%016" PRIX64 " riot_read_ewram=%016" PRIX64 " riot_write_ewram=%016" PRIX64 " A=%02" PRIX32 " X=%02" PRIX32 " Y=%02" PRIX32 " SP=%02" PRIX32 " SR=%02" PRIX32 "\n", hash_bytes(iwram,atari_ram_offset,128,0x8000u), hash_bytes(iwram,atari_tia_read_offset,14,0x8000u), hash_bytes(iwram,atari_tia_write_offset,45,0x8000u), hash_tia_non_audio_writes(iwram,atari_tia_write_offset,0x8000u), hash_bytes(iwram,atari_tia_write_offset+0x15u,6u,0x8000u), hash_atari_riot(gba,atari_riot_read_addr), hash_atari_riot(gba,atari_riot_write_addr), read_le32(iwram,atari_a_offset)&0xFFu, read_le32(iwram,atari_x_offset)&0xFFu, read_le32(iwram,atari_y_offset)&0xFFu, read_le32(iwram,atari_sp_offset)&0xFFu, read_le32(iwram,atari_sr_offset)&0xFFu);
                    if(trace_atari_tia_registers) trace_tia_write_registers("start", iwram, atari_tia_write_offset, 0x8000u);
                }
                if (!precise_atari_stop && atari_measurement_started &&
                    atari_pc >= 0xF000u &&
                    read_le32(iwram, atari_tv_counter_offset) >=
                        stop_atari_tv_counter &&
                    (!stop_atari_cpu_pc || atari_pc==stop_atari_cpu_pc) &&
                    (!stop_atari_clk || atari_clk>=stop_atari_clk)) {
                    precise_atari_stop = 1;
                    atari_stop_cycles = gba_now - atari_start_cycles;
                    printf("atari_stop precise=1 frame=%lu gba_cycles=%" PRIu32
                           " cpu_pc=0x%04" PRIX32 " clk=%" PRIu32
                           " clkcount=%" PRIu32 " tv_counter=%" PRIu32
                           " ebeamy=%" PRIu32 " pace_frame=%" PRIu32 "\n",
                           i + 1u, atari_stop_cycles,
                           read_le32(iwram, atari_pc_offset) & 0xFFFFu,
                           read_le32(iwram, atari_clk_offset),
                           read_le32(iwram, atari_clkcount_offset),
                           read_le32(iwram, atari_tv_counter_offset),
                           read_le32(iwram, atari_ebeamy_offset),
                           read_le32(iwram, atari_pace_offset));
                     if(trace_atari_state) printf("atari_video_state edge=stop bscreen=%016" PRIX64 " vram=%016" PRIX64 "\n", hash_ewram(gba, atari_bscreen_addr, 62000), hash_bytes((const uint8_t*)gba->video.vram,0,0x18000,0x18000u));
                    if(trace_atari_tia_registers) trace_tia_write_registers("stop", iwram, atari_tia_write_offset, 0x8000u);
                    if(trace_indexed_video) {
                        const uint8_t *cache=(const uint8_t*)gba->memory.wram;
                        const uint8_t *indices=(const uint8_t*)gba->video.vram;
                        unsigned cache_mismatches=0,scanout_mismatches=0;
                        unsigned first_x=UINT32_MAX,first_y=UINT32_MAX;
                        mColor first_expected=0,first_actual=0;
                        unsigned width=0,height=0;
                        const void *pixels=NULL;
                        size_t stride=0;
                        core->currentVideoSize(core,&width,&height);
                        core->getPixels(core,&pixels,&stride);
                        for(unsigned pixel=0;pixel<240u*160u;++pixel)
                            cache_mismatches+=(cache[pixel]!=indices[pixel]);
                        if(pixels && width==240u && height==160u && stride>=width) {
                            for(unsigned y=0;y<height;++y) {
                                const mColor *row=(const mColor*)pixels+y*stride;
                                for(unsigned x=0;x<width;++x) {
                                    unsigned pixel=y*width+x;
                                    mColor expected=mColorFrom555(gba->video.palette[indices[pixel]]);
                                    if((row[x]&0x00FFFFFFu)!=expected) {
                                        if(first_x==UINT32_MAX) {
                                            first_x=x; first_y=y;
                                            first_expected=expected;
                                            first_actual=row[x]&0x00FFFFFFu;
                                        }
                                        scanout_mismatches++;
                                    }
                                }
                            }
                        } else {
                            scanout_mismatches=UINT32_MAX;
                        }
                        printf("atari_indexed_video edge=stop pixels=%u cache_mismatches=%u scanout_mismatches=%u first_x=%u first_y=%u expected=%08" PRIX32 " actual=%08" PRIX32 "\n",
                               240u*160u,cache_mismatches,scanout_mismatches,
                               first_x,first_y,(uint32_t)first_expected,(uint32_t)first_actual);
                        if(pixels && width==240u && height==160u && stride>=width) {
                            const mColor *row=(const mColor*)pixels+25u*stride;
                            unsigned pixel=25u*240u+35u;
                            printf("atari_indexed_video_sample x=35 y=25 index=%u palette=%04X expected=%08" PRIX32 " actual=%08" PRIX32 "\n",
                                   indices[pixel],gba->video.palette[indices[pixel]],
                                   (uint32_t)mColorFrom555(gba->video.palette[indices[pixel]]),
                                   (uint32_t)row[35]);
                        }
                    }
                    if(trace_atari_state) printf("atari_state edge=stop ram=%016" PRIX64 " tia_read=%016" PRIX64 " tia_write=%016" PRIX64 " tia_video_write=%016" PRIX64 " tia_audio_write=%016" PRIX64 " riot_read_ewram=%016" PRIX64 " riot_write_ewram=%016" PRIX64 " A=%02" PRIX32 " X=%02" PRIX32 " Y=%02" PRIX32 " SP=%02" PRIX32 " SR=%02" PRIX32 "\n", hash_bytes(iwram,atari_ram_offset,128,0x8000u), hash_bytes(iwram,atari_tia_read_offset,14,0x8000u), hash_bytes(iwram,atari_tia_write_offset,45,0x8000u), hash_tia_non_audio_writes(iwram,atari_tia_write_offset,0x8000u), hash_bytes(iwram,atari_tia_write_offset+0x15u,6u,0x8000u), hash_atari_riot(gba,atari_riot_read_addr), hash_atari_riot(gba,atari_riot_write_addr), read_le32(iwram,atari_a_offset)&0xFFu, read_le32(iwram,atari_x_offset)&0xFFu, read_le32(iwram,atari_y_offset)&0xFFu, read_le32(iwram,atari_sp_offset)&0xFFu, read_le32(iwram,atari_sr_offset)&0xFFu);
                }
            }
        } else if (line_keys_active) {
            uint32_t frame_before = core->frameCounter(core);
            while (core->frameCounter(core) == frame_before) {
                core->step(core);
                sc_line_keys_apply(events, event_count, i, frame_keys,
                                   &hw_faults, core, &line_keys_vcount,
                                   &line_keys_mask, trace_keys);
            }
        } else {
            core->runFrame(core);
        }
        if (audio_capture.recording && !audio_capture_drain(core, &audio_capture)) {
            audio_capture_abort(&audio_capture);
            free(video_buffer);
            cleanup(core, &bus, &model, config_initialized);
            return 1;
        }
        if (frame_hash_file) {
            size_t bytes = (size_t)base_width * base_height * sizeof(*video_buffer);
            fprintf(frame_hash_file, "frame=%lu fnv64=%016" PRIX64 "\n", i,
                    hash_bytes((const uint8_t *)video_buffer, 0, bytes, bytes));
        }
        if (plugin_stopped) break;
        int32_t trace_pc = -1;
        if (core->readRegister(core, "pc", &trace_pc)) {
            const char *region = pc_region((uint32_t)trace_pc);
            if (trace_atari_globals &&
                (strcmp(region, "cartridge") == 0 ||
                 ((uint32_t)trace_pc >= atari_loop_start && (uint32_t)trace_pc < atari_loop_end))) {
                const uint8_t *iwram = (const uint8_t *)gba->memory.iwram;
                int32_t sp = -1;
                if (atari_counter_started && core->readRegister(core, "sp", &sp) &&
                    (uint32_t)sp >= 0x03000000u &&
                    (uint32_t)sp < min_atari_iwram_sp) {
                    min_atari_iwram_sp = (uint32_t)sp;
                }
                uint32_t tv_counter = read_le32(iwram, atari_tv_counter_offset);
                uint32_t pace_frame = read_le32(iwram, atari_pace_offset);
                if (!atari_counter_started) {
                    atari_last_tv_counter = tv_counter;
                    atari_counter_started = 1;
                } else if (tv_counter != atari_last_tv_counter) {
                    uint32_t delta = tv_counter - atari_last_tv_counter;
                    atari_display_calls += delta;
                    if (pace_frame) {
                        atari_rendered_calls += delta;
                    }
                    atari_last_tv_counter = tv_counter;
                }
                if ((i + 1u) % atari_trace_interval == 0 || keys != 0) {
                    printf("atari_probe frame=%lu keys=0x%03" PRIX32
                           " cpu_pc=0x%04" PRIX32 " clk=%" PRIu32
                           " clkcount=%" PRIu32 " tv_counter=%" PRIu32
                           " ebeamy=%" PRIu32 " hbeam=%" PRIu32
                           " vbeam=%" PRIu32 " pace_frame=%" PRIu32
                           " display_calls=%" PRIu64
                           " rendered_calls=%" PRIu64 "\n",
                           i + 1u, keys,
                           read_le32(iwram, atari_pc_offset) & 0xFFFFu,
                           read_le32(iwram, atari_clk_offset),
                           read_le32(iwram, atari_clkcount_offset), tv_counter,
                           read_le32(iwram, atari_ebeamy_offset),
                           read_le32(iwram, atari_hbeam_offset),
                           read_le32(iwram, atari_vbeam_offset), pace_frame,
                           atari_display_calls, atari_rendered_calls);
                }
            }
            if (trace_reset_tail && !reset_tail_traced &&
                (uint32_t)trace_pc == 0x03007E2Cu) {
                fputs("reset_tail_trace_start\n", stdout);
                const char *step_region = "";
                int cartridge_trace = 0;
                int copied_header_trace = 0;
                for (unsigned step = 0; step < 250000; ++step) {
                    core->readRegister(core, "pc", &trace_pc);
                    uint32_t pc_value = (uint32_t)trace_pc;
                    const char *current_region = pc_region(pc_value);
                    if (strcmp(current_region, "cartridge") == 0) {
                        cartridge_trace = 1;
                    }
                    if (cartridge_trace && pc_value >= 0x03800000u &&
                        pc_value < 0x03800400u) {
                        if (!copied_header_trace) {
                            const uint8_t *iwram =
                                (const uint8_t *)gba->memory.iwram;
                            fputs("reset_tail_copied_header_words=", stdout);
                            for (unsigned offset = 0x130u; offset <= 0x1A4u;
                                 offset += 4u) {
                                uint32_t value = (uint32_t)iwram[offset] |
                                    ((uint32_t)iwram[offset + 1u] << 8) |
                                    ((uint32_t)iwram[offset + 2u] << 16) |
                                    ((uint32_t)iwram[offset + 3u] << 24);
                                printf("%s%03X:%08" PRIX32,
                                       offset == 0x130u ? "" : ",", offset,
                                       value);
                            }
                            putchar('\n');
                        }
                        copied_header_trace = 1;
                    }
                    int32_t trace_lr = 0, trace_sp = 0, trace_r0 = 0;
                    int32_t trace_r1 = 0, trace_r9 = 0, trace_r10 = 0;
                    int32_t trace_r11 = 0;
                    if (cartridge_trace || step % 10000u == 0 ||
                        strcmp(current_region, step_region) != 0 ||
                        pc_value == 0x03007E68u || pc_value == 0x03007EB8u ||
                        pc_value == 0x0380018Cu || pc_value == 0xB0DC30B6u) {
                        core->readRegister(core, "lr", &trace_lr);
                        core->readRegister(core, "sp", &trace_sp);
                        core->readRegister(core, "r0", &trace_r0);
                        core->readRegister(core, "r1", &trace_r1);
                    }
                    if (step % 10000u == 0 ||
                        strcmp(current_region, step_region) != 0 ||
                        pc_value == 0x03007E68u || pc_value == 0x03007EB8u ||
                        pc_value == 0x0380018Cu || pc_value == 0xB0DC30B6u) {
                        int32_t trace_r9 = 0, trace_r10 = 0, trace_r11 = 0;
                        core->readRegister(core, "r9", &trace_r9);
                        core->readRegister(core, "r10", &trace_r10);
                        core->readRegister(core, "r11", &trace_r11);
                        printf("reset_tail_step=%u pc=%08" PRIX32
                               " lr=%08" PRIX32 " sp=%08" PRIX32
                               " r0=%08" PRIX32 " r1=%08" PRIX32
                               " r9=%08" PRIX32 " r10=%08" PRIX32
                               " r11=%08" PRIX32 "\n",
                               step, pc_value, (uint32_t)trace_lr,
                               (uint32_t)trace_sp, (uint32_t)trace_r0,
                               (uint32_t)trace_r1, (uint32_t)trace_r9,
                               (uint32_t)trace_r10, (uint32_t)trace_r11);
                    }
                    if (cartridge_trace &&
                        (strcmp(current_region, "cartridge") == 0 ||
                         copied_header_trace)) {
                        int32_t trace_r2 = 0, trace_r3 = 0;
                        core->readRegister(core, "r2", &trace_r2);
                        core->readRegister(core, "r3", &trace_r3);
                        printf("reset_tail_flow_step=%u pc=%08" PRIX32
                               " lr=%08" PRIX32 " sp=%08" PRIX32
                               " r0=%08" PRIX32 " r1=%08" PRIX32
                               " r2=%08" PRIX32 " r3=%08" PRIX32 "\n",
                               step, pc_value, (uint32_t)trace_lr,
                               (uint32_t)trace_sp, (uint32_t)trace_r0,
                               (uint32_t)trace_r1, (uint32_t)trace_r2,
                               (uint32_t)trace_r3);
                        fflush(stdout);
                    }
                    step_region = current_region;
                    if (copied_header_trace &&
                        !(pc_value >= 0x03800000u && pc_value < 0x03800400u)) {
                        printf("reset_tail_copied_header_exit_step=%u pc=%08"
                               PRIX32 " region=%s\n", step, pc_value,
                               current_region);
                        break;
                    }
                    core->step(core);
                }
                reset_tail_traced = 1;
                break;
            }
            if (trace_pc_frames && !pc_frame_window && i > frames / 2u &&
                (uint32_t)trace_pc >= 0x03007E00u &&
                (uint32_t)trace_pc < 0x03008000u) {
                pc_frame_window = 1;
            }
            if (trace_pc_frames && pc_frame_window) {
                int32_t trace_lr = 0, trace_sp = 0;
                core->readRegister(core, "lr", &trace_lr);
                core->readRegister(core, "sp", &trace_sp);
                printf("pc_frame frame=%lu pc=0x%08" PRIX32
                       " lr=0x%08" PRIX32 " sp=0x%08" PRIX32 "\n",
                       i + 1u, (uint32_t)trace_pc, (uint32_t)trace_lr,
                       (uint32_t)trace_sp);
                if (region == pc_region(0x03000000u +
                                         ((uint32_t)trace_pc & 0x7FFFu))) {
                    uint32_t offset = (uint32_t)trace_pc & 0x7FFFu;
                    if (offset <= 0x7FF0u) {
                        fputs("pc_frame_iwram_words=", stdout);
                        for (unsigned word = 0; word < 4; ++word) {
                            uint32_t value = 0;
                            for (unsigned byte = 0; byte < 4; ++byte) {
                                value |= (uint32_t)((const uint8_t *)gba->memory.iwram)
                                         [offset + word * 4u + byte]
                                         << (byte * 8u);
                            }
                            printf("%s%08" PRIX32, word ? "," : "", value);
                        }
                        putchar('\n');
                    }
                }
            }
            if (!previous_region || strcmp(region, previous_region) != 0) {
                printf("pc_region frame=%lu region=%s pc=0x%08" PRIX32 "\n",
                       i + 1, region, (uint32_t)trace_pc);
                previous_region = region;
            }
            if (trace_first_bios && !first_bios_traced && i > frames / 2u &&
                strcmp(region, "bios") == 0) {
                int32_t trace_lr = 0, trace_sp = 0, trace_r0 = 0, trace_r1 = 0;
                core->readRegister(core, "lr", &trace_lr);
                core->readRegister(core, "sp", &trace_sp);
                core->readRegister(core, "r0", &trace_r0);
                core->readRegister(core, "r1", &trace_r1);
                printf("first_bios frame=%lu pc=0x%08" PRIX32
                       " lr=0x%08" PRIX32 " sp=0x%08" PRIX32
                       " r0=0x%08" PRIX32 " r1=0x%08" PRIX32 "\n",
                       i + 1, (uint32_t)trace_pc, (uint32_t)trace_lr,
                       (uint32_t)trace_sp, (uint32_t)trace_r0,
                       (uint32_t)trace_r1);
                uint32_t stack_offset = (uint32_t)trace_sp & 0x7FFFu;
                if ((uint32_t)trace_sp >= 0x03000000u &&
                    (uint32_t)trace_sp < 0x04000000u && stack_offset >= 16u &&
                    stack_offset <= 0x7FF0u) {
                    fputs("first_bios_stack=", stdout);
                    for (unsigned word = 0; word < 8; ++word) {
                        uint32_t value = 0;
                        for (unsigned byte = 0; byte < 4; ++byte) {
                            value |= (uint32_t)((const uint8_t *)gba->memory.iwram)
                                     [stack_offset - 16u + word * 4u + byte]
                                     << (byte * 8u);
                        }
                        printf("%s%08" PRIX32, word ? "," : "", value);
                    }
                    putchar('\n');
                }
                for (unsigned step = 0; step < 24; ++step) {
                    core->readRegister(core, "pc", &trace_pc);
                    core->readRegister(core, "lr", &trace_lr);
                    core->readRegister(core, "sp", &trace_sp);
                    printf("first_bios_step=%u pc=0x%08" PRIX32
                           " lr=0x%08" PRIX32 " sp=0x%08" PRIX32 "\n",
                           step, (uint32_t)trace_pc, (uint32_t)trace_lr,
                           (uint32_t)trace_sp);
                    core->step(core);
                }
                first_bios_traced = 1;
                break;
            }
            if (trace_pc_frames && pc_frame_window &&
                strcmp(region, "bios") == 0) {
                fputs("pc_frame_trace_stop=first_bios\n", stdout);
                break;
            }
        }
        if (precise_atari_stop) break;
    }
    const uint8_t *ewram = (const uint8_t *)gba->memory.wram;
    const uint8_t *iwram = (const uint8_t *)gba->memory.iwram;
    if (!plugin_gate && getenv("POGO_TRACE_SOFTRESET")) {
        for (unsigned step = 0; step < 24; ++step) {
            int32_t trace_pc = -1, trace_lr = 0, trace_r0 = 0, trace_r1 = 0;
            int32_t trace_sp = 0;
            core->readRegister(core, "pc", &trace_pc);
            core->readRegister(core, "lr", &trace_lr);
            core->readRegister(core, "r0", &trace_r0);
            core->readRegister(core, "r1", &trace_r1);
            core->readRegister(core, "sp", &trace_sp);
            printf("softreset_step=%u pc=0x%08" PRIX32 " lr=0x%08" PRIX32
                   " sp=0x%08" PRIX32 " r0=0x%08" PRIX32
                   " r1=0x%08" PRIX32,
                   step, (uint32_t)trace_pc, (uint32_t)trace_lr,
                   (uint32_t)trace_sp, (uint32_t)trace_r0, (uint32_t)trace_r1);
            uint32_t stack_offset = (uint32_t)trace_sp & 0x7FFFu;
            if ((uint32_t)trace_sp >= 0x03000000u &&
                (uint32_t)trace_sp < 0x04000000u && stack_offset >= 16u &&
                stack_offset <= 0x7FF0u) {
                fputs(" stack=", stdout);
                for (unsigned word = 0; word < 8; ++word) {
                    uint32_t value = 0;
                    for (unsigned byte = 0; byte < 4; ++byte) {
                        value |= (uint32_t)iwram[stack_offset - 16u +
                                                word * 4u + byte]
                                 << (byte * 8u);
                    }
                    printf("%s%08" PRIX32, word ? "," : "", value);
                }
            }
            putchar('\n');
            core->step(core);
        }
    }
    if (frame_hash_file) {
        fclose(frame_hash_file);
        frame_hash_file = NULL;
    }
    uint64_t frame_hash = 0;
    unsigned video_width = 0, video_height = 0;
    const char *capture_path = argc >= 5 ? argv[4] : NULL;
    if (capture_path &&
        (same_file_path(capture_path, argv[1]) ||
         same_file_path(capture_path, model.sd_path))) {
        fputs("capture path matches kernel/SD image path; refusing to truncate it\n", stderr);
        free(video_buffer);
        cleanup(core, &bus, &model, config_initialized);
        return 2;
    }
    if (!capture_frame(core, capture_path, &frame_hash,
                       &video_width, &video_height)) {
        fputs("could not capture mGBA GBA framebuffer\n", stderr);
        free(video_buffer);
        cleanup(core, &bus, &model, config_initialized);
        return 1;
    }
    {
        uint32_t dump_addr = env_u32("PLUGIN_DUMP_ADDR", 0);
        uint32_t dump_size = env_u32("PLUGIN_DUMP_SIZE", 0);
        const char *dump_path = getenv("PLUGIN_DUMP_FILE");
        if (dump_path && dump_addr && dump_size &&
            (same_file_path(dump_path, argv[1]) ||
             same_file_path(dump_path, model.sd_path))) {
            fputs("plugin dump path matches kernel/SD image path; refusing to truncate it\n", stderr);
            free(video_buffer);
            cleanup(core, &bus, &model, config_initialized);
            return 2;
        }
        if (dump_path && dump_addr && dump_size) {
            const uint8_t *span = plugin_ram_span(gba, dump_addr, dump_size);
            FILE *dump_file = span ? fopen(dump_path, "wb") : NULL;
            if (!dump_file || fwrite(span, 1, dump_size, dump_file) != dump_size) {
                fputs("could not write plugin RAM dump\n", stderr);
                if (dump_file) fclose(dump_file);
                free(video_buffer);
                cleanup(core, &bus, &model, config_initialized);
                return 1;
            }
            if (fclose(dump_file) != 0) {
                fputs("could not write plugin RAM dump\n", stderr);
                free(video_buffer);
                cleanup(core, &bus, &model, config_initialized);
                return 1;
            }
            printf("plugin_ram_dump addr=0x%08" PRIX32 " size=%u file=%s\n",
                   dump_addr, dump_size, dump_path);
        }
    }
    uint32_t end_frame = core->frameCounter(core);
    if (trace_atari_globals) {
        printf("atari_probe_total display_calls=%" PRIu64
               " rendered_calls=%" PRIu64 " min_iwram_sp=0x%08" PRIX32 "\n",
               atari_display_calls, atari_rendered_calls,
               min_atari_iwram_sp);
    }
    int32_t pc = -1, r0 = 0, r1 = 0, r2 = 0, r3 = 0, lr = 0;
    int has_pc = core->readRegister(core, "pc", &pc);
    core->readRegister(core, "r0", &r0);
    core->readRegister(core, "r1", &r1);
    core->readRegister(core, "r2", &r2);
    core->readRegister(core, "r3", &r3);
    core->readRegister(core, "lr", &lr);
    if(profile_guest_pairs) {
        guest_opcode_pair_report();
    }
    if(profile_guest_pc) {
        guest_pc_report((uint64_t)guest_pc_steps);
        printf("guest_pc_steps total=%" PRIu32 " measured_from_tv=%lu\n",
               guest_pc_steps, start_atari_tv_counter);
    }
    printf("mGBA platform=GBA requested_frames=%lu frame_counter_delta=%" PRIu32
           " pc=%s0x%08" PRIX32 " r0=%08" PRIX32 " r1=%08" PRIX32
           " r2=%08" PRIX32 " r3=%08" PRIX32 " lr=%08" PRIX32
           " mode_register_writes=%" PRIu64 " magic_writes=%" PRIu64
           " mode_words=%" PRIu64 " last_mode=0x%04X sd_command_writes=%" PRIu64
           " sd_data_writes=%" PRIu64 " cartridge_writes=%" PRIu64
           " rom_writes=%" PRIu64 " rom_dropped=%" PRIu64 " rom_dropped_window=%" PRIu64
           " last_cartridge_write=0x%08" PRIX32 " board=%s map=%s sd=%d write=%d"
           " framebuffer=%ux%u fnv64=%016" PRIX64 " capture=%s\n",
           frames, end_frame - start_frame, has_pc ? "" : "unavailable:",
           has_pc ? (uint32_t) pc : 0, (uint32_t) r0, (uint32_t) r1,
           (uint32_t) r2, (uint32_t) r3, (uint32_t) lr,
           bus.mode_register_writes,
           bus.mode_magic_writes, bus.mode_value_writes, bus.last_mode_word,
           bus.sd_command_writes, bus.sd_data_writes,
           bus.cartridge_writes, bus.last_cartridge_write,
            bus.rom_window_writes, bus.rom_window_dropped_writes,
            bus.rom_window_dropped_writes_in_window,
           supercard_board_name(model.board),
           model.mode == SUPERCARD_MODE_SDRAM ? "sdram" : "firmware",
           model.sd_interface, model.write_access, video_width, video_height,
           frame_hash, capture_path ? capture_path : "(not-written)");
    printf("gba_timing waitcnt=0x%04X rom0_nonseq16=%d rom0_seq16=%d"
           " active_nonseq16=%d active_seq16=%d\n",
           gba->memory.io[GBA_REG_WAITCNT >> 1],
           gba->memory.waitstatesNonseq16[0x08],
           gba->memory.waitstatesSeq16[0x08],
           gba->cpu->memory.activeNonseqCycles16,
           gba->cpu->memory.activeSeqCycles16);
    /* WAITCNT assertion and model-sensitivity probe. mGBA's wait states are a
     * software timing model, not physical ARM7 timing. */
    int waitcnt_failed = 0;
    const char *expect_waitcnt = getenv("POGO_EXPECT_WAITCNT");
    if (expect_waitcnt && *expect_waitcnt) {
        char *end = NULL;
        unsigned long expected = strtoul(expect_waitcnt, &end, 0);
        uint32_t actual = gba->memory.io[GBA_REG_WAITCNT >> 1] & 0x7FFFu;
        int ok = end && !*end && expected <= 0x7FFFu && actual == expected;
        printf("waitcnt_check actual=0x%04" PRIX32 " expected=%s %s\n",
               actual, expect_waitcnt, ok ? "OK" : "FAIL");
        waitcnt_failed = !ok;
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
    printf("sd_protocol decoded_commands=%" PRIu64 " last_command=%u"
           " responses=%" PRIu64 " response_line_reads=%" PRIu64
           " data_port_reads=%" PRIu64 " argument=0x%08" PRIX32
           " data_active=%d data_lba=%" PRIu32 " block_loads=%" PRIu64
           " load_failures=%" PRIu64 " token_polls=%" PRIu64
           " command_crc_errors=%" PRIu64 " acmd_without_cmd55=%" PRIu64
           " strict=%d image=%s"
           " sd_fault=%u/%u rtc_fault=%u key_fault=%u/0x%03X sram_fault=%u\n",
           model.sd_commands_decoded, model.sd_last_command,
           model.sd_responses_issued, model.sd_response_bits_read,
           bus.sd_data_reads, model.sd_last_argument, model.sd_data_active,
           model.sd_data_lba, model.sd_data_blocks_loaded,
           model.sd_data_load_failures, model.sd_data_token_polls,
           model.sd_command_crc_errors, model.sd_acmd_without_cmd55,
           model.sd_strict, model.sd_path ? model.sd_path : "(none)",
           model.sd_fault_mode, model.sd_fault_param,
           hw_faults.rtc_mode, hw_faults.key_mode, (unsigned)hw_faults.key_mask,
           hw_faults.sram_mode);
    printf("sd_block_commands read=%" PRIu64 " write=%" PRIu64
           " written=%" PRIu64 " write_failures=%" PRIu64
           " stop=%" PRIu64 "\n",
           model.sd_read_commands, model.sd_write_commands,
           model.sd_write_blocks, model.sd_write_failures,
           model.sd_stop_commands);
    fputs("sdram_window=", stdout);
    for (unsigned i = 0; i < 16; ++i) {
        printf("%02X", model.sdram[i]);
    }
    putchar('\n');
    printf("reset_state iwram_softreset_flag=%u ewram_entry=",
           iwram[0x7FFAu]);
    for (unsigned i = 0; i < 16; ++i) {
        printf("%02X", ewram[i]);
    }
    printf(" sdram_entry=");
    for (unsigned i = 0; i < 16; ++i) {
        printf("%02X", model.sdram[i]);
    }
    putchar('\n');
    printf("reset_stack_write_trace total=%" PRIu32 " entries=%" PRIu32,
           bus.reset_stack_trace_total, bus.reset_stack_trace_count);
    uint32_t first_stack_write = bus.reset_stack_trace_total >=
                                 SUPERCARD_RESET_TRACE_CAPACITY ?
                                 bus.reset_stack_trace_total %
                                     SUPERCARD_RESET_TRACE_CAPACITY : 0;
    for (uint32_t i = 0; i < bus.reset_stack_trace_count; ++i) {
        const SuperCardResetStackWrite *write =
            &bus.reset_stack_trace[(first_stack_write + i) %
                                   SUPERCARD_RESET_TRACE_CAPACITY];
        printf(" [pc=%08" PRIX32 " addr=%08" PRIX32 " width=%u value=%08"
               PRIX32 "]", write->pc, write->address, write->width,
               write->value);
    }
    putchar('\n');
    printf("cmd_write_trace count=%" PRIu32 ":", bus.cmd_write_trace_count);
    for (uint32_t i = 0; i < bus.cmd_write_trace_count; ++i) {
        printf(" %02X", bus.cmd_write_trace[i] & 0xFFu);
    }
    putchar('\n');

    int audio_output_ok = 1;
    int audio_verified = 1;
    int audio_capture_output = audio_capture_path && *audio_capture_path;
    if (audio_capture.recording) {
        if (audio_capture_output || audio_require_active || audio_require_nonsilent) {
            audio_capture_print_state(core);
        }
        audio_output_ok = audio_capture_finish(core, &audio_capture);
        if (audio_output_ok &&
            (audio_capture_output || audio_require_active || audio_require_nonsilent)) {
            audio_verified = audio_capture_verify(core, &audio_capture,
                                                  audio_require_active,
                                                  audio_require_nonsilent);
        }
    }
    if (!audio_output_ok || !audio_verified) {
        free(video_buffer);
        cleanup(core, &bus, &model, config_initialized);
        return 1;
    }

    free(video_buffer);
    int plugin_failed = plugin_gate && (!plugin_stopped || !plugin_cycles ||
                                        model.sd_data_load_failures ||
                                        model.sd_write_failures);
    int strict_failed = getenv("POGO_STRICT_HARDWARE") &&
                        bus.rom_window_dropped_writes_in_window > 0;
    const char *save_out = getenv("POGO_SAVE_OUT");
    if (save_out && *save_out &&
        !pogo_hw_faults_sram_dump(&hw_faults, gba, save_out)) {
        fprintf(stderr, "could not write final save image to %s\n", save_out);
        strict_failed = 1;
    }
    cleanup(core, &bus, &model, config_initialized);
    if (plugin_failed) {
        fputs("plugin replay did not reach both checkpoints with zero SD load failures\n", stderr);
        return 1;
    }
    if (strict_failed) {
        fputs("strict hardware: dropped ROM-window writes during run\n", stderr);
        return 1;
    }
    if (waitcnt_failed) {
        fputs("WAITCNT check failed\n", stderr);
        return 1;
    }
    if (model.sd_data_load_failures || model.sd_write_failures) {
        fputs("SD load/write failures during run\n", stderr);
        return 1;
    }
    if (model.sd_strict &&
        (model.sd_command_crc_errors || model.sd_acmd_without_cmd55)) {
        fputs("strict SD: command CRC or ACMD pairing violation during run\n",
              stderr);
        return 1;
    }
    return 0;
}
