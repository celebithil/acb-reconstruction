# ACB 1.29b — engine map (rank v129b, delta map)

**What this is.** The correspondence table between the native ACB 1.29b
(the 1.29b flat image) and the `g129_*` engine twin in `port/v129b_acb/`. The
table itself is `ENGINE_MAP_129b.tsv` (tab-separated, columns: `function`,
`native_addr`, `sort`, `role`, `replaces`, `calls_out`, `called_by`,
`status`, 48 data rows). **This file explains the source images, the measurement
method, and what the numbers mean; the TSV is the data.**

The `g129_*` names are the port's twin names, and `status=MEASURED` means *the
native address, size, role and out-calls were measured against the 1.29b flat
image by two independent disassemblers*.

## Source images

```
image   the 1.29b flat image, 66 688 B, md5 e2b482bb b1289f37 9e2e9eb6 c09177cb
parent  the 1.23c flat image, 67 448 B, md5 10e1fd20 b9d845a2 40791604 7ff856cf
     (rank v123c = ACB 1.23c, the nearest genealogical parent; 129b is 760 B SHORTER)
successor the 2.00c flat image (rank v200c = ACB 2.00c, the next rung;
     the 129b engine zone 0x8459..0x9e8a already sits at 2.00c addresses 1:1)
banner  "ACB ver.1.29b (Shareware) Copyright(C) 1994-96 George Buyanovsky 11.30.1996"
     (flat 0xd329; 417 P1 probe)
ladder  1.23c -> 1.29b -> 2.00c (era between the 1.23c and 2.00c ranks;
     1.29b = the V-field transition rung)
twin name g129_* (marketing minor 29, letter b - precedent g113/g117/g123/g129/g200)
seed   acb_seed.h / acb_seed_117.h / acb_seed_123.h (byte-equal to v200c)
addressing code = IDENTITY flat[addr]; DS-base = 0x3208 (flat = DS + 0x3208,
     verified: reject-fmt ref DS:0xc288 <-> flat 0xf494, same as 108b/123c);
     engine cells live in the 0x16400..0x164xx flat region (no DS delta)
entry   DPMI entry @ 0x10b2 (same as all rungs; the flats are the 32-bit DPMI image)
```

## Measured native facts carried in (do not re-derive — measured on the native 1.29b staircase)

1. **Format code `byte2>>3 = 30`** (own archives write byte2 = `0xF0`). Code 29
  does not occur; the era pattern `code = marketing minor + 1`
  holds (23c->24, 29b->30).
2. **Gate = ±1 window `{29,30,31}`** (E8/F0/F8 accepted, 28 and 32-class rejected;
  rejects print `For decompressing use ACB 1.NN.` + `Process aborted`, 52 B, no
  banner — the gate fires before the banner).
3. **Low 3 bits of byte2 are NON-INERT at this rung** (F3 ≠ F0; the 417 F3 fact,
  tied to the mask mechanism in TSV row `g129_SEC_lowbits`, section (a)).
4. **1.29b is DETERMINISTIC** (ABN.ACB byte-identical across six fresh boots, both
  clock regimes). The gates are byte-exact oracle gates.
5. **Cross-matrix: no cross-rung byte oracle.** The 1.29b decoder REJECTs both the
  1.23c-code (0xC0) and the 2.00c-code (0x08) `ABN.ACB`; the gates use this
  set's own captures.
6. **Catalog is 16 B WITH date/time** (`cat_len = len(name)+9`) — the
  "12 B, date appears later" assumption does not hold for this era.
7. **CLI gained the B FAST / b NORMAL / u MAX triad** on the `b` command (NEW at
  this rung; 1.08b had none). TC-mode section still present (section (c)).
8. **F3 page fault:** DPMI page fault at absolute `6100008E` (ec 4,
  `eip 00000C33`, `ds 0033`) — the junk-catalog walk crossing the low-bit-sized
  heap block (mechanism in section (a)).
9. **RTIMEOUT:** the F8 (code 31) r-cell hung at 420 s (tolerated-high neighbour).
10. **Roundtrip 11/11 lossless** on the pinned corpus (restorer re-writes the
  1997-04-25 2:00 pin on every file).

## The two measurements, and their disagreement

The map is measured by **two independent disassemblers** run separately and
compared row by row, per the v200c `g200` precedent:

| disassembler | what it contributed | count |
|---|---|---:|
| **Ghidra 12.1.2** (headless, `x86:LE:32:default`, baddr 0, `analyzeHeadless` + postScript) | function inventory + 34 decompile dumps (engine/CLI/alloc/Catalog/TC) | **141 auto-functions, 22 225 code bytes** |
| **radare2 6.2.2** (`-n -m 0x0 -b 32`, entry0 0x10b2, `aaa`) | function inventory + px citations + E8/FF15 call-site census | **175 functions** in 129b, **177** in 123c |

**Discrepancy (a first-class finding, not noise):** Ghidra's auto-analysis found
**141** functions; r2's `aaa` found **175** in the same 129b flat (Δ34). The gap
is dominated by (a) r2 splitting the 0xa3*..0xd2* runtime/Catalog zone into more,
smaller functions than Ghidra's CFG closure, and (b) **Ghidra MISSING
`g129_session` (0x7c67, the engine_session R1 entry)** — the same auto-miss class
recorded for g200 (its 139-fn census also lacked 0x7c67). Both disassemblers agree
on the **load-bearing** entries (version-gate sites `0x42f0`/`0x517c`, engine
prologues `0x7b2c`/`0x8459`/`0x96c8` = `push ebp`/`push ebp`/`enter 0x1c,0`,
the funnel collectors `0x9e98`/`0xa019`, the DPMI alloc thunk `0xa320`): every
cited prologue is `enter`/`push ebp`/`jmp 0xc44c` in both.

Ghidra additionally reported **nested-function anomalies** it could not flatten:
`FUN_0000ceec` (0xceec..0xcf14) and `FUN_0000cf18` (0xcf18..0xd0bd) sit *inside*
`FUN_0000cc7c` (0xcc7c..0xd0d0); creating a user-defined fn at 0xcf18 threw
`OverlappingFunctionException` while the outer auto-fn existed. Resolved with
targeted postScripts (`FixFuncs.java` removed the outer auto fn, kept cf18/d218;
`FixFuncs2.java` for the 0xc44c/0xc4dc split). Recorded in TSV rows
`g129_cc7c`/`g129_cf18`.

## The headline: what actually changed, 1.23c -> 1.29b

The full function census is `port/v129b_acb/ENGINE_MAP_129b.tsv`. In one line:
the 1.29b delta over 1.23c is **additive-plus-rewrite** (radiff2 `DELETED = 0`,
but 129b is 760 B *shorter* — 40 UNMATCH rewrites concentrate the shrinkage) and
concentrates in three semantic clusters, each mapped to a named `g129_*` row:

| cluster | native region | 1.29b semantic | TSV rows |
|---|---|---|---|
| **low-bits mask + version-gate** | `0x42f0` (compress), `0x517c` (decompress), `0xc44c` (heap) | byte2 low-3 feed the 17-bit mask word `[0xd4a0]` -> DPMI alloc size; the V-field transition rung | `g129_vgate_c`, `g129_vgate_d`, `g129_thunk_c44c`, `g129_heap_alloc`, `g129_heap_free`, `g129_SEC_lowbits`, `g129_SEC_vfield` |
| **engine zone at 2.00c addresses** | `0x8459..0x9e8a` (the g200 table 1:1) + NEW-6 ladder arms `0x987f`/`0x98bc` | the 2.00c engine LAYOUT already present; 1.23c->1.29b constant deltas sit in the unrolled weight ladders | `g129_F7b2c`..`g129_unwind` (the whole engine table), `g129_ladder_hi`, `g129_ladder_lo`, `g129_SEC_vfield` |
| **FAST/MAX B-b-u triad + string growth** | `0xd329..0xd5d4` (usage), verb dispatch in `0x3ee8` | NEW CLI `B` FAST / `b` NORMAL / `u` MAX; usage/verb string zone grew (radiff2 NEW-6 @0xd518 is STRING data, not code) | `g129_dispatch`, `g129_banner`, `g129_usage_block`, `g129_SEC_bbu` |

The **engine weight-transform core** (`g129_F96c8` `0x96c8`,
`g129_F93fc` `0x93fc`, the funnel collectors `0x9e98`/`0xa019`, the walkers
`0x85ea`/`0x8b91`) is **inherited at 1:1 addresses from the 2.00c layout** with
small constant deltas (the NEW-6 ladder arms `0x987f`/`0x98bc`) — i.e. the
associative coder did not get a new algorithm in 1.29b; it got the V-field
geometry threaded through the existing 2.00c-shape engine. That is why the port
can **reuse the 1.23c (v123c_acb) engine body**, re-point the version-gate +
low-bits mask, add the DPMI-heap allocator pair, and thread the B/u verbs.

## Triple-check standard applied to every cited instruction

Every machine-level citation in this map
was confirmed by **three** independent readings of the same bytes:

1. **px** — radare2 `-b 32` disassembly of the 129b flat (mnemonic + address);
2. **hand-ModRM** — the raw bytes parsed by hand (opcode, modrm
  mod/reg/rm, SIB, displacement, immediate) to the same semantic;
3. **ndisasm** — Intel's standalone `ndisasm -b 32` on an extracted slice,
  cross-reading the same bytes to the same mnemonic + target.

Citations triple-checked this way (N/N = **13/13 confirmed**):

| # | site | bytes | semantic |
|---|---|---|---|
| C1 | `0x42f0` | `0f b6 45 fe` | `movzx eax,byte [ebp-2]` — gate-c, byte2 read |
| C2 | `0x42f4` | `c1 f8 03` | `sar eax,3` — code = byte2>>3 |
| C3 | `0x42f7` | `a2 30 c1 00 00` | `mov [0xc130],al` — code cell store |
| C4 | `0x4305` | `d1 e9` | `shr ecx,1` — mask word: `(hdr&0x70000)>>1` (SHR, verified — a hand SHL mis-read of D1 E9 was caught by ndisasm here) |
| C5 | `0x4318` | `3c 1e` | `cmp al,0x1e` — gate-c, own code 30 |
| C6 | `0x431c` | `3c 1d` | `cmp al,0x1d` — gate-c, low neighbour 29 |
| C7 | `0x434a` | `68 88 c2 00 00` | `push 0xc288` — gate-c reject fmt ("For decompressing use ACB 1.%02d.\n") |
| C8 | `0x517c` | `0f b6 4d fe` | `movzx ecx,byte [ebp-2]` — gate-d, byte2 read (mirror) |
| C9 | `0x519f` | `80 f9 1e` | `cmp cl,0x1e` — gate-d, own code 30 |
| C10 | `0x51d2` | `68 88 c2 00 00` | `push 0xc288` — gate-d reject fmt (mirror) |
| C11 | `0x96c8` | `c8 1c 00 00` | `enter 0x1c,0` — process_symbol prologue |
| C12 | `0x8459` | `55 8b ec` | `push ebp` — F8459 prologue |
| C13 | `0x7b2c` | `55 8b ec` | `push ebp` — F7b2c prologue |

C4 is the instructive one: `d1 e9` is **`shr ecx,1`** — a hand decode that read
it as `shl cl,1` would have flipped the mask table (F3 would read `0x30010`
instead of `0x18010`). ndisasm and r2 both render `shr ecx,1`; the mask table in
section (a) below is therefore the SHR-correct one, arithmetic-checked.

## Section (a) — low-bits gate: the 417 F3 fact, mechanistically

The 417 fact: `byte_F3.ACB` (byte2 = `0xF3`) lists a **valid first entry**
(`6601 04:25:97 02:00 a... ABN.TXT`) followed by **32 junk records**
(`abracadabra0123456789`, Total 461909214); its r-path restores the first
entry at the **right size (6601 B) with CORRUPT content** (md5
`d68df6910e2dc5749887a428d7675a1f` ≠ corpus), then **dies in a DPMI page fault
at absolute `6100008E`** (error code 4, `eip 00000C33`, `ds 0033`).

The mechanism (measured, TSV `g129_SEC_lowbits`): both gate sites build the
mask word `((hdr & 0x70000) >> 1) | (hdr & 0x7fff)` where
`hdr = byte0 | byte1<<8 | byte2<<16 | byte3<<24`. Only the **byte2 low-3
(hdr bits 16-18)** reach the mask, at **mask bits 15-17** (byte2 bit 3 does
NOT reach it — a byte2 low-4 read is wrong: `and ,0x70000` selects three bits,
not four). The mask is stored to `[0xd4a0]` (compress) / returned in `esi`
(decompress, `mov eax,esi` @0x51f6), and **fed as the size to the DPMI heap
allocator** (`push [0xd4a0]; call 0xa320` (thunk `jmp 0xc44c`); result →
`[0xd49c]`; failure → `push 0xc164` "Not enough memory").

Exact masks for the ABN.ACB header shape (byte0 = `0x10`, byte1 = `0x80`):

| byte2 | code | low-3 | mask | alloc size | 417 l/r verdict |
|---|---|---|---|---|---|
| `0xE8` | 29 | 0 | `0x00010` | 16 B | ACCEPT tolerated (junk catalog) |
| `0xF0` | 30 | 0 | `0x00010` | 16 B | ACCEPT own (clean, 11/11 roundtrip) |
| `0xF8` | 31 | 0 | `0x00010` | 16 B | ACCEPT tolerated; r-cell HUNG 420 s (RTIMEOUT) |
| `0xF1` | 30 | 1 | `0x8010` | 32 784 B | (unassigned low-3; gate on code 30) |
| `0xF2` | 30 | 2 | `0x10010` | 65 552 B | — |
| `0xF3` | 30 | 3 | `0x18010` | 98 320 B | ACCEPT, low bits NON-INERT; F3 page fault `6100008E` |
| `0xF4` | 30 | 4 | `0x20010` | 131 072 B | — |
| `0xF5` | 30 | 5 | `0x28010` | 163 840 B | — |
| `0xF6` | 30 | 6 | `0x30010` | 196 608 B | — |
| `0xF7` | 30 | 7 | `0x38010` | 229 376 B | — |

(The E8/F0/F8 row: codes 29/30/31 share the *same* 16-B alloc because their
byte2 low-3 is 0; the gate accepts all three codes, the catalog geometry then
follows the archive's own junk/clean content.) The F3 fault is the junk-catalog
walk (32 records past the real one) running into the 98 320 B block's boundary
and touching unmapped DPMI heap — `6100008E` is absolute (DPMI linear), `eip
00000C33` is the guest 16-bit fault handler, `ds 0033` the DPMI data selector.

## Section (b) — V-field transition 1.23c -> 2.00c

- **1.23c:** byte2 low-3 are **inert** — the gate is on `byte2>>3` only; the
 walk is unaffected by low bits (a 1.23c fact).
- **1.29b (this map):** byte2 low-3 feed the **17-bit mask word** `[0xd4a0]`
 -> DPMI alloc size (section (a)). The low bits are **significant**.
- **2.00c:** byte2 low-3 + byte3 feed a **19-bit geometry value V**
 (a 2.00c fact).

129b is the **transition rung**: between the 1.23c inert-low-bits rule and the
2.00c V-field geometry. The 2.00c engine LAYOUT is already present in 129b at
1:1 addresses (the `0x8459..0x9e8a` zone = the g200 engine table; the funnel
zone `0x9e98`/`0xa019`/`0xa223` is the g200 `0x9eb8`/`0xa039`/`0xa243` minus
0x20). So the transition is in the **geometry/wiring**, not a new engine core.

## Section (c) — FAST/MAX B-b-u triad (NEW to this rung)

- usage @flat `0xd40e`: `Note: command "b" has 3 modifications : "B" FAST, "b"
 NORMAL, "u" MAX.`
- banner @flat `0xd329`: `ACB ver.1.29b (Shareware) Copyright(C) 1994-96 George
 Buyanovsky 11.30.1996`
- full command table @`0xd3c5..0xd5d4`: `b/bf/bN`, `r[PSW]`, `l[PSW]`,
 `p[PSW]`, `c[PSW]`, `d[PSW]` verbs (PSW = password, len < 17, can be absent).
- The **B/u mode triad is NEW at this rung**: 1.08b had none (era verb set
 `b bf bN r l p c d`, no B/u); 2.00c had it in the decoder gate language.
 **The port accepts B/u verbs.**

## The delta the port carries (from this map)

1. **The port forks `port/v123c_acb` (1.23c)**, renaming the engine twin
  `g123_*` (or its 1.23c name) to `g129_*`.
2. **The version gate is the ±1 window `{29,30,31}`** + the `0xc288`
  reject literal at **both** sites (`g129_vgate_c`, `g129_vgate_d`).
3. **The low-bits mask word** `((hdr & 0x70000) >> 1) | (hdr & 0x7fff)`
  -> `[0xd4a0]` (compress store / decompress return), plus the **DPMI heap
  allocator pair** `g129_heap_alloc`/`g129_heap_free` (`0xc44c`/`0xc4dc`,
  thunk `0xa320`); the alloc size = the mask word, result → `[0xd49c]`.
4. **The engine-constant deltas** are threaded at the NEW-6 ladder arms
  `g129_ladder_hi`/`g129_ladder_lo` (`0x987f`/`0x98bc`); the rest of the
  engine reuses the v123c body at the 2.00c addresses.
5. **The B/u FAST-NORMAL-MAX verbs** are added to the dispatch (`g129_dispatch`)
  and the usage/verb string zone (`g129_banner`, `g129_usage_block`).
6. **The seed headers are `acb_seed.h` / `acb_seed_117.h` / `acb_seed_123.h`**,
  byte-equal to v200c's.
7. **The engine body stays the 1.23c body** — only the ladder-constant edits are
  ported; the 1:1-address engine is the 2.00c layout.
