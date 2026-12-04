# ACB — a byte-exact, readable C reconstruction of the Buyanovsky archiver ladder

ACB (Associative Coder of Buyanovsky) is a high-compression statistical archiver
written by George Buyanovsky, Alma-Ata, 1994–1997, distributed by the author as
shareware. This repository carries the result: **every rung of the ACB version
ladder transcribed into clean, readable, compilable C, verified against the
native `ACB.EXE` binaries**, plus the methodology documents that make the
verification reproducible, plus the material corpus the work is anchored to.

## What the repository contains

- **`port/`** — the work itself ([directory index](port/README.md)). Eight
  version rungs (`port/v101a_acb` …
  `port/v200c_acb`), each with `acb.c` (the archiver) and `ac_port.c`
  (the prediction engine / ACP layer), seed data (a dedicated header where the
  rung splits it out of `ac_port.c`), a per-rung `Makefile` and
  `ALGORITHM.md`, plus the measured `ENGINE_MAP_<rung>.md` / `.tsv` — the
  released binaries are the md5-pinned **build
  products**: `./build.sh` rebuilds all eight and verifies the pins
  bit-exactly (the binaries under `port/*/acb` are local build artifacts,
  not committed). The verbatim layer `port/v0_ac` keeps the origin material
  byte-exact (the 1994 `AC.C` transcription basis). The two deeper origin
  stands — the Open Watcom DOS16 build and the Symantec C++ 6.1
  environment — live under `materials/v0_dos/` and `materials/v0_symc/`
  as materials exhibits, each with a step-by-step `BUILD.md`; the
  Symantec compiler BIN/LIB is not part of the repository (licensing).
- **`docs/`** — specification and methodology: the ladder/framework spec
  (`SPEC.md`), the algorithm document, the engine genealogy with the per-pair
  function identity census (`GENEALOGY.md` + `genealogy_functions.tsv`), the
  naming canon (`NAMING.md`, `ROLES_ENGINE.md`), the container format note
  (`CTX_CONTAINER.md`) and the measured register (the full-corpus runs, the FEC
  geometry and the per-rung header/record measurements). A measurement that
  belongs to one rung's own image stays with the rung: the 1.17a image
  provenance — its size and md5, the addressing convention and the
  native-to-port correspondence — is in
  [`port/v117a_acb/ENGINE_MAP_117a.md`](port/v117a_acb/ENGINE_MAP_117a.md). The
  generated index is [`docs/README.md`](docs/README.md).
- **`materials/`** — the material corpus: the eight native `ACB.EXE` rungs
  (md5-pinned, `materials/native_exe/`), the author's original 1994 sources
  (`materials/src/AC.C`, `materials/src/AC_ASM.ASM` — kept byte-exact as the
  author left them, contacts header included), the author's documentation
  (`materials/docs/`), academic third-party papers, and the press page renders
  (`materials/docs/monitor94/`, `materials/docs/acb_cz_pages/`).

### The version ladder

| Rung | Copyright date | Native size | Native md5 | Port |
|------|----------------|------------:|------------|------|
| 1.01a | 1995-03-09 | 55,525 B | `f5561564…` | `port/v101a_acb` |
| 1.02c | 1995-04-12 | 54,945 B | `2779810d…` | `port/v102c_acb` |
| 1.08b | 1995-06-30 | 68,833 B | `5bdce4da…` | `port/v108b_acb` |
| 1.13b | 1995-08-22 | 70,289 B | `48e39381…` | `port/v113b_acb` |
| 1.17a | 1996-02-15 | 71,041 B | `bf36f564…` | `port/v117a_acb` |
| 1.23c | 1996-06-23 | 72,577 B | `80518b49…` | `port/v123c_acb` |
| 1.29b | 1996-11-30 | 71,817 B | `b8a8a87d…` | `port/v129b_acb` |
| 2.00c | 1997-04-25 | 71,849 B | `277af972…` | `port/v200c_acb` |

Each rung's native binary is `materials/native_exe/<rung>/ACB.EXE`; the size and
the md5 in the table are that file's, nothing else's. The rung's **port** binary
is a build product: `./build.sh` rebuilds it from `port/<rung>/` and checks it
against the release anchor, so the port column carries no stored bytes, only the
source directory and the anchor printed below.

The rung binaries rebuilt from the published sources are md5-pinned and gated
by `./build.sh` (pins), and each rung's behaviour over the whole corpus is
tabled in [`docs/CORPUS_RUNS.md`](docs/CORPUS_RUNS.md). The eight natives under `materials/native_exe/` are
md5-pinned in `materials/MANIFEST.md5` and agree with the table above; the
correspondence chain (which
distribution container carried which rung) is recorded in
[`materials/INDEX.md`](materials/INDEX.md). Every corpus run invoked the rung's release anchor — the
same md5 `./build.sh` verifies; the step-0 row is the one exception, because
step 0 is checked by the comparison gate rather than pinned. The
per-port reports name that binary.

## Repository layout

Folders this repository has, and what each carries:

```mermaid
flowchart TD
  ROOT["re_acb/ - repository root"]

  D["docs/<br/>20 files: SPEC / ALGORITHM / GENEALOGY<br/>NAMING / ROLES_ENGINE / format notes<br/>CORPUS_RUNS + nine corpus reports"]
  P["port/<br/>the reconstruction: v0_ac + 8 rungs<br/>v101a / v102c / v108b / v113b<br/>v117a / v123c / v129b / v200c"]
  M["materials/<br/>source material: native_exe / docs / papers<br/>cosci / src / v0_dos / v0_symc"]
  F["root files<br/>build.sh / Makefile / README.md<br/>CONTRIBUTING.md / LICENSE / NOTICE"]

  ROOT --> D
  ROOT --> P
  ROOT --> M
  ROOT --> F

  classDef tracked fill:#e6f4ea,stroke:#1e8e3e,color:#0b3d1c
  class D,P,M,F tracked
```

## Building

```sh
make          # delegate to ./build.sh: build every canonical target from scratch
make pins     # print the eight release md5 anchors (the pinned rung binaries)
make dist     # a tarball of the tree (see Makefile)
```

`./build.sh` builds the eight rungs in a scratch tree with the host compiler and
then checks the pin table — the md5 of each rebuilt binary against the stored
value (the pin set is
`c596fc9a v101a · 8a50e2c3 v102c · 7ae6e966 v108b · 64528f13 v113b ·
e8e186db v117a · 635d666b v123c · e0d0a6d6 v129b · ed0020bb v200c`).
`make check` rebuilds the port and verifies the release anchors (`./build.sh`).

## Entry points for reading

1. [`docs/README.md`](docs/README.md) — the document index with an explicit type classification
   (what is a spec you may rely on, what is a measured register, what is a
   methodology rule).
2. [`docs/SPEC.md`](docs/SPEC.md) — the public specification of the ladder and formats.
3. [`docs/GENEALOGY.md`](docs/GENEALOGY.md) — how the eight versions relate (shared names,
   body-identical functions, per-pair identity tables).
4. [`docs/ALGORITHM.md`](docs/ALGORITHM.md) / [`port/v200c_acb/ALGORITHM.md`](port/v200c_acb/ALGORITHM.md) — the algorithm itself.
5. [`materials/EMULATION.md`](materials/EMULATION.md) — running the natives and the rebuilds: QEMU and DOSBox
   recipes, how the disk images are built, and the md5 each step must reproduce.
6. [`docs/CORPUS_RUNS.md`](docs/CORPUS_RUNS.md) and its nine `docs/corpus_runs/` reports — every port
   over all 58 data files of the public
   [zlib-ng/corpora](https://github.com/zlib-ng/corpora) corpus: the link, the
   pinned commit `fd01e05b0e8d1736e7178427297f3790402d4bf4`, and one full per-file table per version.

## Provenance and rights

- ACB and all its versions are © George Buyanovsky (1994–1997), distributed by
  the author as shareware. The eight `ACB.EXE` rungs and the author's original
  sources (`materials/src/*`) are committed **as-is**; nothing in them was
  edited or anonymised.
- Third-party documents (the Lambert 1999 M.Sc. thesis, the Skopal article,
  the Holub lecture slides, the Czech ACB documentation, the Valach thesis)
  are © their authors; their original PDFs are tracked under `materials/papers/`,
  alongside their text renders. The 1994 «Monitor» article is included as ten
  md5-pinned page renders (`materials/docs/monitor94/`); the whole-issue scan
  is not reproduced here.
- The reconstruction itself (everything under `port/` and the methodology
  documents) was produced by a reverse-engineering effort guided by
  byte-exact native verification; see [`CONTRIBUTING.md`](CONTRIBUTING.md) for the discipline
  rules that keep the evidence honest.
- That reconstruction — the C sources under `port/`, the documents under `docs/`
  and the root files — is dedicated to the public domain under **CC0 1.0
  Universal** ([`LICENSE`](LICENSE)). The dedication covers this repository's own
  work only: `materials/` is source material and is not relicensed
  ([`NOTICE`](NOTICE)).

## Repository facts

- 449 tracked files, ≈34.0 MiB of tracked bytes (35.6 MB): the materials corpus
  ≈27.5 MiB (the two page-render sets ≈13.9 MiB, the `materials/papers/` scans ≈11.3 MiB,
  the two v0 stands ≈0.62 MiB, the natives ≈0.51 MiB, `cosci` ≈0.46 MiB, `src`
  ≈0.03 MiB and the remaining pages), port sources and rung documents ≈6.09 MiB
  incl. the ≈0.10 MiB step-0 stand, docs ≈0.38 MiB incl.
  [`docs/CORPUS_RUNS.md`](docs/CORPUS_RUNS.md) and its reports, and root files
  ≈0.04 MiB.
  The step-0 test-corpus **inputs** are not part of the repository (the three
  `CORPUS.md` link records stand in their place);
  the main test corpus is the public
  [zlib-ng/corpora](https://github.com/zlib-ng/corpora) repository at commit
  `fd01e05b0e8d1736e7178427297f3790402d4bf4`, and
  every port's full-corpus run is tabled in [`docs/CORPUS_RUNS.md`](docs/CORPUS_RUNS.md).
- Nothing outside this tree is needed to build or read it: the corpus
  inputs are fetched by the public link above, and every build product the
  tree ships is produced by `./build.sh`. The measurement gates and capture
  harnesses are not part of the repository; the numbers they produced are
  quoted as measured results, not as a runnable recipe.
