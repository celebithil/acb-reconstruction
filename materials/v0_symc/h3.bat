@echo off
e:
cd \
set path=e:\bin
copy NOP.TXT H1.TXT > NUL
e:\HELLO_SM.EXE > HSM.TXT 2>&1
copy NOP.TXT H2.TXT > NUL
e:\HELLO_VM.EXE > HVM.TXT 2>&1
copy NOP.TXT H3.TXT > NUL
