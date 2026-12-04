#!/usr/bin/env bash
# QEMU runner (brought into workspace): boot FreeDOS, run RUN.BAT from data.img, wait for DONE.
set -u
# self-locating — the stand lives at materials/v0_symc/;
# the pre-829 form had the ACB_ROOT placeholder + a hardwired port/v0_symc path.
STAND="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
Q="$STAND/qemu"
BATCH="$1"; BAT="$2"; TMO="${3:-400}"
REF="$STAND/qout/$BATCH"
mcopy -o -i "$Q/data.img" "$BAT" ::/RUN.BAT || { echo "mcopy fail"; exit 1; }
rm -f "$Q/serial.log" "$Q/mon.sock"
cd "$Q"
qemu-system-i386 -m 32 -fda boot.img -hda data.img -boot a \
  -display none -vga cirrus \
  -serial file:"$Q/serial.log" \
  -monitor unix:"$Q/mon.sock",server,nowait \
  -no-reboot > "$Q/qemu.log" 2>&1 &
QP=$!
DONE=""
for i in $(seq 1 $((TMO/2))); do
  sleep 2
  if grep -q DONE "$Q/serial.log" 2>/dev/null; then DONE=yes; break; fi
  if ! kill -0 $QP 2>/dev/null; then break; fi
done
sleep 1
python3 mon.py screendump "$Q/scr_final.ppm" >/dev/null 2>&1
python3 mon.py quit >/dev/null 2>&1
sleep 1
kill $QP 2>/dev/null
mkdir -p "$REF"
cp "$Q/serial.log" "$REF/" 2>/dev/null
(cd "$REF" && mcopy -s -n -i "$Q/data.img" ::/OUT/* . 2>/dev/null)
echo "=== serial ==="; cat -v "$Q/serial.log" 2>/dev/null
[ -n "$DONE" ] && echo "BATCH $BATCH: DONE" || echo "BATCH $BATCH: TIMEOUT/CRASH"
