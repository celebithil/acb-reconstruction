# ACB 1.17a — engine map (rung v117a, delta map)

**What this is.** The correspondence table between the native ACB 1.17a
(the 1.17a flat image) and the `g117_*` twin in `port/v117a_acb/`. The table is
`ENGINE_MAP_117a.tsv` (tab-separated, columns: `function`, `native_addr`,
`sort`, `role`, `replaces`, `calls_out`, `called_by`, `status`). **This file
explains the provenance, the measurement method and what the numbers mean; the
TSV is the data.**

`status=MEASURED` means the address, the size and the out-calls were measured
on the 1.17a flat image.

## Provenance

```
image    the 1.17a flat image, 65912 B, md5 4eb64524155eab1f4d30d406730ee615
ancestor the 1.13b flat image, 65160 B, md5 3a44c0ba7053c0785159bf85eac16c6b
         (rung v113b, the direct parent)
banner   "ACB ver.1.17a Copyright (c) 1994-96  George Buyanovsky  02.15.1996"
format   byte2>>3 in {17,18,19}; 3-byte header
catalog  16 B = [0][name][0][size:LE24][P:LE32]; cat_len = len(name)+9
address  flat-image offsets; a DS-relative cell x is at flat[0x3208+x]
```

The image is 752 bytes larger than 1.13b. The engine is the 1.17a twin; the
1.13b engine is still present in the source file as the version-ladder
reference, and `acb.c` calls the 1.17a exports only.

## Measured native facts

1. **Gate window {17,18,19}.** The key/gate front end compares the version byte
   with `0x12`, `0x11` and `0x13` (`0x43d5` onward) and each accepted value
   writes a tuning triple into three cells. The decompress gate repeats the
   window (`0x537b`) and rejects at `0x53d5`.
2. **Catalog 16 B.** The record keeps the 1.13b length
   `[0][name][0][size:LE24][P:LE32]`, `cat_len = len(name)+9`.
3. **`range_step` is four arguments.** The 1.13b five-argument form is gone;
   the 680-B body takes `(model_total, codepos_out, symbol, table)`.
4. **LCP weight step is 3.** The interior codec delta named in the rung's own
   algorithm is the LCP weight increment.
5. **Threshold ladder changes.**
   `0x2ec/0x37f/0x489/0x56f/0x63f/0x70f/0x75c` replaces the 1.13b
   `0x300/0x37f/0x457/0x56f/0x63f/0x70f/0x801`.
6. **The multiply/divide helpers are gone as separate functions.** The
   1.13b `0x9c0c`/`0x9c3c` pair is inlined into the 680-B range step.
7. **Main loop 554 B.** The 1.13b walk dispatcher (198 B) is inlined into the
   main loop, which calls walker A (`0x8a70`) and walker B (`0x8d10`)
   directly.
8. **Comparator unchanged.** 177 B at `0x3679`, byte-identical to the 1.13b,
   1.08b and 1.23c comparators.
9. **Context container present.** The `archive"context` form and its reader,
   carry and renewal writer are carried from 1.13b.

## Method

Addresses, sizes and the call graph come from radare2 `-n -m 0x0 -b 32` with
`entry0 = 0x10b2` and `aaa`: 180 functions, call graph from `agCj`. Every cited
prologue was re-read with `ndisasm -b 32` on an extracted slice (four prologues
for this image, 4/4 to the same mnemonic). Sizes are radare2 function extents;
the comparator at `0x3679` is folded by radare2 into the preceding block and is
measured by its raw `enter 0x34,0` prologue and its qsort call site `0x4f65`.
The gate window and the tuning triples are read at the reject sites. The
comparator identity is an md5 of the 177-byte slice.

The map follows the container and the coder spine, not every function.

## Headline: a new coder calling convention

The 1.17a delta over 1.13b is concentrated in the coder, not in the container:

| cluster | native region | 1.17a shape | TSV rows |
|---|---|---|---|
| **gate** | `0x3f34`, `0x510e` | version window {17,18,19}, tuning triples per version | `g117_key_gate`, `g117_gate2` |
| **coder** | `0x93f7`, `0x8f94` | `range_step` four arguments, 680 B; match coder 925 B | `g117_range_step`, `g117_ctx_encode_decode` |
| **model** | `0x969f` | ladder `0x2ec/…/0x75c`, 1044 B | `g117_process_symbol` |
| **loop** | `0x8846` | dispatcher inlined, 554 B | `g117_main_loop` |
| **helpers** | `0x7eaf` | renormalizer 204 B; multiply/divide helpers inlined | `g117_range_renormalize` |

The four-argument range step is the load-bearing change: every coder call site
in the port follows the new signature, and the 1.13b five-argument form is not
reachable from this rung's engine.

## The delta the port carries

1. **The port forks `port/v113b_acb` and appends the `g117_*` twin**, leaving
   the 1.13b engine in the file as the reference.
2. **The gate accepts {17,18,19}** and selects the tuning triple; the reject
   template stays `For decompressing use ACB 1.%02d.`.
3. **`range_step` is re-transcribed with four arguments**; the multiply/divide
   helpers are inlined and the two standalone helper rows disappear.
4. **The threshold ladder is re-transcribed** at the new constants.
5. **The main loop absorbs the walk dispatcher** and calls the two walkers
   directly.
6. **The comparator is reused** from the 1.13b form at `0x3679`.

## Not established

- The exact quantity each member of a tuning triple controls; the map records
  the three cells written per accepted version, not their downstream use.
- The packing scheme of the usage text expanded by `g117_key_gate`.
- Whether the catalog stamp field `P` is validated on this rung; the map
  records the record shape, not a validation rule.
- Full function census beyond the spine; the radare2 inventory has 180
  functions and small helpers are named by address.
