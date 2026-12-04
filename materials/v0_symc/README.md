# v0_symc — building the original AC (v0; "0.90" is a project-internal label) with a real Symantec C++ 6.1 compiler

Rung **v0** is the bottom rung of the ladder: the original 1994 publication,
`AC.C` (26 639 B, author line `Buyanovsky Georgii.(08.08.1994.)`, carrying no
version number) and its assembly part `AC_ASM.ASM` (2 385 B, the seven
subroutines `Dvc`, `Dvd`, `Log2int`, `Log2ie`, `GetBit`, `SetBit`, `memmove4`;
directives `.386p`, `use32`).

This directory is the build and run stand for that source: the 1993 Symantec
C++ 6.1 toolchain headers, the guest images, the probe scripts, and a readable
native port `PORT.C`. The canonical byte-exact port of the kernel lives in
[`port/v0_ac`](../../port/v0_ac/ALGORITHM.md); the arbiter of equality is the
step-0 comparison gate, **49/0** over the whole step-0 reference corpus
(`gcc == clang`, round-trip, the 16-bit model, the RAND failure case).

## What the rung establishes

- **The original is a 32-bit protected-mode program, not 16-bit real mode.**
  `AC_ASM.ASM` is `.386p` / `use32` with EAX/EDX/EDI and `ret 12/8`; every ACB
  binary ships with a DPMI host; the Symantec 6.1 toolchain carries
  `LINK386.EXE`, `SDX.LIB` and `DOSX.LOD`. The faithful model of the shipped
  program is therefore `word = 32`, which is how the host port is built.
- **The real sources build and run.** `AC.C` + `AC_ASM.ASM`, built as-is
  (int = 32, 32-bit assembly) and started under DOS/32A, produce on the step-0
  corpus:

  | input | bytes in | bytes out | CRC | round-trip |
  |---|---:|---:|---|---|
  | `ABN.TXT` | 6 601 | **56** | `6C8BD93E` | OK |
  | `SRC.C` | 26 639 | **7 421** | `611DB4D7` | OK |
  | `SMALL.TXT` | 43 | **43** | `4AE27187` | OK |
  | `RAND.BIN` | 20 000 | abort (`P>100%`, 0 B) | — | not lossless on noise |

- **The port reproduces those bytes.** `port/v0_ac` matches the whole step-0
  reference corpus byte-for-byte. Two defects had to be fixed on the way:
  (1) the `FcmpTB` tie-break depended on stack/heap layout — the fix is
  `(x > y) ? 1 : -1`; (2) `memmove4` copied `n * 4` bytes, so on a 64-bit host
  (pointer = 8 B) the upper halves were lost — the fix is `n * sizeof(void *)`.
- **The 16-bit build is a model, not the program.** `SC -mx` with a 16-bit
  assembly object yields a self-consistent 16-bit `AC.EXE` (41 281 B, MZ) that
  agrees with the 32-bit build on `ABN.TXT` byte-for-byte, but differs on
  `SRC.C` (7 429 B against 7 421 B). It is a model of the published source
  under a narrower word, useful for reading the code, not for reproducing the
  shipped stream.
- **RAND.BIN degrades in the original itself**: the DOS program's own restore
  does not recover the input on noise, and the archive is a 0-byte abort. This
  is a property of the 1994 program, not of the port.

## Build recipe

Compiler: Symantec C++ 6.1 (a user archive distributed as `.ZP9` files). Key
facts:

- `.ZP9` files are regular ZIP.
- Toolchain: `SC.EXE` (driver, 25 KB) + `SCCX.EXE` (16-bit C), `SPP.EXE`,
  `SCPPX.EXE`, `LINK.EXE`/`LNKR.EXE` (OPTLINK).
- 16-bit headers: `DWINCL.ZP9` → `INCLUDE/`. Models: `DLSMALL` = SDS.LIB +
  CT.OBJ, `DLLARGE` = SDL.LIB, `DLCOMPCT` = SDC.LIB, `DLVIRT` (virtual) =
  SDV.LIB + `_SWAPV.OBJ` + OLDSTRV.LIB.
- **SCCX does not work directly on big files** (it writes a 0-byte `.OBJ` and
  prints its errors to video memory, invisible to redirection). The working
  path is the driver: `SC.EXE -mx -o+time ac.c ac_asm.obj` (compiles the C and
  links with the `.OBJ`).
- `-ms`/`-mv` work for trivial files; `-mh` does not produce an object. The
  source's own README says:
  `Compiling: (Symantec C++ v_6.1) SC -mx -o+time ac.c ac_asm.asm`.
- `AC_ASM.OBJ` is assembled by `wasm` (Open Watcom):
  `wasm ac_asm.asm -fo=ac_asm.obj`.

Full manual path: `SC -mx -o+time AC.C AC_ASM.OBJ` → `AC.EXE`.

The 32-bit path takes `ow32/AC32.C` — the same source with `typedef word =
unsigned short`, `#define _pascal`, C implementations of the seven assembly
subroutines and safe `rd16w`/`swap` — compiled with `gcc -m32`.

## Run environment

DOSBox-staging does not show the output of a DOS EXE (it goes to video memory).
**QEMU** running FreeDOS works: see `qemu/` and `run_ac.sh`. `data.img` contains
`\ACB\AC.EXE`, `\CORPUS\` (`ABN.TXT`, `SRC.C`, `RAND.BIN`, `SMALL.TXT`) and
`\OUT\`; `RUN.BAT` is copied to the root of `C:`.

Run: `qemu/run_ac.sh <batch> <run.bat> <timeout>` — waits for `DONE` on COM1 and
pulls `C:\OUT\*` into `qout/<batch>/`.

The 32-bit program needs a DPMI host:

- **v0 (Open Watcom dos4g-LE / CauseWay build):** the DOS/4G stub does not
  start under QEMU (`Can't run DOS/4G(W)`), and cwstub (CauseWay) crashes with
  Exception 0D. The working host is **DOS/32A v26.1.2**:
  `dos32a.exe ac.exe c A.TXT A.Z`. Stand: `qemu/run_ac32.sh`, image
  `data_ac32.img`.
- **ACB 1.01a / 1.17a / 2.00c (shipped binaries):** they need only
  `CWSDPMI.EXE` in the same directory (`acb.exe b arch.acb file`); DOS/32A
  rejects them ("no valid exec format") because they are an MZ stub with a
  self-loading CWSDPMI.

## Directory contents

| file(s) | what it is |
|---|---|
| `AC.C` (26 639 B) | **the primary source, verbatim, 1994.** Its comment header contains the author's name, address and phone — the source is kept as-is. |
| `AC_ASM.ASM` (2 385 B) | the seven assembly subroutines: `Dvc`, `Dvd`, `Log2int`, `Log2ie`, `GetBit`, `SetBit`, `memmove4`. `.386p`, `use32`. |
| `PORT.C` (36 548 B) | a readable native port of the same source (not 1994): the same 16-bit types and `_pascal` signatures, comments in Russian. An experimental artefact, not the original and not the canonical port. |
| `FW.C`, `XCOPY.C` | small test sources for checking the build itself, not the algorithm. |
| `CORPUS/` | the 1994 test corpus: `ABN.TXT` (6 601), `SRC.C` (26 639), `SMALL.TXT` (43), `RAND.BIN` (20 000, noise) — the same set as the step-0 reference corpus. **The members are not part of the tree**; the directory ships the link record `CORPUS.md` pointing at the main corpus [zlib-ng/corpora](https://github.com/zlib-ng/corpora). |
| `*.TXT` (19 files) | results and inputs of micro-experiments on the toolchain: `ACCOMP.TXT` — the expected `START/RC=/STOP` triple from `SCCX`, `T1.TXT` — its actual capture, `M.TXT` — a capture of a batch call `SCCX -mh`, `H*/K*/NOP/P*/Q*/U*.TXT` — single-byte probe inputs (`x`). |
| `*.bat` (27 files) | build scripts inside the guest: `c*.bat` — plain `SCCX` on models `-mv/-ms/-mh`, `h2.bat`/`h4.bat` — the driver path `SC -mx -o+time`, `pcmp.bat` — build of `PORT.C` plus a corpus run, `ac_run*.bat` — launch of the ready `AC.EXE`. |
| `INCLUDE/` (76 headers) | 16-bit headers of Symantec C++ 6.1 from `DWINCL.ZP9`: DOS, DPMI, EMM, IOSTREAM, MACROS.ASM, `SYS/*`. Text, 1993. |
| `ow32/` | the 32-bit experiment: `AC32.C` / `AC32D.C` (the sources) and its output directories. |
| `qemu/` | the stand: images, launch scripts, monitor over a unix socket. |

## Reproduction

The build goes with a real 1993 toolchain inside a DOS guest:

1. **Images.** `qemu/boot.img` (FreeDOS, 1.44 M) + `qemu/data.img` (working
   volume) with `\ACB\AC.EXE` and `\CORPUS\`. The images are not committed
   (~190 MB); they are rebuilt from `boot.img` + `mcopy`, and `boot.img` itself
   comes from the FreeDOS distribution.
2. **Toolchain.** `BIN/` (Symantec C++ 6.1: `SC.EXE`, `SCCX.EXE`, `LINK.EXE`,
   `LINK386.EXE`, `LIB.EXE`, `MAKE.EXE` …) and `LIB/` (runtime: `SDS/SDV/SDX.LIB`,
   `SDX.LOD`, `OLDSTR*.LIB`) are not committed — proprietary core. The
   `INCLUDE/` directory is committed: it is textual.
3. **Build.** The working path is the driver one,
   `SC -mx -o+time AC.C AC_ASM.OBJ`; a direct `SCCX` on large files gives a
   0-byte `.OBJ`. `AC_ASM.OBJ` is assembled by `wasm` (Open Watcom).
4. **Run.** `qemu/run_ac.sh <batch> <run.bat> <timeout>` copies the batch to the
   root of `C:` in the image, starts QEMU, waits for `DONE` on COM1 and pulls
   `C:\OUT\*` into `qout/<batch>/`. The 32-bit path is `qemu/run_ac32.sh`
   (image `data_ac32.img`, DOS/32A). Monitor: `qemu/mon.py`, `qmp.py`,
   `qregs.py` over a unix socket.
5. **Expected result.** Under DOS/32A the real program produces the four rows of
   the table above; `port/v0_ac` reproduces them byte-for-byte, and the
   comparison gate reports 49/0.

## What is not committed and why

| excluded | reason |
|---|---|
| `BIN/` (24 files, 2.8 MB) | Symantec C++ 6.1 — proprietary core. |
| `LIB/` (11 files, 1.2 MB) | runtime and object files of a foreign compiler; zero documentation. |
| `qemu/*.img` (7 files) + `fresh_mon.sock` + `qemu/*.log` | ~190 MB of images and runtime logs; reproducible. |
| `qemu/*.EXE.new` (`AC`, `DOS32A`, `DOS4GW`) | DOS extenders extracted from images — foreign binaries. |
| `AC.EXE`, `HELLO*.EXE`, `*.OBJ`, `*.o`, `*.map` | build products. |
| `ow32/` build products | `AC.EXE`, `CW.EXE`, `ac.o`, output directories. |
| `qout/`, `qout2/`, `mt/`, `Z/` | run-result directories and a test mount sub; recreated. |
| `mt.log`, `rt.log`, `rt4.log`, `rt5.log` | run logs. |
| `file` (0 B) | an empty file without extension — an artefact of `>` redirection. |
| `HELLO.C` | not in the list of primary sources; the same class as the tracked `t.c`/`x.c`. |

## Notes on the material

- **`AC.C` contains the author's personal data** (name, address, phone) in the
  header of the 1994 comment. It is kept consciously: this is the primary
  source, and editing its header would break the comparison with the original.
- **No absolute paths.** `qemu/*.sh` use the `ACB_ROOT` placeholder instead of a
  home directory; substitute your own value on the `ACB=` / `Q=` line.
- `INCLUDE/DOS.H`, `INCLUDE/STDIO.ASM`, `INCLUDE/TIME.H` each contain one
  `0x1A` byte — the DOS end-of-file marker, not corruption.
