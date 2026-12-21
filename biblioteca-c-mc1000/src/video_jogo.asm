; Biblioteca C do MC-1000 - video e modo de jogo (tabela $C000)
; Preparado por Marcelo Coelho Silva.
        SECTION code_clib

        PUBLIC  _mc_vram_limpar
_mc_vram_limpar:                ; fastcall: L = byte
        ld      b,l
        jp      $C030           ; VRAM_CLEAR, B = byte

        PUBLIC  _mc_vram_preencher
_mc_vram_preencher:             ; (inicio, byte)
        ld      hl,4
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = inicio
        ld      hl,2
        add     hl,sp
        ld      b,(hl)          ; B = byte
        ex      de,hl           ; HL = inicio
        jp      $C033           ; VRAM_FILL

        PUBLIC  _mc_desenhar_5linhas
_mc_desenhar_5linhas:           ; (fonte, vram)
        ld      hl,4
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = fonte
        push    de
        ld      hl,4            ; arg2 em SP+2, +2 do push
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ex      de,hl           ; HL = vram
        pop     de              ; DE = fonte
        jp      $C036           ; DRAW_5LINES

        PUBLIC  _mc_tela_placar
_mc_tela_placar:
        jp      $C039           ; SCORE_SCREEN

        PUBLIC  _mc_desenhar_numero
_mc_desenhar_numero:            ; (valor, fundo)
        ld      hl,4
        add     hl,sp
        ld      a,(hl)          ; A = valor
        ld      hl,2
        add     hl,sp
        ld      c,(hl)          ; C = fundo
        jp      $C03C           ; DRAW_NUMBER

        PUBLIC  _mc_desenhar_placar
_mc_desenhar_placar:            ; (valor, vram, fundo)
        ld      hl,6
        add     hl,sp
        ld      a,(hl)          ; A = valor
        push    af
        ld      hl,6            ; arg2 em SP+4, +2 do push
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = vram
        ld      hl,4            ; arg3 em SP+2, +2 do push
        add     hl,sp
        ld      c,(hl)          ; C = fundo
        pop     af
        jp      $C03F           ; DRAW_SCORE_NUM

        PUBLIC  _mc_desenhar_digito
_mc_desenhar_digito:            ; (digito, vram, fundo)
        ld      hl,6
        add     hl,sp
        ld      b,(hl)          ; B = digito
        push    bc
        ld      hl,6
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = vram
        ld      hl,4
        add     hl,sp
        ld      c,(hl)          ; C = fundo
        pop     hl
        ld      b,h             ; B = digito (estava no byte alto)
        jp      $C042           ; DRAW_DIGIT

        PUBLIC  _mc_desenhar_numero2
_mc_desenhar_numero2:           ; (valor, vram, fundo, mostra_zero)
        ld      hl,8
        add     hl,sp
        ld      a,(hl)          ; A = valor
        push    af
        ld      hl,8            ; arg2 em SP+6, +2 do push
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = vram
        push    de
        ld      hl,8            ; arg3 em SP+4, +4 dos pushes
        add     hl,sp
        ld      c,(hl)          ; C = fundo
        ld      hl,6            ; arg4 em SP+2, +4 dos pushes
        add     hl,sp
        ld      a,(hl)
        or      a
        ld      h,0
        jr      z,num2_sem_zero
        inc     h               ; H != 0 mostra o zero
num2_sem_zero:
        pop     de
        pop     af
        jp      $C057           ; DRAW_NUMBER2

        PUBLIC  _mc_desenhar_forma
_mc_desenhar_forma:             ; (vram, lista)
        ld      hl,4
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        push    de              ; vram
        ld      hl,4
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = lista
        pop     hl              ; HL = vram
        jp      $C051           ; SHAPE

        PUBLIC  _mc_desenhar_forma_colisao
_mc_desenhar_forma_colisao:     ; (vram, lista)
        ld      hl,4
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        push    de
        ld      hl,4
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        pop     hl
        call    $C054           ; SHAPE_COLL, COLLISION em $0125
        ld      a,($0125)
        ld      l,a
        ld      h,0
        ret

        PUBLIC  _mc_topico_jogo
_mc_topico_jogo:                ; fastcall: L = tecla
        ld      a,l
        jp      $C045           ; GAME_TOPIC (CTRL-H nao retorna)

        PUBLIC  _mc_tela_recordes
_mc_tela_recordes:
        jp      $C04B           ; RECORD_SCREEN, nao retorna

        PUBLIC  _mc_registrar_recorde
_mc_registrar_recorde:
        jp      $C04E           ; RECORD_ADD
