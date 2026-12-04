# CORPUS.md — the step-0 test corpus and its link record

> The four 1994 corpus files that lived in this directory are not part of the
> tree. This file is the link record that ships in their place.

## Main corpus

The stand's test corpus is now the **main corpus** —
[zlib-ng/corpora](https://github.com/zlib-ng/corpora), a public GitHub
repository with the standard benchmark layout (`artificial/`, `calgary/`,
`canterbury/`, `large/`, `silesia/`, plus `neuro/`, `snappy/`,
`miscellaneous/`). Out of repository by design:

```sh
git clone https://github.com/zlib-ng/corpora ../corpora
```

A fresh-clone reader drives the stand over that corpus exactly as the corpus
driver does it: per file, compress,
restore, byte-compare. The full measured matrix of every port over this
corpus is in [`docs/CORPUS_RUNS.md`](../../../docs/CORPUS_RUNS.md) (one
table per port, corpus pinned to a recorded commit).

## Legacy members (1994) — no longer shipped

| file | size (B) | md5 |
|---|---:|---|
| `ABN.TXT` | 6 601 | `02bfb721cb19d77e4a208375b5f89ead` |
| `RAND.BIN` | 20 000 | `68fa9c24259984cde6ffda35c1393eea` |
| `SMALL.TXT` | 43 | `9e107d9d372bb6826bd81d3542a419d6` |
| `SRC.C` | 26 639 | `273640ac2b4b4556f1139f4e41a57c01` (= the 1994 original source, tracked at `materials/src/AC.C`) |

The guest-image recipe in [`BUILD.md`](../BUILD.md) (§2, the `CORPUS/`
mcopy step) now points at the cloned main corpus instead; the historical
16-bit acceptance results (per-member DOS sizes/CRCs) stay as recorded
history in [`BUILD.md`](../BUILD.md) §4 and [`README.md`](../README.md).
