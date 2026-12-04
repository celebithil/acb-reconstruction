# ACB 1.08b — engine map (rank v108b, delta map)

**What this is.** The correspondence table between the native ACB 1.08b
(the 1.08b flat image) and the `g108_*` engine twin in `port/v108b_acb/`. The
table itself is `ENGINE_MAP_108b.tsv` (tab-separated, columns: `function`,
`native_addr`, `sort`, `role`, `replaces`, `calls_out`, `called_by`,
`status`). **This file explains the provenance, the measurement method, and
what the numbers mean; the TSV is the data.**

The `g108_*` names are the port's twin names, and `status=MEASURED` means *the
native address, size, role and out-calls were measured against the 1.08b flat
image by two independent disassemblers*.

> **Naming note.** The `function` column is the **map's key
> namespace** and is deliberately left unchanged, so that every row still
> resolves to the address it was measured at. Where such a key also became a
> port symbol, the port's copy is named by role and carries a
> `/* was <key> */` line at its definition: in this map's key set,
> `g108_8d1c` -> `lcp_symbol`, `g108_8d9b` -> `tpl_adjust_step6` and
> `g108_cat9b` -> `tpc_adjust_step4_sorted` (also `g108_8a0e` ->
> `lcp_mix_gate`, `g108_84b9` -> `tree_insert_descend`, `g108_8429` ->
> `tree_extend_leaf`, `g108_93a0` -> `tpc_adjust_step4`, `g108_row_cur` ->
> `flattener_start_bitpos`, `g108_row_end` -> `flattener_row_limit`,
> `g108_cb80` -> `lcp_scan_byte`, `g108_b3_local` -> `excluded_byte`; the four
> PPM cells `g108_ppm8c/90/94/98` keep their address suffix on purpose).
> Read the key here as "the address this row measured", not as a claim about
> the current C symbol. Identity proof: a build with the role names is
> byte-identical to one with the map key names.

## Provenance

```
image   the 1.08b flat image, 63704 B, md5 0d5386170fa30d524be1adefda9a3e0e
ancestor the 1.02c flat image, 49816 B, md5 36a2009783aff9f253ed5c66df736cab
     (rank v102c = ACB 1.02c, the nearest genealogical parent)
banner  "ACB 1.08b Copyright(c) 1994-95 Buyanovsky Georgii & Nuserov Timur 6.30.1995"
ladder  1.06b -> 1.07a -> 1.08a -> 1.08b (ACB1_08B.TXT)
     format BREAKS at 1.07a and 1.08a; 1.08b = bugfix-only over 1.08a
     (taught-channel bug + protected-listing bug)
twin name g108_* (marketing minor, no letter - precedent g113/g117/g123/g200)
seed   the 1.08b seed tables live inline in ac_port.c (no separate header)
addressing code = IDENTITY flat[addr]; the 1.08b model-table cells live in the
     0x1cb00..0x1ffff engine region (no DS delta applied to them)
```

## Measured native facts carried in (do not re-derive — the native 1.08b staircase)

1. **Format code `byte2>>3 = 8`** (own archives write byte2 = `0x40`). LADDER
  anomaly #1 ("format = marketing+1") does **not** apply.
2. **Gate = strict equality at 8** (7 and 9 rejected).
3. **Reject message `For decompressing use ACB 1.0<minor>.`** — the `1.0%d`
  marketing form (the `0xb788` literal, pushed at both gate sites).
4. **Catalog is 16 B WITH date/time** (`cat_len = len(name)+9`). Refutes the
  "12 B, date appears at 1.13b" assumption.
5. **1.08b is DETERMINISTIC** (ABN.ACB byte-identical across three fresh boots).
  The gates are byte-exact oracle gates, not roundtrip+size.
6. **Low 3 bits of byte2 are inert** (gate and payload).
7. **Roundtrip 11/11 lossless.**
8. **CLI gained the DPE verbs** `p`/`c`/`d[PSW]` and the TC context syntax
  `archive"context`; era verb set `b bf bN r l p c d` — no `B`/`u` (no FAST/MAX).

## The two measurements, and their disagreement (recorded, not silenced)

The map is measured by **two independent disassemblers** run separately and
compared row by row, per the v200c `g200` precedent:

| disassembler | what it contributed | count |
|---|---|---:|
| **Ghidra 12.1.2** (headless, `x86:LE:32:default`, baddr 0) auto-analysis | function inventory + 15 decompile dumps (engine/CLI/catalog/TC) | **152 auto-functions, 22 417 code bytes** |
| **radare2 6.2.2** (`-n -m 0x0 -b 32`, entry0 0x10b2) | function inventory + px citations | **181 functions** in 108b (the 1.02c flat: `ENGINE_MAP_102c.md`) |

**Discrepancy (a first-class finding, not noise):** Ghidra's auto-analysis found
**152** functions; r2's `aaa` found **181** in the same 108b flat. The 29-way
gap is dominated by r2 splitting the runtime/TC zone (`0x6dc0..0x7554`
push-`ebp` cluster and `0x8429..0xad40`) into more, smaller functions than
Ghidra's CFG closure. Both agree on the **load-bearing** entries (version-gate
`0x439b`/`0x52d0`, engine prologues `0x9033`/`0x9a2d`, EOL machine `0x9a82`,
catalog loop `0x93e9`): every cited prologue is `enter`/`push ebp` in both.
Ghidra additionally reported one **nested-function anomaly** it could not
flatten: `FUN_0000c3ec` and `FUN_0000c418` sit *inside* `FUN_0000c17c`'s body
(0xc17c..0xc5d0); creating a single user-defined `0xc17c` required removing both
nesteds first. This is logged in the TSV row `g108_tail1`, not silently dropped.

## The headline: what actually changed, 1.02c -> 1.08b

The full function census is `port/v108b_acb/ENGINE_MAP_108b.tsv`. In one line:
the 1.08b delta over 1.02c is **additive, not subtractive** (radiff2 forward
`DELETED = 0`) and concentrated in three semantic clusters, each mapped to a
named `g108_*` row above:

| cluster | native region | 1.08b semantic | TSV rows |
|---|---|---|---|
| **version-gate + catalog-16B** | `0x3f34` (main), `0x44e1` (compress) | `byte2>>3==8` gate; catalog widened 12B->16B with date/time | `g108_vgate`, `g108_vgate_gate2`, `g108_diskfull`, `g108_cat9a` |
| **TC-mode / taught-channel** | `0x93e9` (8-entry table walk), `0x9a2d` (EOL+range step) | `archive"context` syntax; taught-channel bug fixed | `g108_cat9b`, `g108_range_step`, `g108_eol_machine` |
| **protected-listing bugfix** | `0x6563` (deprotect) | 1.08b's *only* two bugfixes: TC bug + protected-listing bug | `g108_deprotect`, `g108_passed` |

The **engine weight-transform core** (`g108_engine_core` `0x9033`,
`g108_engine_core2` `0x8de2` + the three small leaves `0x8d1c`/`0x8d59`/`0x8d9b`)
is **inherited from 1.02c with small local edits** (the high-ratio UNMATCH
cluster `0x8d5b`/`0x8f45`/`0x90cc`, ratios 0.94-0.98) — i.e. the associative
coder did not get a new algorithm in 1.08b, it got the 1.07a/1.08a format
constants threaded through it. That is why the port can **reuse the 1.02c
(v102c_acb) engine body** and only re-point the version-gate, catalog record size,
and the three new/edited helper leaves.

## Triple-check standard applied to every cited instruction

Every machine-level citation in this map
was confirmed by **three** independent readings of the same bytes:

1. **px** — radare2 `-b 32` disassembly of the 108b flat (mnemonic + address);
2. **hand-ModRM** — the raw bytes parsed by hand (opcode, modrm
  mod/reg/rm, SIB, displacement, immediate) to the same semantic;
3. **ndisasm** — Intel's standalone `ndisasm -b 32` on an extracted slice,
  cross-reading the same bytes to the same mnemonic + target.

Citations triple-checked this way (N/N = **6/6 confirmed**):

| # | site | bytes | semantic |
|---|---|---|---|
| C1 | `0x439b` | `a0 30 b6 00 00 ; 3c 08` | `mov al,[0xb630] ; cmp al,8` — version-gate, compress path |
| C2 | `0x52d0` | `a0 30 b6 00 00 ; 3c 08` | `mov al,[0xb630] ; cmp al,8` — version-gate, decompress path |
| C3 | `0x9033` | `c8 1c 00 00` | `enter 0x1c,0` — engine-core prologue |
| C4 | `0x903f` | `8b 15 98 cb 01 00` | `mov edx,[0x1cb98]` — first engine-cell load (32-bit memory, reg=EDX) |
| C5 | `0x9a2d` | `c8 28 00 00` | `enter 0x28,0` — range-step / EOL-machine prologue |
| C6 | `0x9a82`/`0x9a87`/`0x9a8c` | `80 fb 20 ; 80 fb 09 ; 80 fb 0a` | `cmp bl,0x20/9/0xa` — the text EOL filter triple |

C4 is the honest one: `modrm=0x15` (mod00 reg=EDX rm=101=SIB) with the four
trailing bytes reading little-endian as `0x0001cb98`; r2 and ndisasm both
render it `[0x1cb98]`, and the hand read confirms a 32-bit memory load into
EDX. The exact SIB scale/index sub-fields are an encoding detail both tools
agree to collapse to the absolute cell; what is *measured* is the address
`0x1cb98`, which is the load-bearing fact.

## The delta the port carries (from this map)

1. **The port forks `port/v102c_acb` (1.02c)**, renaming the engine twin
  `g102_*` (or its 1.02c name) to `g108_*`.
2. **The version gate** is `cmp al,8` + the `0xb788` reject literal at
  **both** sites (`g108_vgate`, `g108_vgate_gate2`).
3. **The catalog record widens 12B -> 16B** (date/time) in `g108_diskfull` /
  `g108_cat9a`; `cat_len = len(name)+9`.
4. **Three new leaves are added** — `g108_8d1c` / `g108_8d59` / `g108_cat9b`
  (transcribed 1:1 from the 1.08b flat image) and the `g108_deprotect`
  protected-listing branch; the TC-mode `archive"context` parse is threaded.
5. **The 1.08b seed tables sit inline in `ac_port.c`** (there is no separate
  seed header).
6. **The engine weight-transform core stays the 1.02c body** — only the local
  edits at `0x8d5b`/`0x8f45`/`0x90cc` (high-ratio cluster) are ported.
