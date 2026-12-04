# ACB 1.01a — engine map (rung v101a, delta map)

**What this is.** The correspondence table between the native ACB 1.01a
(the 1.01a flat image) and its transcription in `port/v101a_acb/`. The table is
`ENGINE_MAP_101a.tsv` (tab-separated, columns: `function`, `native_addr`,
`sort`, `role`, `replaces`, `calls_out`, `called_by`, `status`). **This file
explains the provenance, the measurement method and what the numbers mean; the
TSV is the data.**

The `function` column names the port symbol that carries the role, or a
descriptive key where the port inlines the native function. `status=MEASURED`
means the address, the size and the out-calls were measured on the 1.01a flat
image.

## Provenance

```
image    the 1.01a flat image, 50396 B, md5 caffdba826248938f7324ca70fc9c33d
ancestor the 1994 source kernel (AC.C) — the associative coder without an
         archiver container; no flat image exists for it
banner   "ACB 1.01a Copyright(c) 1994-95 Buyanovsky Georgii & Nuserov Timur 3.09.1995"
format   byte2>>3 = 1; 3-byte header
catalog  12 B = [0x00][name][0x00][size:LE24]; cat_len = len(name)+5
address  flat-image offsets; a DS-relative cell x is at flat[0x3208+x]
```

The 1.01a image is the first rung with the archiver container. The engine below
it is the 1994 kernel, so the `sort` column reads `ancestor` for the coder spine
and `first` for the container functions.

## Measured native facts

1. **Header.** Three bytes: `b0 = cat_len & 0xff`,
   `b1 = 0x80 | ((cat_len >> 8) & 0x7f)`,
   `b2 = (fmt << 3) | ((cat_len >> 15) & 7)` with `fmt = 1`.
2. **Gate.** Byte 1 bit 7 is a marker; the version is `byte2 >> 3` and must
   equal 1. Two reject literals sit in `cmd_r` and again in `cmd_l`:
   `For decompressing use ACB 1.00a` and `Unknown version of ACB`.
3. **Catalog.** 12 B per record, no date and no time; the record is
   `[0x00][name][0x00][size:LE24]`, and the record length is `len(name)+5`.
4. **Decode is two calls on one shared code cursor.** Call 1 asks for
   `cat_len` bytes (the over-decode branch), call 2 for `cat_len + file_size`;
   the cursor cap is `min((cat_len + 0x100) * 8 >> 2, 0x2010)`.
5. **Comparator.** 177 B at `0x364d`, key = the extension after the first `.`
   (length + 1 bytes including the NUL), then `size_a - size_b`. The body is
   byte-identical to the 1.02c comparator at the same address.
6. **Scanner caps.** 2048 files, 16 MiB of catalog text; the prefix frame is
   `0x70c` bytes and the scanner walks 13-byte scan records (the 12-byte
   catalog record plus its terminator).
7. **CLI.** Era verb set `b`, `bf`, `bN`, `r`, `l`. There is no password, no
   protection, no correction verb.
8. **The coder roles are inlined.** `encode_loop` and `decode_loop` call
   `measure_match_run`, `copy_match_run` and `range_step` directly. The separate
   match-coder and model-update functions appear only at 1.13b; this image has
   no standalone `ctx_encode_decode` or `process_symbol` entry.

## Method

The address, size and call graph come from radare2 `-n -m 0x0 -b 32` with
`entry0 = 0x10b2` and `aaa`: 158 functions in the 1.01a image, and the call
graph from `agCj`. Every cited prologue was re-read with `ndisasm -b 32` on an
extracted slice (four prologues for this image, 4/4 to the same mnemonic).
Sizes are the radare2 function extents; where radare2 merges a function into a
preceding block the row is measured by its raw prologue and its call site.
Byte-identity statements are md5 hashes of the extracted slice named in the
row. The coder arguments (`range_step` five arguments, the 208-byte
renormalizer, the 48-byte and 86-byte multiply/divide helpers) are read from the
prologue, the argument slots and the call sites.

The map is a delta map: it follows the container and the coder spine, not every
function in the image.

## Headline: the container is born

The 1.01a delta over the 1994 kernel is **additive**. The kernel arrives
unchanged in shape: `coder_session` drives `encode_loop` and `decode_loop`,
`range_step` takes five arguments, and the two multiply/divide helpers are
separate functions. Around it the archiver adds one header, one 12-byte catalog
record, one scanner, one comparator and one directory wrapper.

| cluster | native region | 1.01a shape | TSV rows |
|---|---|---|---|
| **container** | `0x4c98` (main), `0x5478` (operation), `0x3c08`, `0x41a8`, `0x4a18` | 3-byte header, 12-B catalog, `b/bf/bN/r/l` | `main`, `cmd_dispatch`, `cmd_r`, `cmd_b`, `cmd_l` |
| **catalog** | `0x3820` (scanner), `0x364d` (comparator), `0x4868` (wrapper) | FindFirst/FindNext, extension key then size, qsort at `0x4895` | `scan_walk`, `cat_cmp`, `cmd_b_dir` |
| **coder spine** | `0x5958`, `0x5d88`, `0x6309`, `0x617c`, `0x531d` | session, encode loop, decode loop, five-argument range step, 208-B renormalizer | `coder_session` … `range_renormalize` |

The two decode calls on one cursor are the load-bearing container fact: the
catalog and the payload are one range-coded stream, and the first call
over-decodes the catalog so that the second call continues from the same
cursor.

## The delta the port carries

1. **The port keeps the kernel names generic** (`coder_session`,
   `main_loop`, `ctx_encode_decode`, `process_symbol`, `range_step`,
   `range_renormalize`, `range_mul_div`, `range_mul_div_cf`) — there is no
   `g101_*` prefix in this rung's sources.
2. **The container lives in `acb.c`** (`acb_parse_key`, `header_gate` inline in
   `cmd_r`/`cmd_l`, `acb_scan_walk`, `acb_cat_cmp`, `cmd_b_dir`, `cmd_b`,
   `cmd_l`, `cmd_r`, `main`); the native operation wrapper `0x5478` and the
   per-volume writer `0x52ae` are inlined into `main` and `cmd_b`.
3. **The header gate is duplicated in the native** (`cmd_r` at `0x3fcf`,
   `cmd_l` at `0x4b3e`); the port shares one `header_gate` helper, and the
   two reject literals are unchanged.
4. **The decode cursor cap** `min((cat_len + 0x100) * 8 >> 2, 0x2010)` is
   carried verbatim.
5. **The comparator body** is transcribed from `0x364d` (177 B), not from the
   1.08b form at `0x3679`.

## Not established

- The exact packing of the scanner's `0x70c` prefix frame beyond the fields the
  port reads (the attribute cell, the two prefix buffers and the cap cells).
- Whether every one of the 158 radare2 functions is a distinct native
  procedure; the map records only the spine, and small helpers are named by
  address where the port inlines them.
- The multiply/divide helpers are transcribed from their prologue and call
  sites; the precise SIB/scale encoding inside them is not part of this map.
