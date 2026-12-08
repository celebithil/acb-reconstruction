# The genealogy of ACB versions — the tree and the functions' pedigree

The document answers two questions: **in what order the versions came** and **which
function grew out of what**. The data is not rewritten by hand — it is computed
by a function census over the ports and kept in a machine-readable table
`docs/genealogy_functions.tsv` (1424 lines). Everything is checked by one command.

## 0. Method and falsifiability

* The census: a function census over all 16 sources
  (`ac_port.c` + `acb.c` of eight rungs) — it extracts the top-level function
  definitions, normalises the bodies (comments cut, whitespace
  collapsed) and writes a TSV:
  `rung, version, file, family, name, line_start, line_end, body_md5_10`.
* The family — by the name prefix: `g113_`→113b, `g117_`→117a, `g123_`→123c,
  `g129_`→129b, `g200_`→200c, `g108_`/`acb108_`→108b, `acb11x_`/`acb123_`/… →that
  rung; a name without a rung prefix — the whole CLI of every rung and the
  unnamed engine functions of v101a/v102c/v108b — is the family `port`.
* The check: regenerate the table into a scratch name with the same census
  and `diff` it against the committed one; a mismatch = STALE. Remove the
  scratch copy afterwards.

* The precision limits: `body_md5_10` is the normalised BODY; matching bodies do
  not mean matching text. The names are those of the current tree; older
  spellings are recorded in the `/* was ... */` notes in the sources and in
  [`docs/NAMING.md`](NAMING.md).

## 1. The tree

One trunk, eight rungs. The rung labels are the original version names. Native facts (banner dates, format code, catalog,
md5/size of the EXEs) are measured values; not one value here is
invented. The diagram — `flowchart TD` (Mermaid; renders in GitHub and any
mermaid preview).

```mermaid
flowchart TD
    AC["AC.C 1994 (ar mode)<br/>port/v0_ac<br/>pre-ACB ancestor, outside the ladder"]
    V101A["1.01a — banner 3.09.1995<br/>gate byte2&gt;&gt;3 = 1 · catalog 12 B without a date<br/>EXE f5561564… · 55525 B<br/>port/v101a_acb"]
    V102C["1.02c — 4.12.1995<br/>gate 2 · catalog 12 B<br/>EXE 2779810d… · 54945 B<br/>port/v102c_acb"]
    V108B["1.08b — 6.30.1995<br/>gate 8 · catalog 16 B (date+time)<br/>EXE 5bdce4da… · 68833 B<br/>port/v108b_acb"]
    V113B["1.13b — 8.22.1995<br/>gate 13<br/>EXE 48e39381… · 70289 B<br/>port/v113b_acb"]
    V117A["1.17a — 2.15.1996<br/>gate 18<br/>EXE bf36f564… · 71041 B<br/>port/v117a_acb"]
    V123C["1.23c — 6.23.1996<br/>gate 24<br/>EXE 80518b49… · 72577 B<br/>port/v123c_acb"]
    V129B["1.29b — 11.30.1996<br/>gate 30 (the '+1' anomaly)<br/>EXE b8a8a87d… · 71817 B<br/>port/v129b_acb"]
    V200C["2.00c — 4.25.1997<br/>gate 1<br/>EXE 277af972… · 71849 B<br/>port/v200c_acb"]
    AC --> V101A --> V102C --> V108B --> V113B --> V117A --> V123C --> V129B --> V200C
```

The 1.29b anomaly: the format code **30**, not a "marketing +0" — the acceptance window is
`{29,30,31}` (the ladder anomalies, #1). 2.00c goes back to the code 1.

"Who carries whom": from 1.17a every version carries in its binary all the previous
context engines (v200c = 113b+117a+123c+200c; v129b = 113b+117a+123c+129b). The
measurement is §4.

## 2. Pedigree by rung pairs (the engine, `ac_port.c`)

Computed over the same definition set as §4: `common` = names in both rungs,
`identical` = of those, with an equal normalised body. The family columns count
**lineage**: a function carried from an earlier rung stays in the family it was
born in even when the port renames it. The TSV records the tree by name and
body, so its prefix-based `family` column is a coarser view of the same tree —
wherever a layer is renamed (§3.8 is the largest case) the two views are not
cell-for-cell equal.

| pair | only old | only new | common | identical |
|---|---|---|---|---|
| v101a→v102c | 2 | 3 | 42 | 25 |
| v102c→v108b | 3 | 31 | 41 | 27 |
| v108b→v113b | 66 | 65 | 6 | 2 |
| v113b→v117a | 16 | 47 | 54 | 40 |
| v117a→v123c | 16 | 45 | 85 | 78 |
| v123c→v129b | 16 | 107 | 114 | 97 |
| v129b→v200c | 62 | 62 | **159** | **159** |

Reading: v108b→v113b — a change of the NAMING regime and a rewrite
(almost no matching bodies); v117a→v123c and v123c→v129b — new engines are ADDED, the old ones
are carried almost untouched; v129b→v200c — 159 common names and ALL 159 with equal
bodies: 2.00c is 1.29b with a renamed family (see §3.8) plus a new
CLI/container.

## 3. The functions, version by version

The full lists are in the TSV; here — what the "births" consist of and what they mean.

### 3.1 1.01a — the v101a port (the engine: 44 functions)

The core from AC.C: `coder_init`, `range_renormalize`, `range_mul_div`,
`range_mul_div_cf`, `range_step`, `match_length`, `measure_match_run`,
`copy_match_run`, `process_symbol`, `main_loop`, `walk_prep`,
`collect_context_rows`, `collect_subtree_rows`, `collect_leaf_rows`,
`ctx_encode_decode`, `insert_trie_node`, `trie_node_child`,
`trie_node_set_child`, `trie_rebuild_from_bitmap`, `tpl_adjust`,
`tpc_adjust`, `chunk_rebuild`, `chunk_window_tail`, `code_chunk_transfer`,
`ring_push`, the bit level `bt_codebuf`/`btc_codebuf`/`bt_bitmap`/`bt_textbit`,
`bsr32`, `memcopy_dwords`/`zero_dwords`, I/O `stream_read`/`stream_write`,
the API `acb_core_*` (encode/decode/free_output/get_output/last_bits/
reset_first_call/set_progress). The container 12B without a date.

### 3.2 1.02c — the v102c port (+3)

`mem32`, `mem32_set`, `mem32_signed` — a flat dword memory appears as an
abstraction. The rest is carried over from 1.01a (42 names, 25 bodies match).

### 3.3 1.08b — the v108b port (+31, of them 21 `g108_*`/`acb108_*`)

Per the map `port/v108b_acb/ENGINE_MAP_108b.tsv` (17 rows, all MEASURED):
the catalog 12B→**16B** (date+time), the version gate `cmp al,8` with the refusal
"For decompressing use ACB 1.0%d.", the verb **p** (deprotect, the "protected
listing" fix), the context series `acb108_ctx_*` (begin/carry/load/member/
prologue/renew_file/run/size/write), `g108_ctx_crc`/`g108_ctx_le32`/
`g108_ctx_tail_addr`, the engine edits of the cluster 0x8d5b/0x8f45/0x90cc
(`g108_engine_core2`, `g108_8d1c`, `g108_8d59`), `g108_flattener`,
`g108_expand_cell`, `g108_depth_base`, `g108_ppm_budget`, `g108_relaxation`,
the EOL machine 0x9a82. The engine is inherited from 1.02c + local edits.

### 3.4 1.13b — the v113b port (+65)

A change of regime: 16 MB flat memory and the R numbering of roles ([`docs/ROLES_ENGINE.md`](ROLES_ENGINE.md)).
Births: the accesses `g113_read/write_{dword,word,byte}` (R35/R36 —
`g113_stream_read`/`g113_stream_write` now go through the flat image), the bit helpers
`g113_bit_test`/`bit_toggle`/`rotate_left_carry(8)`/`log2_floor`,
`g113_engine_session` (R1), `g113_engine_vprintf` (R39),
`g113_engine_print_line`, `g113_emit_funnel_slot_dec/enc` (R12/R13), `g113_walk_unwind`
(R16), `g113_walk_abort_clamp` (R18), `g113_walk_frame_save` (R15), `session_init`,
`g113_seed_image_blobs`, `g113_trie_insert_range`, `g113_tpc_adjust_unsorted`,
`g113_crc_reflected`/`g113_crc70ad`, `g113_dos_clock_seconds`, `g113_movsd_words`/
`g113_stosd_zero_words`/`g113_memset_bytes`, the `g113_collect_*_enc` twins of the collectors,
`acb113_ctx_*` (the 1.13b file context), `acb_trace`. Of the 6 names common with v108b
only 2 have matching bodies — the layer was rewritten. The `g113_` prefix covers
52 engine names of this file; `session_init`/`acb_trace` stay bare.

### 3.5 1.17a — the v117a port (+47)

The 1.13b family is carried with the `g113_` prefix (49 names common with v113b,
35 bodies match). The new engine is `g117_*` (47 functions): `g117_engine_session`, `g117_main_loop`,
`g117_collect_*`, `g117_emit_funnel_slot_*`, `g117_unwind_09d60` (in 1.17a
the unwinder is the tail 0x9d60 of the abort block 0x9d54..0x9d60), `g117_gate_select`,
`g117_key_select`, `g117_crc70d1`, the context `acb117_ctx_*`, the API
`acb117_core_*`. From 1.17a the "layered" binary begins: 113b is carried further
(49 names).

### 3.6 1.23c — the v123c port (+45)

The `g123_*` engine: `g123_engine_session`, `g123_main_loop`,
`g123_config_gate`, `g123_progress_report`/`g123_progress_dump`,
`g123_funnel_epilogue`, `g123_reset_fresh_state`, `g123_seed_image_blobs`,
`g123_crc70ad`, `g123_emit_funnel_slot_*`, the context `acb123_ctx_*` with
`ctx_place_member`/`ctx_start`/`force_dos_clock`, the API `acb123_core_*`.
113b is carried without losses: 49/49 names, all bodies identical. 117a: 31 common
names, 24 bodies identical, 16 names of v117a disappeared (tails absorbed by
the rewritten layer).

### 3.7 1.29b — the v129b port (+109)

The largest birth: the `g129_*` core (62; the dead `g129_checksum32` copy was
dropped) rewritten around a shared walker:
`g129_walk`, `g129_walk_filter`, `g129_descend`, `g129_ladder`(+`_hi`/`_lo`),
`g129_sift_down`/`g129_sift_up`, `g129_emit`/`g129_emit_dec`,
`g129_frame_save`, `g129_walk_unwind`, `g129_missing`,
the probes `g129_probe`/`g129_probe_dec`/`g129_dump`/`g129_trace`(+`_open`).
(The `g129_checksum32` copy of the native 0x7475 checksum was dead in the port and
was dropped.)
Plus a layer of cell accesses `acb_*` (44: `acb_mode`, `acb_bitlim`,
`acb_range_low`… each with a `_w` variant), the gates `acb129_gate_depth/fmt/set`,
the public API `acb129_core_*`. 113b: +5/−3 (46 common, 38 bodies match —
1.29b touches the old layer too), 117a/123c are carried.

### 3.8 2.00c — the v200c port (+63)

The `g129_*` family becomes `g200_*` (62 names in each; the dead `g129_`/`g200_`
checksum copies were dropped). Of them 41 differ only by
the prefix; the rest are renamed (`g129_emit`/`g129_emit_dec` →
`g200_emit_funnel_slot_dec`/`_enc`), and the API becomes `acb129_*` → `acb200_*`.
**All 159 engine names common with v129b have identical bodies** — the new 2.00c
code lives in the container/CLI (the gate cells `acb200_gate_depth/fmt/set`, the
19-bit geometry, the 16B catalog, the `cli__*` pieces), while the archive's bytes
are written by the 2.00c engine.

## 4. The layered binary: families by rung (the engine)

| rung | 101a | 102c | 108b | 113b | 117a | 123c | 129b | 200c | port (plumbing) | total |
|---|---|---|---|---|---|---|---|---|---|---|
| v101a | 44 | – | – | – | – | – | – | – | – | 44 |
| v102c | – | 45 | – | – | – | – | – | – | – | 45 |
| v108b | – | 51 | 21 | – | – | – | – | – | – | 72 |
| v113b | – | – | – | 51 | – | – | – | – | 19 | 70 |
| v117a | – | – | – | 48 | 47 | – | – | – | 6 | 101 |
| v123c | – | – | – | 48 | 31 | 45 | – | – | 6 | 130 |
| v129b | – | – | – | 49 | 31 | 32 | 62 | – | 47 | 221 |
| v200c | – | – | – | 49 | 31 | 32 | – | 62 | 47 | 221 |

("port" in v113b — 19 non-family names: `acb113_*` ×11, `acb_core_*` ×6,
`acb_trace`, `session_init`. In v117a+ — the non-family plumbing: the cell accesses
`acb_*` in v129b/v200c, init tails. The columns are the lineage families of §2:
a carried function stays in the family it was born in, so a row's total is the
engine TU's definition count as that lineage census sees it.)

## 5. Roles (the R numbering) and how they travel across the families

The full ladder is [`docs/ROLES_ENGINE.md`](ROLES_ENGINE.md) (R1..R45, one row per role); the
per-rung addresses are in [`docs/NAMING.md`](NAMING.md) §2.5. The load-bearing structure:

| role | R | 1.13b | 1.17a | 1.23c | 1.29b | 2.00c |
|---|---|---|---|---|---|---|
| engine session | R1 | `g113_engine_session` (0x7ed3) | `g117_engine_session` (0x80b0) | `g123_engine_session` (0x8252) | `g129_engine_session` (0x7c67) | `g200_engine_session` (0x7c67) |
| walk loop | R2 | `g113_main_loop` (0x8643) | `g117_main_loop` (0x8846) | `g123_main_loop` (0x8d38) | `g129_main_loop` (0x88cc) | `g200_main_loop` (0x88cc) |
| context walker, dedup branch | R8 | `g113_collect_context_rows` (0x882f) | `g117_collect_context_rows` (0x8a70) | `g123_collect_context_rows` (0x8ab2) | `g129_collect_context_rows` (0x85ea) | `g200_collect_context_rows` (0x85ea) |
| context walker, plain branch | R9 | `g113_collect_context_rows_enc` (0x8acb) | `g117_collect_context_rows_enc` (0x8d10) | `g123_collect_context_rows_enc` (0x9217) | `g129_collect_context_rows_enc` (0x8b91) | `g200_collect_context_rows_enc` (0x8b91) |
| funnel row emit (dedup/plain) | R12/R13 | `g113_emit_funnel_slot_dec/enc` | `g117_emit_funnel_slot_dec/enc` | `g123_emit_funnel_slot_dec/enc` | `g129_emit_funnel_slot_dec/enc` | `g200_emit_funnel_slot_dec/enc` |
| stream read / write | R35/R36 | `g113_stream_read` / `g113_stream_write` | (carried) | (carried) | (carried) | (carried) |
| unwinder / abort clamp | R16/R18 | `g113_walk_unwind` / `g113_walk_abort_clamp` | `g117_unwind_09d60` / (carried) | `g123_walk_unwind` | `g129_walk_unwind` / (carried) | `g200_walk_unwind` |
| engine vprintf | R39 | `g113_engine_vprintf` (0xa66e) | `g117_engine_vprintf` | – | – | – |

The suffixes `_enc`/`_dec` are ladder labels, NOT directions
([`port/v113b_acb/LABEL_ROLES.md`](../port/v113b_acb/LABEL_ROLES.md); [`docs/ROLES_ENGINE.md`](ROLES_ENGINE.md)).

## 6. Container/CLI: what changed between the versions

| version | verbs | version gate (`byte2>>3`) | catalog | new in the CLI |
|---|---|---|---|---|
| 1.01a | b, l, r | 1 | 12B without a date | header gate 1.01a, scanner+quicksort |
| 1.02c | b, l, r | 2 | 12B | a double gate "both verbs", restore-side catalog walk |
| 1.08b | b bf bN r l p c d | 8 | 16B (date+time) | deprotect `p` (the protected-listing fix), the DPE refusal, the COMP line, mtime restore |
| 1.13b | b, l, r, p, c, d | 13 | 16B | the 1.13b banner, a catalog stamp of the 1.13b class |
| 1.17a | +ladder dispatch | 18 | 16B | dispatch ladder chain, ACB/ACP branches |
| 1.23c | +DPE (psw/crc/fec/geometry) | 24 | 16B | DPE password cell, mode word, non-console pause |
| 1.29b | as 1.23c | 30 | 16B | gate cells (depth/fmt/set), the 1.29b banner |
| 2.00c | as 1.29b | 1 | 16B | 19-bit geometry, the "three formats in one" format family, the 2.00c banner |

The CLI function count by rung: 35/34/101/66/66/62/72/73 (v108b — many because of the
context series `acb108_ctx_*` in the CLI layer).

## 7. Where the code lives

Each rung's code is two self-contained sources: `port/v<orig>_acb/ac_port.c` (the
engine) and `port/v<orig>_acb/acb.c` (the CLI). They are edited in place. The
binary pins in `build.sh` are the drift detector: `./build.sh` rebuilds the
targets and compares eight md5s.

## 8. Sources

* The native facts (dates, format codes, catalogs, md5/sizes of the natives) as
  measured on the version archives.
* `port/v108b_acb/ENGINE_MAP_108b.tsv` — the per-function map 1.02c→1.08b.
* [`docs/ROLES_ENGINE.md`](ROLES_ENGINE.md) — the R ladder, one row per role; the per-rung
  addresses are in [`docs/NAMING.md`](NAMING.md) §2.5.
* [`docs/NAMING.md`](NAMING.md) — the naming dictionary: one canonical name per role, with
  the per-rung native addresses in §2.5.
* `docs/genealogy_functions.tsv` — the data
  itself; checked by the census checker.
