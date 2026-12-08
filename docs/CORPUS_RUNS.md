# Full-corpus runs — every port over the main corpus

The main test corpus of this project is the **zlib-ng/corpora** repository,
out of repository by design: the tree carries the link, not the bytes.

* Corpus of record: <https://github.com/zlib-ng/corpora>
  (58 data files: `artificial/`, `calgary/`, `canterbury/`, `large/`,
  `miscellaneous/`, `neuro/`, `snappy/`, `silesia/`; the corpus repository's
  own
  [README.md](https://github.com/zlib-ng/corpora/blob/fd01e05b0e8d1736e7178427297f3790402d4bf4/README.md)
  is not a member of the run).
* Pinned corpus commit: `fd01e05b0e8d1736e7178427297f3790402d4bf4` — a clone of
  that commit supplied the bytes; the member set, each member's size and its
  `md5(X)` are fixed by that commit.
* Method. Per file: compress, restore, byte-compare; the per-phase budget is
  900 s. Status vocabulary:
  `OK` / `ABORT` (the original's ">100%" refusal contract — not a
  failure) / `TIMEOUT` (budget exceeded, a measured limit) / `ERROR`
  (round-trip broken and unexplained) / `STRADDLE` (round-trip broken
  **because the original is non-invertible there**: the restored bytes
  equal a pinned NATIVE decode, so the cell reproduces the original's
  own defect byte for byte — the straddle classification). The raw
  verdict stays `ERROR`; this page promotes only the cells a native pin
  backs, and there are two such pins:
  * the two step-0 cells, keyed by file (the step-0 kernel has a single
    rung);
  * ladder-rung cells, keyed `port|file`, made by running the native 2.00c
    EXE on the same member.
    That pin is **self-checking on both legs**: a cell is promoted only
    when the port reproduced the native ENCODE (archive md5 pair) *and*
    the native DECODE (restored md5 pair), so a hand-edited column or a
    port that stops matching the original leaves `ERROR` standing. The
    archive pair holds under the native capture regime (8.3 guest name +
    mtime pinned to 1997-04-25 02:00), which the matrix does not use — the
    coded name and the date are part of the stream, so the pin carries its
    own archive md5 instead of reusing the matrix's.

    That last point bounds what a promotion may say. The pin adjudicates
    the **member**, not the survey cell's exact bytes: the run copies the
    input, so the cell's catalog date/time is whatever the copy produced,
    and its restored bytes are therefore **not reproducible**. Measured on
    one member in two regimes: two archives (`MR.BIN` pinned,
    `MR` at the date of the run) restore two **different** md5s and still
    diverge at the **same** input byte; the survey cell is a third build
    that was never decoded into a kept file at all. So a promoted cell
    names its own (unpinned) archive and claims the defect SITE, not its
    restored bytes; the byte-level claim belongs to the adjudicating run,
    where native and port are equal.

  The pinned md5s are quoted in the promoted cells themselves.
* `binary md5` is the md5 of the binary the run **actually invoked**, built
  with `make` on this tree from the sources in the tree, not with a foreign
  toolchain. For every ladder rung it is the rung's release anchor in
  `port/<rung>/README.md`, the value `./build.sh` checks. The step-0 row is the
  one exception:
  `port/v0_ac/ac` is not a release anchor, so its column is whatever build
  the run used. Reproduce with `make`: a hand invocation that drops a rung's `LDFLAGS`
  (v108b needs `-no-pie`) yields a different binary and a wrong conclusion.
* Invocation per family: the step-0 kernel (`ac c X Z`, success rc=1)
  and the ladder rungs (`acb b ARCH FILE` / `acb r ARCH RTDIR`, success
  rc=0; the input's DOS-normalized name is coded into the archive
  payload, so the restore lands under the port's own `dos_name()`
  spelling).
* **One report per port:** the full 58-row table of each port is
  its own file under `corpus_runs/`; the port name in the summary below links
  to it. This page keeps the corpus link, the method, the summary matrix and
  the findings. `md5(Z)`/`Zsize` are the produced archive's; `note` carries the
  port's own progress marker or the failure reason.

## Summary

| port | binary md5 (the binary this run used) | OK | ABORT | TIMEOUT | ERROR | STRADDLE |
|---|---|---:|---:|---:|---:|---:|
| [`v0_ac`](corpus_runs/v0_ac.md) | `a0cafc5b8d7bf95fd61c2611f821e7e1` | 49 | 7 | 0 | 0 | 2 |
| [`v101a_acb`](corpus_runs/v101a_acb.md) | `c596fc9a7caa0c39f9116d2a368dfa69` | 50 | 1 | 0 | 7 | 0 |
| [`v102c_acb`](corpus_runs/v102c_acb.md) | `8a50e2c3daf181efbc042cb62155a7b5` | 49 | 1 | 0 | 8 | 0 |
| [`v108b_acb`](corpus_runs/v108b_acb.md) | `7ae6e966c6615a61da341a9afba40e85` | 30 | 24 | 0 | 4 | 0 |
| [`v113b_acb`](corpus_runs/v113b_acb.md) | `64528f13878e624448689d897ab8aaf4` | 51 | 1 | 0 | 6 | 0 |
| [`v117a_acb`](corpus_runs/v117a_acb.md) | `e8e186db3249cb1059e612a2425a62cb` | 51 | 1 | 0 | 6 | 0 |
| [`v123c_acb`](corpus_runs/v123c_acb.md) | `635d666bb2c5c1d34583736d84b426dd` | 51 | 1 | 0 | 6 | 0 |
| [`v129b_acb`](corpus_runs/v129b_acb.md) | `e0d0a6d624061b9b8425f7313451ee10` | 49 | 1 | 0 | 8 | 0 |
| [`v200c_acb`](corpus_runs/v200c_acb.md) | `ed0020bb45ff92d8e45a6605a2018d2f` | 56 | 1 | 0 | 0 | 1 |

Each row counts the cells of that port's own report and links to it.
The findings below are the analysis layer over all nine reports.

The `v129b_acb` row's md5 (`e0d0a6d6…`) is the binary its run actually
invoked. The current release anchor is `3f421eb2…` (size unchanged) — the
difference is the 2026-12-08 `ACB_PRESORT` stack→heap change, behaviour-neutral
(`run_gate_129b.sh` 66/0, `run_gate_129b_gate.sh` 22/0); see
[`corpus_runs/v129b_acb.md`](corpus_runs/v129b_acb.md).

## Findings

* **The v0 kernel's two cells are the original's own straddle defect, reproduced
  byte for byte.** The native 32-bit EXE behaves the same way, measured on the
  native leg (the `ow32` dos4g build of
  the 1994 kernel, DOS32A v26.1.2 under FreeDOS/QEMU), with the guest-side md5
  controls in place (`BOOK1.Z` `843d2bca…`, `BOOK1.SRC` `0a0fdbaf…`, `OOFF1.Z`
  `33f577f5…`):
  * the native **encoder is byte-identical to the port** — `c book1.src` writes
    `843d2bca…`, the archive pinned in the table;
  * the native **decoder does not crash — it corrupts**: `d book1.Z` returns 0,
    prints `Processing sucsessful finished!` / `Size_out= 768771`, and the restored
    file differs from the input from byte 35 346 (688 344 of 768 771 bytes wrong);
    `silesia/ooffice` (1328 s) differs from byte 4 053 147 (2 048 857 of 6 152 192).
    Both logs carry `DOS/32A warning (9003): real mode interrupt vector has been
    modified: INT 00h`;
  * the **port's own decode is correct at the crash**: its decoded prefix (`in_stream`,
    154 416 B, dumped under gdb) is byte-identical to the native decode, and the
    decoders' own progress traces agree at every checkpoint (ooffice 29 503/29 503;
    book1 227/228, the 228th being the port's crash point).
  The crash was the original's UB meeting a host allocator: `adjust_pred_table`
  indexes `Ix_TP[Val]` with `Val = (sshort)(len_string − Pr) < 0`, and `Pr` reaches
  256/257 on book1 and 2186 on ooffice because the decode path's
  `measure_match_run_swapped` is the one measure that is not clamped to `max_len`
  (9 and 3 events, all negative). Under DOS the word before the pointer array is a
  small integer, so the step write lands in the real-mode IVT and the codec state
  is untouched; under glibc `-m32` the same word is the chunk-size field (`0x411`)
  or zero and the write faults. One guard in `port/v0_ac/ac.c` (header note 6)
  performs the up-step only for an in-range `Val` — skip, **not** clamp: a clamp
  would diverge from the native. With it the port's
  decode is byte-exact against the native on both files (`book1` `98960682…`,
  `ooffice` `9f4c864b…`), the step-0 comparison gate stays 49/0, and the two
  cells read `STRADDLE` above (the raw verdict stays `ERROR`; this page
  promotes them against the native pin for the two step-0 cells). The straddle
  class and its SIGSEGV addendum are established; the native ooffice leg, the
  trajectory equality and the shipped guard confirm them.
* **The rung `ERROR` cells are still unexplained — and size is only a proxy.**
  The decode completes (`rc=0`), the restored file exists, but its bytes differ
  from the input. The per-rung failure boundary varies —
  v101a on 7 of the large members (including `silesia/dickens`,
  ≈10 MB), v102c on 8, v113b/v117a/v123c on 6, v129b on 8 (adding `silesia/mr`
  ≈9.9 MB and `silesia/reymont` ≈6.6 MB) — and v200c on **0**, where
  `silesia/mr` is its promoted `STRADDLE` cell and `silesia/reymont` is `OK`. The v0 evidence
  above warns against reading the trigger as size: `silesia/osdb` (10.1 MB),
  `reymont` (6.6 MB) and `dickens` (10 MB) are **OK** rows while `book1`
  (0.75 MB) is the straddle cell — what matters is whether a length walk crosses
  256. The >window multi-chunk class has a gate that proved byte-exact
  round-trip against the native oracle at ≈1 MB
  (`kennedy.xls`, v101a/v102c); this run pushes the class to ≈51 MB, and
  no native oracle covers the ≥6 MB cells, so each `ERROR` cell is
  adjudicated against a QEMU capture of the matching native EXE. **Two classes
  are settled that way: `silesia/mr` (next bullet — the original's own defect)
  and the six ≥16 MiB cells (the bullet after it — a port defect).**
* **`silesia/mr` on 2.00c is the ORIGINAL's own non-invertibility — measured on
  the native, reproduced by the port byte for byte.** The native 2.00c
  EXE (`277af972…`, CWSDPMI under FreeDOS/QEMU) was run encode → decode →
  listing on the same
  member the matrix ran as `silesia/mr`, staged as `MR.BIN` with its mtime pinned
  to 1997-04-25 02:00:
  * **encode: identical.** The native writes `8c4161c3…`, 2 554 216 B; the port,
    under the same guest name and mtime, writes exactly that archive. The
    matrix's own archive for this member differs from it only in the coded NAME
    and the catalog DATE/TIME, both part of the stream, not a coding difference:
    `Data size=` reads 9 970 579
    for `MR.BIN` and 9 970 575 for `mr`, exactly `filesize + strlen(name) + 9`.
  * **decode: identical, and both are wrong.** The native restores
    `ffd93796…`, which differs from the input from byte 5 785 763 (line 73 377)
    to EOF — 3 161 367 of 9 970 564 bytes wrong, in 744 327 runs. The port's
    decode of its own archive gives that same md5, and its 343 progress markers
    are the native's 343 numbers in the same order.
  * **the original reports the failure itself.** The native's decode log ends
    with `Error archive file`, after printing `Time = 27089 sec.` and leaving the
    wrong file on disk with `rc=0`. The port prints the same progress markers and
    the same `Time` line but not that one — recorded, with this capture, as the
    rung's console exception in [`port/v200c_acb/README.md`](../port/v200c_acb/README.md). Here that line is the
    original's own statement of what the matrix sees as a round-trip mismatch.
  * **the trigger is a byte position of the input, not a size.** Round-tripping
    prefixes of the member through the port is clean up to 5 785 762 B and breaks
    from 5 785 763 B on: the defect fires at one content event. On truncated
    inputs the tail then differs by ±3 bytes (the final flush), which is why the
    prefix probe's first-diff byte is not monotone in the prefix length. It also
    explains why `dickens` (9 991 663 B) and `x-ray` (8 474 240 B) are `OK`
    while this 9 970 564 B member is not.
  * **the defect site is content-bound; the restored bytes are not.**
    The same member and the same port give two archives for two regimes, and both
    diverge from the input at the **same byte 5 785 763** while restoring
    **different** md5s: `MR.BIN` with the mtime pinned to 1997-04-25 02:00 gives
    `8c4161c3…` (2 554 216 B) → `ffd93796…`; `MR` with the mtime of the run gives
    `92f891d2…` (2 554 213 B) → `10f68814…`. The matrix cell is a third
    build whose restored file was not kept, so its restored bytes are unknown —
    which is exactly why the promotion names the member and the site instead of
    those bytes. The coded NAME and the catalog DATE/TIME sit
    in the same coded stream as the payload, so they move the whole model
    trajectory, but not the content event that breaks the decoder. Consequence for
    method: an oracle measured in one regime is **not** an oracle for a cell
    measured in another.
  Consequence: any clamp, guard or "fix" applied to the 2.00c decoder for this
  cell would be a **regression** — the port is already byte-exact against the
  original on both legs. The cell is therefore promoted to `STRADDLE` above
  against the native pin, whose two md5 pairs are what the promotion checks; the
  promotion is an adjudication of the **member**, with the
  regime bound stated in the cell itself. Cost of that evidence: ≈35 min of native
  run for the work the port does in 1 m 45 s (encode) + 1 m 13 s (decode).
* **The six ≥16 MiB cells were a PORT bug, not the format: the member size is
  26 bits, and this run has them all `OK`.** They are exactly the
  members at or above 2^24 bytes — `neuro/asl16.nii` 19 071 328,
  `neuro/asl32.nii` 38 142 304, `silesia/mozilla` 51 220 480, `silesia/nci`
  33 553 445, `silesia/samba` 21 606 400, `silesia/webster` 40 527 865 — and
  the format's 24-bit member size does not explain them: the native 2.00c EXE
  (same stand, `asl16` staged as `ASL16.NII`, mtime pinned 1997-04-25 02:00)
  archived it as `f60e393d…` (8 037 906 B), listed `19071328`, printed
  `Data size= 19 071 346` and **restored all 19 071 328 B byte for byte**
  (`9c2f52df…` = the input): the original does not truncate a ≥16 MiB member.
  The catalogue stores the member size in **26 bits** — the low 24 in the
  record, the top two in stamp bits 30..31 (`size = size24 | ((stamp >> 30) <<
  24)`, ceiling 2^26 = 64 MiB, the same 64 MB the walk admits from 1.08b).
  A port that writes and reads only the low 24 bits restores
  `size & 0xFFFFFF` bytes with `rc=0` — a port defect that comes from reading the
  3-byte field as the whole size. The port packs and unpacks the 26-bit value
  at three sites (single-file encoder, walk encoder, `r`; `l` already prints
  the 26-bit value); for `size < 2^24` the two packed bits are zero, so no
  other cell moves. Verified in the pinned regime: the port's archive is the native's
  `f60e393d…` bit for bit and the restored file is `9c2f52df…`. In this matrix
  (unpinned mtime, so its own archives differ in the catalogue stamp) all six
  round-trip **OK**. The older rungs still write 24 bits — their six cells are
  unchanged and remain open, of the same kind; what
  is and is not measured there is stated with each report.
* **v108b aborts on 24 of 58** — the under-mature 1.08b kernel applies
  the original's ">100%" refusal to most text/large inputs
  (all `canterbury/`, all `large/`, most `artificial/` and `snappy/`);
  recorded as the contract, not as a failure. It still carries 4
  large-member `ERROR` cells of the class above.
* **`artificial/a.txt` (1 B) aborts on every rung** — the 1.01a+ tiny-file
  contract (the recorded tiny-file cell); the v0 kernel compresses it
  fine (`Z` = 5 B, OK above).
