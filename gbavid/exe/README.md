# AGV Encoder — single-file Windows exe

**`AGV-Encoder.exe`** (63 MiB, one file, no installer, no support
frameworks) — a self-contained offline desktop GUI for the upstream
`agv_batch_encode.py` v4.9f encoder (vendored in `../converter/`, CC0 by
argie, plus a local `--vertical` TATE option). Copy the exe anywhere and
double-click: CPython, the Tkinter GUI, NumPy, the encoder and a static
FFmpeg (GPLv3 — license text bundled inside the exe) are all inside it.
Nothing is downloaded or uploaded at runtime.

- **File picker + batch queue**: add one or many videos (Browse button,
  or drag files onto the exe), optionally paired `.ass`/`.srt`/`.vtt`
  subtitle files (same-stem pairing next to the video, or pick a subtitle
  file explicitly).
- **All website settings** (gbavideo.github.io encoder): frame rate
  (original/20/30/24/25/15/12), vertical-video 90° CCW rotation, aspect
  framing (auto DAR crop/fit, forced 16:9 / 4:3 crop/fit, 3:2 stretch,
  raw pixels), bitrate kbps (plus Auto), live-action size-estimate
  toggle, contrast/saturation, subtitle height/outline, subtitle
  burn-in + track selection + plain-white normalization, audio sample
  rate (21024/18157/16384/13379), voice compression, output format
  (.AGV / .GBA / both), output folder, overwrite toggle.
- Encodes run in a child process of the same exe
  (`AGV-Encoder.exe --agv-encode <args>`), streaming the encoder log
  into the window; Cancel stops the whole process tree.

## Build (Linux host with Wine; or native Windows with Python 3.12)

```sh
bash build-windows-exe.sh   # stages build/, runs PyInstaller under Wine
                            # -> AGV-Encoder.exe next to this README
```

The script installs Windows Python 3.12 + PyInstaller + NumPy 1.26.4
into the Wine prefix on first run (network needed only for that and for
ffmpeg.exe if not cached), copies the encoder fresh from
`../converter/agv_batch_encode.py`, and freezes `gui.py` with
`--onefile --windowed`. Under Wine, redirect the exe's stdout to a pipe
(not a file) when testing — Wine gives GUI-subsystem processes an
invalid stdout handle for file redirects, which looks like an app crash
but does not happen on real Windows.

Verified under Wine: GUI renders and queues files passed on the command
line; Encode All streams the child encoder's log; the headless
`--agv-encode` path produces a valid `.agv` (AGV1 header) using only the
bundled ffmpeg/NumPy. All working/temp files (subtitle staging, audio
spool overflow, FFmpeg scratch, child extraction) stage in the output
folder, never next to the source video or in the system temp folder. The exe is unsigned, so SmartScreen may warn on
first launch ("More info → Run anyway").
