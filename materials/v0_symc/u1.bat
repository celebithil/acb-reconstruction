@echo off
e:
cd \
set path=e:\bin
copy NOP.TXT U1.TXT > NUL
e:\AC.EXE > UOUT.TXT 2>&1
copy NOP.TXT U2.TXT > NUL
