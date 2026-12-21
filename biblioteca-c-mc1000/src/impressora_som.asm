; Biblioteca C do MC-1000 - impressora e som (tabela $C000)
; Preparado por Marcelo Coelho Silva.
        SECTION code_clib

        PUBLIC  _mc_impressora_enviar
_mc_impressora_enviar:          ; fastcall: L = caractere
        ld      c,l
        call    $C05A           ; PRN_SEND, carry = nao enviou (A/B)
        ld      hl,0
        ret     nc
        inc     l
        ret

        PUBLIC  _mc_impressora_ocupada
_mc_impressora_ocupada:
        call    $C05D           ; PRN_STATUS, carry = ocupada
        ld      hl,0
        ret     nc
        inc     l
        ret

        PUBLIC  _mc_bip
_mc_bip:
        jp      $C060           ; BEEP
