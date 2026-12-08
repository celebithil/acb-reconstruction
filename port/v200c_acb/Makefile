# ACB 2.00c - Approach B port (v200c): v123c (1.23c) with the FORMAT/GATE/HEADER
#   layer replaced by the 2.00c one and the p10 g200_* kernel transcribed
#   beside it.  Native truth: the REAL ACB.EXE 2.00c (md5
#   277af97270a9394a833879e6b4f26821, 71849 B).
# ac_port.c: flat 16 MB memory model g113_mem (grown for the 117 twin) +
#   transcribed 113b functions (range coder F7c63/F7cd2/F911d, LCP/byte
#   coders F8d3a/F936e, context walkers F882f/F8acb/F99fc/F9868, engine
#   F7ed3; seeds from acb_seed.h), the g117_* / g123_* twin engines, and
#   the p10 g200_* 2.00c kernel.  The g200_* engine is wired in (ac_port.c
#   p10): the emitted BYTES are the 2.00c engine's, and the 2.00c layer
#   also owns the container / gate / console.
# acb.c: CLI b/l/r - 2.00c catalog record (len+9, packed LE32 stamp with a
#   remapped attribute nibble), version gate {0,1,2} (byte2>>3) selecting
#   context depths {31,55,95}, MIN_SIZE 257, DOS CRCRLF console.
# Build: make            -> acb (32-bit canonical, gcc -m32)
#        make acb-64      -> acb-64 (non-canonical 64-bit, for testing)
#        make clean
#
# Verify: the 2.00c gate-of-gates (the 2.00c gate, 19 cells)
#   + the 2.00c depth-cell gate (context-depth cells)
#   + the 2.00c gate
#   + the volume-read hole gate        the middle-volume hole, 15/0
#     (standalone)
#   (the 1.23c gate still covers the 1.23c engine twin.)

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
