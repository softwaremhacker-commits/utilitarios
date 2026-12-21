; Biblioteca C do MC-1000 - teclado e texto (tabela $C000)
; Preparado por Marcelo Coelho Silva.
        SECTION code_clib

        PUBLIC  _mc_tecla
_mc_tecla:
        call    $C006           ; KEY, A = codigo
        ld      l,a
        ld      h,0
        ret

        PUBLIC  _mc_tecla_sem_espera
_mc_tecla_sem_espera:
        call    $C009           ; KEY?, A = $FF ou 0
        ld      l,a
        ld      h,0
        ret

        PUBLIC  _mc_varrer_teclado
_mc_varrer_teclado:
        call    $C027           ; KEY_SCAN, A = $FF ou 0
        ld      l,a
        ld      h,0
        ret

        PUBLIC  _mc_imprimir_caractere
_mc_imprimir_caractere:         ; fastcall: L = caractere
        ld      c,l
        jp      $C00C           ; PUTCHAR, C = caractere

        PUBLIC  _mc_imprimir_texto
_mc_imprimir_texto:             ; fastcall: HL = texto
        jp      $C018           ; PRINT_STR, HL = texto terminado em 0

        PUBLIC  _mc_editar_linha
_mc_editar_linha:               ; fastcall: HL = buffer do chamador
        push    hl
        call    $C01E           ; LINE_EDITOR, linha em $0200
        pop     de              ; DE = buffer
        push    af              ; guarda carry (CTRL-C)
        ld      hl,$0200
        ld      bc,255
        ldir                    ; copia ate 255 bytes (linha + zero)
        pop     af
        ld      hl,0
        ret     nc
        inc     l               ; 1 se CTRL-C
        ret

        PUBLIC  _mc_tela_texto
_mc_tela_texto:
        jp      $C021           ; HOME
