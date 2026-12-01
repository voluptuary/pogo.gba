# TIA audio and GBA Direct Sound evidence

**Updated:** 2026-12-01 UTC
**Status:** Non-silent mGBA output observed; TIA fidelity, gap-free playback, game-clock synchronization, and physical audibility are `UNVERIFIED`.

## Register setup correction

The first `A26_CAPTURE_AUDIO` run contained only zero-valued PCM. At the end of that run, mGBA reported `SOUNDCNT_H=0` and `SOUNDCNT_X=0`: the plugin had written `0x0B0C` to `SOUNDCNT_L` instead of routing Direct Sound FIFO A in `SOUNDCNT_H` and enabling the sound master in `SOUNDCNT_X`.

The current code disables DMA1/timer 0 before setup, enables the sound master (`SOUNDCNT_X=0x0080`), writes `SOUNDCNT_H=0x0B0C` (FIFO A route/volume and timer selection), configures DMA1 to FIFO A with control `0xB640`, and starts timer 0. The existing display pacing code later sets timer 0 to reload `0xFC00` (period 1,024 GBA cycles, approximately 16.4 kHz). The source buffer produces 272 samples on 14 of every 15 display callbacks and 288 on the fifteenth, averaging 273.07 samples per callback, close to the NTSC Atari frame rate at that timer setting.

This configuration change establishes only that the register path is no longer disabled. A 16-bit nonzero PCM capture is not evidence that the samples encode a faithful TIA waveform.

## mGBA capture

The runner supports streaming its audio buffer to a WAV file with `A26_CAPTURE_AUDIO=work/emulation-baseline/audio-stream.wav`. The capture used the shared exFAT Chis scenario, stopped after Atari TV counter 41, and used plugin SHA-256 `ab91d38db0ad10c6c93ebdf930018815e93559d088a8a8679eef729c103d4964`.

Observed WAV properties:

- 1,639,372 stereo sample frames at 32,768 Hz, 16-bit PCM; duration 50.0297 seconds.
- Peak absolute sample value 24,576; aggregate mean-square value 12,107,801 (runner diagnostic).
- One-second blocks through approximately second 37 were silent; nonzero PCM appeared around seconds 38–49. This is not gap-free audio.
- Final mGBA state: sound master enabled, `SOUNDCNT_H=0x030C`, timer 0 reload `0xFC00`, timer control `0x0080`, DMA1 control `0xB640`. Its next DMA source address remained inside the allocated EWRAM buffers in this run.
- Atari stop-boundary trace: TV counter 41, `clk=799816`, about 0.67 seconds of Atari color-clock time. mGBA's WAV timeline covered about 50 seconds.

The large timeline mismatch and long silent prefix show that this run does not have synchronized or continuous sound. The plugin's display/audio refill callbacks advance only when Atari emulation reaches display boundaries; while the emulator runs far below real time, GBA timer/DMA continue on the GBA timeline between those callbacks. The current ping-pong buffers therefore do not solve underrun or clock drift. Correctness needs a redesigned producer/consumer schedule tied to emulated Atari time, with repeatable before/after video and audio measurements.

## PCM and PSG corrections

The GBA Direct Sound FIFO consumes signed 8-bit samples. The PCM encoder previously added 128 to an unsigned amplitude, so its nominal silence byte was interpreted as `-128`. The encoder now recenters each TIA channel around its volume midpoint before signed conversion. In matched 5,000-frame private-gameplay captures, per-channel mean moved from `-3041` to `+468`, RMS² fell from `101,612,233` to `15,371,949`, and peak remained `24,576`. This removes the DC-biased silence observed in the old encoding; it does not resolve callback/FIFO timing or prove faithful TIA audio.

The PSG path had two register mistakes: the second tone's volume/control writes targeted unused `0x0400006A` rather than Sound 2 control at `0x04000068`, and setup left the PSG master at its 25% default. The path now writes the correct Sound 2 register, routes Sound 1/2 to both sides at full left/right volume, and selects 50% PSG master volume (`SOUNDCNT_H=0x0001`). A matched mGBA capture with the same game inputs showed exactly 2× RMS amplitude during the gameplay window (from `129.05` to `258.09`); full-run RMS is diluted by startup/menu audio recorded before PSG is enabled. These are software-model diagnostics only; physical GBA audio and speaker loudness remain `UNVERIFIED`.

## Owner report after 0.2.4

The owner reports persistent ticking in PCM mode despite the signed-sample correction, and prefers the improved PSG volume. The correction addressed the PCM DC bias seen in mGBA captures, not the reported ticking; its cause remains unresolved. The unpublished source now cycles `Audio: Off → PSG → PCM`, keeping Off as the initial setting and making PSG the first enabled choice.

The PCM producer runs from `tv_display()` and fills samples for elapsed Atari CPU clocks, while the GBA timer consumes at a fixed 16,384 samples/second. On the measured mGBA TV10→41 gate, 31 display callbacks took about 3.49 modeled seconds and spanned 637,275 Atari CPU clocks: approximately 8,751 samples supplied versus 57,237 timer samples consumed (15.3% supply/demand). A private gameplay WAV also has long silent blocks between active bursts. This supports FIFO starvation as a plausible explanation for ticking when emulation cannot keep up, but is not physical-GBA proof or confirmation of the audible waveform's cause. A larger finite buffer would only postpone sustained starvation; changing the timer rate would time-stretch audio. No speculative PCM scheduling change is accepted yet.

The ROM and all captures used for troubleshooting remain private under ignored `work/`; none is included in `test-roms/` or public artifacts.

## Limits and next work

- The capture is from mGBA's software GBA model and does not prove physical GBA output, card behavior, audible speaker/headphone output, or hardware timing.
- The current TIA generator samples tone state at buffer-fill time; it does not timestamp individual TIA register writes against the Atari color clock. Sound mode/LFSR fidelity and anti-aliasing are not established.
- The PCM's long silence and later nonzero section make the overall capture a failed continuity check despite its nonzero peak.
- Next, measure callback cadence and FIFO consumption against Atari color clocks, then redesign the audio buffer/refill path to preserve sample timing when rendered frames are skipped or delayed. Validate deterministic waveforms and synchronized game-state captures before claiming audio acceptance.

## Reproduction

Build the plugin and runner using `WORKSPACE.md`, create the shared image, and run the Chis profile with the environment expected by `scripts/verify-six-profile-image.sh`. Set `A26_CAPTURE_AUDIO=work/audio.wav`; use `A26_TRACE_ATARI_GLOBALS=1` and `A26_STOP_ATARI_TV_COUNTER=41` for the stop-boundary trace. Keep WAVs and other generated captures under ignored `work/`.
