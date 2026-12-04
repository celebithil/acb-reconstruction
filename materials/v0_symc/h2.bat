@echo off
e:
cd \
set path=e:\bin
set include=e:\include
set lib=e:\lib
e:\BIN\SC.EXE -mx -o+time hello.c
copy HELLO.EXE HELLO_VM.EXE > NUL
e:\BIN\SC.EXE -ms hello.c
copy HELLO.EXE HELLO_SM.EXE > NUL
e:\BIN\SC.EXE -mx -o+time ac.c ac_asm.obj
