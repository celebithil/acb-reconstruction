@echo off
e:
cd \
AC.EXE c ABN.TXT dout\ABN.ac
AC.EXE c SRC.C dout\SRC.ac
AC.EXE c SMALL.TXT dout\SMALL.ac
AC.EXE c RAND.BIN dout\RAND.ac
if exist dout\RAND.ac (echo SAMPLES-OK > RESULT.TXT) else (echo SAMPLES-FAIL > RESULT.TXT)
