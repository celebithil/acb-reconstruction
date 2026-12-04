# port/v123c_acb — ACB 1.23c (1996) in readable C

Byte-exact C transcription of ladder rung **1.23c** (1996). The ladder is in
the root [`../../README.md`](../../README.md) ("The version ladder"); the
acceptance criterion is [`../../CONTRIBUTING.md`](../../CONTRIBUTING.md)
("Acceptance criterion of a step"); each document names the artefact its
numbers were measured on.

| | |
|---|---|
| Canonical build | `make -C port/v123c_acb acb` — **`gcc -m32`** |
| Pin (release anchor) | `635d666bb2c5c1d34583736d84b426dd` — `md5sum port/v123c_acb/acb`, size 119 800 B; `./build.sh` checks this anchor |
| Gate | the 1.23c gate — **ENC PASS=22 FAIL=0** (and DEC 22/0) |
| Gate | the 1.23c multi-argv gate — **MULTI-RECORD DEC 18/0, SIZE 7/0, LIST 7/0, CLI 7/7** (every ORACLES row driven through the multi-argv CLI) |

**This port is the parent of no one and the twin of everyone.** 1.13b/1.17a/1.23c
share the record layer; **1.29b (`v129b_acb`) is NOT forked from it** — `v129b_acb` is a
fork of `v200c_acb` (2.00c), 91.9 % same-address identity against 3.7 % for 1.23c.

The binary is **not tracked** (`.gitignore`: `port/*/acb`). `./build.sh` rebuilds
it from the committed sources and checks the pin above. The native-to-port
correspondence is in [`ENGINE_MAP_123c.md`](ENGINE_MAP_123c.md); the
derivations are in [`ALGORITHM.md`](ALGORITHM.md).
