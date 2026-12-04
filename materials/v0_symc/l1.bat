@echo off
e:
cd \
set path=e:\bin
set lib=e:\lib
copy NOP.TXT P3.TXT > NUL
e:\BIN\LINK.EXE CT.OBJ+_SWAPV.OBJ+AC.OBJ+AC_ASM.OBJ,AC.EXE,NUL,SDV.LIB+OLDSTRV.LIB
copy NOP.TXT P4.TXT > NUL
