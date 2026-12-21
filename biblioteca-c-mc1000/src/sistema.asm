; Biblioteca C do MC-1000 - sistema (tabela $C000)
; Preparado por Marcelo Coelho Silva.
        SECTION code_clib

        PUBLIC  _mc_reiniciar
_mc_reiniciar:
        jp      $C000           ; RESET, nao retorna

        PUBLIC  _mc_sair_para_basic
_mc_sair_para_basic:
        jp      $C003           ; EXIT, nao retorna

        PUBLIC  _mc_esperar
_mc_esperar:                    ; fastcall: HL = contagem
        ld      b,h
        ld      c,l
        jp      $C048           ; DELAY, BC = contagem
