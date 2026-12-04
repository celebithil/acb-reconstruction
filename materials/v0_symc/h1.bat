@echo off
e:
cd \
set path=e:\bin
set include=e:\include
set lib=e:\lib
e:\BIN\SC.EXE -mx -o+time hello.c
e:\BIN\SC.EXE -ms hello.c
