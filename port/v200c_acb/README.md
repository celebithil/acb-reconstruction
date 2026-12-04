# port/v200c_acb — ACB 2.00c (1997) in readable C

Byte-exact C transcription of ladder rung **2.00c** (04.25.1997), the top of the
ladder. The engine (`g200_*`) is transcribed **18/18** on the native engine
core and **wired in and live**: the CLI encode and decode entries call
`g200_engine_session`, so the archive
bytes this port emits come from the 2.00c engine itself, not from a twin.

**Scope of "byte-exact" on this rung.** Every archive and every console cell the
gates below assert on is byte-identical to the native. The one exception is the
**GEOMV listing arm**: on 11 of the B-images the native's own parser walks past
its `V`-byte output buffer into malloc headers, so the *decoded catalogue* is
byte-identical (33 040 B, md5 `ee67b035bc96f12b713f9865340a77fa`) while the
*listing* tail is native heap content that cannot be reproduced from the archive
(`GEOMV-ACCEPT 11/0`, `GEOMV-POSCTL 1/0`, `GEOMV-LIST 0/11`). That arm
is why the geometry gate is one-sided. See the scope block in [`docs/SPEC.md`](../../docs/SPEC.md).

**Console exception on the restore path, measured.** When a restore's
engine session ends with the native's own failure report, the native prints one
more line after its `Time = ... sec.` line: `Error archive file` — and leaves the
restored file on disk. Measured on `silesia/mr`, a member whose restore is
non-invertible **in the original** (see the Findings of [`docs/CORPUS_RUNS.md`](../../docs/CORPUS_RUNS.md)):
the native `D.LOG` ends `... 9963520    bytes Time = 27089 sec.` /
`Error archive file`, and this port prints the same progress markers and the same
`Time` line but not that last one. Everything else on that path is byte-identical
in the pinned capture regime (guest name `MR.BIN`, mtime 1997-04-25 02:00):
archive `8c4161c301b05ba0cecd72e274097b95`, restored
`ffd93796d35af4014c925e6c35aa55cc`, native and port equal on both legs. Under
another name or date the archive and the restored bytes both differ while the
divergence point stays at input byte 5 785 763 — the site is content-bound.
Whether that line is printed at all is a question about the console, not about the
bytes, and it belongs to the same family as the `post-gate archive error`
deviation recorded for 1.17a (the 1.17a tolerance notes, not shipped: there
the port printed the line *plus* a spurious `Process aborted`; here it prints
nothing). Recorded as a console deviation, not as a byte-cell failure.

**The member size is 26 bits, and the port reads and writes all 26.** A catalogue record is `prefix 0x00 name 0x00 size[3] stamp[4]`, and the two
HIGH bits of the member size ride in stamp bits 30..31 (the stamp's own fields end at
bit 29, so `pack_200_stamp` leaves 30..31 free):

```
member size = size24 | ((stamp >> 30) << 24)          ceiling 2^26 = 64 MiB
```

That is not an inference from the record layout — it is the original's own behaviour,
measured under QEMU on the one member that exercises it: the native 2.00c EXE packs
`neuro/asl16.nii` (**19 071 328 B**, i.e. stamp bit 30 = 1), lists `19071328`, prints
`Data size= 19 071 346` (catalogue 18 + the 26-bit size) and restores the file
**byte-for-byte** (md5 `9c2f52dfac6b03ccf73dbfcaa81b3999`, equal to the input). A
24-bit-only write and read returns the six corpus members at
or above 16 MiB as `size & 0xFFFFFF` bytes - a **port bug, not a format
limit**; a static reading of the 3-byte field at face value stops at 24 bits.
Nothing moves on a green cell: for `size < 2^24` both packed bits are zero,
so the archive bytes are unchanged; the pinned asl16 port run reproduces the native
archive `f60e393dd4bdf5a8bbf9df5a4671ec53` bit for bit and the same restored md5.

| | |
|---|---|
| Canonical build | `make -C port/v200c_acb acb` — **`gcc -m32`** |
| Pin (release anchor) | `ed0020bb45ff92d8e45a6605a2018d2f` — `md5sum port/v200c_acb/acb`, size 145 936 B; `./build.sh` checks this anchor |
| Gate | the volume-read hole gate — **PASS=15 FAIL=0, controls=3** (the middle-volume hole: native restore, the measured window dumps, the seed table vs the flat image, the join; **standalone**) |
| Gate | the 2.00c gate-of-gates — **GATE PASS=19 FAIL=0** |
| Gate | the 2.00c depth-cell gate — **PASS=25 FAIL=0** (the only class that reads STATE) |
| Gate | the 2.00c gate — **TOTAL PASS=90 FAIL=0** (71 byte cells + 19 console cells) |
| Gate | the 2.00c context gate — **CTX-200C 28/0** (the context container: reader/tag, priming, renewal writer, carry, + the two word-scaled bit helpers) |
| Gate | the 2.00c context-CLI gate — **CTX-CLI-200C 100/0** (the CLI seam and the reading verbs: the `name"context` split with the rightmost quote winning, its `b`/`r`/`l` wiring, the banner that is unconditional in `r`, the third message, the shared tag reader — driven through the real command line) |

One gate is not a codec gate and is named here so it is never silent:

* the 2.00c geometry gate: `GEOMV-LIST 0/11`; the four rules it produced are covered
  by the standalone green geometry-rule gate. The unreadable tail is native heap
  behind the `V` buffer, so `GEOMV-ACCEPT` is green (`11/0`, plus `GEOMV-POSCTL 1/0`)
  while the byte arm is not satisfiable from the archive.
* the 2.00c wired-decode gate: `WIRED-DECODE PASS=3 FAIL=0`,
  `BYTES10 measured=10 PASS=10 FAIL=0 NOORACLE=2`, rc=0 — the engine itself is wired
  (the CLI decodes the native oracle the 2.00c REPSRC51 archive to the native's own
  bytes, `91700c72…`).
* the 2.00c preflight gate: `scored=30 PASS=30 FAIL=0 NOARCHIVE=12`.

The binary is **not tracked** (`.gitignore`: `port/*/acb`). `./build.sh` rebuilds
it from the committed sources and checks the pin above. The function map is
[`ENGINE_MAP_200c.md`](ENGINE_MAP_200c.md).

> The p10 header comment inside `ac_port.c` states the engine wiring, and the
> 2.00c gate suite reports
> `TOTAL 90/0`. Comment-only; the byte-neutrality is proved, not assumed
> (`make clean && make acb` reproduces the same pin).
