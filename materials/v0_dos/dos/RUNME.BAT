@echo off
c:
cd \
echo ran from c: root > mark.txt
dir /b > files.txt
AC.EXE c ABN.TXT dout\ABN.ac > out1.txt 2>&1
if exist dout\ABN.ac (echo ABN-OK >> mark.txt) else (echo ABN-MISS >> mark.txt)
