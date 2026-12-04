# LABEL_ROLES.md — the side of the context walkers in `port/v113b_acb` (1.13b)

The `ENC`/`DEC` labels in `port/v113b_acb` are not inverted, and none could be,
**by measurement, not by agreement**. Scope: `port/v113b_acb/**`.

## Short answer

There is **no inversion, and there could be none**, in the sense of "this is the
encoding branch but it is labelled decoding": both branches run in both directions. The
`ENC`/`DEC` labels are **chosen by the wrong criterion**: the
real criterion is the sign of the last-symbol cell `[0x1ce54]`, not the mode flag `[0x18eb0]`.

| what | the "last cell >= 0" branch | the "last cell < 0" branch |
|---|---|---|
| 1.13b address | `0x882f` (`g113_F882f`) | `0x8acb` (`g113_F8acb`) |
| funnel | `0x99fc` (`g113_F99fc`) | `0x9868` (`g113_F9868`) |
| funnel row emission | `g113_p05emit_dedup` | `g113_p05emit_plain` |
| difference | compares the window byte with `[0x1ce54]`, dedup | no comparison |
| stderr tags | `WALK-DEDUP`, `DFS-DEDUP`, `SPILL-DEDUP`, `LEAFABORT-DEDUP` | `WALK-PLAIN`, `DFS-PLAIN`, `SPILL-PLAIN`, `LEAFABORT-PLAIN` |
| ladder | 1.17a `DECHELPER_8a70` / 1.23c `0x8ab2` / 2.00c `0x85ea` («ctx walker A», `dfs funnel A`) | 1.17a `ENCHELPER_8d10` / 1.23c `0x9217` / 2.00c `0x8b91` («ctx walker B», `dfs funnel B`) |

The "A"/"B" names come from the 1.23-to-2.00 cell map (`ctx walker
A`/`B`, `dfs funnel A`/`B`) and from the 2.00c comments; they are **indifferent to
direction**, which is why they are used instead of `ENC`/`DEC`.

> **Names.** The two emitter names in the table above carry the ladder-wide
> canonical spellings: `g113_emit_funnel_slot_dec` (R12, with dedup) and
> `g113_emit_funnel_slot_enc` (R13, without dedup). The suffixes are **ladder
> labels, not directions**, exactly as this file measures; the role comments
> carry "with dedup"/"without dedup". `check_label_roles.py` uses the
> canonical names (`EMITTER_RE` + `EMITTER_CLASS`), and its `--selftest`
> detects the label inversions as RED.

## Measurement (what proves it)

The tool (in the repository, reproducible): `port/v113b_acb/measure_walker_sides.py`
(or `make -C port/v113b_acb sides`). It copies the four port files into a
temporary directory, splices four counters into the copy (the entry of `g113_F8769` with
the "mode x sign `[0x1ce54]`" breakdown, the entries of both walkers with the min/max
of the cell, and the number of dedup hits), builds with the canonical command
`gcc -m32 -O2` and runs one encode and one decode. **The repository
does not change**; the splice anchors are checked for exactly one match, otherwise
the tool exits with code 2 instead of working "however it turns out". Corpus:
the v0 ext English-text member (24 935 B), both directions.

| mode (`[0x18eb0]`) | entries into `F8769` | `>= 0` -> walker A | `< 0` -> walker B | A: `[0x1ce54]` | B: `[0x1ce54]` |
|---|---|---|---|---|---|
| `1` (encode) | 15 550 | 4 707 (30.3 %) | 10 843 (69.7 %) | 9..124, always `>= 0` (9069/9069) | exactly `-1` (19 836/19 836) |
| `0` (decode) | 15 813 | 4 731 (29.9 %) | 11 082 (70.1 %) | 9..124, always `>= 0` (9093/9093) | exactly `-1` (20 075/20 075) |

Dedup hits: 52 099 (encode) and 52 163 (decode) out of ~292k
comparisons -- dedup is **working**, not decorative.

Hence three consequences, each testable:

1. **Both walkers run in both directions** (A: 9069/9093, B: 19836/20075).
   So the word "enc"/"dec" in a name cannot be a role.
2. **The `[0x1ce54]` cell in branch A is always a real byte, in branch B always
   `-1`.** The window holds bytes `0..255`, so in branch B the check
   "window byte == `[0x1ce54]`" **can never fire**. The absence of dedup in
   B is a "nothing to deduplicate" specialization, not a direction marker.
3. **The "reverse walk order" marker is absent here.** Both walkers
   merge the walk buffer from the end (`walkend -= 4`, `0x8a07` and `0x8c0c`) and traverse
   the subtree left-first (`0x99fc` and `0x9868` alike). This marker does not
   distinguish the branches and is not part of the report.

## The v113b-v200c ladder: one measurement for all rungs

> **One measurement for all rungs.** The splice anchors are
> **code**: the dispatcher definition, the definitions of both walkers and the dedup
> sites (the log-tag anchors `ACB_TRACE("WALK-DEDUP ...")` and `g113_F8769` exist
> in `v113b_acb` only, so a tag anchor above v113b fails with exit 2); the rung
> profile (names, cell numbers, ref) is the only thing
> that differs between the five ports. Run: `make -C port/v113b_acb sides-all`,
> or `sides-v113b` .. `sides-v200c`, or
> `(cd port/v113b_acb && python3 measure_walker_sides.py --rung vN)`.

**Why a profile rather than "`g113` everywhere".** Each rung v117a-v200c also carries the
old engines; the CLI of that rung (`b`/`r`) dispatches into ITS OWN family (`g117`
on v117a, `g123` on v123c, `g129` on v129b, `g200` on v200c). Measuring `g113_*` there gives
zeros: that is an honest measurement of a sleeping path and a useless answer to the question. So
the profile names the active pair, its dispatcher and its cells:

| rung | family | mode cell | last-symbol cell | walker A / B |
|---|---|---|---|---|
| `v113b` | `g113` (1.13b) | 102064 (`0x18eb0`) | 118356 (`0x1ce54`) | `g113_collect_context_rows` / `_enc` |
| `v117a` | `g117` (1.17a) | 102828 | 123312 | `g117_collect_context_rows` / `_enc` |
| `v123c` | `g123` (1.23c) | 55212 | 84148 | `g123_collect_context_rows` / `_enc` |
| `v129b` | `g129` (1.29b) | 54468 (`A_MODE`) | 91272 (`A_NODEHD`) | `g129_...` (wrappers around `g129_walk`) |
| `v200c` | `g200` (2.00c) | 54468 (`A_MODE`) | 91272 (`A_NODEHD`) | `g200_...` (wrappers around `g200_walk`) |

The corpus is the same (the v0 ext English-text member, 24 935 B), encode and
decode on every rung:

| rung | dir. | entries into the dispatcher | A: entries | B: entries | A: cell | B: cell | dedup comparisons | hits |
|---|---|---|---|---|---|---|---|---|
| `v113b` | enc | 15 550 | 9 069 | 19 836 | 9..124 | exactly `-1` | 292 254 | 52 099 |
| `v113b` | dec | 15 813 | 9 093 | 20 075 | 9..124 | exactly `-1` | 292 812 | 52 163 |
| `v117a` | enc | 15 550 | 4 707 | 10 843 | 9..124 | exactly `-1` | 302 081 | 53 224 |
| `v117a` | dec | 15 801 | 4 734 | 11 067 | 9..220 | exactly `-1` | 302 614 | 53 311 |
| `v123c` | enc | 15 551 | 4 707 | 10 844 | 9..124 | exactly `-1` | 299 173 | 50 316 |
| `v123c` | dec | 15 796 | 4 730 | 11 066 | 9..176 | exactly `-1` | 299 540 | 50 387 |
| `v129b` | enc | 15 549 | 4 704 | 10 845 | 9..124 | exactly `-1` | 40 900 | 11 569 |
| `v129b` | dec | 15 811 | 4 728 | 11 083 | 9..247 | exactly `-1` | 40 999 | 11 611 |
| `v200c` | enc | 15 549 | 4 704 | 10 845 | 9..124 | exactly `-1` | 40 900 | 11 569 |
| `v200c` | dec | 15 806 | 4 728 | 11 078 | 9..242 | exactly `-1` | 40 988 | 11 613 |

**The anchors reproduce the v113b row** of the table above **number for
number**: comparisons 292 254 / 292 812 and hits 52 099 / 52 163. So the counters
sit on the two comparisons -- the replay site in walker A (native `0x8a22
cmp; je`) and the emitter site (native `0x9b32`).

**The splice trap (measured).** The dedup counter must sit AFTER the byte load,
not before it. On v113b the anchor is two lines
(`tmp = g113_read_byte(tmp + 118912);` + `if (tmp != ...)`); splicing before
the first line compares with the cell OFFSET, not the byte, and yields 8 hits
instead of 8 630. Splicing before the load is exactly that mistake; the
figures above use the correct placement and match the v113b measurement.

**Consequences across the ladder.**

1. **Both walkers are entered in both directions on all five rungs**
   (A: 4 704..9 093, B: 10 843..20 075). The word "enc"/"dec" in a name cannot
   be a role on any rung.
2. **Branch A always sees a real byte, branch B exactly `-1`.** When
   encoding this is 9..124 on all rungs; when decoding 9..176 (v200c),
   9..220 (v123c), 9..242 (v200c), 9..247 (v129b) -- all `< 256`, so the comparison
   with the window byte can fire. In B the check "window byte == `-1`" can
   never fire, because the window holds bytes `0..255`.
   Therefore the branch is chosen by **the sign of the last-symbol cell**, not by
   the mode, and this holds across the whole ladder.
3. **Dedup works everywhere:** hits 11 569..53 311 out of 40 900..302 614
   comparisons.
4. **On v113b the entries into A exceed the dispatcher's "`>= 0`"** (9 069 against
   4 707): the walker restarts on the abort path, so the entry counter
   is not equal to the call counter. On v117a-v200c these numbers match (A exactly
   `>= 0`, B exactly `< 0`), i.e. the abort path there does not restart the walker.

## What `F8769` does

`g113_F8769`: resets the walk state, computes the LCP bound, calls
`F9cc4`, then **branches on the sign of `lbyte` (not on the mode flag)**:

```
if ((s32)lbyte >= 0) {  /* 0x87ae cmp [0x1ce54],0; js */
    g113_F882f(0xe5480);     /* 0x87be-0x87c3; walker A    */
...
    g113_F8acb(0xe5480);     /* 0x87ca-0x87d6; walker B    */
```

`[0x1ce54]` is written from the argument that `F8643` takes from
the "last symbol" cell: `-1` at initialization and on reset
after a literal, otherwise the value produced by `F8d3a`
(`F9057` in encode mode, `F9094` in decode mode). That is exactly why
the selection marker is the sign, not the mode.

## Falsifiability

* **The byte gates do not see the label -- this is measured, not asserted.** The
  reverse-label variant (bodies untouched, only the identifiers
  `g113_emit_funnel_slot_dec`/`_enc` and the words in the tags `WALK-`/`SPILL-`/`LEAFABORT-`/
  `DFS-` swapped) produces encode streams **11/11 byte-for-byte the same** as the released
  binary, and the recovered payloads are the same; the 1.13b multi-argv gate is
  green on it (CORE 7/0, DEC 31/0,
  SIZE 7/0, LIST 7/0) -- through the standard `ACB_BIN` hook. The plain protocol
  driver has no such hook, so there the comparison is direct with the same corpus
  set. The reverse-swap recipe (bodies untouched, only the
  names and the words in the tags change):

  ```
  W=$(mktemp -d); cp port/v113b_acb/{acb.c,acb_seed.h,Makefile} $W/
  python3 - port/v113b_acb/ac_port.c $W/ac_port.c <<'EOF'
  import re, sys
  s = open(sys.argv[1]).read()
  s = re.sub(r'g113_emit_funnel_slot_(dec|enc)',
             lambda m: 'g113_emit_funnel_slot_' + ('enc' if m.group(1)=='dec' else 'dec'), s)
  s = re.sub(r'((?:WALK|SPILL|LEAFABORT|DFS)-(?:DEDUP|PLAIN))(?!-)',
             lambda m: m.group(1)[:-5] + ('PLAIN' if m.group(1).endswith('DEDUP') else 'DEDUP'), s)
  open(sys.argv[2],'w').write(s)
  EOF
  (cd $W && make acb)                                       # the build passes
  python3 port/v113b_acb/check_label_roles.py $W/ac_port.c      # RED: 4 assertions
  ```
* **The label is falsifiable by another tool:**
  `make -C port/v113b_acb labels` (or, from inside the rung directory,
  `python3 check_label_roles.py ac_port.c`).
  It strips comments and string literals, infers each function's class from the **body**
  ("does it compare the window byte with `[0x1ce54]`"), then requires
  agreement with the identifier, the stderr tag and the call graph. On the current
  tree -- PASS; on the reverse-swap variant -- 4 red assertions
  (each walker's tag and each helper's name). The comment here is
  **not falsifiable**: no tool reads it, so the comment rests on the measurement
  above, not on a test.
* **The machine code is untouched.** Normalised `.text` is identical: the addresses
  of the `fprintf` format strings and the symbol labels in `objdump` match. The
  binary md5 differs only because the tag strings have a different length.

## Naming decision

The identifiers name **the role**, not a direction: `ENC`/`DEC`
is not the role of these functions, so "swapping" would leave
a lie, just on the other side. The names `g113_emit_funnel_slot_dec` / `g113_emit_funnel_slot_enc`
describe what is visible in the body (with dedup / without dedup). The walkers keep their address names
`g113_F882f` / `g113_F8acb` (§2.6 [`docs/NAMING.md`](../../docs/NAMING.md): an address in a name is a hypothesis, not
a role); their role is recorded in the header and in the tag.

## Beyond this rung

The same direction defect exists in other generations and in the documentation; this file
covers only `port/v113b_acb`: `port/v117a_acb`, `port/v123c_acb`, `port/v200c_acb`
(`DECHELPER`/`ENCHELPER`, `g117_p05emit_dec`/`_enc`, the `dec_side` field in
`g200_walk`), the tables [`docs/NAMING.md`](../../docs/NAMING.md) §2.5 (R12/R13) and [`docs/ROLES_ENGINE.md`](../../docs/ROLES_ENGINE.md). The shared ladder name is applied uniformly across the rungs.
