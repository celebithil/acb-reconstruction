@echo off
e:
cd \
echo START >> e:\t1.txt
e:\BIN\SCCX.EXE -mh -c t.c -o t.OBJ >> e:\t1.txt 2>&1
echo RC=%errorlevel% >> e:\t1.txt
exit
