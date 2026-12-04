# v102c_acb — algorithm (ACB 1.02c)

Rung **v102c** = **ACB 1.02c** (banner `4.12.1995`), format code `byte2>>3 = 2`,
catalog record 12 B (`len(name)+5`, **no date/time**, so the record carries no
time-varying field). Genealogical parent: `v101a_acb`. Port binary pin `8a50e2c3daf181efbc042cb62155a7b5` (size 56 232 B; `./build.sh` checks this anchor).

Sources: `acb.c` header block, `ac_port.c` role tags,
the address-level notes in this document.

---

## Pipeline

```mermaid
flowchart TD
  A["argv: acb &lt;key&gt; &lt;archive&gt; &lt;file|dir&gt;"] --> PK["acb_parse_key()<br/>key = b | bf | bN | r | l"]
  PK -->|"b / bf / bN"| CB["cmd_b()"]
  PK -->|"r"| CR["cmd_r()"]
  PK -->|"l"| CL["cmd_l()"]
  PK -->|"unknown"| SINK["HELP / sink (whole 1709-byte usage literal, 1754 B, rc=172)"]

  CB --> STAGE["stage member, catalog name = basename"]
  STAGE --> MINS{"size &lt;= 256 ?"}
  MINS -->|yes| TOOSMALL["&quot;too small&quot;, no archive"]
  MINS -->|no| CAT["catalog text 0x00 name 0x00 size:LE24<br/>cat_len = len(name)+5"]
  CAT --> HDR["header: b1 = 0x80, b2 = (2&lt;&lt;3) = 0x10"]
  HDR --> ENCSESS["engine session (R1): ONE range-coded pass"]
  ENCSESS --> ARCH["archive = header || payload"]

  CL --> CRV
  CR --> CRV["header_gate(): gate A (bit 7 of b1) FIRST &rarr; 'For decompressing use ACB 1.00a';<br/>then gate B ver = arch[2]&gt;&gt;3 must be 2 &rarr; 'For decompressing use ACB 1.0%u?';<br/>ONE shared helper, called by BOTH cmd_r and cmd_l (measured)"]
  CRV -->|reject| ERR["'For decompressing use ACB 1.0%u?' + 'Process aborted'"]
  CRV -->|"ok, r"| RDEC["TWO decode calls on ONE shared cursor:<br/>call-1 file_size = cat_len<br/>call-2 file_size = cat_len + file_size<br/>cursor &lt;- min((cat_len+256)*2, 8208)"]
  RDEC --> WROUT["write member"]

  ENCSESS --> ENG
  RDEC --> ENG
  subgraph ENG["engine session R1 -> main_loop R2"]
    WP["walk_prep (R14): sign(last-symbol cell) -> branch A/B"]
    WP --> BRA["A: dedup-live funnel fill + emit_funnel_slot_dec (R12)"]
    WP --> BRB["B: plain funnel fill + emit_funnel_slot_enc (R13)"]
    BRA --> CX["ctx_encode_decode (R3) -> range_step (R5)"]
    BRB --> CX
    CX -->|sym &gt;= 0| MS["measure/copy_match_run (R20/R21)"]
    CX -->|sym &lt; 0| PS["process_symbol (R4): TPC byte model + EWMA"]
    MS --> TRIE["insert_trie_node (R22) / trie_insert_range (R23)"]
    PS --> TRIE
    TRIE --> CHUNK["code_chunk_transfer (R7) + range_renormalize (R6)"]
    CHUNK --> WP
  end
  ENG --> FLUSH["final flush: range_renormalize + stream_write (R36)"]
```

## Deltas from v101a (all measured)

| delta | v101a (1.01a) | v102c (1.02c) |
|---|---|---|
| version / header byte2 | `1<<3 = 0x08` | `2<<3 = 0x10` |
| banner | `ACB 1.01a … 3.09.1995` | `ACB 1.02c … 4.12.1995` |
| version gate | own `header_gate()` helper + `post_gate_archive_error()` (fmt != 1 → `Unknown version of ACB`) | own `header_gate()` helper — gate A (bit 7 of byte 1 → `…1.00a`) THEN gate B (`arch[2]>>3 != 2` → `…1.0%u?`), called by **both** `cmd_r` and `cmd_l` (measured) |
| TPC weight adjust | — | `f4`/`f6` full-64 multiply (TPC), the CRC-guard `f6` **removed** |
| decode over-decode cap | `min((cat_len+0x100)*8>>2, 0x2010)` | `min((cat_len+256)*2, 8208)` |
| write failure | — | non-interactive `Disk full!` |

## Legend

Same spine as [v101a](../v101a_acb/ALGORITHM.md): CLI key parse → 12 B catalogue record →
3-byte header → one-call encode engine (`R1` session / `R2` main-loop / `R14`
branch selector / `R3` match-length coder / `R4` literal model / `R5–R7,R28,R29`
range coder / `R8–R13` funnel / `R22–R24` trie), and the two-call decode with one
shared code cursor. Roles `R1..R36` are tagged in `ac_port.c`.

## Coverage and limits

* the 1.02c protocol driver (the 1.02c twin of the 1.01a protocol) —
  **PASS=11 FAIL=0**; the port reproduces the original byte-for-byte in mode `b`.
* Era verb set is `b bf bN r l`; `p`/`c`/`d` do not exist yet, and there is no
  `archive"context` (taught-channel) parse at this rung.
* **Both `cmd_r` and `cmd_l` run the header gate** — the v102c native gates both verbs
  with byte-identical refusals, through one shared `header_gate()`.  The
  gate is **pre-banner** and has two tests **in order**: **A**
  marker bit 7 of byte 1 (`…1.00a`), then **B** `arch[2] >> 3 != 2` (`…1.0%u?`, with
  the raw shift value, no zero-pad).  Measured against a vendored native 1.02c
  capture (the native 1.02c gate-matrix); the standalone 1.02c gate sweep is
  **20/0** (control 11/9).  The write verb `b` never reaches the gate (the
  native 1.02c `BREJ` log).
