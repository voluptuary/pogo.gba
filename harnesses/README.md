# GBA / DSSMM card / SD harness

Three independent layers: (1) mGBA runs GBA kernel/plugin code (CPU/memory/timers/video/DMA/input); (2) the matching DSSMM kernel + per-model card profile — never merge card mappings or kernel builds; (3) SD storage raw block image with plugins/ROMs/saves. The kernel is the runner's cartridge input, not a file on the SD image. Restore the pristine image byte-for-byte before every matching-kernel run; filesystem checks alone don't prove the emulated SD path. Profiles: `cards.json`; kernels: [voluptuary/dssmm](https://github.com/voluptuary/dssmm) (old untagged `f6350776…` audit snapshot is not release validation).

## Coverage and gaps

Adapted from DSSMM's `harnesses/verification-audit.md`: every gate below establishes software behavior only. A pass never upgrades evidence that a closer layer could provide.

| Target | Offline evidence in this repo | Remaining qualification |
|---|---|---|
| mGBA GBA core | CPU/memory/timers/video/DMA/input behavior under the pinned mGBA 0.11.0 | mGBA is not cycle-exact; physical ARM7 timing remains `UNVERIFIED` |
| SuperCard SD/Lite/Chis | mode-register transcript, SD command decode, block I/O, Chis NOR map, SRAM bank model | physical SD timing/mapping, NOR/SRAM behavior, board revisions |
| EZ-FLASH DE/OMEGA/BLUE | SD register transcript, PSRAM page model, S71/S98 NOR model | physical PSRAM/NOR/card timing, shell return, hardware mirroring |
| SD storage | raw FAT32/exFAT images, `fsck`, six-profile gate | card latency/removal, power loss, physical media errors |
| Kernel | prebuilt DSSMM kernels run under mGBA; pinned-source PogoShell conformance, ARM replays | the pinned source bundle is the Build769 tree, not the exact 8.5.0 kernel source; physical kernel behavior |
| Plugin | exact artifact hashes, synchronized Atari gates, state/video/capture hashes | physical gameplay, audio, input latency |
| Input/audio/RTC/saves | beam-edge key events, audio capture and TIA host tests, RTC/key/SRAM/NOR fault models | physical input latency, audio fidelity, battery-backed persistence |

Fixed-frame captures are smoke tests, not synchronized state comparisons. Fault runs are diagnostics, not qualification. Results from one card/kernel/SD image never transfer to another.

## Shared PogoShell conformance (host)

`harnesses/test-shared-pogoshell.py` builds one 64 MiB FAT32 image from `harnesses/fixtures/shared-card.json` and compiles the pinned DSSMM kernels' production plugin resolvers (`Check_file_type`, `find_pogo_plugin`) and PogoShell argument builders (`make_pogoshell_arguments`, `pogo_layout`/`pogo_arguments`) from `harnesses/third_party/dssmm/` with ASan/UBSan. All four kernels must return the fixture's resolution results and emit the same 96-byte argument block plus 88-byte command table as the independently computed vector. This is host-side launch-contract evidence: it does not run plugin code, model the SD bus, or prove physical card behavior. `scripts/test-baseline.sh` runs it.

DSSMM's production-stub ARM replays are ported under `harnesses/dssmm/` and run with `harnesses/run-dssmm-arm-replays.sh`: the real SuperFW boot snapshot, cartridge return stub, plugin reset routine, WAITCNT patch, portable plugin adaptation, save-bank switching, direct-save cache and updater failure ordering are assembled from kernel source and executed under Unicorn with only documented hardware seams modeled. They default to the pinned checkout; set `DSSMM_SUPERFW_ROOT` to an 8.5.0 checkout (kernel source commit `b675fb7`, recorded in `harnesses/cards.json`) to replay the exact kernel source. The save-bank, direct-save cache and flash-update replays target 8.5.0 behavior and self-skip on the older pinned Build769 source. Host-side software evidence only.

## Bringing up another emulator plugin

Image staging, file verification, and both card runners use the same PogoShell layout for every system. For example, stage a locally built PocketNES as the plugin under test:

```sh
PLUGIN_NAME=nes PLUGIN_GBA=pocketnes/pocketnes.gba \
PLUGIN_ROM=vendor/offline/roms/snailmaze.nes \
PLUGIN_SD_IMAGE=work/nes-sd.img \
  bash scripts/verify-harness.sh
```

`scripts/test-plugin.sh` is the generic entry point (stage → run → classify, with `PLUGIN_SUFFIX` for multiboot `.mb` staging and `PLUGIN_DUMP_*` RAM-span dumps); `TEST_MIN_COLORS` (default 4) and `TEST_SOLID_MAX` (default 95, percent) tune the classifier for legitimately sparse screens such as a black-background title or the solid-backdrop S8GBA smoke ROM, and each tuned value must be justified by the plugin's expected screen; `scripts/test-ngpgba.sh` is a thin NGPGBA-specific wrapper over it (see `WORKSPACE.md` → **NGPGBA**). `PLUGIN_NAME` is the ROM suffix used by the kernel. `PLUGIN_ROM_NAME` optionally renames the ROM on SD; the resulting suffix must match `PLUGIN_NAME`. For PC Engine, use `PLUGIN_NAME=pce` with a matching PogoShell plugin binary and a licensed `.pce` workload. This stages `SYSTEM/PLUG/pce.gba`; confirm the target kernel's launch behavior with the supplied build. Omitting these settings preserves the Atari/Flappy defaults. `verify-harness.sh` checks the staged binary and ROM hashes but does not launch them. `test-baseline.sh` also invokes the Atari standalone fixture; for external plugins, use the image verifier and card runners directly.

Run the same card runners described below with the new image, matching firmware, and the GBA input replay for that kernel/menu. For the six-profile exFAT script, pass the same primary plugin and ROM settings. It defaults to the PocketNES control, which may conflict with a `.nes` plugin under test: use `SIX_PROFILE_INCLUDE_CONTROL=0` or provide a control with a different suffix through `CONTROL_PLUGIN_GBA`, `CONTROL_PLUGIN_EXT`, `CONTROL_ROM`, and `CONTROL_ROM_NAME`. Set `SIX_PROFILE_EZ_EVENTS`, `SIX_PROFILE_SUPERCARD_EVENTS`, and `SIX_PROFILE_FRAMES` when the workload needs a different menu replay or budget (an empty event list supplies no input). A storage pass alone does not prove the intended guest software started.

### Synchronized plugin checkpoints (mGBA runners)

Use an aligned, volatile 32-bit word in the plugin's GBA EWRAM or IWRAM. Write distinct nonzero values after completing the selected start and stop guest states. Choose a deterministic, contiguous state range to hash: for example, a snapshot of NES CPU/PPU state or PC Engine CPU/VDC state, excluding pointers, padding, or host timing. Use the same checkpoint values and snapshot layout in both builds. Existing guest counters can work if the selected values identify complete, reproducible states and cannot be mistaken for kernel or menu state.

```sh
PLUGIN_GATE_ADDR="$checkpoint_address" \
PLUGIN_GATE_START=0x4E455301 PLUGIN_GATE_STOP=0x4E455302 \
PLUGIN_STATE_ADDR="$snapshot_address" PLUGIN_STATE_SIZE="$snapshot_bytes" \
POGO_SUPERCARD_BOARD=chis \
  build/harness-cmake/supercard-mgba-runner \
  vendor/offline/kernels/superfw-chis-v8.5.0-superfw.fw \
  3200 work/nes-replay.img work/nes-replay.ppm "$key_events"
```

Resolve full addresses from each linked ELF with `arm-none-eabi-nm` after every relink. The runner steps the GBA core and hashes the declared state and GBA VRAM at `plugin_gate edge=start` and `edge=stop`. It stops immediately on the stop checkpoint and writes the current scanout capture. It fails if the window is missing or empty, or if there are SD load failures. For comparisons, restore a fresh image per run, use identical firmware/ROM/input settings, and repeat at least three times. Require matching start/stop checkpoint, state, VRAM, and capture hashes before comparing the stop edge's `gba_cycles`. Keep input taps before the start checkpoint unless the workload verifies that in-window inputs reached the same guest phase.

This mode does not require Atari symbols. The existing Atari matrix adds Atari-specific phase and state checks and remains the entry point for Atari release measurements. Both `supercard-mgba-runner` and `ezflash-mgba-runner` support it: the EZ runner accepts the same `PLUGIN_*` variables and prints the same `plugin_gate` lines, but has no Atari-specific gate.

## New-build test playbook (first-try checklist)

Use this before calling a new plugin build good or measuring a change. Setup details are in `WORKSPACE.md`; this section sequences the **existing** scripts/runner so the first run produces usable evidence. Generated logs/images/captures stay under ignored `work/`.

1. **Source the toolchain in every fresh shell.** `build-plugin.sh` defaults to `/opt/devkitpro`, which is absent here; without the offline env `test-baseline.sh` fails with `devkitARM and devkitPro general-tools are required`.
   ```sh
   source work/offline/devkitpro/devkitarm.sh
   ```
2. **Build once, record identity.** Keep production options fixed (`A26_OPT_LEVEL=3`, `A26_RENDER_MODE=mode3`, no LTO) unless the change under test is the option itself.
   ```sh
   bash scripts/build-plugin.sh
   sha256sum current/a26.gba 2600gba/prototype.gba
   ```
3. **Run the fast gates before any measurement.**
   ```sh
   bash scripts/test-baseline.sh
   bash scripts/verify-harness.sh
   ```
   They catch ABI, FAT image, fixture-boot, card-bus and plugin-copy breakage. `verify-harness.sh` now prints the **actual** plugin SHA read out of the SD image; a stale hard-coded value was removed. They do not prove gameplay speed or rendering parity.
4. **Build the mGBA runner targets before using them directly** (the fast gates only build `mgba-core-smoke`):
   ```sh
   cmake -S harnesses -B build/harness-cmake -G Ninja
   cmake --build build/harness-cmake --target supercard-mgba-runner ezflash-mgba-runner -j2
   ```
5. **Make a fresh SD image from the exact plugin under test.** Kernels are runner inputs, never SD contents. Use the bundled DSSMM 8.5.0 assets (SuperFW Build 2269); `scripts/verify-ezflash-mgba.sh` selects the three EZ kernels by default. Optionally copy `vendor/offline/kernels/dssmm-folder-art-v8.5.0.zip` to `work/folder-art.zip` (or set `FOLDER_ART_ZIP`) to stage `SYSTEM/IMGS*`/`NAME.TXT`.
   ```sh
   PLUGIN_GBA=2600gba/prototype.gba bash scripts/make-sd-image.sh work/plugin-sd.img 64
   fsck.fat -n work/plugin-sd.img >/dev/null
   ```
6. **Pick the right run type.** A fixed-frame run (`supercard-mgba-runner <kernel> 3200 <img> <ppm> <events>`) is a smoke/capture only: fixed-total-frame images are not synchronized game-state comparisons. Performance claims need a precise window:
   ```sh
   POGO_SUPERCARD_BOARD=chis \
   POGO_TRACE_ATARI_GLOBALS=1 \
   POGO_START_ATARI_TV_COUNTER=10 \
   POGO_STOP_ATARI_TV_COUNTER=41 \
   POGO_ATARI_PC_OFFSET=... POGO_ATARI_CLK_OFFSET=... POGO_ATARI_CLKCOUNT_OFFSET=... \
   POGO_ATARI_TV_COUNTER_OFFSET=... POGO_ATARI_EBEAMY_OFFSET=... \
   POGO_ATARI_HBEAM_OFFSET=... POGO_ATARI_VBEAM_OFFSET=... \
   build/harness-cmake/supercard-mgba-runner \
     vendor/offline/kernels/superfw-chis-v8.5.0-superfw.fw \
     3200 work/plugin-sd.img work/run.ppm \
     '600:0x1,1200:0x1,1800:0x80,1900:0x1'
   ```
   The bundled prebuilt firmware above is the qualification baseline; `harnesses/third_party/dssmm/superfw/build/chis/superfw.fw` remains available for source-era comparisons and must be identified as such. Input taps must happen **before** the start gate. Accept the run only with `atari_start precise=1`, `atari_stop precise=1`, cartridge-range PC, plausible `clk`, and `load_failures=0`. The reported `gba_cycles` is the interval from start to stop; `atari_probe` globals without a precise gate are not a timing result.
7. **Re-read observer offsets after every relink; this is the biggest time sink.** `arm-none-eabi-nm` addresses are full IWRAM addresses, but the runner's `POGO_ATARI_*_OFFSET` environment variables accept only 15-bit offsets (`<= 0x7FFC`). Mask the symbol address, e.g. `0x03006154` → `0x6154`; passing the full address silently falls back to stale defaults and yields zero/garbage globals with no `atari_start`/`atari_stop` lines.
   ```sh
   syms=$(arm-none-eabi-nm 2600gba/prototype.elf)
   off() {
     addr=$(printf '%s' "$syms" | awk -v n="$1" '$3==n {print $1; exit}')
     printf '0x%X' $(( (16#$addr) & 0x7FFF ))
   }
   ```
   Do this for `program_counter`, `clk`, `clkcount`, `tv_counter`, `ebeamy`, `hbeam_state`, `vbeam_state` (and `pace_frame` only if tracing it). Confirm the values are present before launching the runner.
8. **Before/after discipline.** Use the same ROM, renderer, audio/scaling settings, inputs, TV-counter window, and host model for both builds; repeat 2–3 times. Compare interval cycles plus capture FNV64/state hashes. Capture hashes must match **within a renderer mode** before/after a CPU/raster change; render-skip modes legitimately end on a different raster cadence, so do not compare Fast/Turbo captures to Normal captures. Record `UNVERIFIED` for physical GBA behavior.
   For the renderer/audio/scaling matrix, use `scripts/run-atari-performance-matrix.sh`. It copies `PLUGIN_SOURCE_DIR` into a unique ignored `work/perf/` directory and changes only that copy; it fails on missing gates or replay variance. For before/after claims, pass `BASELINE_CSV=<prior-results.csv>`: the script rejects differences in sampled start/stop PC and clock, observed guest state, video state, capture, or load status before reporting cycle deltas. Both RIOT shadow arrays are hashed at their EWRAM addresses from the current ELF. TIA audio writes are hashed separately and compared for PSG; Off allows the last AUDC/AUDF/AUDV values to be preserved while muted. Rebuild the runner and regenerate older baseline CSVs that lack the EWRAM RIOT hashes.

   `A26_MATRIX_START_TV`/`STOP_TV` select the TV-counter window (defaults 10/41); optional `A26_MATRIX_START_PC/CLK` and `A26_MATRIX_STOP_PC/CLK` values further constrain the sampled gate. Wider windows must also widen the plausibility bounds with `A26_MATRIX_START_CLK_MIN/_MAX` (defaults 150000/210000) and `A26_MATRIX_STOP_CLK_MIN/_MAX` (defaults 700000/900000). By default the matrix covers Normal, Fast, Turbo, and Plaid, Off/PSG, both scaling settings, and three replays. Use `ONLY=normal-psg-scaling-on` for a single-cell smoke run, or `A26_MATRIX_AUDIO_MODES=OFF` for muted runs. The former `accurate` filter and mode-0 case names in baseline CSVs remain accepted. It uses a 64 MiB debug SD image; this is not six-profile or hardware qualification.

   **Audio preflight.** `2600gba` production builds default to PSG. The matrix tests each selected `A26_MATRIX_AUDIO_MODES` value (`OFF` or `PSG`, comma-separated) by rebuilding a temporary plugin-source copy and using the same SuperCard runner. Preflight runs **before** any renderer/audio cells and is not skipped by `ONLY`. For every selected mode it writes `work/perf/.../audio/<MODE>.wav`, checks `audio_state`, `audio_capture`, and `audio_verification`, and requires PSG to have `audio_active=1`; output `non_silent=0` is not hidden. Set `A26_MATRIX_AUDIO_REQUIRE_NONSILENT=1` to reject silent PSG preflight output. A silent OFF capture is expected. Active hardware and nonzero PCM are not proof of TIA timing fidelity or physical audibility; synchronization limits remain in `../docs/provenance/tia-audio.md`.

   New matrix CSVs compare `start_tv` and `stop_tv` directly. `display_calls` remains an after-frame diagnostic: it can vary with the sampled GBA PC before or after the measured interval. Comparisons against older CSVs without TV-edge fields still check their legacy display count; regenerate such baselines for the TV-edge comparison.

   For EWRAM placement work, rebuild `supercard-mgba-runner` and set `A26_MATRIX_BSCREEN_SYMBOL=1` on both sides. This resolves `bscreen` from each ELF and passes its full EWRAM address as `POGO_ATARI_BSCREEN_ADDR`; the runner hashes that buffer rather than the historical range at the EWRAM base. Regenerate the baseline when switching modes. The final PPM is read at the end of the GBA frame, after the precise Atari video snapshot; synchronize an alternate guest edge when scanout differs between runs.

   If the default scheduler-boundary snapshots disagree, step the GBA core without collecting a PC profile. For the bundled Flappy workload, this command reproduces the synchronized `0.2.11` Normal/Off gate on Build 1096:
   ```sh
   cmake --build build/harness-cmake --target supercard-mgba-runner -j2
   POGO_STEP_ATARI_GATE=1 \
   A26_MATRIX_START_PC=0xF9F9 A26_MATRIX_START_CLK=182308 \
   A26_MATRIX_STOP_PC=0xF9F9 A26_MATRIX_STOP_CLK=799673 \
   ONLY=normal-off-scaling-on \
     bash scripts/run-atari-performance-matrix.sh
   ```
   Build a baseline from the reference source with these same settings (use `PLUGIN_SOURCE_DIR` to select it), then pass its `results.csv` via `BASELINE_CSV` on the candidate run. The clock constraints are lower bounds; the CSV comparison still requires the *observed* clocks to match. These PC/clock values are specific to this ROM and replay. The matrix defaults to Chis SuperFW Build 2269 (DSSMM 8.5.0), the single supported kernel base; a different kernel requires a fresh A/B baseline. Historical 8.4.x images live under `vendor/offline/kernels/historical/` and are kept only to replay earlier results (e.g. `A26_MATRIX_KERNEL=vendor/offline/kernels/historical/superfw-chis-v8.4.3-superfw.fw` on both sides), not as supported alternatives.

   For another local Atari workload, stage it with `PLUGIN_ROM` (and `PLUGIN_ROM_NAME=flappy.a26` to preserve the menu replay), and derive its own start/stop PC and clock thresholds. The runner and matrix accept cartridge PCs in `0xF000`–`0xFFFF`. Use the same ROM and observer settings for both builds.
9. **Six-profile qualification is a separate gate.** The default 4 GiB exFAT run uses the PocketNES control and Snail Maze alongside Atari; `SIX_PROFILE_IMAGE_MIB=64` is debug only. Both runners must be built. The default kernels are the bundled 8.5.0/Build 2269 assets; overrides are `EZ_DE_KERNEL_GBA`/`EZ_OMEGA_KERNEL_GBA`/`EZ_BLUE_KERNEL_GBA` and `SUPERFW_SD_FW`/`SUPERFW_LITE_FW`/`SUPERFW_CHIS_FW`. The script prints the actual `kernel_sha256`, restores one pristine image before each run, and checks `fsck.exfat -n` pre/post. Keep GBA, card/kernel, and SD-image evidence separate. `make clean` before switching SuperFW `BOARD` for source builds.
10. **UI/audio/visual checks use their own diagnostics.** `scripts/capture-menu.sh` for menu text, `POGO_CAPTURE_AUDIO=work/audio.wav` with either mGBA runner for WAV output plus GBA Sound 1/2 register diagnostics (including PSG/Direct Sound), and `scripts/capture-stella-reference.sh` for scaled visual comparison (`scripts/capture-ngpcraft-reference.sh` is the equivalent headless NGPC reference; see `../docs/provenance/ngpcraft-reference.md`). These are mGBA-model evidence, not physical audio/timing proof; `../docs/provenance/tia-audio.md` and `../docs/provenance/display-scaling.md` own the caveats.
11. **Publishing.** After the gates and measurements pass, upload the built asset and re-download it to compare SHA-256 against `current/a26.gba`. Release notes contain only user-visible features, fixes, and performance gains (a measured speedup is a feature): no hashes, asset/tag/source bookkeeping, harness/card/kernel/SD details, test status, or diagnostic logs. Keep measurement and gate evidence in `PROGRESS.md` and the provenance docs.

### Symptoms and first fixes

| Symptom | First check |
|---|---|
| `devkitARM and devkitPro general-tools are required` | `source work/offline/devkitpro/devkitarm.sh` in the current shell |
| No `atari_start`/`atari_stop` lines; globals zero or `0x20202020` | Offsets are full addresses or stale; re-run `nm`, mask `& 0x7FFF`, check PC/clk gate |
| Before/after capture differs | State not synchronized, or renderer cadence differs; compare within one mode and re-check input timing |
| `load_failures>0` or wrong plugin SHA on SD | Rebuild image from the exact `prototype.gba`; verify `mtype ... ::SYSTEM/PLUG/a26.gba` hash |
| Six-profile gate reports missing runner/control input | Build the runner targets; provide licensed control inputs; do not substitute debug ROM for qualification |
| Wrong card registers after switching board | Wrong kernel/board pair; `make clean`, rebuild SuperFW for `chis`/`sd`/`lite`, verify `SUPERCHIS_IO` / `SUPERCARD_FLASH_ADDRPERM` / `SUPERCARD_LITE_IO` |

## Shared six-profile exFAT result

The 2026-12-18 run of `scripts/verify-six-profile-image.sh` used the default 8.5.0 kernels (SuperFW Build 2269) and restored one 4 GiB exFAT image (`1410f36c…`) before each of six 3,200-frame checks: all six passed with zero SD failures and clean filesystem checks (EZ lanes DE/OMEGA/BLUE and SuperCard SD/Lite/Chis; details in `harnesses/cards.json`). The 2026-12-03 run used the previous 8.4.3 kernels (SuperFW Build 1096) and restored one 4 GiB exFAT image for each of six 3,200-frame checks. All six passed the storage/model gate with zero SD failures and clean filesystem checks. The image included Atari/Flappy and PocketNES/Snail Maze. The three EZ captures matched one another; this run alone does not establish per-title handoff. See `harnesses/cards.json` for hashes and the historical 8.4.2 results. Physical cards/handoff `UNVERIFIED`.

## mGBA test-suite qualification

`scripts/test-mgba-suite.sh` builds the pinned mgba-emu/suite ROM (source vendored under `vendor/offline/sources/`, built offline with the vendored devkitARM/libgba) and runs it against our pinned mGBA 0.11.0 through `mgba-suite-runner`, which drives the interactive menu and parses the debug-console `BEGIN`/`END: pass/total` results. Known failures are recorded in `harnesses/mgba-suite-baseline.json`: mGBA is not cycle-accurate, so the timing, timer, multiply-long, SIO and misc-edge suites fail against hardware expectations, and the Video suite does not start under the driver. The gate fails only when a suite drops below the baseline; improvements are allowed. This qualifies the emulator, not our plugins or card models.

## Atari handoff gate (all six profiles)

`scripts/verify-atari-handoff.py` closes the six-profile gate's documented limitation that a storage pass alone does not prove the intended guest started. For each of the six profiles it builds a fresh 64 MiB FAT32 image with the exact plugin and ROM (hashes verified through `mtype`), replays the documented menu sequence for 2,600 frames, and requires lane-specific handoff evidence: at least 100 samples inside the linked Atari CPU `mainloop` after the launch window in the EZ per-frame PC trace, or at least ten cartridge-range 6502 PCs with advancing `clk` and TV counters on SuperCard. Before advancing either counter, the SuperCard observer requires an instruction length of 2–8 clocks and a TV counter no greater than the CPU clock. This rejects kernel data at the same addresses before plugin initialization. Both observers use the matching ELF. The SuperCard handoff script passes `POGO_ATARI_LOOP_START` and `POGO_ATARI_LOOP_END` as full addresses so the runner also samples while the GBA PC is inside `mainloop` (end exclusive). Without those bounds the runner samples only while executing from cartridge ROM. Storage failures fail the lane. The script uses the function address and size from `arm-none-eabi-nm -S` on the matching ELF and rejects missing, empty or out-of-IWRAM ranges. Earlier results counted a fixed high IWRAM range and are not directly comparable. Software models only; physical cards `UNVERIFIED`.

## EZ-FLASH source boundary

Pinned EZ kernels share an SD transaction shape: command halfwords at `0x09FE0000`/`0x08000000`/`0x08020000`/`0x08040000`, address/count at `0x09600000`/`0x09620000`/`0x09640000`, completion `0x09FC0000`, data/control `0x09E00000`/`0x09400000`. FatFs chunks ≤4 sectors through the 2 KiB aperture. DE/OMEGA share page write; BLUE adds OS/game mode + flash preparation. Tools:
- `ezflash_sd_model` validates the unlock order, sector/count → raw image, staged write.
- `ezflash_mgba_sd` synthetic mGBA bus path (configurable ready status, no card latency).
- `ezflash-mgba-trace-smoke` passive callback trace: delegates every callback, checks channel-3 DMA into/out of `0x09E00000`, scheduling/wait fields, detach restoration. Not an EZ card.
- `ezflash-sd-model-test` multi-sector/byte-order/write-commit/image bounds; `ezflash-mgba-sd-smoke` transcripts via bus callbacks plus ARM LDM/STM and ROM-page remap.
- `ezflash-mgba-runner` runs matching DE/OMEGA/BLUE kernels with separate FAT images. 300-frame baselines: DE/BLUE 154 sectors read/30 written; OMEGA 100/30; zero failures, same initial menu framebuffer. Earlier PocketNES/Snail Maze scenario in `../docs/provenance/pocketnes-control.md`; current shared-image run ends in save-error dialog, but a separate 2,600-frame Atari + `flappy.a26` scenario reaches plugin/ROM handoff on all three lanes in the software model (`../docs/provenance/atari-firmware-lane-verification.md`). Physical handoff `UNVERIFIED`.

Synthetic response = status zero, no latency. PSRAM/SD blocks and S71 NOR commands are modeled separately; at the source-observed `0x0200` ROM-page commit, PSRAM is mirrored into `GBAMemory.rom` because mGBA instruction fetches bypass wrapped callbacks (host adaptation, not physical wiring). Env: `POGO_EZ_TRACE_PC=1`, `POGO_EZ_TRACE_EWRAM=<aligned>`, `POGO_EZ_TRACE_REGS=1`. Physical PSRAM/NOR/card behavior, timing, shell return, reliable handoff `UNVERIFIED`. Source details: `../docs/provenance/ezflash-source-audit.md`.

## SuperCard source boundary

SuperFW Build769: `rom_boot.S`, `src/supercard_driver.c`, `src/loader.c`, `src/supercard_io.S`; board mode `0x09FFFFFE` (bit0 SDRAM vs firmware/flash, bit1 SD, bit2 SDRAM write). Boot stub copies 1 KiB from `0x08000000` to IWRAM; loader stages plugin/game at `0x08000000` and launches in SDRAM mode. Runner switches CPU cartridge fetches between kernel ROM and model SDRAM. SD I/O is board-specific:
- **Lite** `SUPERCARD_LITE_IO`: 32-bit stream port `0x09200000`.
- **Chis** `SUPERCHIS_IO`: shared `0x09200000` reads, serial writes `0x09000000`/`0x0B000000`; Build769 programs eight NOR map entries (three-write sequence), SRAM bank via mode bit3. Published [SuperChis CPLD](https://github.com/ChisBread/SuperChis/blob/e2b85b1533cf45d50ef1c5fafafefff200fca480/superchis.vhd) describes four writes/different SRAM path → board revision equivalence `UNVERIFIED`; runner tests the Build769 transcript only (no NOR reads/SRAM banks). See `../docs/provenance/superchis-source-audit.md`.
- **SD** `SUPERCARD_FLASH_ADDRPERM`: sector reads `0x09100000`/`0x0B100000`, writes `0x09000000`/`0x0B000000`; LDM packing takes upper halfwords from every other transfer (520 port reads/sector). Selected-ROM run reaches `pl_normal` `0x080062A2`.

Source-derived traces: Lite/Chis read 3,900 data-port values per 30 CMD18 reads (130/sector: 512 bytes + 8-byte checksum); SD uses the alternate stream. 2,000-frame runs: SD had one block read, FNV64 `30C994B7E348742D`; Lite/Chis 60 blocks/3,900 reads, FNV64 `357015EFA2DF90AB`; EWRAM execution began frame 47 on all. Fresh 64 MiB FAT32 image SHAs: SD `1b5af972…`, Lite `af0ee598…`, Chis `61545f1e…`; plugin `cc868252…`, ROM `ad7bc56f…`. Fixed-total-frame captures are not synchronized game-state comparisons. Host tests cover SD windows/lane packing, serial writes, Chis NOR-map transcript. Chis NOR/SRAM, physical SD timing/mapping, GBA performance, Atari correctness `UNVERIFIED`.

PocketNES control (separate FAT32 images, identical taps `600:0x1,1200:0x1,1800:0x80,1900:0x1`): all three profiles reached cartridge code, frame-2200 splash captures FNV64 `C8F4325206720D24` / PPM `8595aa48…`, 1,432 blocks read/13 written, zero failures. 3,000-frame runs with `2350:0x8,2450:0x1` created `SYSTEM/SAVER/snailmaze.sav` (131,072 B, SHA `b5a41c37…`) and returned to kernel EWRAM (PPM `5bb42bf2…`); Snail Maze title/game not confirmed. Save semantics/power-cycle persistence `UNVERIFIED`; see `../docs/provenance/supercard-pocketnes-control.md`.

## Reuse DSSMM fixtures and runner (prebuilt kernels)

EZ 300-frame model checks use the bundled release kernels by default (no DSSMM tag checkouts/builds required):

```sh
source work/offline/devkitpro/devkitarm.sh
bash scripts/verify-ezflash-mgba.sh
```

Use `EZFLASH_SOURCE_BUILD=1` for the pinned source-build lane and native launch fixtures. Those fixtures exercise launch UI/path/metadata code with mocked save/FAT/patch/card boot. SuperFW native menu/renderer tests in `harnesses/third_party/dssmm/` also skip physical SD/NOR/SDRAM init. DSSMM fixtures need devkitARM (see `WORKSPACE.md`). Keep generated binaries and images ignored.

`supercard-mgba-runner <kernel.fw|kernel.gba> [frames [sd-image [capture.ppm [key-events]]]]` — key events `frame:mask` taps or `first-last:mask` holds (A `0x1`, B `0x2`, Up `0x40`, Down `0x80`); board via `POGO_SUPERCARD_BOARD=lite|sd|chis` (default `lite`). Both runners also accept beam-edge changes `frame.line:mask` (VCOUNT 0-227, e.g. `1800.120:0x1,1800.140:0x0` presses at line 120 and releases at 140); the last line event at or before the current beam position wins, so a later event can release earlier keys. `POGO_TRACE_KEYS=1` prints every applied change as `key_change frame=... vcount=... keys=...`. `GBA_BIOS=<path>` runs with a real 16 KiB GBA BIOS instead of mGBA's HLE BIOS (user-supplied only: the image is copyrighted and must never be committed; invalid or wrong-size files are rejected). A BIOS for local testing can be obtained from <https://archive.org/download/gba_bios> and kept under ignored `work/`. Verified with the official BIOS: both runners boot the kernels with zero storage failures. Without it behavior is unchanged (`UNVERIFIED` for physical hardware either way). `POGO_EXPECT_WAITCNT=<value>` fails the run if the final WAITCNT register differs, and `POGO_WAITCNT_PROBE=<v1,v2,...>` prints mGBA's modeled ROM wait states for each value (e.g. WS0=1 gives 3 cycles vs the 4-cycle default). These document mGBA's software timing model, not physical ARM7 timing. Use a fresh image per profile (`scripts/make-sd-image.sh work/2600gba-sd-<board>.img 64`), and pass the matching SuperFW firmware as the first argument (e.g. `vendor/offline/kernels/superfw-chis-v8.5.0-superfw.fw`). ARM block transfers go through `loadMultiple`/`storeMultiple` — hooks must preserve upstream behavior; `struct mCore` needs inherited `$<TARGET_PROPERTY:mgba,COMPILE_DEFINITIONS>`.

**SD protocol validation (SuperCard runner):** the model checks each decoded command's CRC7 byte and tracks ACMD41/ACMD23 sent without CMD55; the summary prints `command_crc_errors=` and `acmd_without_cmd55=`. `POGO_SD_STRICT=1` makes a bad-CRC command be ignored like a real card (and fails the run if any occurred); default mode records without rejecting so synthetic fixtures with placeholder CRCs keep working. The 8.5.0 Chis kernel passes strict mode with 2,107 commands and zero errors, capture-identical to the normal run.

**SD fault injection (both runners, adapted from the DSSMM boot-harness fault vocabulary):** `POGO_SD_FAULT=nocard|timeout|corrupt|periodic:N` injects card faults into the model — `nocard` (card never ready), `timeout` (ready but data tokens never arrive), `corrupt` (bytes flipped in every data block), `periodic:N` (every Nth data transfer fails). Default unset = no faults, bit-identical behavior. The active mode/param is appended to the runner summary line as `sd_fault=<mode>/<param>` (mode numbering in `harnesses/include/supercard_model.h`). Kernel-mediated launches usually fail at the kernel level under `nocard`/`corrupt` (the kernel itself needs SD), so these modes are most useful for plugin resilience (e.g. gbavid streaming degradation under `periodic:`) and for proving gates catch dead cards; fault runs are diagnostics, not qualification evidence.

**Hardware fault injection (both runners, default off):** the DSSMM boot harnesses drive RTC/key/SRAM/NOR/SPI faults through guest-side bridges that plugins cannot use, so the equivalents live in the runner/model layer. All options are unset by default and leave the emulated state and framebuffer hashes bit-identical:

- `POGO_RTC_FAULT=valid|zero|garbage|timeout|drift[:N]` — `valid` returns a fixed 2026-12-08 10:47:23 clock, `zero`/`garbage` return zero/0xFF BCD fields, `timeout` leaves alternating commands unanswered (a retrying guest can recover), and `drift[:N]` advances N seconds (default 1) per read. Installs the GPIO RTC device only when a mode is selected (`harnesses/src/pogo_hw_faults_mgba.c`).
- `POGO_KEY_FAULT=stuck|held:<list>|bounce:<list>[:N]|drop` — `<list>` is `A`, `B`, `Select`, `Start`, `Right`, `Left`, `Up`, `Down`, `R`, `L` joined by `+`, or a hex mask (`0x3FF`). `stuck`/`held` force the mask every frame, `bounce` toggles it every N frames (default 3), and `drop` ignores scripted key events. The fault overlays the runner's normal replay mask.
- `POGO_SRAM_FAULT=corrupt|zero|garbage|readonly|powerloss[:N]` — corrupts the GBA save store with deterministic byte flips, zero-fills it, fills it with deterministic pseudo-random bytes, snapshots the boot/seed contents and restores them at each frame boundary so writes never persist, or freezes the save at the first frame boundary at or after `N` (default 0, simulated power loss: writes before the cut persist, later writes are lost). Applied after `POGO_SRAM_SEED`. `POGO_SAVE_OUT=<path>` writes the final save image after the run, e.g. to inspect what survived a power loss.
- `POGO_NOR_FAULT=corrupt|write-fail|erase-fail[:s71|:s98|:both]` (EZ runner) — `corrupt` leaves a bit wrong after a successful program/erase, `write-fail` reports a successful program that stores nothing, and `erase-fail` reports a successful erase that keeps old data. Default target is both NOR models; use `:s71` or `:s98` to isolate the metadata or game NOR.
- `POGO_EZ_STATUS_FAULT=busy[:N]` (EZ runner) — each new command reports the kernel's `0xEEE1` "no response yet" status for N polls (default 16), the register-level analogue of the boot harness SPI busy flag.

The selected modes are appended to the runner summary as `rtc_fault=`, `key_fault=<mode>/<mask>`, `sram_fault=`, `nor_fault=`, and `ez_status_fault=<mode>/<param>`. The RTC hooks live in the pinned mGBA GPIO/RTC code; `scripts/setup-offline-workspace.py` applies the tracked `harnesses/patches/mgba-rtc-fault-hooks.patch` after extracting the snapshot (stock mGBA builds are unaffected). These are diagnostic fault models; they do not represent physical card, RTC, or flash timing, and passes/failures under them are not qualification evidence. Host coverage: `pogo-hw-faults-test` (parse/RTC/key/SRAM helpers), `ezflash-sd-model-test` (busy status), and `ezflash-nor-model-test` (corrupt/write-fail/erase-fail).

## Atari diagnostics (read-only mGBA observations)

`POGO_TRACE_ATARI_GLOBALS=1` reads plugin IWRAM clocks/PC/TIA counter/beam/pacing after frames; `POGO_TRACE_ATARI_INTERVAL=60` throttles output. Offsets come from the current `prototype.elf` — recheck after relink; overrides: `POGO_ATARI_PC_OFFSET`, `_CLK_OFFSET`, `_CLKCOUNT_OFFSET`, `_TV_COUNTER_OFFSET`, `_EBEAMY_OFFSET`, `_HBEAM_OFFSET`, `_VBEAM_OFFSET`, `_PACE_OFFSET` plus RAM/TIA/CPU register offsets. `POGO_STOP_ATARI_TV_COUNTER=N` enables precise cycle windows (start/stop gated optionally by `POGO_STOP_ATARI_CPU_PC`/`_CLK`, `POGO_START_ATARI_TV_COUNTER`/`_CPU_PC`/`_CLK`); requires cartridge-range PC and plausible clock. `POGO_TRACE_ATARI_START=1` prints first start candidate; `POGO_TRACE_ATARI_STATE=1` prints hashes of RAM/TIA/RIOT/pixel-cache/VRAM and the CPU registers. `POGO_TRACE_ATARI_TIA_REGISTERS=1` prints the 45-byte TIA write-register shadow at precise edges. Runner reports lowest sampled IWRAM SP (once per frame, not worst-case) and WAITCNT. `POGO_PROFILE_GUEST_PC=1` uses `mCore::step`, samples guest PCs every 32 instructions in-window, and prints the top 24 for attribution (raise with `POGO_PROFILE_GUEST_TOP=N`, up to 4096; each line also prints its `share=` of total samples). Add `POGO_PROFILE_GUEST_PAGES=1` to bucket those samples by 256-byte page. `POGO_PROFILE_GUEST_PAIRS=1` (with `POGO_ATARI_ROM_OFFSET` from the plugin's cart-window symbol, e.g. `theRom`) counts consecutive guest opcode transitions while stepping and prints the top pairs as `guest_opcode_pair` (limit via `POGO_PROFILE_GUEST_TOP`). Stepping also samples the performance gate after every GBA instruction; combine it with explicit Atari PC and clock constraints when the default `mCore::runLoop` samples different Atari phases. Still require matching sampled state and output. `gba_cycles` measures emulated cycles rather than host runtime. Symbolic addresses: `arm-none-eabi-addr2line`. In the published `0.2.4` ELF, `pace_frame` has no symbol; the default pace offset and `rendered_calls=0` are not evidence that raster rendering was skipped. None of this measures physical ARM7 time; baselines: `../docs/provenance/atari-performance-baseline.md`.

The RIOT overrides are the full EWRAM addresses `POGO_ATARI_RIOT_READ_ADDR` and `POGO_ATARI_RIOT_WRITE_ADDR`, unlike the 15-bit IWRAM offsets. An absent or invalid address yields an unavailable hash (`0000000000000000`).
Use `POGO_STEP_ATARI_GATE=1` for per-instruction gating without the PC profile. `POGO_PROFILE_GUEST_PC=1` still enables both stepping and profiling.

`POGO_CAPTURE_AUDIO=work/audio.wav` streams mGBA PCM with rate/peak/RMS; `supercard-mgba-runner` and `ezflash-mgba-runner` share this path. `POGO_CAPTURE_AUDIO` alone does not require nonzero audio. `POGO_REQUIRE_AUDIO_ACTIVE=1` rejects a run unless mGBA sound is enabled and a GBA sound route is configured; `POGO_REQUIRE_NONSILENT_AUDIO=1` rejects zero peak/RMS output. The two checks are independent; nonzero samples prove only that mGBA rendered output from its sound paths, not sync, TIA fidelity, or physical audio. `audio_active`, `non_silent`, `audio_verification`, and the full `audio_state` diagnostics are printed. `2600gba` defaults to PSG; select alternatives with `A26_MATRIX_AUDIO_MODES` on `scripts/run-atari-performance-matrix.sh` or set `app_data.audio` in a test build. `POGO_TRACE_ATARI_INDEXED_VIDEO=1` (Mode 4 builds only) compares 38,400 VRAM indices with the EWRAM pixel cache and decoded scanout RGB; scanout can precede final VRAM writes at the state gate, so it is a diagnostic, not parity proof (`../docs/provenance/stellads-architecture-audit.md`). See `../docs/provenance/tia-audio.md`.
