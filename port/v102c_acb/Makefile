# ACB 1.02c - byte-exact C port of ACB.EXE v1.02c
# v102c = v101a (1.01a) + the delta measured in port/v102c_acb/ALGORITHM.md:
#   version 1->2 (header 0x80 0x10, banner 1.02c/4.12.1995),
#   TPC f4/f6 full-64 multiply (no 32-bit truncation),
#   CRC-guard f6 removed (no ea58/ea5c halving, no _e87c/_e894 guard),
#   header gate on BOTH r and l: gate A (bit 7 of byte 1 -> "For decompressing use ACB 1.00a")
#   then gate B (arch[2]>>3 != 2 -> "For decompressing use ACB 1.0%u?"), pre-banner,
#   non-interactive "Disk full!" abort on write failure.
# Build: make            -> acb (32-bit canonical, gcc -m32)
#        make acb-64      -> acb-64 (non-canonical 64-bit, for testing)
#        make clean
#
# Core source: ac_port.c = ac_core.c with all TRACE/DBG/WALK-OVER/trap code
# removed. Verify: the 1.02c protocol driver (11 encode + 11 rt).
#   + the 1.02c truncation gate (truncated archive / DEC window tail):
#     20/0 + 4 controls, TWO cuts (3000 discriminating, 4000 coincidence)
#     (standalone)

CC      ?= gcc
CFLAGS   = -O2 -Wall -Wno-unused-variable -Wno-unused-but-set-variable -DNDEBUG
LDFLAGS  = -lm

# ----------------------------------------------------------------------------
# Sources: the committed acb.c / ac_port.c of every rung are the final,
# self-sufficient sources.
# ----------------------------------------------------------------------------
acb: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) -m32 $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

acb-64: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

clean:
	rm -f acb acb-64