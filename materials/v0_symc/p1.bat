@echo off
e:
cd \
e:\BIN\SCCX.EXE -c x.c -o x.OBJ
e:\BIN\SCCX.EXE -mh -c x.c -o y.OBJ
e:\BIN\SCCX.EXE -mv -c x.c -o z.OBJ
