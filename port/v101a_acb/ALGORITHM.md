# v101a_acb — algorithm (ACB 1.01a)

Rung **v101a** = **ACB 1.01a** (banner `3.09.1995`), format code `byte2>>3 = 1`,
catalog record 12 B (`len(name)+5`, no date/time). Port binary pin `c596fc9a7caa0c39f9116d2a368dfa69` (size 56 264 B; `./build.sh` checks this anchor).

Sources of this description: `acb.c` (CLI wrapper, its header block), `ac_port.c`
(engine, the `R1..R36` role tags). The address-level detail is not repeated here.

---

## Pipeline

```mermaid
flowchart TD
  A["argv: acb &lt;key&gt; &lt;archive&gt; &lt;file|dir&gt;"] --> PK["acb_parse_key()<br/>key = b | bf | bN | r | l (+ PSW tail)"]
  PK -->|"b / bf / bN"| CB["cmd_b()"]
  PK -->|"r"| CR["cmd_r()"]
  PK -->|"l"| CL["cmd_l()"]
  PK -->|"unknown"| SINK["HELP / sink path"]

  CB --> STAGE["stage member: slurp FILE (glob: first_match)<br/>catalog name = basename"]
  STAGE --> MINS{"size &lt;= 256 ?"}
  MINS -->|yes| TOOSMALL["&quot;too small&quot; message, no archive"]
  MINS -->|no| CAT["build catalog text:<br/>0x00 name 0x00 size:LE24<br/>cat_len = len(name)+5"]
  CAT --> HDR["write 3-byte header:<br/>b0 = cat_len &amp; 0xff<br/>b1 = 0x80 | ((cat_len&gt;&gt;8) &amp; 0x7f)<br/>b2 = (1&lt;&lt;3) | ((cat_len&gt;&gt;15) &amp; 7)"]
  HDR --> ENCSESS["engine session (R1) acb_core_encode_stream_at<br/>input = cat_len + file_size bytes, ONE range-coded pass"]
  ENCSESS --> ARCH["archive = header || payload"]

  CL --> HDRG["header_gate(): byte1 bit7 marker<br/>+ byte2&gt;&gt;3 == 1"]
  CR --> HDRG
  HDRG -->|reject| ERR["'Error archive file' / 'Unknown version of ACB'<br/>+ 'Process aborted'"]
  HDRG -->|ok, l| LISTDEC["decode catalogue (call-1)"]
  HDRG -->|ok, r| RDEC["TWO decode calls on ONE shared code cursor:<br/>call-1 file_size=cat_len (over-decode branch)<br/>call-2 file_size=cat_len+file_size<br/>cursor &lt;- min((cat_len+0x100)*8&gt;&gt;2, 0x2010)"]
  LISTDEC --> LISTOUT["print catalog names"]
  RDEC --> WROUT["write member + apply mtime"]

  ENCSESS --> ENG
  RDEC --> ENG
  subgraph ENG["engine_session (R1): main_loop (R2) over the frame"]
    WP["walk_prep (R14): set shift / depth / counters;<br/>branch on sign of the last-symbol cell"]
    WP -->|cell &gt;= 0| BRA["branch A: collect_context_rows (R8)<br/>+ collect_leaf_rows (R10) + emit_funnel_slot_dec (R12)"]
    WP -->|cell == -1| BRB["branch B: collect_context_rows (R9-ish)<br/>+ collect_leaf_rows (R11) + emit_funnel_slot_enc (R13)"]
    BRA --> CX["ctx_encode_decode (R3): match-length symbol coder<br/>funnel scan -&gt; range_step (R5)"]
    BRB --> CX
    CX -->|symbol &gt;= 0| MS["copy_match_run (R21) / measure_match_run (R20)"]
    CX -->|symbol &lt; 0| PS["process_symbol (R4): literal byte via TPC byte model<br/>+ EWMA cost + threshold scale ladder"]
    MS --> TRIE["insert_trie_node (R22) / trie_insert_range (R23)<br/>trie_rebuild_from_bitmap (R24) once per session"]
    PS --> TRIE
    TRIE --> CHUNK["code_chunk_transfer (R7): cursor across the 0x10000-bit chunk edge<br/>range_renormalize (R6)"]
    CHUNK --> WP
  end
  ENG --> FLUSH["final flush: range_renormalize (R6) + stream_write (R36)"]
```

## Legend — nodes vs. roles

| node | role(s) | what it is |
|---|---|---|
| `acb_parse_key` | (cli) | the key is not one character: `b[f][N]`, `r`, `l`; `bN`/`bfN` carry a volume size |
| `cmd_b` / catalog build | (cli) | stages the member, builds the 12 B record, writes the 3-byte header |
| header, 3 bytes | — | `arch[0]=cat_len&0xff`, `arch[1]=0x80|(cat_len>>8)&0x7f`, `arch[2]=(fmt<<3)|((cat_len>>15)&7)`; fmt = 1 |
| `header_gate` | (cli) | validates byte 1's bit 7 marker and `byte2>>3==1` **before** the banner and before any coder call |
| `engine_session` session | R1 | seeds the `.data` blobs, fills the window, runs the pass loop, flushes |
| `main_loop` | R2 | one step = `walk_prep` → match-length or literal → trie insert → chunk tail |
| `walk_prep` | R14 | **the branch is a data predicate, not a direction**: `sign(last-symbol cell)` picks the dedup branch A or the plain-write branch B; both run in encode and decode |
| `ctx_encode_decode` | R3 | the match-length symbol coder: funnel scan → transient model → LCP → `range_step` → revert → `tpl_adjust` |
| `process_symbol` | R4 | literal byte via the TPC byte model + EWMA code costs + threshold scale ladder |
| `measure/copy_match_run` | R20 / R21 | compare window vs source (LCP + first differing byte) / copy the restored run |
| funnel fillers / emit | R8–R13 | collect context rows and leaf rows, emit one funnel slot (dedup vs plain) |
| transition | R22–R24 | insert a trie node / a range / rebuild the trie from the bitmap once per session |
| coder | R5–R7, R28/R29 | `range_step`, `range_renormalize`, `code_chunk_transfer`, `range_mul_div(_cf)` |
| I/O | R35/R36 | `stream_read` / `stream_write` |
| two-call decode | — | the native R-path splits the decode into two calls sharing one code cursor; the first (catalog) call takes the `trie_node_count==0` over-decode branch |

## Honest state

* The port reproduces the original byte-for-byte on the shared corpus in mode `b`;
  the committed arbiter is the 1.01a protocol driver **28/0**.
* `c`/`d` are **absent** at this rung (the era verb set is `b bf bN r l`); the usage
  block **is** printed by the unknown-command sink — the whole 1709-byte literal,
  **1754 B** on stdout, rc **172** (= 1708 & 0xFF), MEASURED against the native
  in the native sink captures; the `b`/`r` arms still print only the banner.
* `p` (error protection) does not exist as an action here.
* The name in the archive is the argv name (basename), and it **enters the coded
  stream**; inputs ≤ 256 B are refused.
