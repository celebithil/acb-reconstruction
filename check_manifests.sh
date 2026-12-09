#!/usr/bin/env bash
# =============================================================================
# re_acb — run `md5sum -c` over EVERY checksum manifest in the tree
# (release packaging, ход 487, 2026-10-28)
#
#   ./check_manifests.sh
#
# WHY THIS EXISTS
#   README.md ("Acceptance rules" §7) makes `md5sum -c` the reverse check of
#   every correction marker.  That check was done for the two ROOT manifests
#   (`ref_real/MANIFEST.md5` 15/15, `materials/MANIFEST.md5` 29/29) and for no
#   other, while the tree carries **77** of them.  RE-MEASURED at ход 720
#   (2026-11-02): **61 intact, 16 NOT intact** — **5 246** OK entries and 97 bad
#   ones.  The hod-487 numbers ("33 of them, 17 intact, 3 425 OK") are the
#   SNAPSHOT of 2026-10-28, kept here as history: the tree has since gained
#   **44** manifests (measured: manifests whose ADD commit is on/after
#   2026-10-29), the broken COUNT stayed 16 and the bad-entry count stayed 97,
#   so the denominators moved and the drift did not.  RE-MEASURED AGAIN at
#   ход 730: **62 intact, 15 NOT intact** — **5 247** OK entries and 96 bad
#   ones.  The one manifest that LEFT the broken set is
#   `pinned/many300/MD5SUMS.txt`: its single stale `./README.md` line recorded
#   the `fa212f2` revision of a documentation file that `b31d17e` edited (one
#   line, `port/v123c_acb` -> `port/v200c_acb`), i.e. a catch-up, not a codec defect.
#   Two shapes:
#
#     * content drift — the manifest was written BEFORE the file's last edit,
#       so its recorded md5 is a real but OLDER revision (demonstrated by
#       matching the recorded md5 against `git show <commit>:<file>` for the
#       file's own history: e.g. `pinned/memsize/run_memsize.sh` records the
#       hod-298 revision while the tree holds hod-300);
#     * staging paths — the manifest lists files under `OUT/` and `VER/`
#       directories that were consumed and never committed
#       (`ref_real/stair/113b/version_gate/`,
#       `verify/qemu200c/captures/pinned/many300/SOURCE_MD5SUMS.txt`).
#
#   Both are reported, neither is auto-fixed: regenerating a manifest rewrites
#   frozen evidence, which is an [OWNER-DECISION] (RELEASE_CHECKLIST.md).
#
# TWO TRAPS THIS SCRIPT EXISTS TO AVOID
#   1. LOCALE.  `md5sum -c` is localised on this host: it prints `: ЦЕЛ` and
#      `: ПОВРЕЖДЁН`, not `: OK` / `: FAILED`.  A counter that greps `: OK$`
#      without LC_ALL=C reports 0 OK / 0 BAD on a tree where nothing matches —
#      it looks like a clean bill of health.  LC_ALL=C is set below.
#   2. CWD.  Manifests store paths RELATIVE TO THEIR OWN DIRECTORY
#      (`ref_real/MANIFEST.md5` -> `cd ref_real`; `pinned/rec28/MD5SUMS.txt`
#      -> `cd pinned/rec28`).  Checking them from the repository root reads
#      nothing and reports "N listed files could not be read".
# =============================================================================
set -u
export LC_ALL=C

REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
cd "$REPO"

# The manifest set is enumerated from the index, never from a hard-coded list:
# a new manifest must be picked up without editing this script.
mapfile -t MANS < <(git ls-files | grep -iE 'MD5SUMS\.txt$|MANIFEST\.md5$' | sort)

ok_total=0; bad_total=0; bad_mans=0
printf '%-66s %6s %6s  %s\n' "manifest" "OK" "BAD" "verdict"
printf -- '------------------------------------------------------------------------\n'
for m in "${MANS[@]}"; do
  d=$(dirname "$m"); b=$(basename "$m")
  out=$(cd "$d" && md5sum -c "$b" 2>&1); rc=$?
  nok=$(printf '%s\n' "$out" | grep -c ': OK$')
  # three distinct failure shapes, all counted:
  #   ": FAILED$"        present but different bytes
  #   "FAILED open or read" / "could not be read"   listed but absent
  #   "improperly formatted"                          the manifest itself is broken
  nbad=$(printf '%s\n' "$out" | grep -cE ': FAILED$|FAILED open or read|improperly formatted')
  ok_total=$((ok_total + nok)); bad_total=$((bad_total + nbad))
  if [ "$rc" = 0 ] && [ "$nbad" = 0 ]; then v="intact"
  else v="NOT INTACT  (rc=$rc)"; bad_mans=$((bad_mans + 1)); fi
  printf '%-66s %6s %6s  %s\n' "$m" "$nok" "$nbad" "$v"
  # never silent: name the offending entries for a manifest that failed
  if [ "$v" != "intact" ]; then
    printf '%s\n' "$out" | grep -vE ': OK$' | grep -vE '^$' | sed 's/^/        /'
  fi
done

echo
echo "=================================================================="
printf ' manifests: %s   intact: %s   NOT intact: %s   OK entries: %s   bad entries: %s\n' \
  "${#MANS[@]}" "$((${#MANS[@]} - bad_mans))" "$bad_mans" "$ok_total" "$bad_total"
echo "=================================================================="
if [ "$bad_mans" != 0 ]; then
  echo "  NOT a codec verdict: this is provenance drift in the manifests"
  echo "  themselves (see the header).  The root pair is the primary control:"
  echo "    ( cd ref_real   && md5sum -c MANIFEST.md5 )   expect 15/15 OK"
  echo "    ( cd materials  && md5sum -c MANIFEST.md5 )   expect 334/334 OK (live count as of hod 838, after two 0-byte ampersand-one DOS-redirect artifacts were retired; 336 at the hod-835 tree, 335 at the hod-831 tree; the per-hod breakdown above is the pre-831 arithmetic and no longer composes)"
  exit 1
fi
exit 0
