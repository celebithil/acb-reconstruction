# v0_dos — algorithm (AC 1994 source under Open Watcom 2.0, DOS16 `huge`)

Rung **0b** of the ladder: the **same 1994 source** as
[`port/v0_ac`](../../port/v0_ac/ALGORITHM.md) / [`materials/v0_symc`](../v0_symc/ALGORITHM.md), but
built with a **different real DOS toolchain** — Open Watcom C/C++ 2.0, 16-bit `huge`
model, i386. The point is cross-validation: two independent builds of the same source
producing the same stream means the transcribing model can be dropped.

The *algorithm* is the 1994 AC kernel (associative coding: pre-history trie →
analogy funnel → L/R/K triple → adaptive arithmetic coder with the two weight tables);
this file shows the **rung's own build/run pipeline** and where it differs from the
canonical port. Authoritative record: `README.md` (this directory).

---

## Pipeline

```mermaid
flowchart TD
  SRC["ac.c (29 689 B) = the 1994 source,<br/>minus `extern unsigned _stack = 32767` (Watcom sets the stack in the linker)"] --> BUILD
  SHIM["ac_asm_shim.c (5 974 B):<br/>the 7 asm procedures (Dvc, Dvd, Log2int, Log2ie,<br/>GetBit, SetBit, memmove4) rewritten BIT-FOR-BIT in C<br/>mul32x32 / div64by32 emulation, _pascal ABI preserved"] --> BUILD
  INC["owincl_patches/: patched Open Watcom headers<br/>(alloca pragma, 'unknown platform' beta bugs)"] --> BUILD
  BUILD["wcc -bt=dos -mh -fo=ac.obj -i./owincl_patches ac.c<br/>wcc -bt=dos -mh ... ac_asm_shim.c<br/>wlink system dos option stack=32767 name ac.exe"] --> EXE["ac.exe (MZ, DOS16)<br/>NOT byte-identical to the 1994 EXE (a different compiler)"]
  EXE --> RUN["DOSBox guest: mount the disk, call RUNME.BAT<br/>AC.EXE c &lt;input&gt; dout.ac"]
  RUN --> REPORT["report is written to VIDEO MEMORY, not stdout<br/>(redirection creates a file literally named '&amp;1')"]
  RUN --> MARK["MARK.TXT = 'REACHED-END' proves the batch finished"]
  RUN --> DLOG["DBGLOG.TXT: 12 instrumentation points<br/>fopen+fprintf+fclose ON EVERY INPUT BYTE"]
  DLOG -. "disabling the trace (replace 'DBGLOG.TXT' with 'NUL', 12 sites, algorithm untouched)" .-> FAST["all 4 corpus members finish and give the reference stream byte-for-byte"]
  RUN --> OUT["dout.ac"]
  OUT --> CMP["cmp against ../../port/v0_ac/ref/*.Z (the canonical port's own reference)"]
```

## Algorithm spine (unchanged from `v0_ac`)

```mermaid
flowchart LR
  IN["input frame (≤ frame_size)"] --> FA["funnel_analogies: pre-history trie →<br/>associative set Mp → sort by post-history →<br/>range_step on TPL (match-length symbol)"]
  FA -->|forecast| M["measure/copy_match_run + insert_pointers + adjust_pred_table"]
  FA -->|no forecast| L["process_symbol on TPC (literal byte) + normalize_sum"]
  M --> R["range_renormalize"]
  L --> R
  R --> OUT2["[len bits LE:4][stream]  (Size_out = ((len-1)&gt;&gt;3)+4)"]
```

## The rung's own findings

* **The old "HANG on files > 8 KB" verdict is refuted** (`README.md`). The
  hang is the **cost of the tracing instrumentation**: 12 call sites do
  `fopen("DBGLOG.TXT","a")` + `fprintf` + `fclose` **per input byte**; five
  open/close cycles per byte on an emulated FAT is the "hang". With the trace
  redirected to `NUL` (12 replacements, algorithm untouched) all four corpus members
  finish and give the reference stream byte-for-byte (`ABN.TXT` 3m08s, `RAND.BIN`
  12m03s, `SRC.C` 12m33s — ~28–36 ms per input byte; the cost grows with **input**
  size, not output, so the time is in the outer loop, not the coder).
* `DBGLOG.TXT` localises `RAND.BIN`'s stop between `O3-INIT Ld=4162` and
  `O4-POSTINIT`, i.e. inside `SmC=InitTabAH(&SC,…)` — a **localisation, not a
  diagnosis** (the "livelock in InitTabAH" conclusion cannot be drawn).
* Expected corpus results (all four matched the reference byte-for-byte, without
  tracing): `SMALL.TXT` 43 → 43 B; `ABN.TXT` 6601 → 3142 B; `SRC.C` 26639 → 909 B;
  `RAND.BIN` 20000 → 3947 B.
* The 16-bit model is **not** the model of the real EXE — a fundamental consequence of
  word width (`README.md`, "A FUNDAMENTAL DISCOVERY"): the original `AC_ASM.ASM` is
  `.386p`/`use32`, i.e. a **32-bit protected-mode** application, so the canonical
  comparison is [`port/v0_ac`](../../port/v0_ac/ALGORITHM.md)'s 32-bit build.

## Honest state

* This rung is a **cross-build stand**, not a separate algorithm. It is **not** part
  of the ACB byte gate (its verdict is "same stream as the reference on the whole
  corpus", not a bit-exact EXE); no gate runs it.
* OPEN (from `README.md`): whether the stand needs a time gate; whether to wrap
  `DBGLOG.TXT` in an `#ifdef`.
