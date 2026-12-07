# AGV Encoder — offline desktop GUI (Windows)

Self-contained Windows executable that wraps the upstream
`agv_batch_encode.py` v4.9f encoder (vendored in `../converter/`, CC0 by
argie) with a settings GUI mirroring
[gbavideo.github.io/ezflash-agv-encoder](https://gbavideo.github.io/ezflash-agv-encoder.html).
Everything runs locally — no network needed at runtime:

- **File picker + batch queue**: add one or many videos (click or drag &
  drop), optionally paired `.ass`/`.srt`/`.vtt` subtitle files (same-stem
  pairing, or pass a subtitle file from any folder).
- **All website settings**: frame rate (original/20/30/24/25/15/12),
  vertical-video 90° CCW rotation, aspect framing (auto DAR crop/fit,
  forced 16:9 / 4:3 crop/fit, 3:2 stretch, raw pixels), bitrate kbps
  (plus Auto), live-action size-estimate toggle, contrast/saturation,
  subtitle height/outline, subtitle inclusion + track selection +
  plain-white normalization, audio sample rate (21024/18157/16384/13379),
  voice compression, output format (.AGV / .GBA / both), output folder,
  overwrite toggle.
- Bundled: embeddable CPython 3.12 + NumPy, static FFmpeg (GPLv3, see
  `resources/encoder/FFMPEG-LICENSE.txt` in the built app), Electron shell.

## Build (from this repo checkout, Linux or Windows host with Node 18+)

```sh
bash build-resources.sh     # downloads Python embeddable + NumPy wheel + FFmpeg into resources/
npm install
npm run build:win           # electron-builder portable -> dist/AGV-Encoder.exe
cp dist/AGV-Encoder.exe .   # place the deliverable next to this README
```

`build-resources.sh` refreshes `resources/encoder/agv_batch_encode.py`
from `../converter/` every run. The GUI spawns the bundled Python per
queued file with the selected settings; stdout streams into the log pane.

Local modification vs upstream script: `../converter/agv_batch_encode.py`
gained a `--vertical` flag (transpose before the display scale), matching
the website's Vertical Video option.
