# port/v129b_acb — ACB 1.29b (1996) in readable C

Byte-exact C transcription of ladder rung **1.29b** (1996), the eighth rung of
the ladder. It is a **fork of `port/v200c_acb` (2.00c)** — not of
`v123c_acb` (1.23c): 91.9 % same-address identity against the 2.00c image versus
3.7 % against 1.23c (the region addresses are in
[`ENGINE_MAP_129b.md`](ENGINE_MAP_129b.md)). The 1.29b container differs from 2.00c by the ±1 accept window
`{29, 30, 31}` (format 30) and the era's banner/HELP text.

| | |
|---|---|
| Canonical build | `make -C port/v129b_acb acb` — **`gcc -m32`** |
| Pin (release anchor) | `3f421eb2ba03d1048344e2c90b566f52` — `md5sum port/v129b_acb/acb`, size 145 948 B; `./build.sh` checks this anchor |
| Gate | the 1.29b gate — **TOTAL 66/0** |
| Gate | the 1.29b gate-of-gates — **GATE 22/0** |
| Gate | the 1.29b context gate — **CTX-129B 26/0** (context container: reader/tag, priming, renewal writer, carry) |
| Gate | the volume-read hole gate — **PASS=15 FAIL=0, controls=3** (the middle-volume hole: native restore, the measured window dumps, the seed table vs the flat image, the join; **standalone**) |
| Gate | the 1.29b context-CLI gate — **CTX-CLI-129B 98/0** (the CLI seam: the `name"context` split at the rightmost `"` + the `b`/`r`/`l` wiring, the unconditional banner, the third message, the shared tag reader; **standalone**) |
| Falsification | **6/6** controls fire |

> **Two accept cells are deliberately not asserted.** The native `byte_F3 r`
> restores a corrupt first record and then dies in a DPMI page fault, and
> `byte_F8 r` HUNG (420 s), so neither has a port expectation — the
> listing bodies there are the native's deterministic wrong-depth garbage and
> only the banner is asserted. See [`docs/SPEC.md`](../../docs/SPEC.md) "Scope
> limits and unasserted cells" and the 1.29b tolerance notes (not
> shipped).

The binary is **not tracked** (`.gitignore`: `port/*/acb`). The function map is
[`ENGINE_MAP_129b.md`](ENGINE_MAP_129b.md); the derivations are in
[`ALGORITHM.md`](ALGORITHM.md).
