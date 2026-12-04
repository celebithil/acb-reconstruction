@echo off
e:
cd \
echo S1 > STEP.TXT
AC.EXE c ABN.TXT dout\ABN.ac
echo S2 > STEP.TXT
if exist dout\ABN.ac (echo DONE > RESULT.TXT) else (echo NO-OUT > RESULT.TXT)
