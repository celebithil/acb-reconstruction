# v108b_acb — algorithm (ACB 1.08b)

Rung **v108b** = **ACB 1.08b** (banner `6.30.1995`), format code `byte2>>3 = 8`
(own archives write byte2 `0x40`), catalog record **16 B** (`len(name)+9`, with the
date/time: present **from 1.08b on**, not from 1.13b). Parent: `v102c_acb` (1.02c).
Port binary pin `7ae6e966c6615a61da341a9afba40e85` (size 105 196 B; `./build.sh` checks this anchor).

Sources: `acb.c` header block, `ac_port.c` role tags, `ENGINE_MAP_108b.md` (the
measured native delta map; the Ghidra/r2 disagreement is recorded there).

---

## Pipeline

```mermaid
flowchart TD
 A["argv: acb &lt;key&gt; &lt;archive[&quot;context]&gt; &lt;file|dir&gt;"] --> PK["acb_parse_key()<br/>key = b | bf | bN | r | l | p[PSW] | c[PSW] | d[PSW]"]
 PK --> TC{"'&quot;' in the archive word?"}
 TC -->|yes| CTX["split ARCH&quot;CTX -&gt; archive + context name<br/>(taught channel, TC-mode)"]
 TC -->|no| NOC["plain archive"]
 CTX --> DISP
 NOC --> DISP
 PK --> DISP{"dispatch"}
 DISP -->|"b / bf / bN"| CB["cmd_b()"]
 DISP -->|"r"| CR["cmd_r()"]
 DISP -->|"l"| CL["cmd_l()"]
 DISP -->|"p / c / d"| DPE["DPE layer: codeword writer, reader, correct and deprotect over the volume set"]

 CB --> STAGE["stage member, catalog name = basename"]
 STAGE --> MINS{"size &lt;= 256 ?"}
 MINS -->|yes| TOOSMALL["&quot;too small&quot;, no archive"]
 MINS -->|no| CAT["catalog text 0x00 name 0x00 size:LE24 stamp:LE32<br/>cat_len = len(name)+9 (16 B record)"]
 CAT --> HDR["header b1 = 0x80, b2 = (8&lt;&lt;3) = 0x40"]
 HDR --> ENCSESS["engine session (R1): ONE range-coded pass"]
 ENCSESS --> ARCH["archive = header || payload"]
 ARCH --> CONS["COMP console SPLIT: 'Compress : ' / &lt;name&gt; Data size= / Code size="]

 CL --> GATE
 CR --> GATE["version gate: byte2&gt;&gt;3 == 8 STRICT (both sites; 7 and 9 REJECT)"]
 GATE -->|reject| ERR["'For decompressing use ACB 1.0%d.' + 'Process aborted'<br/>(marketing 1.0%d form, not 1.%02d)"]
 GATE -->|"ok, l"| LIST["listing: Size Date Time Attr Name columns"]
 GATE -->|"ok, r"| RDEC["TWO decode calls on ONE shared cursor<br/>(call-1 = catalogue / over-decode branch)<br/>+ restore mtime from the catalog stamp"]
 RDEC --> WROUT["write member + apply mtime"]

 ENCSESS --> ENG
 RDEC --> ENG
 subgraph ENG["engine session R1 -> main_loop R2"]
  WP["walk_prep (R14): sign(last-symbol cell) -&gt; branch A/B"]
  WP --> BRA["A: collect_context_rows (R8) + collect_leaf_rows (R10)<br/>+ emit_funnel_slot_dec (R12)"]
  WP --> BRB["B: collect_context_rows_enc (R9) + collect_leaf_rows_enc (R11)<br/>+ emit_funnel_slot_enc (R13)"]
  BRA --> CX["ctx_encode_decode (R3) -&gt; range_step (R5)"]
  BRB --> CX
  CX -->|sym &gt;= 0| MS["measure_match_run (R20) / copy_match_run (R21)"]
  CX -->|sym &lt; 0| PS["process_symbol (R4): TPC byte model + EWMA + threshold scale ladder"]
  MS --> TRIE["insert_trie_node (R22) / trie_insert_range (R23) / trie_rebuild_from_bitmap (R24)"]
  PS --> TRIE
  TRIE --> CHUNK["code_chunk_transfer (R7) + range_renormalize (R6)"]
  CHUNK --> WP
 end
 ENG --> FLUSH["final flush: range_renormalize + stream_write (R36)"]
```

## Deltas from v102c (measured; `ENGINE_MAP_108b.md`)

| delta | v102c (1.02c) | v108b (1.08b) |
|---|---|---|
| version gate | `2`, inlined in `cmd_r` only | `8`, **strict**, at **both** sites (`0x439b` compress, `0x52d0`)\* |
| reject literal | `1.0%u?` | `1.0%d.` (the 1.08 **marketing** form) |
| header byte2 | `0x10` | `0x40` |
| catalog record | 12 B, no date | **16 B**, `cat_len = len(name)+9`, packed stamp |
| COMP console | one line | **split**: `Compress : ` / `<name> Data size=` / `Code size=` |
| verbs | `b bf bN r l` | + `p[PSW]`, `c[PSW]`, `d[PSW]` (codeword writer and readers) and TC-mode `archive"context` |
| engine core | 1.02c body | **inherited from 1.02c with local edits** — the associative coder got no new algorithm; the high-ratio cluster (`0x8d5b`/`0x8f45`/`0x90cc`) carries the format constants. Delta is **additive** (`radiff2 DELETED=0`) |

\* the two sites are the native's own copies; the `l` handler at `0x5f8d` is the
second reader of the same gate.

New/edited leaves the fork adds: `g108_8d1c`, `g108_8d59`, `g108_cat9b` (TC / EOL
machine), and the `g108_deprotect` protected-listing branch (1.08b's *only* two
bugfixes over 1.08a are the taught-channel bug and the protected-listing bug).
The port spells two of these by role: `g108_8d1c` is
`lcp_symbol` and `g108_cat9b` is `tpc_adjust_step4_sorted`; each definition in
each definition in `ac_port.c` carries a `/* was ... */` line tying it to its
map key, and the key namespace is the map's own (`ENGINE_MAP_108b.tsv`; see that
file's naming note).

## Legend

Nodes = algorithm steps; `R<n>` = the engine role tag in `ac_port.c`. The funnel/
coder/trie spine is the ACB family spine of [v101a](../v101a_acb/ALGORITHM.md); the rung's
own content is the **16 B catalogue with date/time**, the **strict 8 gate** with the
`1.0%d.` marketing reject, the **TC-mode `archive"context`** parse, and the DPE
layer (codeword writer and readers).

## The DPE layer (`p`, `c`, `d`): the codeword writer and readers

Transcribed from the 1.08b native (the 1.08b flat image) **and**
checked against the native 1.08b `.acp` captures — bytes on disk, not a
printout:

```
password cell DS:0xb608, pre-loaded "123456789012345" + NUL
copy rule   len < 16 -> len+1 bytes (the NUL is copied; the default tail survives)
        len >= 16 -> exactly 16 bytes, no NUL
CRC      flat 0x6eb9 (rcl form), mask 0xfffffff7, seed 0
        CRC16(default cell) = 0xd5ffae0a -- the value the .acp is masked by
S       archive LENGTH + 8   (AH=42h, then `add esi,8` at flat 0x34b4)
q       (S*8)/247 + 2
esi      ((255*q - 255) >> 3) + 1   == the .acp BYTE SIZE
block_err   isqrt(esi*8) >> 3, printed only when esi >= 0x2000
stoch_bits   esi >> 4
```

* `p` prints the native banner and both FEC lines byte for byte (the doubled CR
 is part of the bytes), the missing-archive body for an absent path, and the
 derived `.acp` size on **stderr**; then it WRITES the codeword under
 `<base>.ACP` and removes `<base>.ACB`, the native's rename.
* The codeword pipeline is transcribed instruction for
 instruction from the flat image:
 `0x709f`/`0x711b` geometry → header `{crc32msb(0‖S‖archive), S}` at
 `BUF+prefix` (`0x6eb9`) → `0x7130`+`0x6f5d` 255/247 block sweep (247 dense
 source bits → holey dest `{127,63,31,15,7,3}` + 8 parities = XOR of indices
 `{3..255}\{4,8,16,32,64,128}`) → `0x6e1a` involution over `cw*8` bits
 (`k = isqrt(cw*8)`) → `0x716b` dword XOR-mask by `crc(16 cell bytes)` over
 `cw>>2` dwords.
* The map is still **not systematic** (the codeword probe): the
 `.acp` is a permutation of the message bits plus that parity code plus the
 mask, so only the inverse pipeline recovers the archive. That is why the
 probes find no window — not a reason to guess, and not a reason to
 refuse. See [`docs/FEC_GEOMETRY.md`](../../docs/FEC_GEOMETRY.md) § "The codeword is not systematic".
* The **reader** (`0x6fd7`/`0x72b5`/`0x72f6`) is transcribed AND wired into
 `c`/`d`: `c` prints `Error not found.` on a clean `.ACP`,
 the correction line + geometry line(s) and REWRITES the codeword in place on
 a corrupt one; `d` restores `<base>.ACB` and removes the `.ACP`, with
 `Invalid password !!` (guard), `Data can not be restore` + `Process aborted`
 (decode), and the measured missing-`.ACP` body on the other branches.
* The **reading verbs** `l`/`r` use the measured open chain of
 `0x5068` (arg 0): `.00b` → `.acb` → `.00p` → `.acp`, all read-only; a hit on
 the last two sets the protected cell `[0xb62c]` at `0x51f2` and SKIPS the
 header prologue, so the prologue runs on the decoded archive. `l` prints
 `This archive is protected.` before decoding, labels the listing from the
 literal `"Contents of archive %s.acb:"` (the STEM, whatever the argv
 spelling), and never writes. `r` prints the banner, then the shared `0x687c`
 deprotect block (`ACB Deprotect running...`, the decoder's `Found Error`
 line, DELETE `.ACP` AH=41h at `0x6ad8`, CREATE `.ACB` AH=3Ch/40h at
 `0x6b00`/`0x6b1a`), then `Decompress :` from the reopened archive. The
 `lPSW`/`rPSW` tails are wired (only the password cell differs).
* The **volume SET** is the layer `p` and `d` share: ONE
 enumeration (`acb108_set_names`: `<stem>.NNb` in index order, then the
 `<stem>.acb` fallback as the LAST volume, `[0xB618]=1`), ONE static buffer for
 the whole set, and the single `0x6818` naming statement (last character ->
 `'p'`) with `.ACP` reserved for the entry that really IS the fallback. The
 FIRST miss ends the slice set, so a hole at `.00b` protects the fallback alone
 and a set WITHOUT its last volume is coded slice by slice before the measured
 missing body.
* The in-key `b...pPSW` pack is transcribed: the
 digit-less/`bN`/`bfN` forms run compress and protect in ONE process on the
 coder's own arena, the produced name is the 8.3 name the compress step wrote,
 and a digit that actually SPLITS protects every slice on the shared buffer.

* A **MASK** source is the same route, not a special case:
 the scanner archives every match into ONE `<stem>.acb` and the protect half
 walks the set the compress step wrote, coding over that step's arena
 (`bpKUK MSK.ACB *.TXT` -> `MSK.ACP` 1307 B `99c23759…`; `F6.ACP` 1307 B
 `1400103e…`; the named-file control `F7.ACP` 670 B `71b274d3…`).

* `r` on a PROTECTED set runs the `0x687c` set loop FIRST
 (`acb108_deprotect_set`: every `.NNp`, then the `.ACP` as the last volume,
 delete-then-create per volume) and only then reopens with `0x5c03` through the
 open chain -- `.00b/.01b/... + <stem>.ACB`, not the last volume alone. A
 full-size decode is what emits the decoder's own `Passed... 50 %` line; a
 decode of ONE codeword instead of the whole set shows in the console as well
 as in the bytes (it produces `6553c6ab…` instead of `d10b0d79…`).

* `c` on a PROTECTED set is the same loop again, with the
 corrections counter where `d` renames: ONE `Error not found.` per volume
 (101 B, four lines) and nothing rewritten at zero corrections; a
 single-file `c` is the loop with an empty slice set, and the correction branch
 still rewrites the codeword in place.

* The **SOURCE FORMS** are the compress step's own stop, not an added
 refusal: a source the scanner could not read at all (a directory ->
 39 B `ERROR: CAN'T CHANGE DIR` + `Nothing do`, no protect banner) ends the
 in-key pack, and a MASK whose FindFirst matched nothing exits 1 (13 B) while
 a directory that scanned nothing stays 0. The test is
 `acb108_b_stop` -- "scanned nothing" -- NOT "wrote no archive": the TOO-SMALL
 body does not stop the pack (the 172 B body is the join of the two).
 The `ERROR: CAN'T CHANGE DIR` line belongs to the RECURSIVE walk only; a flat
 `bf` key never issues it.

* `c`'s **rewrite branch** on a SET is a REPAIR, not a
 re-encode: a volume damaged by one bit comes back **byte-identical to the
 codeword `p` wrote** (slice by slice, the fallback included), the FEC line
 is the **VOLUME's** own `esi` (67 for a 1 024 B slice, 65 for the 982 B
 fallback), and a correction does not stop the loop -- the `Error not found.`
 lines of the volumes before and after it keep their places.
* An **INCOMPLETE set** behaves alike in `d` and `r`: when the set has no
 last volume, BOTH verbs print the missing-volume body (`d`'s 104 B, `r`'s
 233 B banner plus the same tail), the slices are already restored, and `r`
 never reopens (no `Decompress` line). `acb108_deprotect_set`'s `!last` branch
 ends on `acb108_acp_missing`, not on the DECODE-failure body
 (`Data can not be restore`), which names a different cause. The other two
 shapes are byte-exact: a HOLE at `.00p` deprotects the `.ACP` alone
 (banner only), and one damaged bit prints `Found Error` and restores
 the pristine slice.
* **The PSW on a set is rejected PER VERB**: `d` and `r` stop at the FIRST
 refused volume (ONE `Invalid password !!` line, then the abort pair; `r` puts
 the banner ahead of it), while `c` with a wrong PSW prints the refusal ONCE
 PER VOLUME -- four lines, rc 0, nothing written: the native `c` set loop is
 volume-driven and a refused volume does not stop it. `l` on a set is the
 single-file protected-failure body, and `r` on a set with one damaged bit
 prints the decoder's `Found Error` line INSIDE the r body, between
 `ACB Deprotect running...` and `Decompress :`, all four volumes restored
 pristine. `acb108_deprotect_set` copies the failing name to a local
 `failname` before handing it to the failure body (a use-after-free otherwise,
 rc 139 on `rWRONG`), and the `acb108_cmd_c` loop ignores the per-volume
 refusal and returns 0, as measured. The single-file `c` refusal matches
 that: the native serial shows rc 0 for the wrong-PSW cases,
 and the port returns 0 too, so the wrong-PSW gate cases pass.

* **Sequential verbs on a CONSUMED set**: the SET layer measures each verb on
 a FRESH set; a consumed stem adds the rest. A second `p` on the same stem is
 the 102 B missing-volume branch (the first `p` DELETED the `.NNb` slices --
 two `p` shapes in one stem's life: FRESH 305 B, CONSUMED 102 B); `l` after
 `r` consumed the codewords is the plain 179 B listing (the catalogue lives in
 the first slice, so codeword consumption is invisible to `l`); the SECOND `r`
 on the restored PLAIN set drops the `ACB Deprotect running...` line (212 B vs
 239 B for the first `r`): the deprotect line is a property of the OPEN CHAIN
 (first `r` resolves `.00p`, second resolves `.00b` first -> the plain
 path), not of the verb; and `d` on the residual state left by a deleted
 `.ACP` is byte-identical to the incomplete set's `d` (104 B: the three
 slices restore to the pinned `SS.00B`/`01B`/`02B`, the `.ACB` is not
 restored), with `l` on that state the ordinary listing. Every measured cell
 matches the port byte-exact.
* **The three CONSUMED-SET RESIDUALS**: COEXIST (a `b1` REFRESH puts the
 `.NNb` slices back beside the `.NNp` codewords): `l`/`r` resolve `.00b`
 FIRST, so the codewords are invisible -- the 179 B plain listing and the
 212 B plain-`r` shape with NO deprotect line; the second `p` (305 B == the P
 body) regenerates the codewords byte-identically (the determinism the `p`
 layer shows, here on the SET layer). PARTIAL (the coexist state with the
 `.ACB` deleted): `r` starts the decode and dies on the missing last volume
 INSIDE the r body (248 B -- the shape a missing volume gives elsewhere), `l`
 is blind to it, and `d` deprotects in place and prints the banner ALONE
 (27 B). The residual after `d` (the set is `.NNb` alone): `c` has nothing to
 correct, and the no-codeword `c` is the 102 B missing-volume family, NOT the
 per-volume `Error not found.` lines; `d` again is the fixed point (104 B).
 Every measured cell matches the port byte-exact.
* **Holes in the head slice and `p` on an incomplete set**: the `.acb`/`.acp`
 candidates are the LAST VOLUME of a set (3 × 1 024 + 982 B = the 4 051 B
 body + the 3-byte header), so deleting `.00b`/`.00p` makes the open chain
 fall through to a file whose first three bytes are MID-STREAM; the header
 test reads them at offset 0 and branches on bit 7 of byte 1 (bit 7 = "no
 associative model needed", proven by the encoder), so the context abort is
 the body -- 68 B for `l` and `r` alike, 224 B for `r` on the protected hole
 (the deprotect banner precedes it). The 27 B body is ONE-SHOT: once `r`
 consumed the `.ACP`, `d` prints the 104 B residual body. `p` on an incomplete
 set prints the P preamble and then the missing-volume pair (312 B) and has
 ALREADY written its codewords and consumed the `.NNb`; `c` on them is the
 101 B shape. Every measured cell matches the port byte-exact.

* **A hole in a MIDDLE volume, and the DEC window's tail**: every other hole
 measured is in the HEAD or the LAST volume; `.del W6.05p` from ELEVEN
 volumes leaves `.00b..04b` + `.06p..0ap` + `.ACB`, so the reader joins
 1 021 + 4 096 + 839 = 5 956 B with a 1 024-byte GAP. The decode is wrong from
 file byte 5 061 (both sides agree) and then runs PAST the real code --
 47 648 bits -- with the cursor at 47 642 when file byte 8 293 is due. The
 native neither stops nor prints `51 %` (only `17 %`/`34 %`): it keeps
 decoding out of the `0x2010`-byte window, whose tail is the program's own
 static `.data` (single `read` at `0x7bbf`/`0x8113`, never cleared, return
 dropped, no bound in the bit reader). Measured under the gdbstub at 100 % on
 both passes (tail == `flat[0xC7F8+read..)`; 7 658/7 658 and 2 252/2 252 B).
 The port's seed is the full window `acb_seed_v108_window[0x2010]` (bytes
 `flat[0xC7F8..0xE808)`), not the 0x6d8-byte CRC blob with ZEROS behind it:
 zero-filling diverges at byte 8 293, the full window makes the stem
 byte-exact -- body `17 %`/`34 %`, `RT\R12000.BIN` `c950f8a7…` over all
 12 000 B. The hole's OWN wrong output on a smaller set (`RT\R4000.BIN`
 `4933efd7…`, wrong from byte 991) and the `OUT\R4000.BIN` control
 (untouched, `d10b0d79…`) are reproduced too. Three alternative rules were
 REFUTED by measurement (stop on an empty refill, repeat the last volume,
 skip the hole).

Gate: the 1.08b `.acp` gate — 336 PASS / 0 FAIL, standalone (the
18-gate suite count is frozen).

## Honest state

* the 1.08b gates are green; the port reproduces the
 original byte-for-byte in mode `b`. A **digit-less** `p<PSW>` suffix after
 `b`/`bf` is the in-key pack and runs the whole sequence. **`p` is fully
 transcribed**: its console half and
 its container half — the codeword and the rename — so
 `p` produces a byte-identical `.acp`, and `c`/`d` read it back byte-exactly.
 The in-key `b...pPSW` pack is transcribed, and `p`/`d`
 walk the whole volume set, a MASK source packs like a
 named file, `r` on a protected set deprotects the WHOLE
 set before reopening it, `c` visits every volume of the
 set, and the source forms the scanner cannot read stop the
 pack exactly where the native stops it. No DPE behaviour is left merely
declared.
* **Bit-7 (context) refusal.** `acb108_needs_context`
 is wired into the read path (`acb.c` line ~366, called at ~579), so on a bit-7
 archive this rung prints the native's
 `Required associative model (context) of data...` pair rather than a
 `catalog shape mismatch` message (measured against an in-version bit-7-clear
 archive; the context-read gate CTX-READ 15/0 covers v108b/v113b/v117a).
* **The ARCHIVE layer is measured, and its multi-volume half is
 implemented.** A fresh native boot (the native 1.08b volume captures)
 shows the multi-volume writer is a pure byte slice (`concat(V8.00B..03B,
 V8.ACB)` == `concat(V0.00B..22B, V0.ACB)` == the single-volume `VS.ACB`,
 36 473 B) and that the reader joins the set; both are transcribed
 (`write_archive`, `slurp_set`). The same boot
 opened the **incompressible regime**, where the port's coder is NOT byte-exact
 (`P84` 8 443 B first differs at byte 8 260, `P9` at 7 997, `R12` at 8 953,
 `VS` at 8 528; deterministic, not a length cap and not the container). Pinned
 by the standalone 1.08b volume gate (41/0).
* The engine layer of this port is the **1.02c body re-pointed** (the rung's own
 `g108_*` fork is the plan of `ENGINE_MAP_108b.md`, not a separate engine in the
 file); the byte gate is what proves the re-point equivalent.
