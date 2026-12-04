# The ACB context container: layout, update law, validity predicate

**Origin and method.** Every number below is read from bytes: the flat images
of the six rungs that carry the layer (addressing per the flat-image note) and
the context containers the native captures produced (ten across 1.08b-1.23c,
eight across 1.29b/2.00c; the captures themselves are not shipped in this
tree). **No emulator was run** for these measurements - the
writer and the reader are disassembled statically (`pd`/`pdj`), their call sites
are counted, and every claimed value is a byte comparison over the images and
the containers.

Every statement is marked **[M]** — measured by the byte census (address + bytes read),
or **[D]** — derived from the measured code, but not confirmed by a run.

## Addressing conventions

| what | rule |
|---|---|
| code | `flat[a]` — address `a`, identically |
| data | `DS:x == flat[0x3208 + x]`, **only** up to its own rung's boundary |
| boundaries | 1.08b `0xc6cf`, 1.13b `0xcc7f`, 1.17a `0xcf6f`, 1.23c `0xd56f`, 1.29b `0xd277`, 2.00c `0xd297` |

⚠ The operand `cmp dword [cell],imm` is the **index** `cell` in DS; the byte's file position is
`flat[0x3208 + cell]`. Mixing the two conventions produced a false "CRC mismatch" in an early
session; the census checks both the boundary (`ds+len ≤ bound`) and the bytes themselves. **[M]**

⚠ Printing a 32-bit value and printing its file bytes are **different things**: the stamp's
value (what the code compares) is `0x4e50298c`, while the file holds it LE, i.e. the first four
bytes are `8c 29 50 4e` — exactly the value the archive's 4-byte tag copies. Below, **both** representations are given. **[M]**

---

## Short answer

The container is **one file of three blocks and a fixed-length tail**:

```
[stamp:4][SZ:4][member block: SZ>>3][index block: SZ>>6][tail: rung constant]
```

| rung | fields after the stamp | tail | reader checks the stamp | reader checks the member boundary | generator/loader |
|---|---|---|---|---|---|
| 1.08b (v108b) | 17 (14 in the tail) | **12328** | **no** (0 calls to `crc70ad`) | no | writer `0x7563`, reader `0x78f4`, crc `0x6eb9` |
| 1.13b (v113b) | 17 (14) | **10280** | **no** | no | `0x759b`, `0x792a`, crc `0x6ef1` |
| 1.17a (v117a) | 17 (14) | **13780** | **no** | no | `0x777b`, `0x7b08`, crc `0x70d1` |
| 1.23c (v123c) | **21** (18) | **22492** | **yes** (21 calls) | **yes** (`0x198000`) | `0x776b`, `0x7bb0`, crc `0x70ad` |
| 1.29b (v129b) | 15 (12) | 92140 | yes (15 calls) | yes | `0x6c0b`, `0x6f28`, crc `0x7475` |
| 2.00c (v200c) | 15 (12) | 92140 | yes (15) | yes | `0x6c0b`, `0x6f28`, crc `0x7475` |

**Two facts about the ladder** (both measured, see §7):

1. The container exists **from v108b**, not from v123c: the writer/reader is present on all six
  rungs, and all three older rungs exchange containers in both directions. **[M]**
2. v123c's two refinements — **the stamp check and the member-block boundary** — exist
  **only on v123c/v129b/v200c**; on v108b/v113b/v117a the reader accepts a "container"
  while checking neither. A page fault on v108b/v113b/v117a is the acceptance of a
  foreign "container", not a failure of the layer. **[M]**

**The sizes are reproduced exactly by the field table, on all four captured rungs.**
`4 + 4 + (SZ>>3) + (SZ>>6) + tail == len(file)`: v123c R1 `4+4+6617+827+22492 = 29944` —
the measured length of `R1.CTX`. The prediction for v129b/v200c: `4+4+6617+827+92140 = 99592` — exactly
the measured container size on 1.29b/2.00c. **[M]** for v108b..v123c, **[D]** for v129b/v200c
(no capture of this tree's own, but the tail is taken from the writer itself, and the size agrees with
the independent size measurement).

---

## 1. Byte layout

```
offset 0   4                 4+(SZ>>3)           + (SZ>>6)   + tail == len
[stamp:4 LE]  [SZ:4 LE]             [member block: SZ>>3]     [index block: SZ>>6]  [tail]
```

* **The stamp** — 4 bytes whose value the code compares (`[ebp-4]` in the reader,
 `[ebp-4]` in the writer); in the file — LE.
* **SZ** — the model's 32-bit "bit" length: `member block = SZ>>3`, `index block =
 (SZ>>3)>>3 = SZ>>6`. Both shifts are measured at **both** ends: the reader `mov
 ecx,[0x14894]; shr ecx,3` (`0x7c35`/`0x7c3b`) and `mov edx,[0x14894]; shr edx,6`
 (`0x7c9c`/`0x7ca2`); the writer — the same shifts before `call 0x3538`. **[M]**
* **The tail** — a rung constant (§2), of fixed length, **recomputed** (§5).

The length identity was checked by the byte census on all eighteen captured containers:
`4 + 4 + (SZ>>3) + (SZ>>6) + tail == len(file)`, and `walk()` consumes exactly `len`.
Not one "extra" byte and not one missing. **[M]**

## 2. The field table — per rung, from its OWN writer

The v123c table was read **twice and independently**: from the reader's read sequence
`0x7bb0` and from the writer's write sequence `0x776b`; both give the same
order, the same lengths and the same destination addresses. **[M]**

**v123c (1.23c).** 21 fields after the stamp: 22 reads (`0x7bf9` — the stamp, then 21 fields) and
22 writes (`0x7796` — the stamp placeholder, then 21 fields).

| # | length | destination (dest) | note |
|---|---|---|---|
| 0 | `4` | `0x14894` | `SZ` |
| 1 | `SZ>>3` | `0x14ae0` | member block (before reading the indices — `memset 0xe6cae0,0xcc00`, call `0x7743` at `0x7c90`) |
| 2 | `SZ>>6` | `0xe6cae0` | index block |
| 3 | `0x100` | `0x14624` | |
| 4 | `0x100` | `0x14724` | |
| 5 | `4` | `0x1461c` | |
| 6 | `4` | `0x14620` | |
| 7 | `4` | `0x14830` | |
| 8 | `0x5ac` | `[0x14834]` | **pointer cell** → `0x10070` (set by the caller `0x8272`) |
| 9 | `4` | `0x14838` | |
| 10 | `0x4000` | `[0x1483c]` | **pointer cell** → `0x1061c` (caller `0x827c`) |
| 11 | `0x800` | `0xf870` | 256 records of 8 bytes = the model's frequency table |
| 12 | `0x800` | `0xec70` | 256 records of 8 bytes |
| 13 | `4` | `0x148b0` | |
| 14 | `4` | `0x14878` | |
| 15 | `4` | `0x1487c` | |
| 16 | `4` | `0x14880` | |
| 17 | `4` | `0x14884` | |
| 18 | `4` | `0x14888` | |
| 19 | `4` | `0x14854` | |
| 20 | `4` | `0x14858` | |

The 21 call sites of `crc70ad` (`0x70ad`) in the reader — one per NON-stamp field:
`0x7c2e 0x7c7e 0x7cc3 0x7cf0 0x7d1d 0x7d4a 0x7d77 0x7da4 0x7dcf 0x7dfc 0x7e27 0x7e54
0x7e81 0x7eae 0x7edb 0x7f08 0x7f35 0x7f62 0x7f8b 0x7fb4 0x7fdd`. **[M]**

The reader's rhythm (repeated 21 times without exception): `push ebx; push <dest>; push <len>;
call 0x351b` (read) → `or eax,eax; js 0x7fef` (the single failure exit) → `push <dest>;
push <len>; call 0x70ad` → `xor esi,eax` (accumulation). The stamp is read first (into
`[ebp-4]`), so the XOR is collected over the 21 fields and does **not** include the stamp. **[M]**

The writer's rhythm (22 writes, `call 0x3538`): `0x7796` — the stamp placeholder (a zero
`[ebp-4]`), then `0x77b2 0x77e6 0x781b 0x784c 0x787a 0x78a8 0x78d6 0x7904 0x7931
0x795e 0x798b 0x79b8 0x79e6 0x7a14 0x7a42 0x7a70 0x7a9e 0x7acc 0x7afa 0x7b28 0x7b52`,
each with `<dest>; <len>; call 0x70ad; xor dword [ebp-4],eax`. Then `0x7b70
call 0x34b4` (size + rewind to 0), `0x7b80` — the write of the **real** stamp from
`[ebp-4]`, `0x7b96 call 0x3555` (close). **[M]**

**The rungs v108b/v113b/v117a/v129b/v200c** — each has its own tail (the first field is `SZ`, the second and third are
the member and index blocks). The tables are read **from each rung's own writer**:
a field's length is the immediate pushed immediately before that field's `crc70ad`
call (the field census checks the whole sequence; on v108b/v113b/v117a — 17/17,
on v123c — 21/21, on v129b/v200c — 15/15, with a negative control):

| rung | field table (after the stamp) | tail | writer |
|---|---|---|---|
| v108b | `4, M, I, 4, 0x1000, 4, 0x1000, 0x800, 0x800, 4×8` | 12328 | `0x7563` |
| v113b | `4, M, I, 4, 0x800, 4, 0x1000, 0x800, 0x800, 4×8` | 10280 | `0x759b` |
| v117a | `4, M, I, 4, 0x5ac, 4, 0x2000, 0x800, 0x800, 4×8` | 13780 | `0x777b` |
| v123c | `4, M, I, 0x100, 0x100, 4, 4, 4, 0x5ac, 4, 0x4000, 0x800, 0x800, 4×8` | 22492 | `0x776b` |
| v129b/v200c | `4, M, I, 0x100, 0x100, 4, 0x5ac, 4, 0x4000, 0x800, 0x800, 0x34, 0x10000, 4, 0x1000` | 92140 | `0x6c0b` |

(`M` = `SZ>>3`, `I` = `SZ>>6`; `4×8` — eight 4-byte fields.) Each row's tail
**equals** the sum of its tail fields and reproduces that rung's measured length;
for v129b/v200c the tail yields the prediction `99592` ("Short answer"). **[M]** / **[D]** for v129b/v200c.

## 3. The stamp law

**`stamp = XOR over all the other fields of crc70ad(field)`.** **[M]**

`crc70ad` (`0x70ad`, prologue `55 8b ec 53 56 57`): `eax = 0`; byte by byte, most significant bit
first: `c = data_bit ^ (eax>>31)`; `eax <<= 1`; if `c`, then `eax ^= 0xfffffff7`.
Hand anchors, computable in one's head:

* `crc70ad(00…) == 0` — on a zero input not one feedback fires;
* `crc70ad(80) == 0x00000640` — exactly one feedback, then seven zero shifts.

Measured on **all eighteen** captured containers; the control — inverting one
bit in a field must break the equality (18/18 break):

| file | len | SZ | members | indices | tail | stamp value | file bytes | recompute |
|---|---|---|---|---|---|---|---|---|
| v108b/R2.CTX | 19780 | 52936 | 6617 | 827 | 12328 | `0xee7d0e4e` | `4e 0e 7d ee` | ✔ |
| v108b/R3.CTX | 27224 | 105872 | 13234 | 1654 | 12328 | `0xf432ff2e` | `2e ff 32 f4` | ✔ |
| v113b/R2.CTX | 17732 | 52936 | 6617 | 827 | 10280 | `0x99c923d0` | `d0 23 c9 99` | ✔ |
| v113b/R3.CTX | 25176 | 105872 | 13234 | 1654 | 10280 | `0x08a750f3` | `f3 50 a7 08` | ✔ |
| v117a/R2.CTX | 21232 | 52936 | 6617 | 827 | 13780 | `0x64477379` | `79 73 47 64` | ✔ |
| v117a/R3.CTX | 28676 | 105872 | 13234 | 1654 | 13780 | `0xdde5da56` | `56 da e5 dd` | ✔ |
| v123c/R1.CTX | 29944 | 52936 | 6617 | 827 | 22492 | `0x4e50298c` | `8c 29 50 4e` | ✔ |
| v123c/R2.CTX | 37388 | 105872 | 13234 | 1654 | 22492 | `0x2f800a02` | `02 0a 80 2f` | ✔ |
| v123c/R3.CTX | 44833 | 158816 | 19852 | 2481 | 22492 | `0x0eb99feb` | `eb 9f b9 0e` | ✔ |
| v123c/R4.CTX | 74818 | 372040 | 46505 | 5813 | 22492 | `0xd20cc863` | `63 c8 0c d2` | ✔ |
| v129b/R1.CTX | 99592 | 52936 | 6617 | 827 | 92140 | `0xc1959994` | `94 99 95 c1` | ✔ |
| v129b/R2.CTX | 107036 | 105872 | 13234 | 1654 | 92140 | `0x7f9f1749` | `49 17 9f 7f` | ✔ |
| v129b/R3.CTX | 114481 | 158816 | 19852 | 2481 | 92140 | `0x21dd6615` | `15 66 dd 21` | ✔ |
| v129b/R4.CTX | 144466 | 372040 | 46505 | 5813 | 92140 | `0x775b2cfe` | `fe 2c 5b 77` | ✔ |
| v200c/R1.CTX | 99592 | 52936 | 6617 | 827 | 92140 | `0x2f892d48` | `48 2d 89 2f` | ✔ |
| v200c/R2.CTX | 107036 | 105872 | 13234 | 1654 | 92140 | `0xe87d075f` | `5f 07 7d e8` | ✔ |
| v200c/R3.CTX | 114481 | 158816 | 19852 | 2481 | 92140 | `0x544ead4a` | `4a ad 4e 54` | ✔ |
| v200c/R4.CTX | 144466 | 372040 | 46505 | 5813 | 92140 | `0x232a9117` | `17 91 2a 23` | ✔ |

The same law holds on v108b/v113b/v117a, **even though their `crc70ad` is written in a different idiom**
(a shift via `rcl` instead of `add dl,dl / sbb ebx,ebx / adc ebx,ebp`). The agreement of the XOR sums
across two different implementations proves the idioms equivalent, it is not a coincidence of
numbers: the law breaks on any error in the bit order or in the feedback constant. **[M]**

### 3.1 The same CRC as a guard of its own image

`crc70ad` also serves as the loader's own "seal": each rung computes
`crc70ad(DS:ds,len)` and compares it with a constant at the gates `cmp dword [cell],imm` + a conditional
jump. The constant occurs in the image **exactly once** (a census of all occurrences of the
4 bytes), so it is a gate, not a stored number. **[M]**

| rung | slice | `DS:ds` | len | constant | gate | cell |
|---|---|---|---|---|---|---|
| v108b | 108b | `0x95f0` | `0x6d8` | `0xed136303` | `0x815a` | `0xbe0c` |
| v113b | 113b | `0x9ba0` | `0x6d1` | `0xc73f38d3` | `0x818d` | `0xc3bc` |
| v117a | 117a | `0x9e80` | `0x663` | `0x3fac8acd` | `0x8367` | `0xc69c` |
| v123c | 123c | `0xa3f0` | `0x666` | `0x0d566767` | `0x8530` | `0xcd34` |
| v129b | 129b | `0xa0f0` | `0x5e1` | `0x629a2bea` | `0x7fa4` | `0xca30` |
| v200c | 200c | `0xa110` | `0x5e1` | `0x64e09a0f` | `0x7fa4` | `0xca50` |

On v123c the gate sits in the reader's caller: `0x828f push 0xa3f0; push 0x666; call 0x70ad`
→ `[0xcd34]`, then `0x8530 cmp [0xcd34],0x0d566767 / je`. On a mismatch it prints
`DS:0xccdf` = `ACB.EXE CRC Error !!!` and returns 0. **[M]**

---

## 4. The member record

The member block is a **concatenation of records**; the parser consumes the block exactly (4/4 on v123c,
2 each on v108b and v117a):

```
[flag:1 = 0x00][name][NUL:1][length:3 LE][const:4 = 18 51 16 00][content: length]
```

The record's overhead = `9 + len(name) + len(content)`; the content length is
**24-bit LE**. **[M]**

The measured records (v123c, `R1..R4.CTX`):

| file | records | records (name, content length, content md5) | block size |
|---|---|---|---|
| R1.CTX | 1 | `ABN.TXT` 6601 `02bfb721…` | 6617 |
| R2.CTX | 2 | the same record twice | 13234 |
| R3.CTX | 3 | `ABN.TXT`, `ABN.TXT`, `ABN2.TXT` 6601 `6acaf0d7…` | 19852 |
| R4.CTX | 4 | + `SRC.C` 26639 `273640ac…` | 46505 |

A record's content is the **plain bytes of the trained file**: the content's md5 equals the md5
of the corpus member (`ABN.TXT` = `02bfb721…`, `SRC.C` = `273640ac…`, listed in
[`port/v0_ac/ref/CORPUS.md`](../port/v0_ac/ref/CORPUS.md)), and equals the md5 of the restored
`D1_ABN.TXT`/`D3_ABN2.TXT`/`D4_SRC.C` from the same capture. That is, the member block is not a compressed stream but the sources. **[M]**

All the records observed carry the flag `0x00` and `const` = `18 51 16 00`; the meaning of both
fields is **not measured** (candidates — a record identifier/attribute) — see §8. **[D]**

## 5. The container's update law

Three statements, all of them byte comparisons of captured files. **[M]**

1. **The member block and the index block are exact extension prefixes** along the chain
  R1→R2→R3→R4 (and v108b/v117a R2→R3): 6/6 pairs yield `True`. Not one byte changes retroactively
  or shifts; there are more members, and the indices are added at the end of the block.
2. **The whole file is NOT an extension prefix**: the common prefix of `R1.CTX` and `R4.CTX` is
  **0** (the stamp bytes are the first to differ). `SZ`, the header and the **tail are recomputed**.
3. **The tail is of fixed length and is recomputed.** On v123c: of the 22492 tail bytes
  **18355** are identical **across all four** containers R1..R4 (4137 differ);
  between the extreme points R1 and R4, 18396 are identical. By tail field (length → how many
  bytes are identical across R1..R4): `256→163`, `256→163`, `4→4`, `4→3`, `4→2`, `1452→147`,
  `4→2`, `16384→14023`, `2048→1845`, `2048→1982`, and eight 4-byte fields → `4,3,2,2,2,2,2,4`.
  That is, **all** the tail fields take part in the recomputation, and the most inert ones are the large
  frequency buffers.

**The update's determinism is a property of the content, not of the name/time.** `R5 == R6 ==
NEWZ.CTX == R1` byte for byte (md5 `98788300d85948a930db72a67b52f713`), even though they came
from three different context names and three different guest times: the guest clock does
**not** enter the container. **[M]**

So the shape of an update: **the stamp is a function of everything else** (§3), therefore any
added member changes the first byte and the tail, while the middle (members+indices) only grows.
A practical consequence for the port: "update the container" is not "append" but
"rewrite it entirely with a new stamp". **[M]** — the port implements this as
`acb123_ctx_write()`, and both sides reproduce R1..R4 byte for byte (§8.1): "rewrite
it entirely" is a measured path, not an inference from the shape.

## 6. The validity predicate (the v123c reader, by bytes)

The reader's gates `0x7bb0` in execution order; on the left the address, in brackets the bytes
the byte table checks in the 1.23c flat image:

| step | address | bytes | what |
|---|---|---|---|
| open | `0x7bc2` | `e8 3b b9 ff ff` | `push [0xd7b8]; push 0; call 0x3502`; `mov ebx,eax; or ebx,ebx; jns` — did not open → `xor eax,eax; …; ret` (returns 0) |
| size | `0x7bd5` | `e8 da b8 ff ff` | `call 0x34b4` → `esi = size`; `cmp esi,-1; je 0x7fef` |
| too small | `0x7be5` | `b9 00 01 00 00 3b f1` | `mov ecx,0x100; cmp esi,ecx; jbe 0x7fef` — `size ≤ 0x100` → refuse |
| stamp | `0x7bf9` | — | a 4-byte read into `[ebp-4]` |
| SZ | `0x7c13` | — | a 4-byte read into `0x14894` |
| bound | `0x7c3e` | `81 f9 00 80 19 00 0f 87` | `mov ecx,[0x14894]; shr ecx,3; cmp ecx,0x198000; ja 0x7fef` |
| 18 tail fields | `0x7cd7 … 0x7fc8` | — | read + `crc70ad` + `xor esi,eax` (21 calls in total) |
| close | `0x7fe5` | `e8 6b b5 ff ff` | `push ebx; call 0x3555` |
| compare | **`0x7fea`** | `3b 75 fc 74 0e` | `cmp esi,[ebp-4]; je 0x7ffd` — mismatch → `0x7fef` (`push ebx; call 0x775c`, returns 0) |

The single failure exit is `0x7fef`: `push ebx; call 0x775c` (and `0x775c` is
`close(handle); return 0`), then `add esp,4; pop edi; pop esi; pop ebx; leave; ret`.
Success — `0x7ffd`: the reader returns 1 and rebuilds the index table (§6.1). **[M]**

**The boundary arithmetic is confirmed independently**: the member buffer's capacity
`0x1acae0 − 0x14ae0 = 0x198000` — exactly the gate constant `0x7c3e`; the index buffer
`0xcc00 == 0x66000 >> 3`, where `0x66000` is the member window (the caller: `0x85bf push 0x66000`,
`0x85e9 add [0x1484c],0xfff9a000`). **[M]**

The reader function is **wider** than the census window of §7: it extends to `leave/ret` at
`0x8115`, not to the close at `0x7fe5`. This is accounted for directly: the census counts the
`crc70ad` calls over the **whole** body `0x7bb0..0x8117` and still gets 21 (`0x7c2e … 0x7fdd`,
all **before** `0x7fe5`), 22 reads, 1 open, 1 close. **[M]**

### 6.1 Rebuilding the index table (success, `0x7ffd`)

```
0x7ffd mov ebx, 0xf870
0x8002 mov ecx, dword [ebx + 4]    ; the symbol identifier in the 8-byte record
0x8005 mov dword [ecx*4 + 0xf470], ebx ; the "symbol → record address" table
0x800c add ebx, 8
0x800f cmp ebx, 0x10070
0x8015 jb 0x8002
```

256 iterations over the `0xf870` array (field 11 of the §2 table), filling `[0xf470 + i*4]`.
That is "apply the model from the container" — but the rebuild by itself compares nothing;
the container's validity was decided above. **[M]**

### 6.2 The model window and the "super-material" migration (success, `0x8017 … 0x80b5`)

The model cursor is the argument `[ebp+8]` (into `edi`, `0x7bb7`); `[0x14894]` = `SZ`;
`[0x14850]`/`[0x14848]` — the "threshold" and the "end of the model"; `[0xc428]` — the active-context flag;
`[0xd7ac]` — a flag that enables the migration.

```
0x8017 eax = [0x14894] >> 3 ; [edi] += eax       ; cursor += the members' material
0x8021 cmp [0xc428], 0 ; jne ; [edi] += 0x100      ; "+0x100" if the context is not active
0x8030 cmp [edi], 0x198000 ; jbe 0x804e
0x8038  [0x14850] = 0xcc0000 ; [0x14848] = 0x1acae0   ; window = the whole buffer
0x804e  [0x14850] = [edi] << 3 ; [0x14848] = [edi] + 0x14ae0
0x8064 cmp [0xd7ac], 0 ; je 0x80a3
0x806d  eax = ([0x14850] - [0x14894]) >> 3       ; the "super-material", in bytes
0x807b  push eax ; push ((SZ>>3) + 0x14ae0) ; call 0x3f34 ; move the tail to the start of the window
0x8092  memset(0xa3f0, 0x804)
0x80a3  memset(0xa3f0, 0x2010)
0x80b5 cmp [0xc428],0 ; jne ; [edi] += 0xffffff00    ; "−0x100"
0x80c4 … [0x14828] = -1 ; memset(0xe070,0x100) ; [0x14824]=[0x1488c]=[0x1482c]=0
0x80f8 [0x14840] = 0x1acae8 ; [0xcd30] = 1 ; call 0x8848 ; return 1
```

`0x3f34` (`enter 0xa0,0`; `rep movsb` from `0x1acae3 + [0xd6e8] + [0xc424]*4` to `[ebp+8]`
with length `[ebp+0xc]`) moves the tail **from the end of the member buffer to its start** — precisely
the "move the shadow region to the start of the window" without which a port with separate buffers
would diverge at every chunk boundary. **[M]** for the code; **[D]** for the fact that this is
exactly the bit residue beyond the useful length.

**Not confirmed by a run:** all the observed `R1..R4` have a cursor 6617…46505, i.e.
**below** `0x198000` (≈1.6 MB): the "window = the whole buffer" branch and the migration never
fired on a real container. The behaviour beyond the capacity is a calculation from the code, not a measurement. **[D]**

---

## 7. The rung ladder: what each rung's reader carries

A census over **each rung's own** image (the window is self-anchored at the first
`call 0x3555` of that same function, so that a neighbouring function does not pull in calls): **[M]**

The two oldest rungs have **no context reader at all**: there is no context layer on
**1.01a (v101a)** and **1.02c (v102c)** (the census and the conclusion — below, "v101a/v102c — no
layer at all"), so their rows are empty by construction. **[M]**

| rung | reader | size | `crc70ad` calls | `0x198000` gates | stamp | member boundary |
|---|---|---|---|---|---|---|
| v101a | — no reader | — | — | — | — | — |
| v102c | — no reader | — | — | — | — | — |
| v108b | `0x78f4..0x7b10` | `0x21c` | **0** | 0 | no | no |
| v113b | `0x792a..0x7b45` | `0x21b` | **0** | 0 | no | no |
| v117a | `0x7b08..0x7d22` | `0x21a` | **0** | 0 | no | no |
| v123c | `0x7bb0..0x7fe6` | `0x436` | **21** | 1 | yes | yes |
| v129b | `0x6f28..0x7244` | `0x31c` | **15** | 1 | yes | yes |
| v200c | `0x6f28..0x7244` | `0x31c` | **15** | 1 | yes | yes |

On the checking rungs the **number of `crc70ad` calls equals the number of fields** in the table
(v200c: 21 = 21; v129b/v200c: 15 = 15) — that is the shape of the stamp check: one CRC per
field. On v108b/v113b/v117a there are **zero** calls, i.e. they read a container **without checking**
the stamp and without bounding the member block — and therefore accept a foreign "container".
A page fault on 1.08b/1.13b/1.17a is the acceptance of a foreign file, not the
absence of a layer. **[M]**

A note on measurement honesty: the window's width is due to the anchoring to the close; but
a census over the **whole** body (v123c `0x7bb0..0x8117`) gives the same numbers (21/22/1/1), because
all 21 `crc70ad` calls lie before the close. **[M]**

**v101a (1.01a) / v102c (1.02c) — no layer at all.** Not an assumption but a census over
their own flat images (the 1.01a flat image, 50 396 B; the 1.02c flat image, 49 816 B):
not one of the layer's five strings
(`Required associative model`, `Invalid associative model`, `This archive was created
with using`, `This archive was created without`, `Context is saved`) — **0** on both
(`grep -a -c -F`); the splitter `cmp byte [eax],0x22` (`80 38 22`) — **0** on both
(on v108b it is **1**, function `0x540b`); the form `["context_name` is absent from the USAGE string
(`context_name` — 0 occurrences against 1 on v108b). Bit 7 of byte 1 here is a **version
marker**: with bit 7 = 0 the reader prints `For decompressing use ACB 1.00a`
(v101a `0x3fc8`, v102c `0x3fe8`) with the same `test byte [ebp-3],0x80` that on v108b..v200c leads to
the *context* refusal. The native context test on these two rungs is a record of **its own** run:
`ctx` rc = 0, `CTX.TXT` unchanged (6601 B), no archive
produced; the port on v101a/v102c takes the argv word verbatim (the token `A`), so there is no artefact
either. **Conclusion: no context layer is required on v101a/v102c — there is nothing to implement.**
An adjacent finding (**not** context!): in the v102c native one procedure has **two** gates — on
bit 7 (`…1.00a`, `0x3fe8`) and on `arch[2]>>3` (`…1.0%d?`, `0x405b`) — while the v102c port
models only the second; the divergence is visible only on an archive with bit 7 = 0 (the ladder has
none) and was raised as an open question.
A native capture of 1.02c's `ACB.EXE` confirmed the order: gate A (bit 7 ->
`...1.00a`) is evaluated **first**, then gate B (`...1.0%u?` with the raw
`byte2>>3`), and for **both** verbs `r` and `l` (byte-for-byte refusals), while
`b` never reaches a gate. The port's shared `header_gate()` reproduces that
order; no archive of the ladder moves - the accept path is byte-identical.

### 7.1 Three facts about the ladder

* The container exists **from 1.08b**, not from 1.23c: its writer and reader are
  present on all six images (`0x7563`/`0x78f4` on 1.08b).
* The **stamp and boundary checks are a 1.23c innovation**: 1.08b, 1.13b and
  1.17a read a container without checking it (zero `crc70ad` calls), so they
  accept a foreign file. An rc=1 on those rungs is the coder failing on that
  input form, not the context layer being absent.
* The update law and the member record are the same on all four writing rungs;
  what changes is the number of carried fields (21 on 1.23c, 15 on 1.29b/2.00c)
  and the size of the tail (22492 against 92140).

### 7.2 Cross-check of the stamp against the archive tag

The 4-byte tag of a bit-7-clean archive is a copy of the context's first four bytes,
taken at packing time. `C2.ACB`'s tag `8c29504e` equals
`R1.CTX[0:4]` == `0x4e50298c` LE; `C4.ACB`'s tag `eb9fb90e` equals `R3.CTX[0:4]`. That is,
**the container's stamp is the very tag** the archive carries along — two sides of one
quantity. **[M]**

The v129b/v200c capture repeats this on both new rungs: v129b `C2` tag `949995c1` ==
`v129b/R1.CTX[0:4]` (`0xc1959994` LE), v200c `C2` tag `482d892f` == `v200c/R1.CTX[0:4]`
(`0x2f892d48`). The `C5` tag on both rungs is `41424344`, the first four bytes of the
arbitrary prefix `ZZZ.TXT`: the tag is **read from the file**, not computed. **[M]**

## 8. The update law as implemented

The v123c port implements the law of §5-§6 in a writer, a reader and the CLI
hooks; 1.29b and 2.00c carry the same law with 15 fields instead of 21. What
follows is what the implementation guarantees, each statement measured on the
captured containers and the native captures.

### 8.1 The writer (v123c)

The writing side is `g123_crc70ad` plus
`acb123_ctx_{start,carry,place_member,member,write,size}`. It reproduces the four
captured containers byte for byte on both sides: encoding (one member at a time,
with renewal) and decoding (one member at a time, with renewal), and the encoding
side's `R4` equals the decoding side's.

* **The carried cells** are the state the reader leaves after 21 fields,
  including the renewal session, whose init block `0x82c0..0x852f` is skipped
  (the native's `jne 0x8530`). `acb123_ctx_carry(new_len, no_catalog)` reads the
  carried size from the model itself (`[0x14894]`) and sets: `[0x14828]=-1`;
  zeroing `[0xe070]` (0x100 words); `[0x14824]=[0x1482c]=[0x1488c]=0`;
  `[0x14890]=SZ`; `[0x14850]=(m+new_len+reserve)<<3`;
  `[0x14848]=(m+new_len+reserve)+0x14ae0`; `[0x1484c]=0x14ae0+m`;
  `[0x1acae0]=[0x1acae4]=0`; `[0x14840]=0x1acae8`; `[0xcd30]=1`; then
  `g123_trie_rebuild_from_bitmap()` (the native's `0x8848`). The cursor is
  `arg + SZ>>3 [+0x100]`, where `arg` is the **caller's** argument and `+0x100`
  is the reader's own reserve while the catalog is not yet parsed
  (`[0xc428]==0`); the entry therefore takes `new_len` **and** the
  `no_catalog` flag.
* **The index block is a bit map** from which the indices are rebuilt: the
  reader zeroes the work area `0xe6cae0` (0xcc00 words) between the member field
  and the index field (`0x7c85..0x7c90`), so the transfer has to cross that
  zeroing - the port saves and restores the block. It carries load: without it
  `R4` degenerates to 7/21.
* **The precondition `[0xcd30] != 0`** before the first decoding session: with
  `[0xcd30]=0` the init branch (`0x84cf`) chooses the non-carryable form
  `[0x14850]=(size+0x100)<<3`, and the first member's size comes out 54984
  against `R1`'s 52936. The native sets the cell itself (`0x8103` in the reader,
  `0x84f5`/`0x865b` in init).
* **Placing a member on the encoding side** is the net effect of the `0x3f34`
  migration: the compression session reads the member from the model window, not
  from the caller's buffer, so the member behind the moved ones is copied to
  `0x14ae0 + (the moved members' length)`. The native reaches this from the
  reader (`0x8064`) only in the compression direction (`[0xd7ac]`), so the
  decoding side does not need it.
* **A clean context gives the container nothing**: `R1` is reproduced from a
  fresh model state without a byte of context, and its member block is exactly
  one record (`ABN.TXT`, 6617 B). The only role of a clean `RAW0.CTX`/`RAW.Z` is
  the 4-byte tag and the "context is visible" cell (`[0xcd30]`).
* **Content-uniqueness**: forced guest clocks `0 / 1 / 2147483647` give the same
  `R4`, and so do three different context **names** - the renewal records take
  no name at all.

Limits: the implementation supplies the members' payloads and restored lengths
as input; extracting them from an archive is the reading side of priming, which
is not implemented. Behaviour beyond the capacity `0x198000` and the role of
`[0xd7ac]` remain **[D]** - every captured cursor (6617..46505) is below the
capacity, so the "window = the whole buffer" branch never fired on a real
container, and the port bounds placement with `G123_CTX_MEMBER_CAP`. The meaning
of `const = 18 51 16 00`, of the flag `0x00` and of the concrete tail fields is
not measured: the writer carries them, it does not explain them.

### 8.2 The reader (v123c)

One library entry, `int acb123_ctx_load(const u8 *c, u32 clen)`, executes the
native's sequence `0x7bb0..0x8116` over a buffer holding the context file's
bytes and returns the native's own answer: `0x82b8 or eax,eax / 0x82ba jne
0x8530` - a non-zero return **skips** the init block `0x82c0..0x852f`, zero means
an ordinary fresh session.

* **The read sequence**: `0x7bd4 lseek(...,SEEK_END)`; refusal on `-1`; size
  above `0x100`; the stamp; `[0x14894]` = the size in bits; the capacity gate;
  `[0x14890]=SZ`; read `SZ>>3` into `0x14ae0`; zero `0xe6cae0` (0xcc00 words);
  read `SZ>>6` into `0xe6cae0`; the 18 tail fields; the XOR of **21** CRCs
  against the stamp; the `0xf470` map; the direction test; the reset cells; the
  trie rebuild (`0x8108 call 0x8848`); `mov eax,1`.
* **The stamp does not include the file size**: the accumulator is reset at
  `0x7c33` (`mov esi,eax`, where `eax = crc70ad([0x14894],4)`). The model is
  valid iff the XOR of 21 CRCs equals the stored stamp; a container with the
  right length and a wrong stamp is rejected.
* **The direction branch** at `0x8092` lies inside the ENC branch
  (`0x8064 cmp [0xd7ac],0 / je 0x80a3`), which is the port's
  `if (g113_m32(55212) != 0)`. One entry reproduces both directions.
* **Two cells belong to the caller, not to the reader**: `[0x14834]=0x10070` and
  `[0x1483c]=0x1061c` are set at `0x8272`/`0x827c`, immediately before
  `call 0x7bb0` at `0x82b0`, and the reader dereferences them (they are the
  destinations of tail fields 5 and 7 through `g123_ctx_tail_addr()`). Without
  the two stores the `0x5ac`/`0x4000` blocks land in a flat 0 and the first
  member's payload diverges (`00dc7127c0667a3d14` against the native's
  `00dc07238411f0b718`).
* **The validity predicate is a bound, not an equality**: `clen > 0x100` and
  `clen >= 8 + SZ>>3 + SZ>>6 + 22492`, then the XOR of 21 CRCs equals the
  stamp. Extra trailing bytes are ignored, exactly like the native's fixed
  reads. The capacity boundary `0x7c3e` (`m > 0x198000`) refuses independently
  of the length predicate.
* **The order of refusals**: each refusal returns before the writes, whereas the
  native reads the fields and only then finds the stamp wrong. The reordering is
  legitimate because the caller's rollback is a full fresh init that restores
  every cell the session reads; an invalid context therefore gives an ordinary
  `P0` byte for byte.

Limits: the reading side of priming is implemented, but the CLI hook that makes
it reachable is §8.4; `Read_Only` is §8.3. The meaning of the tail fields and of
the constant is still not measured - the reader carries them, it does not
explain them. The member migration is not run by the reader: on the encoding
side it is done by `acb123_ctx_place_member` (§8.1), on the decoding side it is
not needed.

### 8.3 Renewal and the `Read_Only` ban (v123c)

One library entry, `int acb123_ctx_renew_file(const char *path)`, owns what the
native writer owns beyond serialisation - creating the file for writing, closing
it and the message - and calls the existing serialiser `acb123_ctx_write()`
(`0x7796..0x7b85`), duplicating neither the field loop nor the stamp write.

* **The ban is an open failure, not an attribute check.** The writer `0x776b` is
  CREATE/TRUNCATE + rewrite: `0x7775 push dword [0xd7b8]` / `0x777b call
  0x34e8`, where `0x34e8` is `mov ah,0x3c` (`edx` = the path, `cx = 0x20` = the
  ARCHIVE attribute). On a `Read_Only` file the create fails (05h):
  `0x7782 or ebx,ebx / 0x7784 jns 0x778b` exits early with `0x7786 xor eax,eax`,
  so the writer returns **0** and never reaches `0x7b9b push 0xcc5c`
  (`"Context is saved."`, printed on the successful branch only). `mov ah,0x43`
  occurs in the 1.23c image **once**, at `0x3571`, and only as a SET
  (`0x3573 mov al,1`); there is no attribute GET.
* **Why unpacking still restores byte for byte**: the reader opens the same cell
  `0xd7b8` for reading (`0x7bba push [0xd7b8]` / `0x7bc2 call 0x3502`,
  `AH=3Dh`). The cell is the context's **path**, not a handle ("0 = no context").
* **The mapping onto the host**: the ban applies when the destination exists and
  `(st_mode & (S_IWUSR|S_IWGRP|S_IWOTH)) == 0` (`stat`, so a privileged uid does
  not bypass it), or when opening for writing failed. A **missing** path is not
  banned - the native's `AH=3Ch` would have created it.
* **Suppression is not an error**: the native returns 0 and prints nothing on
  this branch; the entry does the same, and the preceding unpacking is
  untouched. The only console difference between the writable and the forbidden
  run is the single line `Context is saved.`

Not one ordinary archive moves: no corpus member is a context container, so all
rung gates must stay motionless, and they do.

### 8.4 The CLI context name (v123c)

`static void ctx_arg_split(char *s)` and `static const char *g123_ctx_path`, called
from `main` immediately after the `argc < 3` check and before the key parse and
the whole dispatch, split `argv[2]`.

* The native `main`-like `0x5503` mutates `argv[2]` in place before the key
  parse and the dispatch (`0x5516 mov eax,[ebp+0xc]` / `0x551c call 0x54ad`).
  `0x54ad` is a **reverse** scan: `0x54b6 mov dword [0xd7b8],0`; the length in
  `dl` via `repne scasb`; `0x54d6 dec dl`; `0x54e1 cmp byte [eax],0x22`; on a hit
  `0x54ea mov [0xd7b8],eax` (**path = the byte after the quote**) and `0x54f2
  mov byte [eax],0` (**archive name truncated at the quote**).
* **The separator is the right-hand quote**: name = everything before it, path =
  everything after it. A left scan would write `QQ.ACB` where the native writes
  `QQ.ACB"MID`.
* **Three limits, all the native's**: the scan index is 8-bit (only
  `1..(len & 0xff)-1` is checked); a length divisible by 256 is not scanned at
  all (`0x54da`); index 0 is never checked, so a leading quote is not a
  separator.
* **The layer switches on only with a non-empty name**: `0x82a3 cmp dword
  [0xd7b8],0 / 0x82aa je 0x82c0` skips the reader and takes the ordinary fresh
  path. A cell without a quote is byte-for-byte `P0.ACB`, with an identical
  `CTX.TXT` lying next to it - `argv[2]` decides, not the file system.
* **The renewal happens by name, not by file**: `0x876d cmp dword [0xd7b8],0 /
  0x8776 call 0x776b`; a missing file for the name is **created** by the writer.
* **The header**: 3 bytes with bit 7 **set** (an ordinary archive) or 7 bytes
  with bit 7 **cleared** and a 4-byte tag; the tag is written only when
  `[0xd6e8] != 0`, i.e. when a 4-byte read of the context file returned
  something other than -1. The tag and priming are independent: a file that
  exists but is not a container yields a tag and no priming.
* The `Read_Only` ban of §8.3 is reachable from the command line: on a `chmod
  0444` container the archive is written, the container is untouched, and there
  is no `Context is saved.` line.

Limits: `cmd_b_dir` (the `d`/directory form) is not touched - the native's
"directory + context" path is not measured.

### 8.5 Reading with a context (v123c)

The CLI handlers `cmd_l`/`cmd_r` and the static prologue `ctx_read_begin()` in
`acb.c`, plus one change in the library: `acb123_ctx_carry(new_len)` became
`acb123_ctx_carry(new_len, no_catalog)` - the reserve `+0x100` belongs to the
reader, not to the caller.

* **`r` is two sessions, `l` is one**, and their entry is shared: for `r`, call 1
  carries the catalog length (`0x5e38 call 0x8252`), call 2 the `data_size`
  (`0x5ee6`); for `l` there is one session (`0x63d6`), also with the catalog
  length. `call 0x8252` occurs exactly three times in the image, and the reader
  `0x7bb0` is called from exactly one site (`0x82b0`) - so on `r` the reader runs
  **twice**, and the container is re-read between the sessions.
* **The reader's cursor is `arg + (SZ>>3) [+reserve]`**, where `arg` is the
  caller's argument: `0x82ac lea eax,[ebp+8] / 0x82b0 call 0x7bb0`;
  `0x8017 mov eax,[0x14894] / 0x801c shr eax,3 / 0x801f add dword [edi],eax`;
  `0x8021 cmp dword [0xc428],0 / 0x802a add dword [edi],0x100`; `0x8050 shl
  eax,3 / 0x8053 mov [0x14850],eax`; `0x8058..0x805f [0x14848]=cursor+0x14ae0`;
  `0x80be add dword [edi],0xffffff00` - the reserve is taken back before
  `0x8064`.
* **The reserve carries load**: with `carry = cat_len` but without the reserve,
  the first run prints garbage from the second byte; with `cat_len + 0x100` the
  first `cat_len` output bytes are the catalog (`C2` 16 B, `C3` 17 B, byte for
  byte equal to the oracle records' prefixes).
* **`[0xc428]` is the only "catalog parsed" flag** and it decides the whole
  transcript: writers at `0x4bc9` (the parser), `0x5d66` (the `r` prologue,
  `ecx = 0`), `0x5f8b` (the `l` prologue, `eax = 0`); readers at `0x8259`
  (` Data size=`), `0x86ec` (the ratio), `0x8741` (` Time`), `0x8764` (the
  renewal). On `l` the flag stays 0 for the whole run, so LST prints neither
  ` Data size=` nor ` Time` nor `Context is saved.`; on `r` the second call
  already sees it set, so OK prints ` Data size=` and renews once.
* **The console order**: the notification (`0x52d9 push 0xc671`, exactly one
  site) comes **before** the banner and on `r` only; `l` opens and reads the
  context without a banner.
* **The 4-byte tag equality is the "Invalid associative model" refusal**:
  `0x4354 cmp eax,[0xd6f4] / 0x435a je`; on inequality `0x435c push 0xc514` ->
  `Invalid associative model (context error) !!!` / `Process aborted`. The pair
  is decided by the tag, not by the decode; the context file is untouched.
* **"Present but not a container" gives a fresh rollback and restores too**:
  `acb123_ctx_load` returns 0, the init block is skipped, the payload is taken
  from offset 7, and the session is an ordinary fresh one. `ABN.TXT` restores
  byte for byte and `RAW.Z` is renewed byte for byte into `R1.CTX`.
* **The renewal on the decoding side** switches on exactly on the context path:
  `cmd_r` renews after the ` Time` line and only in context mode; `l` never
  renews. On a `chmod 0444` context the transcript is the same minus the single
  line `Context is saved.`, and the restore is unchanged.

Limits: a context that does not open at all, a context shorter than the 4-byte
tag, an archive shorter than 7 bytes, and the position of the version gate
relative to the notification on a context archive are **[D]** and unreachable
from the corpus (each is loud on stderr; no native line is claimed for it). The
native's third message - a context name supplied for a flat archive - is not
claimed, so the flat path gained not a single line.

### 8.6 The 1.29b and 2.00c captures

Both new rungs were captured by running their own native under an emulator (one
boot per rung; v129b was booted twice and the twelve captured artefacts of the
two boots matched byte for byte, so the capture is deterministic). The native
md5s are those of `materials/native_exe/`; the image md5 before and after the
boot match. The `RAW.Z` cursor on both rungs is 6605 B, the stamp `5a51584a`.

| what | v129b (1.29b) | v200c (2.00c) | v123c (1.23c, for comparison) |
|---|---|---|---|
| P0 plain ABN / P1 plain SRC.C | 60 / 7262 B | 60 / 7273 B | 60 / 7327 B |
| C1 first use / C2 second / C3 ABN2 | 64 / 20 / 24 B | 64 / 20 / 24 B | 64 / 16 / 20 B |
| C4 SRC.C with a context | 7225 B | 7230 B | 7291 B |
| C5 second prefix / C6 name absent | 64 / 60 B | 64 / 60 B | 64 / 60 B |
| priming C2 / C3 (payload) | 13 / 17 B | 13 / 17 B | 9 / 13 B |
| R1..R4 | 99592 / 107036 / 114481 / 144466 B | the same | 29944 / 37388 / 44833 / 74818 B |
| R1's stamp (= the C2 tag, as bytes) | `94 99 95 c1` | `48 2d 89 2f` | `8c 29 50 4e` |

* **The short answer is confirmed on both rungs**: `R1` is 99592 B,
  `SZ = 52936` (8x6617), `I = 827`, tail 92140, and the length identity holds.
  The stamp law and the length identity re-derive over the eighteen containers.
* **The member record's form is v123c's**: `flag=00`, name, NUL, 3-byte length,
  `const = 18 51 16 00`, content. `R2` carries two records of the same name, `R3`
  three, `R4` four; the member block and the index block are prefix extensions,
  the file is not (the stamp changes from the first byte).
* **Priming changes bytes but not frame lengths**: `C2` 13 B and `C3` 17 B on
  both rungs, with different payload md5s (v129b `2bd0893e...`, v200c
  `e547cf88...`); `C1 == P0`, `C5 == P0`, `C6 == P0` byte for byte - the first
  use of a non-container and a missing name give no priming.
* **The renewal is by content alone**: `R5 == R6 == NEWZ == R1` on both rungs -
  three context names, three guest-clock moments. The two sides converge:
  `D1/CTX == R1`, `D2 == R2`, `D3 == R3`, `D4 == R4`.
* **The refusal classes match v123c**: a wrong context gives `Invalid
  associative model (context error) !!!`; a missing one gives `Required
  associative model (context) of data...`; both give `Process aborted`, restore
  nothing and leave the context file untouched. `l` does not renew. The context
  name is an address: `R1` under another name restores byte for byte and renews
  exactly that file into `R2`.
* **`Read_Only` bans the renewal in the same run**: the context is unchanged,
  `ABN.TXT` restores byte for byte, and there is no `Context is saved.` line.
* **The third message** (a context supplied for a bit-7-set archive) appears on
  `r`: `This archive was created without using associative model (context).` /
  `For creating new associative model point out name of creating context.`, an
  empty line and `Process aborted`; nothing is restored and the context is
  untouched. On `l` there is no message: a flat archive gives an ordinary
  listing with no line about a context, a context archive gives the notification
  and the listing with the context unchanged.

What differs from v123c is the tail (92140 against 22492) and the field count
(15 against 21), both in §7, plus the sizes above. The record form, the
constant, the stamp and update laws, the convergence, the content-uniqueness and
the refusal classes are no different. Limits: v129b/v200c are native
measurements - neither port is touched; `d`/a directory with a context and the
behaviour beyond `0x198000` are still not measured.

## 9. Evidence and limits

Every `[M]` number in this document is a byte comparison over the flat images of
the six rungs that carry the layer and the eighteen context containers their
natives produced; a `[D]` line is derived from the measured code and is not
confirmed by a run.

Still open: the meaning of `const = 18 51 16 00`, of the flag `0x00` and of the
individual tail fields; the behaviour beyond the capacity `0x198000` and the
exact role of `[0xd7ac]`; the `d`/directory form with a context; and, on 1.23c
only, the third message was not observed dynamically (both lines are present in
its image as ordinary strings).
