# GBAmp3 Re-encoder — single-file Windows exe

**`GBAmp3-Reencoder.exe`** (one file, no installer, no support
frameworks) — a self-contained offline desktop GUI that batch
re-encodes a music folder's MP3s into mono, downsampled copies
optimized for the GBAmp3 plugin (`../`). CPython, the Tkinter GUI
and a static FFmpeg (GPLv3 — license text bundled inside the exe)
are all inside it. Nothing is downloaded or uploaded at runtime.

- **Folder pickers + file list**: choose a music folder; every
  `.mp3` under it (recursive, output folders excluded) is listed.
  Files/folders passed on the command line (drag-and-drop onto the
  exe) are queued the same way. The output folder defaults to
  `<folder>/GBAmp3` and can be changed to any folder (created if
  needed); a hand-edited output choice is kept when the music
  folder changes.
- **Settings**: sample rate (22050 Hz recommended for GBAmp3,
  16000 Hz for the smoothest playback on long/loud files — decode
  load scales with sample rate, 32000, 44100) and bitrate
  (48/64/96/128 kbps), overwrite toggle, and an optional
  **Normalize loudness** toggle (loudnorm to -16 LUFS / -2 dBTP;
  tames hot masters that would otherwise clip on the GBA).
- **Output**: the output folder (default `<folder>/GBAmp3/`)
  mirroring relative paths, mono, ID3 metadata preserved.
  Partial encodes stage as `.tmp.mp3` inside the output folder
  and are renamed on success (removed on failure); nothing is
  written next to the sources. All temp locations are pinned to
  the output folder (`TEMP`/`TMP`/`TMPDIR` + Python `tempfile`),
  and the bundled FFmpeg runs from a copy staged in the output
  folder — the system temp folder is not used for encode work.
- Encodes run in a child process of the same exe
  (`GBAmp3-Reencoder.exe --mp3-encode <folder> <outfolder> <rate> <bitrate> <overwrite>`),
  streaming the log into the window; Cancel stops the process
  tree. Every spawned child (encoder, FFmpeg, taskkill) runs
  windowless (`CREATE_NO_WINDOW`), so batch encoding never pops
  up console windows.

## Build (Linux host with Wine; or native Windows with Python 3.12)

```sh
bash build-windows-exe.sh   # stages build/, runs PyInstaller under Wine
                            # -> GBAmp3-Reencoder.exe next to this README
```

The script installs Windows Python 3.12 + PyInstaller into the
Wine prefix on first run (network needed only for that and for
ffmpeg.exe if not cached), and freezes `gui.py` with
`--onefile --windowed` plus the bundled `ffmpeg.exe`. Under Wine,
redirect the exe's stdout to a pipe (not a file) when testing —
Wine gives GUI-subsystem processes an invalid stdout handle for
file redirects, which looks like an app crash but does not happen
on real Windows.

The exe is unsigned, so SmartScreen may warn on first launch
("More info → Run anyway").
