@echo off
e:
cd \
set path=e:\bin
set include=e:\include
set lib=e:\lib
copy NOP.TXT P1.TXT > NUL
e:\BIN\SC.EXE -mx -o+time ac.c ac_asm.asm
copy NOP.TXT P2.TXT > NUL
