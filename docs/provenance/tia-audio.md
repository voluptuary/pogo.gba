# TIA audio and GBA Direct Sound evidence

**Updated:** 2026-12-05 UTC
**Status:** PSG is the production default. mGBA captures verify sustain, mute, and several TIA tone periods. Game-audio fidelity, synchronization, continuous PCM playback, and physical audibility remain `UNVERIFIED`.

## Register setup correction

The first `POGO_CAPTURE_AUDIO` run contained only zero-valued PCM. At the end of that run, mGBA reported `SOUNDCNT_H=0` and `SOUNDCNT_X=0`: the plugin had written `0x0B0C` to `SOUNDCNT_L` instead of routing Direct Sound FIFO A in `SOUNDCNT_H` and enabling the sound master in `SOUNDCNT_X`.

The current code disables DMA1/timer 0 before setup, enables the sound master (`SOUNDCNT_X=0x0080`), writes `SOUNDCNT_H=0x0B0C` (FIFO A route/volume and timer selection), configures DMA1 to FIFO A with control `0xB640`, and starts timer 0. The existing display pacing code later sets timer 0 to reload `0xFC00` (period 1,024 GBA cycles, approximately 16.4 kHz). The source buffer produces 272 samples on 14 of every 15 display callbacks and 288 on the fifteenth, averaging 273.07 samples per callback, close to the NTSC Atari frame rate at that timer setting.

This configuration change establishes only that the register path is no longer disabled. A 16-bit nonzero PCM capture is not evidence that the samples encode a faithful TIA waveform.

## mGBA capture

The runner supports streaming its audio buffer to a WAV file with `POGO_CAPTURE_AUDIO=work/emulation-baseline/audio-stream.wav`. Both `supercard-mgba-runner` and `ezflash-mgba-runner` share the capture implementation. The capture used the shared exFAT Chis scenario, stopped after Atari TV counter 41, and used plugin SHA-256 `ab91d38db0ad10c6c93ebdf930018815e93559d088a8a8679eef729c103d4964`.

Observed WAV properties:

- 1,639,372 stereo sample frames at 32,768 Hz, 16-bit PCM; duration 50.0297 seconds.
- Peak absolute sample value 24,576; aggregate mean-square value 12,107,801 (runner diagnostic).
- One-second blocks through approximately second 37 were silent; nonzero PCM appeared around seconds 38–49. This is not gap-free audio.
- Final mGBA state: sound master enabled, `SOUNDCNT_H=0x030C`, timer 0 reload `0xFC00`, timer control `0x0080`, DMA1 control `0xB640`. Its next DMA source address remained inside the allocated EWRAM buffers in this run.
- Atari stop-boundary trace: TV counter 41, `clk=799816`, about 0.67 seconds of Atari color-clock time. mGBA's WAV timeline covered about 50 seconds.

The large timeline mismatch and long silent prefix show that this run does not have synchronized or continuous sound. The plugin's display/audio refill callbacks advance only when Atari emulation reaches display boundaries; while the emulator runs far below real time, GBA timer/DMA continue on the GBA timeline between those callbacks. The current ping-pong buffers therefore do not solve underrun or clock drift. Correctness needs a redesigned producer/consumer schedule tied to emulated Atari time, with repeatable before/after video and audio measurements.

## Audio preflight and activity checks

`POGO_CAPTURE_AUDIO` only requests capture; it does not assert non-silent output. `POGO_REQUIRE_AUDIO_ACTIVE=1` rejects a run when mGBA sound or a GBA sound route is disabled. `POGO_REQUIRE_NONSILENT_AUDIO=1` independently rejects zero peak/RMS PCM. `audio_active` means the GBA audio path is enabled; `non_silent` means captured samples have nonzero peak and energy. Neither flag proves synchronized or faithful TIA output.

The `a26` production default is `app_data.audio=A26_AUDIO_PSG`. `scripts/run-atari-performance-matrix.sh` toggles a temporary source copy with `A26_MATRIX_AUDIO_MODES=OFF,PSG,PCM`, runs audio preflight before renderer cells, emits WAVs, and does not skip preflight when `ONLY` is set. PSG/PCM preflight requires `audio_active=1`; `non_silent=0` remains visible. `A26_MATRIX_AUDIO_REQUIRE_NONSILENT=1` rejects silent PSG/PCM preflight output. A silent OFF run is expected. On the bundled Flappy TV10→41 synchronized gate, PSG can have `audio_active=1` with `peak=0 rms_squared=0`; use a workload with known game audio or require non-silent output only when the selected window contains it.

## PCM and PSG corrections

The GBA Direct Sound FIFO consumes signed 8-bit samples. The PCM encoder previously added 128 to an unsigned amplitude, so its nominal silence byte was interpreted as `-128`. The encoder now recenters each TIA channel around its volume midpoint before signed conversion. In matched 5,000-frame private-gameplay captures, per-channel mean moved from `-3041` to `+468`, RMS² fell from `101,612,233` to `15,371,949`, and peak remained `24,576`. This removes the DC-biased silence observed in the old encoding; it does not resolve callback/FIFO timing or prove faithful TIA audio.

The PSG path had two register mistakes: the second tone's volume/control writes targeted unused `0x0400006A` rather than Sound 2 control at `0x04000068`, and setup left the PSG master at its 25% default. The path now writes the correct Sound 2 register, routes Sound 1/2 to both sides at full left/right volume, and selects 50% PSG master volume (`SOUNDCNT_H=0x0001`). A matched mGBA capture with the same game inputs showed exactly 2× RMS amplitude during the gameplay window (from `129.05` to `258.09`); full-run RMS is diluted by startup/menu audio recorded before PSG is enabled. These are software-model diagnostics only; physical GBA audio and speaker loudness remain `UNVERIFIED`.

## Owner report after 0.2.4

The owner reports persistent ticking in PCM mode despite the signed-sample correction, and prefers the improved PSG volume. The correction addressed the PCM DC bias seen in mGBA captures, not the reported ticking; its cause remains unresolved. Release `0.2.7` cycles `Audio: Off → PSG → PCM`, keeping Off as the initial setting and making PSG the first enabled choice.

## PSG trigger-order correction (2026-12-02)

`tia_audio_psg_apply()` previously triggered Sound 1/2 before writing the current envelope volume. When a channel was silent, mGBA's GBA-audio model evaluated the trigger with the old zero-volume envelope and left the channel disabled; the subsequent volume write did not retrigger it. An isolated test-only build wrote one synthetic TIA tone (`AUDC0=4`, `AUDF0=10`, `AUDV0=15`) and ignored later TIA sound writes to isolate the start sequence. With the published write order, the captured WAV was silent (`peak=0`, `rms_squared=0`) and the PSG channel-status bit stayed off. Writing the envelope first and the frequency/trigger second produced a nonzero WAV (`peak=5760`, `rms_squared=12567145`). This supports reordering the two GBA register writes in `2600gba/tia_audio.c`; it is a synthetic mGBA diagnostic, not proof of game-audio fidelity or hardware output.

Three repeated private-game A/B replays with the same inputs and frame count produced identical final video output. Across the full capture, WAV mean-square energy increased from `51,364` with the published write order to `1,841,553` with envelope-before-trigger (about 36×); in the 39–49 second gameplay interval it increased from `275,117` to `9,863,800` (also about 36×). These are private-ROM mGBA diagnostics, not evidence of physical hardware output or complete TIA audio fidelity. A targeted Normal/PSG performance comparison was rejected because start clock and TIA write-state hashes differed, so no performance gain is claimed. PCM ticking remains unresolved, and physical GBA audio remains `UNVERIFIED`.

The PCM producer runs from `tv_display()` and fills samples for elapsed Atari CPU clocks, while the GBA timer consumes at a fixed 16,384 samples/second. On the measured mGBA TV10→41 gate, 31 display callbacks took about 3.49 modeled seconds and spanned 637,275 Atari CPU clocks: approximately 8,751 samples supplied versus 57,237 timer samples consumed (15.3% supply/demand). A private gameplay WAV also has long silent blocks between active bursts. This supports FIFO starvation as a plausible explanation for ticking when emulation cannot keep up, but is not physical-GBA proof or confirmation of the audible waveform's cause. A larger finite buffer would only postpone sustained starvation; changing the timer rate would time-stretch audio. No speculative PCM scheduling change is accepted yet.

The ROM and all captures used for troubleshooting remain private under ignored `work/`; none is included in `test-roms/` or public artifacts.

## Limits and next work

- The capture is from mGBA's software GBA model and does not prove physical GBA output, card behavior, audible speaker/headphone output, or hardware timing.
- The current TIA generator samples tone state at buffer-fill time; it does not timestamp individual TIA register writes against the Atari color clock. Sound mode/LFSR fidelity and anti-aliasing are not established.
- The PCM's long silence and later nonzero section make the overall capture a failed continuity check despite its nonzero peak.
- Next, investigate PCM ticking and PSG timing/fidelity, including callback cadence and FIFO consumption against Atari color clocks. Preserve sample timing when rendered frames are skipped or delayed; physical GBA audio remains `UNVERIFIED`.

## Sustained PSG notes (2026-12-05)

The old square-channel trigger enabled GBA length counting. A game that set a nonzero TIA volume once could lose its note after about a quarter of a GBA-model second. The PSG mapping now leaves length counting off, skips duplicate voice settings, and writes pitch-only changes without a trigger. Pitch values use a compile-time table with the same mapping for all 64 combinations of frequency and divider class. Off and PCM still use their separate paths.

A synthetic 4 KiB cartridge sets `AUDC0=4`, `AUDF0=10`, and `AUDV0=15` once, then leaves them set. On Chis Build 1096, two 3,000-frame replays used the same launch inputs and recorded 32,768 Hz stereo WAVs. Both peaked at 5,760. The old build had six nonzero 50 ms blocks; with sustain enabled, all 339 complete blocks from first output to the end of the capture were nonzero. A second synthetic phrase changed only `AUDF0` (10 → 21), then cleared `AUDV0`. The steady sections measured approximately 2,910 and 1,440 rising zero crossings per second, respectively, followed by silence. A menu replay started the production build in Off, selected PSG and resumed the held note, then cycled back to Off; the final sound master was disabled. This isolates a GBA-model cutoff; the PSG still approximates TIA tones with square waves, and synchronization and physical audibility are `UNVERIFIED`.

The tone cartridge can be regenerated locally for this check:

```sh
mkdir -p work/synth
python3 - <<'PY'
from pathlib import Path

rom = bytearray(4096)
code = bytes.fromhex(
    'a9048515 a90a8517 a90f8519 '  # Set control, frequency, volume once.
    'a9028500 a9008500 a9028501 a9008501 8502 4c0cf0'
)
rom[:len(code)] = code
rom[-4:] = bytes.fromhex('00f0 00f0')
Path('work/synth/tone4.a26').write_bytes(rom)
PY
```

Stage this ROM as `flappy.a26` using `PLUGIN_ROM` and `PLUGIN_ROM_NAME` with `scripts/make-sd-image.sh` and a fresh 64 MiB FAT32 image. For the sustain A/B, use PSG-default test builds and the existing Chis runner with `600:0x1,1200:0x1,1800:0x80,1900:0x1`, `POGO_CAPTURE_AUDIO` and `POGO_REQUIRE_NONSILENT_AUDIO=1`. Compare the consecutive nonzero blocks after launch; a peak over the whole run alone would miss the cutoff.

## PSG pure-tone pitch and mute

In the pinned [StellaDS TIA sound model](https://github.com/wavemotion-dave/StellaDS/blob/50dbad2f068364f6c3892f379ac4212803784607/arm9/source/emucore/TIASound.cpp), pure modes (`AUDC` 4, 5, 12 and 13) toggle at the divider rate. A full square-wave period takes two toggles. The PSG mapping now uses `31400 / (2 × (AUDF + 1))` Hz, further divided by three for modes 12 and 13, rounded to a representable GBA period. The other TIA modes retain their existing approximation.

The same two-note fixture used above changed from about 2,913/1,440 Hz to 1,425/712 Hz in the mGBA WAV. With the pitch change alone, one mute phase left the model holding a constant sample (5,760) even with the channel status bit cleared. Muting now also disconnects that channel from both sides of the PSG mixer. The tail of the capture was zero after the mute. A two-voice replay then verified a mixed signal, the second voice alone (475 Hz), zero output after both voices muted, and the first voice restarting. Physical pitch, TIA noise fidelity and synchronization remain `UNVERIFIED`.

## Repeated PSG register writes

Games commonly rewrite the same `AUDC`/`AUDF`/`AUDV` value every frame. The card-visible write dispatcher now keeps a six-byte shadow of the audio register writes and, in PSG mode only, skips the call when the new byte equals the shadow. Off and PCM call the unchanged register routine directly. A reset clears the shadow with the tone registers, so a value reused across a reset is not mistaken for a duplicate.

A synthetic cartridge rewrites `AUDC0`, `AUDF0` and `AUDV0` repeatedly in a tight loop. With synchronized start/stop checkpoints, matched guest and video state, and nonzero WAV output, the build before the change used 24,040,159 mGBA cycles and the new build used 18,907,055 (21.35% fewer) on that workload. A second fixture that changes the register values every iteration measured 26,831,368 → 27,532,712 cycles (2.61% more), because no write can be skipped and the shadow check is extra work. The gain therefore depends on redundant writes; a general game benefit is `UNVERIFIED`. Off/PCM runs of the repeated-write fixture also measured about 0.7% more cycles, a write-heavy synthetic case that is not representative of normal frame-rate audio updates.

## PSG constant output and divide-31/93 tones

The steady-state pulse output in [Stella 7.0's TIA audio model](https://github.com/stella-emu/stella/blob/7.0/src/emucore/tia/AudioChannel.cxx)
is constant for `AUDC` 0/B and repeats after 31/31/93 divider ticks
for 6/A/E, respectively. The GBA PSG now suppresses constant-output
square tones and rounds those three periods to the closest square-channel
register value. The square still approximates duty cycle and clamps tones
below its approximately 64 Hz floor. Volume-register samples in constant
modes, TIA noise and playback synchronization remain open.

For the pitch check, change bytes 1 (`AUDC0`) and 5 (`AUDF0`) of the tone
cartridge above; leave `AUDV0=15`. Run the same Chis replay for 2,400 GBA
frames and count rising zero crossings in the final second of the WAV.
The packaged build measured:

| `AUDC0` | `AUDF0` | Result in mGBA |
|---:|---:|:---|
| `0`, `B` | 1 | Zero peak in both captures |
| `4` | 10 | 1,425 Hz, matching `0.3.6` |
| `6`, `A` | 1 | 506 Hz in both captures |
| `E` | 1 | 169 Hz |
| `E` | 31 | 64 Hz (clamped) |

On the same pure-tone fixture, opening the plugin menu twice produced
silent WAV windows. Resuming and then restarting restored the held note.

The write dispatcher now skips byte-identical writes in all three audio
modes. The audio handler decodes the contiguous register offset and
looks up the PSG pitch class. Against shipped `0.3.6`, the isolated audio
change reduced the repeated-write fixture from 18,907,055 to 18,746,351
mGBA cycles (0.85%) and the changing-value fixture from 27,532,712 to
27,111,980 (1.53%), with three matching guest/video replays and nonzero
PSG WAVs in each case. These are synthetic workloads. Logs:
`work/perf/dec05-deep-audio/` and `work/perf/dec05-deep-release/tones/`.

## PSG native noise channel (AUDC 8 and 9)

TIA mode 8 is the 9-bit polynomial noise source and mode 9 outputs the
31-step polynomial directly. The GBA has one native noise channel
(Sound 4, registers `0x04000078`/`0x0400007C`, divider ratio in the low
nibble, clock shift in the high nibble, long/short LFSR select in bit 8).
The PSG path routes modes 8 and 9 to that channel at the closest
available divider rate per `AUDF` value, disconnecting the displaced
square voice. The GBA polynomial differs from the TIA sequences, so this
is a timbre approximation, not sequence-identical noise.

Only one native noise channel exists. Mode 8 has priority over mode 9;
a displaced voice keeps its square approximation until the channel is
free or it outranks the owner's mode. When the owner leaves modes 8/9
or mutes, the other voice claims the channel. Host simulations of the
routing state machine with stubbed GBA registers verified claim,
fallback, release, transfer and mode-8-over-mode-9 stealing sequences.
In mGBA, single-voice fixtures changed from 94.5–94.8% of AC energy in
the top ten spectral bins with the square approximation to 3.4–3.6%
(mode 8) and 3.6%/9.1% (mode 9 at `AUDF` 5/20) with native noise at the
same AC RMS — i.e. broadband noise instead of a pitched tone. A
dual-voice fixture (both voices mode 8, then voice 0 muted) produced
continuous nonzero audio with the noise channel routed and the displaced
square voice correctly connected/disconnected in the final register
state. Logs: `work/perf/dec05-deep-noise/`,
`work/perf/dec05-deep-rel9/` and `work/perf/dec05-deep-mode9/`.
Physical GBA noise timbre and level remain `UNVERIFIED`.

The PCM mixer (`tia_audio_refill` and `channel_mix`) now runs from IWRAM.
Direct A/B on the Normal/PCM/scaling-On gate: 36,314,121 → 36,283,195
mGBA cycles (0.085% fewer) with identical state/video/capture. PCM
ticking and synchronization remain open (see above).

## Reproduction

Build the plugin and runner using `WORKSPACE.md`, create the shared image, and run the Chis profile with the environment expected by `scripts/verify-six-profile-image.sh`. Set `POGO_CAPTURE_AUDIO=work/audio.wav`; use `POGO_TRACE_ATARI_GLOBALS=1` and `POGO_STOP_ATARI_TV_COUNTER=41` for the stop-boundary trace. Keep WAVs and other generated captures under ignored `work/`.

## Host invariants and regression fingerprint (2026-12-19)

`tests/tia_audio_test.c` now also checks mixer linearity (the two-channel output equals the sum of each channel rendered alone), volume bounds, silence at zero volume, determinism, and a golden FNV-1a fingerprint over 256 pseudo-random AUDC/AUDF/AUDV writes (`0x80946ED1EEF5813E`). The fingerprint is a regression guard across all register paths, not an independent hardware oracle: it was produced by the current generator, so an intended audio change must regenerate it deliberately. TIA frequency/volume accuracy against a primary reference remains `UNVERIFIED`.
