# v117a_acb — algorithm (ACB 1.17a)

Rung **v117a** = **ACB 1.17a** (banner `02.15.1996`), format code `byte2>>3` in
{17,18,19} (±1 window), catalog record 16 B (`len(name)+9`, packed stamp — the same
*length* as 1.13b). Parent: `v113b_acb` (1.13b). Port binary pin `e8e186db3249cb1059e612a2425a62cb` (size 98 712 B; `./build.sh` checks this anchor).

This is a **layered/twin folder**: `ac_port.c` = the 1.13b engine (`p01..p06`,
`g113_*`) **plus** the appended 1.17a engine twin (`p07..p08`, `g117_*`,
`acb117_core_*`). `acb.c` calls the `acb117_core_*` exports only — the 1.13b engine
stays in the file as the version-ladder reference. Interior codec deltas vs 1.13b:
the **LCP weight step is 3** (not 2.00c's 5 — a later rung), `range_step` becomes
4-arg, and the tuning trio is selected by the gate.

Sources: `acb.c`, `ac_port.c`, and the rung's engine map
[`ENGINE_MAP_117a.md`](ENGINE_MAP_117a.md) — the native-to-port correspondence
table with its provenance and measurement method.

---

## Pipeline (with the twin stacking shown)

```mermaid
flowchart TD
  A["argv: acb &lt;key&gt; &lt;archive&gt; &lt;file|dir&gt;"] --> PK["acb_parse_key_117a()<br/>key = b|B|u|bf|bN|r|l|p|c|d (+ PSW)"]
  PK --> DISP{"dispatch"}
  DISP -->|"b / bf / bN"| CB["cmd_b(..., tier)"]
  DISP -->|"B"| CBF["cmd_b tier=FAST"]
  DISP -->|"u"| CBU["cmd_b tier=MAX -&gt; acb_max_tier_unavailable()"]
  DISP -->|"r"| CR["cmd_r()"]
  DISP -->|"l"| CL["cmd_l()"]
  DISP -->|"p / c / d"| DPE["acb117_cmd_p (FEC geometry + CRC self-test) -&gt; not implemented"]

  CB --> FMT["fmt = FAST?17 : MAX?19 : 18<br/>arch[2] = (fmt&lt;&lt;3) | ((cat_len&gt;&gt;15)&amp;7)   &lt;-- the MODE-derived byte"]
  CBF --> FMT
  FMT --> CAT["catalog text 0x00 name 0x00 size:LE24 P:LE32<br/>cat_len = len(name)+9"]
  CAT --> HDR["header b1 = 0x80; b2 = fmt&lt;&lt;3  (b=0x90, B=0x88, u=0x98)"]
  HDR --> GATESEL["acb117_gate_select(ver): the gate selects the tuning trio"]
  GATESEL --> ENCSESS["acb117_core_encode_stream_at -&gt; 1.17a engine session (R1)"]
  ENCSESS --> ARCH["archive = header || payload"]

  CL --> GATE
  CR --> GATE["reading gate: accept iff (byte2&gt;&gt;3) in {17,18,19};<br/>reject 'For decompressing use ACB 1.%02d.'"]
  GATE -->|"ok, l"| LIST["listing: Size Date Time Attr Name"]
  GATE -->|"ok, r"| RDEC["TWO decode calls, ONE shared cursor + restore mtime"]
  RDEC --> WROUT["write member + mtime"]

  ENCSESS --> ENG
  RDEC --> ENG
  subgraph LAYERS["ac_port.c — version-ladder layering (twin stacking)"]
    direction TB
    P06["p01..p06 : 1.13b engine, g113_* (REFERENCE only at this rung)<br/>shared arena/accessors + the p06 I/O pair g113_stream_read/write"]
    P08["p07..p08 : 1.17a engine twin, g117_* + acb117_core_* exports<br/>ACTIVE at this rung - acb.c calls ONLY these"]
    P06 -. "shares g113_mem[16 MiB], g113 accessors, g113_stream_read/write" .-> P08
  end
  ENG --- LAYERS
  subgraph ENG["1.17a engine session (R1) -> main_loop (R2)"]
    WP["walk_prep (R14): sign(last-symbol cell) -&gt; A/B"]
    WP --> BRA["A: dedup funnel (R8/R10/R12)"]
    WP --> BRB["B: plain funnel (R9/R11/R13)"]
    BRA --> CX["ctx_encode_decode (R3) -&gt; range_step (R5, 4-arg at this rung)"]
    BRB --> CX
    CX -->|sym &gt;= 0| MS["measure/copy_match_run (R20/R21)"]
    CX -->|sym &lt; 0| PS["process_symbol (R4): TPC byte model + EWMA + tpl/tpc adjust"]
    MS --> TRIE["insert_trie_node / trie_insert_range / trie_rebuild_from_bitmap"]
    PS --> TRIE
    TRIE --> CHUNK["code_chunk_transfer (R7) + range_renormalize (R6)"]
    CHUNK --> WP
  end
  ENG --> FLUSH["final flush + stream_write (R36)"]
```

## Delta from v113b (1.13b), all measured

| item | v113b (1.13b) | v117a (1.17a) |
|---|---|---|
| format label | literal `13<<3` in the header | **MODE-derived** `fmt<<3`, `fmt ∈ {17,18,19}` |
| reading gate | `== 13` strict | **±1 window `{17,18,19}`**; the gate also picks the tuning trio |
| flat image | 8 MiB | **16 MiB** (the 1.17a maximum touch exceeds the 8 MiB bound) |
| `range_step` | 5-arg | **4-arg** |
| symbols | `g113_*` | `g117_*` twin appended; `g113_*` kept as the ladder reference |
| verbs | `b bf bN r l p c d` | + `B` (FAST), `u` (MAX — declared unavailable) with the HELP note |

## Honest state

* Arbiter the 1.17a gate — **ENC 22/0, DEC 22/0**; multi
  DEC/SIZE/LIST green; 5 negative controls fire. The mode-cell instrument reports
  **PASS=19 FAIL=0 GAP=1** — the `u` (MAX) cell is a **declared GAP** (the MAX
  engine depth is not ported), not a FAIL.
* **`cmd_b` writes the MODE-derived `arch[2]`** instead of a literal `0x90`, so
  a `B` archive is not mislabelled NORMAL and the port accepts its own FAST
  archive.
* **Undeclared read-side gap:** same as v108b/v113b — no bit-7 (context)
  read-side refusal (only v129b/v200c carry it).
* The two engines are **stacked by design**: the ACTIVE layer is `g117_*`; the
  `g113_*` layer below it exists so the ladder has a comparand in one file.
