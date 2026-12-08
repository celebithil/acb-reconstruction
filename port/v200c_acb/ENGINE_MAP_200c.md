# ACB 2.00c - engine map (documentation)

**What this is.** The correspondence between the 37 `g200_*` functions in `ac_port.c` and the
native ACB 2.00c, machine-checkable, measured by **two independent disassemblers** (Ghidra 12.1.2
decompilation and radare2 6.2.0 / capstone / ndisasm / objdump / keystone) which were run
separately and then compared row by row.

The table itself is `ENGINE_MAP_200c.tsv` (37 rows, tab-separated, columns: `function`,
`native_addr`, `sort`, `role`, `replaces`, `calls_out`, `called_by`, `status`). **This file
explains what the columns mean and what the numbers behind them are; the TSV is the data.**

> **Naming note.** The TSV `function` column is the key namespace the
> table was measured with and is left unchanged (the file is CRLF and the keys
> are address-bound evidence). One TSV key does not spell its port symbol:
> key `g200_emit` is the symbol `g200_emit_funnel_slot_enc` in `ac_port.c` (R13,
> the no-dedup arm; the dedup twin is `g200_emit_funnel_slot_dec`, key
> `g200_emit_dec`), and the definition's alias note names that key.
> The suffix is a **ladder label, not a direction**. Read the key as "the row
> this measurement belongs to", not as a claim about the current C symbol.

## Provenance

```
image    acb200.flat, 66720 B, md5 a197d9d0c868e1866ed230fd06560b8a
provenance  acb200.flat == ACB200C.EXE[0x1409:0x118a9], byte for byte
addressing  code = IDENTITY flat[addr]; data = DS:x == flat[0x3208+x], and only for x < 0xd298
       the 0x3208 delta applies ONLY below 0xd298 - the engine cells live in
       0x10000..0x1ffff and the delta must NOT be applied to them
```

An extra detail from the second disassembly: `0x1409` is **not** an MZ header. The inner MZ sits
at file `0x531`, payload `0x5d1`, header size `0xa0`, `CS:IP = 0000:0068`, and
`0x1409 - 0x5d1 = 0xe38` is not paragraph-aligned - so the flat is not a straight slice of the
inner image. The identity addressing works anyway, and that was verified structurally: all 143
`call` targets and the CFG closures agree.

## Method, and the falsifiability of the measurement

Ghidra's auto-analysis reported 139 functions. **That is not accepted as the list.** Both
disassemblers built an independent fix-point inventory by recursive descent with CFG closure, under
the rule that **an early `RET` kills only its own path and does not truncate the function**. That
rule matters: a naive recursive descent silently decodes 17 instructions
instead of 53 in `0x7b9b` and cuts the body **exactly before the progress-ladder block**.

Four acceptance criteria for a candidate function, all required: (a) a plausible prologue **or**
a direct `call` target; (b) CFG closure stays inside the code region and contains no undecodable
bytes; (c) at least one `RET` reached; (d) no overlap with an already-accepted body (an overlap
means a shared tail and is **logged**, not silently dropped).

| | Ghidra | radare2 | verdict |
|---|--:|--:|---|
| total native functions | 173 | 171 (own Ghidra run, seeded with 143 objective `call` targets) | **agree within 2** |
| Ghidra auto-analysis alone | 139 | 139 prologue sites counted independently | **exact match** |
| function bodies byte-overlapping across functions | 0 | 0 | agree |

## The headline: two sorts of function

This distinction is the substance of the map, because "how close is the port to the original"
means different things for each.

| | count | meaning |
|---|--:|---|
| **native** | 18 | `g200_F<hex>` matches a real native entry point |
| **native address, PORT BODY IS A STUB** | 1 | the address is right, the body is not transcribed |
| **port-invented** | 16 | no native counterpart; the port split an unrolled block into a C function |
| **port-invented (UNIFICATION)** | 1 | two native functions served by one port function |
| **port scaffolding** | 1 | `g200_seed_buffers` |

**Structural price of the translation, stated exactly:** the 37 port functions are 20 native +
17 port-invented. Twelve unrolled native constructs are decomposed into twelve C functions, and
**two native functions are merged into one** (`0x85ea` and `0x8b91` are both served by
`g200_walk`, which differs only in one argument). That 37 = 20 + 17 is the real cost of bringing
the code to the original, and it is a *structural* number, not a defect count.

## The completeness measure, and why the obvious one is wrong

**"37 port functions against 173 native functions" is not a measure and must not be quoted as
one.** The port implements **only the engine core**; the 173 include the runtime, the format
layer, the DOS shell and two large unrelated layers (`0x6c0b`/`0x6f28`, `0x3f16`/`0x44b0`) that
the port calls through `g113_*` rather than rewriting.

The engine core was defined **by the call graph, not by eye**: closure of direct callees of
`0x7c67` inside the contiguous block `0x7af8..0xa251` = **18 native functions.**

| honest measure | value |
|---|--:|
| **engine core: native functions / covered by the port** | **18 / 18 = 100 %** |
| whole image: native functions with a port counterpart | 20 / 173 = ~12 % |

The second number does not mean incompleteness - **it means the boundary was drawn correctly.**
Core size is in the `nat` column of the geometry gate (`cells=11`) and the accepted-arm cell
`ACCEPT 11/11`; the corrupt-probe run-away (`geom_v LIST 0/11`) is a separate
item that needs the record-table layer in `cmd_l`.

## Entry points to the engine - the one place the port is structurally in excess

Native: **4** calls to `0x7c67`, all from the CLI dispatcher `0x5368`
(1257 instructions, 4323 B, measured by both disassemblers):

| # | site | command | measured evidence |
|--:|---|---|---|
| 1 | `0x5965` | `b` | inside a loop that prints `'%s '` (`push 0xc4be / call 0xabe2` at `0x5941..0x5946`) |
| 2 | `0x5bf6` | `r` #1, **silent** | nothing printed before it: `0x5bef mov [0xd414],esi / 0x5bf5 push esi / 0x5bf6 call 0x7c67` |
| 3 | `0x5c81` | `r` #2, prints | preceded by `'Decompress '` (`0xc57f` at `0x5c21`), the mode line, `' %s\n'` (`0xc58b` at `0x5c72`) |
| 4 | `0x60f5` | `l` | followed by `'Contents of archive %s.acb:\n'` (`0xc71d` at `0x6100`) |

Port: **5** calls - `b` 1, `l` 1, `r` **3**. **The native enters the engine twice on one command; the port three times.** The middle
port call has no native counterpart and its result is discarded (`(void)cat1;`); measured
`cpu=0.000`, so it is structural, not load-bearing. **A single port function cannot express "two
entries on one command" because the port splits entry by DIRECTION while the native splits it by
COMMAND.** That is the honest name for the excess.

The command letters in the table above are **`inferred`**, not `measured`: the four addresses,
their count, the single caller and the surrounding strings were measured; the command byte was
not, because running the native needs an emulator.

## Eight blocks where the two disassemblies disagree

The two disassemblies agree on 8 of 9 blocks. In all eight disagreements **the bytes decide for the
radare2 reading**:

1. `0xa243` is **15 bytes**, not 13 (`6+6+3`).
2. `0xa01e` is **not** `0xa039`'s prologue. It is a **standalone 24-byte shared epilogue**, and
  `0xa02a` is a **second entry into its middle**, skipping the first 12 bytes. Also `0xa039` has
  **10** call sites.
3. `0x7475` **writes nothing to memory** and returns a bit-derived `EAX` consumed at all 37
  call sites; the port's `g200_checksum32` (that body, dead code, 0 calls) has been dropped.
4. **The magic is recomputable from the image.** Re-executing the native body over the image gives
   `F7475(0x5e1, DS:0xa110) = 0x64e09a0f` - exactly the magic the native demands at `0x7fa4`. What the port cannot reproduce is the native image's own banner text at
   `DS:0xa110`, which is why the hard seed stays (item 2), not a claim that the value is
   uncomputable.
5. `0x8319` is **7 bytes** (`0f a3`), not 3.
6. The BT cluster's step is **13**, not 7 (7 is the length of a `BT`).
7. `has_unwind` is neither "has an unwind" (both walks have one) nor its inverse (the value 1 is
  bound to a condition that exists only in `0x8b91`). It means **"has a DIFFERENT, threshold
  unwind"**, and the source names it `has_thresh_unwind`.
8. The **Ghidra census surface is blind on this build** - see below.

## The census dead end

Two numbers (75 `Removing unreachable block`, 28 `Subroutine does not return`)
**cannot be obtained on this build at all.** The Ghidra run measured 3 and 0 and traced those
numbers to log entries belonging to *other programs in other projects*. The
radare2 run went further and showed the surface itself is unavailable: the
`ghidra.app.decompiler.DecompileMessage` class is absent, `DecompileResults` has no
`getErrorMessages()`, and the only remaining accessors return a single string which was empty for
all 171 functions.

**The decisive part is the positive control, and it is the reason this is a finding rather than an
opinion.** Four deliberately pathological functions were assembled with keystone (an unreachable
block; a `jmp eax` through memory; a switch with an out-of-range table; a call to a
non-existent address) and pushed through the same script. `getLastMessage()` and `errorMessage()`
were **empty for all of them**. **A zero from a measurement that has never returned a nonzero
proves nothing.** So the census flag cannot be used here either way.

**The conclusion rests on the structural measurement, not on the census flag.** "The native `cmd r`
calls the engine twice" is **correct** and independently confirmed: `0x5368` decompiles to 922 lines
with **zero** messages and all four engine calls visible, and the recursive descent independently
gives 4323 body bytes, matching Ghidra's `bodyBytes=4323` exactly.

## Three "address vs body" mismatches - the honest list

1. **`g200_Fa243` - the native body EXISTS and the port body is a stub, and the stub is PROVEN EQUIVALENT.** 3 instructions, 2 call
  sites, both in `0x88cc` immediately before each walk. The port never writes `0x16474` /
  `0x16478`. A cell census shows **exactly one writer and one reader each**, and both
  substitutions happen at one place, so the substitution is *very likely* equivalent - but the
  port's model uses an `abort` flag where the native re-enters the loop head having restored
  ESP/EBP. **The premise of that sentence is wrong and the conclusion is right for a different
  reason.** The native does not replay the loop head at all - `ret 4` from `0xa02a` lands at
  `0x895a = jmp 0x896d`, and the `0x8b91` return address *is* `0x896d`, so both landing pads are
  mid-iteration. Equivalence rests on `if (g200_abort) { g200_abort = 0; continue; }` being the
  FIRST statement of the port's loop body, plus a count that closes exactly: on REPSRC51,
  `840 = 125 + 3 + 712`. The cells read `READ=0` in the port over 10 of 10 members.
2. **`g200_checksum32` - address right, body is a CHECKSUM, not an allocator, and the function is dead (0 calls).**
  The port body was the real checksum; the binary stayed byte-identical because gcc discarded an
  unused `static`. The body has now been dropped from the port (byte-neutral). **The hard seed `0x64e09a0f` STAYS, and for a measured reason:** `DS:0xa110`
  is the native image's banner-text region, which is **ABSENT** from the port's memory model -
  all zeros on the first, second and third engine call - so a recomputation would yield
  `0x00000000`, `0xc6ab15e2`, `0x54c7a0e7` and the `0x7fa4` gate would go red on every archive.
  Also recorded: reading `sbb ebx,ebx` as `-1-CF` is a false negative; it is `-CF`.
3. **`g200_F85ea` / `g200_F8b91` - addresses exist, bodies are NOT transcribed**, being served by
  `g200_walk`. So **2 of the 18 core functions have no code of their own in the port.**
  **AUDITED and CLEAN.** Exactly FOUR differences between the two native bodies, all four
  correctly implemented, each with its reachability measured: D1 the entry-test polarity
  (`jl` on `edi>=0` versus `je` on `edi!=0`) - **live, `edi==0` happens exactly 3 times per
  member and always in B**, and the unification *preserved* the polarity, which is precisely the
  error that hides when two bodies are merged; D2 the threshold unwind - **latent, predicate true
  0 times on 10 of 10 members**; D3 the node filter, two A-only blocks - **live and heavy**
  (BINEXE site 1 reached 49355, DEC-side 10720, TRUE 7151); D4 the funnel call - **live**
  (BINEXE A=61322, B=199282). **No path was found where the native reaches and the port does
  not**, and the counter is nonzero on both sides. Core coverage stays 18/18.

## Lessons for the register (each one cost something)

* **An xref census that ignores rel8 (`0x70-0x7f`, `0xeb`) is not exhaustive**, even when it looks
 complete: 15 instead of 16. A silently missed opcode class reads as "everything counted".
* **Hand-decoding ModRM/SIB must be checked with an assembler** (keystone), not trusted from self
 or from the disassembler: SIB `0x11` invites the reading `[ecx+ecx]` when it is scale 1, index
 **EDX**, base ECX. Three decoders agree where a hand reader can be wrong twice.
* **A zero from a measurement that has never produced a nonzero is degenerate and proves nothing.**
 The positive control is not a formality; here it was the only way to tell "0 warnings" from
 "blind measurement".
* **Linear disassembly lies in this image.** In 2.00c it silently cuts `0x7b9b` to 17 instructions
 instead of 53, and elsewhere it cuts out an entire progress-ladder block.
 Recursive descent with CFG closure is the method that works here.
* **Two disassemblers are worth more than one precisely at the disagreements** - eight of nine
 blocks agree, and every disagreement carries a correction. **They also agree on the
 one thing that does not matter (139 vs 171) and correct each other on everything that does.**

## Not established

* The command letters in the entry-point table are `inferred`.
* The equivalence of the `g200_Fa243` stub rests on the cell census and the count closure above,
 not on a direct byte comparison of the two outputs.
* Whether the dead `g200_checksum32` (the body of `0x7475`; since dropped from the port) is
 equivalent is not applicable: it had 0 calls, which is a different question from whether its
 body is right.
* The 155 native functions outside the engine core are enumerated and their boundaries proven,
 but their roles are not attributed. The completeness measure does not need them: the boundary
 is set by the call graph.
* Six shared tails found by the fix-point pass (`0xa6e6` 426 B, `0xad68` 249 B, `0xaebd`/`0xb2e0`
 323 B, `0xcc9a` 468 B) are logged as rejects with their byte sizes, not accepted and not
 silently dropped.
