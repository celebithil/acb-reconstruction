# `cat_len`, bit 7 of byte 1, and the record sort — rung by rung

**Origin.** The six flat-image slices of the native `ACB.EXE` rungs (derived
from the natives, regenerable), addressed as below. Three questions are settled
here rung by rung.
**No emulator was run** — everything is measured statically, from the code of six images.

Every statement below is marked **[M]** — measured from the bytes (address + bytes read), or
**[D]** — derived from the measured code, but not confirmed by a run.

## Addressing conventions

| what | rule |
|---|---|
| code | `flat[a]` — address `a`, identically |
| data | `DS:x == flat[0x3208 + x]`, **only** up to its own rung's boundary |
| boundaries | 1.01a `0x92d3`, 1.02c `0x908f`, 1.13b `0xcc7f`, 1.17a `0xcf6f`, 1.23c `0xd56f`, 2.00c `0xd297` |

The boundaries recompute from the bytes (`len − 1 − 0x3208`) on all six rungs
above. **[M]**

⚠ Operands like `cmp [0x18ebc],0` or `movzx eax,byte [0xeae5]` on 1.13b/1.01a point
**beyond their own slice** and are runtime cells. The operand is correct, the **value is
unknown** — `flat[0x3208+x]` must not be read there. **[M]**

Below, `READER` is the code that parses the file header; `WRITER` is the code that assembles it. They are
**different functions at different addresses**. The presence of `or [ebp-4],eax` does not in itself prove
that the byte goes into the file: on the old rungs the writer does not mask `cat_len` at all, and delivery
is proven separately in §3.3.

---

## Short answer

| rung | `cat_len` | reader mask | writer mask | ceiling | bit 7 of byte 1 | sort |
|---|---|---|---|---|---|---|
| 1.01a | **14 bits** (`0x3fff`) | the loop `cmp r,0x0e` | **no mask at all** | none | **version** marker, refusal `For decompressing use ACB 1.00a` | the same quicksort |
| 1.02c | **14 bits** (`0x3fff`) | the loop `cmp r,0x0e` | **no mask at all** | none | **version** marker, refusal `For decompressing use ACB 1.0%d?` | the same quicksort |
| 1.13b | **14 bits** (`0x3fff`) | the loop `cmp r,0x0e` | **no mask at all** | none | **context flag**, refusal `Required associative model (context) of data...` | the same quicksort |
| 1.17a | **14 bits** (`0x3fff`) | the loop `cmp r,0x0e` | **no mask at all** | none | **context flag**, the same refusal | the same quicksort |
| 1.23c | **18 bits** | `0x7fff \| (0x70000>>1)` | `0x7fff` + `0x70000<<1` | `0x40000` | **context flag**, the same refusal | the same quicksort |
| 2.00c | **18 bits** | `0x7fff \| (0x70000>>1)` | `0x7fff` + `0x70000<<1` | `0x40000` | **context flag**, the same refusal | the same quicksort |

### Two points stated explicitly

1. **The mask on the four old rungs is 14 bits, not 15.** The number 15 comes from subtracting
  "18 − 3"; the mask is built **by a loop** with `cmp <r>, 0x0e`, i.e. `0x3fff`. **[M]**
2. **There is no context subsystem on 1.01a/1.02c, but bit 7 is used.** The string
  `Required associative` is indeed absent (0 occurrences by bytes), **but the bit-7 check is
  present**, and the refusal has a **different text** — `For decompressing use ACB 1.00a`.
  So "there is no subsystem" holds; "the bit is not used" would not. See §4. **[M]**

---

## 1. The header's bit layout

The header is physically 3 bytes on all six (a census of the `AH=40h`
calls). The fields were laid out **by two independent paths**: the reader and the writer, and both agreed.

| bit of the dword | header byte | field | 1.01a / 1.02c / 1.13b / 1.17a | 1.23c / 2.00c |
|---|---|---|---|---|
| 0..13 | 0, and 1:0..6 | `cat_len`, the low 14 bits | ✔ | ✔ |
| 14 | 1:7 | — | **unused** | **unused** |
| 15 | **1:7** | bit 7 (see §4) | ✔ | ✔ |
| 16..17 | 2:0..1 | on the old ones — **two option flags** | ✔ | **became bits 15..16 of `cat_len`** |
| 18 | 2:2 | on the old ones — the third option flag | ✔ | **became bit 17 of `cat_len`** |
| 19..21 | 2:3..5 | type | ✔ | ✔ |

⚠ Note bit 14: it is **free** on all six. On the old rungs the writer
does not mask `cat_len`, so bit 14 of the dword (= bit 6 of byte 1) goes into the file as
it is, and the reader truncates it. See §3.4. **[D]**

**The main finding: on 1.23c/2.00c byte 2's low three bits stopped being
option flags and became the high bits of `cat_len`.** The format changed, it did not merely grow. **[M]**

The proof from both sides:
- **the reader** on the old ones: `test al,1 / or [flag],…`, `test al,2`, `test al,4` — three separate
 tests of bits 0,1,2 of byte 2. On the new ones: `and ecx,0x70000` — one test for all three, as data.
- **the writer** on the old ones: three separate `or byte [ebp-2], 1|2|4`. On the new ones: those three
 instructions are **absent altogether** — a census by the mnemonic `or byte …,imm` in the writer's window (§3.1) and
 independently the absence of the three `test`s themselves in the reader (§2.1). **[M]**

---

## 2. The `cat_len` masks — the reader

### 2.1 The old four: the mask is built by a loop, the constant `0x3fff` is not in the image

A byte-search census for `imm32 == 0x3fff` yields **0 occurrences on all six** — this is exactly the
trap: the mask is **not stored as a constant**. A census of the `cmp <r/m>, 0x0e` instructions (the loop bound):

| rung | occurrences | addresses | reader copies |
|---|---|---|---|
| 1.01a | **2** | `0x3ffc`, `0x4b6b` | A, B |
| 1.02c | **2** | `0x401c`, `0x4b6b` | A, B |
| 1.13b | **3** | `0x4391`, `0x52cd`, `0x610d` | A, B, **C** |
| 1.17a | **3** | `0x4391`, `0x533e`, `0x62a0` | A, B, **C** |
| 1.23c | **0** | — | no loop at all |
| 2.00c | **0** | — | no loop at all |

⚠ A figure of "`0x0e` exactly once on each old rung" is **assumed, not
measured**. The census gives **2 and 3**, and on 1.13b/1.17a it uncovers **a third reader copy** that
exists neither in 1.01a/1.02c nor in 1.23c/2.00c. Copy C is analysed below. **[M]**

The third copy, 1.13b `0x60ee` **[M]**:

```
000060ee 0fb68516ffffff  movzx eax, byte [ebp - 0xea]   ; byte 2
000060f5 c1f803      sar  eax, 3            ; type
000060f8 a2e0bb0000    mov  byte [0xbbe0], al
000060fd 31d2       xor  edx, edx
000060ff 89d3       mov  ebx, edx
00006101 66b80100     mov  ax, 1
00006105 8bca       mov  ecx, edx
00006107 d3e0       shl  eax, cl
00006109 6609c3      or  bx, ax
0000610c 42        inc  edx
0000610d 83fa0e      cmp  edx, 0x0e          ; bound
00006110 72ef       jb  0x6101
00006112 0fb7c3      movzx eax, bx
00006115 218514ffffff   and  dword [ebp - 0xec], eax   ; <-- THE MASK, also 0x3fff
0000611b 8b8514ffffff   mov  eax, [ebp - 0xec]
00006121 898510ffffff   mov  dword [ebp - 0xf0], eax   ; cat_len in packed form
```
and then the flags `or byte [ebp-0xee],0x80` at `0x6132`, `or byte [ebp-0xee],1` at `0x6144`,
`or byte [ebp-0xee],2` at `0x6157`, then the type dispatch at `0x615f` (`cmp al,0xd`).
1.17a's copy C — the same instructions at `0x6281`, the mask at **`0x62a8`**. **[M]**

The main copy A, 1.01a, address `0x3fec` **[M]**:

```
00003fec 31db       xor  ebx, ebx
00003fee 89da       mov  edx, ebx
00003ff0 b801000000    mov  eax, 1
00003ff5 8bcb       mov  ecx, ebx
00003ff7 d3e0       shl  eax, cl    ; eax = 1 << i
00003ff9 09c2       or  edx, eax    ; edx |= 1 << i
00003ffb 43        inc  ebx
00003ffc 83fb0e      cmp  ebx, 0x0e   ; i < 14
00003fff 72ef       jb  0x3ff0
00004001 2155fc      and  dword [ebp-4], edx   ; <-- THE READER'S MASK
00004004 8b45fc      mov  eax, [ebp-4]
00004007 a3e4ea0000    mov  dword [0xeae4], eax   ; the cat_len cell
```

The loop runs for `i = 0…13`, i.e. `edx = 0x3fff`. **The reader's mask = `0x3fff`,
14 bits.** The mask instruction's address — `0x4001`. **[M]**

The same loop, the same mask-instruction addresses, on the other old rungs:

| rung | loop start | `cmp r,0x0e` | `and [ebp-4],mask` | `cat_len` cell | loop width |
|---|---|---|---|---|---|
| 1.01a | `0x3fec` | `0x3ffc` | **`0x4001`** | `0xeae4` | 32 (`d3e0`/`09c2`) |
| 1.02c | `0x400c` | `0x401c` | **`0x4021`** | `0x9284` | 32 (`d3e0`/`09c3`) |
| 1.13b | `0x4381` | `0x4391` | **`0x4396`** | `0xceac` | 32 |
| 1.17a | `0x4381` | `0x4391` | **`0x4396`** | `0xd1a8` | 32 |

1.01a differs from the other three only in that it spins `ebx` instead of `edx`; the meaning is the same. **[M]**

⚠ **A small thing, but real:** in the "packed" copy of the reader (`copy B`) 1.01a widens the mask
**signed** — `movsx ecx,bx` (`0fbf` at `0x4b70`) — while 1.02c/1.13b/1.17a use the **unsigned**
`movzx ecx,bx` (`0fb7`). With `bx = 0x3fff` the result is the same, but the bytes differ. **[M]**

`copy B` on all the old rungs additionally transfers byte 2's bits into the packed word:

```
1.01a 0x4b79 0fb64dfe  movzx ecx, byte [ebp-2]
    0x4b7d f6c101   test cl, 1
    0x4b82 6681ce0080 or  si, 0x8000   ; byte2:0 -> bit 15
    0x4b8f 81ce00000100 or esi, 0x10000  ; byte2:1 -> bit 16
    0x4b9d 81ce00000200 or esi, 0x20000  ; byte2:2 -> bit 17
```
1.02c/1.13b/1.17a — the same instructions at `0x4b82`/`0x4b8f`/`0x4b9d`,
`0x52e4`/`0x52f1`/`0x52fd`, `0x5355`/`0x5362`/`0x536e`. **[M]**

### 2.2 The new two: 18 bits

1.23c reader A `0x4381`, 2.00c reader A `0x432a` **[M]**:

```
2.00c 0000432a 8b4dfc      mov  ecx, [ebp-4]
    0000432d 81e100000700   and  ecx, 0x70000   ; bits 16..18
    00004333 d1e9       shr  ecx, 1      ; -> bits 15..17
    00004335 8b55fc      mov  edx, [ebp-4]
    00004338 81e2ff7f0000   and  edx, 0x7fff   ; bits 0..14
    0000433e 0bca       or  ecx, edx
    00004340 890dc0d40000   mov  dword [0xd4c0], ecx
```

**The reader's mask = `(bits 0..14) | (bits 16..18 << 15)` = 18 bits, range 0…262143.**
Bit 15 (bit 7 of byte 1) is **not** part of `cat_len` — that is what makes it fit for a flag.
1.23c — the same six instructions at `0x4381`…`0x4397`, the cell `0xd7a8`. **[M]**

`copy B` on the new ones: the same six instructions, but the operand in the frame is `[ebp-0xf0]` and the result goes to
`[ebp-0xf4]` (2.00c `0x600c`…`0x6028`; 1.23c `0x62ab`…`0x62c7`). **[M]**

### 2.3 Summary

| rung | reader copies | reader A | reader B | reader C | width |
|---|---|---|---|---|---|
| 1.01a | **2** | `0x4001` loop→`0x3fff` | `0x4b73` loop→`0x3fff` | — | **14** |
| 1.02c | **2** | `0x4021` loop→`0x3fff` | `0x4b73` loop→`0x3fff` | — | **14** |
| 1.13b | **3** | `0x4396` loop→`0x3fff` | `0x52d5` loop→`0x3fff` | `0x6115` loop→`0x3fff` | **14** |
| 1.17a | **3** | `0x4396` loop→`0x3fff` | `0x5346` loop→`0x3fff` | `0x62a8` loop→`0x3fff` | **14** |
| 1.23c | **2** | `0x4384`+`0x438f` → 18 bits | `0x62b1`+`0x62bf` → 18 bits | — | **18** |
| 2.00c | **2** | `0x432d`+`0x4338` → 18 bits | `0x6012`+`0x6020` → 18 bits | — | **18** |

**All the copies give the same width.** That is the definition of the field's width: however many copies of
header parsing exist, they all mask identically. **[M]**

---

## 3. `cat_len` — the writer and the ceiling

### 3.1 The writers

| rung | `push 3` address | `cat_len` load | writer mask | ceiling |
|---|---|---|---|---|
| 1.01a | `0x44fc` | `0x44ab mov eax,[0xeae4]` | **NONE** | none |
| 1.02c | `0x44f5` | `0x44a4 mov eax,[0x9284]` | **NONE** | none |
| 1.13b | `0x48ee` | `0x4894 mov eax,[0xceac]` | **NONE** | none |
| 1.17a | `0x4905` | `0x4905 mov eax,[0xd1a8]` | **NONE** | none |
| 1.23c | `0x4930` | `0x490a`/`0x4919 mov eax,[0xd7a8]` | `0x4911 and 0x70000<<1` + `0x491e and 0x7fff` | `0x48d4 cmp dword [0xd7a8],0x40000` |
| 2.00c | `0x484e` | `0x4828`/`0x4837 mov eax,[0xd4c0]` | `0x482f and 0x70000<<1` + `0x483c and 0x7fff` | `0x47f4 cmp dword [0xd4c0],0x40000` |

1.01a, the writer's window in full **[M]**:

```
000044ab a1e4ea0000  mov  eax, dword [0xeae4]   ; cat_len, WITHOUT a mask
000044b0 8945fc    mov  dword [ebp-4], eax    ; -> the header dword
000044b3 804dfd80   or  byte [ebp-3], 0x80    ; bit 7 of byte 1, UNCONDITIONALLY
000044b7 a090870000  mov  al, byte [0x8790]    ; type
000044bc c0e003    shl  al, 3
000044bf 0845fe    or  byte [ebp-2], al    ; bits 3..5 of byte 2
000044c2 0fb605e5ea0000 movzx eax, byte [0xeae5]
000044c9 a880     test al, 0x80
000044cb 7405     je  0x44d2
000044cd 66804dfe01  or  byte [ebp-2], 1     ; byte2:0
000044d2 0fb605e6ea0000 movzx eax, byte [0xeae6]
000044d9 a801     test al, 1
000044db 7405     je  0x44e2
000044dd 66804dfe02  or  byte [ebp-2], 2     ; byte2:1
000044e2 0fb605e6ea0000 movzx eax, byte [0xeae6]
000044e9 a802     test al, 2
000044eb 7405     je  0x44f2
000044ed 66804dfe04  or  byte [ebp-2], 4     ; byte2:2
000044f2 ff358c930000 push dword [0x938c]      ; handle
000044f8 8d45fc    lea  eax, [ebp-4]
000044fb 50      push eax
000044fc 6a03     push 3            ; <-- exactly 3 bytes
000044fe e839f0ffff  call 0x353c
```

2.00c, the writer's window in full **[M]**:

```
00004810 833d10d40000 cmp  dword [0xd410], 0
00004817 7504     jne  0x481d
00004819 804dfd80   or  byte [ebp-3], 0x80   ; bit 7 CONDITIONALLY
0000481d a050c10000  mov  al, byte [0xc150]
00004822 c0e003    shl  al, 3
00004825 0845fe    or  byte [ebp-2], al
00004828 a1c0d40000  mov  eax, [0xd4c0]
0000482d d1e0     shl  eax, 1
0000482f 2500000700  and  eax, 0x70000
00004834 0945fc    or  [ebp-4], eax      ; cat_len -> bits 16..18
00004837 a1c0d40000  mov  eax, [0xd4c0]
0000483c 25ff7f0000  and  eax, 0x7fff
00004841 0945fc    or  [ebp-4], eax      ; cat_len -> bits 0..14
00004844 ff3558d30000 push dword [0xd358]
0000484a 8d45fc    lea  eax, [ebp-4]
0000484d 50      push eax
0000484e 6a03     push 3
00004850 e8e3ecffff  call 0x3538
```

⚠ **The key asymmetry, measured explicitly:** on the four old rungs the writer **does not mask
`cat_len` at all** — it takes the cell whole. On the new ones it masks, in two operations. This is visible both in
the bytes (`a1e4ea0000` right after `mov [ebp-4],eax`, with no intermediate `and`) and in a census of the
`and eax,imm` instructions in the writer's window. **[M]**

### 3.2 Control: "no mask" is not a lack of data

A census of **all** the `or byte <mem>, imm` instructions in each image (complete; the census re-decodes
every instruction found from its own address):

| rung | `or byte,0x80` | other `or byte,imm` of byte 2 |
|---|---|---|
| 1.01a | 2: `0x4014` (into the flag cell), `0x44b3` (into the header) | `0x44cd`,`0x44dd`,`0x44ed` — three, as in §3.1 |
| 1.02c | 2: `0x4034`, `0x44ac` | `0x44c6`,`0x44d6`,`0x44e6` — three |
| 1.13b | 3: `0x43a9`, `0x48a5`, `0x6132` | `0x43b8`,`0x43c8` — **two** |
| 1.17a | 3: `0x43a9`, `0x4916`, `0x62c5` | `0x43b8`,`0x43c8` — **two** |
| 1.23c | **1**: `0x48fb` | **zero** |
| 2.00c | **1**: `0x4819` | **zero** |

On 1.13b/1.17a the census by the mnemonic `or byte` finds **two** of the three stores, because the census
with the filter `", 0x80"` counts the first (`or byte [0xcead],0x80`) in the "0x80" row and the other two
(`or byte [0xceae],1` at `0x43b8` and `or byte [0xceae],2` at `0x43c8`) in the general list. That is
table arithmetic, not incompleteness: **all three stores are there**, checked by anchoring:

```
1.13b 000043a1 0fb645fe  movzx eax, byte [ebp-2]
    000043a5 a801    test al, 1
    000043a9 800dadce000080 or byte [0xcead], 0x80
    000043b4 a802    test al, 2
    000043b8 66800daece000001 or byte [0xceae], 1
    000043c4 a804    test al, 4
    000043c8 66800daece000002 or byte [0xceae], 2
```

1.17a — the same three tests at `0x43a5`/`0x43b4`/`0x43c4`, the cells `0xd1a9`/`0xd1aa`. **[M]**

⚠ **A census by a single mnemonic is incomplete, and here that showed.** The filter `or byte …, 0x80`
on 1.01a/1.02c would also have caught `or si,0x80` (`1.01a 0x6cce`, `1.02c 0x6aa2`) if the filter
had been by register. They were sifted out by inspection: it is **file-name parsing** — nearby `cmp ebx,0x2e` (`'.'`),
`cmp ebx,0x2a` (`'*'`), `movsx ebx,byte [edx]`. Nothing to do with the header. **[M]**

⚠ The absence of the byte-2 flags on 1.23c/2.00c rests **not** on this census but on the
absence of the `test al,2` / `test al,4` themselves in the reader (§2.2: there `and ecx,0x70000` instead of
three tests) and on the absence of `or byte [ebp-2],1|2|4` in the writer (§3.1, the whole window). **[M]**

### 3.3 Delivery into the file — proven separately

The form is **3 bytes** (`push 3` before the `call`), by a census of `AH=40h` calls:
exactly one site with the constant 3 and **zero** with the constant 4 on
each of the six. Therefore only bytes 0,1,2 of the dword `[ebp-4]` go into the file;
**byte 3 of the dword is a discarded high byte, not a field**. That is exactly why on the old
rungs an unmasked `cat_len` physically can write bit 14 and bits 16..18 into the file. **[M/D]**

### 3.4 Consequence: on the old rungs the writer is unbounded, and the reader truncates

The 1.01a/1.02c/1.13b/1.17a writer puts the `cat_len` cell into the header without a mask, and the reader
then truncates it to 14 bits. So **`cat_len >= 16384` does not survive a round trip through the
format itself** on the four old rungs. **[D]**

There is no ceiling there that would prevent it: a complete census of `cmp <r>, 0x40000` yields
**0 occurrences** on all four old rungs (1 each on 1.23c and 2.00c, §3.5). The only
`cmp eax,0x4000` on 1.01a (`0x8b26`) and 1.02c (`0x88fa`) is **not** about this cell: it is
`cmp eax,0x4000 / jae / mov eax,0x4000`, i.e. a **clamp on the memory allocation buffer** at
16 KB, sitting right after the allocator function's `ret`. **[M]**

**Open:** whether that value is reachable in practice. No emulator was run, so it is not
checked behaviourally; the code only shows that **the format has no means of protection**. **[D]**

### 3.5 The ceiling `0x40000` — only on 1.23c and 2.00c

A complete census of the `cmp <r/m>, 0x40000` instructions over the code:

| rung | occurrences | address and text |
|---|---|---|
| 1.01a | **0** | — |
| 1.02c | **0** | — |
| 1.13b | **0** | — |
| 1.17a | **0** | — |
| 1.23c | **1** | `0x48d4 81 3d a8 d7 00 00 00 00 04 00 cmp dword [0xd7a8], 0x40000` |
| 2.00c | **1** | `0x47f4 81 3d c0 d4 00 00 00 00 04 00 cmp dword [0xd4c0], 0x40000` |

⚠ **A trap this census nearly fell into.** A naive byte search for
`00 00 04 00` yields **4 / 2 / 2 / 2 / 3 / 4** occurrences on the six rungs — i.e.
false positives everywhere. A false example: 1.01a `0x4e35` — it is `c7 05 e8 92 00 00 00 04
00 00`, i.e. `mov dword [0x92e8], 0x400`; the bytes `00 04 00 00` are the **suffix** of the number
`0x400`, not `0x40000`. Re-decoding each candidate from its own address
sifts such cases out. There is exactly one instruction with a real `0x40000` on 1.23c and one on 2.00c. **[M]**

The ceiling refusal, 2.00c **[M]**:

```
000047f4 813dc0d4000000000400 cmp dword [0xd4c0], 0x40000
000047fe 7210         jb  0x4810
00004800 6822c30000      push 0xc322    ; "Title more than 256 Kb\n"
00004805 e8125c0000      call 0xa41c
0000480a 59          pop ecx
0000480b e887fcffff      call 0x4497    ; exit
```
1.23c — the same seven instructions at `0x48d4`…`0x48ed`, the string `0xc602`. **[M]**

Two independent routes agree: the string `Title more than 256 Kb\n` occurs exactly once
on 1.23c (`0xf80a`) and 2.00c (`0xf52a`) and **zero** times on the other four; the constant
`0x40000` in a `cmp` — exactly once on those same two. **[M]**

---

## 4. Bit 7 of byte 1 — rung by rung

### 4.1 The writer: unconditional on 1.01a/1.02c, conditional on the other four

| rung | `or byte [ebp-3],0x80` address | what guards it |
|---|---|---|
| 1.01a | `0x44b3` | **nothing** — the instruction sits right next to `mov [ebp-4],eax` |
| 1.02c | `0x44ac` | **nothing** |
| 1.13b | `0x48a5` | `0x489c cmp dword [0xcdf8],0` / `0x48a3 jne 0x48a9` |
| 1.17a | `0x4916` | `0x490d cmp dword [0xd0e8],0` / `0x4914 jne 0x491a` |
| 1.23c | `0x48fb` | `0x48f2 cmp dword [0xd6e8],0` / `0x48f9 jne 0x48ff` |
| 2.00c | `0x4819` | `0x4810 cmp dword [0xd410],0` / `0x4817 jne 0x481d` |

⚠ The window is `0x4860`/`0x48b0`, not `push 3` minus `0x50`: that narrower window would start at
`0x48a0`/`0x4911` while the `cmp` sits at `0x489c`/`0x490d`, so it reports "no guard" on
1.13b/1.17a, which is false. **[M]**

### 4.2 Checking the bit: a census of `test byte,0x80`

A complete census, **4 occurrences on every rung**, without exception:

| rung | header read, copy A | copy B | the other two |
|---|---|---|---|
| 1.01a | `0x3fc8` | `0x4b37` | `0x7c6e`, `0x7c82` — **foreign** |
| 1.02c | `0x3fe8` | `0x4b37` | `0x71c2`, `0x71d6` — **foreign** |
| 1.13b | `0x5267` + `0x5288` | `0x609e` + `0x60c2` | — |
| 1.17a | `0x52d8` + `0x52f9` | `0x6231` + `0x6255` | — |
| 1.23c | `0x529c` + `0x52bd` | `0x624c` + `0x6270` | — |
| 2.00c | `0x5159` + `0x5178` | `0x5fb1` + `0x5fd3` | — |

The two "foreign" ones on 1.01a/1.02c were sifted out by inspection: `0x7c6e`/`0x7c82` sit between `mov ah,0x3c;
int 21h` and `mov ah,0x3e` — that is the DOS file-attribute routine, nothing to do with the header. **[M]**

⚠ So on **1.01a/1.02c the bit is checked ONCE** (the version marker), and on
**1.13b/1.17a/1.23c/2.00c — TWICE** (the refusal, then the cell write). This is not cosmetics: the difference
in the number of consumers coincides with the number of rungs where the context appeared. **[M]**

### 4.3 1.01a / 1.02c — bit 7 is a **version marker**, not a context one

1.01a **[M]**:

```
00003fc3 e857f5ffff  call 0x351f    ; read the 3 header bytes
00003fc8 f645fd80   test byte [ebp-3], 0x80
00003fcc 7512     jne  0x3fe0     ; bit 7 = 1 -> go on
00003fce 68ba880000  push 0x88ba     ; a DS-relative string pointer
00003fd3 e88c320000  call 0x7264     ; print
00003fd8 83c404    add  esp, 4
00003fdb e8a8010000  call 0x4188     ; exit
```
The string at `0x88ba + 0x3208 = 0xbac2`: **`For decompressing use ACB 1.00a`**. **[M]**

1.02c — the same structure at `0x3fe8`, the string `0x868a + 0x3208 = 0xb892`:
**`For decompressing use ACB 1.0%d?\n`**. **[M]**

The second copy of the reader: 1.01a `0x4b37` (the same string `0x88ba`), 1.02c `0x4b37` (`0x868a`). **[M]**

**The conclusion for 1.01a/1.02c is established, not assumed:** bit 7 **is used**, and it is read,
but it means "the file was written by a version ≥ this one". The writer sets it **unconditionally**, so
any archive that 1.01a/1.02c itself writes passes its own acceptance. A file with bit 7 = 0 is
a **1.00a** file, and the native rejects it, demanding the older version. There really is no associative-context
subsystem on these two rungs — but **that is a separate conclusion,
not a consequence of the missing string**. **[M/D]**

### 4.4 1.13b / 1.17a / 1.23c / 2.00c — bit 7 is a **context flag**

2.00c, the full cycle **[M]**:

```
00005154 e8c2e3ffff  call 0x351b    ; read the 3 header bytes
00005159 f645fd80   test byte [ebp-3], 0x80
0000515d 7519     jne  0x5178     ; bit7=1 -> a context is NOT required
0000515f 833dd0d40000 cmp  dword [0xd4d0], 0  ; is a context file open?
00005166 7510     jne  0x5178     ; open -> skip the refusal
00005168 6861c30000  push 0xc361     ; "Required associative model (context) of data..."
0000516d e8aa520000  call 0xa41c
00005172 59      pop  ecx
00005173 e81ff3ffff  call 0x4497    ; exit
00005178 f645fd80   test byte [ebp-3], 0x80  ; the SECOND read of the same bit
0000517c 740c     je  0x518a
0000517e c70510d4000000000000 mov dword [0xd410], 0  ; bit7=1 -> no context
00005188 eb15     jmp  0x519f
0000518a c70510d4000001000000 mov dword [0xd410], 1  ; bit7=0 -> a context IS REQUIRED
00005194 6891c30000  push 0xc391     ; "This archive was created with using associative model (context)."
00005199 e87e520000  call 0xa41c
0000519e 59      pop  ecx
```

The same cycle, cells and strings per rung **[M]**:

| rung | the "context required" refusal | 2nd read | the "context" cell | the "context file" cell | the 2nd message |
|---|---|---|---|---|---|
| 1.13b | `0x5267` → `0x5276 push 0xbdd9` | `0x5288` | `[0xcdf8]` | `[0x18ebc]` | `0x5288` → `0x52a4 push 0xbe09` |
| 1.17a | `0x52d8` → `0x52e7 push 0xc0b9` | `0x52f9` | `[0xd0e8]` | `[0x191b8]` | `0x52f9` → `0x530b push 0xc0e9` |
| 1.23c | `0x529c` → `0x52ab push 0xc641` | `0x52bd` | `[0xd6e8]` | `[0xd7b8]` | `0x52bd` → `0x52cf push 0xc671` |
| 2.00c | `0x5159` → `0x5168 push 0xc361` | `0x5178` | `[0xd410]` | `[0xd4d0]` | `0x5178` → `0x518a push 0xc391` |

**The loop is closed and agrees on the cells:** the writer looks at the "context" cell
(`0xcdf8`/`0xd0e8`/`0xd6e8`/`0xd410`) and sets bit 7 if it is **zero**; the reader, by bit 7,
**writes** the same cell. Hence: **bit 7 = 1 ⇔ no context required; bit 7 = 0 ⇔ the
context is mandatory**, and a native without a context file refuses such an archive. **[M]**

The string `Required associative model (context) of data...` is present exactly twice on each
of these four rungs and **zero times** on 1.01a/1.02c — by bytes, without any printable-character
filter. **[M]**

> **A live confirmation on 1.23c.** The bit-7 refusal here is derived statically;
> it is also measured by a run: `r <context archive>` without a context file prints
> `Required associative model (context) of data...` + `Process aborted`, and **with a foreign**
> container — `Invalid associative model (context error) !!!` + `Process aborted`
> (both branches rc=0). The capture and the oracle bytes are kept with the 1.23c
> context runs, and it is measured there too that **the port carries this branch
> only on v129b/v200c**, and v113b/v117a/v123c do not.

### 4.5 Other context-related refusals (for completeness)

The string `Invalid associative model (context error) !!!` — **4** occurrences on each of
1.13b/1.17a/1.23c/2.00c, **zero** on 1.01a/1.02c. Sites: 1.13b `0x3f8e`, `0x435c`, `0x5c75`,
`0x61dd`; 1.17a `0x3f8e`, `0x435c`, `0x5e08`, `0x63e1`; 1.23c `0x3f8e`, `0x435c`, `0x5dd8`,
`0x63b7`; 2.00c `0x3f70`, `0x4307`, `0x5ba3`, `0x60d8`. **[M]**

⚠ The string `This archive was created without using associative model (context).\nFor creating new
associative model point out name of...` is present on all four — i.e. 1.13b+ can also
**create** a context, not only check it. **[M]**

### 4.6 The accepted type (byte 2, bits 3..5) — reassigned between rungs

| rung | comparison address | accepted values | parameter triples |
|---|---|---|---|
| 1.01a | `0x403b` | exactly **1** | — |
| 1.02c | `0x405b` | exactly **2** | — |
| 1.13b | `0x43d5` | exactly **0x0d** | — |
| 1.17a | `0x43d5`/`0x43d9`/`0x43fd` | **0x11**, **0x12**, **0x13** | `0x11`→`(0x10,5,0x13)`; `0x12`→`(0x37,7,0x1f)`; `0x13`→`(0x64,8,0x26)` |
| 1.23c | `0x439d`/`0x43a1`/`0x43c5` | **0x17**, **0x18**, **0x19** | `0x17`→`(0x10,5,0x13)`; `0x18`→`(0x37,7,0x1f)`; `0x19`→`(0x64,8,0x26)` |
| 2.00c | `0x4346`/`0x434a`/`0x435a` | **0**, **1**, **2** | `0`→`0x1f`; `2`→`0x5f` |

The parameter triples are three consecutive `mov dword [cell], value`. On 1.17a the cells are
`0xd190`/`0xd194`/`0xd198`, on 1.23c `0xd790`/`0xd794`/`0xd798`, on 2.00c a single cell
`0xd4b0`. Checked by anchoring, e.g. 1.23c `0x43a5`–`0x43c3` and `0x440a`–`0x4418`,
1.17a `0x43dd`–`0x43fb`, `0x4406`–`0x4424`, `0x4442`–`0x4456`. **[M]**

⚠ The type values are **reassigned from scratch** between 1.23c and 2.00c: 1.23c accepts `0x17/0x18/0x19`,
2.00c — `0/1/2`. These numbers must not be carried between rungs. **[M]**
⚠ The parameter triples, however, are **the same** on 1.17a and 1.23c — i.e. what was recoded was
the type identifiers, not the parameters themselves. This is independent confirmation that the shift
`0x11/0x12/0x13` → `0x17/0x18/0x19` is a renumbering, not a behaviour change. **[D]**

---

## 5. The record sort

### 5.1 Whether it carries over

**Yes. It is the same algorithm on all six rungs, and it is THE SAME as on 2.00c.**

The function was found by the signature `f6 45 10 03 74 10` (`test byte [ebp+0x10],3 / je`), which
gives **exactly one occurrence** on each rung. **[M]**

| rung | function start | end (`ret`) | instructions |
|---|---|---|---|
| 1.01a | **`0x7ebc`** | `0x805b` | 167 |
| 1.02c | **`0x7410`** | `0x75af` | 167 |
| 1.13b | **`0xb2f4`** | `0xb493` | 167 |
| 1.17a | **`0xb5d8`** | `0xb777` | 167 |
| 1.23c | **`0xbb48`** | `0xbce7` | 167 |
| 2.00c | **`0xb868`** | `0xba07` | 167 |

### 5.2 How exactly they match — instruction by instruction

A comparison of **all 167 instructions** pairwise against 2.00c, over each instruction's full bytes:

| rung | instructions | differing by bytes |
|---|---|---|
| 1.01a | 167 | **3** (`0x7ecf`, `0x7edf`, `0x7ef0`) |
| 1.02c | 167 | **3** (`0x7423`, `0x7433`, `0x7444`) |
| 1.13b | 167 | **3** (`0xb307`, `0xb317`, `0xb328`) |
| 1.17a | 167 | **3** (`0xb5eb`, `0xb5fb`, `0xb60c`) |
| 1.23c | 167 | **3** (`0xbb5b`, `0xbb6b`, `0xbb7c`) |
| 2.00c | 167 | the base |

The three differences are **all substitutions of an address or a constant**, not differently written
logic: two pointers to the swap subroutines and the address of the threshold cell. Not one logic
instruction differs by a single byte. **[M]**

### 5.3 What this algorithm is (2.00c, checked against the code)

| feature | address (2.00c) | what |
|---|---|---|
| prologue | `0xb868` | `enter 0xb8,0` / `push ebx,esi,edi` |
| arguments | `0xb86f`, `0xb872` | `[ebp+8]` = the base, `[ebp+0x14]` = the comparator (into `edi`) |
| element size | `0xb875` | `test byte [ebp+0x10],3` — the swap-selection mode |
| **median-of-three** | `0xb8c3`–`0xb8de` | `cmp ecx,[ebp-8] / jbe`; the middle via `div [ebp+0x10]`, then `call [ebp-4]` — swapping the first with the middle |
| **Hoare partition** | `0xb92e`–`0xb96a` | two pointers `i`/`j` move towards each other, the comparator is called at every step (`0xb93f js`, `0xb94f jg`) |
| **explicit stack** | `0xb996`, `0xb9ef` | `add [ebp-0x18],8` downwards; `cmp eax,ecx / jbe 0xba03` — the bound |
| **tail recursion** | `0xb96a`–`0xb993` | compare the halves, recurse on the smaller, continue on the larger |
| **insertion threshold 7** | `0xb8c3` | `cmp ecx,[ebp-8]`, where `[ebp-8] = mem[0xceac] * [ebp+0x10]` |
| the threshold's value | `0xb8a2` | `mem[0xceac]` |
| insertion | `0xb9a9`–`0xb9da` | a linear pass with_COMPARE and a swap |

**The threshold's value was read by bytes and equals 7 on all six rungs:**

| rung | cell | bytes | value |
|---|---|---|---|
| 1.01a | `0x8e5c` | `07 00 00 00` | **7** |
| 1.02c | `0x8bc0` | `07 00 00 00` | **7** |
| 1.13b | `0xc894` | `07 00 00 00` | **7** |
| 1.17a | `0xcb84` | `07 00 00 00` | **7** |
| 1.23c | `0xd184` | `07 00 00 00` | **7** |
| 2.00c | `0xceac` | `07 00 00 00` | **7** |

All six cells are within their slice's boundary, all were read from the file. **[M]**

⚠ **A typographic point:** the insertion threshold is **7 elements**, and
the comparison is against **the threshold × the element size** (`mem[0xceac] * [ebp+0x10]`, the instructions
`0xb8a2` and `0xb8b5`). It is not "7 bytes". **[M]**

### 5.4 A tiebreak by name — absent, and that was checked

The comparator is passed **as a parameter** (`[ebp+0x14]` → `edi`, `0xb872`), and the whole sort
function **contains not a single string comparison**: no `repe cmps`, no `strcmp`-like
loop, no comparison by name. The partition, the insertion and the recursion work **only** through
the passed comparator. So a tiebreak by name, if it exists, lives **in the comparator**, not
in the sort. **[M]**

**Open:** who exactly is passed into `[ebp+0x14]` and whether it compares names — outside the scope of
this document. The comparator function is not analysed. **[D]**

### 5.5 An addressing trap inside the sort itself

Two literal pointers inside the function **are not addresses of subroutines in the flat picture**.
Checked: `mov ecx,0x8800` / `mov ecx,0x882a` on 2.00c point **into** the encoder
function (`0x8800` is the middle of the loop `push ebp / cld / mov eax,[edx] / xor eax,4`, i.e.
not the prologue). The real swap functions sit **right after** the sort and were identified by
the idiom `8b 07 8b 0e 89 0f 89 06` (dword swap) and `8a 07 8a 0e 88 0f 88 06` (byte swap).

The relation is exact: **the call address = the literal + 0x3208**, i.e. the literals
are **DS-relative**, while the sort function itself is addressed linearly. **[M]**

| rung | literal (32-bit) | +0x3208 | the dword-swap function found | idiom |
|---|---|---|---|---|
| 1.01a | `0x4e54` | `0x805c` | `0x805c` | `0x806b` ✔ |
| 1.02c | `0x43a8` | `0x75b0` | `0x75b0` | `0x75bf` ✔ |
| 1.13b | `0x828c` | `0xb494` | `0xb494` | `0xb4a3` ✔ |
| 1.17a | `0x8570` | `0xb778` | `0xb778` | `0xb787` ✔ |
| 1.23c | `0x8ae0` | `0xbce8` | `0xbce8` | `0xbcf7` ✔ |
| 2.00c | `0x8800` | `0xba08` | `0xba08` | `0xba17` ✔ |

The same for the odd-size literals (`0x4e7e`,`0x43d2`,`0x82b6`,`0x859a`,`0x8b0a`,`0x882a`)
— on all six it agrees with the byte-swap idiom at offset `+0xf`. **Six out of six.** **[M]**

⚠ **The same DS-relative convention is confirmed independently on string pointers:** every `push`
with a message address pushes `string − 0x3208` (2.00c: `push 0xc361` → the string at `0xf569`;
`push 0xc322` → `0xf52a`; `push 0xc641` on 1.23c → `0xf849`). **[M]** That is, the literal
`0xc2a8`, which at first sight reads as a string pointer, actually points **into the code**
(`push 0xc2a8` in 2.00c is an error code / module identifier, not a string).

⚠ Hence a practical rule: **two address conventions coexist inside one image, and literals
from `0x3208…` require adding the base, while instruction addresses do not.** They must not be mixed;
a conclusion built on exactly this is false.

---

## 6. The measurement controls

The measurements used here, and their negative/positive controls:

1. **The slice boundaries.** Recomputed as `len − 1 − 0x3208`, they hold on all
  six rungs. **[M]**
2. **Census coverage.** A linear pass with `skipdata` covers **100 %** of the `0x3200..0x9a00`
  range on all six, with 0 or 1 rejected bytes (about 8 thousand instructions per
  rung). **[M]**
3. **A positive census control.** A `cmp dword [0xd4c0],0x40000` was planted into a copy of 2.00c
  at `0x4000`; the census found **both** — the plant and the real `0x47f4`. **[M]**
4. **A negative census control.** The real site `0x47f4` was filled with `nop`; the census yields **0**
  occurrences. So the single-site counter is neither empty nor firing spuriously. **[M]**
5. **Sifting out byte-search false positives.** A search for `00 00 04 00` yields false
  matches on all six (4/2/2/2/3/4); re-decoding each candidate from its
  own address leaves exactly one real one on 1.23c and 2.00c. **[M]**
5a. ⚠ **A filter written as the literal in the form the disassembler prints it can silently
  yield zero.** Capstone prints `0x0e` as **`0xe`**. A filter of the form
  `t.endswith(", 0x0e")` returns **0 occurrences on all six** — even though `cmp …, 0xe`
  is in the code. The zero reads like a result ("there is no loop anywhere"); it is a bug in
  the filter string. The fixed filter gives 2/2/3/3/0/0 and finds the third reader copy (§2.1).
  **The lesson: a "zero matches" from a hand-written filter is not an absence but a candidate
  for checking; a filter that prints the expected number must be seen firing once.** **[M]**
5b. Checked that the census range `0x3200..0x9a00` does not truncate: the same filter over the **whole**
  image (`0x1409..len`) gives the same numbers. **[M]**
6. **Sifting out "foreign" `test byte,0x80`.** The two occurrences on 1.01a/1.02c (`0x7c6e`,`0x7c82`)
  were sifted out by the neighbouring code (`int 21h`, `ah=0x3c`/`0x3e`) — the DOS file-attribute routine.
  The two occurrences of `or si,0x80` (`1.01a 0x6cce`, `1.02c 0x6aa2`) were sifted out by the neighbouring code
  (`cmp ebx,0x2e` = `'.'`, `cmp ebx,0x2a` = `'*'`) — file-name parsing. **[M]**
7. **Sifting out the false "two" in 1.13b/1.17a.** An operand with an exact address is encoded as
  `or word [ebp-2],imm16`, not `or byte`, so a census by mnemonic finds 2 instead of 3.
  The absence of the flags on the new rungs is proven **not** by this but by the absence of the
  `test al,2`/`test al,4` themselves in the reader. **[M]**
8. **A control symmetry.** Every claim that the sort matches is confirmed both
  **by shape** (the mnemonic sequence, 167/167 match) and **by bytes** (3
  differences out of 167, all address substitutions). Either alone would be insufficient: a matching
  shape does not exclude a permutation of operands, and matching bytes do not exclude a shifted function
  boundary. **[M]**

⚠ **Measurement traps that fired:**

- A linear `disasm` started `0x50` bytes before the target on 1.01a **returned zero instructions**
 (the first byte does not decode) — the window looks like an "empty region", while in fact it is a wrong
 anchor. All the dumps in this document were made **anchored to a verified instruction**.
- The window `push 3 minus 0x50` **cut off the guard** `cmp …,0` on 1.13b/1.17a and yielded the false conclusion
 "there is no guard". The guard sits 12 bytes earlier.
- The byte search for the constant gave four "`0x40000`" on 1.01a, not one of which was
 `0x40000` (§3.5).
- The two `Required associative` strings on 1.13b/1.17a are **different** strings in two different
 branches (creating an archive / reading an existing one), not a duplicate.
- **A census by the mnemonic `or byte` does not catch `or si,0x80`.** On 1.01a/1.02c such ones exist
 (`0x6cce`, `0x6aa2`) and they would have falsely widened "the writers of bit 7". They were sifted out by the neighbours' code.
- Two early search windows gave **opposite** false pictures: the window
 `push 3 − 0x50` cut off the guard `cmp …,0` and gave "there is no guard" on 1.13b/1.17a; the anchor
 "start 0x10 before `sar`" gave **zero instructions** on 1.01a. Both pictures would have looked
 like a result, and were consequences of the anchor.
- **A census filter written as `", 0x0e"` gave zero on all six rungs**, because
 the disassembler prints `0xe`. That looked like a proof that "there is no mask loop anywhere" — while in fact
 the loop exists on four rungs, and the zero uncovered **a third reader copy** on 1.13b/1.17a
 that the header table otherwise lacks. A zero from a filter must be distinguished from a zero of
 data. **[M]**
- **An estimate dressed up as a census is worse than a blank space.** "`0x0e` exactly in one
 place" was derived from two inspected windows, not from a census; the census gives 2/2/3/3.
 A blank space at least shows that nobody filled it.

---

## 7. What remains open

1. **The sort's comparator** — who is passed into `[ebp+0x14]`; whether there is a tiebreak by name there.
  The sort itself does not contain one (§5.4). **[D]**
2. **Whether `cat_len >= 16384` is reachable on the old four rungs.** The format is unprotected (§3.4),
  but no emulator was run, so it is not confirmed behaviourally. **[D]**
3. **Cells beyond the slice** (`0x18ebc`, `0x191b8`, `0xeae4`, `0xeae5`, `0xeae6` on
  1.01a and the like) — the operands are correct, the values are runtime, unavailable from the file. Their role
  is derived from the writer/reader, but not confirmed by measurement. **[D]**
4. **Who fills the "context file is open" cell** (`0x18ebc`/`0x191b8`/`0xd7b8`/`0xd4d0`) —
  the second axis of refusal, not analysed here. **[D]**
5. **The value of the per-type parameter fields** (`0x10/5/0x13`, `0x37/7/0x1f`, `0x64/8/0x26`,
  `0x1f`, `0x5f`) — read, but not identified. **[M] the value, [D] the meaning**
6. **Why 1.13b/1.17a have a third copy of the header reader**, while 1.01a/1.02c and 1.23c/2.00c —
  two. The three paths (creating an archive, reading an archive, reading a catalog) are **an assumption** by
  analogy; there is no confirmation in the code. **[D]**

---

## 8. Rules the measurement establishes

### 8.1 A missing string does not prove a missing subsystem — and vice versa

The string `Required associative` is absent on 1.01a/1.02c, and that does **not** mean bit 7 is
unused — it is used, and it means the file's version, while the refusal reads
`For decompressing use ACB 1.00a`. To establish the bit's meaning one had to look not for the string
but for the **bit's consumer**: a complete census of `test <mem>, 0x80` gave 4 occurrences per rung,
and only two of them are the header. The other two were sifted out by the neighbours' code
(`int 21h`, `'.'`/`'*'`).

The symmetric trap: **the presence of `or [ebp-4],eax` does not prove that the byte goes into the file.**
On the four old rungs the writer does not mask `cat_len` at all, and the delivery is proven
only by the `push 3` before the DOS write call plus a census showing that there are no sites with the constant 4 on
any rung.

### 8.2 A zero from a filter and a zero of data are different things, and the filter must be seen firing

Capstone prints `0x0e` as `0xe`. The filter `t.endswith(", 0x0e")` returned **zero on all six**
rungs — even though `cmp …, 0xe` is there. The zero reads like a result; it is a bug in the
filter string, and **the fixed filter immediately gives 2/2/3/3/0/0 and finds the third copy of
the header reader on 1.13b/1.17a**, an additional path the header table otherwise lacks.

Two consequences, both checked here:
- **A hand-written filter must be run on a case where the answer is known in advance.**
 The generated form `"0x%x" % val` is correct by construction; only the hand-written
 lambda was broken.
- **An estimate written down as a census, but derived from inspected windows, is worse than a
 blank space.** A blank space at least shows that nobody filled it.

### 8.3 The address conventions inside one image differ, and that is an address trap, not a data one

Pointer literals inside the image in the `0x3208…` range require **adding the DS base**,
while instruction addresses do not. Checked twice independently: the pointer literals of the swap
subroutines inside the sort (`target = the literal + 0x3208`, agreeing **6 of 6** rungs) and the
`push` string addresses (`string = the literal + 0x3208`, agreeing on every pair found). Because of
this the literal `0xc2a8` was first taken for a string pointer, while it points **into the code**.
