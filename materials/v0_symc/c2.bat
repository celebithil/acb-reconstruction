@echo off
e:
cd \
echo START >> ACCOMP.TXT
e:\BIN\SCCX.EXE -mv -c AC.C -o AC.OBJ >> ACCOMP.TXT 2>&1
echo RC=%errorlevel% >> ACCOMP.TXT
echo STOP >> ACCOMP.TXT
