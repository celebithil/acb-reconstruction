@echo off
e:
cd \
set path=e:\bin
set include=e:\include
set lib=e:\lib
echo ===BEGIN=== > ERR.TXT
e:\BIN\SCCX.EXE -mv -c AC.C -o AC.OBJ >> ERR.TXT 2>&1
echo ===END %errorlevel%=== >> ERR.TXT
