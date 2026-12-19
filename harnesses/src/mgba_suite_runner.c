/* Runs the mGBA test suite ROM (mgba-emu/suite) and reports its results.
 *
 * The suite is interactive: A runs the selected test suite, B returns to the
 * menu and Down selects the next one. This runner drives that sequence and
 * parses the debug-console output ("BEGIN: <name>", "END: <pass>/<total>")
 * that mGBA forwards through mLog. It is emulator qualification evidence:
 * it measures the pinned mGBA core, not our plugins or card models. */
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba/internal/gba/gba.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SUITES 64
#define MAX_NAME 64
#define MAX_ACTIONS 256

typedef struct {
    char name[MAX_NAME];
    int passes;
    int total;
} SuiteResult;

typedef struct {
    uint32_t mask;
    unsigned frames;
} Action;

static SuiteResult results[MAX_SUITES];
static int result_count;
static char last_begin[MAX_NAME];
static int have_begin;

static void capture_log(struct mLogger *logger, int category,
                        enum mLogLevel level, const char *format,
                        va_list args) {
    (void)logger;
    (void)level;
    if (category != _mLOG_CAT_GBA_DEBUG) return;
    char line[256];
    vsnprintf(line, sizeof(line), format, args);
    if (getenv("MGBA_SUITE_TRACE")) fprintf(stderr, "console: %s\n", line);
    if (!strncmp(line, "BEGIN: ", 7)) {
        snprintf(last_begin, sizeof(last_begin), "%.*s",
                 (int)sizeof(last_begin) - 1, line + 7);
        have_begin = 1;
    } else if (!strncmp(line, "END: ", 5)) {
        int passes = 0, total = 0;
        if (sscanf(line + 5, "%d/%d", &passes, &total) != 2) return;
        if (result_count >= MAX_SUITES) return;
        SuiteResult *result = &results[result_count++];
        snprintf(result->name, sizeof(result->name), "%.*s",
                 (int)sizeof(result->name) - 1,
                 have_begin ? last_begin : "(unnamed)");
        result->passes = passes;
        result->total = total;
        have_begin = 0;
    }
}

/* The menu wraps, so a repeated suite name means every suite has run. */
static int last_suite_repeats(void) {
    if (result_count < 2) return 0;
    const char *last = results[result_count - 1].name;
    for (int i = 0; i < result_count - 1; ++i) {
        if (!strcmp(results[i].name, last)) return 1;
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *rom = argc > 1 ? argv[1] : NULL;
    unsigned long max_frames = 50000;
    for (int i = 2; i + 1 < argc; ++i) {
        if (!strcmp(argv[i], "--max-frames"))
            max_frames = strtoul(argv[i + 1], NULL, 10);
    }
    if (!rom || !max_frames) {
        fprintf(stderr, "usage: %s <suite.gba> [--max-frames N]\n", argv[0]);
        return 2;
    }
    struct mCore *core = GBACoreCreate();
    if (!core || !core->init(core)) return 1;
    mCoreInitConfig(core, NULL);
    struct mLogger logger = {.log = capture_log};
    mLogSetDefaultLogger(&logger);
    if (!mCoreLoadFile(core, rom)) return 1;
    unsigned width = 0, height = 0;
    core->baseVideoSize(core, &width, &height);
    mColor *video = calloc((size_t)width * height, sizeof(*video));
    if (!video) return 1;
    core->setVideoBuffer(core, video, width);
    core->reset(core);

    Action actions[MAX_ACTIONS];
    int head = 0, count = 0;
#define ENQUEUE(m, f) do { \
        if (count < MAX_ACTIONS) actions[count++] = (Action){(m), (f)}; \
    } while (0)
    ENQUEUE(0, 30); /* let the suite menu come up */
    ENQUEUE(0x1, 2); /* A: run the first suite */
    int processed = 0;
    int done = 0;
    for (unsigned long frame = 0; frame < max_frames && !done; ++frame) {
        uint32_t keys = 0;
        if (head < count) {
            keys = actions[head].mask;
            if (--actions[head].frames == 0) ++head;
        }
        core->setKeys(core, keys);
        core->runFrame(core);
        while (processed < result_count) {
            ++processed;
            if (last_suite_repeats()) {
                done = 1;
                break;
            }
            /* B: menu, Down: next suite, A: run it. Generous holds and gaps
             * so each menu action lands on its own VBlank iteration. */
            ENQUEUE(0, 8);
            ENQUEUE(0x2, 4);
            ENQUEUE(0, 8);
            ENQUEUE(0x80, 4);
            ENQUEUE(0, 8);
            ENQUEUE(0x1, 4);
        }
    }
#undef ENQUEUE

    int failed = 0;
    for (int i = 0; i < result_count; ++i) {
        SuiteResult *result = &results[i];
        if (result->passes < result->total) ++failed;
        printf("suite %-24s %5d/%-5d %s\n", result->name, result->passes,
               result->total, result->passes == result->total ? "PASS" : "FAIL");
    }
    if (!result_count) {
        puts("mgba_suite suites=0 (no END lines captured)");
        return 1;
    }
    if (!done && have_begin) {
        printf("suite %-24s      -      INCOMPLETE\n", last_begin);
    }
    printf("mgba_suite suites=%d passed=%d failed=%d incomplete=%d\n",
           result_count, result_count - failed, failed, done ? 0 : 1);
    return failed || !done ? 1 : 0;
}
