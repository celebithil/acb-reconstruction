#!/usr/bin/env bash
# Gate §F8.62: a TRUNCATED SINGLE-FILE ARCHIVE exposes the 1.13b DEC WINDOW TAIL --
# port v113b vs the native 1.13b capture, on RAW BYTES, plus the structural facts the
# byte comparison cannot see.
#
# WHY THIS GATE EXISTS: a NORMAL archive never consumes the tail of the fixed
# 0x2010-byte DEC window, because the decoder needs exactly the code the writer
# produced.  CUT the archive and the declared Data size still asks for the output
# while only part of the code is left, so the decoder runs past the end of the real
# code and decodes the window's tail.  On 1.13b the window (DS:0x9BA0) is never
# cleared by the DEC path (only the ENC path zeroes it, flat 0x8116 / 0x7BE8), so
# its tail is the program's static .data; the port left it zero.  Measured on the
# committed 4000-byte cut of a 6071-byte archive:
#     native 1.13b                 IN.BIN = 8895dbff.., two rungs (34 %, 68 %)
#     port pin e5127810.. (pre-fix) IN.BIN = 44f2e369.., first diff at byte 3947
#     port with the window seeded  IN.BIN = 8895dbff..
# The class is REACHABLE WITHOUT ANY VOLUME READER -- that is the difference from
# §F8.57/§F8.58/§F8.59, which needed a hole in a volume set -- so it exists on every
# rung.  §F8.60 closed 1.23c (v200c), §F8.61 closed 1.17a (v123c); this directory closes
# 1.13b (v117a).
#
# ON 1.13b THE RUNG COUNT IS NOT A DISCRIMINATOR: this rung prints BOTH rungs on a
# truncated cut, exactly as the pre-fix port did (1.17a printed only one, which is
# why §F8.61 could pin it).  Here only the restored BYTES move.
#
# Clauses (raw bytes):
#   G0 the committed oracle (state/, native/, measured/, scripts) matches MD5SUMS.txt
#   G1 the CURRENT writer reproduces state/ byte-for-byte (input, full archive, cut)
#   O1 the native oracle is the committed restore (8895dbff..), 6000 B
#   P0 the port exits 0 on the committed cut
#   P1 the port on the cut restores the NATIVE bytes exactly
#   P2 the port console == the native console with ` Time = N sec.` normalised
#   P3 the port ` Data size=` line == the native's, byte-for-byte
#   P4 the progress rungs are the native's EXACTLY: `34 %` then `68 %` (see the note
#      above: not a discriminator on this rung, but a console drift detector)
#   W1 measured win_cat : win[0:542]  == ARCH[3:545],  win[542:]  == static[542:]
#   W2 measured win_data: win[0:3997] == ARCH[3:4000], win[3997:] == static[3997:]
#   S1 acb_seed_v113_window[] in acb_seed.h == flat[0x3208+0x9BA0 : +0x2010]
#   S2 the built binary embeds those 8208 bytes
#   S3 session_init() INSTALLS the seed at 39840 in the FRESH-session init
#      (the native seeds the window only where it runs the init; a chained session,
#      g113_skip_init, must keep the CARRIED window)
#   S4 g113_seed_image_blobs() does NOT seed it: measured on the v123c twin, that placement
#      breaks the chained ENC context sessions (ctx_cli C2/K2, ctx_prime)
# Controls:
#   C1 a one-byte mutation of the native oracle -> P1's comparison must DIFFER
#   C2 the output is neither the pre-fix 44f2e369.. nor the one-byte SEED MUTANT
#      8af7b246.. (so the exact tail BYTES are load-bearing, not merely non-zero)
#   C3 the oracle is NOT the input (state/SRC.BIN): the restore is lossy after 3946 B
# Exit: rc=1 a clause diverges or a control did not fire; rc=0 GREEN; rc=2 setup.
#
# Standalone: NOT registered in verify_all.sh (which stays exactly 18 gates).  No
# emulator: the gate compares the host port against already-taken native captures.
set -u
ROOT=${ACB_ROOT:?set ACB_ROOT to the work/acb root}
REPO=$ROOT/re_acb
ORACLE=$REPO/verify/qemu_trunc_rungs/113b
W=${TRUNC_GATE_WORK:-${TMPDIR:-/var/tmp}/trunc113_gate}
PORT=${TRUNC_GATE_BIN:-$REPO/port/v113b_acb/acb}
SRCH=$REPO/port/v113b_acb/ac_port.c
SRCC=$REPO/port/v113b_acb/ac_port.c
FLAT=$REPO/materials/flat/113b_flat1409.bin

NAT_MD5=8895dbffebca56be1d753a9f805f0ad6
PREFIX_MD5=44f2e3695ec6ac96b1d8ca59f1c16d19    # pin e5127810..: zero tail
MUT_MD5=8af7b246389df074db00d556dbce8c0a       # one seed byte flipped at window offset 4100
CUT=4000
CODE_OFF=3
CAT_N=542
DATA_N=3997
WIN_FLAT=$((0x3208 + 0x9BA0))

pass=0; fail=0; ctrl=0; ctrlfail=0
ok()   { pass=$((pass+1)); printf '  PASS  %s\n' "$1"; }
bad()  { fail=$((fail+1)); printf '  FAIL  %s\n' "$1"; }
cok()  { ctrl=$((ctrl+1)); printf '  PASS  %s\n' "$1"; }
cbad() { ctrlfail=$((ctrlfail+1)); printf '  FAIL  %s\n' "$1"; }
note() { printf '  %s\n' "$1"; }
md5of(){ md5sum "$1" 2>/dev/null | cut -d' ' -f1; }

echo "=== §F8.62 1.13b TRUNCATED-ARCHIVE gate: port v113b vs native 1.13b (RAW bytes + measured window) ==="
[ -d "$ORACLE" ] || { echo "oracle dir missing: $ORACLE"; exit 2; }
[ -x "$PORT" ]   || { echo "port not executable: $PORT"; exit 2; }
[ -r "$FLAT" ]   || { echo "flat image missing: $FLAT"; exit 2; }
[ -r "$SRCH" ]   || { echo "seed header missing: $SRCH"; exit 2; }
[ -r "$SRCC" ]   || { echo "port source missing: $SRCC"; exit 2; }

rm -rf "$W"; mkdir -p "$W" "$W/fix" "$W/run" "$W/o"

# ---- G0: the committed oracle is intact ------------------------------------
g0bad=0
while read -r sum file; do
  case "$file" in \#*|'') continue;; esac
  [ "$(md5of "$ORACLE/$file")" = "$sum" ] || { bad "G0 oracle artifact drifted: $file"; g0bad=1; }
done < "$ORACLE/MD5SUMS.txt"
[ "$g0bad" = 0 ] && ok "G0 the committed oracle (state/native/measured/scripts) matches MD5SUMS.txt"

# ---- G1: the CURRENT writer reproduces the committed state ------------------
( "$ORACLE/mkfixture_trunc.sh" "$W/fix" "$PORT" >"$W/fix.out" 2>&1 )
if cmp -s "$W/fix/IN.BIN" "$ORACLE/state/SRC.BIN"; then
  ok "G1 writer fixture input reproduces state/SRC.BIN byte-for-byte"
else bad "G1 the deterministic fixture input differs from state/SRC.BIN"; fi
if [ "$(md5of "$W/fix/ARCH.ACB")" = "ddc88ef4baa017bbd98c4f037e413140" ] && \
   [ "$(stat -c%s "$W/fix/ARCH.ACB")" = 6071 ]; then
  ok "G1 writer reproduces the FULL 6071-B archive (ddc88ef4..) the cut is taken from"
else bad "G1 the FULL archive moved: $(md5of "$W/fix/ARCH.ACB") $(stat -c%s "$W/fix/ARCH.ACB") B"; fi
if cmp -s "$W/fix/trunc/ARCH.ACB" "$ORACLE/state/ARCH.ACB"; then
  ok "G1 the 4000-B cut of the current writer's archive == state/ARCH.ACB"
else bad "G1 the current writer's cut differs from state/ARCH.ACB"; fi

# ---- the port on the committed cut -----------------------------------------
cp -p "$ORACLE/state/ARCH.ACB" "$W/run/"
( cd "$W/run" && TZ=ABC-4 "$PORT" r ARCH.ACB "$W/o" >"$W/port.out" 2>"$W/port.err" )
prc=$?
[ "$prc" = 0 ] && ok "P0 port rc=0" || bad "P0 port rc=$prc"

# ---- O1: the oracle constants ---------------------------------------------
if [ "$(md5of "$ORACLE/native/IN.BIN")" = "$NAT_MD5" ] && [ "$(stat -c%s "$ORACLE/native/IN.BIN")" = 6000 ]; then
  ok "O1 native oracle == $NAT_MD5 (6000 B)"
else bad "O1 native oracle is not the committed 6000-B restore"; fi
if [ "$(stat -c%s "$ORACLE/state/ARCH.ACB")" = "$CUT" ]; then
  ok "O1b the committed STATE is the $CUT-byte cut (payload $((CUT-CODE_OFF)) B)"
else bad "O1b state/ARCH.ACB is not $CUT bytes"; fi

# ---- P1: the byte-exact restore -------------------------------------------
out=$W/o/IN.BIN
if [ -f "$out" ] && cmp -s "$out" "$ORACLE/native/IN.BIN"; then
  ok "P1 port restores the NATIVE bytes exactly ($NAT_MD5)"
else
  bad "P1 port restore differs from native: $(md5of "$out")"
  [ -f "$out" ] && note "first diff: $(cmp "$out" "$ORACLE/native/IN.BIN" 2>&1 | head -1)"
fi

# ---- P2/P3/P4: the console ------------------------------------------------
norm() { sed -E 's/ Time = [0-9]+ sec\./ Time = T sec./' "$1" | od -An -tx1 -v; }
if [ "$(norm "$W/port.out")" = "$(norm "$ORACLE/native/CONSOLE.log")" ]; then
  ok "P2 console == native console (Time normalised)"
else bad "P2 console differs from the native console"; fi
if grep -aqF ' Data size= 6015      ' "$W/port.out"; then
  ok "P3 ' Data size= 6015' line present and byte-identical to the native's"
else bad "P3 the ' Data size=' line is missing/different"; fi
port_rungs=$(grep -aoE 'Passed\.\.\. [0-9]+ %' "$W/port.out" | tr '\n' ' ')
nat_rungs=$(grep -aoE 'Passed\.\.\. [0-9]+ %' "$ORACLE/native/CONSOLE.log" | tr '\n' ' ')
if [ -n "$nat_rungs" ] && [ "$port_rungs" = "$nat_rungs" ]; then
  ok "P4 progress rungs are the native's exactly: [$port_rungs] (two on 1.13b; not a discriminator here)"
else bad "P4 progress rungs: port [$port_rungs] vs native [$nat_rungs]"; fi

# ---- W1/W2: the measured window (offline replay of the gdbstub dumps) ------
python3 - "$ORACLE" "$REPO" "$CAT_N" "$DATA_N" <<'PY' && wrc=0 || wrc=1
import sys
oracle, repo, cat_n, data_n = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
st = lambda p: open(p, 'rb').read()
arch = st(oracle + '/state/ARCH.ACB')
code = arch[3:]
flat = st(repo + '/materials/flat/113b_flat1409.bin')
static = flat[0x3208 + 0x9BA0: 0x3208 + 0x9BA0 + 0x2010]
rc = 0
if len(code) != 3997:
    print('  FAIL  payload is %d B, expected 3997' % len(code)); rc = 1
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
want = flat[0x3208 + 0x9BA0: 0x3208 + 0x9BA0 + 0x2010]
rc = 0
m = re.search(r'acb_seed_v113_window\s*\[\s*0x2010\s*\]\s*=\s*\{(.*?)\};', s, re.S)
if not m:
    print('  FAIL  S1 acb_seed_v113_window[0x2010] not found in ac_port.c (inlined)'); rc = 1
else:
    blob = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', m.group(1)))
    if blob == want:
        print('  PASS  S1 acb_seed_v113_window[0x2010] == flat[0x3208+0x9BA0 .. +0x2010] (%d B)' % len(want))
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

# ---- S3/S4: WHERE the seed is installed (fresh init, never the chained path) --
python3 - "$SRCC" <<'PY' && s3=0 || s3=1
import sys, re
s = open(sys.argv[1], encoding='utf-8', errors='replace').read()
pat = r'memcpy\s*\(\s*g113_mem\s*\+\s*39840\s*,\s*acb_seed_v113_window\s*,'
rc = 0
i = s.find('static void session_init(')
if i < 0:
    print('  FAIL  S3 session_init() not found'); rc = 1
else:
    j = s.find('\n}', i)
    if re.search(pat, s[i:j]):
        print('  PASS  S3 session_init() installs acb_seed_v113_window at 39840 in the FRESH init')
    else:
        print('  FAIL  S3 the DEC-window seed is not installed in the fresh-session init -- §F8.62 is back')
        rc = 1
k = s.find('static void g113_seed_image_blobs(void)')
if k < 0:
    print('  FAIL  S4 g113_seed_image_blobs() not found'); rc = 1
else:
    m = s.find('\n}', k)
    if re.search(pat, s[k:m]):
        print('  FAIL  S4 the seed is in g113_seed_image_blobs(): a CHAINED session would '
              'lose its carried window (measured on the v123c twin: ctx_cli C2/K2, ctx_prime)')
        rc = 1
    else:
        print('  PASS  S4 g113_seed_image_blobs() does not re-image the window (chained carry intact)')
sys.exit(rc)
PY
if [ "$s3" = 0 ]; then pass=$((pass+2)); else fail=$((fail+2)); fi

# ---- controls -------------------------------------------------------------
# C1: a one-byte mutation of the oracle MUST break the P1 comparison
cp -p "$ORACLE/native/IN.BIN" "$W/mut.bin"
python3 - "$W/mut.bin" <<'PY'
import sys
p = sys.argv[1]; b = bytearray(open(p, 'rb').read()); b[3946] ^= 0xFF
open(p, 'wb').write(bytes(b))
PY
if ! cmp -s "$W/o/IN.BIN" "$W/mut.bin"; then cok "C1 a one-byte mutation of the oracle is detected by cmp"; else cbad "C1 mutated oracle still compares equal"; fi
# C2: the fixed binary is neither the pre-fix build nor the one-byte SEED MUTANT
pm=$(md5of "$W/o/IN.BIN")
if [ "$pm" != "$PREFIX_MD5" ] && [ "$pm" != "$MUT_MD5" ]; then
  cok "C2 output is neither the pre-fix $PREFIX_MD5 nor the seed mutant $MUT_MD5"
else cbad "C2 output equals a recorded wrong build ($pm)"; fi
# C3: the restore is NOT the input
if ! cmp -s "$ORACLE/native/IN.BIN" "$ORACLE/state/SRC.BIN"; then
  cok "C3 the oracle is a lossy restore, not the input (differs from state/SRC.BIN)"
else cbad "C3 the oracle equals the input -- the truncation never ran"; fi

echo
echo "  PASS=$pass FAIL=$fail controls=$ctrl control-fail=$ctrlfail"
if [ "$fail" = 0 ] && [ "$ctrlfail" = 0 ]; then
  echo "  GREEN: §F8.62 truncated single-file archive closed on 1.13b (native capture, measured window, seed)"
  exit 0
fi
echo "  RED"
exit 1
