# ACB 1.29b - Approach B port (v129b): the 2.00c tree re-pointed at the
#   1.29b native.  Fork parent: port/v200c_acb (ACB 2.00c), NOT port/v123c_acb
#   (1.23c) - see acb.c's header for the measured similarity matrix.
#   Native truth: the REAL ACB.EXE 1.29b
#   (md5 b8a8a87d3983356691b135b3ac1d3720, 71817 B;
#   the native 1.29b `ACB.EXE`).
# ac_port.c: flat 16 MB memory model g113_mem (grown for the 117 twin) +
#   the transcribed older-rung functions (range coder F7c63/F7cd2/F911d,
#   LCP/byte coders F8d3a/F936e, context walkers F882f/F8acb/F99fc/F9868,
#   engine F7ed3; seeds from acb_seed.h), the g117_* / g123_* twin engines,
#   and the ACTIVE g129_* layer.  The rename from g200_* is whole-word,
#   proven byte-identical by the naming byte-identity check; the 129b engine
#   deltas D2-D6 (slot weight 3, model weight 0x13, the degenerate-branch
#   seed, the edi/ -0x20 early exit, the session magic) are applied on top and
#   are listed in acb.c's header.
# acb.c: CLI b/l/r - 1.29b catalog record (len+9, packed LE32 stamp with a
#   remapped attribute nibble), version gate {29,30,31} (byte2>>3) selecting
#   context depths {31,55,95}, MIN_SIZE 257, DOS CRCRLF console.
# Build: make            -> acb (32-bit canonical, gcc -m32)
#        make acb-64      -> acb-64 (non-canonical 64-bit, for testing)
#        make clean
#
# Verify: the 1.29b gate        ENC/DEC/LIST/CONS, 66/0
#   + the volume-read hole gate        the middle-volume hole, 15/0
#     (standalone)
#   + the 1.29b gate-of-gates       version gate, 22/0
#     (the only cell for E1/E2; the ENC/DEC gate only ever sees byte2 = 0xF0)
#   (the 2.00c gates still cover the 2.00c engine twin, and
#    the 1.23c gate covers the 1.23c one.)

CC      ?= gcc
CFLAGS   = -O2 -Wall -Wno-unused-variable -Wno-unused-but-set-variable -DNDEBUG
LDFLAGS  = -lm

# ----------------------------------------------------------------------------
# Sources: the committed acb.c / ac_port.c of every rung are the final,
# self-sufficient sources - no piece tree, no cat-regeneration rules and no
# composition-check tool.
# ----------------------------------------------------------------------------
acb: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) -m32 $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

acb-64: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

clean:
	rm -f acb acb-64
