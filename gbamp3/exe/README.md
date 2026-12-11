# GBAmp3 Re-encoder — single-file Windows exe

**`GBAmp3-Reencoder.exe`** (one file, no installer, no support
frameworks) — a self-contained offline desktop GUI that batch
re-encodes a music folder's MP3s into mono, downsampled copies
optimized for the GBAmp3 plugin (`../`). CPython, the Tkinter GUI
and a static FFmpeg (GPLv3 — license text bundled inside the exe)
are all inside it. Nothing is downloaded or uploaded at runtime.

- **Folder picker + file list**: choose a music folder; every
  `.mp3` under it (recursive, output folder excluded) is listed.
  Files/folders passed on the command line (drag-and-drop onto the
  exe) are queued the same way.
- **Settings**: sample rate (22050 Hz recommended for GBAmp3,
  32000, 44100) and bitrate (48/64/96/128 kbps), overwrite toggle.
- **Output**: `<folder>/GBAmp3/` mirroring relative paths, mono,
  ID3 metadata preserved. Partial encodes stage as `.tmp.mp3`
  inside the output folder and are renamed on success (removed
  on failure); nothing is written next to the sources or to the
  system temp folder.
- Encodes run in a child process of the same exe
  (`GBAmp3-Reencoder.exe --mp3-encode <folder> <rate> <bitrate> <overwrite>`),
  streaming the log into the window; Cancel stops the process tree.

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
