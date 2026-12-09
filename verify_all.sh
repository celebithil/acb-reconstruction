#!/usr/bin/env bash
# =============================================================================
# re_acb — run the verification gates (release packaging, ход 484, 2026-10-28)
#
# Runs the GREEN, self-contained gates in ladder order and reports the RED and
# OPEN ones SEPARATELY — a red gate is never silently skipped, and a green run
# is never silently extended to cover a red class.
#
#   ./verify_all.sh            the full green suite (~2 min measured on this host
#                              at ход 738, 2026-11-02; the earlier "~15-25 min"
#                              was a cold-cache estimate)
#   ./verify_all.sh --fast     the quick self-contained subset (~1-2 min)
#
# Design rules (each learned the hard way; see RELEASE_CHECKLIST.md):
#   * every gate gets a PRIVATE work directory — the gates default to shared
#     /tmp/opencode/... and a parallel run overwrites them, which looks exactly
#     like a gate regression;
#   * the built binaries are hashed BEFORE and AFTER: several gates build
#     inside the tree (run_protocol*.sh), and a moved binary must be reported,
#     never discovered later;
#   * expected numbers come from the README "How to verify a port yourself"
#     table, not from memory;
#   * rc=0 is NOT a check.  A gate that exits 0 while its summary marker never
#     appears has read nothing, and a green verdict from a check that read
#     nothing is the one failure mode that looks exactly like success.  So the
#     OBSERVED marker must EQUAL the expected one; a marker that matches
#     nothing is reported as MARKER-NOT-FOUND and counted as a FAIL.  (Until
#     2026-10-28 run_gate accepted rc=0 alone, and six rows printed an empty or
#     mismatched observed value while the run called itself green - see
#     RELEASE_CHECKLIST.md.)
# =============================================================================
set -u

REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
cd "$REPO"

FAST=0
[ "${1:-}" = "--fast" ] && FAST=1

WORK=$(mktemp -d /tmp/opencode/acb_verify_all.XXXXXX) || { echo "no scratch dir" >&2; exit 2; }
export V3_WORK="$WORK/v108b"  V4_WORK="$WORK/v113b"  V5_WORK="$WORK/v117a"
export V6_WORK="$WORK/v6g" V6D_WORK="$WORK/v6d" V6B_WORK="$WORK/v6b"
export W="$WORK/multi"
mkdir -p "$V3_WORK" "$V4_WORK" "$V5_WORK" "$V6_WORK" "$V6D_WORK" "$V6B_WORK" "$W"

BINS=(port/v0_ac/ac port/v101a_acb/acb port/v102c_acb/acb port/v108b_acb/acb port/v113b_acb/acb \
      port/v117a_acb/acb port/v123c_acb/acb port/v129b_acb/acb port/v200c_acb/acb)
snapshot_bins() { for f in "${BINS[@]}"; do [ -f "$f" ] && md5sum "$f"; done; }
snapshot_bins > "$WORK/bins.before"

PASS=0; FAIL=0; SKIP=0
declare -a RESULTS

run_gate() {  # label | marker-regex | expected-full-match | timeout-s | command...
  local label="$1" marker="$2" expect="$3" tmo="$4"; shift 4
  local log="$WORK/$(echo "$label" | tr -c 'A-Za-z0-9._-' '_').log"
  printf '  %-28s ' "$label"
  timeout "$tmo" "$@" >"$log" 2>&1
  local rc=$?
  local seen=""
  # Whitespace is squeezed BEFORE matching: several gates pad their summary
  # numbers ("DEPTH CELLS PASS=25  FAIL=0"), and a double space is not a
  # different verdict.  Doing it here, rather than writing " +" into one
  # marker, means a gate that starts padding tomorrow does not silently stop
  # matching - which is how the 2.00c depth row went blank unnoticed.
  seen=$(tr -s ' ' < "$log" | grep -Eo "$marker" | tail -1 || true)
  if [ "$rc" = 124 ]; then
    printf 'TIMEOUT after %ss\n' "$tmo"; FAIL=$((FAIL+1))
    RESULTS+=("FAIL|$label|timeout $tmo s|$expect")
  elif [ "$rc" != 0 ]; then
    printf 'rc=%s  %-34s (expect %s)\n' "$rc" "$seen" "$expect"; FAIL=$((FAIL+1))
    RESULTS+=("FAIL|$label|rc=$rc $seen|$expect")
  elif [ -z "$seen" ]; then
    printf 'rc=0  %-34s !! MARKER-NOT-FOUND (the gate printed no "expect" line)\n' "<none>"; FAIL=$((FAIL+1))
    RESULTS+=("FAIL|$label|MARKER-NOT-FOUND|<none>|$expect")
  elif [ "$seen" != "$expect" ]; then
    printf 'rc=0  %-34s !! OBSERVED != EXPECTED (%s)\n' "$seen" "$expect"; FAIL=$((FAIL+1))
    RESULTS+=("FAIL|$label|$seen|$expect")
  else
    printf 'rc=0  %s   OK\n' "$seen"; PASS=$((PASS+1))
    RESULTS+=("PASS|$label|$seen|$expect")
  fi
}

echo "================================================================"
echo " re_acb verification — green suite$([ "$FAST" = 1 ] && echo ' (fast subset)')"
echo " private work dir: $WORK"
echo "================================================================"

# ---- step 0 ----------------------------------------------------------------
run_gate "0 compare.py" "Results: [0-9]+ passed, [0-9]+ failed" "Results: 49 passed, 0 failed" 300 \
  python3 verify/compare.py

# ---- step 1.01a ------------------------------------------------------------
run_gate "1.01a protocol" "PASS=[0-9]+ FAIL=[0-9]+" "PASS=28 FAIL=0" 300 \
  bash verify/v101a_acb/run_protocol.sh
run_gate "1.01a version sweep" "PASS=[0-9]+ FAIL=[0-9]+" "PASS=9 FAIL=0" 300 \
  bash verify/gate_matrix/run_gate_sweep_101a.sh
[ "$FAST" = 1 ] || run_gate "1.01a serial parity" "PASS=[0-9]+ FAIL=[0-9]+ \(sections=[0-9]+\)" "PASS=33 FAIL=0 (sections=33)" 300 \
  python3 verify/v101a_acb/serial_parity.py

# ---- step 1.02c ------------------------------------------------------------
run_gate "1.02c protocol" "PASS=[0-9]+ FAIL=[0-9]+" "PASS=11 FAIL=0" 300 \
  bash verify/v101a_acb/run_protocol_102c.sh

# ---- step 1.08b ------------------------------------------------------------
run_gate "1.08b gate" "ENC PASS=[0-9]+ FAIL=[0-9]+" "ENC PASS=11 FAIL=0" 300 \
  bash verify/v108b_acb/run_gate_108b.sh
[ "$FAST" = 1 ] || run_gate "1.08b negative ctrl" "FIRED=[0-9]+ DID-NOT-FIRE=[0-9]+" "FIRED=4 DID-NOT-FIRE=0" 600 \
  bash verify/v108b_acb/run_negative_control.sh

# ---- step 1.13b ------------------------------------------------------------
run_gate "1.13b protocol" "PASS=[0-9]+ FAIL=[0-9]+" "PASS=60 FAIL=0" 300 \
  bash verify/v113b_acb/run_protocol_113b.sh
[ "$FAST" = 1 ] || run_gate "1.13b multi" "MULTI-RECORD LIST: PASS=[0-9]+ FAIL=[0-9]+" "MULTI-RECORD LIST: PASS=7 FAIL=0" 600 \
  bash verify/v113b_acb/run_gate_multi_113b.sh

# ---- step 1.17a ------------------------------------------------------------
run_gate "1.17a gate" "ENC PASS=[0-9]+ FAIL=[0-9]+" "ENC PASS=22 FAIL=0" 300 \
  bash verify/v117a_acb/run_gate_117a.sh
[ "$FAST" = 1 ] || run_gate "1.17a multi" "MULTI-RECORD LIST: PASS=[0-9]+ FAIL=[0-9]+" "MULTI-RECORD LIST: PASS=4 FAIL=0" 600 \
  bash verify/v117a_acb/run_gate_multi_117a.sh

# ---- step 1.23c ------------------------------------------------------------
run_gate "1.23c gate" "ENC PASS=[0-9]+ FAIL=[0-9]+" "ENC PASS=22 FAIL=0" 300 \
  bash verify/v123c_acb/run_gate_123c.sh
[ "$FAST" = 1 ] || run_gate "1.23c multi" "INTEG: PASS=[0-9]+ FAIL=[0-9]+" "INTEG: PASS=25 FAIL=0" 900 \
  bash verify/v123c_acb/run_gate_multi_123c.sh

# ---- step 1.29b ------------------------------------------------------------
[ "$FAST" = 1 ] || run_gate "1.29b gate" "TOTAL PASS=[0-9]+ FAIL=[0-9]+" "TOTAL PASS=66 FAIL=0" 600 \
  bash verify/v129b_acb/run_gate_129b.sh
[ "$FAST" = 1 ] || run_gate "1.29b version gate" "GATE PASS=[0-9]+ FAIL=[0-9]+" "GATE PASS=22 FAIL=0" 600 \
  bash verify/v129b_acb/run_gate_129b_gate.sh

# ---- step 2.00c ------------------------------------------------------------
run_gate "2.00c version gate" "GATE PASS=[0-9]+ FAIL=[0-9]+" "GATE PASS=19 FAIL=0" 300 \
  bash verify/v200c_acb/run_gate_200c_gate.sh
[ "$FAST" = 1 ] || run_gate "2.00c depth (state)" "DEPTH CELLS PASS=[0-9]+ FAIL=[0-9]+" "DEPTH CELLS PASS=25 FAIL=0" 600 \
  bash verify/v200c_acb/run_gate_depth_cells.sh
run_gate "2.00c byte gate" "TOTAL PASS=[0-9]+ FAIL=[0-9]+" "TOTAL PASS=90 FAIL=0" 600 \
  bash verify/v200c_acb/run_gate_200c.sh

# =============================================================================
# RED / OPEN — reported, never run as part of the green suite
# =============================================================================
cat <<'EOF'
----------------------------------------------------------------
 RED / OPEN gates (NOT run above; listed so they are never silent)
   OPEN verify/v200c_acb/run_gate_geom_v.sh      GEOMV-LIST 0/11 (b2 & 7 != 0; §F8.90 — декод каталога
                                              байт-идентичен, остаток читается из КУЧИ натива за V)
   CLOSED at ходы 766–768 (no longer RED/OPEN; listed so the change is not silent):
     verify/v200c_acb/run_gate_wired_decode.sh   CLOSED at ход 766 (67e309c): 4 edits / 3 hunks,
                                              WIRED-DECODE PASS=3 FAIL=0, BYTES10 10/0/0 -- see RELEASE_CHECKLIST.md §3.1
     verify/run_gate_l_guard.sh               CLOSED at ход 767 (c6f45d8): 8 anchors + catlen_V
                                              reversal + cell reorder; controls=8 NOT_A_CONTROL=0 -- see §3.2
     verify/gate_matrix/run_gate_matrix.sh    CLOSED at ход 768 (93ecc09): its one FAIL was the real
                                              v101a cell 101a x 200c, fixed in the port; PASS=98 FAIL=0 INFO=2 GAP=0 -- see §3.3
----------------------------------------------------------------
 STANDALONE GREEN (not counted in the 18 above; run it by hand)
   GREEN verify/v200c_acb/run_gate_preflight.sh  scored=30 PASS=30 FAIL=0
        CLOSED at ход 695: the six red cells were the TRUNCATED side of
        `size(.ACB) == Code size + 3` (re-acquired from the native, two
        boots byte-identical), and `ONE.ACB` left the NOARCHIVE list.
        The class has no red cell now, so its falsifiability rides on the
        gate's own sabotages `V6P_NEG=NOLINE` / `V6P_NEG=WRONGLOG` (both
        measured to go red).  See RELEASE_CHECKLIST.md §3.4.
   GREEN verify/run_gate_catlen15_mutants.sh  mutants rc_all=0: 5 red / 2 inert,
        red mutants=5 distinct killed sets=5
        CLOSED at ход 701 (was in the RED block above): four mutants died with
        `MUTATE-FAIL: 0 occurrences`, because the text they replace is the
        SHIPPED text of both reading paths and ходы 697/699 removed the old
        `V & 0x7fff` spelling.  Re-anchored on `u32 cat_len = V;` (2 sites); m5
        re-anchored on the multi-record writer's unique blank-line block, m7 on
        the single-record writer's `ctx_file_present` line, and m6 re-expressed
        as the deliberate blind-spot mutant (`V` -> `V & 0x7fff`, INERT here
        because this corpus never has `b2 & 7 != 0`; the cover is
        run_gate_geom_v.sh).  See RELEASE_CHECKLIST.md §3.7.
   GREEN verify/run_gate_ctxflag.sh            GATE pass=24 fail=0, declared=6
        red=6 NOT_A_CONTROL=0, 6 distinct first-failing cells (floor 6)
        CLOSED at ход 705 (was in the RED block above): ход 526 collapsed the
        two inline `if (acb200_needs_context(arch)) {` call sites into ONE
        shared prologue, so both anchors read 0 occurrences.  Re-anchored on
        `if (is_ctx && !g200_ctx_path) { context_required(); return 0; }` (1)
        for `nostring`, and on the `r` CALL SITE for `lonly` (keep the call,
        ignore its refusal).  Each mutant kills the cell its header documents:
        ctxB_rc, synth_b0set, synth_b7set, ctxB_bytes, ctxB_eol, r_agrees.
        See RELEASE_CHECKLIST.md §3.6.
   GREEN verify/v200c_acb/run_gate_geom_rules.sh  GEOMR PASS=9 FAIL=0, MUTANTS rc_all=0
        Added at ход 717.  The GREEN cover for §F8.84 rules 1-3 (19-bit geometry,
        size|flags<<24 into the printed size AND Total, the walk bounded by n1
        with the straddling record printed) and §F8.84-T3 (0x0A in EITHER
        printed field becomes CR CR LF).  All four are provable NO-OPS on the 18
        green gates, so nothing in this suite could see them regress;
        run_gate_geom_v.sh covers the class but is RED 0/11 and therefore cannot
        separate "a rule broke" from "the class was already red".  Cells:
        PC byte_08 byte-identical (the comparator can PASS), R1-R6 on byte_03
        (Total bytes, file count, body length, body 0x0D, body 0x0A, common
        prefix >= the floor measured at ход 703).  Five mutants, each killing its
        DECLARED cell.  Expectations are read from the native capture, not copied.
   GREEN verify/run_gate_many300.sh            PASS (all four checks)
        CLOSED at ход 730 (was in the RED block above): the stale pin was a
        MANIFEST CATCH-UP, not a codec defect.  The recorded hash
        5207249ec8b25640ebaf6c67a6a47be1 is EXACTLY the README.md of `fa212f2`
        (the commit that WROTE the pin) and the tree's a1d070c868c0e35047e57b370d174f57
        is EXACTLY the README.md of `b31d17e` (= HEAD); between the two revisions
        there is ONE documentation line, `port/v123c_acb` -> `port/v200c_acb` (the rank
        renumbering).  One manifest line was updated; the other 307 entries are
        byte-identical, and the gate's four real checks now run and pass:
        determinism (5 runs, one md5), 300 records vs the native, the 1.01a
        citizenship control, and the port round trip (cat_len=5100, 300 records).
        Manifest census moves 61/16/5246/97 -> 62/15/5247/96.  Standalone: this
        does NOT add a row to the 18 above.  See RELEASE_CHECKLIST.md §3.8.
----------------------------------------------------------------
EOF

# ---- checksum manifests ----------------------------------------------------
# Report-only, and deliberately OUTSIDE the green count: a manifest that no
# longer matches is provenance drift in the manifest, not a codec verdict, and
# regenerating one rewrites frozen evidence (an [OWNER-DECISION]).  But it must
# never be SILENT — README ("Acceptance rules" §7) makes `md5sum -c` the reverse
# check of every correction marker, and until 2026-10-28 it had only ever been
# run on the two root manifests.
echo "=== checksum manifests (report-only; see check_manifests.sh) ==="
if ./check_manifests.sh > "$WORK/manifests.log" 2>&1; then
  echo "  all manifests intact"; grep -E '^ manifests:' "$WORK/manifests.log" | sed 's/^/ /'
else
  grep -E 'NOT INTACT|^ manifests:' "$WORK/manifests.log" | sed 's/^/  /'
  echo "  !! NOT a codec verdict: provenance drift in the manifests themselves."
  echo "     Per-entry detail: $WORK/manifests.log  (./check_manifests.sh)"
  echo "     Decision: RELEASE_CHECKLIST.md."
fi

# ---- binary movement check -------------------------------------------------
snapshot_bins > "$WORK/bins.after"
echo "=== binary pin check (before vs after) ==="
if diff -q "$WORK/bins.before" "$WORK/bins.after" >/dev/null; then
  echo "  no canonical binary changed during the run"
else
  echo "  !! a canonical binary CHANGED during the run (in-tree build):"
  diff "$WORK/bins.before" "$WORK/bins.after" | sed 's/^/    /'
fi

echo "================================================================"
printf ' GREEN: %d pass, %d fail' "$PASS" "$FAIL"
[ "$FAST" = 1 ] && printf '   (fast subset; long gates skipped)'
# NOTE (ход 746): the RED/OPEN count on the next line is a MANUAL literal that
# must equal the number of rows in the static block above that begin with `OPEN`
# (or `RED`) AND name a `verify/...` script.  The ` RED / OPEN gates` block
# header and the `CLOSED at ...` rows are NOT counted -- the literal would be 2
# and 4 respectively if they were.  Nothing derives it from $RESULTS, and the
# block itself is hand-maintained.  Every other figure in this footer is
# computed.  Deriving the count would change the behaviour of the release
# script, so the fact is recorded instead of trusted.
printf '\n RED/OPEN: 1 (listed above, never counted as green)\n'
echo "================================================================"
for r in "${RESULTS[@]}"; do IFS='|' read -r st l s e <<<"$r"; printf '  %-4s %-28s %-34s %s\n' "$st" "$l" "$s" "$e"; done
echo " logs: $WORK"
[ "$FAIL" = 0 ] || exit 1
exit 0
