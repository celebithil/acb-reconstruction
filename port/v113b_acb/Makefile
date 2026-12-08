# ACB 1.13b - Approach B port (v113b): 1:1 transcription of the REAL ACB.EXE
# 1.13b engine (md5 48e393819e695ea79b9719d1dcf56b39, flat acb113.flat).
# ac_port.c: flat 8 MB memory model g113_mem + transcribed 113b functions
#   (range coder F7c63/F7cd2/F911d, LCP/byte coders F8d3a/F936e, context
#   walkers F882f/F8acb/F99fc/F9868, engine F7ed3; seeds from acb_seed.h).
# acb.c: CLI b/l/r - 113b catalog record (len+9, DOS date/time), version
#   gate 13 (byte2>>3), listing EOL 0d 0d 0a, mtime restore on r.
# Build: make            -> acb (32-bit canonical, gcc -m32)
#        make acb-64      -> acb-64 (non-canonical 64-bit, for testing)
#        make labels      -> label/role consistency check (ac_port.c labels vs
#                            the class derived from each function's BODY)
#        make sides       -> measure which side of the 0x882f/0x8acb walker
#                            split is which (see LABEL_ROLES.md; builds an
#                            instrumented copy in a scratch dir, repo untouched)
#        make sides-all   -> the same measurement on v113b..v200c (the tool profiles
#                            each rung's own active walker pair; see LABEL_ROLES)
#        make sides-vN    -> the measurement for one rung, N = 4..8
#        make clean
#
# Verify: the 1.13b protocol driver (11 encode + 11 rt + listings
#   + edge B257/B256 + self-roundtrip).
#   + the 1.13b truncation gate   truncated archive / DEC window tail,
#     17/0 + 3 controls (standalone)

CC      ?= gcc
CFLAGS   = -O2 -Wall -Wno-unused-variable -Wno-unused-but-set-variable -DNDEBUG
LDFLAGS  = -lm

# ----------------------------------------------------------------------------
# Sources: the committed acb.c / ac_port.c of every rung are the final,
# self-sufficient sources; no piece tree, cat-regeneration rule or
# composition-check tool is part of the build.
# ----------------------------------------------------------------------------
acb: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) -m32 $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

acb-64: acb.c ac_port.c $(wildcard acb_seed*.h)
	$(CC) $(CFLAGS) -o $@ $(filter %.c,$^) $(LDFLAGS)

labels:
	python3 check_label_roles.py ac_port.c

sides:
	python3 measure_walker_sides.py

sides-all:
	@for v in v113b v117a v123c v129b v200c; do \
	    echo "================ $$v"; \
	    python3 measure_walker_sides.py --rung $$v || exit $$?; \
	done

sides-v113b sides-v117a sides-v123c sides-v129b sides-v200c:
	python3 measure_walker_sides.py --rung $(@:sides-%=%)

clean:
	rm -f acb acb-64