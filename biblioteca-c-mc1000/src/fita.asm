; Biblioteca C do MC-1000 - fita (tabela $C000)
; Preparado por Marcelo Coelho Silva.
        SECTION code_clib

        PUBLIC  _mc_fita_ler_nome
_mc_fita_ler_nome:
        call    $C00F           ; CAS_NAME, NZ = erro (A/B)
        ld      hl,0
        ret     z
        inc     l
        ret

        PUBLIC  _mc_fita_gravar
_mc_fita_gravar:                ; (inicio, fim): arg1 em SP+4, arg2 em SP+2
        ld      hl,4
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ld      ($00FB),de      ; CAS_START = inicio
        ld      hl,2
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ld      ($00FD),de      ; CAS_END = fim exclusivo
        call    $C012           ; CAS_SAVE, carry = rejeitado (A/B)
        ld      hl,0
        ret     nc
        inc     l
        ret

        PUBLIC  _mc_fita_carregar
_mc_fita_carregar:              ; fastcall: HL = destino
        ld      ($00FB),hl
        call    $C015           ; CAS_DATA, NZ = erro (A/B)
        ld      hl,0
        ret     z
        inc     l
        ret

        PUBLIC  _mc_fita_executar
_mc_fita_executar:
        jp      $C01B           ; TLOAD, nao retorna
