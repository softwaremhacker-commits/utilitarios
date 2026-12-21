; Biblioteca C do MC-1000 - ponto flutuante do BASIC (FAC MBF32)
; Rotinas internas da ROM, mesmos enderecos na original, A e B.
; FAC em $03BF-$03C2. Preparado por Marcelo Coelho Silva.
        SECTION code_clib

; --- internos -------------------------------------------------------
; HL = destino: grava o FAC (4 bytes) no destino. Destroi BC/DE/HL.
real_grava:
        ex      de,hl
        ld      hl,$03BF
        ld      bc,4
        ldir
        ret

; Pega ponteiro de argumento: entrada A = deslocamento de SP,
; saida HL = ponteiro. Destroi DE.
; (usado so onde o deslocamento ja inclui os pushes feitos)
real_arg:
        ld      l,a
        ld      h,0
        add     hl,sp
        inc     hl              ; +2 pelo endereco de retorno desta chamada
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ex      de,hl
        ret

real_erro6:
        pop     hl              ; descarta o destino empilhado
        ld      hl,6
        ret

real_de_inteiro_corpo:            ; (destino, valor)
        ld      a,6
        call    real_arg
        push    hl              ; destino
        ld      hl,6            ; valor, +2 push +2 wrapper
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = valor
        ld      a,d
        add     a,a
        sbc     a,a
        ld      c,a             ; CDE = inteiro de 24 bits com sinal
        ld      b,$98
        call    $ECEA           ; inteiro -> FAC
        pop     hl
        jp      real_grava

real_para_inteiro_corpo:          ; fastcall: HL = valor
        call    $ED11           ; FAC = (HL)
        call    $DEF0           ; FAC -> inteiro (piso), DE = resultado
        ex      de,hl
        ret

real_somar_corpo:                 ; (destino, a, b)
        ld      a,8
        call    real_arg
        push    hl
        ld      a,8             ; a em SP+4, +2 do push
        call    real_arg
        call    $ED11           ; FAC = a
        ld      a,6             ; b em SP+2, +2 do push
        call    real_arg
        call    $ED22           ; BCDE = b
        call    $EA9A           ; FADD: FAC += BCDE
        pop     hl
        call    real_grava
        ld      hl,0
        ret

real_subtrair_corpo:              ; (destino, a, b)
        ld      a,8
        call    real_arg
        push    hl
        ld      a,6             ; b
        call    real_arg
        call    $ED11           ; FAC = b
        ld      a,8             ; a
        call    real_arg        ; HL = a
        call    $EA91           ; FSUB: FAC = (HL) - FAC
        pop     hl
        call    real_grava
        ld      hl,0
        ret

real_multiplicar_corpo:           ; (destino, a, b)
        ld      a,8
        call    real_arg
        push    hl
        ld      a,8
        call    real_arg
        call    $ED11           ; FAC = a
        ld      a,6
        call    real_arg
        call    $ED22           ; BCDE = b
        call    $EBCF           ; FMUL: FAC *= BCDE
        pop     hl
        call    real_grava
        ld      hl,0
        ret

real_dividir_corpo:               ; (destino, a, b)
        ld      a,8
        call    real_arg
        push    hl
        ld      a,6             ; b (divisor)
        call    real_arg
        call    $ED11           ; FAC = b
        call    $ECD3           ; SIGN
        or      a
        jp      z,real_erro6    ; divisao por zero
        ld      a,8             ; a (dividendo)
        call    real_arg
        call    $ED22           ; BCDE = a
        call    $EC2D           ; FDIV: FAC = BCDE / FAC
        pop     hl
        call    real_grava
        ld      hl,0
        ret

real_comparar_corpo:              ; (a, b)
        ld      a,6
        call    real_arg
        call    $ED11           ; FAC = a
        ld      a,4
        call    real_arg
        call    $ED22           ; BCDE = b
        call    $ED4D           ; FCOMP: A = 1, 0 ou -1
        ld      l,a
        add     a,a
        sbc     a,a
        ld      h,a
        ret

real_sinal_corpo:                 ; fastcall: HL = valor
        call    $ED11
        call    $ECD3           ; SIGN
        ld      l,a
        add     a,a
        sbc     a,a
        ld      h,a
        ret

; Unarias (destino, valor): entrada com HL = rotina da ROM.
; Nao usar direto; cada funcao abaixo prepara e salta para ca.
real_unaria:
        push    hl              ; rotina
        ld      a,8             ; destino em SP+4, +2 do push
        call    real_arg
        push    hl              ; destino
        ld      a,8             ; valor em SP+2, +4 dos pushes
        call    real_arg
        call    $ED11           ; FAC = valor
        pop     de              ; DE = destino
        pop     hl              ; HL = rotina
        push    de
        call    real_chama_hl
        pop     hl
        call    real_grava
        ld      hl,0
        ret
real_chama_hl:
        jp      (hl)

real_absoluto_corpo:
        ld      hl,$ECF8        ; ABS
        jp      real_unaria

real_parte_inteira_corpo:
        ld      hl,$EDA5        ; INT (piso)
        jp      real_unaria

real_exp_corpo:
        ld      hl,$EFCE        ; EXP
        jp      real_unaria

real_seno_corpo:
        ld      hl,$F0D8        ; SIN
        jp      real_unaria

real_cosseno_corpo:
        ld      hl,$F0D2        ; COS
        jp      real_unaria

real_tangente_corpo:
        ld      hl,$F139        ; TAN
        jp      real_unaria

real_arcotangente_corpo:
        ld      hl,$F14E        ; ATN
        jp      real_unaria

real_raiz_corpo:                  ; (destino, valor), valor >= 0
        ld      a,6
        call    real_arg
        push    hl
        ld      a,6             ; valor em SP+2, +2 do push
        call    real_arg
        call    $ED11
        call    $ECD3           ; SIGN
        cp      -1
        jp      z,real_erro6
        call    $EF81           ; SQR
        pop     hl
        call    real_grava
        ld      hl,0
        ret

real_log_corpo:                   ; (destino, valor), valor > 0
        ld      a,6
        call    real_arg
        push    hl
        ld      a,6
        call    real_arg
        call    $ED11
        call    $ECD3
        cp      1
        jp      nz,real_erro6
        call    $EB8E           ; LOG
        pop     hl
        call    real_grava
        ld      hl,0
        ret

real_potencia_corpo:              ; (destino, base, expoente)
        ld      a,8
        call    real_arg
        push    hl
        ld      a,8             ; base
        call    real_arg
        call    $ED11           ; FAC = base
        call    $ECD3
        or      a
        jr      nz,pot_ok       ; base != 0
        ld      a,6             ; expoente
        call    real_arg
        call    $ED11           ; FAC = expoente
        call    $ECD3
        cp      1
        jp      nz,real_erro6   ; 0 elevado a <= 0
pot_ok:
        ld      a,6             ; expoente
        call    real_arg
        call    $ED11           ; FAC = expoente
        ld      a,8             ; base
        call    real_arg
        call    $ED22           ; BCDE = base
        call    $EF8C           ; POWER: FAC = BCDE ^ FAC
        pop     hl
        call    real_grava
        ld      hl,0
        ret

real_aleatorio_corpo:             ; fastcall: HL = destino
        push    hl
        ld      hl,real_um
        call    $ED11           ; FAC = 1 (avanca o RND)
        call    $F05E           ; RND
        pop     hl
        jp      real_grava

real_semear_aleatorio_corpo:      ; (destino, semente negativa)
        ld      a,6
        call    real_arg
        push    hl
        ld      a,6
        call    real_arg
        call    $ED11           ; FAC = semente
        call    $ECD3
        cp      -1
        jp      nz,real_erro6
        call    $F05E           ; RND semeia
        pop     hl
        call    real_grava
        ld      hl,0
        ret

real_de_texto_corpo:              ; (destino, texto)
        ld      a,4
        call    real_arg
        push    hl              ; texto
        ld      a,8             ; destino em SP+4, +2 do push
        call    real_arg
        push    hl              ; destino
        ld      a,8             ; texto em SP+2, +4 dos pushes
        call    real_arg        ; HL = texto
        ld      a,(hl)
        cp      '0'
        jr      c,texto_sem_digito
        cp      '9'+1
        jr      nc,texto_sem_digito
        scf                     ; carry = primeiro caractere e digito
        jr      texto_chama
texto_sem_digito:
        or      a
texto_chama:
        call    $EDEF           ; PARSE_NUMBER, HL = fim do numero
        pop     de              ; DE = destino
        push    hl              ; fim
        ex      de,hl
        call    real_grava
        pop     hl              ; fim
        pop     de              ; texto
        or      a
        sbc     hl,de           ; caracteres consumidos
        ret

real_para_texto_corpo:            ; (valor, buffer)
        ld      a,6
        call    real_arg
        call    $ED11           ; FAC = valor
        call    $EE96           ; FAC_TO_STR, HL = $03C4 terminado em 0
        push    hl
        ld      a,6             ; buffer em SP+2, +2 do push
        call    real_arg
        ex      de,hl           ; DE = buffer
        pop     hl              ; HL = texto da ROM
        push    de
texto_copia:
        ld      a,(hl)
        ld      (de),a
        inc     hl
        inc     de
        or      a
        jr      nz,texto_copia
        pop     hl              ; devolve o buffer
        ret

real_um:
        defb    0,0,0,$81       ; 1.0 em MBF32

; --- wrappers publicos: salvam/restauram $0300-$03D4 ----------------
; Em modo de jogo o programa ocupa $0100 em diante, inclusive a area
; do BASIC ($0300-$03D4) onde moram FAC e buffer de impressao. Sem
; salvar, uma operacao real escreveria por cima do codigo do programa.
        PUBLIC  _mc_real_de_inteiro
_mc_real_de_inteiro:
        call    mc_real_salva_area
        call    real_de_inteiro_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_para_inteiro
_mc_real_para_inteiro:
        push    hl
        call    mc_real_salva_area
        pop     hl
        call    real_para_inteiro_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_somar
_mc_real_somar:
        call    mc_real_salva_area
        call    real_somar_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_subtrair
_mc_real_subtrair:
        call    mc_real_salva_area
        call    real_subtrair_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_multiplicar
_mc_real_multiplicar:
        call    mc_real_salva_area
        call    real_multiplicar_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_dividir
_mc_real_dividir:
        call    mc_real_salva_area
        call    real_dividir_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_comparar
_mc_real_comparar:
        call    mc_real_salva_area
        call    real_comparar_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_sinal
_mc_real_sinal:
        push    hl
        call    mc_real_salva_area
        pop     hl
        call    real_sinal_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_raiz
_mc_real_raiz:
        call    mc_real_salva_area
        call    real_raiz_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_log
_mc_real_log:
        call    mc_real_salva_area
        call    real_log_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_potencia
_mc_real_potencia:
        call    mc_real_salva_area
        call    real_potencia_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_aleatorio
_mc_real_aleatorio:
        push    hl
        call    mc_real_salva_area
        pop     hl
        call    real_aleatorio_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_semear_aleatorio
_mc_real_semear_aleatorio:
        call    mc_real_salva_area
        call    real_semear_aleatorio_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_de_texto
_mc_real_de_texto:
        call    mc_real_salva_area
        call    real_de_texto_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_para_texto
_mc_real_para_texto:
        call    mc_real_salva_area
        call    real_para_texto_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_seno
_mc_real_seno:
        call    mc_real_salva_area
        call    real_seno_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_cosseno
_mc_real_cosseno:
        call    mc_real_salva_area
        call    real_cosseno_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_exp
_mc_real_exp:
        call    mc_real_salva_area
        call    real_exp_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_tangente
_mc_real_tangente:
        call    mc_real_salva_area
        call    real_tangente_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_absoluto
_mc_real_absoluto:
        call    mc_real_salva_area
        call    real_absoluto_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_arcotangente
_mc_real_arcotangente:
        call    mc_real_salva_area
        call    real_arcotangente_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret
        PUBLIC  _mc_real_parte_inteira
_mc_real_parte_inteira:
        call    mc_real_salva_area
        call    real_parte_inteira_corpo
        push    hl
        call    mc_real_restaura_area
        pop     hl
        ret

        PUBLIC  mc_real_salva_area
mc_real_salva_area:
        ld      a,i             ; IFF2 no flag de paridade
        jp      po,salva_di
        di
        ld      a,1
        jr      salva_iff
salva_di:
        xor     a
salva_iff:
        ld      (real_iff),a
        push    hl
        push    de
        push    bc
        ld      hl,$0300
        ld      de,real_area_salva
        ld      bc,$00D5        ; $0300-$03D4 = 213 bytes
        ldir
        ld      hl,$D792        ; modelo da area do BASIC na ROM
        ld      de,$0300
        ld      bc,$0080        ; $0300-$037F: trampolins/divisao/RND
        ldir
        ld      hl,$0380        ; $0380-$03D4 zerado: FAC/buffer limpos
        ld      de,$0381
        ld      bc,$0054
        ld      (hl),0
        ldir
        pop     bc
        pop     de
        pop     hl
        ret

        PUBLIC  mc_real_restaura_area
mc_real_restaura_area:
        push    hl
        push    de
        push    bc
        ld      hl,real_area_salva
        ld      de,$0300
        ld      bc,$00D5
        ldir
        pop     bc
        pop     de
        pop     hl
        ld      a,(real_iff)
        or      a
        ret     z
        ei
        ret

        SECTION bss_clib
real_iff:
        defs    1
real_area_salva:
        defs    213
