# Project documentation — index

This is the entry page of `docs/`: 11 files at this level (9 documents, this
index, one data table) and nine per-port reports under `corpus_runs/` — 20
files in all.

Everything here answers from this tree alone: the format, the ladder, the
transcription rules and the measured evidence behind them. Each document names
the artefact a number was measured on; the numbers and their md5s are the
evidence.

Document types:

| Type | What it is | How to read it |
|---|---|---|
| **SPEC** | what the format is, what the ladder is, which fields and codes | you may rely on it |
| **VERIFICATION** | measured evidence, census records, acceptance registers | you may rely on it; each number is the value its measurement produced |
| **METHODOLOGY** | naming/style canon, role dictionary, genealogy | rules the transcription is held to |
| **DATA** | generated census tables | regenerate, do not hand-edit |

---

## SPEC — format, ladder, fields

| File | About |
|---|---|
| [`SPEC.md`](SPEC.md) | **The public specification of the ladder and formats** (EN): all rungs with copyright dates, the `(byte2>>3)` format gate and its cross-matrix, key per-rung differences, ladder anomalies and the reference-capture discipline. |
| [`ALGORITHM.md`](ALGORITHM.md) | the algorithm document of the ACB prediction engine. |
| [`CTX_CONTAINER.md`](CTX_CONTAINER.md) | the context-container layout and update law, validity predicate. |

## VERIFICATION — measured evidence and registers

| File | About |
|---|---|
| [`CORPUS_RUNS.md`](CORPUS_RUNS.md) | full-corpus runs: **the index** of the full-corpus matrix — all nine ports (the v0 step-0 kernel + the eight ladder rungs) over the pinned [zlib-ng/corpora](https://github.com/zlib-ng/corpora) @ `fd01e05b0e8d1736e7178427297f3790402d4bf4` (58 files): the corpus link and pinned commit, the method and status vocabulary, the summary matrix and the findings register (the v0 decoder cells: the original's own non-invertibility, reproduced byte for byte against the native EXE; the ≥6 MB `ERROR` class — the open dissection). Each port's full 58-row table is its own report in `corpus_runs/`. |
| [`FEC_GEOMETRY.md`](FEC_GEOMETRY.md) | the verifiable part of ACB's error-protection layer: FCC geometry, password cell, CRC. |
| [`RUNGS_BIT7_CATLEN.md`](RUNGS_BIT7_CATLEN.md) | `cat_len`, bit 7 of byte 1 and record sorting, per rung, measured statically on the flat slices. |

A measurement that belongs to one rung's own image is kept with that rung, not
here: the 1.17a image provenance — its size and md5, the addressing convention
and the native-to-port correspondence — is in
[`port/v117a_acb/ENGINE_MAP_117a.md`](../port/v117a_acb/ENGINE_MAP_117a.md).

### Corpus run reports — one per port (`corpus_runs/`)

Nine reports generated from the same per-port run records as the index above.
Each carries the corpus link and pinned commit, its full 58-file table and the
recounted tally; the columns and the status vocabulary are described in the
[index](CORPUS_RUNS.md).

| File | Port |
|---|---|
| [`corpus_runs/v0_ac.md`](corpus_runs/v0_ac.md) | the step-0 kernel `v0_ac` |
| [`corpus_runs/v101a_acb.md`](corpus_runs/v101a_acb.md) | `v101a_acb` — 1.01a |
| [`corpus_runs/v102c_acb.md`](corpus_runs/v102c_acb.md) | `v102c_acb` — 1.02c |
| [`corpus_runs/v108b_acb.md`](corpus_runs/v108b_acb.md) | `v108b_acb` — 1.08b |
| [`corpus_runs/v113b_acb.md`](corpus_runs/v113b_acb.md) | `v113b_acb` — 1.13b |
| [`corpus_runs/v117a_acb.md`](corpus_runs/v117a_acb.md) | `v117a_acb` — 1.17a |
| [`corpus_runs/v123c_acb.md`](corpus_runs/v123c_acb.md) | `v123c_acb` — 1.23c |
| [`corpus_runs/v129b_acb.md`](corpus_runs/v129b_acb.md) | `v129b_acb` — 1.29b |
| [`corpus_runs/v200c_acb.md`](corpus_runs/v200c_acb.md) | `v200c_acb` — 2.00c |

## METHODOLOGY — naming, roles, genealogy

| File | About |
|---|---|
| [`NAMING.md`](NAMING.md) | the dictionary of readable engine names: §1 rules, §2 the canonical roles (globals, model cells, core functions with their per-rung native addresses, addresses inside names), §3 the canon of the `/* role: … */` headers. |
| [`ROLES_ENGINE.md`](ROLES_ENGINE.md) | engine roles — the R1–R45 ladder (one row per role, canonical name) plus the five roles that have no number. |
| [`GENEALOGY.md`](GENEALOGY.md) | the rung genealogy: the per-pair function-identity tables (the numbers are census-derived; see DATA below). |

## DATA — generated tables

| File | About |
|---|---|
| `genealogy_functions.tsv` | the census the genealogy numbers come from: one row per function per rung (`rung, version, file, family, name, line_start, line_end, body_md5_10`). Regenerate, do not hand-edit. |

---
