# port/v108b_acb — ACB 1.08b (1995) in readable C

Byte-exact C transcription of ladder rung **1.08b** (1995). 1.08b is where the
catalogue record grows from 12 B to **16 B** (the packed LE32 date/time stamp);
the boundary is 1.08b, not 1.13b. The ladder is in the root
[`../../README.md`](../../README.md) ("The version ladder"); the acceptance
criterion is [`../../CONTRIBUTING.md`](../../CONTRIBUTING.md) ("Acceptance
criterion of a step"); each document names the artefact its numbers were
measured on.

| | |
|---|---|
| Canonical build | `make -C port/v108b_acb acb` — **`gcc -m32`** |
| Pin (release anchor) | `7ae6e966c6615a61da341a9afba40e85` — `md5sum port/v108b_acb/acb`, size 105 196 B; `./build.sh` checks this anchor |
| Gate | the 1.08b gate — **ENC PASS=11 FAIL=0** (and DEC 11/0 on the single P0 pin) |
| Falsification | the 1.08b negative control — **FIRED=4 DID-NOT-FIRE=0** |

> **Scope is single-pin by design.** The oracle set is P0 only; the gate prints
> `SCOPE: 1 pin(s) only` so a narrowed scope can never be absorbed into a green
> run. Widening it is a separate task.

The binary is **not tracked** (`.gitignore`: `port/*/acb`). `./build.sh` rebuilds
it from the committed sources and checks the pin above. The function-level map is in
[`ENGINE_MAP_108b.md`](ENGINE_MAP_108b.md) (`.tsv` is the machine form); the
derivations are in [`ALGORITHM.md`](ALGORITHM.md).
