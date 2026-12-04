# v0_ac — algorithm (AC 1.x, the 1994 «Monitor» 8/94 kernel)

Rung **v0** = the article's own program **AC** (author line `08.08.1994`; "0.90" is
this project's internal tag — the source carries **no version number**). There is no
`ACB` container yet: the CLI is `AC c|d source dest [Kc] [bNN]`, the output is a
4-byte length header plus one arithmetic-coded stream.

`ac.c` is the **canonical native port**; the two other step-0 directories are builds
of the same 1994 source
([`materials/v0_dos`](../../materials/v0_dos/ALGORITHM.md) = Open Watcom 2.0 DOS16 `huge`,
[`materials/v0_symc`](../../materials/v0_symc/ALGORITHM.md) = the source itself + the real Symantec
C++ 6.1 build). Canonical build: `make` → `ac` (gcc `-m32`); the arbiter is
the comparison gate **49/0**.

Sources: `ac.c` header block + role comments, `raw/AC.orig.c`,
[`materials/v0_symc/README.md`](../../materials/v0_symc/README.md), [`docs/ALGORITHM.md`](../../docs/ALGORITHM.md) §2.1 (the article's model).

---

## Pipeline

```mermaid
flowchart TD
  A["argv: AC c|d source dest [Kc] [bNN]"] --> PAR["parse: Kc = compression level 0..9999 (default 2)<br/>bNN = frame size 1024..262144 (default 262144)"]
  PAR --> RD["slurp source into Buf; len_now = size"]
  RD --> MODEL{"c or d ?"}

  MODEL -->|c| PACK["pack(Buf, len_now, kg, ls)"]
  MODEL -->|d| UNPACK["unpack(Buf, &amp;len_now, kg, ls)"]

  PACK --> INIT["out_stream = Buf + 4 - 1<br/>in_stream = copy of the input + 4 - 1<br/>zero the output buffer (len_now + 3 + (len_now&gt;&gt;6))<br/>compression_level = 17 + kg ; frame_size = ls"]
  INIT --> SEED["seed the two probability tables (FLAT then ladder):<br/>TPC 256 literal cells P=1 ; TPL max_len cells P=1<br/>length ladder {45,13,10,7,5,4}; rings SC (MaxSymbols) / SL (MaxStrNodes)<br/>Bp.L = 0, Bp.H = ~0"]
  SEED --> LOOP

  subgraph LOOP["pack_unpack: the pass loop (frame_size positions)"]
    direction TB
    FA["funnel_analogies(Dc, I_TPL, TPL, ...) - the L/B/K triple:<br/>pre-history trie -> associative set Mp -> sort by post-history<br/>-&gt; range_step(TPL, len_tag, ...) for the match-length symbol"]
    FA -->|"len_string &gt;= 0 (a forecast exists)"| MATCH["measure_match_run / copy_match_run<br/>+ insert_pointers + adjust_pred_table (ring push, weight step)"]
    FA -->|"len_string &lt; 0 (white noise)"| LIT["process_symbol(I_TPC, TPC, ...): the literal byte<br/>+ normalize_sum + ring push"]
    MATCH --> REN
    LIT --> REN["range_renormalize(len_low): shift out common top bits, emit carry"]
    REN --> PROG["every 64 bytes: progress print P= / D="]
    PROG --> LOOP
  end
  LOOP --> FIN["final range_renormalize(len_low)"]
  FIN --> SIZE["Size_out = ((len_low - 1) &gt;&gt; 3) + 4"]
  SIZE --> OUT["write out: [len_low bits LE : 4 bytes][stream]"]

  UNPACK --> ULOOP["same loop with the coder inverted (range_step + the table)<br/>reconstructs each symbol; copy_match_run restores runs"]
  ULOOP --> UOUT["write restored bytes"]
```

## Legend — nodes vs. functions in `ac.c`

| node | function | role |
|---|---|---|
| CLI parse | `main` | `c`/`d`, source/dest, `Kc`, `bNN` |
| `pack` / `unpack` | `pack`, `unpack` | own the buffers and call `pack_unpack` |
| the pass loop | `pack_unpack` | the frame walk; both directions share it |
| match triple | `funnel_analogies` | the funnel/analogy set (L = position, B = order bit, K = stretch) |
| match length | `measure_match_run*`, `copy_match_run` | compare / copy a run |
| trie/list maintenance | `insert_pointers`, `adjust_pred_table`, `str_front_cmp`, `cmp_tag_pair`, `bit_match_len` | the sorted pointer vector by pre-history |
| literal byte | `process_symbol`, `normalize_sum` | the 256-cell TPC model |
| coder | `range_step`, `range_renormalize`, `range_mul_div(_cf)` | the adaptive arithmetic coder; `range_mul_div(_cf)` are the C rewrites of the asm helpers `Dvc`/`Dvd` |
| bit helpers | `get_bit`, `set_bit`, `top_bit_pos(_m1)` | = the asm `GetBit`/`SetBit`/`Log2int`/`Log2ie` |
| pointer move | `memmove_ptrs` | = the asm `memmove4` |
| checksum | `calc_crc` | the `CRC= ` console field (not in the stream) |

## Data model (two builds, `WORD16` macro)

* **canonical**: 32-bit model (`word = unsigned int = 32`), `make ac` (`-m32`). This is
  byte-for-byte identical to the real 32-bit DOS EXE on the whole v0
  corpus. **`make ac-64` is NOT canonical** — on adversarial data (e.g. 32768 zero
  bytes) the 8-byte pointer arithmetic diverges (64-bit: 88 B, real and `-m32`: 89 B).
* `-DWORD16`: the 16-bit Symantec model — self-consistent (`gcc == clang`) and a
  useful side-by-side stand, but **fundamentally** different from the 32-bit real EXE
  (word width of the arithmetic coder).

## Honest state / known original-faithful limitations (from `ac.c`'s own header)

* **RAND (incompressible) is not lossless in the original** and is not made lossless
  here: on noisy data the coder overflows its output buffer and corrupts the heap —
  the real 32-bit EXE under QEMU also does not finish `RAND.BIN`. This is a
  **property of the original**, not a port bug.
* The `Pb` pointer table is `malloc`-uninitialised; frames `bNN` below the default may
  crash / converge non-deterministically. **MEASURED, and the risk did not
  materialise on the corpus:** with `b1024` over the 41 corpus members <= 2 MB, encoded twice
  in two different directories, the encoder never crashed and produced **0 md5 differences**
  between the two runs; decoding with the SAME `bN` gave **39 round-trip OK**, 1 `ABORT`
  (the RAND class) and **1 BAD — `snappy/urls.10K`, and that one is the ORIGINAL's own
  defect** (below). Remaining scope note: the frame size is an argument of the DECODER too
  (`d` without `b1024` on a `b1024` archive breaks the round trip on 37/41 — a parameter
  mismatch, not a defect).
* **A non-default frame can hit the original's own divide error — measured, not inferred.**
  `snappy/urls.10K` (702 087 B) at `b1024`: the native 32-bit EXE (OW32 dos4g under
  DOS/32A/QEMU) and this port produce the **same archive byte for byte**
  (`d05779b156c6c018ab59696f9a09980e`, 286 876 B), and then **both decoders die with a
  divide error at the same point** — the native log ends `P= 37 D= 565258` / `P= 37 D= 564`
  followed by `DOS/32A run-time (6001): exception 00h`, the port raises SIGFPE after the
  identical marker sequence. At the default frame the same member round-trips `OK`
  ([`docs/CORPUS_RUNS.md`](../../docs/CORPUS_RUNS.md)), so the trigger is the frame, not the member.
* **The `>16 MiB` refusal is the ORIGINAL's own guard — measured on the native.** `pack_unpac`
  opens with `if(Ln>0x00ffffff) goto m1;` (`raw/AC.orig.c:616`, kept verbatim at `ac.c:910`),
  and the native 32-bit EXE refuses identically: on a 16 777 217-byte member it prints
  `CRC= 7DF04577  Ln= 16777217` then `File can't be compressed` and writes no archive. That
  this is the GUARD and not memory pressure is proven by a one-immediate control build
  (`cmp edx,0xffffff` -> `cmp edx,0x0fffffff`, file offset 0x3531 of `AC.EXE`): under the same
  96 MB guest the control prints the same CRC line and then `P= 0  D= 16769181` progress
  markers, i.e. the two 17 MB buffers and all seven `pack_unpac` tables were allocated and the
  coding loop ran. Evidence: the native 32-bit EXE run.
* The `cmp_tag_pair` tie-break depends on stack/heap layout in the original; the port
  **reproduces the DOS32A result explicitly** (`(x > y) ? 1 : -1`). Under host
  layouts where the dead branch would fire, the order silently inverts and the stream
  tail corrupts.
* `memmove4` copied `n * 4` bytes — the fix is `n * sizeof(void *)` (the 64-bit build
  lost the upper halves of pointers).
* **The decoder is non-invertible on some inputs — the original's own straddle
  defect, reproduced faithfully.** `calgary/book1` restores to the input's first
  35 345 bytes and then diverges (688 344 of 768 771 bytes wrong); `silesia/ooffice`
  diverges from byte 4 053 147. The native 32-bit EXE decodes its own archives to
  exactly the same wrong bytes (the B6 straddle classification). Downstream
  of the divergence the length walk reaches `Pr ≥ 256`, so `adjust_pred_table` gets an
  out-of-range index and the original reads `Ix_TP[Val]` unbounded — under DOS the
  write lands in the real-mode IVT (`DOS/32A: real mode interrupt vector has been
  modified: INT 00h`), under glibc `-m32` it lands on a chunk header and faults. The
  port guards that step (`ac.c` header note 6): skipping it leaves the codec state
  exactly as the original left it, and the decode is then byte-exact against the
  native on both files.
* One-byte input writes a 5th byte past a 4-byte buffer (allocator remainder = UB,
  deterministic within an environment; the archive is valid either way). The
  step-0 comparison gate counts only the first 4 bytes for the `TINY` case.
* The console report goes to **video memory**, not stdout, so redirection in an
  emulated DOS does not capture it (a step-0-family pitfall, shared with `v0_dos`).
