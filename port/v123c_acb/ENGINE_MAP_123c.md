# ACB 1.23c — engine map (rung v123c, delta map)

**What this is.** The correspondence table between the native ACB 1.23c
(the 1.23c flat image) and the `g123_*` layer in `port/v123c_acb/`. The table is
`ENGINE_MAP_123c.tsv` (tab-separated, columns: `function`, `native_addr`,
`sort`, `role`, `replaces`, `calls_out`, `called_by`, `status`). **This file
explains the provenance, the measurement method and what the numbers mean; the
TSV is the data.**

`status=MEASURED` means the address, the size and the out-calls were measured
on the 1.23c flat image.

## Provenance

```
image    the 1.23c flat image, 67448 B, md5 10e1fd20b9d845a2407916047ff856cf
ancestor the 1.17a flat image, 65912 B, md5 4eb64524155eab1f4d30d406730ee615
         (rung v117a, the direct parent)
banner   "ACB ver.1.23c Copyright (c) 1994-96  George Buyanovsky  06.23.1996"
format   byte2>>3 in {23,24,25}; NORMAL writes 24; 3-byte header
catalog  16 B = [0][name][0][size:LE24][P:LE32]; cat_len = len(name)+9
address  flat-image offsets; a DS-relative cell x is at flat[0x3208+x]
```

The image is 1536 bytes larger than 1.17a. The 1.23c engine is the active layer;
the 1.13b and 1.17a engines remain in the source file as version-ladder
references, and `acb.c` calls the `acb123_core_*` exports only.

## Measured native facts

1. **Gate window {23,24,25}.** The key/gate front end compares the version byte
   with `0x18`, `0x17` and `0x19` (`0x439d`); each accepted value writes a
   tuning triple. The decompress gate repeats the window
   (`cmp byte [...],0x19` at `0x5333`) and rejects at `0x5365`. NORMAL encodes
   with 24.
2. **Catalog 16 B.** `[0][name][0][size:LE24][P:LE32]`, `cat_len =
   len(name)+9`.
3. **The `Decompress : %s` line is gone.** The 1.17a CLI entry printed it; the
   1.23c entry does not.
4. **`process_symbol` grows to 1504 B.** The 1.17a body is 1044 B. The ladder is
   the same seven thresholds `0x2ec/0x37f/0x489/0x56f/0x63f/0x70f/0x75c`, with
   three extra guards `0x16b`, `0x10070` and `0xf870`.
5. **Main loop 1247 B.** The 1.17a loop is 554 B; the 1.23c loop absorbs more
   per-symbol work and still calls the two walkers directly.
6. **Match coder 1022 B** (1.17a 925 B) and **session 1453 B** (1.17a 1427 B).
7. **`range_step` is 680 B, the same size as 1.17a**, and the two bodies differ
   in 72 bytes across 39 runs.
8. **Trie.** `trie_insert_range` is 340 B and the separate child-slot insert of
   the earlier rungs is folded into it.
9. **Comparator unchanged.** 177 B at `0x3679`, byte-identical to the 1.13b,
   1.17a and 1.08b comparators.
10. **Multiply/divide helpers absent.** As in 1.17a, they are inlined into the
    range step.

## Method

Addresses, sizes and the call graph come from radare2 `-n -m 0x0 -b 32` with
`entry0 = 0x10b2` and `aaa`: 177 functions, call graph from `agCj`. Every cited
prologue was re-read with `ndisasm -b 32` on an extracted slice (four prologues
for this image, 4/4 to the same mnemonic). Sizes are radare2 function extents;
the comparator at `0x3679` is folded by radare2 into the preceding block and is
measured by its raw `enter 0x34,0` prologue and its qsort call site `0x4f36`.
The gate constants and the extra guards are read from the disassembly. The
range-step delta is an md5 and a byte-run count of the two 680-byte bodies.

The map follows the container and the coder spine, not every function.

## Headline: per-symbol work grows, the container stays

The 1.23c delta over 1.17a is an engine delta inside the same container:

| cluster | native region | 1.23c shape | TSV rows |
|---|---|---|---|
| **gate** | `0x3f34`, `0x50df` | window {23,24,25}, NORMAL 24, tuning triples | `g123_key_gate`, `g123_gate2` |
| **model** | `0x9ba6` | 1504 B, seven thresholds plus three extra guards | `g123_process_symbol` |
| **loop** | `0x8d38` | 1247 B, walkers called directly | `g123_main_loop` |
| **coder** | `0x9481`, `0x98fe` | match coder 1022 B; range step 680 B with a 72-byte delta | `g123_ctx_encode_decode`, `g123_range_step` |
| **trie** | `0x895e` | 340 B, child-slot insert folded in | `g123_trie_insert_range` |

The container is unchanged in shape from 1.17a: 3-byte header, 16-B catalog,
the same scanner and the byte-identical comparator.

## The delta the port carries

1. **The port stacks a third engine layer (`g123_*`)** over the retained 1.13b
   and 1.17a layers.
2. **The gate accepts {23,24,25}** and selects the tuning triple; NORMAL writes
   24.
3. **`process_symbol` is re-transcribed** with the three extra guards and the
   larger body.
4. **The main loop is re-transcribed** at 1247 B.
5. **`range_step` is re-transcribed** from the 1.23c 680-B body, not reused from
   1.17a (the two bodies differ).
6. **The trie child-slot insert is folded** into `trie_insert_range`; the
   separate row disappears.
7. **The CLI entry drops the `Decompress : %s` line.**
8. **The comparator is reused** from the `0x3679` form.

## Not established

- The purpose of the three extra guards (`0x16b`, `0x10070`, `0xf870`) inside
  `process_symbol`; the map records their presence and values, not their
  semantic.
- Which of the 72 differing bytes in the 680-byte range step are semantic and
  which are address or register- allocation differences.
- The packing scheme of the usage text expanded by `g123_key_gate`.
- Full function census beyond the spine; the radare2 inventory has 177
  functions and small helpers are named by address.
