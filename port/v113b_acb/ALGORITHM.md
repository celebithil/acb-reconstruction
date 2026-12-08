# v113b_acb — algorithm (ACB 1.13b)

Rung **v113b** = **ACB 1.13b** (banner `8.22.1995`), format code `byte2>>3 = 13`,
catalog record 16 B = `[0][name][0][size:LE24][P:LE32]`, `cat_len = len(name)+9`.
Parent: `v108b_acb` (1.08b). Port binary pin `64528f13878e624448689d897ab8aaf4` (size 81 632 B; `./build.sh` checks this anchor).

This is the **first rung whose engine is transcribed as a full flat-memory
kernel** (`ac_port.c`, the `g113_*` symbols, the 8 MiB `g113_mem[]` model), and the
first with the complete `R1..R41` role set (`g113_engine_session`, the walk
frame/unwind pair, the dedup/plain emit pair, `g113_tpc_adjust_unsorted`,
`g113_trie_insert_range`, the seed blob). Sources: `acb.c`, `ac_port.c` and
[`LABEL_ROLES.md`](LABEL_ROLES.md) — the measured sides of the context walkers,
with their native addresses.

---

## Pipeline

```mermaid
flowchart TD
  A["argv: acb &lt;key&gt; &lt;archive&gt; &lt;file|dir&gt;"] --> PK["acb_parse_key_113b()<br/>key = b|B|u|bf|bN|r[PSW]|l[PSW]|p[PSW]|c[PSW]|d[PSW]<br/>(upcase table: b/B share the root)"]
  PK --> DISP{"dispatch (acb_cmd_*)"}
  DISP -->|"b / bf / bN"| CB["cmd_b()"]
  DISP -->|"r"| CR["cmd_r()"]
  DISP -->|"l"| CL["cmd_l()"]
  DISP -->|"p"| CP["acb113_cmd_p(): FEC geometry + CRC self-test<br/>-&gt; acb_acp_not_implemented()"]
  DISP -->|"c / d"| CD["acb_cmd_c/c_d(): declared refusal"]

  CB --> STAGE["stage member; catalog name = basename"]
  STAGE --> MINS{"size &lt;= 256 ?"}
  MINS -->|yes| TOOSMALL["'too small', no archive"]
  MINS -->|no| STAMP["mtime -&gt; pack_113b_stamp(date,time,fat_attr)<br/>P = attr:4 | year-1980:6 | month:4 | day:5 | hour:5 | minute:6<br/>(seconds not stored)"]
  STAMP --> CAT["catalog text 0x00 name 0x00 size:LE24 P:LE32<br/>cat_len = len(name)+9"]
  CAT --> HDR["header b1 = 0x80, b2 = (13&lt;&lt;3) = 0x68"]
  HDR --> ENCSESS["engine session (R1) acb_core_encode_stream_at<br/>ONE range-coded pass over cat_len + file_size"]
  ENCSESS --> ARCH["archive = header || payload"]

  CL --> GATE
  CR --> GATE["version gate: byte2&gt;&gt;3 == 13<br/>reject template 'For decompressing use ACB 1.%02d.'"]
  GATE -->|"ok, l"| LIST["listing: Size Date Time Attr Name (from the unpacked stamp)"]
  GATE -->|"ok, r"| RDEC["TWO decode calls, ONE shared code cursor<br/>(call-1 = catalogue; call-2 = payload)<br/>+ apply_mtime(dos_to_time(unpack_113b_stamp(P)))"]
  RDEC --> WROUT["acb_mkpath + write member + set mtime"]

  ENCSESS --> ENG
  RDEC --> ENG
  subgraph ENG["g113_engine_session (R1) -> g113_main_loop (R2)"]
    SEED["g113_seed_image_blobs (R37): re-seed the two .data blobs (code buffer + config)"]
    SEED --> WP
    WP["g113_walk_prep (R14): set shift/depth/counters;<br/>CHOOSE A/B by sign(last-symbol cell)"]
    WP -->|cell &gt;= 0| BRA["A (dedup live): g113_collect_context_rows (R8) + g113_collect_leaf_rows (R10)<br/>+ g113_emit_funnel_slot_dec (R12)"]
    WP -->|cell == -1| BRB["B (plain): g113_collect_context_rows_enc (R9) + g113_collect_leaf_rows_enc (R11)<br/>+ g113_emit_funnel_slot_enc (R13)"]
    BRA --> CX["g113_ctx_encode_decode (R3): funnel scan -&gt; transient model -&gt; LCP -&gt; g113_range_step (R5)"]
    BRB --> CX
    CX -->|sym &gt;= 0| MS["g113_measure_match_run (R20) ENC / g113_copy_match_run (R21) DEC"]
    CX -->|sym &lt; 0| PS["g113_process_symbol (R4): TPC byte model + EWMA + threshold ladder<br/>+ g113_tpc_adjust (R26) / g113_tpl_adjust (R25) + g113_tpc_adjust_unsorted (R27)"]
    MS --> TRIE["g113_insert_trie_node (R22) / g113_trie_insert_range (R23; native 0x84ec, args A=run_len, B=text_bitpos)<br/>g113_trie_rebuild_from_bitmap (R24) once per session"]
    PS --> TRIE
    TRIE --> CHUNK["g113_code_chunk_transfer (R7): cursor over the chunk edge<br/>g113_range_renormalize (R6)"]
    CHUNK --> WP
    WP -.abort.-> WF["g113_walk_frame_save (R15) / g113_walk_unwind (R16)<br/>g113_walk_abort_clamp (R18) + ctx_aborted (R19)"]
    WF -.-> exit_walk["exit_handler_walk (R38; no-op in the port - the stub was dropped)"]
  end
  ENG --> FLUSH["final flush: g113_range_renormalize (R6) + g113_stream_write (R36)"]
  ENG -.-> CONS["console: g113_engine_vprintf (R39) / g113_engine_print_line (R40)<br/>progress; g113_dos_clock_seconds (R41) for the Time= field"]
```

## Legend — nodes vs. roles (`ac_port.c` `/* role: … (Rnn) */` tags)

| node | role | meaning |
|---|---|---|
| `acb_parse_key_113b` | (cli) | `b`/`B`/`u`/`bf`/`bN` + `r/l/p/c/d` with PSW tails |
| `pack_113b_stamp` | (cli) | input mtime → the single packed LE32 stamp (this is what makes every encode timestamp-dependent) |
| header / gate | (cli) | 3 bytes, `b2 = 13<<3`; the gate compares `byte2>>3` with the rung's own format |
| `g113_engine_session` | R1 | seed blobs → window fill → pass loop → flush |
| `g113_main_loop` | R2 | one step of the frame |
| `g113_walk_prep` | R14 | the **data** branch selector (sign of the last-symbol cell), not a direction |
| `g113_ctx_encode_decode` | R3 | match-length symbol coder (funnel → transient → LCP → `g113_range_step`) |
| `g113_process_symbol` | R4 | literal byte via the TPC model + EWMA + threshold ladder |
| funnel A/B | R8–R13 | dedup-live vs plain filled funnel, one slot per emit |
| `g113_walk_frame_save`/`g113_walk_unwind` | R15/R16 | the walker frame save/restore pair (the unwind mechanism) |
| `funnel_epilogue` | R17 | funnel drain epilogue |
| `g113_walk_abort_clamp` | R18 | abort = clamp the counter and raise the flag |
| `g113_measure_match_run`/`g113_copy_match_run` | R20/R21 | length comparison / run copy |
| trie | R22/R23/R24 | insert node / insert range / rebuild from bitmap |
| weight tables | R25/R26/R27 | `g113_tpl_adjust`, `g113_tpc_adjust`, `g113_tpc_adjust_unsorted` (plus the two rings `SC`/`SL`) |
| coder | R5/R6/R7/R28/R29 | `g113_range_step`, `g113_range_renormalize`, `g113_code_chunk_transfer`, `g113_range_mul_div`/`g113_range_mul_div_cf` |
| movers | R32/R33/R34 | `g113_movsd_words`, `g113_stosd_zero_words`, `g113_memset_bytes` |
| I/O | R35/R36 | `g113_stream_read` / `g113_stream_write` |
| seed / exit / console | R37/R38/R39–R41 | `g113_seed_image_blobs`, `exit_handler_walk`, `g113_engine_vprintf`/`g113_engine_print_line`, `g113_dos_clock_seconds` |

## Honest state

* Arbiter the 1.13b protocol driver — **PASS=60 FAIL=0**; the port is
  byte-exact against all 11 stair references and the B257 edge input at the native
  pin `1997-04-25 02:00:00` (input name == DOS name). ARMs of the `.acp` family
  (`p`/`c`/`d`) are **declared refusals**, not silent stubs: the FEC geometry/CRC
  self-test runs, then `acb_acp_not_implemented`.
* **Undeclared read-side gap (F7 row 6):** this port does not carry the bit-7
  (context) read-side refusal (see [`../v108b_acb/ALGORITHM.md`](../v108b_acb/ALGORITHM.md), F7). Not probed with an
  in-version context archive here (a 1.23c archive is refused by the version gate
  first).
* The port models the **whole 8 MiB flat image** (`g113_mem[]`), so determinism is
  structural rather than "equivalent rewriting"; the CRC gate cell is satisfied by
  seeding, never recomputed.
* There is **no twin stacking** at this rung — `ac_port.c` carries the 1.13b kernel
  only. (Stacking begins at v117a, which appends the 1.17a layer.)
