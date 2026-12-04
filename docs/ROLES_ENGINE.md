# Engine roles - the R ladder

The role header over a transcribed function cites a number (§3.1 of
[`NAMING.md`](NAMING.md)). The number is the identity of a role across the
ladder: `stream_read` is R35 on every rung that carries it, whether the rung
has it as its own function or has unrolled it into its caller. The name is the
one the dictionary fixes in `NAMING.md` §2.5; the trailing comment of each
function carries the native address of its own rung, and the address column of
§2.5 gives the same addresses per rung.

| R | role | canonical name |
|---:|---|---|
| R1 | engine session: config, window fill, loop, tail reset | `engine_session` |
| R2 | walk loop: `walk_prep` -> length/literal -> trie insert -> chunk tail | `main_loop` |
| R3 | match-length symbol coder (funnel -> transient -> LCP -> rollback) | `ctx_encode_decode` |
| R4 | literal-byte coder (byte model, EWMA, threshold ladder) | `process_symbol` |
| R5 | arithmetic coder step over the table | `range_step` |
| R6 | renormalisation + carry bit emission | `range_renormalize` |
| R7 | bit cursor transfer across the 0x10000-bit chunk edge | `code_chunk_transfer` |
| R8 | context row collection, branch "symbol >= 0" - **with dedup** of the window byte | `collect_context_rows` |
| R9 | the same collection, branch "symbol < 0" - **without dedup** ("nothing to dedup") | `collect_context_rows_enc` |
| R10 | recursive in-order DFS of the funnel, **with dedup** | `collect_leaf_rows` |
| R11 | the same DFS, **without dedup** | `collect_leaf_rows_enc` |
| R12 | emission of one funnel row, **with dedup** | `emit_funnel_slot_dec` |
| R13 | emission of one funnel row, **without dedup** | `emit_funnel_slot_enc` |
| R14 | walk preparation: dispatcher symbol, counters, shift, depth limit | `walk_prep` |
| R15 | frame save for the unwinder | `walk_frame_save` |
| R16 | walk/DFS unwinder | `walk_unwind` |
| R17 | "funnel exhausted" entry (common tail, **not an entry point**) | `funnel_epilogue` |
| R18 | abort entry: clamp the counter, raise the flag | `walk_abort_clamp` |
| R19 | "walk abandoned" flag | `ctx_aborted` |
| R20 | match-length measurement | `measure_match_run` |
| R21 | restored-run copying | `copy_match_run` |
| R22 | trie node insert at one position | `insert_trie_node` |
| R23 | insert over a position range (match extender) | `trie_insert_range` |
| R24 | trie rebuild from the bitmap (once per session) | `trie_rebuild_from_bitmap` |
| R25 | LCP weight adjustment + ring | `tpl_adjust` |
| R26 | byte-model weight adjustment **with** list resorting | `tpc_adjust` |
| R27 | byte-model weight adjustment **without** resorting | `tpc_adjust_unsorted` |
| R28 | encode scale `(range+1)*val/total - 1` | `range_mul_div` |
| R29 | decode scale `((val+1)*total-1)/(range+1)` | `range_mul_div_cf` |
| R30 | `coder_init` (coder reset) | `coder_init` |
| R31 | reflected CRC-32 (poly 0xFFFFFFF7) over a range | `crc_reflected` |
| R32 | `rep movsd` forward, counter in dword's | `movsd_words` |
| R33 | `rep stosd` with zeroes, counter in dword's | `stosd_zero_words` |
| R34 | byte fill (`memset`) | `memset_bytes` |
| R35 | input stream read into the flat image | `stream_read` |
| R36 | output accumulator write | `stream_write` |
| R37 | re-seed of the image `.data` blobs at API entry | `seed_image_blobs` |
| R38 | exit handler table walk | `exit_handler_walk` |
| R39 | `vprintf` with a format string from the flat image | `engine_vprintf` |
| R40 | line print + `'\n'` | `engine_print_line` |
| R41 | DOS clock: seconds from 1980-01-01 | `dos_clock_seconds` |
| R42 | progress report stitching (UI only) | `progress_report` |
| R43 | progress/console dump | `progress_dump` |
| R44 | configuration/abort gate | `config_gate` |
| R45 | fresh-state reset before the first decode | `reset_fresh_state` |

## Roles with no number

Five roles are named in the dictionary but have no row above, so a header over
them cannot honestly claim an R-number and uses the `(unlisted)` form.

| role | name | native |
|---|---|---|
| ring step | `ring_push` | 1.01a 0x04fe8 |
| window rebuild between chunks | `chunk_rebuild` | 1.01a 0x2570 |
| tail bounds of the last chunk | `chunk_window_tail` | 1.01a 0x25e9 |
| subtree collection wrapper | `collect_subtree_rows` | 1.01a 0x0499b |
| coder mode flag | `mode_encode` | 1.01a 0x14ae8 |

On 1.13b and later these are unrolled into their callers or absent, so no
`g113_`/`g117_` symbol carries them.

## One ladder cell that is empty by measurement

R16 `walk_unwind` has no 1.17a instance. The 1.17a token that looks like one,
`0x99de`, is the second byte of a `shr` instruction and no port calls it; the
1.17a unwinder is the `0x9d60` tail of the R18 block (`0x9d54..0x9d5a` clamps
the counter, `0x9d60` restores the frame). The 1.13b, 1.23c and 2.00c instances
are real functions.
