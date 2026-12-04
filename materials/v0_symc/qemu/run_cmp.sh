#!/usr/bin/env bash
# QEMU runner for the SC -mx compile+corpus job (uses data_cmp.img).
set -u
# self-locating — the stand lives at materials/v0_symc/;
# the pre-829 form had the ACB_ROOT placeholder + a hardwired port/v0_symc path.
STAND="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
Q="$STAND/qemu"
BATCH="$1"; BAT="$2"; TMO="${3:-900}"
REF="$STAND/qout/$BATCH"
mcopy -o -i "$Q/data_cmp.img" "$BAT" ::/RUN.BAT || { echo "mcopy fail"; exit 1; }
rm -f "$Q/serial.log" "$Q/mon.sock"
cd "$Q"
qemu-system-i386 -m 32 -fda boot.img -hda data_cmp.img -boot a \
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
(cd "$REF" && mcopy -s -n -i "$Q/data_cmp.img" ::/OUT/* . 2>/dev/null)
cp "$Q/data_cmp.img" "$REF/data.img" 2>/dev/null && true
echo "=== serial (tail) ==="; tail -25 "$Q/serial.log" 2>/dev/null | cat -v
[ -n "$DONE" ] && echo "BATCH $BATCH: DONE" || echo "BATCH $BATCH: TIMEOUT/CRASH"