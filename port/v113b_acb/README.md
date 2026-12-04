# port/v113b_acb — ACB 1.13b (1995) in readable C

Byte-exact C transcription of ladder rung **1.13b** (1995), the first large
evolution of the kernel (context models). 1.13b is deterministic: the observed
spread comes from `mcopy` without `-m` re-stamping the input mtime, and with the
mtime pinned two independent runs are byte-identical.
The ladder is in the root [`../../README.md`](../../README.md) ("The version
ladder"); the acceptance criterion is
[`../../CONTRIBUTING.md`](../../CONTRIBUTING.md) ("Acceptance criterion of a
step"); each document names the artefact its numbers were measured on.

| | |
|---|---|
| Canonical build | `make -C port/v113b_acb acb` — **`gcc -m32`** |
| Pin (release anchor) | `64528f13878e624448689d897ab8aaf4` — `md5sum port/v113b_acb/acb`, size 81 632 B; `./build.sh` checks this anchor |
| Gate | the 1.13b protocol driver — **PASS=60 FAIL=0** |
| Gate | the 1.13b multi-argv gate — **MULTI-RECORD DEC 31/0, SIZE 7/0, LIST 7/0, CLI 6/0 NOTE 1** (every well-behaved row is driven through the multi-argv CLI) |
| Gate | the 1.13b context gate — **CTX-113B PASS=22 FAIL=0** (the context-container CORE; **standalone**) |
| Gate | the 1.13b context-CLI gate — **CTX-CLI-113B PASS=35 FAIL=0** (the CLI seam: the `name"context` split, `b`/`l`/`r` wiring, the notices, the Read_Only refusal and the renewal; **standalone**) |

The gate stages its own out-of-tree build; the protocol drivers also
build inside the tree, so the build gate hashes every binary before and after
a run and reports any movement.

The binary is **not tracked** (`.gitignore`: `port/*/acb`). The label/role audit of the walker is in
[`LABEL_ROLES.md`](LABEL_ROLES.md) with its checker
[`check_label_roles.py`](check_label_roles.py); the native-to-port
correspondence is in [`ENGINE_MAP_113b.md`](ENGINE_MAP_113b.md).
