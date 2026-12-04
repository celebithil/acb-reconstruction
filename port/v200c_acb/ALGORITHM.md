# v200c_acb — algorithm (ACB 2.00c)

Rung **v200c** = **ACB 2.00c** (banner `4.25.1997`), format code `byte2>>3` in
{0,1,2} (NORMAL writes 1), catalog record 16 B
(`[0][name][0][size<<8 as LE32][P:LE32]`, `cat_len = len(name)+9`). The member size is
**26 bits**: the record carries its low 24 bits and the top two ride in stamp bits 30..31
(`size = size24 | ((stamp >> 30) << 24)`; the native asl16 round trip proves it;
see `acb_scan_build_text`). Port binary pin `ed0020bb45ff92d8e45a6605a2018d2f` (size 145 936 B; `./build.sh` checks this anchor).

**The 2.00c engine is WIRED AND LIVE in the current tree** (`acb.c` calls
`acb200_core_*`; the `ac_port.c` body of `acb200_core_encode_stream_at` /
`acb200_core_decode_stream_at` calls `g200_engine_session` directly). This was
verified by a direct out-of-tree probe:
`acb b ABN.ACB ABN.TXT` at the pin `TZ=ABC-4`, `1997-04-25 02:00:00` gives
`19c9cba2566a380d5bec993e2990dcec` — **byte-identical to the native oracle**
the 2.00c ABN archive — and `acb r` of that native archive restores
`ABN.TXT` (`02bfb721cb19d77e4a208375b5f89ead`) byte-exactly.

**The gate agrees.** The 2.00c byte gate is a row of the gate suite and reads
`90/0` (`TOTAL 90/0`, 71/71 byte cells); the version-gate sweep (19/19)
and the depth-cell gate (25/25) are rows of the same suite. The
`ac_port.c` header states the same live wiring.

Sources: `acb.c` header (items 1–7), `ac_port.c`, `ENGINE_MAP_200c.md`,
[`docs/SPEC.md`](../../docs/SPEC.md).

---

## Pipeline

```mermaid
flowchart TD
  A["argv: acb &lt;key&gt; &lt;archive&gt; &lt;file|dir&gt;"] --> PK["acb200_parse_key()<br/>b[f][N] | B | u/U | r[PSW] | l[PSW] | p/c/d[PSW]"]
  PK --> DISP{"dispatch"}
  DISP -->|"b / bf / bN"| CB["cmd_b NORMAL depth 55"]
  DISP -->|"B"| CBF["cmd_b FAST depth 31"]
  DISP -->|"u / U"| CBU["cmd_b MAX depth 95"]
  DISP -->|"r"| CR["cmd_r()"]
  DISP -->|"l"| CL["cmd_l()"]
  DISP -->|"p / c / d"| STUB["acb_ep_branches / acb200_cmd_p: declared not-done"]

  CB --> I1["(1) fold via the 128-byte case table: 'B' -&gt; fmt 0 FAST, else fmt 1 NORMAL, 'u'/'U' -&gt; fmt 2 MAX<br/>NOTE: lowercase 'b' is NOT 'B'"]
  CBF --> I1
  CBU --> I1
  I1 --> I2["(5) pack_200_stamp: LOW NIBBLE REMAPPED<br/>P = (attr &amp; 7) | ((attr &amp; 0x20) &gt;&gt; 2) | date/time"]
  I2 --> I3["(4) catalogue: 0x00 name 0x00 dword LE (low byte 0, upper 3 = size)<br/>= size&lt;&lt;8 ; then the packed stamp. cat_len = len(name)+9"]
  I3 --> I4["(3) header byte0 = low byte of a 19-bit geometry V<br/>V = ((byte2 &amp; 7) &lt;&lt; 17) | (hdr &amp; 0x7fff)<br/>byte1 = 0x80 (0 in context mode) ; byte2 = fmt &lt;&lt; 3 (0x00/0x08/0x10)"]
  I4 --> GSEL["acb200_gate_set(fmt, depth): publish A_FMT + A_DEPTH (single depth cell 31/55/95)"]
  GSEL --> ENC["acb200_core_encode_stream_at -&gt; g200_engine_session (R1), acb_mode=1"]

  CL --> GATE
  CR --> GATE["(2) gate: accept iff (byte2 &gt;&gt; 3) in {0,1,2};<br/>else 'For decompressing use ACB 1.%02d.' with the ARCHIVE's own format + 'Process aborted'"]
  GATE -->|"ok, l"| LIST["listing + footer 'Total ... N bytes ( M file(s) )'"]
  GATE -->|"ok, r"| RDEC["TWO decode calls, ONE shared cursor; the DECODE mode word comes from the ARCHIVE<br/>acb200_core_reset_first_call() zeroes trie_node_count for the fresh first-call window"]
  RDEC --> WROUT["write member + mtime; console 'Ratio = N% or X.XXXXX bpc'"]

  ENC --> ENG
  RDEC --> ENG
  subgraph STACK["ac_port.c layering (p01..p10)"]
    direction TB
    L1["p01..p06 : 1.13b g113_* (REFERENCE)"]
    L2["p07..p08 : 1.17a g117_* (REFERENCE)"]
    L3["p09 : 1.23c g123_* (REFERENCE)"]
    L4["p10 : 2.00c g200_* + acb200_core_* (ACTIVE; wired)"]
    L1 -. shared g113_mem[16 MiB] + accessors + p06 I/O pair .-> L2 -.-> L3 -.-> L4
  end
  ENG --- STACK
  subgraph ENG["g200_engine_session (R1) -> main_loop (R2)"]
    WP["g200_walk(root, entry_ge0, has_unwind, dec_side) - the unified funnel walker<br/>(collect_context_rows/_enc are thin SELECTORS over it)"]
    WP -->|"entry_ge0 (cell &gt;= 0), dec_side"| AF["A arm + g200_walk_filter (extra lane filter)"]
    WP -->|"cell == -1"| BF["B arm (no extra lane filter)"]
    AF --> CX["g200_ctx_encode_decode (R3) -&gt; g200_range_step (R5)"]
    BF --> CX
    CX -->|"sym &gt;= 0"| MS["g200_copy_match_run (R21); measure INLINED at 2.00c"]
    CX -->|"sym == 0"| PS["g200_process_symbol (R4): TPC byte model + EWMA<br/>model weight step 0x10; LCP slot step 5; depth cell A_DEPTH bounds the walkers"]
    MS --> TRIE["insert_trie_node / trie_insert_range / g200_trie_rebuild_from_bitmap"]
    PS --> TRIE
    TRIE --> CHUNK["g200_code_chunk_transfer (R7) + g200_range_renormalize (R6)"]
    CHUNK --> WP
  end
  ENG --> FLUSH["final flush + stream_write (R36)"]
```

## 2.00c-specific facts (from `acb.c` items 1–7, all native-measured)

| # | fact |
|---|---|
| 1 | **three formats in one binary**, chosen by the command letter; `B`=0 FAST / NORMAL=1 / `u`/`U`=2 MAX; header byte2 `0x00/0x08/0x10` |
| 2 | gate accepts `{0,1,2}`; 2.00c has **ONE depth cell** with values {31,55,95}, not the 1.17a/1.23c three-cell **tuning triple** |
| 3 | header byte 0 is the **low byte of a 19-bit packed geometry** `V = ((byte2&7)<<17) | (hdr & 0x7fff)`; the gate ignores byte2's low 3 bits but the geometry carries them — the port must keep all 19 bits and must **not** treat "low bits are zero" as a precondition |
| 4 | catalogue: full DOS name + NUL, then a dword LE whose **low byte is 0** and whose upper three bytes are the size (**no base/extension split** — settled by measurement) |
| 5 | stamp low nibble **remapped**: `(attr & 7) \| ((attr & 0x20) >> 2)` (1.1x/1.2x store the raw nibble; for a usual member they agree) |
| 6 | console: different banner, `Ratio = N% or X.XXXXX bpc` tail, listing footer with the file count; **the DECODE mode word comes from the ARCHIVE**, not the command line |
| 7 | boundary: files ≤ 256 B refused, 257 B is the smallest member |

Nodes = algorithm steps; `R<n>` = the `ac_port.c` role tag. The 2.00c kernel exports
`acb200_gate_set` / `acb200_gate_depth` / `acb200_gate_fmt`; no byte gate can see the
depth cell, hence the read accessors so the
cell is observable without the console.

## Honest state

* **Byte gate (this port's own bytes).** the 2.00c gate
  TOTAL **90/0**, 71/71 byte cells (per [`docs/SPEC.md`](../../docs/SPEC.md));
  re-confirmed by the independent probe in the header of this file.
* Other v200c gates: the version-gate sweep **19/0**,
  the depth-cell gate **25/25**, the volume gate **12/0**;
  the pre-flight gate **30/30** (`scored=30 PASS=30 FAIL=0 NOARCHIVE=12` - the
  six reds were the TRUNCATED side of six probe archives, not a port defect);
  the geometry gate `GEOMV-LIST 0/11` (a coverage class the gate declares).
* **the wired-decode gate - `WIRED-DECODE PASS=3 FAIL=0`**, `BYTES10
  measured=10 PASS=10 FAIL=0 NOORACLE=2`, rc=0. The engine it witnesses is wired:
  the CLI decodes the native oracle the 2.00c REPSRC51 archive to the native's own
  bytes.

* `p`/`c`/`d` are **documented stubs** (FEC not transcribed) — declared, not silent.
* The gate table of the 2.00c README reflects the current gate state (comment-only; the pins are unchanged).
