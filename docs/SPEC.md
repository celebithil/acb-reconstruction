# ACB — specification of the version ladder and archive formats

> **Language.** This is a public-facing specification and is written in English.
> Every measured number this document relies on is copied into it.

## Purpose and scope

ACB is a proprietary shareware archiver by George Buyanovsky (1994-1997, published
through the «Monitor» magazine line and shareware channels). This document specifies
its byte stream through the **version ladder**: each rung is one real `ACB.EXE`,
its port (C transcription) is verified byte-for-byte against the native binary in
**both directions** (encode and decode), and every gate carries a falsification
(negative control) that must turn it red.

The ladder is complete for step 0 and all eight ACB rungs. Step 0 (the `AC.C`
kernel) and versions 1.01a, 1.02c, 1.08b, 1.13b, 1.17a, 1.23c, 1.29b and 2.00c each
have a byte-exact port, gate-verified against the native `ACB.EXE` in both
directions plus negative controls.

> **Scope of "byte-exact".** The claim covers the archive/codec bytes, and it holds
> on every rung. One arm is outside that domain by construction: for `l` on an
> archive whose `byte2 & 7 != 0` (the GEOMV class), the native's own listing walks
> past the decoded `V`-byte buffer into its malloc headers with an unbounded
> `repne scasb`, so that byte criterion contains **native heap bytes** and is not
> derivable from the archive - the decode itself is byte-identical (33 040 B,
> md5 `ee67b035…`). The GEOMV gate therefore has an open byte arm and a structural
> arm of 11/11 (`GEOMV-ACCEPT 11/0`, positive control `GEOMV-POSCTL 1/0`); no codec
> cell is affected, and it is the only gate left open by design.

1.29b is gated on 11 archive members, a 20-cell version sweep and a determinism verdict;
its port `port/v129b_acb` is a fork of `v200c_acb` (2.00c), not `v123c_acb`: the
engine core is 91.9 % same-address identical against 2.00c and 3.7 % against 1.23c.
The 2.00c *byte gate* is `TOTAL 90/0` (71/71 byte cells). The 2.00c *engine* is
**wired in**: the CLI encode and decode entries call `g200_engine_session`, so the
archive bytes the port emits at this rung come from the 2.00c engine itself, not
from a 1.23c twin (measured - the port decodes the native 2.00c `REPSRC51.ACB` to
bytes identical to the native's `REPSRC51.BIN`).

## The ladder (all known versions)

Dates are the copyright date as the banner inside each `ACB.EXE` prints it
(mm.dd.yyyy). `byte2>>3` is the
format code a decoder checks against its own version; `byte2` is the raw second byte of
the 3-byte header. `ABN.ACB` is the native capture of `ABN.TXT` (26 639 B input) for
that rung. Binary fingerprints are full md5 prefixes of the version archives.

| # | Step | Version (banner ©) | Year | Format `byte2>>3` | `byte2` | Catalog | ABN.ACB capture | Binary (md5, size) |
|---|------|--------------------|------|-------------------|---------|---------|-----------------|---------------------|
| 0 | kernel `AC.C` → `AC.EXE` | article «Monitor» 8/94 | 1994 | — | — | — | — | rebuilt from the published source, not the 1994 disk |
| 1 | 1.01a | 3.09.1995 | 1995 | 1 | 0x08 | 12 B, no date | 66 B | `f5561564…` 55525 B |
| 2 | 1.02c | 4.12.1995 | 1995 | 2 | 0x10 | 12 B, no date | 66 B | `2779810d…` 54945 B |
| 3 | 1.08b | 6.30.1995 | 1995 | 8 | 0x40 | 16 B, date+time | 64 B | `5bdce4da…` 68833 B |
| 4 | 1.13b | 8.22.1995 | 1995 | 13 | 0x68 | 16 B, date+time | 59 B (two identical captures) | `48e39381…` 70289 B |
| 5 | 1.17a | 2.15.1996 | 1996 | 18 | 0x90 | 16 B | 59 B (two identical captures) | `bf36f564…` 71041 B |
| 6 | 1.23c | 6.23.1996 | 1996 | 24 | 0xC0 | 16 B | 60 B (two identical captures) | `80518b49…` 72577 B |
| 7 | 1.29b | 11.30.1996 | 1996 | 30 | 0xF0 | 16 B, date+time | 60 B | `b8a8a87d…` 71817 B |
| 8 | 2.00c | 4.25.1997 | 1997 | 1 | 0x08 | 16 B | 60 B (two identical captures) | `277af972…` 71849 B |

Step 0 has two cross-build stands on the same 1994 source —
`materials/v0_dos` (Open Watcom 2.0, DOS16 `huge`, 7 asm procedures
transcribed to C) and `materials/v0_symc` (Symantec C++ 6.1 — the build of
the original by its real 1994 compiler). They live in `materials/`, are
documented-in-place, non-canonical and unbuildable by the repo's
own `build.sh` — each stand carries a step-by-step `BUILD.md` instead, and
the Symantec compiler cargo (`BIN/`, `LIB/`) is not distributed (licensing).
Nothing in the ladder references their binaries.

## Archive container

Header: 3 bytes — `[cat_len_lo][cat_len_hi7|0x80][byte2]`. `cat_len` is the length of the
decoded catalog and is **15 bits, not one byte**: with `hdr = byte0 | byte1<<8 | byte2<<16`,
`cat_len = hdr & 0x7fff` = `byte0 | ((byte1 & 0x7f) << 8)`. **Byte 1 is not a bare `0x80`
flag** — bit 7 is the protection/ACP flag and bits 0..6 are the top seven bits of the length.
`cat_len` is `0x0C` for 1.01a/1.02c, `0x10` from **1.08b** on, and equals `strlen(entry name)+5`
in 1.01a (directory-record size). `byte2=0x80|0x08` (1.01a) means format 1 with the `0x80`
marker bit; from **1.08b** on the catalog is 16 B and carries per-file date/time. Byte 2's low
three bits additionally hold bits 15..17 of `cat_len` (native 2.00c flat 0x482d/0x482f/0x4834
 writes them, 0x4312/0x4318/0x432d reads them back).

The format field is `byte2 >> 3` (bits 3..7 of byte 2), while `cat_len`
contributes bits 0..2 of byte 2 plus bits 15..17, so the two fields do not collide.
The writer's own ceiling is `cmp [0xd4c0],0x40000` = **2^18 = 262144**, with the
native message `Title more than 256 Kb`. The representable range is 15 bits
(1.01a/1.02c/1.13b/1.17a) or **18 bits** (1.23c/2.00c), so **32768..262143 is
representable and the native both writes and reads it.**

 **THE HEADER IS PHYSICALLY 3 BYTES -- there is no byte 3 field.** The writer at flat `0x4844..0x4850` does
 `push 3` before its call, and `0x3538` is a **direct DOS `int 21h` with AH=40h** (write), not
 `fwrite`; `CX=3`, so only bytes 0,1,2 reach the file. Consistent with that, `[ebp-1]`
 (offset 1) has **zero** mentions across the rungs scanned. **Byte at file offset 3 is the FIRST
 PAYLOAD BYTE.** Verified here on five native captures: `fsize - 3 == Code size` on **5/5**,
 `fsize - 7` on **0/5**.

**MEASURED on the 2.00c flat image.** Reader: flat 0x431e —
`mov ecx,[ebp-4]` / `and ecx,0x70000` / `shr ecx,1` (0x432d/0x4333), `mov edx,[ebp-4]` /
**`and edx,0x7fff`** (0x4335/**0x4338**), `or ecx,edx` (0x433e), `mov [0xd4c0],ecx` (0x4340),
`push [0xd4c0]; call malloc` (0x4395/0x439b). Byte-for-byte second copy in the `l` handler at
0x5f8d..0x6089 (mask at **0x6020**, store at 0x6089). Writer: flat 0x4828..0x4841 —
`mov eax,[0xd4c0]; shl eax,1; and eax,0x70000; or [hdr],eax` (0x4828..0x4834) then
`mov eax,[0xd4c0]; and eax,0x7fff; or [hdr],eax` (0x4837/**0x483c**/0x4841), written as one
`fwrite` of 3 bytes at 0x484e/0x4850. Oracle: the native MANY300 capture
(header `ec 93 08`, 300 records, `cat_len = 0x13ec = 5100 = 300 x 17`). The
`catlen15` gate passes on it and its mutant control turns red. The catalog entry is `\0 + name + LE32(size)` at 1.01a; the
date/time fields (`stamp:4`, one packed LE32) appear at **1.08b** — **not** two LE16 words
(see the "false pin" note below).

Details of 1.01a's header and banner core and of the 1.02c/1.13b per-version maps
are in the per-rung documents named below.

## The format gate (`byte2>>3`)

A decoder accepts an archive only when `(byte2>>3)` matches its own format, otherwise it
prints `For decompressing use ACB 1.%02d.` — the number taken from the archive's own
field (so the message names the **format** number, not the marketing one; for 1.17a,
1.23c and 1.29b the format is marketing + 1). **The accept rule, the reject template and
the sweep oracle are PER RUNG:**

| rung | accept set on `byte2>>3` | class | reject template | native sweep |
|---|---|---|---|---|
| 1.01a | `{1}` | exact | `Unknown version of ACB` (names no format) | 1.01a reference archive |
| 1.02c | `{2}` | exact | `For decompressing use ACB 1.0%u?` (unpadded, `?`) | message-template probe |
| 1.08b | `{8}` | exact | `For decompressing use ACB 1.0%d.` (marketing form) | 11 LIST + 2 RESTORE |
| 1.13b | `{13}` | exact | `For decompressing use ACB 1.%02d.` | 12 |
| 1.17a | `{17,18,19}` | ±1 | `1.%02d.` | 7 |
| 1.23c | `{23,24,25}` | ±1 | `1.%02d.` | 7 |
| 1.29b | `{29,30,31}` | ±1 | `1.%02d.` | 12 `l` + 8 `r` |
| 2.00c | `{0,1,2}` | set | `1.%02d.` | 19 |

The **captured** pairwise cross-matrix exists for the
1.13b..2.00c subset:

| Archive (byte2) | 1.13b | 1.17a | 1.23c | 2.00c |
|---|---|---|---|---|
| 1.13b-code (0x68 → 13) | **OK** | 1.13 | 1.13 | 1.13 |
| 1.17a-code (0x90 → 18) | 1.18 | **OK** | 1.18 | 1.18 |
| 1.23c-code (0xC0 → 24) | 1.24 | 1.24 | **OK** | 1.24 |
| 2.00c-code (0x08 → 1) | 1.01 | 1.01 | 1.01 | **OK** |

Full cross-matrix: the 4×4 captured cross-matrix.
The 1.01a/1.02c format codes are also confirmed by their real reference archives.

**1.08b and 1.29b have their own native sweeps rather than cells in the 4×4 above**
(their catalogues are coded, and their captures are byte-2 patches of their own reference):

- **1.08b** is STRICT: the neighbours 7 and 9 REJECT (no ±1 arm). Its low 3 header bits are
 inert for gate AND payload (`G43` lists/restores identically to `G40`).
- **1.29b** accepts the ±1 window `{29,30,31}` and REJECTS both the 1.23c-code and the
 2.00c-code `ABN.ACB`. Its low 3 bits are **non-inert**
 (`byte_F3` lists a valid entry + 32 junk records, then page-faults on the `r` path).

The 1.08b port implements and is gated on this rule
(ENC 11/11 + DEC 11/11, falsified 4/4); its gate matrix entry is a strict
(tolerance-0) sweep.

## Key differences between rungs

- **1.01a → 1.02c**: version global moved
 (img `0x8790`=1 → `0x8560`=2) and the header `byte2 = ((_eae4>>16)&0xFF) |
 (version<<3)`; the version is read from the input archive at decompress; TPC weight
 arithmetic changed `imul` (32-bit truncated) → `mul` (full 64-bit) — the main core
 difference; the CRC-guard block `f6` was removed (constants `0x3EA0722B` /
 `0x14E0260E` absent in 1.02c); "Disk full!" guard added in compress. Large files are
 byte-exact (world192, bible, E.coli).
- **1.02c → 1.08b** (`port/v108b_acb/ENGINE_MAP_108b.{md,tsv}`): the catalog gains per-file date/time (12 B → 16 B,
 Data size 6613 → 6617) and the coder changes (Code size 63 → 61); the 3-byte header
 and the era's CLI verbs (`b bf bN r l p c d`) survive, and 1.08b adds a TC-mode
 (`archive"context`) syntax. Its format gate is STRICT (`{8}`). Verified byte-exact
 (`port/v108b_acb`, ENC 11/11 + DEC 11/11).
- **1.08b → 1.13b**: the coder changes again (Code size
 61 → 56); contextual p/c/d models ("Taught Channel") appear. Both builds are DOS/32A
 (Doug Huffman extender); coordinate systems: `runtime = file - 0x1409`,
 `rimg = file - 0x43F7`.
- **1.13b → 1.17a / 1.17a → 1.23c / 1.23c → 1.29b / 1.29b → 2.00c**: the encode/decode
 core, the container and the console layer evolve. Rung 1.29b widens the gate to the
 ±1 window `{29,30,31}`; rung 2.00c resets the format counter to 1 and keeps the 1.x
 rejection messages. For 1.29b the `1.23c → 1.29b` arrow is a *sibling* delta, not a
 parent edge: its fork parent is 2.00c (91.9 % same-address identity against 2.00c,
 3.7 % against 1.23c).

## Ladder anomalies (measured, not guessed)

1. **Format = marketing number + 1** for 1.17a (18), 1.23c (24) and 1.29b (30); for
  1.01a/1.02c/1.08b/1.13b the format equals the marketing number.
2. **2.00c (NORMAL_mode) writes format 1 (0x08)** — the same code as 1.01a: the 2.x
  line does not continue the 1.x scale (a reset of the format counter).
3. **Date/time fields appeared BY 1.08b** (12 B → 16 B catalog): **1.08b** already
  carries 16 B with date+time (`Data size 6617`; the 1.08b lister prints
  `04:25:97 02:00`). The exact introducing version between 1.02c and 1.08b is
  not captured. For 1.01a/1.02c pinning the mtime does not affect the stream at all.
4. **The coder model changed between EVERY pair of versions**: ABN Code size
  63→63→61→56→56→57→57→57. 113b → 117a keep equal Code size (56) but the streams already
  diverge at byte 5 (1-based) — a model seed/initialisation difference at equal output
  size. (1.08b at 61 stands a full step away from both neighbours.)
5. **The ladder pin is 1997-04-25 02:00 (wall clock) and it does take.** The four
  1.13b..2.00c references carry the same packed stamp `P = 0x00165118` (bytes
  `18 51 16 00`). The same four bytes read as two DOS LE16 words give
  `2020-08-24 00:00:44`, which is not what the field is: it is one packed LE32 stamp
  with no seconds. Evidence (all native): native listers print `6601 04:25:97 02:00
  a... ABN.TXT`; the native restorer sets mtime `1997-04-25 02:00:00 +0400`
  (= `1997-04-24 22:00 UTC`). See the time-zone rule in
  [`CONTRIBUTING.md`](../CONTRIBUTING.md): `dos_to_time()` ends in `mktime()` - DOS time is local time. **The 1.29b and 2.00c references take the pin
  too:** their native listers print the same line and their restorers set the same
  mtime on all 11 members; their raw packed stamp is not quoted above because their
  catalogues are coded (no fixed offset to read it from).

6. **Code size does not track archive size monotonically** (63→63→61→56→56→57→57→57 B for
  ABN); compare rungs only within one pin and one corpus.

## Reference-capture discipline

Oracles are captured by running the real `ACB.EXE` under QEMU/FreeDOS/CWSDPMI with
pinned mtimes and a `+04:00` zone, one capture directory per rung. A gate that pins its
input `touch -d` in the same `TZ` it runs the port under is self-confirming and is not
a test of the timezone contract at all. Full rule:
[`CONTRIBUTING.md`](../CONTRIBUTING.md), the time-zone rule.

## Per-rung detailed documents

| Rung | Port | Gate (allowed to rely on) | Key documents |
|---|---|---|---|
| 0 | `port/v0_ac` | 49/49 against the step-0 comparison | [`port/v0_ac/README.md`](../port/v0_ac/README.md), [`port/v0_ac/ALGORITHM.md`](../port/v0_ac/ALGORITHM.md) |
| 0b/0c | `materials/v0_dos`, `materials/v0_symc` (tracked; rebuilt per their `BUILD.md`) | via step-0 gate | their READMEs + BUILD.md |
| 1.01a | `port/v101a_acb` | protocol 28/28, serial parity 33/33 | [`port/v101a_acb/README.md`](../port/v101a_acb/README.md), [`port/v101a_acb/ENGINE_MAP_101a.md`](../port/v101a_acb/ENGINE_MAP_101a.md) |
| 1.02c | `port/v102c_acb` | protocol 11/11 | [`port/v102c_acb/README.md`](../port/v102c_acb/README.md), [`port/v102c_acb/ENGINE_MAP_102c.md`](../port/v102c_acb/ENGINE_MAP_102c.md) |
| 1.08b | `port/v108b_acb` | ENC 11/11 + DEC 11/11 (1 pin), falsified 4/4 | [`port/v108b_acb/README.md`](../port/v108b_acb/README.md), [`port/v108b_acb/ENGINE_MAP_108b.md`](../port/v108b_acb/ENGINE_MAP_108b.md) |
| 1.13b | `port/v113b_acb` | 60/0, multi 7/31/7/7 | [`port/v113b_acb/README.md`](../port/v113b_acb/README.md), [`port/v113b_acb/ENGINE_MAP_113b.md`](../port/v113b_acb/ENGINE_MAP_113b.md), [`port/v113b_acb/ALGORITHM.md`](../port/v113b_acb/ALGORITHM.md) |
| 1.17a | `port/v117a_acb` | ENC/DEC 22/22 | [`port/v117a_acb/README.md`](../port/v117a_acb/README.md), [`port/v117a_acb/ENGINE_MAP_117a.md`](../port/v117a_acb/ENGINE_MAP_117a.md) |
| 1.23c | `port/v123c_acb` | ENC/DEC 22/22, multi 25/7/18/7/7 | [`port/v123c_acb/README.md`](../port/v123c_acb/README.md), [`port/v123c_acb/ENGINE_MAP_123c.md`](../port/v123c_acb/ENGINE_MAP_123c.md) |
| 1.29b | `port/v129b_acb` (fork of `v200c_acb`) | TOTAL 66/0; GATE 22/0; falsified 6/6 | [`port/v129b_acb/README.md`](../port/v129b_acb/README.md), [`port/v129b_acb/ENGINE_MAP_129b.md`](../port/v129b_acb/ENGINE_MAP_129b.md) |
| 2.00c | `port/v200c_acb` | version gate 19/19, depth cells 25/25; byte gate 90/0 (71/71 byte cells) | [`port/v200c_acb/README.md`](../port/v200c_acb/README.md), [`port/v200c_acb/ENGINE_MAP_200c.md`](../port/v200c_acb/ENGINE_MAP_200c.md) |

Cross-matrix: **`PASS=98 FAIL=0 INFO=2 GAP=0`**. The `INFO=2` are the 2.00c x
101a/102c accept cells, which have no native post-gate transcript. The measurement
includes every subgate: a default run of the matrix exits **0** with
`PASS=98 FAIL=0 INFO=2 GAP=0`.

The engine maps begin at 1.01a: rung 0 (`port/v0_ac`) is the 1994 source kernel,
and there is no native flat image of it to measure rows against.

## Scope limits and unasserted cells

- **1.29b: two accept cells are NOT ASSERTED.** The port is byte-exact on every
 asserted cell, but the native `byte_F3 r` cell restores a corrupt first record and
 then dies in a DPMI page fault while `byte_F8 r` HUNG (420 s), so neither has
 a port expectation — the l-bodies of the accept cells are the native's deterministic
 wrong-depth garbage, and only the banner is asserted. The one partially modelled
 mechanism behind this is the DPMI allocation of the version-gate `mask`
 (the 1.29b tolerance note, not shipped, §1); implementing it is out of
 scope here.
- **1.17a / 1.23c tolerance.** The native gate is a three-branch selector, and the
 ±1 arms are transcribed so the cells pass on their own (empty gap list, `GAP=0`).
 **1.08b tolerance.** The 1.08b gate has no tolerance (`{8}` strict), and
 `port/v108b_acb` matches all 11 native sweep cells.
- **1.08b scope is single-pin.** Its oracle set is P0 only; the gate prints
 `SCOPE: 1 pin(s) only` so the narrowed scope is never absorbed into a green run.
- **Gate hygiene is not algorithm.** The wired-decode gate asserts the engine
 wiring; its anchor is `g123_seed_image_blobs(); g200_seed_image_blobs();` (exactly
 one match in the tree), and the engine it witnesses is wired:
 `WIRED-DECODE PASS=3 FAIL=0`, `BYTES10 measured=10 PASS=10 FAIL=0 NOORACLE=2`,
 rc=0. The `l`-guard gate: rc=0, `cells pass=13 fail=0`, `declared=8 controls=8
 (red=6 inert=2) NOT_A_CONTROL=0`, distinct first-failing cells=6 (floor 4). The
 GEOMV gate is not asserted, by design.
