# ACB 1.02c — engine map (rung v102c, delta map)

**What this is.** The correspondence table between the native ACB 1.02c
(the 1.02c flat image) and its transcription in `port/v102c_acb/`. The table is
`ENGINE_MAP_102c.tsv` (tab-separated, columns: `function`, `native_addr`,
`sort`, `role`, `replaces`, `calls_out`, `called_by`, `status`). **This file
explains the provenance, the measurement method and what the numbers mean; the
TSV is the data.**

`status=MEASURED` means the address, the size and the out-calls were measured
on the 1.02c flat image.

## Provenance

```
image    the 1.02c flat image, 49816 B, md5 36a2009783aff9f253ed5c66df736cab
ancestor the 1.01a flat image, 50396 B, md5 caffdba826248938f7324ca70fc9c33d
         (rung v101a, the direct parent)
banner   "ACB 1.02c Copyright(c) 1994-95 Buyanovsky Georgii & Nuserov Timur 4.12.1995"
format   byte2>>3 = 2; 3-byte header
catalog  12 B = [0x00][name][0x00][size:LE24]; cat_len = len(name)+5
address  flat-image offsets; a DS-relative cell x is at flat[0x3208+x]
```

The 1.02c image is 580 bytes smaller than 1.01a while adding a second gate: the
engine shrank where the 1.01a helpers were folded.

## Measured native facts

1. **Two gates, in order.** Gate A is byte 1 bit 7 (`arch[1] & 0x80 == 0` ->
   `For decompressing use ACB 1.00a`). Gate B is `byte2 >> 3 != 2` ->
   `For decompressing use ACB 1.0%d?`, with the raw shifted value printed and
   no zero-padding. Gate A wins when both are invalid.
2. **`r` and `l` share the gate.** The gate is inlined twice — in `cmd_r` at
   `0x3fef`/`0x4069` and in `cmd_l` at `0x4b3e`/`0x4bb1` — and the two verbs
   print byte-identical refusals. The abort helper is `0x41a8`.
3. **Catalog unchanged.** 12 B, `cat_len = len(name)+5`, no date or time.
4. **Decode cap changes.** The decode direction keeps the two calls on one
   shared cursor but the cursor cap becomes `min((cat_len + 256) * 2, 8208)`.
5. **Disk-full literal.** The 1.02c compress path references `Disk full!`
   (site `0x42d0`). The 1.01a image carries only
   `Disk full, input new path:`; the 1.02c image carries both literals, and the
   referenced one is `Disk full!`.
6. **Range step.** Five arguments, 351 B. The TPC weight step is a full 64-bit
   multiply, and the `f6` CRC guard of the 1.01a body is removed.
7. **Multiply/divide helpers shrink.** 48 B to 40 B and 86 B to 62 B.
8. **Comparator unchanged.** 177 B at `0x364d`, byte-identical to the 1.01a
   comparator.
9. **The coder roles are inlined.** As in 1.01a, the loops call
   `measure_match_run`, `copy_match_run` and `range_step` directly; the
   standalone match-coder and model-update functions appear only at 1.13b.

## Method

Addresses, sizes and the call graph come from radare2 `-n -m 0x0 -b 32` with
`entry0 = 0x10b2` and `aaa`: 155 functions, call graph from `agCj`. Every cited
prologue was re-read with `ndisasm -b 32` on an extracted slice (four prologues
for this image, 4/4 to the same mnemonic). Sizes are radare2 function extents;
rows whose function radare2 merges into a preceding block are measured by the
raw prologue and the call site. The gate sites were located by the absolute
reference to the reject literals (`0xb892`, `0xb8b2` in the flat image, which
are DS offsets `0x868a` and `0x86aa`). Byte-identity statements are md5 hashes
of the extracted slice.

The map follows the container and the coder spine, not every function.

## Headline: the second gate and the non-interactive writer

The 1.02c delta over 1.01a is small and concentrated:

| cluster | native region | 1.02c change | TSV rows |
|---|---|---|---|
| **header gate** | `0x3c98`, `0x4a18` | gate B added (`byte2>>3 == 2`), `1.0%d?` literal, gate shared by `r` and `l` | `cmd_r`, `cmd_l` |
| **writer** | `0x41c8` | the `Disk full!` literal is the one referenced (site `0x42d0`) | `cmd_b` |
| **decode cap** | `0x6178` | `min((cat_len + 256) * 2, 8208)` | `decode_loop` |
| **range step** | `0x6018` | 64-bit TPC multiply, `f6` CRC guard removed, 397 B -> 351 B | `range_step` |
| **helpers** | `0x65c8`, `0x65f0` | 48 -> 40 B, 86 -> 62 B | `range_mul_div`, `range_mul_div_cf` |

The container does not change shape: the header is still 3 bytes, the catalog
is still 12 B, and the scanner and comparator are byte-identical to 1.01a.

## The delta the port carries

1. **The port keeps the 1.01a generic kernel names.** `cmd_dispatch` and
   `volume_writer` are still inlined into `main` and `cmd_b`.
2. **`header_gate` becomes one shared helper** for `cmd_r` and `cmd_l`, with
   gate A before gate B and the `1.0%d?` form with the raw shifted value.
3. **`cmd_b` references the `Disk full!` literal** (site `0x42d0`).
4. **The decode loop carries the new cursor cap**, and `range_step` carries
   the 64-bit TPC multiply and no `f6` CRC guard.
5. **The two multiply/divide helpers are re-transcribed at their new sizes**;
   the 1.01a bodies do not apply.

## Not established

- The exact reason the 1.01a `f6` CRC guard disappears in 1.02c; the map
  records the removal, not a mechanism.
- Whether gate A and gate B are two separate helper calls or two inlined
  blocks in the native; the port treats them as one order-fixed pair, which is
  what the refusal captures show.
- Full function census beyond the spine; the radare2 inventory has 155
  functions and small helpers are named by address.
