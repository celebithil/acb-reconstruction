# port/v101a_acb — ACB 1.01a (1995) in readable C

Byte-exact C transcription of ladder rung **1.01a** (1995), the first rung with
the archiver container: CLI, record catalogue, the version gate, and the
multi-chunk path (> `0xC8400`). The ladder is in the root
[`../../README.md`](../../README.md) ("The version ladder"); the acceptance
criterion is [`../../CONTRIBUTING.md`](../../CONTRIBUTING.md) ("Acceptance
criterion of a step"); each document names the artefact its numbers were
measured on.

| | |
|---|---|
| Canonical build | `make -C port/v101a_acb acb` — **`gcc -m32`** |
| Pin (release anchor) | `c596fc9a7caa0c39f9116d2a368dfa69` — `md5sum port/v101a_acb/acb`, size 56 264 B; `./build.sh` checks this anchor |
| Gate | the 1.01a protocol driver — **PASS=28 FAIL=0** |
| Gate | the serial-parity driver — **PASS=33 FAIL=0 (sections=33)** |
| Gate | the 1.01a gate sweep — **PASS=9 FAIL=0** |
| Falsification | the 1.01a gate and the matrix carry firing negative controls |

The serial-parity driver byte-compares the port's stdout against the **native
QEMU/DOS serial capture** of this rung, section by section. Two
CLI echoes are normalised (wall-clock `Time = N sec.`, and the input path line —
the DOS stand ran `ACB b ABN.TXT` from inside the corpus, and the native echoes
its argv verbatim), never the archive properties. The archive bytes do not
depend on which form of the path is passed.

The binary is **not tracked** (`.gitignore`: `port/*/acb`). `./build.sh` rebuilds
it from the committed sources and checks the pin above. The algorithm notes are in
[`ALGORITHM.md`](ALGORITHM.md); the native-to-port correspondence is in
[`ENGINE_MAP_101a.md`](ENGINE_MAP_101a.md).

> The **1.02c** protocol driver also lives in this directory's gate tree
> (the 1.02c protocol driver, 11/0) because 1.02c is a container-only
> change over 1.01a — see [`../v102c_acb/README.md`](../v102c_acb/README.md).
