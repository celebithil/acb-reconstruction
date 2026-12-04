# ACB 1.13b — engine map (rung v113b, delta map)

**What this is.** The correspondence table between the native ACB 1.13b
(the 1.13b flat image) and the `g113_*` transcription in `port/v113b_acb/`. The
table is `ENGINE_MAP_113b.tsv` (tab-separated, columns: `function`,
`native_addr`, `sort`, `role`, `replaces`, `calls_out`, `called_by`,
`status`). **This file explains the provenance, the measurement method and what
the numbers mean; the TSV is the data.**

`status=MEASURED` means the address, the size and the out-calls were measured
on the 1.13b flat image.

## Provenance

```
image    the 1.13b flat image, 65160 B, md5 3a44c0ba7053c0785159bf85eac16c6b
ancestor the 1.02c flat image, 49816 B, md5 36a2009783aff9f253ed5c66df736cab
         (rung v102c, the direct parent)
banner   "ACB 1.13b Copyright(c) 1994-95 Buyanovsky Georgii & Nuserov Timur 8.22.1995"
format   byte2>>3 = 13; 3-byte header
catalog  16 B = [0][name][0][size:LE24][P:LE32]; cat_len = len(name)+9
address  flat-image offsets; a DS-relative cell x is at flat[0x3208+x]
```

The 1.13b image carries the full role set that the port models as a flat-memory
kernel: session, main loop, walk dispatcher, two walkers, two funnels, match
coder, model update, five-argument range step, renormalizer, two
multiply/divide helpers and the trie pair.

## Measured native facts

1. **Gate accepts 13 only.** The key/gate front end (the same `0x3f34` address
   the 1.08b map records as `g108_vgate`) reads the version byte and compares
   it with `0xd` at `0x43d5`; every other value takes the
   `For decompressing use ACB 1.%02d.` reject (site `0x43de`). The decompress
   gate repeats the test at `0x5313`.
2. **Catalog is 16 B.** `[0][name][0][size:LE24][P:LE32]`, `cat_len =
   len(name)+9`. The record carries the packed stamp `P`; the length is the
   same as in 1.17a and 1.23c.
3. **Context container.** The native accepts the `archive"context` form, and the
   image carries the reader, the carry and the renewal writer that go with it.
4. **Comparator.** 177 B at `0x3679` with the `enter 0x34,0` prologue; the body
   is byte-identical to the 1.17a and 1.23c comparators at the same address,
   and differs from the 1.02c comparator at `0x364d`.
5. **Coder spine.** `range_step` takes five arguments and is 593 B;
   `ctx_encode_decode` is a separate 797-B function and `process_symbol` a
   separate 975-B function. The threshold ladder is
   `0x300/0x37f/0x457/0x56f/0x63f/0x70f/0x801`.
6. **Helpers.** The two multiply/divide helpers are separate functions (45 B
   and 82 B). The renormalizer is 204 B.
7. **Trie.** `trie_insert_range` is 343 B and `insert_trie_node` 144 B.
8. **Walks.** The dispatcher at `0x8769` chooses walker A (`0x882f`, dedup) or
   walker B (`0x8acb`, plain) and each walker enters its own funnel
   (`0x99fc` and `0x9868`).
9. **Stats line.** The session function prints `Code size=` (site `0x8392`).

## Method

Addresses, sizes and the call graph come from radare2 `-n -m 0x0 -b 32` with
`entry0 = 0x10b2` and `aaa`: 183 functions, call graph from `agCj`. Every cited
prologue was re-read with `ndisasm -b 32` on an extracted slice (four prologues
for this image, 4/4 to the same mnemonic). Sizes are radare2 function extents;
the comparator at `0x3679` is folded by radare2 into the preceding block and is
measured by its raw `enter 0x34,0` prologue and its qsort call site `0x4ef4`.
The gate constants were read from the disassembly at the reject sites. The
comparator identity is an md5 of the 177-byte slice at `0x3679` across the four
images that share it.

The map follows the container and the coder spine, not every function.

## Headline: the engine becomes a full kernel

The 1.13b delta over 1.02c is dominated by two things: the format changes, and
the coder is factored out of the loops.

| cluster | native region | 1.13b shape | TSV rows |
|---|---|---|---|
| **format** | `0x3f34`, `0x509d` | gate 13 only, `1.%02d` reject, 16-B catalog with stamp `P` | `g113_key_gate`, `g113_gate2`, `g113_diskfull` |
| **CLI** | `0x5496` | `b B u bf bN r[PSW] l[PSW] p[PSW] c[PSW] d[PSW]`, context form | `g113_main` |
| **coder split** | `0x8d3a`, `0x936e`, `0x8643` | match coder and model update become separate functions; main loop only dispatches | `g113_ctx_encode_decode`, `g113_process_symbol`, `g113_main_loop` |
| **walks** | `0x8769` … `0x99fc` | explicit dispatcher and two funnel pairs | `g113_walk_dispatch` … `g113_funnel_b` |
| **trie** | `0x84ec`, `0x845c` | range insert plus child-slot insert | `g113_trie_insert_range`, `g113_insert_trie_node` |

The range step grows from 351 B (1.02c) to 593 B (1.13b) and from five call
arguments to the same five with a different internal shape; the map records the
size and the argument slots, not a line-by-line correspondence.

## The delta the port carries

1. **The port forks `port/v102c_acb` and renames the engine to `g113_*`.**
2. **The catalog writer widens 12 B -> 16 B** and adds the packed stamp `P`;
   `cat_len = len(name)+9`.
3. **The gate reads `byte2>>3` and accepts 13**; the `1.%02d` reject string is
   carried.
4. **The coder roles are separate functions.** `ctx_encode_decode` is the match
   coder (measure, copy, range step), `process_symbol` is the model update
   (EWMA, threshold ladder, queue sifts), and `main_loop` only dispatches.
   This is the structural break from 1.01a/1.02c, where both roles are inlined
   into the encode and decode loops.
5. **The context container is threaded** through the reader, the carry and the
   renewal writer.
6. **The comparator body changes** from the 1.02c form at `0x364d` to the
   1.08b..1.23c form at `0x3679`.

## Not established

- The exact meaning of each rung of the threshold ladder beyond the threshold
  values themselves.
- The packing scheme of the usage text expanded by `g113_key_gate`; the map
  records the source blob (`0xe5483`) and the copy loop, not the compressor.
- Whether every one of the 183 radare2 functions is a distinct native
  procedure; the map records the spine and names small helpers by address where
  the port inlines them.
