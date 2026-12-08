# port/ — the C sources of the version ladder

> Every number here is a measured fact of this tree (file counts:
> `git ls-files`; lines: `wc -l`; functions: the committed census
> `docs/genealogy_functions.tsv`). This file is documentation only: nothing
> builds or reads it, no binary depends on it. The two step-0 stands live
> under `materials/v0_dos/` and `materials/v0_symc/`, each with a step-by-step
> `BUILD.md`; `port/` does not contain them (they are unbuildable in a fresh
> clone).

## Directories

| directory | tracked files | what it is |
|---|---:|---|
| `v0_ac/` | 11 | step 0: readable transcription of the «Monitor» 8/94 article source; the test-corpus inputs themselves are not in the repository — `ref/CORPUS.md` is the link record to the main corpus [zlib-ng/corpora](https://github.com/zlib-ng/corpora) @ `fd01e05b0e8d1736e7178427297f3790402d4bf4` (expected outputs `ref/*.Z`/`*.log` stay) |
| `v101a_acb/ … v200c_acb/` | 73 (8 dirs: 8/8/7/11/9/10/10/10) | the canonical rungs of the ladder |

`port/` tracked total: 85 files (this [`port/README.md`](README.md) is the 85th).
The two old stands are not here (unbuildable outside their DOS/computer
environments, the rungs never needed them): `v0_dos/` (the Open Watcom 16-bit
stand) and `v0_symc/` (the Symantec C++ 6.1 stand; its BIN/LIB are not
distributed for licensing reasons) are materials exhibits under
`materials/v0_dos/` + `materials/v0_symc/`, with `BUILD.md` build
instructions in each.

## How a rung binary is built

Two translation units, one gcc call — in every rung `Makefile`:

    acb: acb.c ac_port.c
        $(CC) -m32 $(CFLAGS) -o $@ $^ $(LDFLAGS)

Canonical flags: `gcc -m32 -O2 -Wall -Wno-unused-variable
-Wno-unused-but-set-variable -DNDEBUG`, link `-lm`. The unused-suppressions are
deliberate: the transcription keeps the original's unused / set-but-unused
variables, so `-Werror` is impossible on principle. `make acb-64` is a
non-canonical test build and matches no pin.

## The flat-file doctrine

> "the committed acb.c / ac_port.c of every rung are the final, self-sufficient
> sources" — the wording in each rung `Makefile`

Each rung's two sources stand on their own: they are not generated from
anything else in the tree. The **binary pins are the drift detector** — the
pins are md5s of freshly built binaries (head of `build.sh`, `PIN=(…)`, "the
pins are the release anchors"), reproduced bit-exactly with gcc 16.2.1 (the
`REFERENCE BUILD ENVIRONMENT` block in `build.sh`).

## Engine anatomy (`ac_port.c`)

- One flat file; layers stacked **p01..p10** as sequential sections between
  banners. The engine "twins" of earlier rungs stay in the file as the
  version-ladder reference, each in its own namespace: `g113_*`, `g117_*`,
  `g123_*`, `g129_*`, `g200_*` (family-per-rung tables: [`docs/GENEALOGY.md`](../docs/GENEALOGY.md)
  §4).
- The CLI (`acb.c`) calls only its own generation's public API
  (`acb_core_*` / `acb113_core_*` / `acb117_core_*` / `acb123_core_*` /
  `acb129_core_*` / `acb200_core_*` — prototypes in the header block of
  `acb.c`); the other twins are intentionally unreferenced from the CLI.
- The active generation is wired to the public entry: in `v200c_acb` the
  2.00c kernel (`g200_*`), in `v129b_acb` the 1.29b kernel (`g129_*`).
- Everything is `static` inside the one TU except the generation's public API;
  there is no pointer-dispatch layer and no separate prototype header.

## Seeds (`acb_seed*.h`)

Frozen `.data` images read off the native binaries — provenance artifacts, not
invented tables. Three classes sit here: (1) the rung's DEC window (`0x2010` B
of static `.data`, re-seeded from the seed before the coder runs — once per
process on 1.01a/1.02c, at every API entry on 1.08b — because the twin uses
the same cells as scratch); (2) the rung's own data island (`acb_seed_117.h` /
`acb_seed_123.h`, 2352/2416 B: messages, the length model's initial-frequency
ladder, Borland RTL cells); (3) the 1.13b-era text/config blobs, which only
the retained `g113` twin consumes — measured, DS `0x9BA0`/`0xC3D4` have zero
references in the 1.17a/1.23c/1.29b/2.00c images; the 1.29b/2.00c binaries
refuse a 1.13b archive at the version gate, and a 1.17a run under the gdbstub
wrote nothing into `DS:0xC3D4`, so re-seeding them is port-only. The seed
headers are additive neighbours, not an include hierarchy: `acb_seed.h` (all
rungs) + `acb_seed_117.h` (v117a+) + `acb_seed_123.h` (v123c+); v108b has no
seed header — its seed data sits inline in `ac_port.c` (the `0x2010` window,
the six weights and the 512-entry template-init array). Byte-equal across
rungs: v129b == v200c for all three seed headers.

## Census (engine layer `ac_port.c`, re-measured)

- functions total **914**; shared names (in ≥2 rungs) **203**; body-identical
  across rungs **146** (the function census; per-pair identity tables:
  [`docs/GENEALOGY.md`](../docs/GENEALOGY.md) §2). The headline pair v129b → v200c has every common
  name body-identical (see the table in [`docs/GENEALOGY.md`](../docs/GENEALOGY.md) §2).
  The census counts the top-level function definitions of the engine TU, so
  static data and the CLI file are outside it (the source-text `family` column
  is a prefix rule — [`docs/GENEALOGY.md`](../docs/GENEALOGY.md) §2 explains how
  it relates to the lineage columns there), and the `sp2` → `srec2` rename is
  binary-neutral but moves the source-text body hashes (6 TSV rows:
  `g123_ctx_encode_decode` / `g123_process_symbol` in v123c, v129b, v200c,
  each ×3).
- Tree size (`wc -l`): `ac_port.c` **38 337** lines, `acb.c` **20 877**, seed
  headers **4 499** — **63 713** tracked lines across those three layers (the
  whole tracked `.c`+`.h` under `port/` is **65 658** lines; the excluded
  corpus inputs include `ref/SRC.C`, a `.C`-suffixed source outside this
  `.c`+`.h` total, so the number stands).
- **52 % of the engine-layer function instances (475 of 914) belong to a group
  whose normalised body is identical across rungs**, and 146 of the 203 names
  shared by two or more rungs are body-identical — deliberate: the rungs keep
  the ladder measurably 1:1, and the genealogy is computed from exactly that
  relation.

## Readability layer (does not touch bytes)

- **Role headers**: one `/* role: name (R#) - purpose */` (or `/* global: … */`)
  comment per static function — canon [`docs/NAMING.md`](../docs/NAMING.md) §3 with the role
  dictionary [`docs/ROLES_ENGINE.md`](../docs/ROLES_ENGINE.md); gated by a role-header check (measured:
  **1452 headers in 17 files, 0 violations**; the two `v0_dos` transcription
  files are counted-but-exempt and are not part of the figure).
  In `--identifiers` mode the check is clean: `port/*.c` and `port/*.h` are
  pure ASCII, and no string literal in them carries Cyrillic.
- **Advisory static analysis**: clang `--analyze` over the 16 rung translation
  units (cppcheck when installed). NOT a gate, never called by `build.sh`.

## DON'T (each of these can move the binary pins / the recorded lineage)

- renames or reordering of functions/identifiers — even a pure rename changes
  `.strtab` and the build-id, hence the md5 (measured twice);
- edits to string literals (one stderr string edit moved two pins);
- new prototypes/declarations/includes, changed TU boundaries or composition,
  regenerated seeds — any change of the compiler input can change the inlining
  decisions of `-O2` and therefore the pinned md5s;
- `-Werror` in the canonical flags or "fixing" analyzer findings silently in
  the canonical sources.
