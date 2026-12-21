; Biblioteca C do MC-1000 - matematica inteira (tabela $C000)
; Preparado por Marcelo Coelho Silva.
        SECTION code_clib

        PUBLIC  _mc_multiplicar8
_mc_multiplicar8:               ; (a, b): arg1 em SP+4, arg2 em SP+2
        ld      hl,4
        add     hl,sp
        ld      a,(hl)          ; A = a
        ld      hl,2
        add     hl,sp
        ld      c,(hl)          ; C = b
        jp      $C02A           ; MUL8, HL = produto

        PUBLIC  _mc_dividir16_8
_mc_dividir16_8:                ; (dividendo, divisor, resto)
        ld      hl,6            ; arg1 em SP+6
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = dividendo
        ld      hl,4            ; arg2 em SP+4
        add     hl,sp
        ld      c,(hl)          ; C = divisor
        ex      de,hl           ; HL = dividendo
        call    $C02D           ; DIV16_8, carry: L=quociente H=resto
        jr      nc,div_estouro
        ld      a,h             ; A = resto
        push    af
        ld      h,0             ; HL = quociente
        push    hl
        ld      hl,6            ; arg3 em SP+2, +4 dos pushes
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = ponteiro do resto
        pop     hl              ; quociente
        ld      a,e
        or      d
        jr      z,div_sem_resto
        pop     af              ; A = resto
        ld      (de),a
        ret
div_sem_resto:
        pop     af
        ret
div_estouro:
        ld      hl,-1
        ret
