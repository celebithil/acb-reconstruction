# v123c_acb — algorithm (ACB 1.23c)

Rung **v123c** = **ACB 1.23c** (banner `06.23.1996`), format code `byte2>>3` in
{23,24,25} (±1 window; NORMAL writes 24), catalog record 16 B
(`[0][name][0][size:LE24][P:LE32]`, `cat_len = len(name)+9`). Parent: `v117a_acb`
(1.17a). Port binary pin `635d666bb2c5c1d34583736d84b426dd` (size 119 800 B; `./build.sh` checks this anchor).

**Twin-stacked folder:** `ac_port.c` = the 1.13b engine (`p01..p06`, `g113_*`) +
the 1.17a twin (`p07..p08`, `g117_*`) + the **1.23c engine layer** (`p09`,
`g123_*`, `acb123_core_*`). `acb.c` calls the `acb123_core_*` exports only; the two
older engines remain as the version-ladder reference. A **1.23c kernel delta** of
this rung: `g123_range_step` (own coder cells), the `[0][name]` catalog record
shape and the re-derived `g123_` funnel/trie.

Sources: `acb.c`, `ac_port.c`, [`docs/CTX_CONTAINER.md`](../../docs/CTX_CONTAINER.md),
[`docs/RUNGS_BIT7_CATLEN.md`](../../docs/RUNGS_BIT7_CATLEN.md).

---

## Pipeline (stacking shown)

```mermaid
flowchart TD
  A["argv: acb &lt;key&gt; &lt;archive&gt; &lt;file|dir&gt;"] --> PK["acb123_parse_key()<br/>b[f][N][p[PSW]] | B | u | r[PSW] | l[PSW] | p/c/d[PSW]"]
  PK --> DISP{"dispatch"}
  DISP -->|"b / bf / bN"| CB["cmd_b NORMAL"]
  DISP -->|"B"| CBF["cmd_b FAST"]
  DISP -->|"u"| CBU["cmd_b MAX"]
  DISP -->|"r"| CR["cmd_r()"]
  DISP -->|"l"| CL["cmd_l()"]
  DISP -->|"p / c / d"| STUB["acb_ep_branches('not done')<br/>/ acb123_cmd_p -&gt; acb_acp_not_implemented"]

  CB --> FMT["acb123_format_of_cmd(raw):<br/>FOLD via the 128-byte case table<br/>'B' -&gt; 0x17 FAST, else 0x18 NORMAL, 'u' -&gt; 0x19 MAX"]
  CBF --> FMT
  CBU --> FMT
  FMT --> MW["acb123_mode_word(fmt): NORMAL / FAST / MAX word for the console<br/>(the DECODE mode word comes from the ARCHIVE)"]
  MW --> CAT["catalog text 0x00 name 0x00 size:LE24 P:LE32 (cat_len = len+9)"]
  CAT --> HDR["header b1 = 0x80; b2 = fmt&lt;&lt;3  = 0xB8 / 0xC0 / 0xC8"]
  HDR --> GSEL["acb123_gate_select(ver): the 1.23c gate selects the tuning trio"]
  GSEL --> ENC["acb123_core_encode_stream_at -&gt; 1.23c engine session (R1)"]

  CL --> GATE
  CR --> GATE["gate: accept iff (byte2&gt;&gt;3) in {23,24,25}<br/>reject 'For decompressing use ACB 1.%02d.' + 'Process aborted'"]
  GATE -->|"ok, r"| RDEC["TWO decode calls, ONE shared cursor + restore mtime"]
  RDEC --> WROUT["write member + mtime"]

  ENC --> ENG
  RDEC --> ENG
  subgraph STACK["ac_port.c layering (p01..p09)"]
    direction TB
    L1["p01..p06 : 1.13b engine g113_* (REFERENCE)<br/>flat 8 MiB model + g113 accessors + p06 I/O pair"]
    L2["p07..p08 : 1.17a twin g117_* (REFERENCE)<br/>shares the g113 arena and stream pair"]
    L3["p09 : 1.23c engine layer g123_* + acb123_core_* (ACTIVE)<br/>own coder cells / funnel / trie; shares the arena + p06 I/O"]
    L1 -. "shares g113_mem[16 MiB] + accessors + stream_read/write" .-> L2 -. "idem" .-> L3
  end
  ENG --- STACK
  subgraph ENG["1.23c engine session (R1) -> main_loop (R2)"]
    SEED["seed_image_blobs (R37): g123_seed_image_blobs() re-seeds the 1.23c .data blob"]
    SEED --> WP["walk_prep (R14): sign(last-symbol cell) -&gt; A/B"]
    WP --> BRA["A: dedup funnel R8/R10/R12"]
    WP --> BRB["B: plain funnel R9/R11/R13"]
    BRA --> CX["ctx_encode_decode (R3) -&gt; range_step (R5)"]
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

## Legend / deltas vs v117a

| item | v117a (1.17a) | v123c (1.23c) |
|---|---|---|
| format label | `fmt<<3`, `fmt ∈ {17,18,19}` | `fmt<<3`, `fmt ∈ {23,24,25}` (the era rule: code = minor + 1) |
| gate window | `{17,18,19}` | `{23,24,25}` |
| active engine | `g117_*` | `g123_*` (a new layer above `g117_*`) |
| catalog record | `[0][name][0][size:4][P:4]` | same shape; 1.23c's own `[0][name]` record layout |
| key parse | `acb_parse_key_117a` | `acb123_parse_key` (own table) + `acb123_take_psw` |
| non-blocking getch | — | `acb_getch_nonblocking` (`select`/`termios`) |
| console | — | `acb123_mode_word` / `acb_put_block` / `acb_help` |

Nodes = algorithm steps; `R<n>` = the `ac_port.c` role tag. The `g123_*` layer
shares the `g113` arena/accessors and the `p06` I/O pair with the older twins — the
layers are **stacked, not independent**: the active layer's coder cells, funnel and
trie are its own, the plumbing is common.

## Honest state

* Arbiter the 1.23c gate tree ENC/DEC **22/22**; the 1.23c engine is **EXACT** against the
  native disassembly of its own version.
* `p` routes to `acb123_cmd_p`, which computes the FEC geometry + CRC self-test and
  then declares the `.acp` generator **not transcribed**; `c`/`d` route to
  `acb_ep_branches(… "not done" …)`. These are **documented stubs**, not silent.
* **The context layer — measured on this rung**: the bit-7
  archive carries a 4-byte copy of `context[0..4)`; priming, deterministic renewal,
  the message contract, `Read_Only` banning renewal while still restoring — all
  measured (see [`docs/CTX_CONTAINER.md`](../../docs/CTX_CONTAINER.md)).
  **Port side.** The context layer is transcribed as
  **library entries** driven directly by their gates: the read-side bit-7 refusal;
  the container read side + 4-byte tag (`acb123_ctx_read()`); the **priming reader**
  (`acb123_ctx_load()`, sec.8.2); the renewal **write side** (`acb123_ctx_*()` +
  `g123_crc70ad()`, sec.8.1); and the **`Read_Only` ban** (`acb123_ctx_renew_file()`
  — an *open failure*, not the attribute test one might assume, sec.8.3).
  **The CLI half**
  (sec.8.4): `main` truncates `argv[2]` at the **rightmost** `"` (`ctx_arg_split`, the
  native's `0x54ad`, before the key parse and all dispatch) and `cmd_b` runs the
  container layers on that name — the renewal site keyed on the **name**, not the file.
  The context layer's `l`/`r` half (sec.8.5): `cmd_l`/`cmd_r` take the
  notice, the 4-byte tag check (`ctx_read_begin`), the priming restore and the
  decode-side renewal — `l` runs ONE session and renews nothing, `r` runs TWO (the
  catalogue pass with the reader's `+0x100` margin, then the record pass) and prints
  ` Data size=` / ` Time` / `Context is saved.`; the reader's cursor rule
  (`arg + SZ>>3 [+0x100]`) lives in `acb123_ctx_carry(u32, int)`.  With no separated
  name the ordinary path is **unchanged** (the native's own `0x82a3 … je 0x82c0` skip),
  so no ordinary archive is affected — and the native's third message (a context **name** on a
  **plain** archive, `DS:0xc7d2`) stays deliberately **unclaimed**.  **Not**
  implemented: the `d`/directory form (`cmd_b_dir`), whose native directory+context path
  is unmeasured.
* **The context refusal:** on the captured `C1.ACB` the port prints the
  native's own pair `Required associative model (context) of data...\r\r\nProcess aborted\r\r\n`
  (68 B). The bit-7 refusal is a *read-side* gate: `acb123_needs_context` (`acb.c:645`)
  + `context_required` (`acb.c:656`), wired into `cmd_l` (`acb.c:2023`) and `cmd_r`
  (`acb.c:2193`) and extended to v108b/v113b/v117a; the `*needs_context*` symbol set
  here has **9** grep hits across 5 call/def sites. The context-read gate reads
  `CTX-READ 15/0` for v113b/v117a/v108b. **Both verbs:** `r C1.ACB` and `l C1.ACB`
  (no context name) each print the same 68-byte pair — the only situation that prints
  it, since a context **name** takes the context path (sec.8.5).
* The `ac_port.c` layering means a `g113_`/`g117_` symbol found here is a
  **reference**, not the live path.
