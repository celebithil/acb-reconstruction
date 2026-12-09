#!/usr/bin/env bash
# tools/check_genealogy_tsv.sh - falsifiability for docs/genealogy_functions.tsv:
# regenerate the census into a temp file and diff against the committed one.
# Exit 0 = the TSV matches the sources; 1 = stale (rerun
# `python3 tools/port_function_census.py` and commit).
set -u
REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO"
TMP=$(mktemp /tmp/opencode/genealogy.XXXXXX.tsv)
python3 tools/port_function_census.py --tsv "$TMP" >/dev/null || exit 2
if cmp -s "$TMP" docs/genealogy_functions.tsv; then
  echo "genealogy TSV: OK ($(wc -l < docs/genealogy_functions.tsv) rows)"
  rm -f "$TMP"; exit 0
fi
echo "genealogy TSV: STALE - regen with: python3 tools/port_function_census.py"
diff docs/genealogy_functions.tsv "$TMP" | head -10
rm -f "$TMP"; exit 1
