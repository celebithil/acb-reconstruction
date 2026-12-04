# ACB — FEC geometry, the password cell, and the CRC: what is measured

Scope: the **verifiable** part of ACB's error-protection layer, transcribed into
ports v108b (1.08b), v113b (1.13b), v117a (1.17a), v123c (1.23c) and v200c (2.00c). Ports v101a
(1.01a) and v102c (1.02c) are **not** touched — those rungs have no password at
all.

(The port names are the ladder's own rung directories `port/v<original>_acb`: 1.08b is
`v108b_acb`, 1.13b is `v113b_acb`, as the address table below shows.)

The **bit-level parity code is deliberately absent**, and its absence is a
decision with a reason, not an omission. Native `.acp` files **do** exist (as
captures taken outside this tree, like every other capture quoted below) and are
gated on — a 2.00c capture (`W.ACP`, 3379 B) and four 1.08b artifacts (three at
96 B, one at 37 454 B) — and they closed the *size* identity, `esi` = the
`.acp` byte count.
They did not close the generator; see "The higher rungs' primitive set, in
code" below for the measured reason (now including the 1.08b probe).

## The one-line summary

```
password cell  16 bytes, pre-loaded "123456789012345" + NUL
copy      len < 16 -> len+1 bytes (the NUL IS COPIED, default tail survives)
        len >= 16 -> exactly 16 bytes, no NUL
CRC       reflected, mask 0xfffffff7, seed 0, MSB-first per byte
        CRC16(default cell) = 0xd5ffae0a
S        archive LENGTH + 8
q        (S*8)/247 + 2
esi       ((255*q - 255) >> 3) + 1
ebx       isqrt(esi*8)
block_err    ebx>>3, printed ONLY when esi >= 0x2000
stoch_bits   esi>>4,  printed always
```

## Addresses, per rung

| rung | port | password cell | CRC | geometry | esi helper | isqrt | FEC bitset (runtime) |
|---|---|---|---|---|---|---|---|
| 1.08b | v108b_acb | DS:0xb608 | 0x6eb9 (rcl) | 0x7183 | 0x711b | 0x6dc0 | 0xe53f0 (BSS) |
| 1.13b | v113b_acb | DS:0xbbb8 | 0x6ef1 (rcl) | 0x71bb | 0x7168 | 0x6df8 | 0xe5480 |
| 1.17a | v117a_acb | DS:0xbe98 | 0x70d1 (rcl) | 0x739b | 0x7348 | 0x6fd8 | 0x1b63d0 |
| 1.23c | v123c_acb | DS:0xc408 | 0x70ad (add/sbb) | 0x7357 | 0x7304 | 0x6fb4 | 0x1acae0 |
| 2.00c | v200c_acb | DS:0xc128 | 0x7475 (add/sbb) | 0x771f | 0x76cc | 0x737c | 0x1ae6f0 |

The geometry function is **instruction-for-instruction the same shape in all
five rungs** — same `mov ecx,0xf7 / xor edx,edx / div ecx`, same
`push 0xffffff01`, same `cmp esi,0x2000`, same two `shr` for the printed values.
Only the addresses and the bitset base differ. The two format strings are
byte-identical across all five rungs:

```
DS "Maximal permissible size of block error ......... = %-9u bytes.\n"
DS "Maximal permissible quantity of stochastic errors = %-9u bits.\n"
```

(1.08b DS:0xbd38 / 0xbd79 · 1.13b 0xc2e8 / 0xc329 · 1.17a 0xc5c8 / 0xc609 ·
1.23c 0xcb8c / 0xcbcd · 2.00c 0xc8ac / 0xc8ed)

Two 1.08b specifics that differ from the four higher rungs, both measured:

* its bitset `0xe53f0` is **statically addressed** (a constant cell, not a heap
 pointer), and it lies beyond the end of the 0xB0000 file image — i.e. in BSS.
 On the higher rungs the address is a runtime allocation; either way the bytes
 are **absent from the image**, which is what blocks a static transcription.
* the codeword is assembled in that same static buffer and written straight out
 with `int 21h AH=40h` (flat `0x6833`); the dword-wise mask is
 `xor DWORD PTR [ecx*4+0xe53f0],eax` (flat `0x7176`). The block moves around the
 buffer are **64 bytes, not 16**, and the first one goes **out** of it: at
 `0x7336` (`push 0x10` = 16 dwords, `call 0x96dc` = `rep movsd`) the buffer is
 copied to scratch `0x1cff0`, and at `0x7389` the same 64 B are copied back.
 Measured against the native `.acp` bytes: the block is 64 bytes, not 16, and the
 copy goes out of the buffer, not into it.

## Two formulas that look right and are NOT

Both read plausibly off the disassembly and both are wrong; they are recorded
here so that they are not derived again.

**1. The `esi` chain does not involve the malloc size.** A formula of the shape
`((A*8 - 247 + 255*q) >> 3) + 1` gives, for the two oracle archives,
**710/37** and **760/38** where the captures say **559/33** and **599/34**.
What flat 0x76cc actually does: `esi` is argument 2, and the caller passes the
literal `push 0xffffff01`, i.e. **-255**. The loop adds 255 once per pass of a
`q`-long loop plus one more. So `esi = ((255*q - 255) >> 3) + 1`, and the
malloc-derived value never reaches `esi` at all.

**2. `S` is the archive length PLUS 8, and the +8 is load-bearing.** The `p`
driver opens the `.acb` (`int 21h AH=3Dh`), takes its size (`AH=42h`, flat
0x34b4), then `mov esi,eax ; add esi,8`, and passes *that* to the geometry
routine. The two large archives do **not** discriminate this (8657 and 8665 both
give q=282; 9275 and 9283 both give q=302). The small capture does:

| oracle capture (not shipped) | archive | S=size | S=size+8 | capture |
|---|---|---|---|---|
| `p_d_bypass.PROT.LOG` | 60 B | 4 bits | **6 bits** | **6 bits** |

`S = size + 8` it is, and that cell is in the gate precisely because it is the
only one that can tell the two apart.

## The block-error line is conditional

flat 0x7785 (2.00c) / 0x73bd (1.23c) / 0x7221 (1.13b):

```
cmp esi, 0x2000
jb <skip the block line>
```

This is why `p_d_bypass.PROT.LOG` has a stochastic line and **no** block-error
line at all: its `esi` is 96. A transcription that always prints both lines is
wrong on every archive below 8192.

## The CRC

One function serves both CRC forms. The `rcl` form (1.13b, 1.17a) and the
`add/sbb` form (1.23c, 2.00c) were verified to give the **same value**, and so
does rung-0's `crc()` (`materials/src/AC.C:91-100` — the byte-equal copy of
the original `AC.C`) evaluated at 32 bits with
seed 0 and polynomial 0xfffffff7:

```
lengths 0-1 exhaustive, length 2 stride 4, lengths 3-16 an LCG sample
(seed 0x12345678, 300 vectors per length) plus structured cases
= 6464 vectors, 0 divergences, all three forms pairwise
```

The missing `xor ebx,ebx` in the `add/sbb` form is safe: `sbb ebx,ebx` defines
`ebx` outright, so the stale value is erased. That is the **only**
cryptographic difference between 1.17a and 1.23c.

The port exposes a self-test that is **inert unless the environment names it**:

```
ACB_SELFTEST_CRC=1 ./acb b X.ACB /dev/null
acb: CRC-SELFTEST OK: CRC16(default cell)=0xd5ffae0a   (exit 4 on failure)
```

It is an environment variable and deliberately **not** a command-line flag: a
new `argv[1]` value would change what every gate sees for an unrecognised key,
and the gates are the thing that must not move.

## The codeword is not systematic — and it is transcribed

Two claims were made about whether `p` could be transcribed; one holds, one
does not:

* The FEC bitset (`0xe53f0` / `0xe5480` / `0x1b63d0` / `0x1acae0` / `0x1ae6f0`)
 is absent from the images entirely: the four higher rungs address it as a
 runtime allocation at or above `0xd298`, and 1.08b addresses a constant cell
 beyond the `0xB0000` file end (BSS). Still true, both ways.
* The claim that no `.acp` is produced by a native ACB is **false**: the
 capture `W.ACP` — **3379 B, md5
 `fcd703877674cb839c39ff0f05257d93`** — is a native `.acp`, written with its
 native `p` log (`P.LOG`). 1.08b has four of its own: `A1`/`A2`/`A3` (96 B each)
 and `BIG.ACP` (**37 454 B**), with 47 guest invocations indexed in the
 capture's results table.

### 1.08b (v108b_acb) — the same question, asked on its own artifacts

The 1.08b pair **36 260 B archive → 37 454 B codeword** is rich data (290 080
payload bits, both streams near-uniform: 1-byte self-similarity 1/256 at every
lag), so a *systematic* code — one that carries the archive inside the codeword
— would be obvious. It is not there. Measured by a codeword probe, whose
output is kept verbatim as the 1.08b read-path record:

| probe | best result | what chance gives |
|---|---|---|
| archive window (16 B, 64 B, … whole) present in the unmasked codeword | **none** ≥ 16 B | a systematic code gives 100 % |
| contiguous bit window, all **9 553** offsets | 50.338 % (z = 3.64 σ) | expected max of 9 553 fair-coin draws = **4.28 σ** |
| decimated embedding `codeword[k*i+phase]`, `k=1..8`, every phase | 49.981 … 50.598 % | each sits on its own expected max (50.000 … 50.527 %) |
| 247/255 bit interleave (the ratio the geometry suggests) | 50.2 % | 50 % — the layout is **not** that ratio |
| identity / byte-reversed / bit-reversed / dword-swapped, all **1 195** byte offsets | 0.50–0.54 % of bytes equal | expected 0.39 % + max-of-offsets ≈ 0.51 % |
| zero payload (`Z60`, `Z64`) | **28** and **22** set bits of 768 | a near-linear map over GF(2) with a small fixed header |

One exception is explained and is not a window:
a single 15-byte verbatim run, `archive[36224:+15] == codeword[37406:+15]`
(`f7f65557604075427d27d65774da03`), with the neighbouring 64 B at 23.4 %. The
run sits at `BUF+37450` before the `0x6e1a` sweep and at `BUF+37406` after it: a
local −352-bit (−44 B) shift inside the transposition, still byte-aligned.
Everything else in the stream is coded, and the writer/reader pair has a
byte-exact oracle in **both** directions (the native `.acp` emulation:
`A4.ACB`→`A1.ACP`, `BIG.ACB`→`BIG.ACP`, and both decodes back).

**The algorithm is present.** The 1.08b routines
`0x6e1a` / `0x6f5d` / `0x7130` / `0x716b` (writer) and
`0x6fd7` / `0x72b5` / `0x72f6` (reader) were decompiled with REA/Ghidra
(32-bit flat image, `x86:LE:32:default`) and cross-checked against a 32-bit
`objdump` disassembly, then transcribed. The measured pipeline is: geometry
(§ above) → header `{crc(0‖S‖archive), S}` at `BUF+prefix` → 255/247 block
sweep → the `0x6e1a` involution over `cw*8` bits → a dword XOR-mask keyed by
`crc(16 password-cell bytes)`. The writer is wired into `p`; the reader is
transcribed, validated and **wired into every reading verb**: `c` tests/
corrects in place and `d` restores and renames the `.ACP` back, and `l`/`r` —
including their PSW tails — run the measured open chain and decode the
codeword before the ordinary listing / restore. The **only** unwired DPE branch left is the in-key `b...pPSW` pack,
which writes DIFFERENT `.acp` bytes than a separate `p`.

The `.acp` bytes are therefore not a copy of the archive, and no window search
can recover them: the inverse pipeline is the only way, which is exactly what
the probes above measured before the code existed.

### What the new oracle closed

**`esi` is the byte size of the `.acp`.** That was always in the formula; now it
is checked against bytes instead of against a transcription of a printout:

| archive length | `esi` from the chain | `esi>>4` printed |
|---|---|---|
| 3233 | 3347 | 209 |
| **3234 … 3264** | **3379 = size(W.ACP)** | **211 = P.LOG verbatim** |
| 3265 | 3411 | 213 |

The `.acb` that produced `W.ACP` (`W.ACB`) was **not** captured, so the source
length is a **bracket**, not a number: `esi(N) == 3379` holds for exactly 31
values of `N`, 3234..3264. The "FEC overhead = 115 B" recorded with the
capture is a **member** of the implied range 115..145, not a measurement.

### What the new oracle could not close, measured

* `W.ACP` shares **no 8-byte run** with `TREE_mask_from_root.ACB` (longest
 common substring over all byte offsets: **0** at k=8).
* Its bytes are **not** those bytes XOR-masked: the stream `ACB ^ ACP[0:3264]`
 has **no constant residue class at any period 1, 2, 4, 8 or 16**.
* It is **not a byte-wise GF(256) cyclic RS code**. The 255-point DFT of every
 255-byte window, for every header offset 0..79, under all sixteen standard
 primitive polynomials (`0x11d 0x12b 0x12d 0x14d 0x15f 0x163 0x165 0x169 0x171
 0x187 0x18d 0x1a9 0x1c3 0x1cf 0x1e7 0x1f5`) and in both coefficient orders,
 has at most **4** zero coefficients out of 255; a random window gives ≈1. A
 cyclic `RS(255,·)` codeword would show `255-k` zeros. **0 of 13 windows at
 the natural split qualify.**

`3379 = 64 + 13·255` is an exact and *unique* decomposition with a header below
80 bytes, and the code does set the first 64 bytes aside
(`memcpy(bitset, 0x166f0, 0x10)` dwords, flat 0x78c9 / 0x7910). But the DFT
result above says those 255-byte windows are **not** codewords, so "13
codewords" is arithmetic, not structure. It is recorded because it is the next
thing a reader will notice, and it must not be mistaken for a measurement.

### The higher rungs' primitive set, in code

The primitives the 2.00c family uses reach the bitset only through
`bt`/`bts`/`btr`/`btc`/`bsr`/`bsf` — bit-serial GF(2) polynomial arithmetic, not
a GF(256) table:

| flat | role |
|---|---|
| `0x74f9` | XOR a shifted 7-bit window into the bitset |
| `0x7573` | bit-serial polynomial remainder (`bsf`/`bsr` + `btc`) |
| `0x73d6` | pairwise `btc` sweep over a sqrt-decomposed range |
| `0x7848` | count non-zero remainders (= the syndrome count) |
| `0x7889` | set aside 64 B, XOR the password CRC over `N>>2` words, count, CRC-check |

and the block count they need is `[0x1ae714]`, read once at flat `0x78ef`
(`mov esi,[0x1ae714]`) and **written nowhere in the 2.00c image** — measured by
scanning every occurrence of the 4-byte little-endian pattern in
`the 2.00c flat image`: a single hit, and it is the read. With that
cell unavailable statically and only one artifact to fit against, a parity
transcription on **that** rung would be a guess; 2.00c's `p` therefore still
refuses. The 1.08b rung did not need that cell: its geometry, mask and codec
were all reachable from its own flat image and its own artifacts, and it is
transcribed.

`p` on 1.08b prints the banner, both numbers, and the derived `.acp` **size** on
stderr (stdout stays byte-identical to the native logs), then writes the
codeword under the `.ACP` name and removes the `.ACB` — the native's rename.
`ACB_RC_UNIMPLEMENTED` (3) remains a **port choice** for every branch that is
still not implemented: there is no `ERRORLEVEL` anywhere in the native binaries
and no capture of a failing `p`/`c`/`d`. It is non-zero on purpose, so an unimplemented
branch can never be mistaken for a working one.

### `c` and `Error not found.` — now emitted, and why that is safe

`c` prints its native banner and then the verdict. On a clean `.ACP` the native's
second line is `Error not found.`, and it is a **claim about the bytes** of the
`.acp`: the native reaches it only when its syndrome count is zero. The port's
reader pipeline is wired into the verb, so the line is a verdict from
executed code — the 1.08b DPE gate checks it against the captured logs for
clean, wrong-password and one-bit-flipped cells, and checks that a corrected
file is rewritten to the canonical codeword. It is printed only by a path a
gate exercises.

## Gates

Three gates hold this layer: the port-level protection gate (76 PASS / 0 FAIL,
A..F below), the 66-md5 control (6 ports x 11 members, SHIFTED = 0), and the
1.08b DPE gate (137 PASS / 0 FAIL, over 1.08b `p`/`c`/`d`/`l`/`r` against its
own captures).

The 1.08b gate is **standalone on purpose**: the suite's 18-gate count is frozen
by the acceptance contract, and a gate that widens the suite silently would move
that number. It compares the port's `p` stdout to the 1.08b native logs with
`cmp`, compares **every produced `.acp` byte for byte** to the captured
artifact (A1/A2/A3 96 B, BIG 37 454 B, Z60/Z64/F64/ABN0, the 16-character
password cell), asserts the `.ACB` is gone afterwards and that a second `p`
reproduces the measured missing-file body, re-derives the three `.acp` mask
constants from the artifact bytes and joins them to the CRCs the port prints,
fires a negative control, and asserts that the still-unwired in-key `b...pPSW`
pack stays loud. The same gate also drives **`l` and `r`** with
this file's geometry: the open chain `.00b`→`.acb`→`.00p`→`.acp`, the
`This archive is protected.` line before the decode, the `<stem>.acb` listing
name, the deprotect-then-reopen order of `r` (delete the `.ACP`, create the
`.ACB`, then `Decompress :`), the wrong-PSW body, and the PSW tails.

The port-level gate asserts: **(A)** the CRC self-test in all four ports it
covers (v113b, v117a, v123c, v200c — 1.08b's copy of the function is instead exercised by
the mask joins of the 1.08b gate, which compare its CRC output against
artifact bytes);
**(B)** the password-cell CRC against an *independently written* AC.C
implementation, for six passwords — the short-password rows are the
discriminating ones, because a cell that copied the password **without** its
NUL gives a different CRC; **(C)** `p` stdout compared **byte for byte** against
three native captures; **(D)** the still-unwired in-key `b...pPSW` pack is loud and no
`.acp` is consumed by it (the codec's own `.acp` equality, and the `c`/`d`/`l`/`r`
reader cells, are asserted separately in the 1.08b gate);
**(E)** 1.01a/1.02c carry none of this code; **(F)** the native `.acp` is
present with its recorded size and md5, the **port's own** chain ends in
`esi = 3379` for archive lengths 3234 and 3264 with stdout byte-identical to
`P.LOG` (`cmp` on files — the captures end `CR CR LF` and `$(...)` would eat
them), one byte outside the bracket gives a different `esi`, and the bracket is
recomputed independently.

Section F is falsifiable, and the controls say what they break and what went red:

| control | what it breaks | what went red |
|---|---|---|
| CTRL-F1 | one byte flipped in a **copy** of `W.ACP` | its md5 — F1 would red |
| CTRL-F2 | the copy truncated by 1 B | the size check, and 3378 is not in the bracket |
| CTRL-F3 | `255*q-255` → `255*q-247`, rebuilt from a **copy** of `acb.c` | the size identity (`esi` 3380) |
| CTRL-F4 | `>>3` → `>>2` | the size identity **and** stdout |
| CTRL-F5 | `+8` → `+0` | **nothing at 3264 B, by design** |
| CTRL-F0 | a `sed` that matches nothing | refused, not counted as a control |

Three of these are worth keeping in the record:

* **CTRL-F3 taught the gate a limit, and the gate said so instead of passing.**
 stdout carries `esi>>4`, quantised to 16: `3379>>4 == 3380>>4 == 211`, so the
 stdout comparison is *blind* to a small `esi` error and only the stderr `esi`
 line can see it. Only the stderr `esi` line can red on a small error; a
 stdout-only control would be blind.
* **CTRL-F5 does not discriminate here**, and that is not a defect. `S = length`
 and `S = length + 8` agree at 3264 B (`q = 107` either way). The cell that
 separates them is the 60-byte capture, which is why it is in section C.
* The two canaries still stand: `S = len + 0` reds **only** the 60-byte
 cell, and a short password copied without its NUL reds **only** the three
 short-password rows.

No control writes over the object under test: the `.acp` mutations are made on
copies, and the source mutations are built from a copied `acb.c` linked against
the tree's `ac_port.c` into a private directory. The gate asserts afterwards
that `port/v200c_acb/acb.c` and `W.ACP` are byte-identical to what they were
before the controls ran.

## A trap in the 66-md5 control itself

The first draft of the 66-md5 control pinned `$SCRATCH/in` and then copied each
member into the per-port directory with a plain `cp`. **`cp` does not preserve
mtime**, and the native stores the input's date/time in the catalog, so the
archives tracked the wall clock: 44 of 66 rows differed between two runs of
*unchanged* binaries, which reads exactly like a 44-row regression. The script
uses `cp -p` and **asserts the destination carries the pin**, failing loudly
with `PIN LOST` otherwise. Measured on v200c_acb / ABN.TXT: pinned 60 B, unpinned
59 B. Validate the measurement against a known value before reading a number off
it — here, the pinned md5 is `19c9cba2…` for that cell.

## How this was measured

The measurements repeat from the tree: the CRC and geometry cross-check over
the 6464 vectors, a table of the 28 native `p` logs in the tree, and the
codeword probe over the 1.08b read path (is the `.acp` systematic? — its output
is the read-path record quoted above). A flat image is disassembled as 32-bit
DPMI PM code and its DS cells are read as `DS:x == flat[0x3208+x]`, only for
`x < 0xd298`; code xrefs are found by scanning `E8/E9/0F 8x rel32`, which is
the only safe way to attribute a string — reading by address alone gives 21–36 %
false positives.

One shared geometry text is held **once**, so the ports with a password cell
cannot drift: there are **six** of them — v108b, v113b, v117a, v123c, v129b,
v200c; v101a and v102c have none. The block carries the whole v108b DPE layer
(including the `.acp` parity generator and the working `acb108_cmd_p`) and one
shared geometry text for v113b–v200c. Its extent is a single span that both the
emitter and the writer take from the same definition, so neither can disagree
about where a block ends. The check is a byte comparison, not a parse; a red
check means a hand edit or a stale template, and the writer must not run until
the check is green.
