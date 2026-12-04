# v0_dos — cross-build of the original AC ("0.90" is a project-internal label) under Open Watcom 2.0 (DOS16)

> **"0.90" is this project's internal tag, not a version from the source.**
> `../v0_symc/AC.C` (1994) carries **no version number** — only the date
> `08.08.1994` in its author line. Every other rung of the ladder has a real
> banner version (1.01a … 2.00c); rung 0 does not.

Rung **0b** of the version ladder: the same 1994 publication as in
[`../v0_symc/`](../v0_symc/), but built with a **different real DOS
toolchain** — Open Watcom C/C++ 2.0, 16-bit `huge` model, i386. The point of
this rung is cross-validation: if two independent builds of the same source
produce the same stream, the transcribing model can be abandoned.

This file and [`BUILD.md`](BUILD.md) answer two questions — **what is in the
directory** and **how to reproduce it** — and fix one revised verdict (see
"Status").

## Provenance

| file(s) | what it is |
|---|---|
| `ac.c` (29 689 B) | v0 source for the DOS16 build. The only difference from the original `../v0_symc/AC.C` is that the line `extern unsigned _stack = 32767;` was removed — in Watcom the stack size is set by the linker. Everything else, including `_pascal` signatures and 16-bit types, is preserved. |
| `ac_asm_shim.c` (5 974 B) | 7 asm procedures of the original (`Dvc`, `Dvd`, `Log2int`, `Log2ie`, `GetBit`, `SetBit`, `memmove4`) rewritten **bit-for-bit** in C: 32×32->64 and 64/32 arithmetic is emulated by bitwise operations on `unsigned long` (`mul32x32`, `div64by32`); the `_pascal` calling convention is preserved so that `ac.c` remains untouched. |
| `owincl_patches/stdlib.h`, `owincl_patches/sys/types.h` | patches to Open Watcom headers that work around beta-version bugs (including the `alloca` pragma, "unknown platform"). Committed here so a build does not depend on a temporary directory. |
| `corpus/` | the link record `CORPUS.md`. The 1994 corpus members (`ABN.TXT` 6 601, `SRC.C` 26 639, `SMALL.TXT` 43, `RAND.BIN` 20 000, noise — the same members as `../v0_symc/CORPUS/`) are not part of the tree; their md5s are in the link record. The stand's test corpus is the main corpus [zlib-ng/corpora](https://github.com/zlib-ng/corpora). |
| `ref/` | **the reference of the native port `v0_ac`, not the output of this stand.** The four `*.ac` archives match `../v0_ac/ref/*.Z` byte-for-byte (verified with `cmp`), plus `*.log` — console captures of the port, one per file. Do not confuse: this DOS stand produces **byte-for-byte the same** stream on all four corpus members (verified), so divergence from the reference is not being searched for here — what must be compared is equality. |
| `dosbox.conf`, `db6.conf`, `db7.conf`, `db8.conf`, `dbcap.conf` | DOSBox configs: base `vga/386`; `db6` — DOS 6.22 + UMB + DPMI, pentium, `cycles=max`; `db7` — same without UMB, `core=dynamic`; `db8` — DOS 6.22 + UMB + DPMI, `cycles=3000`, capture directory; `dbcap` — 386 + screen capture. The difference between them is exactly the tuning of the mode in which the DOS program runs at all. |
| `gw/`, `gx/`, `gz/` | contents of the emulated disk (`e:`) for three probe guests: `RUNME.BAT` + markers (`MARK.TXT`, `STEP.TXT`, `SMALL_OU.TXT`) + `DOUT.AC`. Text and scripts only. |
| `edrive/ABN.TXT`, `edrive/OUT.TXT` | text output of one of the guest probes. |

## Rung status: confirmed

The earlier verdict on this rung was "deferred": the Open Watcom DOS16 build
"hangs on files > ~8 KB (SRC.C, RAND.BIN), while matching on ABN.TXT/SMALL.TXT".
**That verdict does not hold: the "hang" is the cost of the tracing
instrumentation, not an algorithmic dead end.** A run with tracing disabled
finishes all four members and matches the reference byte-for-byte.

What the two builds show (committed `ac.c` + `ac_asm_shim.c`, Open Watcom 2.0,
DOSBox, full log below):

| file | bytes | with tracing `DBGLOG.TXT` | without tracing |
|---|---|---|---|
| `SMALL.TXT` | 43 | **OK**, `DOUT.AC` md5 `9d41d3e0...` = `ref/SMALL.ac` | — |
| `ABN.TXT` | 6 601 | did not finish in 150 s; `DBGLOG.TXT` 680 KB, cutoff at `O4-POSTINIT Ld=5235` | **OK in 3m08s**, `DOUT.AC` md5 `7654a0cd...` = `ref/ABN.ac` **byte-for-byte** |
| `RAND.BIN` | 20 000 | did not finish in 150 s; cutoff at `O3-INIT Ld=4162 Lst=25` | **OK in 12m03s** (723 s), `DOUT.AC` md5 `f3d16639...` = `ref/RAND.ac` **byte-for-byte** |
| `SRC.C` | 26 639 | did not finish in 150 s | **OK in 12m33s** (753 s), `DOUT.AC` md5 `a20bd89b...` = `ref/SRC.ac` **byte-for-byte** |

The reason is visible in `ac.c` itself: **12 places** call
`fopen("DBGLOG.TXT","a")` + `fprintf` + `fclose` **on every input byte**
(lines 182, 185, 240, 247, 368, 674, 676, 685, 689, 715, 718 and one more in
the hot branch). Five file open/close cycles per byte on emulated FAT — that
is the "HANG". Verification experiment: replace the string
`"DBGLOG.TXT"` with `"NUL"` in a copy of `ac.c` (12 replacements, the
algorithm untouched) — and `ABN.TXT` passes **and gives the reference stream
byte-for-byte**.

Hence the honest formulation: rung 0b **is not confirmed as broken** — and,
after `SRC.C` finishes, **is confirmed as working on the whole corpus
(4 out of 4, all streams byte-for-byte).** The "needs finishing" status is
lifted; only a time limit remains. Measured speed (without tracing):
43 B — instant, 6 601 B — 3m08s, 20 000 B — 12m03s, 26 639 B — 12m33s,
i.e. ~28–36 ms per input byte. The cost grows with **input** size, not
output (`SRC.C` compresses to 909 B but takes as long as `RAND.BIN` with
3 947 B) — so the time goes to the outer loop, not the coder.
The earlier hypotheses (overflow in `StrFrc2`, pointer comparison in
`BitCmpLn`, errors in `Dvc`/`Dvd`) are **not confirmed by observation**:
with tracing disabled, `ABN.TXT`, `RAND.BIN` and `SRC.C` match the reference
byte-for-byte, and the small input `SMALL.TXT` matches even with tracing
enabled.

`DBGLOG.TXT` itself remains useful: it shows that `RAND.BIN` stops between
the `O3-INIT Ld=4162` mark (ac.c:715) and `O4-POSTINIT` (ac.c:718), i.e.
inside the `SmC=InitTabAH(&SC,...)` call (ac.c:716), and `ABN.TXT` — already
after `O4-POSTINIT`, in the tail of the iteration. This is a localization,
**not** a diagnosis: with tracing disabled the hang does not reproduce, and
the conclusion "livelock in `InitTabAH`" cannot be drawn.

## Reproduction (verified)

The build and run are performed **outside the repository** — nothing in the
directory is rebuilt or dirties the tree.

### 1. Build (Open Watcom 2.0)

```sh
. /opt/watcom/owsetenv.sh          # WATCOM=/opt/watcom, PATH += binl
wcc -bt=dos -mh -fo=ac.obj          -i./owincl_patches ac.c
wcc -bt=dos -mh -fo=ac_asm_shim.obj -i./owincl_patches ac_asm_shim.c
wlink system dos option stack=32767 name ac.exe file ac.obj,ac_asm_shim.obj
```

- `-mh` — huge model, `-bt=dos` — 16-bit DOS target, `stack=32767` —
  the same stack that the original declared in the source.
- The `-3` flag for 16-bit `wcc` **does not exist**
  (`Error! E1073: Invalid option '-m3'`) — it belongs to the
  assembler/32-bit compiler.
- `ac.c` builds with **8 warnings**, matching the committed `ac.err`
  line-by-line: `W120` (ac.c:124, 322, 323), `W102`+`I2003/I2004` (ac.c:148),
  `W124` (ac.c:640), `W106`+`I2003/I2004` (ac.c:800). This is exactly the
  confirmation that the right source is being built.
- `ac_asm_shim.c` builds with **0 errors, 0 warnings**.
- The resulting `ac.exe` is MZ, DOS. Size 59 878 B vs 57 916 B of the
  instance left in the working directory: **byte-exact `.EXE` match is NOT
  confirmed** (a different compiler build), but the stream on
  `ABN.TXT`/`SMALL.TXT` matches the reference, and that is the subject of
  this rung.

### 2. Run (DOSBox)

```sh
printf '@echo off\ne:\ncd \\\\\nAC.EXE c <input> dout.ac\necho REACHED-END > MARK.TXT\n' > g/RUNME.BAT
dosbox --noautoexec --conf dosbox.conf --exit \
       -c "mount e <guest-dir>" -c "e:" -c "call RUNME.BAT"
```

- The program writes its report **to video memory, not stdout** (the same
  is noted in `../v0_symc/README.md` about `SCCX`), so redirection
  `> OUT.TXT 2>&1` does not work and DOSBox creates a file literally named
  **`&1`** — it is in `gz/`. The report must be read from there.
- `MARK.TXT` with `REACHED-END` is the sign that the batch ran to the end.
  Its absence when DOSBox is killed by timeout means "did not finish", and
  "hung in a specific place" — the last line of `DBGLOG.TXT`.
- DOS mode (`6.22` + UMB/DPMI) is set by `db6.conf`/`db8.conf`; the base
  `dosbox.conf` (`vga`, 386) — for runs without extensions.

### 3. Expected results

| input | expected `dout.ac` | source of expectation |
|---|---|---|
| `SMALL.TXT` (43) | 43 B, md5 `9d41d3e0d500ff86f4e98996df154a3e`, `CRC= 60AE Ln= 43 Size_out= 43` | == `ref/SMALL.ac` / `ref/SMALL.log` |
| `ABN.TXT` (6 601) | 3 142 B, md5 `7654a0cdb51012dd95cf9aa84b902bfa`, `CRC= FE31 Ln= 6601 Size_out= 3142` | == `ref/ABN.ac` / `ref/ABN.log` |
| `SRC.C` (26 639) | 909 B, md5 `a20bd89b5068d54d1acd59ede55ac876`, `CRC= CA76 Ln= 26639 Size_out= 909` | == `ref/SRC.ac` / `ref/SRC.log` |
| `RAND.BIN` (20 000) | 3 947 B, md5 `f3d166393cf8dab1731599448f7e0912`, `CRC= E02A Ln= 20000 Size_out= 3947` | == `ref/RAND.ac` / `ref/RAND.log` |

`ref/*.ac` match `../v0_ac/ref/*.Z` byte-for-byte, so for this rung the
reference is the same set as the canonical port's. All four rows were
captured by a run built without tracing and matched the
reference byte-for-byte; the table remains as the expected value for future
toolchain rebuilds. The stand's test corpus is the **main corpus**
([zlib-ng/corpora](https://github.com/zlib-ng/corpora) — `corpus/CORPUS.md` is
the link record in place of the 1994 members); the measured full-corpus
matrix of every port is in [`docs/CORPUS_RUNS.md`](../../docs/CORPUS_RUNS.md).

## What is not in version control and why

| excluded | reason |
|---|---|
| `AC.EXE`, `AC_DBG.EXE` | build product. |
| `ac.o`, `ac.obj`, `ac_asm_shim.o`, `shim.obj`, `t_min.o` | object files. |
| `ac.err`, `diff_test.err`, `t_min.err` | compiler logs; the substance has been moved into this README. |
| `dosbox*.out`, `dosbox_*.out`, `dosbox3.out`, `gx.out`, `gz.out`, `gdbg.out`, `gf.out`, `gsrc.out` | ~10 KB of DOSBox logs per run. |
| `AC.EXE` in `gw/`, `gx/`, `gz/`, `guest*/`, `gdbg/`, `gsrc/`, `dos/` | copies of the guest binary. |
| `dos/`, `edrive`-like disk images, `dosout/` | guest image directory / output directory; `dosout/` is empty. |
| `dos/` | the whole guest disk image: `AC.EXE` + `RAND.BIN` + texts. The texts live in the guest snapshots. |
| `t_min.*` (`t_min.exe/.o/.err`) | a `gettimeofday` probe for trusting the `Time = N sec` field; an artifact, not material. |
| `mylink.lnk`, `__wcl__.lnk` | Watcom linker shortcuts. |
| `guest/`, `guest2/`, `guest3/`, `gdbg/`, `gf/`, `gsrc/` | six more guest-disk snapshots (each with its own copy of `AC.EXE`). |
| `gw/DOUT.AC`, `gx/STEP.TXT` and other small guest binaries | left: these are probe results, not foreign binaries. |

## Open questions

- **Time.** The corpus is closed (4 out of 4 byte-for-byte), but without
  tracing `SRC.C` takes 12m33s and `RAND.BIN` 12m03s, so the stand is a
  reproducible documented run rather than a per-commit gate. `SMALL.TXT` and
  `ABN.TXT` (3m08s) are the fast members.
- **`DBGLOG.TXT` in `ac.c`** — 12 instrumentation points that make the rung
  100+ times slower. They could be wrapped in a debug macro (`#ifdef
  AC_TRACE`) so that the stand is fast by default; that is an edit of the
  rung's source.

The six guest disks are part of the tree: `guest` **10**, `guest2` **6**,
`guest3` **6**, `gdbg` **3**, `gf` **5**, `gsrc` **3** files, including their
text parts (`guest/ABN.TXT`, `guest/DIAG{1,2,3}.TXT`, `guest/FINAL.TXT`,
`gsrc/SRC.C`, `gsrc/DBGLOG.TXT`, `gsrc/RUNME.BAT`). Both sources are pure ASCII
(`LC_ALL=C grep -cP '[^\x00-\x7F]'` returns **0** for `ac.c` and
`ac_asm_shim.c`).

## Notes on the material

- No absolute paths in the committed files; DOSBox configs contain no paths.
- `ref/*.ac` — small binary archives (43...3 947 B), not foreign binaries:
  this is our own reference, and the same class already lies in
  `../v0_ac/ref/`.
- `owincl_patches/` — patches to a third-party compiler, distributed as
  source text; this is not the same case as `../v0_symc/BIN/`, where the
  executables of a foreign toolchain itself lie.
