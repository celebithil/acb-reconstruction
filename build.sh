#!/usr/bin/env bash
# =============================================================================
# re_acb — root build entry point
#
# Builds every CANONICAL port target from the committed sources, verifies the
# freshly built binaries against the repository's pinned md5s, then prints a
# summary of what has been verified and where the measured outcomes are.
#
# Canonical targets (all gcc -m32, see each port's own Makefile):
#
#     port/v0_ac/ac        the 1994 associative-coding kernel (step 0)
#     port/v101a_acb/acb      1.01a   port/v102c_acb/acb   1.02c   port/v108b_acb/acb   1.08b
#     port/v113b_acb/acb      1.13b   port/v117a_acb/acb   1.17a   port/v123c_acb/acb   1.23c
#     port/v129b_acb/acb      1.29b   port/v200c_acb/acb   2.00c
#
# Also built: the three v0 cross-checks `port/v0_ac/{ac-clang,ac-16,ac-16-clang}`.
# They are NOT release anchors (nothing pins them), but the step-0 comparison
# gate RUNS them as inputs and never builds them — it asserts gcc == clang on
# the -m32 model and the same for the 16-bit model.  Leaving them out of this
# script made `make clean` + `./build.sh` produce a tree where that gate goes
# red on the missing `port/v0_ac/ac-clang`, which is exactly the
# hand-built-artifact dependency this script exists to remove.
#
# NOT built here (they are NOT canonical Linux targets; they are materials/
# exhibits, not work):
#     the two step-0 stands — `materials/v0_dos/` (Open Watcom 16-bit DOS) and
#     `materials/v0_symc/` (Symantec C++ 6.1), each with its own BUILD.md.
#     The compiler cargo (Symantec BIN/LIB) is not in the tree for licensing.
#     Nothing in a fresh clone builds them via this script — they are rebuilt
#     by hand per their BUILD.md.
#     port/*/acb-64 non-canonical 64-bit builds (`make acb-64`) — for testing,
#                   they do NOT match the 32-bit real EXE on adversarial data.
#
# PREREQUISITES
#     required : gcc with 32-bit support  (Debian/Ubuntu: `gcc` + `gcc-multilib`;
#                                             Fedora: `gcc` + `glibc-devel.i686`)
#                clang with 32-bit support (the step-0 cross-check binaries above;
#                                             Debian/Ubuntu: `clang`)
#                make, bash, python3       (gates; python3 >= 3.6)
#     optional : qemu-system-i386           (only to RE-CAPTURE native oracles;
#                                             not needed to run the gates)
#     optional : Open Watcom / Symantec C++ (only for the two step-0 stands
#                under materials/, rebuilt by hand per their BUILD.md)
#
# REFERENCE BUILD ENVIRONMENT — the environment under which the current pins
# were reproduced bit-exactly:
#     gcc        16.2.1 20260810 (Arch Linux package 16.2.1+r23+gd564253eb6c8-1;
#                32-bit targets via gcc-multilib, same version)  (--dumpversion = 16)
#     clang      23.1.4 (only the step-0 cross-check binaries depend on it)
#     make       4.4.1
#     bash       5.3.20
# There is NO in-repo toolchain pin: on a foreign host a different gcc major
# version can change the binaries.  If a pin ever moves on a healthy tree,
# diff the toolchain first (gcc --version against the block above); a pin
# move is a deliberate act, never a silent source adaptation.
#
# Usage:  ./build.sh [--no-pins]     --no-pins skips the md5 pin comparison
# =============================================================================
set -u

REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
cd "$REPO"


NO_PINS=0
[ "${1:-}" = "--no-pins" ] && NO_PINS=1

die() { echo "BUILD-FAIL: $*" >&2; exit 2; }

# --- prerequisites -----------------------------------------------------------
command -v gcc >/dev/null || die "gcc not found"
command -v make >/dev/null || die "make not found"
if ! printf 'int main(void){return 0;}' | gcc -m32 -x c - -o /dev/null 2>/dev/null; then
  die "gcc -m32 fails: install gcc-multilib (Debian/Ubuntu) or glibc-devel.i686 (Fedora)"
fi
command -v clang >/dev/null || die "clang not found (needed for the step-0 cross-check builds: the clang targets of port/v0_ac; the gate does not build them)"
if ! printf 'int main(void){return 0;}' | clang -m32 -x c - -o /dev/null 2>/dev/null; then
  die "clang -m32 fails: the step-0 gate needs a 32-bit clang build (install clang + gcc-multilib)"
fi

# --- pinned md5s (the pins are the release anchors) --------------------------
# port/v0_ac/ac is NOT pinned as a release anchor: its equality is decided by
# the step-0 comparison gate.  That gate does not build anything — it runs
# whatever binaries it is given and fails when `port/v0_ac/ac-clang` is absent —
# so the four v0_ac builds below are this script's job, not the gate's.
declare -A PIN=(
  [port/v101a_acb/acb]=c596fc9a7caa0c39f9116d2a368dfa69
  [port/v102c_acb/acb]=8a50e2c3daf181efbc042cb62155a7b5
  [port/v108b_acb/acb]=7ae6e966c6615a61da341a9afba40e85
  [port/v113b_acb/acb]=64528f13878e624448689d897ab8aaf4
  [port/v117a_acb/acb]=e8e186db3249cb1059e612a2425a62cb
  [port/v123c_acb/acb]=635d666bb2c5c1d34583736d84b426dd
  [port/v129b_acb/acb]=3f421eb2ba03d1048344e2c90b566f52
  [port/v200c_acb/acb]=ed0020bb45ff92d8e45a6605a2018d2f
)

echo "================================================================"
echo " re_acb build — canonical targets (gcc -m32) + v0 step-0 cross-checks"
echo " repo: $REPO"
echo "================================================================"

TARGETS=( "port/v0_ac:ac" "port/v0_ac:ac-clang" "port/v0_ac:ac-16" "port/v0_ac:ac-16-clang" \
          "port/v101a_acb:acb" "port/v102c_acb:acb" "port/v108b_acb:acb" \
          "port/v113b_acb:acb" "port/v117a_acb:acb" "port/v123c_acb:acb" "port/v129b_acb:acb" \
          "port/v200c_acb:acb" )

rc_total=0
for t in "${TARGETS[@]}"; do
  dir="${t%%:*}"; tgt="${t##*:}"
  printf '  %-18s make %-5s ... ' "$dir" "$tgt"
  if out=$(make -C "$dir" "$tgt" 2>&1); then
    echo "ok"
  else
    echo "FAIL"; echo "$out" | sed 's/^/      /'; rc_total=1
  fi
done

# --- pin check ---------------------------------------------------------------
if [ "$NO_PINS" = 0 ]; then
  echo "----------------------------------------------------------------"
  echo " pin check (release anchors)"
  pins_ok=0; pins_bad=0
  for f in "${!PIN[@]}"; do
    [ -f "$f" ] || { printf '  %-18s MISSING\n' "$f"; pins_bad=$((pins_bad+1)); continue; }
    got=$(md5sum "$f" | cut -d' ' -f1)
    if [ "$got" = "${PIN[$f]}" ]; then
      printf '  %-18s %s  ok\n' "$f" "$got"; pins_ok=$((pins_ok+1))
    else
      printf '  %-18s %s  MISMATCH (expected %s)\n' "$f" "$got" "${PIN[$f]}"; pins_bad=$((pins_bad+1))
    fi
  done
  echo " pins: $pins_ok ok, $pins_bad mismatch"
  [ "$pins_bad" = 0 ] || { echo " NOTE: a pin mismatch means the built bytes are not the released bytes —"; \
                           echo "       check the compiler version before treating it as a code regression."; rc_total=1; }
fi

# --- behaviour summary -------------------------------------------------------
cat <<'EOF'
----------------------------------------------------------------
 behaviour: every rung is cross-checked against its native release by a
 protocol gate, a multi-member gate and the 58-member corpus run; the
 measured outcomes are tabulated in docs/CORPUS_RUNS.md. The pins above are
 what make the built bytes the released bytes.
EOF

echo "================================================================"
[ "$rc_total" = 0 ] && echo " BUILD OK" || echo " BUILD PROBLEMS (see above)"
exit "$rc_total"
