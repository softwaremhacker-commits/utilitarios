; Biblioteca C do MC-1000 - extensao das ROMs A e B (vetores avulsos)
; Mesmos enderecos na A e na B. Nao roda na ROM original.
; Preparado por Marcelo Coelho Silva.
        SECTION code_clib

        PUBLIC  _mc_plotar_ponto
_mc_plotar_ponto:               ; (x, y)
        ld      hl,4
        add     hl,sp
        ld      a,(hl)          ; A = x
        ld      hl,2
        add     hl,sp
        ld      b,(hl)          ; B = y
        jp      $CCB7           ; PLOT_POINT

        PUBLIC  _mc_desenhar_linha
_mc_desenhar_linha:             ; (x1, y1, x2, y2)
        ld      hl,8
        add     hl,sp
        ld      a,(hl)          ; x1
        push    af
        ld      hl,8            ; y1 em SP+6, +2 do push
        add     hl,sp
        ld      a,(hl)          ; y1
        push    af
        ld      hl,8            ; x2 em SP+4, +4 dos pushes
        add     hl,sp
        ld      a,(hl)          ; A = x2
        ld      hl,6            ; y2 em SP+2, +4 dos pushes
        add     hl,sp
        ld      b,(hl)          ; B = y2
        pop     de              ; D = y1 (estava em A)
        pop     hl              ; H = x1
        ld      l,d             ; L = y1
        jp      $D48F           ; LINE_DRAW: H=x1 L=y1 A=x2 B=y2

        PUBLIC  _mc_grafico_limpar
_mc_grafico_limpar:
        jp      $D4D9           ; GFX_CLEAR

        PUBLIC  _mc_vram_mostrar
_mc_vram_mostrar:
        jp      $DB39           ; VRAM_SHOW

        PUBLIC  _mc_vram_esconder
_mc_vram_esconder:
        jp      $F8A4           ; VRAM_HIDE

        EXTERN  mc_real_salva_area
        EXTERN  mc_real_restaura_area

        PUBLIC  _mc_imprimir_inteiro
_mc_imprimir_inteiro:           ; fastcall: HL = valor sem sinal
        push    hl
        call    mc_real_salva_area
        pop     hl
        call    $FCFD           ; PRINT_INT (usa FAC/buffer em $03BF)
        jp      mc_real_restaura_area

        PUBLIC  _mc_tecla_agora
_mc_tecla_agora:
        ld      a,($011D)       ; PEEK(285): tecla pressionada
        or      a
        ld      hl,0
        ret     z
        ld      a,($011B)       ; PEEK(283): codigo
        ld      l,a
        ret

        PUBLIC  _mc_bip_tecla
_mc_bip_tecla:                  ; fastcall: HL = ligado
        ld      a,l
        or      h
        ld      a,0
        jr      z,bip_desliga
        inc     a
bip_desliga:
        ld      ($00F4),a       ; BEEP_FLAG, PEEK(244)
        ret
