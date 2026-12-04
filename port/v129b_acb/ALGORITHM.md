# v129b_acb — algorithm (ACB 1.29b)

Rung **v129b** = **ACB 1.29b** (banner `ACB ver.1.29b (Shareware) … 11.30.1996`),
format code `byte2>>3` in {29,30,31} (±1 window; NORMAL writes 30). Port binary pin `e0d0a6d624061b9b8425f7313451ee10` (size 145 948 B; `./build.sh` checks this anchor).

**Fork parent = `v200c_acb` (2.00c), NOT `v123c_acb` (1.23c).** The engine core is 91.9 %
same-address identical against 2.00c and 3.7 % against 1.23c (`ENGINE_MAP_129b.md`). The tree is v200c's tree under a
**whole-word rename** of the active layer (`g200_ → g129_`, `acb200_ → acb129_`,
`acb_seed_200_ → acb_seed_129_`, proven byte-identical by
the naming byte-identity check) plus exactly the measured deltas below.

Sources: `acb.c` header block (E1–E5, D2–D6), `ENGINE_MAP_129b.md`.

---

## Pipeline (layering p01..p10)

```mermaid
flowchart TD
  A["argv: acb &lt;key&gt; &lt;archive&gt; &lt;file|dir&gt;"] --> PK["acb129_parse_key()<br/>b[f][N]|B|u|U|r[PSW]|l[PSW]|p/c/d[PSW]"]
  PK --> DISP{"dispatch"}
  DISP -->|"b / bf / bN"| CB["cmd_b NORMAL depth 55"]
  DISP -->|"B"| CBF["cmd_b FAST depth 31"]
  DISP -->|"u / U"| CBU["cmd_b MAX depth 95"]
  DISP -->|"r"| CR["cmd_r()"]
  DISP -->|"l"| CL["cmd_l()"]
  DISP -->|"p / c / d"| STUB["acb_ep_branches / acb129_cmd_p: declared not-done"]

  CB --> E1["E1: fmt = FAST?29 : MAX?31 : 30  (1.29b's OWN numbering)<br/>arch[2] = fmt&lt;&lt;3 = 0xE8 / 0xF0 / 0xF8"]
  CBF --> E1
  CBU --> E1
  E1 --> CAT["catalog 0x00 name 0x00 size:LE24 P:LE32 (cat_len = len+9)"]
  CAT --> HDR["header b1 = 0x80; b2 = fmt&lt;&lt;3"]
  HDR --> GSEL["acb129_gate_set(fmt, depth): publish A_FMT + A_DEPTH"]
  GSEL --> ENC["acb129_core_encode_stream_at -&gt; g129_engine_session (R1)"]

  CL --> GATE
  CR --> GATE["E2 gate: accept iff (byte2&gt;&gt;3) in {29,30,31};<br/>else 'For decompressing use ACB 1.%02d.' (the ARCHIVE's own number) + 'Process aborted'"]
  GATE -->|"ok, r"| RDEC["TWO decode calls, ONE shared cursor + restore mtime"]
  RDEC --> WROUT["write member + mtime"]

  ENC --> ENG
  RDEC --> ENG
  subgraph STACK["ac_port.c layering"]
    direction TB
    L1["p01..p06 : 1.13b g113_* (REFERENCE)"]
    L2["p07..p08 : 1.17a g117_* (REFERENCE)"]
    L3["p09 : 1.23c g123_* (REFERENCE)"]
    L4["p10 : 1.29b g129_* + acb129_core_* (ACTIVE)<br/>= the 2.00c tree renamed + engine deltas D2-D6"]
    L1 -. shared arena/accessors/I-O pair .-> L2 -.-> L3 -.-> L4
  end
  ENG --- STACK
  subgraph ENG["g129_engine_session (R1) -> main_loop (R2)"]
    WP["walk_prep (R14): sign(last-symbol cell) -&gt; A/B<br/>A/B = g129_walk(root, entry_ge0, has_unwind, dec_side)"]
    WP --> BRA["A: collect rows; the dec_side arm applies g129_walk_filter"]
    WP --> BRB["B: plain rows (no extra lane filter)"]
    BRA --> CX["g129_ctx_encode_decode (R3) -&gt; g129_range_step (R5)"]
    BRB --> CX
    CX -->|sym &gt;= 0| MS["g129_copy_match_run (R21); measure inlined at 1.29b/2.00c"]
    CX -->|sym &lt; 0| PS["g129_process_symbol (R4): TPC byte model + EWMA<br/>D4 model weight step 0x13 (2.00c: 0x10); D3 LCP slot step 3 (2.00c: 5)"]
    MS --> TRIE["insert_trie_node / trie_insert_range / trie_rebuild_from_bitmap"]
    PS --> TRIE
    TRIE --> CHUNK["code_chunk_transfer (R7) + g129_range_renormalize (R6)"]
    CHUNK --> WP
  end
  ENG --> FLUSH["final flush + stream_write (R36)"]
```

## Container deltas E1–E5 (measured from the 1.29b native captures)

| id | 1.29b fact |
|---|---|
| **E1** | three formats **renumbered** `29/30/31` (not 2.00c's `0/1/2`); header byte2 `0xE8/0xF0/0xF8`; all 11 corpus archives are `XX 80 F0` (code 30 for marketing 1.29 — era rule: code = minor + 1) |
| **E2** | gate accepts `{29,30,31}`; every other value prints `For decompressing use ACB 1.%02d.` with the **archive's own** format number. The real 1.23c (24) and 2.00c (1) `ABN.ACB` are **both rejected here** — no byte oracle exists between this rung and either neighbour |
| **E3** | banner `ACB ver.1.29b (Shareware) Copyright(C) 1994-96 George Buyanovsky 11.30.1996`; the usage spells the mode **TAUGHT CHANNEL** (twice) |
| **E4** | `Associative Coder **by** Buyanovsky` (2.00c uses "of Buyanovsky") |
| **E5** | HELP tail `Search on: acb_129b.zip` + the two-address e-mail line |

## Engine deltas D2–D6 (the whole 129b-vs-200c diff, no unexplained byte)

| id | 1.29b | 2.00c |
|---|---|---|
| **D2** | session-integrity magic on `A_WINDOW` = `1654270954` | `1692441103` (byte-inert; carried for completeness) |
| **D3** | LCP slot weight step = **3** (six sites) | 5 |
| **D4** | model weight step = **0x13** (six sites) | 0x10 |
| **D5** | `process_symbol` degenerate arm zeroes `A_TOTAL` then `A_M2` unconditionally | zeroes `A_M2` then, gated on `A_DERIVED_LIMIT <= 4`, seeds the `A_THRESHOLD_C/B/A` triple with 4096/8192/16384 |
| **D6** | the `A_CLOCK == 0`, `oldsym < 0` arm returns the sift-down final node pointer (`lo-8`), minus `0x20` | merges the epilogue and returns `coder_ret` |

(D1 is a behavioural no-op at this rung; D7 is a `call rel32` invisible in C.)

## Honest state

* Gates: the 1.29b gate **TOTAL 66/0** (ENC 11/11, DEC 11/11,
  LIST 11/11, CONS-FORMAT 11/11, CONS-VALUE 11/11, CONSPROG 7/7 + 4 NO-LADDER,
  CONS-FORMAT-DEC 11/11); the 1.29b multi-argv gate **22/0**; negative controls
  **FIRED=6 DID-NOT-FIRE=0**.
* **Deliberately NOT asserted** (no port expectation exists, so none is met):
  `byte_F3 r` — the native restores the first record with **corrupt content and then
  dies in a DPMI page fault** (abs `6100008E`, err 4); `byte_F8 r` — the native
  **HUNG** (420 s). The accept-cell `l`-bodies are also not
  asserted (wrong-depth decode of a NORMAL payload = deterministic native garbage;
  **the banner is the assertion**).
* This rung carries **no FAST/MAX (ENCX/DECX) or `LIST-N2` cell** of the 2.00c
  gate, so none runs here.
* This rung **does** carry the bit-7 (context) read-side refusal
  (`grep -c needs_context` = 6).
* No byte oracle between 1.29b and 1.23c/2.00c: **this rung's own captures are the
  only gate** (E2).
