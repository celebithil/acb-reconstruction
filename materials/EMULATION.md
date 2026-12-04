# EMULATION.md — running ACB, making images, repeating the checks

**Status: measured.** Every command below was run on this host and
the md5s are what came out, not what the older notes promise. Host tools used:
`qemu-system-i386` **11.1.3**, `dosbox` (DOSBox **Staging 0.83.0-RC1**), `dosbox-x`
**2026.10.01**, mtools (`mformat`, `mcopy`, `mdir`, `mtype`).

This is the "how to run it" companion to the provenance material: no debugging, no
disassembly. It answers four questions — which binary runs under which emulator, how the
disk images are made, how a run is driven and its output pulled back, and which md5 each
step must produce.

---

## 1. What runs where

| program | what it is | QEMU | DOSBox |
|---|---|---|---|
| `materials/native_exe/v<rung>/ACB.EXE` (all 8 rungs) | 16-bit MZ carrying an **integrated 32-bit protected-mode extender**; self-contained — a DPMI host is not required (§4.3) | **works** — byte-exact oracle, §4 | **does not run** in either build measured — §5.3 |
| `materials/v0_dos/AC.EXE` | 16-bit **real-mode** Watcom rebuild of the 1994 source (the `v0_dos` stand) | **works** — §4.6 | **works** — §5.1/§5.2, same md5 in both emulators |
| `port/v<n>_acb/acb` | the C reconstruction, native Linux ELF | not applicable | not applicable — §6 |

The 32-bit natives need **no** DPMI host: an image containing only `ACB.EXE` and its input
compresses correctly (measured, §4.3). `CWSDPMI.EXE` sits in the stands as a fallback, not a
requirement.

### The eight natives

| rung | path | size | md5 |
|---|---|---|---|
| 1.01a | `materials/native_exe/v101a/ACB.EXE` | 55 525 | `f5561564b8143c2b5a65f8e7dcd1ca22` |
| 1.02c | `materials/native_exe/v102c/ACB.EXE` | 54 945 | `2779810d93a14ce78a9ad302701e6e1b` |
| 1.08b | `materials/native_exe/v108b/ACB.EXE` | 68 833 | `5bdce4da443f7a4903c7a63e6af98aaa` |
| 1.13b | `materials/native_exe/v113b/ACB.EXE` | 70 289 | `48e393819e695ea79b9719d1dcf56b39` |
| 1.17a | `materials/native_exe/v117a/ACB.EXE` | 71 041 | `bf36f564ca0bdfc78832d1a364009b09` |
| 1.23c | `materials/native_exe/v123c/ACB.EXE` | 72 577 | `80518b49a667f3eab4d81a37b7e51248` |
| 1.29b | `materials/native_exe/v129b/ACB.EXE` | 71 817 | `b8a8a87d3983356691b135b3ac1d3720` |
| 2.00c | `materials/native_exe/v200c/ACB.EXE` | 71 849 | `277af97270a9394a833879e6b4f26821` |

### The other inputs a run needs

| item | where it comes from | size | md5 | notes |
|---|---|---|---|---|
| DOS boot floppy | a FreeDOS 0.84-pre2 boot image, brought from outside the tree | 1 474 560 | `bdb778df0cfa55d80d6471573b019ff4` | its `FDAUTO.BAT` ends with `call C:\RUN.BAT` then `echo ACBRUNFINISHED>COM1` |
| DPMI host (optional) | `CWSDPMI.EXE` r7 (2010) | 21 325 | `3a87b74dedfb4da2b97b9f1c1cf03436` | not needed by the natives, kept in the stands as a fallback |
| 16-bit rebuild | `materials/v0_dos/AC.EXE` (a build product; build it per [`materials/v0_dos/BUILD.md`](v0_dos/BUILD.md)) | 57 916 | see [`materials/v0_dos/README.md`](v0_dos/README.md) | runs in QEMU and in DOSBox |
| reference inputs | the worked-example pair: a 512-byte `repsrc.512` source and the 1994 corpus member `ABN.TXT` (link record [`materials/v0_dos/corpus/CORPUS.md`](v0_dos/corpus/CORPUS.md)) | 512 / 6 601 | — | the two files used in the worked examples below |
| the byte oracle | the 2.00c native capture `REPSRC51.ACB` | 312 | `bca58a26ec11e08a09fc9595f2fd87ab` | what §4 must reproduce |
| the 16-bit oracle | `materials/v0_dos/ref/ABN.ac` | 3 142 | `7654a0cdb51012dd95cf9aa84b902bfa` | what §5 must reproduce |

The `AC.EXE` row and the 1994 corpus member are not files of this tree: `*.EXE` is a
build product, and the 1994 corpus lives behind its link record. A fresh clone
therefore has to build or copy them first — [`materials/v0_dos/BUILD.md`](v0_dos/BUILD.md) for `AC.EXE`,
[`materials/v0_dos/corpus/CORPUS.md`](v0_dos/corpus/CORPUS.md) for the corpus link record, and any source of a
512-byte `repsrc.512` for the worked example.

If the boot floppy or CWSDPMI are absent: any DOS boot image whose startup ends in
`call C:\RUN.BAT` (and, for the serial marker, `echo <MARKER>>COM1`) works; CWSDPMI can be
omitted entirely, as shown in §4.3.

---

## 2. The three rules that decide byte-equality

An ACB archive starts with a small catalog that carries the member's **8.3 name** and its
**date/time**, and those bytes are part of the stream. Three consequences are measured, not
theoretical.

**(a) Stage with an 8.3 name.** Long names cannot be represented; DOS shows them truncated.

**(b) Pin the mtime AND copy it through.** `mcopy` without `-m` stamps the *host copy time*
into the guest catalog. Therefore:

| staging | archive | size | `Code size` |
|---|---|---|---|
| `touch -d '1997-04-25 02:00:00'` (in `TZ=ABC-4`) + `mcopy -m` | `bca58a26ec11e08a09fc9595f2fd87ab` | 312 B — **== the oracle** | 309 |
| plain `mcopy` (copy time 11:42 in the catalog) | `2687c4f565732946bc91dead43556bf0` | 311 B | 308 |

Same binary, same emulator, same image contents, same CWSDPMI present — only the staging
changed. The unpinned md5 is a function of the staging **minute** and is therefore not a
reproducible value (a second unpinned run at 11:39 gave `d65e489da1d7114411f2fa17b6ef803c`,
also 311 B): only the **pinned** row is an oracle, and an unpinned run is only a control that
the catalog is in the stream.

`TZ=ABC-4` (= +04:00) is the capture zone of the oracle captures (the per-rung
native captures). The guest catalog then reads `04:25:97 02:00`, which is also what
`ACB.EXE l` prints — use that listing as the receipt that staging was right.

**(c) Do not mix rungs.** Each rung's decoder accepts only its own stream-format id and
otherwise prints `For decompressing use ACB 1.%02d.` plus `Process aborted`. That message
means "wrong binary", not "corrupt archive".

---

## 3. Building the images (mtools only)

The images are plain FAT built with mtools — no root, no loop mount. QEMU takes the 8 MB
FAT16 image as `-hda` (measured, §4); DOSBox Staging **refused** every hard-disk form tried
for the same kind of image (`-t hdd`, with and without `-fs fat`, `-chs`, `-size`, on 8 MB
and 40 MB images: `Could not extract drive geometry` → then `Can't create drive from
file`), so on the DOSBox side use a 1.44 MB floppy image (`-t floppy`) or a host directory
(§5).

Build one:

```sh
# 1) a blank FAT image (the file must exist first: mformat formats, it does not create)
truncate -s 8M  dos.img           # or: -s 1440K for a 1.44 MB floppy
mformat -i dos.img -F -v ACBTEST ::   # -F = FAT16;  -f 1440 = FAT12 floppy layout

# 2) directories and files
mmd  -i dos.img ::/ACB ::/OUT
mcopy -o -i dos.img materials/native_exe/v200c/ACB.EXE ::/ACB/ACB.EXE
mcopy -o -m -i dos.img input.bin                       ::/ACB/INPUT.BIN   # -m = keep mtime!

# 3) the guest batch (CRLF! a bare \n makes DOS choke)
printf '@echo off\r\nCD \\ACB\r\nACB.EXE b C:\\OUT\\T.ACB C:\\ACB\\INPUT.BIN > C:\\OUT\\O.LOG\r\necho RUNDONE>COM1\r\n' > RUN.BAT
mcopy -o -i dos.img RUN.BAT ::/RUN.BAT

# 4) back out after the run
mcopy -o -i dos.img ::/OUT/T.ACB ./T.ACB
mdir -i dos.img ::/ACB            # the catalog the guest saw
```

See §8 for the two mtools and DOSBox traps this recipe avoids (the hdd refusal, `mformat` on a
missing file).

---

## 4. QEMU — the proven path for the eight natives

### 4.1 The host command

```sh
qemu-system-i386 -m 64 -boot a -no-reboot -display none -vga cirrus \
  -fda boot.img \
  -hda dos.img \
  -serial file:serial.log
```

`-display none` keeps it headless; `-serial file:` collects the markers; `-no-reboot` stops
a crashed guest from looping. The boot floppy's startup runs `C:\RUN.BAT` and then prints
`ACBRUNFINISHED` to COM1, so **two** markers exist: yours (from `RUN.BAT`) and the boot
floppy's (proof that the batch returned to DOS at all). Absence of the second one with the
first present means the program crashed the shell.

The deterministic variant used by the repo's stands adds `-icount 10` and a `-monitor`
socket (`unix:.../mon.sock,server,nowait`) so the run can be quit from a script; that is a
timing/driver detail, not a correctness one.

### 4.2 From scratch — the whole recipe, verified

```sh
# ---- host side
cp repsrc.512 REPSRC51.BIN
export TZ=ABC-4                       # +04:00, the oracles' capture zone
touch -d '1997-04-25 02:00:00' REPSRC51.BIN

truncate -s 8M dos.img
mformat -i dos.img -F -v ACBPIN ::
mmd  -i dos.img ::/ACB ::/OUT
mcopy -o -i dos.img materials/native_exe/v200c/ACB.EXE ::/ACB/ACB.EXE
mcopy -o -m -i dos.img REPSRC51.BIN                    ::/ACB/REPSRC51.BIN
mdir  -i dos.img ::/ACB
#   REPSRC51 BIN  512  1997-04-25  2:00      <- the pin is visible in the catalog

printf '@echo off\r\nCD \\ACB\r\nACB.EXE b C:\\OUT\\T.ACB C:\\ACB\\REPSRC51.BIN > C:\\OUT\\O.LOG\r\necho PDONE>COM1\r\n' > RUN.BAT
mcopy -o -i dos.img RUN.BAT ::/RUN.BAT

# ---- guest
qemu-system-i386 -m 64 -boot a -no-reboot -display none -vga cirrus \
  -fda boot.img -hda dos.img -serial file:serial.log &
QP=$!; while ! grep -q PDONE serial.log 2>/dev/null; do sleep 1; kill -0 $QP || break; done
sleep 1; kill $QP

# ---- result
mcopy -o -i dos.img ::/OUT/T.ACB ./T.ACB
md5sum T.ACB
#   bca58a26ec11e08a09fc9595f2fd87ab  T.ACB        (312 B == the 2.00c native oracle)
```

The guest's own report (pulled the same way) reads:

```
                 Associative Coder of Buyanovsky
ACB ver.2.00c (Shareware) Copyright(C) 1994-97 George Buyanovsky 04.25.1997
Compress ( NORMAL_mode ) :
C:\ACB\REPSRC51.BIN  Data size= 533
Code size= 309  Ratio = 58% or 4.63227 bpc  Time = 0 sec.
```

Two readings to handle carefully:

- `Code size` is the archive length **minus 3** in both measured pairs (the 312 B archive
  here → `309`, the unpinned 311 B one → `308`), so it moves with the catalog — it is not a
  constant of the input file.
- `Data size` is not the member size either: `533` for a 512-byte single member, `16 834` for
  members of 9 000 + 7 800 bytes whose own total is 16 800. Track the archive file, not these
  counters.
- `Time = N sec.` is guest-side and emulator- and load-dependent — never use it as evidence.

### 4.3 The shortest honest check: no DPMI host at all

The extender is self-contained: the same recipe with `CWSDPMI.EXE` removed from the image
still compresses, and with the pin kept it reproduces the oracle exactly. The two knobs were
measured one at a time (same 8 MB image, same binary, QEMU):

| CWSDPMI in image | mtime pinned | archive | size |
|---|---|---|---|
| no | yes | `bca58a26ec11e08a09fc9595f2fd87ab` | 312 B — **== the oracle** |
| no | no | `d65e489da1d7114411f2fa17b6ef803c` | 311 B |
| yes | yes | `bca58a26ec11e08a09fc9595f2fd87ab` | 312 B |
| yes | no | `2687c4f565732946bc91dead43556bf0` | 311 B |

So the DPMI host changes nothing; the bytes are decided by the pinned mtime alone. (The two
unpinned rows carry the staging minute in their catalog, so their md5 is not reproducible —
only their size and `Code size` are.)

### 4.4 The scripted 2.00c stand (same thing, plus its own control)

The 2.00c stand builds its image from the workspace inputs and reproduces the
2.00c oracle capture (not shipped) before any trace is believed:

```sh
export ACB_ROOT=/path/to/work/acb          # the workspace root
bash mkimg.sh                              # 40 MB sparse image in the scratch dir
bash run_oracle.sh D1 180
#   ...
#   --- byte oracle ---
#     stand  bca58a26ec11e08a09fc9595f2fd87ab (312 B)
#     repo   bca58a26ec11e08a09fc9595f2fd87ab (312 B)
#   ORACLE MATCH
```

Knobs: `T2_WORK` (stand directory, default a directory under the system temp dir),
`T2_TZ` (the pin zone, default `ABC-4`), `IMG_KB` (image size, default `40960`; the
stand's own header records that a 19 MB corpus member needs ~35 MB of guest disk and a
51 MB one ~90 MB), and `mkimg.sh <corpus-file> <guest-name>` to place another member.
Note what is **fixed** in `run_oracle.sh`: its batch compresses `C:\CORPUS\REPSRC51.BIN`
and compares the result with the 2.00c oracle capture (not shipped), so it is the control for *that*
member only — for another member you pass the same guest name (or change that one line),
and you have no oracle to compare against unless that member's capture is among
the native captures.

### 4.5 Any rung

Point the same recipe at another binary: `materials/native_exe/v113b/ACB.EXE`, etc. Keep the
binary's own rung; a 1.17a decoder given a 2.00c archive answers `For decompressing use ACB
1.01.` — the cross-version matrix is in the 1.13b native report (not shipped) §10, and 2.00c writes
the 1.01 format id in `NORMAL_mode`. Each rung's own pinned inputs and README accompany
its native capture.

### 4.6 The 16-bit rebuild in the same image

The 1994 corpus inputs are not shipped: `v0_dos/corpus/CORPUS.md` records the four
legacy members by size and md5, and the recipes below name `corpus/ABN.TXT`, so put
that member there first (`ABN.TXT`, 6 601 B, md5 `02bfb721…`). The committed oracle
`ref/ABN.ac` (`7654a0cd…`) is the one for that member.

`materials/v0_dos/AC.EXE` needs no extender:

```sh
mcopy -o -i dos.img materials/v0_dos/AC.EXE          ::/ACB/AC.EXE
mcopy -o -i dos.img materials/v0_dos/corpus/ABN.TXT  ::/ACB/ABN.TXT
printf '@echo off\r\nCD \\ACB\r\nAC.EXE c ABN.TXT C:\\OUT\\DOUT.AC\r\necho QDONE>COM1\r\n' > RUN.BAT
# ... same qemu line (-m 16 is enough for this build) ...
md5sum DOUT.AC     # 7654a0cdb51012dd95cf9aa84b902bfa == materials/v0_dos/ref/ABN.ac
```

### 4.7 Hygiene that has already cost this project real work

- **One instance per stand, identified by its image name.** The repo's runners reap only
  their own pid (`logs/qemu_<tag>.pid`) and *refuse to start* if a foreign
  `qemu-system-i386` is alive. Never `pkill qemu` / `pkill dosbox` by pattern: the pattern
  also matches your own shell command line (measured, twice in one session).
- **Sparse images.** `truncate` + `mformat` costs 700 KB on disk instead of 8–67 MB.
- `-no-reboot`, and a marker to stop the wait loop: a guest that hangs must not be detected
  by wall-clock alone.

---

## 5. DOSBox — proven for the 16-bit rebuild, measured limits for the natives

### 5.1 Host-directory mount (simplest)

```sh
# guest files in a host directory
mkdir -p dbx && cp materials/v0_dos/AC.EXE materials/v0_dos/corpus/ABN.TXT dbx/
printf '@echo off\r\nC:\r\nCD \\\r\nAC.EXE c ABN.TXT DOUT.AC\r\necho REACHED-END > MARK.TXT\r\n' > dbx/RUNME.BAT

dosbox --noautoexec --conf materials/v0_dos/dosbox.conf --exit \
       -c "mount c $PWD/dbx" -c "c:" -c "call RUNME.BAT"
md5sum dbx/DOUT.AC      # 7654a0cdb51012dd95cf9aa84b902bfa
```

`--noautoexec` + `-c` means the whole run is on the command line; `--exit` (DOSBox Staging)
quits after the last `-c`. DOSBox-X has **no** `--exit` — put `exit` in the batch.

### 5.2 Floppy image instead of a directory

```sh
truncate -s 1440K acb.img
mformat -i acb.img -f 1440 -v ACBFLOP ::          # -f 1440 = FAT12 floppy layout
mcopy -o -i acb.img materials/v0_dos/AC.EXE         ::/AC.EXE
mcopy -o -i acb.img materials/v0_dos/corpus/ABN.TXT ::/ABN.TXT
printf '@echo off\r\nA:\r\nAC.EXE c ABN.TXT DOUT.AC\r\necho REACHED-END > MARK.TXT\r\n' > RUN.BAT
mcopy -o -i acb.img RUN.BAT                         ::/RUN.BAT

dosbox --noautoexec --conf materials/v0_dos/dosbox.conf --exit \
       -c "mount a $PWD/acb.img -t floppy" -c "a:" -c "call RUN.BAT"
mcopy -o -i acb.img ::/DOUT.AC ./DOUT.AC          # 3 142 B, md5 7654a0cd…
```

The 16-bit binary gives the same `7654a0cd…` from three independent carriers: a host
directory under DOSBox (§5.1), a 1.44 MB FAT12 floppy image under DOSBox (here), and an
8 MB FAT16 image under QEMU (`-hda`, §4.6) — so the result does not depend on the carrier or
the emulator, only on the binary and the input.

### 5.3 The measured limit: the 32-bit natives do not run under DOSBox here

Two builds, both fail, and the failures are different:

| build | command | observed |
|---|---|---|
| DOSBox Staging 0.83.0-RC1, `dpmi=true, memsize=64..512, ver=6.22` | `dosbox --noautoexec --conf materials/v0_dos/db6.conf --exit -c "mount c <dir>" -c "c:" -c "ACB.EXE c ABN.TXT DOUT.AC > O.LOG"` | the extender starts, the client dies at a **fixed** linear address: `A PAGE FAULT HAS OCCURRED DUE TO INSUFFICIENT MEMORY` / `absolute address = 1008D000  DGROUP relative address = 0008D000  error code = 0006`, and DOSBox then aborts with `ABORT: Pagefault didn't correct page`. Independent of `memsize` (64/256/512), with `dpmi=false` + `CWSDPMI.EXE` resident, and with `xms=false ems=false`. The 1.01a binary was tried the same way and also ends in `ABORT: Pagefault didn't correct page`, writing no archive |
| DOSBox-X 2026.10.01, `memsize=63, dpmi=true, dpmi big block size=4096, cputype=pentium` | `dosbox-x -conf dosbox-x.conf -c "mount c <dir>" -c "c:" -c "ACB.EXE c …" -c "exit"` | **no output at all**: the redirected log stays empty and no archive is written; the run hangs inside the extender init until killed. The same build runs the 16-bit `v0_dos` binary correctly |

So: use QEMU for the natives, DOSBox for the 16-bit rebuild. If a DOSBox variant is needed
for the natives, the open knobs to try first are the extender's own placement (the faulting
address is constant, i.e. the DPMI/extender memory layout, not the file), `machine=`,
and a different DPMI host.

> **Discrepancy to resolve, not hidden:** the 1.13b native report (not shipped) §11 records a
> DOSBox run of the 1.13b native whose archive was byte-identical to the QEMU reference.
> That record does not name the DOSBox build or the command line, and neither
> of the two builds above could run the native rungs tried (2.00c in both; 1.01a in Staging
> and in DOSBox-X). Until the emulator and the exact commands are recorded there, treat that
> row as "another emulator, unknown version" rather than as a DOSBox property.

---

## 6. The C ports (archiving on Linux)

```sh
make                       # ./build.sh: builds all eight rungs, then checks the md5 pins
./port/v200c_acb/acb       # prints the native's own usage text (b/bf/r/l/p/c, bN/bfN volumes)
```

Worked round trip (verified):

```sh
B=port/v200c_acb/acb
"$B" b t.acb big1.txt big2.txt     # archive FIRST, then the members
"$B" l t.acb                       # catalog: sizes, dates, 8.3 names
mkdir out && "$B" r t.acb out      # restores into a directory
```

Notes measured on the way: very small inputs (10 B and 12 B were tried) are refused with
*"The file(s) is (are) too small. You don't need compress."* — the native does the same
(the 1.13b native report, not shipped, §6: 256 B refused, 257 B accepted);
2.00c stores the member name **upcased** (`big1.txt` → `BIG1.TXT`); `r` restores the name
from the catalog, not from the archive-file name.

---

## 7. How the results were verified, end to end

The chain that turns "it ran" into "it is the same program":

1. **Native capture** — a run like §4 produces an archive + its log/listing. The
   captures (not shipped) are the per-rung native archives with their `serial_*.log`
   transcripts and console stdout sets; their pins are in the ladder table.
2. **The stand re-proves itself before anyone trusts it** — the 2.00c stand's
   `run_oracle.sh` must print `ORACLE MATCH` against the 2.00c oracle capture (not shipped, §4.4).
   A stand that cannot reproduce the oracle is not allowed to explain a divergence.
3. **Two legs, not one** — a port reproduces the native when *both* `md5(archive)` and
   `md5(restored)` match (the port is not its own oracle). The rule and the native-vs-port
   rows for the seven cells where the original's own decode is not invertible are in
   the corpus-run reports; the full matrix is [`docs/CORPUS_RUNS.md`](../docs/CORPUS_RUNS.md).
4. **Corpus matrix** — the corpus driver runs encode + decode over the 58-file corpus and
   writes a per-port `MANIFEST.txt`; the index [`docs/CORPUS_RUNS.md`](../docs/CORPUS_RUNS.md) and the nine
   `docs/corpus_runs/<port>.md` reports are rendered from it (idempotent: re-rendering
   gives the same md5). The corpus is the zlib-ng corpora clone pinned at
   `fd01e05b0e8d1736e7178427297f3790402d4bf4`.
5. **Gates** — the eleven `run_gate_*.sh` scripts of the 2.00c port (preflight, the 200c
   batch gate, context API and context CLI, depth cells, geometry rules and volumes,
   multi, volumes, wired decode) and the per-rung emulator stands; `./build.sh` re-checks
   the eight release pins.

---

## 8. Troubleshooting (all measured here or in this repo's stands)

| symptom | cause | fix |
|---|---|---|
| `Illegal command: acb` | the exe is not found — a short name after `cd` does not resolve | use the full path (`C:\ACB\ACB.EXE`) in the batch |
| a batch named `VER.BAT` never runs | `VER` is a DOS built-in | name it `PROBE.BAT` / `VER2.BAT` |
| a file literally called `&1` appears | `> LOG 2>&1` is not sh: DOS creates `&1` | only `> LOG` |
| archive differs between two runs of the same input | `mcopy` without `-m` (copy time in the catalog) | pin with `touch -d '1997-04-25 02:00:00'` in `TZ=ABC-4`, copy with `mcopy -m` |
| `mformat: Can't open ...` | mtools formats, it does not create | `truncate -s <size>` the image first (or `mformat -C`) |
| `MOUNT: Could not extract drive geometry from image`, then `MOUNT: Can't create drive from file` | a superfloppy FAT image mounted as a hard disk: DOSBox Staging answered this for every `-t hdd` form tried (`-fs fat`, `-chs`, `-size`, 8 MB and 40 MB) | do not mount it as an hdd: use a 1.44 MB image with `-t floppy`, or a host directory (§5.1/§5.2) |
| `MOUNT: Can't create drive from file` with a floppy image | the image size/layout does not match `-f 1440`/`-f 2880` | rebuild it with the matching layout (`truncate` to 1440K/2880K first) |
| DOSBox-X run "hangs" after the last command | it has no `--exit` | end the batch with `exit` |
| `For decompressing use ACB 1.%02d.` + `Process aborted` | wrong rung's decoder | use the rung that wrote the archive (or the 2.00c `NORMAL_mode` archive with 1.01) |
| `Time = N sec.` differs wildly | guest-side timing, emulator- and load-dependent | never use it as evidence |
| a `pkill qemu`/`pkill dosbox` "cleanup" killed someone else's run | the pattern also matches your own command line | kill by pid; one image name per instance |

---

## 9. How each measurement was made

Written from runs made on this host:

- §4.2/§4.4: the stand's `mkimg.sh` + `run_oracle.sh` → `ORACLE MATCH`,
  `bca58a26ec11e08a09fc9595f2fd87ab` (312 B), listing `04:25:97 02:00`.
- §4.2 manual variant: 8 MB FAT16 image, `mcopy -m` with the pinned mtime → the same md5.
- §4.3: the 2×2 knob matrix — CWSDPMI present/absent × mtime pinned/unpinned, all four cells
  run: `bca58a26…` (312 B) in both pinned cells, `d65e489d…` / `2687c4f5…` (both 311 B) in
  the unpinned ones.
- §4.6: 16-bit `AC.EXE` in a FAT16 image under QEMU → `7654a0cdb51012dd95cf9aa84b902bfa`.
- §5.1/§5.2: the same 16-bit binary under DOSBox Staging via a host mount and via a 1.44 MB
  floppy image → the same md5 both ways; DOSBox-X likewise (host mount).
- §5.3: the native failures, with the exact messages quoted (2.00c under both builds; 1.01a
  under Staging ended in the same `ABORT: Pagefault didn't correct page` and wrote no archive).
- §3/§8: the DOSBox hard-disk refusal — `-t hdd` with `-fs fat` / `-chs` / `-size`, on the
  8 MB and the 40 MB stand image, always `Could not extract drive geometry` or `Can't create
  drive from file`; the floppy and host-directory routes are the measured ones.
- §6: the port round trip (`b`/`l`/`r`) on `port/v200c_acb/acb` (`ed0020bb…`): the two
  restored members came back byte-identical to the inputs under their upcased names.

The 16-bit stand itself (`materials/v0_dos/`) and the Symantec build stand
(`materials/v0_symc/`) keep their own step-by-step `BUILD.md`; this file covers *running*
and *imaging* only.
