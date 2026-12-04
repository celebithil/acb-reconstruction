# v0_symc — algorithm (the 1994 source + the real Symantec C++ 6.1 build)

Rung **v0** of the ladder — the **primary source** of the whole family:
`AC.C` (26 639 B, 1994, author line `Buyanovsky Georgii.(08.08.1994.)`; carries **no
version number** — "0.90" is this project's internal tag) and `AC_ASM.ASM`
(2 385 B, the 7 subroutines `Dvc`, `Dvd`, `Log2int`, `Log2ie`, `GetBit`, `SetBit`,
`memmove4`; directives `.386p`, `use32`).

This directory is the **build/research stand** for that source: the Symantec C++ 6.1
toolchain, the guest images, the probe scripts, and a readable native port `PORT.C`.
The *algorithm* is the 1994 AC kernel ([`port/v0_ac`](../../port/v0_ac/ALGORITHM.md)); the
**canonical byte-exact port** of it is `port/v0_ac`, and the arbiter is
the comparison gate **49/0** (whole step-0 reference corpus, `gcc == clang`, round-trip,
16-bit model, the RAND failure case).

---

## Pipeline (build / validation, this rung's own subject)

```mermaid
flowchart TD
  AC["AC.C (26 639 B) - the 1994 publication, verbatim"] --> TOOL
  ASM["AC_ASM.ASM (2 385 B) - .386p / use32;<br/>Dvc, Dvd, Log2int, Log2ie, GetBit, SetBit, memmove4"] --> TOOL
  TOOL["Symantec C++ 6.1 inside a FreeDOS guest<br/>SC.EXE -mx -o+time AC.C AC_ASM.OBJ  (driver path;<br/>direct SCCX on big files gives a 0-byte .OBJ, errors go to video memory)<br/>AC_ASM.OBJ assembled by Open Watcom wasm"] --> EXE["AC.EXE"]
  EXE --> RUN["QEMU/FreeDOS: qemu/run_ac.sh &lt;batch&gt; &lt;run.bat&gt; &lt;timeout&gt;<br/>waits for DONE on COM1, pulls C:\OUT\*"]
  RUN --> MODELS{"which model actually runs ?"}
  MODELS -->|"16-bit MZ (SC -mx + 16-bit asm translation)"| M16["word = 16 : ABN 56 B / CRC 6C8BD93E,<br/>SRC 7 429 B - a model of the source,<br/>not the shipped program"]
  MODELS -->|"32-bit (source as-is, int=32, asm=32)"| M32["canonical: word = 32<br/>ABN 56 B, SRC 7421 B, SMALL 43 B, RAND abort<br/>= ow32/dos32a_out = the port's model"]
  M32 --> CMP["the comparison gate: port/v0_ac vs this reference - 49/0"]
```

## What the two builds say about the model

* The 16-bit `SC -mx` + wasm-16-asm build gives `ABN.Z` 56 B / `CRC=6C8BD93E`, while the
  canonical port gives `CRC=FE31` on that file: `ABN.Z` from the 16-bit build is
  byte-for-byte equal to the 32-bit **OW32-dos32a** build, so the divergence was in the
  port, not in the toolchain.
* Cause: the original is **not** 16-bit real mode — `AC_ASM.ASM` is `.386p`/`use32`, all
  ACB binaries ship with `CWSDPMI.EXE`, and the toolchain has `LINK386`/`SDX.LIB`/
  `DOSX.LOD`. It is a **32-bit protected-mode** application; `-m32` on the host is the
  faithful model (`word = 32`). `word = 16` is a fundamental (word-width) divergence.
* Two port defects were found and fixed to reach `49/0`: (1) the `FcmpTB` tie-break
  depended on stack/heap layout — fix `(x > y) ? 1 : -1`; (2) `memmove4` copied
  `n * 4` bytes — on a 64-bit host (pointer = 8 B) the upper halves were lost — fix
  `n * sizeof(void *)`.

## How the originals run under QEMU (recorded here, reused by every later rung)

* **v0 (OW dos4g-LE / CauseWay):** the DOS/4G stub does not start under QEMU; the
  working host is **DOS/32A** (`dos32a.exe ac.exe c A.TXT A.Z`).
* **ACB 1.01a/1.17a/2.00c (ready binaries):** they only need `CWSDPMI.EXE` in the same
  directory (`acb.exe b arch.acb file`). DOS/32A does **not** load them (MZ stub with
  self-loading CWSDPMI).

## State of the material

* **Two classes of capture are not interchangeable.** 1.17a and 2.00c were once
  quoted as 58-byte archives (`c123b3cc`, `6d9e603f`); those are withdrawn as
  references. The canonical captures of those rungs are 59/60 bytes and live in the
  1.17a/2.00c oracle sets, with the revoked bytes kept separately as `pin1997.ACB`.
* **The old "non-determinism" verdict is refuted**: 1.17a/2.00c are byte-exact
  deterministic when the input mtime is pinned. The "spread" came from `mcopy`
  **without `-m`**, which re-stamps the mtime that these versions embed in the stream.
* `PORT.C` in this directory is a **readable native port** of the same source
  (experimental artefact), *not* the canonical port and *not* the 1994 original.
* The stand's gauge is "same stream as the reference on the whole corpus"; it is not
  part of the ACB byte gate. The gate that decides equality of the port is the
  comparison gate, **49/0**.
