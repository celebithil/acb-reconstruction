# docs/ALGORITHM.md — the ACB algorithm at every rung of the ladder

> **Scope.** This is the visitor-facing description of the ACB algorithm
> across the version ladder. Every fact is either measured on a native binary
> of the ladder or derived and marked **[INFERRED]**; terms that measurement
> disproved are not used. The companion documents are the specification of the
> ladder and formats ([`SPEC.md`](SPEC.md)), the naming canon
> ([`NAMING.md`](NAMING.md)) and the role ladder
> ([`ROLES_ENGINE.md`](ROLES_ENGINE.md)); the verification rules are in
> [`CONTRIBUTING.md`](../CONTRIBUTING.md).

---

## 1. What ACB is, and the ladder of its versions

**ACB** (Associative CB — associative coding, Buyanovsky) is a DOS shareware
archiver by **George Buyanovsky**, built around an *associative / context*
compression algorithm instead of the LZ77 dictionary. The author published the
algorithm in the magazine **«Monitor» 8/94** (pp. 10–19) and released the program
as `ACB.EXE` from 1995 to 1997 [materials/docs/monitor94/]. The shareware banner
carries `Copyright (c) 1994-96 George Buyanovsky` .

The version ladder (banner copyright dates, format gate codes, and binary
fingerprints are published in [`SPEC.md`](SPEC.md)):

| rung | version | banner © (mm.dd.yyyy, as printed) | format `byte2>>3` | catalog | code size (ABN) | notes |
|---|---|---|---|---|---|---|
| 0 | **AC.C** (article code; "0.90" is this project's tag for it) | 08.08.1994 | — | — | — | the 1994 article listing. The source carries **no version number** - only the date `08.08.1994` in the author line. Basis of the `port/v0_ac` port; byte-equal copies are tracked at `materials/src/AC.C` and `materials/v0_symc/AC.C` |
| 1 | **1.01a** | 3.09.1995 | 1 | 12 B | 63 B | first archive format |
| 2 | **1.02c** | 4.12.1995 | 2 | 12 B | 63 B | mtime **not** in the stream |
| 3 | **1.08b** | 6.30.1995 | 8 | 16 B (date+time) | 61 B | the catalog gains date+time; `archive"context` syntax; a strict `{8}` format gate |
| 4 | **1.13b** | 8.22.1995 | 13 | 16 B | 56 B | DOS/32A extender; contextual p/c/d models ("Taught Channel") |
| 5 | **1.17a** | 02.15.1996 | 18 | 16 B | 56 B | format runs ahead of the marketing number |
| 6 | **1.23c** | 06.23.1996 | 24 | 16 B | 57 B | same phenomenon (24 != 23); the container gains the stamp and boundary checks |
| 7 | **1.29b** | 11.30.1996 | 30 | 16 B | 57 B | fork parent is 2.00c, not 1.23c; the format gate widens to the window `{29,30,31}`; the container tail is 92140 B with 15 fields |
| 8 | **2.00c** | 04.25.1997 | 1 (NORMAL) | 16 B | 57 B | the format counter **resets** to 1; FAST/MAX write 0/2 |

The algorithm core (associative coding + arithmetic coder) is the same family at
every rung; what changes between rungs is the *context model* (trie/funnel
geometry, weight tables, update rules) and the *container* (catalog, stamp,
version gate). The rung boundaries are measured facts: the coder model changed
at **every** boundary - the ABN code size runs 63 -> 63 -> 61 -> 56 -> 56 -> 57
-> 57 -> 57, and between 1.13b and 1.17a, where the size stays 56, the two
streams already diverge from the fifth byte.

---

## 2. The algorithm core

### 2.1 The article's model (rung 0, «Monitor» 8/94)

The stream is a *frame* of length N; the encoder moves **right-to-left** (from
the past toward the future). For position i the **pre-history** is the bits to
the right of xi (already coded) and the **post-history** is the bits to the left
(the future, known from what has been processed) [materials/docs/monitor94/].

All frame positions are held as pointers; the pointer vector is **sorted
lexicographically by the pre-history strings** (ascending). This is the BWT-like
idea: strings with equal pre-histories become neighbours in the sorted order
[materials/docs/31762104215700.txt].

For the current string the encoder finds its place in the sorted vector; the
**associative set Mp** is the group of neighbouring strings that match the
current string in at least K bits (|Mp| ≪ |Lp|); each element of Mp is weighted
by its match length with the current string; then Mp is **sorted by the
post-history strings** (the future) [materials/docs/31762104215700.txt; materials/docs/monitor94/].

The coded triple (the "code of the packed string") — see
[materials/docs/31762104215700.txt; materials/docs/monitor94/] — is:

1. **L — the position** (in the analogy funnel) of the string with maximum
   match, encoded as an effective prefix/arithmetic code; the probability
   equivalent is the match length without the stochastic component S (a
   logarithmic function of the funnel size);
2. **B — the lexicographic-order bit** ("difference bit"): between which two
   neighbouring funnel strings the current string fell;
3. **K — the "stretch" length**: the number of equal bits (zeros or ones,
   depending on the neighbour's order) in the common part before the difference
   bit, adaptively coded.

Special cases (from the article): if the pre-history funnel depth < S, the next
(left) bit is written literally; if the post-history funnel is empty, code
position 0 and the next bit. The "stretch" operation reconstructs the current
string from a funnel neighbour: copy the common part up to the n-th zero (if the
neighbour is lexicographically smaller) or the n-th one (if larger), then write
the difference bit [materials/docs/monitor94/].

Charles Bloom's analysis (2008): LZ77 is redundant because {offset, length} are
strongly correlated — if only the offset is transmitted, the decoder knows the
encoder chose the longest match, so the length can almost be derived; ordering
offsets by plausibility (context-match length first, then recency) and coding
the *index* in that list instead of the raw offset is exactly ACB. ACB is the
limit of dictionary LZ; its drawback is that turning correlation knowledge into
an index with a small mean loses local information a context model could have
used, and it is slower and compresses worse than PPM [materials/docs/31762104215700.txt].

### 2.2 The implemented model (the production rungs)

The production `ACB.EXE` implements the article's idea with binary tries,
funnels and an adaptive arithmetic coder. The port names for every role below
are the canonical roles of [`ROLES_ENGINE.md`](ROLES_ENGINE.md)
(45 roles, R1-R45) across the eight production rungs: 1.01a, 1.02c, 1.08b,
1.13b, 1.17a, 1.23c, 1.29b and 2.00c.

**Context structure — trie and funnel.** The sorted-pointer vector of the
article is realized as a **binary trie** over the pre-history (in 2.00c: a
node arena whose children are `node` and `node ^ 4` — the sibling is reached by
XOR-ing 4 into a 4-aligned node pointer [`port/v200c_acb/ac_port.c`]). The
"analogy funnel" (Mp) is a linear array of slots `{count, pos}` (in 1.13b at
`[0x18f44..]`, funnel width `Wight = 2048`) [AC.C constants]. The
funnel is filled by **walkers** (see §2.4) and drained by an **in-order DFS**
that collects the leaf rows with their weights.

**Weight tables.** Two adaptive probability tables feed the arithmetic coder:
`TPL` — weights of match-length symbols (initial ladder `{270,33,11,3,2,1}`, the
last = `VT = 270`), and `TPC` — weights of literal bytes (256 symbols) [`NAMING.md`
§2.1; materials/docs/monitor94/, constants table]. Both are maintained by
`tpc_adjust` / `tpl_adjust` (weight step + ring of recent adjustments, rings
`SC`/`SL` with capacities `STC = 2048` / `STL = 1024`) and by the byte-model
maintenance in `process_symbol` (EWMA code costs, threshold scale ladder)
[AC.C; NAMING §2.1, §2.4].

**Arithmetic coder.** The coder is a binary range/arithmetic coder over the two
tables: `range_step` (the per-symbol step over a table, 5-arg in 1.13b, 4-arg in
1.17a+), `range_renormalize` (shift out the common top bits, emit carry),
`range_mul_div` / `range_mul_div_cf` (the encode/decode scale `(range+1)*val/total`
and its inverse — verbatim copies of the asm helpers `DVC`/`DVD` of the 1994
code) [`NAMING.md` §2.3; AC.C]. The bit cursor moves in 64-Kbit chunks;
`code_chunk_transfer` carries the cursor across the 0x10000-bit chunk edge
[`ROLES_ENGINE.md` R7].

**MaxStrNodes / node budget.** The original frame constant is `LSDEF32 =
262144` ("Size of the frame of associative coding 1024 … 262144") — the maximum
number of strings (trie nodes) the associative frame holds [AC.C; the
name `MaxBranchLen` was a guess, the documented role is
`default_frame_size`]. In 2.00c the analogous limit is the **depth cell
`A_DEPTH` = `0xd4b0`** (values 31/55/95 for FAST/NORMAL/MAX) which bounds the
walker's lane count and is read by the walkers as a loop bound [`port/v123c_acb/README.md`](../port/v123c_acb/README.md);
`port/v200c_acb/ac_port.c`].

**The 1994 implementation constants** (verbatim in the original `AC.C` — the
byte-exact tracked copy is `materials/src/AC.C`, matching
the article's listing 1): `LTC = 256` (first half of ASCII), `MaxLen = 256`
(maximum length of the forecasted string), `Wight = 2048` (maximum width of
the analogy funnel), `StepL = StepC = 10` (quantum of the frequency
distribution of lengths / symbols), `STC = 2048` / `STL = 1024` (frame sizes of
the adaptive coding of symbols / lengths), `VT = 270` (upper boundary of
successful forecasts) [AC.C; materials/docs/monitor94/, constants table]. The weight of
a funnel position is `EVR(l,p)` — a function of match length l and funnel
position p; the final-code weight is `EVRFB(l)` [AC.C]. The frame boundary of
white noise is `SB(Ld) = Log2int(Kc*Ld/500)` with `Kc = 17 + kg` (the
compression level 0…9999, 0 = maximum) [AC.C; materials/docs/monitor94/].

### 2.3 The measured branch selector — "dedup live" vs "plain write"

**This is the measured behaviour.** The main loop dispatches to one of two
walker branches by **the sign of the last-symbol cell** (`0x1ce54` in 1.13b),
**not** by the mode flag:

```
if ((s32)lbyte >= 0) { g113_F882f(...); }   /* walker A */
else                  { g113_F8acb(...); }  /* walker B */
```

(dispatcher `g113_F8769` = `walk_prep`.)

* The cell is `-1` at initialization and immediately after a literal byte;
  otherwise it holds the byte value produced by the match-length coder
  (`measure_match_run` in encode, `copy_match_run` in decode).
* At walker A's entry the cell is a **real byte** (100 % of entries, range
  9..124); at walker B's entry it is **exactly `-1`** (100 %).
* **Both walkers run in both directions.** Measured counters (entries into
  `g113_F8769`): encoding 15 550 → A 4 707 (30.3 %) / B 10 843; decoding
  15 813 → A 4 731 (29.9 %) / B 11 082. The words
  "encode"/"decode" in the old labels are **wrong labels, not roles**; the
  branch is a **data** predicate, identical in both directions.

So the two branches are:

| branch | cell at entry | meaning | role (`ROLES_ENGINE.md`) |
|---|---|---|---|
| **A** | real byte (≥ 0) | "there is a byte to deduplicate" | `collect_context_rows` (R8), `collect_leaf_rows` (R10), `emit_funnel_slot_dec` (R12) |
| **B** | always −1 | "nothing to deduplicate" — plain write | `collect_context_rows_enc` (R9), `collect_leaf_rows_enc` (R11), `emit_funnel_slot_enc` (R13) |

The dedup itself is a **working** mechanism: 52 099 (encode) / 52 163 (decode)
dedup hits of ~292 000 comparisons. The comparison lives in the dedup emit
helper (`g113_emit_funnel_slot_dec`) and inside walker A itself;
the plain branch has **no comparison** — it is a specialized "nothing to
dedup" path, not a direction. In 2.00c the same structure survives as
`g200_walk(root, entry_ge0, has_unwind, dec_side)`: the `dec_side` arm applies
an extra lane filter (`g200_walk_filter`) that the other arm does not
[`port/v200c_acb/ac_port.c`].

A secondary candidate — "one branch walks in reverse order" — was proposed and
**does not exist**: both walkers drain the walk buffer from the end and both
funnels traverse the subtree left-first.

### 2.4 The pass, by roles

A full encode/decode pass through the engine, using the role names of
[`ROLES_ENGINE.md`](ROLES_ENGINE.md) (one role = one word; the address
tokens `g113_*`/`g117_*`/`g123_*`/`g129_*`/`g200_*` are the per-rung identifiers in
`port/v113b_acb` ... `port/v200c_acb`):

| step | role | what happens |
|---|---|---|
| session | `engine_session` (R1) | reads config, fills the window, runs the pass loop, final flush |
| loop | `main_loop` (R2) | per step: `walk_prep` → match-length or literal → trie insert → chunk tail |
| dispatch | `walk_prep` (R14) | sets the dispatcher symbol, counters, shift, depth limit; **chooses branch A/B by the sign of the last-symbol cell** |
| match path | `ctx_encode_decode` (R3) | the match-length symbol coder: funnel scan → transient model → scale-merge into LCP → `range_step` → revert → `tpl_adjust` |
| measure | `measure_match_run` (R20) | compares window vs source, returns LCP length + first differing byte |
| literal path | `process_symbol` (R4) | literal byte via the byte model + funnel maintenance + EWMA updates + threshold scale ladder |
| copy | `copy_match_run` (R21) | copies the restored run into the window (decode) |
| funnel | `collect_context_rows` / `collect_leaf_rows` (R8/R10, branch A) and `*_enc` (R9/R11, branch B) | fill the analogy funnel with context rows (dedup live vs plain) |
| emit | `emit_funnel_slot_dec` / `emit_funnel_slot_enc` (R12/R13) | write one funnel slot (with dedup vs without) |
| unwind | `walk_frame_save` / `walk_unwind` (R15/R16) + `ctx_aborted` (R19) | save/restore the walker frame; abort = clamp counter + raise flag |
| trie | `insert_trie_node` (R22), `trie_insert_range` (R23), `trie_rebuild_from_bitmap` (R24) | insert by one position / by range; rebuild the trie from the bitmap once per session |
| coder | `range_step` (R5), `range_renormalize` (R6), `code_chunk_transfer` (R7), `range_mul_div(_cf)` (R28/R29) | the arithmetic coder subsystem |

The 2.00c dispatcher's per-iteration order is **walk → call pass → model**; the
match-length coder returns a *symbol index* (not a match length), and a zero
return is what makes the dispatcher fall through to the byte model
[`port/v200c_acb/ac_port.c`].

---

## 3. The archive format (synthesis from the gates and legends)

The container is measured by the version gates and catalogues of the ladder
rungs; the authoritative table is [`SPEC.md`](SPEC.md).

**Header.** `[cat_len_lo][cat_len_hi7|0x80][byte2]` [`SPEC.md` §Archive container]. `cat_len` is the decoded
catalog length and it is **15 bits**: `cat_len = (b0 | b1<<8 | b2<<16) & 0x7fff`, i.e. `b0` plus
the low seven bits of `b1` [MEASURED on the 2.00c flat at 0x4338 / 0x6020 (read) and
0x483c/0x4841 (write); oracle `MANY300_native.ACB`, header `ec 93 08` = 5100]. It is `0x0C` for
1.01a/1.02c and `0x10` from 1.08b on (the 4 extra bytes are DOS date+time,
which enter the stream from 1.08b) [`SPEC.md` §Ladder anomalies 3]. Byte 1's bit 7 is a separate, earlier test — the
protection/ACP marker — and bits 0..6 are the rest of the length, so "byte 0 alone" truncates
the catalogue to 8 bits and caps a reader at 15 records [the gate matrix, not shipped, §Native
message templates]. Byte 2 is the **format
identifier** (`byte2>>3`), not the marketing version: 1.17a writes 18 (0x90),
1.23c writes 24 (0xC0), 1.29b writes 30 (0xF0), and 2.00c NORMAL writes **1**
(0x08) - the 2.x line resets the format counter [`SPEC.md` §The format gate]. The decoder
accepts an archive only when `(byte2>>3)` matches its own format; otherwise it
prints `For decompressing use ACB 1.%02d.` with the number taken from the
archive's own field, then `Process aborted`. On 1.13b/1.17a/1.23c the low 3
bits of byte 2 are ignored (0x68...0x6F all decode correctly); 1.29b makes them
non-inert - they feed the 17-bit allocation mask - and 2.00c folds them with
byte 3 into its 19-bit geometry [`SPEC.md` §The format gate;
`port/v129b_acb/ENGINE_MAP_129b.tsv`].

**Catalog.** From 1.08b the record is `\0 name \0 size:3 date:2 time:2`
(`catalog_len = len(name) + 9`); before that, `len(name) + 5` with no date.
The archived **file name** enters the stream (the archive name does not: five
archives with different names give one md5). `Data size` in the log = file size
plus catalog length.

**Input size floor.** Inputs of 256 bytes or less are rejected ("The file(s)
is (are) too small..."); MIN_SIZE = 257 is content-independent.

**Depth trio (2.00c).** The context depth cell `A_DEPTH` = `0xd4b0` takes the
values **31 (FAST, `B`), 55 (NORMAL, `b`), 95 (MAX, `u`)**; it is set by the
decode gate *and* by the encode-side selector before the engine is entered, and
it is read by the walkers as a loop bound — which is what makes FAST/MAX
archives decode differently from NORMAL [`port/v123c_acb/README.md`](../port/v123c_acb/README.md);
`port/v200c_acb/ac_port.c`]. In 1.17a/1.23c the same selector is a 3-branch
gate that also picks a tuning trio per relative position (-1/own/+1)
[`SPEC.md` §The format gate].

**Cells and rings.** The ports expose the emulator's cell map: the arena frames
tile exactly (256-node priority queue + 363-entry eviction ring + 1024-entry
context ring), which pins their roles structurally [`port/v200c_acb/ac_port.c`]. The rings
`SC`/`SL` (capacities 2048/1024) hold recent weight adjustments of the two
probability tables [NAMING §2.1].

---

## 4. What changed between the rungs

The ladder of *measured* changes (facts from the rung READMEs and the port
legends; where the evidence is thin it is marked **[INFERRED]**):

| change | rungs | evidence |
|---|---|---|
| **Container**: catalog 12 B -> 16 B (date+time enters the stream); mtime-pinned determinism becomes mandatory | 1.02c -> 1.08b | [`SPEC.md` §Ladder anomalies 3] |
| **Format gate**: per-rung single accept (`{1}`, `{2}`, the strict `{8}`, `{13}`) -> ±1 tolerance (`{17,18,19}`, `{23,24,25}`, `{29,30,31}`) -> 3-way (`{0,1,2}`) | 1.08b, 1.17a, 1.23c, 1.29b, 2.00c | [`SPEC.md` §The format gate] |
| **Coders**: `range_step` 5-arg (1.13b) -> 4-arg (1.17a+); `process_symbol` grows and its threshold ladder shifts by ±1 through the 1.x line | 1.08b -> 1.17a | [`NAMING.md` §2.5] |
| **Trie/funnel geometry**: `g113_*` (1.13b) -> `g117_*` (1.17a) -> `g123_*` (1.23c) -> `g129_*` (1.29b) -> `g200_*` (2.00c); the arena grows 8 MB -> 16 MB; the copy helpers `measure/copy_match_run` are inlined from 2.00c | all | [`ROLES_ENGINE.md`; port headers] |
| **Container tail**: 21 carried fields and a 22492-B tail (1.23c) -> 15 fields and a 92140-B tail (1.29b, 2.00c); the reader makes 15 `crc70ad` calls instead of 21 | 1.23c -> 1.29b | [`CTX_CONTAINER.md` §7, §8.6] |
| **1.29b is a sibling, not a child, of 1.23c**: its fork parent is 2.00c (91.9 % same-address identity against 2.00c, 3.7 % against 1.23c), so the 1.23c -> 1.29b arrow above is a delta between neighbours, not a parent edge | 1.23c / 1.29b / 2.00c | [`SPEC.md` §Key differences between rungs] |
| **2.00c kernel**: new node-arena allocator (free list per symbol), eviction/slot/context rings tiling the arena, walker lane filter (`g200_walk_filter`), depth cell `0xd4b0`, frame save/restore pair as the unwind mechanism. 1.29b already carries this engine at the 2.00c addresses (`0x8459..0x9e8a`), with the funnel zone shifted by -0x20 | 1.23c -> 1.29b -> 2.00c | [`ROLES_ENGINE.md` R15-R17; `port/v129b_acb/ENGINE_MAP_129b.tsv`] |
| **Fast/MAX modes**: 2.00c writes format 0/2 with depths 31/95; the ports implement NORMAL (55) only | 2.00c | [`SPEC.md` §Ladder anomalies 2] · [`port/v113b_acb/README.md`](../port/v113b_acb/README.md) |

**[INFERRED]** The *model seed/initialisation* changed between 1.13b and 1.17a
at equal code size: the two streams diverge already at the fifth byte
[`SPEC.md` §Ladder anomalies 4]. The 2.00c "call pass" (`g200_F8e58`) grew from
1022 B (1.23c `g123_F9481`) to 1444 B, with measured immediate changes
(`shr 3` -> `shr 4`, `0x100` -> `0xff`, base-offset changes)
[`port/v200c_acb/ac_port.c`]; the exact semantics of that growth are not yet
re-derived.

---

## 5. Verification as the backbone of this description

Every statement above is either a measured fact with a recorded oracle or is
marked [INFERRED]. Each rung's port is compared against its own native binary in
both directions, with negative controls:

| rung | check | verdict | what it compares |
|---|---|---|---|
| 0 | step-0 comparison | **49/0** | port vs the 1994 `AC.C` corpus (base + extended), gcc == clang, round trip, 16-bit model, the RAND failure case |
| 1.01a | protocol gate | **28/28** encode + round trip | byte-exact vs the native 1.01a capture |
| 1.02c | protocol gate | **11/11** | byte-exact vs the native 1.02c capture |
| 1.08b | encode/decode gate | **ENC 11/11, DEC 11/11** | byte-exact vs the single `P0` pin |
| 1.13b | protocol gate + multi | **60/0** (multi: CORE 7/0, DEC 31/0, SIZE 7/0, LIST 7/0) | byte-exact encode, round trip, listing, multi-record catalogues; 5 negative controls fire |
| 1.17a | encode/decode gate + multi | **ENC 22/0, DEC 22/0** (multi 12/12, 4/4, 4/4) | byte-exact encode on two pins, payload md5 + restored mtime; 5 negative controls fire |
| 1.23c | encode/decode gate + multi | **ENC 22/0, DEC 22/0** (multi 25/25 INTEG, CORE 7/0, DEC 18/0, SIZE 7/0, LIST 7/0) | same shape; 4+6 negative controls fire |
| 1.29b | rung gate + gate-of-gates + context gates | **TOTAL 66/0**, **GATE 22/0**, **CTX-129B 26/0**, volume-read **15/0** | byte-exact encode/decode, the gate cells, the context container (reader, tag, priming, renewal, carry), the middle-volume read hole |
| 2.00c | version-gate sweep + depth cell + byte/console gate | **19/19**, **25/25**, **TOTAL 90/0** (71 byte + 19 console cells) | accept `{0,1,2}`, the depth cell `0xd4b0` as a *state* gate, the byte and console layers |

The 2.00c row covers the whole format family: the version gate accepts
`{0,1,2}`, the depth cell selects FAST/NORMAL/MAX, and the console layer prints
the rung's own banner. The gates are the reason the descriptions above are
statements about the original and not about a reconstruction.

---

## 6. Open questions - what is not yet named

1. **The 2.00c "call pass" `g200_F8e58`** grew from 1022 B to 1444 B with the
   immediate changes listed in §4; the exact semantics of that growth are
   measured but not yet re-derived.
2. **FAST/MAX are not ported**: the 1.17a/1.23c FAST/MAX context depths were
   never measured, and the ports implement the NORMAL depth only.
3. **The `A_GEOM 0x164c8` cell** (2.00c) has no established role; it is used as
   a byte and as a 32-bit read in the model.
4. **A 2.00c weight wrap**: the symbol coder's renormalisation loop (`0x9688`)
   is faithful to the native, but a weight that arrives as `0xFFFFC004` makes
   it run away; the source is localised to the weight subtraction at `0x9211`
   or to `g200_q`, and the cause is not measured.
5. **No per-symbol trace exists for the 2.00c native**, so no
   first-diverging-symbol verdict is claimed for that rung.
