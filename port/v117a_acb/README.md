# port/v117a_acb — ACB 1.17a (1995/96) in readable C

Byte-exact C transcription of ladder rung **1.17a** (1995/96). The ladder is in
the root [`../../README.md`](../../README.md) ("The version ladder"); the
acceptance criterion is [`../../CONTRIBUTING.md`](../../CONTRIBUTING.md)
("Acceptance criterion of a step"); each document names the artefact its
numbers were measured on.

| | |
|---|---|
| Canonical build | `make -C port/v117a_acb acb` — **`gcc -m32`** |
| Pin (release anchor) | `e8e186db3249cb1059e612a2425a62cb` — `md5sum port/v117a_acb/acb`, size 98 712 B; `./build.sh` checks this anchor |
| Gate | the 1.17a gate — **ENC PASS=22 FAIL=0** (and DEC 22/0) |
| Gate | the 1.17a multi-argv gate — **MULTI-RECORD LIST: PASS=4 FAIL=0** |
| Gate | the 1.17a console gate — **CONSOLE-117A PASS=8 FAIL=0 controls=3** (66/66 per-cell captures incl. multi-argv M2/M4/M5, archives 21/21; P5 = the closed N4 defect) |

**Acceptance is by the *gate*, never by a binary md5** (see "Acceptance
criterion of a step"): a rename or a codegen-neutral edit moves the md5 even
when the bytes behave identically.

The rung's native-to-port correspondence table — the engine map, with the
image size and md5, the addressing convention and the measurement method — is
[`ENGINE_MAP_117a.md`](ENGINE_MAP_117a.md); the TSV beside it is the data, and
the derivations are in [`ALGORITHM.md`](ALGORITHM.md).

The binary is **not tracked** (`.gitignore`: `port/*/acb`); the CLI/build logs
beside it are ignored too (`port/*/cli_*.log`, `port/*/build_*.log`).
`./build.sh` rebuilds it from the committed sources and checks the pin above.
