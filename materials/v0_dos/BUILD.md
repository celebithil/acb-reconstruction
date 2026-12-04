# BUILD.md — how to rebuild and re-run the v0_dos stand (rung 0b)

> This is the practical step-by-step for a fresh
> clone. The historical record of the rung — why it exists, what was measured,
> the tracing-era hang story, the `DBGLOG.TXT` analysis — is in
> [`README.md`](README.md); this file only tells you how to reproduce the
> two runs that stand was built for. Paths are relative to the stand
> directory (`materials/v0_dos/`); nothing outside it is touched and every
> output it writes is gitignored (`*.obj`, `*.EXE`, `*.err`, `*.out`).

## What this stand is

Rung 0b of the ACB ladder: the 1994 article source rebuilt with a second
real DOS toolchain — **Open Watcom C/C++ 2.0**, 16-bit huge model — to show
the transcription model is compiler-independent. The only source delta
against the original `AC.C` (1994) is the removed `extern unsigned _stack`
line (Watcom sets the stack on the linker), plus the seven asm subroutines
of the original rewritten in C (`ac_asm_shim.c`, bit-for-bit verified in
the rung record). Success criterion: the produced stream matches
`ref/*.ac`, which itself matches `../v0_ac/ref/*.Z` byte-for-byte.

## Prerequisites

| tool | notes |
|---|---|
| Open Watcom C/C++ **2.0** | DOS16 `wcc` + `wlink`. Install anywhere and export `WATCOM`; the stand was verified with `/opt/watcom` and its `owsetenv.sh` |
| DOSBox (classic svn) | the five committed `*.conf` files drive it; no guest disk image is needed — DOSBox mounts a directory |

Do not install anything inside the repository.

## 1. Build (host side, three commands)

```sh
cd materials/v0_dos
. /opt/watcom/owsetenv.sh     # or your own WATCOM + PATH; adjust path
wcc -bt=dos -mh -fo=ac.obj          -i./owincl_patches ac.c
wcc -bt=dos -mh -fo=ac_asm_shim.obj -i./owincl_patches ac_asm_shim.c
wlink system dos option stack=32767 name ac.exe file ac.obj,ac_asm_shim.obj
```

What to expect (verified, recorded in `README.md`):

- `ac.c` builds with **8 warnings** and that signature is the fingerprint
  that the right source was compiled: `W120` (124, 322, 323), `W102`+`I2003/
  I2004` (148), `W124` (640), `W106`+`I2003/I2004` (800). `ac_asm_shim.c`
  builds 0 errors / 0 warnings.
- `-3` for 16-bit `wcc` does **not** exist (`E1073: Invalid option '-m3'`);
  the flag belongs to the 32-bit compiler/assembler.
- The `owincl_patches/` files exist because Watcom 2.0 beta headers had two
  bugs (`alloca` pragma, "unknown platform") — do not "clean them up".
- The result is an MZ DOS EXE of ~58–60 KB. A byte-exact `.EXE` match with
  historic builds is **not** the goal nor guaranteed (a different compiler
  build) — the rung verdict rides on the output stream, section 3.

## 2. Prepare the guest directory and run one member

The guest is a plain directory mounted as `e:` with the built binary, one
corpus file and `RUNME.BAT` inside. The stand's test corpus is
the **main corpus** ([zlib-ng/corpora](https://github.com/zlib-ng/corpora),
out of repository — clone it next to the checkout and pick any member):

```sh
git clone https://github.com/zlib-ng/corpora ../corpora   # once
mkdir -p "$G"                       # fresh dir per run
cp ac.exe         "$G/AC.EXE"
cp ../corpora/calgary/bib "$G/ABN.TXT"   # any corpus file; name it as you run
printf '@echo off\ne:\ncd \\\\\nAC.EXE c ABN.TXT dout.ac\necho REACHED-END > MARK.TXT\n' \
  > "$G/RUNME.BAT"

dosbox --noautoexec --conf dosbox.conf --exit \
       -c "mount e $G" -c "e:" -c "call RUNME.BAT"
```

(The legacy four `corpus/*.TXT|BIN` members of 1994 are not part of the tree —
`corpus/CORPUS.md` carries their md5s and the historical acceptance; the
guest snapshots `dos/`, `guest*/` et al. keep their non-corpus evidence.)

- Which `dosbox.conf` set to use: the base one is `vga`/386; the
  `db6.conf`/`db8.conf` pair also bring DOS 6.22 + UMB + DPMI (`db8` pins
  `cycles=3000`), `db7` drops UMB, `dbcap` adds screen capture. The mode
  tuning decides whether the DOS program runs at all; the wall-clock time
  of the 4/4 verification (next section) was measured in the DOS-extended
  modes (see `README.md` for the log-era details).
- **The program writes its report to video memory, not stdout.** Redirecting
  `> OUT.TXT 2>&1` does not work — DOSBox will silently create a file
  literally named **`&1`** (an artifact kept in `dos/` and `gz/` as the
  evidence). Read the report from the DOSBox console/screen, or capture it
  with `dbcap.conf`.
- **`MARK.TXT` with `REACHED-END`** is the end-of-run marker. Its absence
  after a DOSBox kill-by-timeout means "did not finish"; the last
  `DBGLOG.TXT` line then tells you where it was.
- Tracing: `ac.c` keeps 12 `DBGLOG.TXT` instrumentation points that cost a
  file open+close per input byte (~100× slowdown). For timed runs the
  verified trick (recorded in `README.md`) is the
  12-line substitution `"DBGLOG.TXT"` → `"NUL"` in a copy of `ac.c` — the
  algorithm is untouched. With tracing on, only `SMALL.TXT` finishes.

## 3. Expected results

### 3a. Main corpus (the stand's test corpus)

The test corpus is the **main corpus** —
[zlib-ng/corpora](https://github.com/zlib-ng/corpora), out of repository
(clone `../corpora`, pinned to a commit recorded in `docs/CORPUS_RUNS.md`):
per file, compress, restore, byte-compare (the corpus driver). The full measured matrix of **every port** over this
corpus — one table per port, with the corpus link — is in
[`docs/CORPUS_RUNS.md`](../../docs/CORPUS_RUNS.md).

### 3b. Historical acceptance — the 1994 four (no longer shipped)

The original step-0 members (`ABN.TXT` 6 601 B, `RAND.BIN` 20 000 B,
`SMALL.TXT` 43 B, `SRC.C` 26 639 B) are not part of the tree —
their md5s are in [`corpus/CORPUS.md`](corpus/CORPUS.md), and the files
themselves survive only in the local working tree. The acceptance table
below stays as the recorded history of this stand's first verification:

| input | bytes | expected `dout.ac` | expected CRC line | wall time (no tracing) |
|---|---|---|---|---|
| `SMALL.TXT` | 43 | md5 `9d41d3e0d500ff86f4e98996df154a3e` | `CRC= 60AE Ln= 43 Size_out= 43` | instant |
| `ABN.TXT` | 6 601 | md5 `7654a0cdb51012dd95cf9aa84b902bfa` | `CRC= FE31 Ln= 6601 Size_out= 3142` | 3m08s |
| `RAND.BIN` | 20 000 | md5 `f3d166393cf8dab1731599448f7e0912` | `CRC= E02A Ln= 20000 Size_out= 3947` | 12m03s |
| `SRC.C` | 26 639 | md5 `a20bd89b5068d54d1acd59ede55ac876` | `CRC= CA76 Ln= 26639 Size_out= 909` | 12m33s |

Each `dout.ac` must be **byte-for-byte equal** to `ref/<input>.ac` (the
reference set `ref/` is still committed; `corpus/` no longer ships —
`corpus/CORPUS.md` is the link record in its place).

## 4. If something hangs

`README.md` has the history: the "hang" verdict of the first pass was the
cost of tracing on emulated FAT, not an algorithmic failure — with tracing
substituted by `NUL` the stand finished 4/4 byte-for-byte. Diagnostics by
maze: `DBGLOG.TXT` marks the last executed point (`O3-INIT`, `O4-POSTINIT`,
ac.c:715/718) — it localizes, it does not diagnose.

## What is committed here and what is not

Everything needed to reproduce is committed: sources (`ac.c`,
`ac_asm_shim.c`, `owincl_patches/`), the reference set
(`ref/` — expected outputs; the input corpus is behind its link record:
`corpus/CORPUS.md` is the link record to the out-of-repository main corpus
[zlib-ng/corpora](https://github.com/zlib-ng/corpora)), the DOSBox configs
and the guest text+script snapshots
(`dos/`, `edrive/`, `guest*/`, `gdbg/`, `gf/`, `gsrc/`, `gw/`, `gx/`, `gz/`
— without their corpus-member copies, which are not in version control).
Not committed (gitignored, regenerate via this file): build products
(`ac.obj`, `shim.obj`, `*.EXE`), compiler logs (`*.err`), DOSBox run logs
(`*.out`, `dosbox*.log`), the linker shortcuts (`*.lnk`), the timing probe
(`t_min.*`) and the guest binary copies.
