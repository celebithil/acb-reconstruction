@echo off
e:
cd \
set path=e:\bin
set include=e:\include
set lib=e:\lib
e:\BIN\SC.EXE -mx -o+time PORT.C
copy NOP.TXT P1.TXT > NUL
