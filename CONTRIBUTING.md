# Contributing to the ACB RE repository

The goal of this repository is a byte-for-byte, readable, compilable C transcription of
the ACB archiver (George Buyanovsky, 1994–1997) across its full version ladder, verified
against the native binaries. This file collects the rules that keep the evidence honest.
They were learned the expensive way. What the repository carries: the sources
(`port/`), the methodology and specification documents (`docs/`), and the material
corpus (`materials/`). Every number quoted below is the value its measurement
produced, and every gate recipe below is the method that produced it — reproducible
from this tree and the public corpus it names.

## Truth comes only from native binaries

A claimed fact about the algorithm is true only when it has been measured on the real
`ACB.EXE` (run under QEMU/FreeDOS/CWSDPMI), or derived from such a measurement. A value
produced by a port, a port-based dumper, or an expectation computed out of the code
under test is **not** truth:

* the catalog field, the directory pin and the restored mtime must come from the
  **native lister and the native restorer** (two independent native paths);
* a gate whose expectation is computed from the file under test is a tautology — it
  cannot fail; write the oracle down instead;
* a "pin" printed by a port-based dumper once caused a phantom "structural gap" — the
  native `l`/`r` outputs disagreed with it; never quote the dumper.

## Reproducing a measurement

Every rung has a gate (step 0 has its own comparison gate), and every
gate has **negative controls** that must turn the gate red. Prepare a badge: a
green gate you cannot turn red proves nothing.

* Gates copy the committed sources into a private scratch directory and gate a
  **fresh** build. A binary built earlier is not evidence. Run each gate in its own
  directory — parallel runs that share a scratch path look like failures.
* The time-zone rule is mandatory: `dos_to_time()` ends in `mktime()`; DOS time is
  local time. Pin `touch -d` and the port run in the same `TZ` (POSIX-inverted), read
  the restored mtime as a moment in `TZ=UTC`. A gate that pins and runs in the same TZ
  is self-confirming — it is not a test.
* Before declaring a regression: isolate, re-run in a private directory, re-measure.
  More than once a "regression" was a shared-scratch overwrite.
* A number in a document must be reproducible from this tree. When it comes from a
  measurement harness that is not shipped, the text says so next to the number.

## Commit discipline

* **Explicit `git add` only.** Never `git add -A` and never `git commit -a`. A
  directory that is formally "yours" has already swept in files of a parallel session
  exactly this way. Stage the exact paths of the one logical change;
  then `git status --short` and `git diff --cached --name-only` to prove the stage is
  yours, then commit.
* One logical commit per task; keep unrelated edits out of it.
* **Commit under the project identity, never a personal one.** The repository's
  `user.name` / `user.email` are `ACB RE Team <acb-re@users.noreply.github.com>`;
  the same pair is passed explicitly on the command line
  (`git -c user.name=... -c user.email=... commit`). No personal e-mail, phone,
  home-directory path or OS login belongs in a commit message, an author field,
  a tracked file or a log that is about to be published. The tree is
  checked clean of personal identifiers before every release.
* **Never commit build products or third-party ORIGINAL artifacts.** `.gitignore`
  excludes `*.EXE`, `*.exe`, `*.rar`, `*.zip`, `*.img`, `*.bin`, `*.log`, `*.o`,
  `*.obj`, the build products `ac`, `ac-*`, `acbd*` and `acb`. The material
  layer is the exception, re-included path by path in `.gitignore`: the eight
  md5-verified native `ACB.EXE` rungs under `materials/native_exe/`, the
  native console logs under `materials/v0_dos/ref/`, the step-0 kernel images
  under `materials/v0_symc/ow32/dos32a_out/`, and the author's 1994 sources
  under `materials/src/`. No port binary is tracked: the
  ones under `port/*/acb` are local build artifacts, and `./build.sh` rebuilds
  them and verifies the release pins. The policy is stated in the root
  [`README.md`](README.md) under "What the repository contains" and "Provenance and rights".
* The native reference captures are read-only: they are frozen evidence and are
  never regenerated.

## Language policy

* Everything a GitHub visitor reads — root [`README.md`](README.md), `docs/`, this file —
  is **English**.
* Historical evidence dumps may keep their native body, but must carry an **EN
  summary** on top.
* Code spans are ASCII; Cyrillic is allowed in prose only.

## Acceptance criterion of a step

A step is accepted by its **gates** (encode + decode + negative controls), not by the
md5 of a built binary: a fresh out-of-tree build can differ from a stored binary for
reasons that have nothing to do with behaviour. See [`docs/SPEC.md`](docs/SPEC.md) and
[`docs/GENEALOGY.md`](docs/GENEALOGY.md) for the current ladder picture. The gate
harnesses are not part of the repository; the tallies quoted in the documents are the
measured results they produced.