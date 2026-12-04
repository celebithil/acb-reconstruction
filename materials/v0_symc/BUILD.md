# BUILD.md — how to rebuild and re-run the v0_symc stand (rung 0c)

> Practical step-by-step for a fresh clone; for what the rung establishes —
> the 32-bit model, the 32-bit build's output, the toolchain dead ends — read
> [`README.md`](README.md).
> Paths below are relative to the stand directory (`materials/v0_symc/`).
> **Nothing in a fresh clone can rebuild this stand without one thing you
> must bring yourself: the proprietary Symantec C++ 6.1 toolchain.** The
> repository deliberately omits it (licensing), as recorded in
> `README.md` ("What is NOT
> committed"): compiler `BIN/` and runtime `LIB/` stay outside git.

## What this stand is

Rung 0c of the ladder: the verbatim original `AC.C` + `AC_ASM.ASM` (1994)
built by **its own era compiler** — Symantec C++ 6.1, inside a FreeDOS
guest under QEMU. This is the byte-exactness ground truth for "what the
original code, as published, behaved like when compiled as published".
The `INCLUDE/` headers (Symantec 16-bit text headers, committed since the
stand was created) are needed for the build; the binaries are not here.

## Prerequisites

| tool | notes |
|---|---|
| `qemu-system-i386` | takes the committed `qemu/run_*.sh` drivers and `qemu/mon.py` |
| `mtools` (`mcopy`) | the runners use it to inject `RUN.BAT` and pull `C:\OUT\*` |
| `python3` | `mon.py` screen dumps / quit |
| **Open Watcom** (or any DOS `wasm`) | assembles `AC_ASM.ASM` → `AC_ASM.OBJ` |
| **Symantec C++ 6.1** (yours to preserve) | the compiler; see below |
| FreeDOS boot floppy image | standard distribution `boot.img` (not committed) |

### Symantec C++ 6.1 — what must be in place before you start

Place the compiler in the stand directory as two directories (gitignored —
`BIN/`, `LIB/` patterns exist precisely for this):

- `BIN/` — 24 executables: the build front-end `SC.EXE` (driver), the
  16-bit compiler `SCCX.EXE`, `SPP.EXE`/`SCPPX.EXE`, the linkers
  `LINK.EXE`/`LINK386.EXE`, `LIB.EXE`, `MAKE.EXE` (`BCC.EXE`, `CL.EXE`,
  `DOSXTEST.EXE`, the `DUMP*.COM` family and the rest are the same
  distribution set);
- `LIB/` — 11 runtime/library files: the model libraries `SDS/SDV/SDX.LIB`,
  `SDX.LOD`, `OLDSTR{S,V,X}.LIB` and the hand-built `CT.OBJ`/`CX.OBJ`/
  `REALMODE.OBJ`/`_SWAPV.OBJ`.

Which model each slot names is recorded in `README.md` ("Build recipe").
The compiler was originally distributed as `.ZP9` archives (`.ZP9` = plain ZIP,
renamed) — if you have those, extract and you are done.

The DOS guest needs the compiler `BIN/`, `INCLUDE/` and `LIB/` on the data
image (step 2a below copies them in).

## 1. Build on the host: assemble `AC_ASM.OBJ`

`AC_ASM.ASM` (the original 7 subroutines: `Dvc`, `Dvd`, `Log2int`,
`Log2ie`, `GetBit`, `SetBit`, `memmove4`; `.386p`, `use32`) is assembled
by Watcom's assembler, not by Symantec:

```sh
cd materials/v0_symc
wasm AC_ASM.ASM -fo=AC_ASM.OBJ     # asm of the original; used in step 2b
```

The 16-bit Symantec build is then `SC -mx -o+time AC.C AC_ASM.OBJ` — the
driver path, **not** direct `SCCX`: on big files direct `SCCX` yields a
0-byte `.OBJ` (the failure mode is documented in `README.md` §"Build
recipe"; `-mh` does not produce an object at all, `-mv`/`-ms` work only on
trivial files).

## 2. Build the guest image (mtools recipe)

The QEMU stand drivers (`qemu/run_ac.sh`) boot `boot.img` (floppy A) with
`data.img` attached as the first hard disk (drive C:). A reader must create
the data volume — it is not part of the tree (~190 MB of images;
`README.md` §"Reproduction" states the same). The committed
guest scripts make the layout expectations explicit:

```sh
# 2a. the data volume: 32 MB FAT16, FreeDOS-visible
truncate -s 32M data.img
mformat -i data.img ::

# compiler + headers from the stand dir → guest C:\
mcopy -i data.img -s INCLUDE/ ::/INCLUDE
mcopy -i data.img -s          BIN/ ::/BIN          # your compiler
mcopy -i data.img -s          LIB/ ::/LIB

# the run: verbatim original + corpus + empty OUT. The stand's
# test corpus is the MAIN corpus, out of repository (a clone of
# https://github.com/zlib-ng/corpora; the link record is CORPUS/CORPUS.md) —
# clone it next to the checkout and take any of its directories:
mcopy -i data.img    AC.C          ::/
mcopy -i data.img    AC_ASM.OBJ    ::/
mcopy -i data.img -s ../corpora/calgary ::/CORPUS   # any main-corpus dir
mmd    -i data.img ::/ACB                        # target of the build (see note)
mmd    -i data.img ::/OUT
cp data.img data_cmp.img               # run_cmp.sh reads exactly this name
```

Two notes on that recipe, so it is read honestly:

- `\ACB\`: the committed guest scripts (`ac_run.bat`, `ac32.bat`) launch
  the built `AC.EXE` from `C:\ACB\`; the build `*.bat` files (`h2.bat` et
  al.) expect the compiler on `E:` because the 1993-era image had it
  there (see `README.md`). Your image decides the letters — the bat files
  you copy in must match the layout you just created (see 2c).
- The `mformat`/size line is a **reconstruction by layout expectation**
  (the original image bytes are not in git and no image-building script
  survives in the tree) — what *is* verbatim recorded in the stand is the
  final layout: `\ACB\AC.EXE`, `\CORPUS\` (main-corpus members;
  the 1994 four are behind the link record — `CORPUS/CORPUS.md`), `\OUT\`, `RUN.BAT`
  at the C: root — read off `README.md` and the runner scripts.

## 3. Build inside the guest (`run_ac.sh` driver)

The three committed QEMU drivers share one shape: inject `RUN.BAT` into
the volume root, boot FreeDOS, watch COM1 for `DONE`, then pull
`C:\OUT\*` into `qout/<batch>/`. Create a build `RUN.BAT` adapted to your
layout (the guest-side twin of `sc`, compiled from the recorded recipe):

```
@echo off
c:
cd \
set path=c:\bin
set include=c:\include
set lib=c:\lib
c:\BIN\SC.EXE -mx -o+time AC.C AC_ASM.OBJ
if exist AC.EXE move AC.EXE \ACB\
echo BUILD_DONE>COM1
```

```sh
cd qemu
./run_ac.sh build1 <path-to-RUN.BAT> 400
```

Expected: `BATCH build1: DONE`, and an `AC.EXE` of **41 281 B, MZ,
16-bit real mode** in `qout/build1/` (the verified size, `README.md`
§"Status"). If `SC.EXE` is missing from `PATH`, or `INCLUDE`/`LIB` env
vars do not point at the copied directories, the build freezes at the
compiler error written **to video memory** (a Symantec habit: `SCCX`
prints errors to the screen, invisible under redirection — `ACCOMP.TXT`
in the stand is the recorded capture of the expected triple
`START/RC=/STOP`).

## 4. Run the built binary and compare with the record

Copy a run batch into the volume and drive it through the same runner
(the committed `ac_run.bat` pattern: compress + restore one member,
progress markers to COM1):

```
@echo off
cd \ACB
AC.EXE c C:\CORPUS\bib C:\OUT\S.Z > C:\OUT\S.LOG
echo SCOMP_OK>COM1
AC.EXE d C:\OUT\S.Z C:\OUT\S.BIN >> C:\OUT\S.LOG
echo SDEC_OK>COM1
echo TESTDONE>COM1
```

```sh
./run_ac.sh s-run <path-to-RUN.BAT> 400
```

The 16-bit era results this stand is accepted against (recorded in
`README.md` §"Comparison" — the DOS-`AC.EXE` column) are the recorded
history of the 1994 four; that corpus is behind its link record —
its md5s and sizes are in [`CORPUS/CORPUS.md`](CORPUS/CORPUS.md) and a
current run takes any main-corpus member instead (`../corpora` clone):

| input | DOS compr. | DOS CRC | roundtrip |
|---|---|---|---|
| `ABN.TXT` | **56** B | `6C8BD93E` | OK |
| `SRC.C` | **7429** B | `611DB4D7` | OK |
| `RAND.BIN` | `21285` B | (none) | **FAIL** (self-inconsistent restore; the original degrades on noise) |
| `SMALL.TXT` | 43 B | `4AE27187` | OK |

**Do not** expect these streams to match the canonical port
(`port/v0_ac`): the divergence is the word-width story (16-bit build vs
the 32-bit original binary), not a transcription bug — that is exactly
what the rung record turned out to have proven, in the end the port
(byte-exact with the 32-bit DOS era artifact) is right and the 16-bit
build is its own self-consistent model.

## 5. The 32-bit DOS/32A line (`run_ac32.sh`)

The stand also carries the 32-bit DOS experiment: `ow32/AC32.C` (the
original with `typedef word=unsigned short` + C twins of the 7 asm
functions) built 32-bit and run under **DOS/32A v26.1.2** (the DOS/4G
stub does not start under QEMU; extender release recorded in `README.md`
§"BREAKTHROUGH"). Committed guest scripts for it: `qemu/ac32.bat` (the
corpus members — main-corpus ones; the 1994 four are no
longer part of the tree, `CORPUS/CORPUS.md`), `qemu/RUN_AC32.BAT`, `qemu/extcov1-5.bat` (extended
coverage probes) — they run `DOS32A.EXE AC.EXE …` and expect
`\ACB\`, `\CORPUS\`, `\OUT\` on the volume, with `data_ac32.img` as the
hard disk:

```sh
gcc -m32 -O2 ../ow32/AC32.C -o AC.EXE   # host build of the 32-bit model
# → place AC.EXE + DOS32A.EXE in \ACB\ of data_ac32.img (mcopy, step-2 recipe)
cd qemu && ./run_ac32.sh a32 <path-to-ac32.bat> 600
```

The recorded 32-bit reference byte-exact set lives in the tracked
`ow32/dos32a_out/` (`ABN.Z` 56 B, `SRC.Z` 7421 B, `SMALL` 43 B,
`RAND` — abort (P>100%), as the original does) — those are the values a
correct 32-bit path must reproduce; `run_trace.serial` is the COM1
transcript of the same runs.

## Notes for a reader who gets stuck

- The guest scripts print `DONE`-class markers to **COM1** (`echo
  …>COM1`); `qemu/run_*.sh` builds that filter into `qout/<batch>/
  serial.log`. A batch that ends without a marker reads as
  `TIMEOUT/CRASH` even when it is just missing `echo X>COM1`.
- Errors written "to video memory" are readable on the QEMU console via
  `mon.py screendump` (the committed `qemu/mon.py` is what the runners
  call); `qmp.py`/`qregs.py` are the QMP/registers helpers of the same
  monitoring toolkit.
- `INCLUDE/DOS.H`, `INCLUDE/STDIO.ASM`, `INCLUDE/TIME.H` each contain one
  `0x1A` byte — the DOS EOF marker in the original 1993 files, not
  corruption (recorded in `README.md`).
- `AC.C` (1994) carries the author's personal data block in its header;
  that is the primary source verbatim (see `README.md` §"Notes on the material").
  Do not "fix" it.
