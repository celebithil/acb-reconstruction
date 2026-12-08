# The naming canon of the ACB engine ports

The ports are meant to read as a description of the engine, not as a
transliteration of addresses. Every entity of the engine - function, global,
field - is named after the **role** it plays; the native address (and the
original's own name, where it has one) stays in the trailing comment and is
the key back to the flat image and to a disassembler.

The dictionary below fixes one word per role across the whole ladder. A name
is introduced once and reused unchanged on every rung that has the role, so a
reader who learns `funnel` or `tpc_ring` at 1.01a reads the 2.00c source with
the same vocabulary. §3 fixes the annotation forms these names are written in.

The measured role ladder (R1-R45, one number per role) is
[`ROLES_ENGINE.md`](ROLES_ENGINE.md); this document is the dictionary and the
style, that one is the numbering.

---

## 1. Rules

1. **Name = role, not a retelling of the address.** The native address (and
   the native/AC.C name, if there is one) goes in the trailing comment:
   `static u32 text_bits_total; /* 0xe890, native AC.C: none */`.
2. **The original's own name stays in the comment** next to the address. It is
   the key to the 1994 listing and to the articles that quote it, and it is
   not rewritten.
3. **No abbreviations.** Expand: `SC ring` -> `tpc_ring_*`,
   `WLK` -> `walker`, `CAT` -> `catalogue`, `ENC` -> `encode`.
   Deliberate exceptions:
   - `ctx` - **kept**: a project-wide term already used by the native legends
     (`port/v113b_acb/ac_port.c`, `port/v200c_acb/ac_port.c`): "ctx walker
     A/B", "ctx count".
   - `lcp` - kept (lowercase; the expanded `longest_common_prefix` is
     redundant next to the model's own "LCP symbol coder").
   - `TPC`, `TPL`, `I_TPC`, `I_TPL`, `SC`, `SL`, `STC`, `STL`, `SmC`, `SmL` -
     the genuine identifiers of the AC.C listing, kept as they are.
4. **Version as a suffix, in a comment, not in the name.** The intra-file
   1.01a/1.02c differences and the rung twins (`acb113_core_*`,
   `acb_seed_117.h`) are the only places where a version may appear.
5. **ASCII in all `.c`/`.h`.** Cyrillic - only in `.md`.
6. **A rename must leave the compiled code identical.** All entities are
   `static`, there is no debug information, comments do not compile: after
   `make -B` and removal of the symbol tables the image must match **byte for
   byte**. The md5 of an **unstripped** binary changes on every rename (the
   names live in `.strtab`, and `.note.gnu.build-id` changes behind them), so
   the stripped comparison is the criterion, never the md5.
7. **Do not name what has no documented role.** Leave the `(unlisted)` form
   and the `/* TODO(naming): role unknown, do not guess */` marker; never
   guess.

---

## 2. Canonical engine roles (project-wide dictionary 1.01a - 2.00c)

Roles that occur on every rung. A name is introduced once here and reused on every rung
that has the role, **unchanged**.

### 2.1 Tables and rings

| role | name | where |
|---|---|---|
| literal-byte coder weight table | `TPC` + `tpc_total_weight` | v101a/v102c `ac_port.c`, v0 `AC.C InitTabAH(&SC,...,SmC,StepC)` |
| match-length coder weight table | `TPL` + `tpl_total_weight` | same place, `InitTabAH(&SL,...,SmL,StepL)` |
| table C step-adjust ring | `SC` / `tpc_ring_{max,count,buf_ptr}` | capacity 2048 = `STC` |
| table L step-adjust ring | `SL` / `tpl_ring_{max,count,buf_ptr}` | capacity 1024 = `STL` |
| TPL initial weights | `initial_tpl_weights` (v101a/v102c); the first six entries of `G108_TPL_INIT` (v108b) | `{270,33,11,3,2,1}`, the last = `VT`=270 |

### 2.2 Window, trie, funnel

| role | name | note |
|---|---|---|
| bit position of the trie walk | `trie_walk_bitpos` | |
| row weight quantisation shift | `trie_walk_shift` | |
| trie walk depth | `trie_walk_depth` | `-1` = "depth broke", unwind |
| funnel depth threshold | `funnel_depth_threshold` | the "funnel depth" of the «Monitor» 8/94 article |
| number of filled context rows | `context_row_count` | maximum 0x34 = 52 |
| weight passed to the subtree collector | `collect_weight` | funnel slot, `count` field |
| window symbol write position | `window_write_pos` | |
| end of the encodable window | `window_end` | |
| full window bit budget | `text_bits_total` | |
| number of text bits already coded | `text_bits_processed` | /8 = bytes read |
| number of code bits already emitted | `code_bits_written` | |
| trie node counter | `trie_node_count` | also the marker of the first R-path call |

### 2.3 Arithmetic coder

| role | name | native |
|---|---|---|
| interval low bound | `range_lo` | `Bp.L` (AC.C `WriteEnd`/`EncodePred`) |
| interval high bound | `range_hi` | `Bp.H` |
| window shift counter | `range_sbt` | `SubBit` |
| sliding window of input bits | `range_coder_value` | `V` (0xea54) |
| renormalisation (**function**, not a global) | `range_renormalize` | AC.C `WriteEnd`; p10 "renormalise". The role is R6 in [`docs/ROLES_ENGINE.md`](ROLES_ENGINE.md) and in §2.5 below - it is listed here only next to the coder state it touches; **do not file it under `/* global: */` (§3.1 form 3)** |
| encode scale | `range_mul_div` | copy of `DVC` |
| decode scale | `range_mul_div_cf` | copy of `DVD` |
| coder step (**function**, not a global) | `code_chunk_transfer` | 0x0414e; the role and its ladder are in [`docs/ROLES_ENGINE.md`](ROLES_ENGINE.md) **R7** and in §2.5 - **not a `/* global: */` entry** |
| mode | `mode_encode` | 0x14ae8; 1.01a/1.02c only, R-number not assigned (a named role without a number, §3.1) |

### 2.4 Model: EWMA and CRC guards

| role | name | note |
|---|---|---|
| EWMA of the byte-symbol price | `byte_code_cost_ema` | alpha 1/1024, init 0x2000 |
| EWMA of the length-symbol price | `lcp_code_cost_ema` | alpha 1/512, init 0x1000 |
| CRC of the EXE code itself | `executable_code_crc` | poly 0x10801021, compared against 0x3EA0722B |
| successful-comparison latch | `crc_guard_latch` | 0x14E0260E; **1.01a only** |
| progress print flag | `print_progress_enabled` | 0x878c |

### 2.5 Core functions (names common to all rungs)

Address column: `1.01a` = `port/v101a_acb` (and `v0_ac` where the role is
homologous), then 1.13b / 1.17a / 1.23c / 1.29b / 2.00c. Only the address is
listed here; the R-number of each role is in [`docs/ROLES_ENGINE.md`](ROLES_ENGINE.md). A rung
that is not named in a row has the role inlined, unrolled or absent there.
The 1.29b engine reuses the 2.00c layout at the same addresses (the engine
zone `0x8459..0x9e8a`); its measured entries are in
`port/v129b_acb/ENGINE_MAP_129b.tsv`.

| role | name | native addresses per rung |
|---|---|---|
| coder reset (unrolled into the session prologue on 1.13b+) | `coder_init` | **1.01a only 0x4318** |
| engine session: config, window fill, loop, tail reset | **`engine_session`** | 1.13b 0x7ed3 / 1.17a 0x80b0 / 1.23c 0x8252 / 1.29b 0x7c67 / 2.00c 0x7c67 |
| walk loop: `walk_prep` -> length/literal -> trie insert -> chunk tail | `main_loop` | 1.01a 0x47f8 / 1.13b 0x8643 / 1.17a 0x8846 / 1.23c 0x8d38 / 1.29b 0x88cc / 2.00c 0x88cc |
| context row collection, branch "symbol >= 0" (**with dedup** of the window byte) | `collect_context_rows` | 1.01a 0x049d9 / 1.13b 0x882f / 1.17a 0x8a70 / 1.23c 0x8ab2 / 1.29b 0x85ea / 2.00c 0x85ea |
| the same collection, branch "symbol < 0" (**without dedup**) | **`collect_context_rows_enc`** | 1.13b 0x8acb / 1.17a 0x8d10 / 1.23c 0x9217 / 1.29b 0x8b91 / 2.00c 0x8b91 |
| subtree collection wrapper - **R-number not assigned** | `collect_subtree_rows` | 1.01a 0x0499b |
| in-order DFS of the funnel, branch "with dedup" | `collect_leaf_rows` | 1.01a 0x055d8 / 1.13b 0x99fc / 1.17a 0x9d70 / 1.23c 0xa319 / 1.29b 0xa019 / 2.00c 0xa039 |
| the same DFS, branch "without dedup" | **`collect_leaf_rows_enc`** | 1.13b 0x9868 / 1.17a 0x9be8 / 1.23c 0xa198 / 1.29b 0x9e98 / 2.00c 0x9eb8 |
| funnel row emission, branch "with dedup" | **`emit_funnel_slot_dec`** | 1.13b-2.00c, split out of the DFS block by the port; no separate native entry |
| funnel row emission, branch "without dedup" | **`emit_funnel_slot_enc`** | 1.13b-2.00c, split out of the DFS block by the port; no separate native entry |
| walk preparation | `walk_prep` | 1.01a 0x04939 / 1.13b 0x8769 |
| frame save for the unwinder | **`walk_frame_save`** | 1.13b 0x9cc4 / 1.17a 0x9fb4 / 1.23c 0xa523 / 2.00c 0xa243 |
| walk/DFS unwinder | **`walk_unwind`** | 1.13b 0x99de / 1.17a `g117_F99de` (address token 0x99de is a **phantom** - §2.6; the native unwinder is the 0x9d60 tail of the abort block) / 1.23c 0xa30a / 2.00c 0xa02a |
| abort entry: clamp the counter, raise the flag | **`walk_abort_clamp`** | 1.13b 0x99d4 / 1.17a 0x9d54 / 1.23c - / 2.00c - |
| match-length coding/decoding (funnel ->transient -> LCP -> rollback) | `ctx_encode_decode` | 1.01a 0x04c28 / 1.13b 0x8d3a / 1.17a 0x8f94 / 1.23c 0x9481 / 1.29b 0x8e58 / 2.00c 0x8e58 |
| match-length measurement | `measure_match_run` | 0x04eea / 1.13b 0x9057 / 1.17a 0x9331 / 1.23c 0x987f |
| restored-run copying | `copy_match_run` | 0x04f4c / 1.13b 0x9094 / 1.17a 0x936e / 1.23c 0x98bc |
| table step of the coder | `range_step` | 0x0501c / 1.13b 0x911d (5-arg) / 1.17a 0x93f7 (4-arg) / 1.23c 0x98fe / 1.29b 0x93fc / 2.00c 0x93fc |
| symbol step with the byte model | `process_symbol` | 0x051a9 / 1.13b 0x936e / 1.17a 0x969f / 1.23c 0x9ba6 / 1.29b 0x96c8 / 2.00c 0x96c8 |
| TPC weight adjustment (with list resorting) | `tpc_adjust` | 0x05438 / 1.13b 0x9786 / 1.17a 0x9b00 / 2.00c `g200_sift_up` + `g200_sift_down` (R26) |
| TPC weight adjustment (without resorting) | **`tpc_adjust_unsorted`** | 1.13b 0x973d / 1.17a 0x9ab3 |
| TPL weight adjustment | `tpl_adjust` | 0x04fad / 1.13b 0x90d6 / 1.17a 0x93b0 / 1.23c 0x87ff / 1.29b 0x82b8 / 2.00c 0x82b8 |
| trie node insert at one position | `insert_trie_node` | 0x034a6 / 1.13b 0x845c / 1.17a 0x8643 |
| insert over a position range (match extender) | **`trie_insert_range`** | 1.13b 0x84ec / 1.17a 0x86d3 / 1.23c 0x895e / 1.29b 0x8459 / 2.00c 0x8459 |
| trie rebuild from the bitmap (once per session) | `trie_rebuild_from_bitmap` | 0x0428d / 1.13b 0x7d9e / 1.17a 0x7f7b / 1.23c 0x8848 / 1.29b 0x8300 / 2.00c 0x8300 |
| ring step - R-number not assigned | `ring_push` | 1.01a 0x04fe8 (see the address note below) |
| renormalisation | `range_renormalize` | 1.01a 0x041bd / 1.13b 0x7cd2 / 1.17a 0x7eaf / 1.23c 0x8186 / 1.29b 0x7b9b / 2.00c 0x7b9b |
| code chunk transfer | `code_chunk_transfer` | 1.01a 0x0414e / 1.13b 0x7c63 / 1.17a 0x7e40 / 1.23c 0x8117 / 1.29b 0x7b2c / 2.00c 0x7b2c |
| byte fill (`memset`) | **`memset_bytes`** | 1.13b **0xbe70** / 1.17a, 1.23c unrolled / 1.29b 0xc3c4 / 2.00c `g200_fill_ff` (0xc3e4) |
| window rebuild between chunks - R-number not assigned | `chunk_rebuild` | 0x2570 |
| tail bounds of the last chunk - R-number not assigned | `chunk_window_tail` | 0x25e9 |

### 2.6 Addresses inside names

**An address in a name is a hypothesis, not a fact.** It holds only if the
address is a parse boundary in **its own** rung and a branch target at the
same time; one test is not enough, because a linear-sweep boundary is
displaced after data blocks, while a random branch target can land inside a
function.

Three measured consequences:

* `g113_FBe70` is a token typo, not a bad address: 0xbe70 is
  `55 8b ec 57 66 8c d8 ...` (`push ebp`), the 23 instructions that follow
  match the comment in `port/v113b_acb/ac_port.c`, and three `call 0xbe70`
  sites make it a branch target. The role is `memset_bytes`; the address is
  written `0xbe70`.
* `g117_F99de` is a **phantom**: 0x99de is the second byte of the `shr
  $0x9,%ecx` instruction at 0x99dd, not a branch target, and no port calls
  it. There is no 1.17a instance of R16; the 1.17a unwinder is the `0x9d60`
  tail of the R18 block.
* 17 of the 28 `g117_*` names carry a **1.13b** address rather than a 1.17a
  one (16 another rung's address, 1 the phantom above). Names are homologous
  **by role**, not by address: the trailing comment always carries the own
  rung's address.

The `gNNN_F<hex>` form survives only in comments that quote a native token;
it is not a naming form to be reused.

---

## 3. The role annotations

Every transcribed function carries a header comment stating its role. The
header is the only place where the dictionary name is applied; it does not
re-state the rung (the file header does that) and it never argues a verdict.

### 3.1 The three forms

```
/* role: <name> (R<n>) - <one-line purpose> */
   Function whose role IS in the dictionary (§2.5; R ladder in
   docs/ROLES_ENGINE.md). The <name> MUST be copied character-for-character
   from the dictionary and the R-number is the dictionary's. Never invent
   either.

/* role: (unlisted) <qualifier> - <one-line purpose> */
   Function with NO dictionary role. <qualifier> is a free noun naming what
   kind of thing it is (UI, public API, init, bit helper, ...). This is the
   ONLY approved way to say "no role known".

/* global: <name> (<section>) - <one-line purpose> */
   File-scope data, same discipline: the dictionary name plus the section of
   §2 it comes from.
```

A header may run to a second block: the `* interface:` lines that name
parameters and return values. The purpose clause is the **first** line - one
line, English, starting with a lower-case verb (`copy`, `set`, `walk`, `clamp`,
`emit`), no trailing period.

- ASCII only; one space around the `-` separator; no em-dash, no `->`, no `§`,
  no Cyrillic.
- The `*_enc` / `*_dec` suffixes in §2.5 are ladder labels, **not**
  directions: the two roles they name are "with dedup" and "without dedup".
  A header over those functions says so and does not read the suffix as a
  verdict.
- A header may not guess a role (no dictionary entry => `(unlisted)`), may
  not restate a version, and may not be the only place a name is written: a
  name that appears in a header and nowhere in §2.5 is a finding, not a
  definition.
- The only deferred-name marker is `/* TODO(naming): role unknown, do not
  guess */`. It is a comment of its own, above or below the header, never
  appended to a `/* role: */` line: a header states what a function does, the
  marker states what is still owed about its name.

### 3.2 Identifier forms

| kind | form | note |
|---|---|---|
| port-local function / global / local | `snake_case` | ASCII, no CamelCase, no digits except where the native geometry has them |
| dictionary role in the code | exactly the §2.5 spelling | plus `(R<n>)` in the header (§3.1) |
| address-derived function, not yet named | `g<NNN>_F<offset>` | `NNN` = rung family `113/117/123/200`, `offset` = lowercase hex of the flat-image offset |
| rung twin of a role | `acb<NNN>_core_*` / `acb_seed_<NNN>.h` | the rung number is the only place a version may appear in a name (§1.4) |
| accessor to a byte field | `get_*` / `set_*`, or the field name itself | `g113_m32` -> `get_pred_table`; no bare `m32`, `m8w` |
| one-bit helper | `bit_test`, `bit_test_and_toggle`, `bit_scan_reverse`, `rotate_left_carry` | no bare `bt`, `btc`, `bsr`, `rcl` - §1.3 forbids bare mnemonics |
