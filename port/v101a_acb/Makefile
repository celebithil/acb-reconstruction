# ACB 1.01a - byte-exact C port of ACB.EXE v1.01a
# Author: reverse-engineering port, based on Ghidra decompilations
# Build: make            -> acb (32-bit canonical, gcc -m32)
#        make acb-64      -> acb-64 (non-canonical 64-bit, for testing)
#        make clean
#
# Core source: ac_port.c (the coder core with all TRACE/DBG/WALK-OVER/trap code
# removed; output verified byte-identical: encode 28/28 + roundtrip 28/28
# against real 1.01a refs).
#   + the 1.01a truncation gate: truncated archive / DEC window tail,
#     19/0 + 4 controls, FOUR cuts (1500 discriminating; 1712 boundary; 3000/4000
#     coincidences -- the 4000-byte cut proves nothing on 1.01a)
#     (standalone)

CC      ?= gcc
CFLAGS   = -O2 -Wall -Wno-unused-variable -Wno-unused-but-set-variable -DNDEBUG
LDFLAGS  = -lm

# ----------------------------------------------------------------------------
# Sources: the committed acb.c / ac_port.c of every rung are the final,
# self-sufficient sources; there is no shared piece tree, so there are no
# cat-regeneration rules and no composition-check tool.
# ----------------------------------------------------------------------------
acb: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) -m32 $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

acb-64: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

clean:
	rm -f acb acb-64