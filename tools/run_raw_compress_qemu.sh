#!/usr/bin/env bash
set -euo pipefail
ROOT="/Users/floweylyu/Projects/nikon-fw-key-tool/other_researches/qemu-expeed"
BASE="$ROOT/out/raw12_qemu"
OUT="${OUT:-$ROOT/out/raw_compress_qemu}"
MODULE="${MODULE:-/dev/null}"
HMP_PORT="${HMP_PORT:-4445}"
VNC_DISPLAY="${VNC_DISPLAY:-:3}"
mkdir -p "$OUT"
[ -f "$OUT/flash.img" ] || cp "$BASE/flash.img" "$OUT/flash.img"
[ -f "$OUT/card.img" ] || cp "$BASE/card.img" "$OUT/card.img"
[ -d "$OUT/exmcu" ] || cp -R "$BASE/exmcu" "$OUT/exmcu"
cd "$ROOT"
mcopy -o -i "$OUT/card.img@@4194304" "$MODULE" ::Z62APP.BIN
export QEMU="$ROOT/.runtime/qemu-9.1.0/build/qemu-system-arm"
export Z6II_FLASH="$OUT/flash.img" Z6II_XQD="$OUT/card.img" Z6II_EXMCU_REPLY_DIR="$OUT/exmcu"
unset Z6II_SLAVE
export EXPEED_SCENE="$ROOT/out/scene_canoe.bin" EXPEED_IIP_PIXELS=1 EXPEED_H264=fe EXPEED_H264_ENCODE=1
export Z6II_SENSOR_EXPOSURE="$(exiftool -s3 -ExposureTime -ISO sample_pictures/canoe.NEF | python3 -c 'import sys; from fractions import Fraction as F; t, iso = sys.stdin.read().split(); print(f"{float(F(t)):g},{iso}")')"
export NK_HMP="tcp:127.0.0.1:${HMP_PORT},server,nowait"
python3 scripts/emu/drive_poweron.py \
  --exmcu-frame "7:1:0x0a:18:0x04=1a08120c0000" \
  --exmcu-frame "13:0x91:0x10:6:0x04=01+0x09=01+0x0c=00" \
  --exmcu-frame "1:3:0x6a:10:0x0f=01+0x1c=02+0x68=02" \
  --exmcu-frame "16:1:0x5c:6:0x04=01+0x0c=34000000+0x10=34000000+0x14=10000000" \
  --exmcu-frame "9:6:5:11+2" --exmcu-frame "9:1:5:11.3+2" --exmcu-frame "9:3:4:11.6+2" \
  --status-field 0x39=01 --status-field 0x0f=03 \
  --pid-file "$OUT/qemu.pid" --shot-dir "$OUT" --settle 12 --vtime 3 --interactive "vnc=${VNC_DISPLAY}"
