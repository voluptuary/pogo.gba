#!/usr/bin/env bash
# Build the single-file Windows "GBAmp3 Re-encoder.exe" via PyInstaller
# running under Wine (CPython 3.12 in the Wine prefix), mirroring
# gbavid/exe/build-windows-exe.sh. No Electron, no installer: the
# result is ONE self-contained exe (Python + Tkinter GUI + static
# ffmpeg.exe inside it). The encoder core is gui.py itself (headless
# --mp3-encode child mode), so there is no separate encoder module.
#
# Requires: wine64 (wine32 not needed), network on FIRST run only
# (to install PyInstaller into the Wine prefix and fetch ffmpeg.exe
# if not already present). The produced exe runs offline.
set -euo pipefail
cd "$(dirname "$0")"

export WINEPREFIX="${WINEPREFIX:-$HOME/.wine-wow}"
export WINEDEBUG="${WINEDEBUG:--all}"

PYEXE="$WINEPREFIX/drive_c/users/user/AppData/Local/Programs/Python/Python312/python.exe"
if [ ! -f "$PYEXE" ]; then
  echo "Windows Python 3.12 not found in $WINEPREFIX — downloading installer..."
  curl -fL "https://www.python.org/ftp/python/3.12.10/python-3.12.10-amd64.exe" -o /tmp/py312-installer.exe
  timeout 600 xvfb-run -a wine /tmp/py312-installer.exe /quiet \
    InstallAllUsers=0 PrependPath=0 Include_test=0 Include_launcher=0 \
    Shortcuts=0
fi
test -f "$PYEXE"

echo "Ensuring PyInstaller in the Wine Python..."
timeout 900 xvfb-run -a wine "$PYEXE" -c "import PyInstaller" 2>/dev/null \
  || timeout 1200 xvfb-run -a wine "$PYEXE" -m pip install --quiet pyinstaller

# Stage the build tree (fresh gui.py copy every run: single source of truth).
rm -rf build dist
mkdir -p build
cp gui.py build/gui.py

if [ -f resources/ffmpeg.exe ]; then
  cp resources/ffmpeg.exe build/ffmpeg.exe
  cp resources/FFMPEG-LICENSE.txt build/FFMPEG-LICENSE.txt 2>/dev/null || true
elif [ -f ../../gbavid/converter/ffmpeg.exe ]; then
  cp ../../gbavid/converter/ffmpeg.exe build/ffmpeg.exe
else
  echo "Downloading static FFmpeg (essentials)..."
  curl -fL "https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip" -o /tmp/ffmpeg.zip
  rm -rf /tmp/ffx && mkdir -p /tmp/ffx
  unzip -oq /tmp/ffmpeg.zip -d /tmp/ffx
  cp /tmp/ffx/ffmpeg-*/bin/ffmpeg.exe build/ffmpeg.exe
  cp /tmp/ffx/ffmpeg-*/LICENSE.txt build/FFMPEG-LICENSE.txt 2>/dev/null || true
fi

ADD_DATA="FFMPEG-LICENSE.txt;."
[ -f build/FFMPEG-LICENSE.txt ] || ADD_DATA=""

echo "Running PyInstaller (onefile, windowed)..."
cd build
timeout 1800 xvfb-run -a wine "$PYEXE" -m PyInstaller --noconfirm --clean \
  --onefile --windowed --name "GBAmp3 Re-encoder" \
  --distpath . --workpath work --specpath . \
  --add-binary "ffmpeg.exe;." \
  ${ADD_DATA:+--add-data "$ADD_DATA"} \
  gui.py
cd ..

test -f "build/GBAmp3 Re-encoder.exe"
cp "build/GBAmp3 Re-encoder.exe" "GBAmp3 Re-encoder.exe"
rm -rf dist
echo "Built:"
ls -lh "GBAmp3 Re-encoder.exe"
file "GBAmp3 Re-encoder.exe"
