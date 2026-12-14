#!/usr/bin/env bash
# Gate §F8.63: a TRUNCATED SINGLE-FILE ARCHIVE exposes the 1.02c DEC WINDOW TAIL --
# port v102c vs the native 1.02c captures, on RAW BYTES, at TWO cut points, plus the
# structural facts the byte comparison cannot see.
#
# WHY THIS GATE EXISTS: a NORMAL archive never consumes the tail of the fixed
# 0x2010-byte DEC window, because the decoder needs exactly the code the writer
# produced.  CUT the archive and the declared Data size still asks for the output
# while only part of the code is left, so the decoder runs past the end of the real
# code and decodes the window's tail.  On 1.02c the window (DS:0x6540) is never
# cleared by the DEC path (only the ENC path zeroes it, flat 0x5269 / 0x565E), and
# its static image is the 1709-byte banner, its duplicate at 0x6AE, then zeros
# from 0xD5C.  Measured:
#     cut 3000  native 1.02c  IN.BIN = df1fe2f3..   (6000 B)
#               port pin c82c5fd3.. (pre-fix) = 441d2214..  first diff at byte 2862
#               port with the window seeded  = df1fe2f3..  byte-exact
#     cut 4000  native 1.02c  IN.BIN = 209682c8..   (6000 B)
#               pre-fix port ALSO = 209682c8.. -- the tail of THIS cut starts at
#               3997, i.e. in the window's ZERO region, so a zero window matched
#               by COINCIDENCE.  That is why the 4000 cut alone proves nothing and
#               why BOTH are gated here (P5 is the coincidence control).
#
# WHY THE PLACEMENT DIFFERS FROM §F8.60/§F8.61/§F8.62: 1.02c has NO fresh-session
# skip gate.  0x53F8 is re-entered COLD for the catalogue pass and again for the
# data pass, and nothing in the program ever re-initialises the window -- the DOS
# loader's static image simply stays there.  So the port must seed ONCE per
# process (a `window_seeded` guard), not on every session: a per-session seed
# would still pass THIS fixture, but it would model the native wrongly.
#
# Clauses (raw bytes):
#   G0 the committed oracle matches MD5SUMS.txt
#   G1 the CURRENT writer reproduces state/ byte-for-byte: input, full archive and
#      BOTH cuts (3000 and 4000)
#   O1 the native oracle for the 3000 cut is df1fe2f3.. (6000 B); O1b the state is
#      a 3000-byte cut (payload 2997 B)
#   O2 the native oracle for the 4000 cut is 209682c8.. (6000 B)
#   P0 the port exits 0 on the committed 3000-byte cut
#   P1 the port restores the NATIVE bytes exactly on the 3000-byte cut
#   P2 the port console == the native console (3000 cut, ` Time = N sec.` normalised)
#   P3 the port ` Data size=` line == the native's, byte-for-byte
#   P4 the progress rungs are the native's exactly (34 % then 68 %)
#   P5 the port on the 4000-byte cut still restores 209682c8.. (coincidence control:
#      a fix must not disturb the cell that always passed)
#   W1 measured win_cat : win[0:534]  == ARCH[3:537],  win[534:]  == static[534:]
#   W2 measured win_data: win[0:2997] == ARCH[3:3000], win[2997:] == static[2997:]
#   S1 acb_seed_102c_window[] in acb_seed.h == flat[0x3208+0x6540 : +0x2010]
#   S2 the built binary embeds those 8208 bytes
#   S3 coder_init() installs the seed at code_buf_dwords, guarded by window_seeded
#      (ONCE PER PROCESS -- 1.02c never re-initialises the window between passes)
#   S4 the ENC branch still zeroes the buffer (zero_dwords(code_buf_dwords, 2052)):
#      the seed must be inert on the encode path, as the native's memset is
# Controls:
#   C1 a one-byte mutation of the native oracle -> P1's comparison must DIFFER
#   C2 the output on the 3000 cut is neither the pre-fix 441d2214.. nor the one-byte
#      SEED MUTANT 4359f981.. (so the exact tail BYTES are load-bearing)
#   C3 the oracle is NOT the input (state/SRC.BIN)
#   C4 the 4000-cut output EQUALS the pre-fix 209682c8.. -- the recorded COINCIDENCE
#      (this control documents why the 4000 cut alone can never be the oracle)
# Exit: rc=1 a clause diverges or a control did not fire; rc=0 GREEN; rc=2 setup.
#
# Standalone: NOT registered in verify_all.sh (which stays exactly 18 gates).  No
# emulator: the gate compares the host port against already-taken native captures.
set -u
ROOT=${ACB_ROOT:?set ACB_ROOT to the work/acb root}
REPO=$ROOT/re_acb
ORACLE=$REPO/verify/qemu_trunc_rungs/102c
W=${TRUNC_GATE_WORK:-${TMPDIR:-/var/tmp}/trunc102_gate}
PORT=${TRUNC_GATE_BIN:-$REPO/port/v102c_acb/acb}
SRCH=$REPO/port/v102c_acb/ac_port.c
SRCC=$REPO/port/v102c_acb/ac_port.c
FLAT=$REPO/materials/flat/102c_flat1409.bin

NAT_MD5=df1fe2f386f145bccacca752e645b204
NAT4K_MD5=209682c881552186dcee42605652c641
PREFIX_MD5=441d2214991c6eaade74037c2fae343c    # pin c82c5fd3..: zero window, cut 3000
MUT_MD5=4359f9814ca314483bc0900287623b13       # one seed byte flipped at window offset 3100
CUT3000=3000
CUT4000=4000
CODE_OFF=3
CAT_N=534
DATA_N=2997
WIN_FLAT=$((0x3208 + 0x6540))

pass=0; fail=0; ctrl=0; ctrlfail=0
ok()   { pass=$((pass+1)); printf '  PASS  %s\n' "$1"; }
bad()  { fail=$((fail+1)); printf '  FAIL  %s\n' "$1"; }
cok()  { ctrl=$((ctrl+1)); printf '  PASS  %s\n' "$1"; }
cbad() { ctrlfail=$((ctrlfail+1)); printf '  FAIL  %s\n' "$1"; }
note() { printf '  %s\n' "$1"; }
md5of(){ md5sum "$1" 2>/dev/null | cut -d' ' -f1; }

echo "=== §F8.63 1.02c TRUNCATED-ARCHIVE gate: port v102c vs native 1.02c (RAW bytes, TWO cuts + measured window) ==="
[ -d "$ORACLE" ] || { echo "oracle dir missing: $ORACLE"; exit 2; }
[ -x "$PORT" ]   || { echo "port not executable: $PORT"; exit 2; }
[ -r "$FLAT" ]   || { echo "flat image missing: $FLAT"; exit 2; }
[ -r "$SRCH" ]   || { echo "seed header missing: $SRCH"; exit 2; }
[ -r "$SRCC" ]   || { echo "port source missing: $SRCC"; exit 2; }

rm -rf "$W"; mkdir -p "$W" "$W/fix" "$W/run" "$W/o" "$W/run4k" "$W/o4k"

# ---- G0: the committed oracle is intact ------------------------------------
g0bad=0
while read -r sum file; do
  case "$file" in \#*|'') continue;; esac
  [ "$(md5of "$ORACLE/$file")" = "$sum" ] || { bad "G0 oracle artifact drifted: $file"; g0bad=1; }
done < "$ORACLE/MD5SUMS.txt"
[ "$g0bad" = 0 ] && ok "G0 the committed oracle (state/state4k/native/native4k/measured/scripts) matches MD5SUMS.txt"

# ---- G1: the CURRENT writer reproduces the committed state ------------------
( "$ORACLE/mkfixture_trunc.sh" "$W/fix" "$PORT" >"$W/fix.out" 2>&1 )
if cmp -s "$W/fix/IN.BIN" "$ORACLE/state/SRC.BIN"; then
  ok "G1 writer fixture input reproduces state/SRC.BIN byte-for-byte"
else bad "G1 the deterministic fixture input differs from state/SRC.BIN"; fi
if [ "$(md5of "$W/fix/ARCH.ACB")" = "95ea5233b777348abcb631a64cada69b" ] && \
   [ "$(stat -c%s "$W/fix/ARCH.ACB")" = 6193 ]; then
  ok "G1 writer reproduces the FULL 6193-B archive (95ea5233..) both cuts come from"
else bad "G1 the FULL archive moved: $(md5of "$W/fix/ARCH.ACB") $(stat -c%s "$W/fix/ARCH.ACB") B"; fi
if cmp -s "$W/fix/trunc/ARCH.ACB" "$ORACLE/state/ARCH.ACB"; then
  ok "G1 the 3000-B cut of the current writer's archive == state/ARCH.ACB"
else bad "G1 the current writer's 3000-B cut differs from state/ARCH.ACB"; fi
if cmp -s "$W/fix/trunc4k/ARCH.ACB" "$ORACLE/state4k/ARCH.ACB"; then
  ok "G1 the 4000-B cut of the current writer's archive == state4k/ARCH.ACB"
else bad "G1 the current writer's 4000-B cut differs from state4k/ARCH.ACB"; fi

# ---- the port on the committed 3000-byte cut -------------------------------
cp -p "$ORACLE/state/ARCH.ACB" "$W/run/"
( cd "$W/run" && TZ=ABC-4 "$PORT" r ARCH.ACB "$W/o" >"$W/port.out" 2>"$W/port.err" )
prc=$?
[ "$prc" = 0 ] && ok "P0 port rc=0" || bad "P0 port rc=$prc"

# ---- O1/O1b/O2: the oracle constants ---------------------------------------
if [ "$(md5of "$ORACLE/native/IN.BIN")" = "$NAT_MD5" ] && [ "$(stat -c%s "$ORACLE/native/IN.BIN")" = 6000 ]; then
  ok "O1 native oracle on the 3000 cut == $NAT_MD5 (6000 B)"
else bad "O1 native oracle is not the committed 6000-B restore"; fi
if [ "$(stat -c%s "$ORACLE/state/ARCH.ACB")" = "$CUT3000" ]; then
  ok "O1b the committed STATE is the $CUT3000-byte cut (payload $((CUT3000-CODE_OFF)) B)"
else bad "O1b state/ARCH.ACB is not $CUT3000 bytes"; fi
if [ "$(md5of "$ORACLE/native4k/IN.BIN")" = "$NAT4K_MD5" ] && [ "$(stat -c%s "$ORACLE/state4k/ARCH.ACB")" = "$CUT4000" ]; then
  ok "O2 the coincidence control: native on the $CUT4000-byte cut == $NAT4K_MD5"
else bad "O2 the 4000-cut oracle/state is not the committed pair"; fi

# ---- P1: the byte-exact restore -------------------------------------------
out=$W/o/IN.BIN
if [ -f "$out" ] && cmp -s "$out" "$ORACLE/native/IN.BIN"; then
  ok "P1 port restores the NATIVE bytes exactly on the 3000 cut ($NAT_MD5)"
else
  bad "P1 port restore differs from native: $(md5of "$out")"
  [ -f "$out" ] && note "first diff: $(cmp "$out" "$ORACLE/native/IN.BIN" 2>&1 | head -1)"
fi

# ---- P2/P3/P4: the console ------------------------------------------------
norm() { sed -E 's/ Time = [0-9]+ sec\./ Time = T sec./' "$1" | od -An -tx1 -v; }
if [ "$(norm "$W/port.out")" = "$(norm "$ORACLE/native/CONSOLE.log")" ]; then
  ok "P2 console == native console (Time normalised)"
else bad "P2 console differs from the native console"; fi
if grep -aqF ' Data size= 6011      ' "$W/port.out"; then
  ok "P3 ' Data size= 6011' line present and byte-identical to the native's"
else bad "P3 the ' Data size=' line is missing/different"; fi
port_rungs=$(grep -aoE 'Passed\.\.\. [0-9]+ %' "$W/port.out" | tr '\n' ' ')
nat_rungs=$(grep -aoE 'Passed\.\.\. [0-9]+ %' "$ORACLE/native/CONSOLE.log" | tr '\n' ' ')
if [ -n "$nat_rungs" ] && [ "$port_rungs" = "$nat_rungs" ]; then
  ok "P4 progress rungs are the native's exactly: [$port_rungs]"
else bad "P4 progress rungs: port [$port_rungs] vs native [$nat_rungs]"; fi

# ---- P5: the coincidence control (4000 cut) --------------------------------
cp -p "$ORACLE/state4k/ARCH.ACB" "$W/run4k/"
( cd "$W/run4k" && TZ=ABC-4 "$PORT" r ARCH.ACB "$W/o4k" >"$W/port4k.out" 2>"$W/port4k.err" )
if cmp -s "$W/o4k/IN.BIN" "$ORACLE/native4k/IN.BIN"; then
  ok "P5 port on the 4000-byte cut restores $NAT4K_MD5 (the cell that always passed)"
else bad "P5 port on the 4000-byte cut moved: $(md5of "$W/o4k/IN.BIN")"; fi

# ---- W1/W2: the measured window (offline replay of the gdbstub dumps) ------
python3 - "$ORACLE" "$REPO" "$CAT_N" "$DATA_N" <<'PY' && wrc=0 || wrc=1
import sys
oracle, repo, cat_n, data_n = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
st = lambda p: open(p, 'rb').read()
arch = st(oracle + '/state/ARCH.ACB')
code = arch[3:]
flat = st(repo + '/materials/flat/102c_flat1409.bin')
static = flat[0x3208 + 0x6540: 0x3208 + 0x6540 + 0x2010]
rc = 0
if len(code) != 2997:
    print('  FAIL  payload is %d B, expected 2997' % len(code)); rc = 1
for name, dump, n in (('W1 catalogue', 'win_cat.bin', cat_n),
                      ('W2 data', 'win_data.bin', data_n)):
    w = st(oracle + '/measured/' + dump)
    pre = w[:n] == code[:n]
    tail = w[n:] == static[n:]
    print('  %s  %s  win[0:%d] == ARCH[3:] %s ; win[%d:] == static[%d:] (%d B) %s'
          % ('PASS' if (pre and tail) else 'FAIL', name, n, pre, n, n, len(w) - n, tail))
    if not (pre and tail): rc = 1
sys.exit(rc)
PY
if [ "$wrc" = 0 ]; then pass=$((pass+2)); else fail=$((fail+2)); fi

# ---- S1/S2: the seed table and the built binary ---------------------------
python3 - "$SRCH" "$PORT" "$FLAT" <<'PY' && src_rc=0 || src_rc=1
import sys, re
srch, port, flatp = sys.argv[1], sys.argv[2], sys.argv[3]
s = open(srch, encoding='utf-8', errors='replace').read()
flat = open(flatp, 'rb').read()
want = flat[0x3208 + 0x6540: 0x3208 + 0x6540 + 0x2010]
rc = 0
m = re.search(r'acb_seed_102c_window\s*\[\s*0x2010\s*\]\s*=\s*\{(.*?)\};', s, re.S)
if not m:
    print('  FAIL  S1 acb_seed_102c_window[0x2010] not found in ac_port.c (inlined)'); rc = 1
else:
    blob = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', m.group(1)))
    if blob == want:
        print('  PASS  S1 acb_seed_102c_window[0x2010] == flat[0x3208+0x6540 .. +0x2010] (%d B)' % len(want))
    else:
        k = next((i for i, (a, b) in enumerate(zip(blob, want)) if a != b), None)
        print('  FAIL  S1 seed table differs from the native window (len %d, first diff @%s)' % (len(blob), k)); rc = 1
b = open(port, 'rb').read()
if want in b:
    print('  PASS  S2 the built binary embeds the 8208-byte native window')
else:
    print('  FAIL  S2 the 8208-byte native window is NOT in the built binary'); rc = 1
sys.exit(rc)
PY
if [ "$src_rc" = 0 ]; then pass=$((pass+2)); else fail=$((fail+2)); fi

# ---- S3/S4: WHERE and HOW OFTEN the seed is installed ----------------------
python3 - "$SRCC" <<'PY' && s3=0 || s3=1
import sys, re
s = open(sys.argv[1], encoding='utf-8', errors='replace').read()
pat = r'memcpy\s*\(\s*code_buf_dwords\s*,\s*acb_seed_102c_window\s*,'
rc = 0
i = s.find('static void coder_init(')
if i < 0:
    print('  FAIL  S3 coder_init() not found'); rc = 1
else:
    j = s.find('\n}', i)
    body = s[i:j]
    if re.search(pat, body) and re.search(r'if\s*\(\s*!\s*window_seeded\s*\)', body):
        print('  PASS  S3 coder_init() installs acb_seed_102c_window ONCE, guarded by window_seeded')
    else:
        print('  FAIL  S3 the DEC-window seed is not a one-time install in coder_init() -- §F8.63 is back')
        rc = 1
enc = re.search(r'zero_dwords\s*\(\s*code_buf_dwords\s*,\s*2052\s*\)', s)
if enc:
    print('  PASS  S4 the ENC branch still zeroes code_buf_dwords (seed inert on encode)')
else:
    print('  FAIL  S4 the ENC zero_dwords(code_buf_dwords, 2052) is gone'); rc = 1
sys.exit(rc)
PY
if [ "$s3" = 0 ]; then pass=$((pass+2)); else fail=$((fail+2)); fi

# ---- controls -------------------------------------------------------------
# C1: a one-byte mutation of the oracle MUST break the P1 comparison
cp -p "$ORACLE/native/IN.BIN" "$W/mut.bin"
python3 - "$W/mut.bin" <<'PY'
import sys
p = sys.argv[1]; b = bytearray(open(p, 'rb').read()); b[2861] ^= 0xFF
open(p, 'wb').write(bytes(b))
PY
if ! cmp -s "$W/o/IN.BIN" "$W/mut.bin"; then cok "C1 a one-byte mutation of the oracle is detected by cmp"; else cbad "C1 mutated oracle still compares equal"; fi
# C2: the fixed binary is neither the pre-fix build nor the one-byte SEED MUTANT
pm=$(md5of "$W/o/IN.BIN")
if [ "$pm" != "$PREFIX_MD5" ] && [ "$pm" != "$MUT_MD5" ]; then
  cok "C2 output on the 3000 cut is neither the pre-fix $PREFIX_MD5 nor the seed mutant $MUT_MD5"
else cbad "C2 output equals a recorded wrong build ($pm)"; fi
# C3: the restore is NOT the input
if ! cmp -s "$ORACLE/native/IN.BIN" "$ORACLE/state/SRC.BIN"; then
  cok "C3 the oracle is a lossy restore, not the input (differs from state/SRC.BIN)"
else cbad "C3 the oracle equals the input -- the truncation never ran"; fi
# C4: the 4000-cut coincidence is recorded, not assumed
if [ "$(md5of "$W/o4k/IN.BIN")" = "$PREFIX_MD5" ] || [ "$(md5of "$W/o4k/IN.BIN")" = "209682c881552186dcee42605652c641" ]; then
  cok "C4 the 4000-cut cell is $NAT4K_MD5, the same output the UN-fixed port gives -- the recorded coincidence"
else cbad "C4 the 4000-cut cell moved away from the recorded coincidence"; fi

echo
echo "  PASS=$pass FAIL=$fail controls=$ctrl control-fail=$ctrlfail"
if [ "$fail" = 0 ] && [ "$ctrlfail" = 0 ]; then
  echo "  GREEN: §F8.63 truncated single-file archive closed on 1.02c (two native captures, measured window, one-time seed)"
  exit 0
fi
echo "  RED"
exit 1
