@echo off
e:
cd \
T_MIN.EXE
if exist T_MIN.OUT (echo TMIN-OK) else (echo TMIN-NO)
dir /b > FINAL.TXT
