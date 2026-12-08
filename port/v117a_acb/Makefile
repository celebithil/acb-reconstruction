# ACB 1.17a - Approach B port (v117a): v113b (1.13b) plus the 1.17a engine twin
#   appended below, with acb.c pointed at the twin.  Native truth: the REAL
#   ACB.EXE 1.17a (md5 bf36f564ca0bdfc78832d1a364009b09, flat acb117.flat).
# ac_port.c: flat 16 MB memory model g113_mem (grown for the 117 twin) +
#   transcribed 113b functions (range coder F7c63/F7cd2/F911d, LCP/byte
#   coders F8d3a/F936e, context walkers F882f/F8acb/F99fc/F9868, engine
#   F7ed3; seeds from acb_seed.h) and the g117_* twin engine.
# acb.c: CLI b/l/r - 117a catalog record (len+9, packed LE32 stamp), version
#   gate 18 (byte2 = 0x90), listing EOL 0d 0d 0a, mtime restore on r.
# Build: make            -> acb (32-bit canonical, gcc -m32)
#        make acb-64      -> acb-64 (non-canonical 64-bit, for testing)
#        make clean
#
# Verify: the 1.17a gate (ENC 22/22 + DEC 22/22)
#   + the 1.17a multi-argv gate (CORE, DEC, SIZE, LIST)
#   + the 1.17a negative control
#   + the 1.17a truncation gate: truncated archive / DEC window tail,
#     17/0 + 3 controls (standalone)
#   (the 1.13b protocol driver still covers the 1.13b layer.)

CC      ?= gcc
CFLAGS   = -O2 -Wall -Wno-unused-variable -Wno-unused-but-set-variable -DNDEBUG
LDFLAGS  = -lm

# ----------------------------------------------------------------------------
# Sources: the committed acb.c / ac_port.c of every rung are the final,
# self-sufficient sources; there is no shared piece tree and no
# composition-check tool.
# ----------------------------------------------------------------------------
acb: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) -m32 $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

acb-64: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

clean:
	rm -f acb acb-64
