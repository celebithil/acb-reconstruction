@echo off
e:
cd \
set path=e:\bin
set include=e:\include
set lib=e:\lib
echo START >> ACCOMP.TXT
e:\BIN\SCCX.EXE -mv -c AC.C -o AC.OBJ >> ACCOMP.TXT 2>&1
echo RC=%errorlevel% >> ACCOMP.TXT
echo STOP >> ACCOMP.TXT
