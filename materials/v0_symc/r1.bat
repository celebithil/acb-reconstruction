@echo off
e:
cd \
set path=e:\bin
copy NOP.TXT Q1.TXT > NUL
e:\AC.EXE c corpus\RAND.BIN z\R.Z > RC1.TXT 2>&1
e:\AC.EXE d z\R.Z z\RR.BIN >> RC1.TXT 2>&1
e:\AC.EXE c corpus\SRC.C z\S.Z >> RC1.TXT 2>&1
e:\AC.EXE c corpus\ABN.TXT z\A.Z >> RC1.TXT 2>&1
copy NOP.TXT Q2.TXT > NUL
