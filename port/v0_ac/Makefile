# v0 — the AC kernel (a port of AC.C, step 0 of the "version ladder")
# Data models:
#   ac     — 32-bit CANON: word=32 on a 32-bit process (-m32). Only
#            such a build is byte-for-byte identical to the real 32-bit DOS EXE
#            on the WHOLE corpus (including all-zeros: the host word size affects the
#            addresses of the Pb slots/guards and breaks the stream on adversarial data).
#            Do NOT build the canon without -m32!
#   ac-64  — a NON-canonical 64-bit build of the same code: convenient, but on
#            adversarial data (the zero/service paths) the stream DIVERGES from the
#            real EXE (address arithmetic with 8-byte pointers). For
#            "abundant" data only — NOT a reference.
#   ac-16  — the 16-bit SC -mx model (word = 16 bits), independent of the host.
# Each pair (gcc, clang) of one model must give a byte-for-byte IDENTICAL
# stream (checked by the comparison gate).

# NB: plain `=`, not `?=`.  make PRE-DEFINES `CC = cc`, so `CC ?= gcc`
# is a no-op: this host's `/usr/bin/cc` happens to BE gcc, but on a host where
# `cc` is a clang symlink the "canonical" `ac` would silently become a clang
# build — and the comparison gate's Test 3 ("gcc == clang") would then compare
# clang with clang and still print PASS, i.e. the control would stop being a
# control while looking green.  A command-line `make CC=...` still wins.
CC      = gcc
CXXCC   ?= clang
CFLAGS   = -O2 -Wall -DNDEBUG -lm

ac: ac.c
	$(CC) -m32 $(CFLAGS) -o $@ $^

ac-clang: ac.c
	$(CXXCC) -m32 $(CFLAGS) -Wno-tautological-constant-out-of-range-compare -o $@ $^

ac-64: ac.c
	$(CC) $(CFLAGS) -o $@ $^

ac-64-clang: ac.c
	$(CXXCC) $(CFLAGS) -Wno-tautological-constant-out-of-range-compare -o $@ $^

ac-16: ac.c
	$(CC) $(CFLAGS) -DWORD16 -o $@ $^

ac-16-clang: ac.c
	$(CXXCC) $(CFLAGS) -DWORD16 -Wno-tautological-constant-out-of-range-compare -o $@ $^

clean:
	rm -f ac ac-clang ac-64 ac-64-clang ac-16 ac-16-clang