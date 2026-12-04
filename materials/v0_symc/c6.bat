@echo off
e:
cd \
set path=e:\bin
set include=e:\include
copy NOP.TXT P1.TXT > NUL
e:\BIN\SCCX.EXE -mv -c AC.C -o AC.OBJ
copy NOP.TXT P2.TXT > NUL
