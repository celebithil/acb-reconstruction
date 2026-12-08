# ACB 1.08b - byte-exact C port, rank v108b (ancestor rank v102c = ACB 1.02c).
#  Native truth: the REAL ACB.EXE 1.08b (md5 5bdce4da443f7a4903c7a63e6af98aaa,
#  68833 B).
# ac_port.c: v102c's engine (the 1.02c port) - the delta verdict: the
#  1.08b engine is INHERITED from 1.02c plus small local edits (the
#  high-ratio UNMATCH 0x8d5b/0x8f45/0x90cc/0x9368); the byte-exact
#  arbiter decides whether the local edits are load-bearing. Twin
#  map: port/v108b_acb/ENGINE_MAP_108b.{md,tsv} (17 rows).
# acb.c: CLI era verb set b bf bN r l p c d - 16 B catalog record
#  (len+9, packed LE32 stamp, the 1.13b-class packing), version gate
#  8 (byte2 = 0x40, strict), 1.08b listing columns (byte-identical to
#  the 1.13b one), COMP-line split, mtime restore on r, DPE verbs
#  p/c/d[PSW] parsed + loud refusal (no 1.08b DPE oracle in the corpus),
#  TC-mode "archive\"context" parse threaded (no-op on the non-TC
#  corpus).
# Build: make      -> acb (32-bit canonical, gcc -m32)
#    make acb-64   -> acb-64 (non-canonical 64-bit, for testing)
#    make clean
#
# Verify (the gate set, names per the v117a/v123c precedent):
#  the 1.08b gate (ENC byte-exact 11/11 + DEC roundtrip)
#  + the 1.08b negative control
#  (the 1.02c protocol driver still covers the 1.02c layer.)

CC   ?= gcc
CFLAGS  = -O2 -Wall -Wno-unused-variable -Wno-unused-but-set-variable -DNDEBUG
LDFLAGS = -lm -no-pie
# -no-pie: the TPC pointer table (I_TPC_raw -> &TPC) feeds pointer VALUES into
# model state; a PIE load under ASLR makes those values (and therefore the
# coded stream) differ run-to-run. The native DPMI binary is fixed-base, so
# the canonical build must be non-PIE. 420F: with ASLR, ZEROS encode sizes
# bounced 703-741 B across runs; under setarch -R (no ASLR) 5/5 runs are
# byte-identical. A -no-pie build is deterministic under any ASLR setting.

# ----------------------------------------------------------------------------
# Sources: the committed acb.c / ac_port.c of every rung are the final,
# self-sufficient sources. The piece-tree was folded back into
# these files (they were already byte-equal to the cat() of the pieces);
# the cat-regeneration rules and the shared piece tree were removed with
# it (as was the composition-check tool).
# ----------------------------------------------------------------------------
acb: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) -m32 $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

acb-64: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

clean:
	rm -f acb acb-64
