#!/usr/bin/env bash
# Fetch offline runtime dependencies into resources/ (idempotent):
#  - embeddable CPython 3.12 (win_amd64) + NumPy wheel
#  - static FFmpeg (gyan.dev essentials build)
#  - the vendored encoder script (copied fresh from ../converter)
# Then: npm install && npm run build:win  (electron-builder, portable)
set -euo pipefail
cd "$(dirname "$0")"

RES=resources
mkdir -p "$RES/encoder"
cp ../converter/agv_batch_encode.py "$RES/encoder/agv_batch_encode.py"
echo "encoder copied from ../converter"

PYVER=3.12.10
if [ ! -f "$RES/python/python.exe" ]; then
  echo "Downloading embeddable Python $PYVER..."
  curl -fL "https://www.python.org/ftp/python/$PYVER/python-$PYVER-embed-amd64.zip" -o /tmp/pyembed.zip
  rm -rf "$RES/python"
  mkdir -p "$RES/python"
  unzip -oq /tmp/pyembed.zip -d "$RES/python"
  # Enable site-packages in the embeddable interpreter.
  sed -i 's/^#import site/import site/' "$RES/python/python312._pth"
  grep -q "Lib/site-packages" "$RES/python/python312._pth" || echo "Lib/site-packages" >> "$RES/python/python312._pth"
  mkdir -p "$RES/python/Lib/site-packages"
fi

if [ ! -d "$RES/python/Lib/site-packages/numpy" ]; then
  echo "Downloading NumPy wheel (win_amd64, cp312)..."
  WHEEL_URL=$(python3 -c "
import json, urllib.request
data = json.load(urllib.request.urlopen('https://pypi.org/pypi/numpy/1.26.4/json'))
for f in data['urls']:
    if 'win_amd64' in f['filename'] and 'cp312' in f['filename']:
        print(f['url']); break
")
  test -n "$WHEEL_URL"
  curl -fL "$WHEEL_URL" -o /tmp/numpy.whl
  python3 -c "import zipfile,os; zipfile.ZipFile('/tmp/numpy.whl').extractall(os.path.abspath('$RES/python/Lib/site-packages'))"
fi

if [ ! -f "$RES/encoder/ffmpeg.exe" ]; then
  echo "Downloading static FFmpeg (essentials)..."
  curl -fL "https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip" -o /tmp/ffmpeg.zip
  rm -rf /tmp/ffx && mkdir -p /tmp/ffx
  unzip -oq /tmp/ffmpeg.zip -d /tmp/ffx
  cp /tmp/ffx/ffmpeg-*/bin/ffmpeg.exe "$RES/encoder/"
  cp /tmp/ffx/ffmpeg-*/LICENSE.txt "$RES/encoder/FFMPEG-LICENSE.txt" 2>/dev/null || true
fi

echo "resources ready:"
ls -la "$RES/python/python.exe" "$RES/encoder/" | head -8
