# port/v102c_acb — ACB 1.02c (1995) in readable C

Byte-exact C transcription of ladder rung **1.02c** (1995). 1.02c is a
**container-only** change over 1.01a: the kernel is the same, the header/console
layer and the acceptance set differ. The ladder is in the root
[`../../README.md`](../../README.md) ("The version ladder"); the acceptance
criterion of a step is [`../../CONTRIBUTING.md`](../../CONTRIBUTING.md).

| | |
|---|---|
| Canonical build | `make -C port/v102c_acb acb` — **`gcc -m32`** |
| Pin (release anchor) | `8a50e2c3daf181efbc042cb62155a7b5` — `md5sum port/v102c_acb/acb`, size 56 232 B; `./build.sh` checks this anchor |
| Gate | the 1.02c protocol driver — **PASS=11 FAIL=0** |
| Console parity | the 1.02c serial gate — **PASS=3 FAIL=0 controls=5 control-fail=0** (stdout vs the native 1.02c serial capture, 33/33 sections; standalone) |
| Header-gate sweep (standalone) | the 1.02c gate sweep — **20/0** (the native 1.02c gate-matrix captures; both verbs; control 11/9) |

The binary is **not tracked** (`.gitignore`: `port/*/acb`). `./build.sh` rebuilds
it from the committed sources and checks the pin above. See also
[`port/v102c_acb/ALGORITHM.md`](ALGORITHM.md) for the
measured 1.01a→1.02c delta, and [`ENGINE_MAP_102c.md`](ENGINE_MAP_102c.md) for
the native-to-port correspondence.
