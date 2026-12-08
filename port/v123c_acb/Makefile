# ACB 1.23c - Approach B port (v123c): v117a (1.17a) plus the 1.23c engine layer
#   appended below, with acb.c pointed at it.  Native truth: the REAL
#   ACB.EXE 1.23c (md5 80518b49a667f3eab4d81a37b7e51248, 72577 B).
# ac_port.c: flat 16 MB memory model g113_mem (grown for the 117 twin) +
#   transcribed 113b functions (range coder F7c63/F7cd2/F911d, LCP/byte
#   coders F8d3a/F936e, context walkers F882f/F8acb/F99fc/F9868, engine
#   F7ed3; seeds from acb_seed.h) and the g117_* / g123_* twin engines.
# acb.c: CLI b/l/r - 123c catalog record (len+9, packed LE32 stamp), version
#   gate 24 (byte2 = 0xC0), listing EOL 0d 0d 0a, mtime restore on r.
# Build: make            -> acb (32-bit canonical, gcc -m32)
#        make acb-64      -> acb-64 (non-canonical 64-bit, for testing)
#        make clean
#
# Verify: the 1.23c gate (ENC 22/22 + DEC 22/22)
#   + the 1.23c multi-argv gate (INTEG, CORE, DEC, SIZE, LIST)
#   + the 1.23c negative control
#     (the multi negative controls)
#   (the 1.13b protocol driver and the 1.17a gate
#    still cover the 1.13b / 1.17a layers.)
#   + the 1.23c truncation gate   truncated archive / DEC window tail,
#     17/0 + 3 controls (standalone)

CC      ?= gcc
CFLAGS   = -O2 -Wall -Wno-unused-variable -Wno-unused-but-set-variable -DNDEBUG
LDFLAGS  = -lm

# ----------------------------------------------------------------------------
# Sources: the committed acb.c / ac_port.c of every rung are the final,
# self-sufficient sources; no generated pieces or composition step exist
# beside them.
# ----------------------------------------------------------------------------
acb: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) -m32 $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

acb-64: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

clean:
	rm -f acb acb-64
