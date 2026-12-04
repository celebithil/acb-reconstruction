@echo off
e:
cd \
e:\BIN\SCCX.EXE -mh -c AC.C -o AC.OBJ > c.txt 2>&1
echo RC=%errorlevel% >> c.txt
call d.bat
