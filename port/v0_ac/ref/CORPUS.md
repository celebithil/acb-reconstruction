# CORPUS.md — where the step-0 test corpus lives

> The step-0 test-corpus **input** files are not part of this repository —
> this file is the link record to them and re-aims v0 at the main corpus. The
> expected outputs (`ABN.Z … SRC.Z`) are in this directory; the inputs are
> not.

## Main corpus

The step-0 acceptance corpus is the **main corpus** —
[zlib-ng/corpora](https://github.com/zlib-ng/corpora) at commit
`fd01e05b0e8d1736e7178427297f3790402d4bf4`, a public GitHub
repository with the standard benchmark layout (`artificial/`, `calgary/`,
`canterbury/`, `large/`, `silesia/`, plus `neuro/`, `snappy/`,
`miscellaneous/`). It is out of repository by design; clone it next to the
checkout (the gate layer expects `../corpora` relative to the repo root):

```sh
git clone https://github.com/zlib-ng/corpora ../corpora
```

The step-0 gate drives `port/v0_ac/ac` (canonical `gcc -m32`) over that
corpus and records per-file round-trip results in a manifest of the step-0
gate format (the gate layer; the statuses
`OK`/`DIFF_BUILD`/`ABORT`/`TIMEOUT`/`ERROR`/`STRADDLE` are its vocabulary).
The same layout is what the gate already ran
against its local canterbury-49 copy; the GitHub repository is the
canonical source of record for that corpus.

The measured full-corpus matrix of **every port** over this corpus — one
result table per port, corpus pinned to a recorded commit, the raw
per-port manifests not reproduced here — is in
[`docs/CORPUS_RUNS.md`](../../../docs/CORPUS_RUNS.md).

## Legacy step-0 members (1994)

The original four step-0 members are listed here with their sizes and md5s
(the inputs themselves are not in the repository):

| file | size (B) | md5 |
|---|---:|---|
| `ABN.TXT` | 6 601 | `02bfb721cb19d77e4a208375b5f89ead` |
| `RAND.BIN` | 20 000 | `68fa9c24259984cde6ffda35c1393eea` |
| `SMALL.TXT` | 43 | `9e107d9d372bb6826bd81d3542a419d6` |
| `SRC.C` | 26 639 | `273640ac2b4b4556f1139f4e41a57c01` (= the 1994 original source, tracked at `materials/src/AC.C`) |

Historical acceptance against the four (per-member md5/CRC, wall times) is
recorded as history in the stands' READMEs ([`materials/v0_dos/README.md`](../../../materials/v0_dos/README.md),
[`materials/v0_symc/README.md`](../../../materials/v0_symc/README.md)); the tracked expected outputs `ABN.Z … SRC.Z`
here remain the byte references of those historical runs.
