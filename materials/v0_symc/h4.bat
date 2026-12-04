@echo off
e:
cd \
set path=e:\bin
set include=e:\include
e:\BIN\SC.EXE -ms fw.c
copy NOP.TXT K1.TXT > NUL
e:\FW.EXE
copy NOP.TXT K2.TXT > NUL
e:\AC.EXE
copy NOP.TXT K3.TXT > NUL
