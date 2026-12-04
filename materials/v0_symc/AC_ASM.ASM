.386p
_TEXT   segment dword use32 public 'CODE'
_TEXT   ends
_DATA   segment dword use32 public 'DATA'
_DATA   ends
CONST   segment dword use32 public 'CONST'
CONST   ends
_BSS    segment dword use32 public 'BSS'
_BSS    ends
DGROUP  group   CONST,_BSS,_DATA
    public  DVC
    public  DVD
    public  LOG2INT
    public  LOG2IE
    public  GETBIT
    public  SETBIT
    public  MEMMOVE4
_TEXT   segment
    assume  CS:_TEXT
MEMMOVE4:
        PUSH    ECX
        PUSH    EDI
        PUSH    ESI
        MOV     EDI,[ESP+24]
        MOV     ESI,[ESP+20]
        MOV     ECX,[ESP+16]
        PUSH    ES
        PUSH    DS
        POP     ES
        MOV EAX,ECX
        DEC     EAX
        SHL     EAX,2
        ADD     ESI,EAX
        ADD     EDI,EAX
        STD
        REP MOVSD
        CLD
        POP ES
        POP     ESI
        POP     EDI
        POP     ECX
        RET     12
DVC:    mov     eax,dword ptr [ESP+8]
        inc     eax
        jz      Zr
        mul     dword ptr [ESP+0Ch]
        div     dword ptr [ESP+4]
   ng:  dec     eax
        ret 12
   Zr:  mov     edx,dword ptr [ESP+0Ch]
        cmp     edx,dword ptr [ESP+4]
        jz      ng
        div     dword ptr [ESP+4]
        jmp     ng
DVD:    mov     eax,dword ptr [ESP+0Ch]
        inc     eax
        jz      kr
        mul     dword ptr [ESP+8]
  dc:   sbb     eax,1
        jc      zm      ;заем
  mi:   inc     dword ptr [ESP+4]
        jz      sr
        div     dword ptr [ESP+4]
        ret     12
  sr:   mov     eax,edx
        ret     12
  zm:   dec     edx
        jmp     mi
  kr:   mov     edx,dword ptr [ESP+8]
        jmp     dc
GETBIT: mov     eax,[ESP+4]
        mov     edx,[ESP+8]
        bt      [edx],eax
        jc      m01
        xor     eax,eax
        ret     8
 m01:   mov     eax,1
        ret     8
SETBIT: mov     eax,[ESP+4]
        mov     edx,[ESP+8]
        btc     [edx],eax
        ret     8
LOG2IE:     bsr     eax,dword ptr [ESP+4]
            jz      me
            ret 4
    me:     mov     eax,-1
            ret     4
LOG2INT:    bsr     eax,dword ptr [ESP+4]
            jz      mz
            ret 4
    mz:     xor     eax,eax
            ret     4
_TEXT   ends
_DATA   segment
_DATA   ends
CONST   segment
CONST   ends
_BSS    segment
_BSS    ends
    end
