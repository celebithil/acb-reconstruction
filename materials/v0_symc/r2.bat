@echo off
e:
cd \
set path=e:\bin
copy NOP.TXT Q1.TXT > NUL
e:\AC.EXE c corpus\SMALL.TXT z\S.Z > RC2.TXT 2>&1
copy NOP.TXT Q2.TXT > NUL
e:\AC.EXE d z\S.Z z\S.BIN >> RC2.TXT 2>&1
copy NOP.TXT Q3.TXT > NUL
