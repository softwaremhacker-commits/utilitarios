; Biblioteca C do MC-1000 - ROM B (PL48) via despachante B_EXT $C14E
; Preparado por Marcelo Coelho Silva.
        SECTION code_clib

; --- internos -------------------------------------------------------
; Carry = 1 se a assinatura do B_EXT confere. Destroi A/DE/HL.
mc_b_assinatura:
        ld      hl,$C14E
        ld      a,(hl)
        cp      $CD
        jr      nz,assinatura_nao
        inc     hl
        ld      a,(hl)
        cp      $A5
        jr      nz,assinatura_nao
        inc     hl
        ld      a,(hl)
        cp      $FF
        jr      nz,assinatura_nao
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = despachante no banco 1
        inc     hl
        ld      a,(hl)
        cp      $C9
        jr      nz,assinatura_nao
        ld      a,d
        cp      $D0
        jr      c,assinatura_nao ; abaixo de $D000
        cp      $F2             ; carry = 1 se alto <= $F1
        ret
assinatura_nao:
        or      a               ; carry = 0
        ret

; A = funcao, demais registradores ja preparados. Confere a
; assinatura e salta para o B_EXT; sem ROM B devolve A = 6.
mc_b_chama:
        push    af
        push    bc
        push    de
        push    hl
        call    mc_b_assinatura
        jr      nc,mc_b_sem_rom
        ; Salva $0280-$03D4: em modo de jogo e codigo do programa,
        ; mas o driver usa IOBUF ($0280), mailbox ($02D0) e a area
        ; do BASIC ($0300). Restaura tudo na volta; o estado da
        ; mailbox fica guardado na biblioteca entre chamadas.
        ld      hl,$0280
        ld      de,mc_b_area_salva
        ld      bc,$0155        ; 341 bytes
        ldir
        ld      hl,$0280        ; IOBUF zerado
        ld      de,$0281
        ld      bc,$004F
        ld      (hl),0
        ldir
        ld      a,(mc_b_mailbox_ok)
        or      a
        jr      z,chama_mailbox_zero
        ld      hl,mc_b_mailbox
        ld      de,$02D0
        ld      bc,$0030
        ldir
        jr      chama_area_basic
chama_mailbox_zero:
        ld      hl,$02D0
        ld      de,$02D1
        ld      bc,$002F
        ld      (hl),0
        ldir
chama_area_basic:
        ld      hl,$D792        ; modelo da area do BASIC na ROM
        ld      de,$0300
        ld      bc,$0080
        ldir
        ld      hl,$0380
        ld      de,$0381
        ld      bc,$0054
        ld      (hl),0
        ldir
        pop     hl
        pop     de
        pop     bc
        pop     af
        call    $C14E
        push    af
        push    bc
        push    de
        push    hl
        ld      hl,$02D0        ; guarda o estado da mailbox
        ld      de,mc_b_mailbox
        ld      bc,$0030
        ldir
        ld      a,1
        ld      (mc_b_mailbox_ok),a
        ld      hl,mc_b_area_salva
        ld      de,$0280
        ld      bc,$0155
        ldir
        pop     hl
        pop     de
        pop     bc
        pop     af
        ret
mc_b_sem_rom:
        pop     hl
        pop     de
        pop     bc
        pop     af
        ld      a,6
        or      a               ; carry = 0 (sem estouro)
        ret

; Devolve HL = A (status sem sinal). Chamar com A = status.
mc_b_status:
        ld      l,a
        ld      h,0
        ret

        PUBLIC  _mc_b_inicializar
_mc_b_inicializar:
        call    mc_b_assinatura
        ld      hl,6
        ret     nc
        xor     a
        ld      (mc_b_mailbox_ok),a
        ld      ($003C),a       ; cur_file
        ld      ($003D),a       ; seq_slot
        ld      ($0128),a       ; PR#0
        ld      ($01FB),a       ; pushback serial
        ld      ($01FD),a       ; enumeracao B_EXT inativa
        ld      hl,$0040        ; file2/file_size/in_tmp
        ld      de,$0041
        ld      bc,$002F
        ld      (hl),a
        ldir
        ld      hl,$00CD        ; contexto/vars SD
        ld      de,$00CE
        ld      bc,$0022
        ld      (hl),a
        ldir
        ld      hl,$019B        ; texto/nome/cwd/file1
        ld      de,$019C
        ld      bc,$005F
        ld      (hl),a
        ldir
        ld      hl,0
        ret

        PUBLIC  _mc_eh_rom_b
_mc_eh_rom_b:
        call    mc_b_assinatura
        ld      hl,0
        ret     nc
        inc     l
        ret

        PUBLIC  _mc_b_versao
_mc_b_versao:
        xor     a               ; funcao $00 info
        call    mc_b_chama
        or      a
        ld      hl,0
        ret     nz
        ld      h,b             ; B = versao maior
        ld      l,c             ; C = versao menor
        ret

        PUBLIC  _mc_b_capacidades
_mc_b_capacidades:
        xor     a
        call    mc_b_chama
        or      a
        ld      hl,0
        ret     nz
        ld      l,d             ; D = capacidades
        ret

; --- SD: abrir/fechar ----------------------------------------------
; (slot, nome): B = slot, HL = nome, A = funcao em mc_b_abrir
mc_b_abrir:
        push    af
        ld      hl,6            ; slot em SP+4, +2 do push
        add     hl,sp
        ld      b,(hl)
        ld      hl,4            ; nome em SP+2, +2 do push
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ex      de,hl           ; HL = nome
        pop     af
        call    mc_b_chama
        jp      mc_b_status

        PUBLIC  _mc_sd_abrir_leitura
_mc_sd_abrir_leitura:
        ld      a,$10
        jp      mc_b_abrir

        PUBLIC  _mc_sd_abrir_escrita
_mc_sd_abrir_escrita:
        ld      a,$11
        jp      mc_b_abrir

; (slot, buffer, bytes): B = slot, HL = buffer, DE = bytes
; Devolve BC transferidos ou status negativo.
mc_b_transfere:
        push    af
        ld      hl,8            ; slot em SP+6, +2 do push
        add     hl,sp
        ld      b,(hl)
        ld      hl,6            ; buffer em SP+4, +2 do push
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        push    de              ; buffer
        ld      hl,6            ; bytes em SP+2, +4 dos pushes
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = bytes
        pop     hl              ; HL = buffer
        pop     af
        call    mc_b_chama
        or      a
        jr      nz,transfere_erro
        ld      h,b
        ld      l,c             ; HL = transferidos
        ret
transfere_erro:
        neg
        ld      l,a
        ld      h,$FF
        ret

        PUBLIC  _mc_sd_ler
_mc_sd_ler:
        ld      a,$12
        jp      mc_b_transfere

        PUBLIC  _mc_sd_gravar
_mc_sd_gravar:
        ld      a,$13
        jp      mc_b_transfere

        PUBLIC  _mc_sd_fechar
_mc_sd_fechar:                  ; fastcall: L = slot
        ld      b,l
        ld      a,$14
        call    mc_b_chama
        jp      mc_b_status

        PUBLIC  _mc_sd_fechar_todos
_mc_sd_fechar_todos:
        ld      a,$15
        call    mc_b_chama
        jp      mc_b_status

        PUBLIC  _mc_sd_posicionar
_mc_sd_posicionar:              ; (slot, posicao, efetiva)
        ld      hl,8
        add     hl,sp
        ld      b,(hl)          ; B = slot
        ld      hl,4
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        push    de              ; posicao baixa
        ld      hl,8            ; posicao alta em SP+6, +2 do push
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = posicao alta
        pop     hl              ; HL = posicao baixa
        ld      a,$16
        call    mc_b_chama      ; HL/DE = posicao efetiva
        push    af              ; status
        push    hl
        push    de
        ld      hl,8            ; efetiva em SP+2, +6 dos pushes
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = ponteiro efetiva
        ld      a,e
        or      d
        jr      z,pos_sem_efetiva
        pop     bc              ; BC = efetiva alta
        pop     hl              ; HL = efetiva baixa
        push    bc
        ld      a,l
        ld      (de),a
        inc     de
        ld      a,h
        ld      (de),a
        inc     de
        pop     bc
        ld      a,c
        ld      (de),a
        inc     de
        ld      a,b
        ld      (de),a
        jr      pos_fim
pos_sem_efetiva:
        pop     de
        pop     hl
pos_fim:
        pop     af
        jp      mc_b_status

        PUBLIC  _mc_sd_posicao_tamanho
_mc_sd_posicao_tamanho:         ; (slot, posicao, tamanho)
        ld      hl,6
        add     hl,sp
        ld      b,(hl)          ; B = slot
        ld      hl,mc_b_buffer8
        ld      a,$17
        call    mc_b_chama
        or      a
        jp      nz,mc_b_status
        push    af
        ld      hl,6            ; posicao em SP+4, +2 do push
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ld      a,e
        or      d
        jr      z,pos_tam
        ld      hl,mc_b_buffer8
        ld      bc,4
        ldir
pos_tam:
        ld      hl,4            ; tamanho em SP+2, +2 do push
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ld      a,e
        or      d
        jr      z,pos_fim2
        ld      hl,mc_b_buffer8+4
        ld      bc,4
        ldir
pos_fim2:
        pop     af
        jp      mc_b_status

        PUBLIC  _mc_sd_enumerar_primeiro
_mc_sd_enumerar_primeiro:       ; fastcall: HL = registro
        ld      a,$18
        call    mc_b_chama
        jp      mc_b_status

        PUBLIC  _mc_sd_enumerar_proximo
_mc_sd_enumerar_proximo:
        ld      a,$19
        call    mc_b_chama
        jp      mc_b_status

        PUBLIC  _mc_sd_apagar
_mc_sd_apagar:                  ; fastcall: HL = nome
        ld      a,$1A
        call    mc_b_chama
        jp      mc_b_status

        PUBLIC  _mc_sd_criar_diretorio
_mc_sd_criar_diretorio:
        ld      a,$1B
        call    mc_b_chama
        jp      mc_b_status

        PUBLIC  _mc_sd_entrar_diretorio
_mc_sd_entrar_diretorio:
        ld      a,$1C
        call    mc_b_chama
        jp      mc_b_status

; fastcall HL = ponteiro unsigned long; A = funcao ja em mc_b_u32
mc_b_u32:
        push    af
        push    hl              ; ponteiro
        pop     de
        pop     af
        push    de
        call    mc_b_chama      ; HL = baixo, DE = alto
        push    af              ; status
        push    hl
        push    de
        ld      hl,6            ; ponteiro em SP+2, +6 dos pushes
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = ponteiro
        pop     bc              ; BC = alto
        pop     hl              ; HL = baixo
        ld      a,l
        ld      (de),a
        inc     de
        ld      a,h
        ld      (de),a
        inc     de
        ld      a,c
        ld      (de),a
        inc     de
        ld      a,b
        ld      (de),a
        pop     af
        pop     de              ; descarta o ponteiro
        jp      mc_b_status

        PUBLIC  _mc_sd_bytes_livres
_mc_sd_bytes_livres:
        ld      a,$1D
        jp      mc_b_u32

        PUBLIC  _mc_sd_contar_diretorio
_mc_sd_contar_diretorio:
        ld      a,$1E
        jp      mc_b_u32

        PUBLIC  _mc_sd_contar_cartao
_mc_sd_contar_cartao:
        ld      a,$1F
        jp      mc_b_u32

        PUBLIC  _mc_sd_slots_abertos
_mc_sd_slots_abertos:
        ld      a,$20
        call    mc_b_chama
        or      a
        ld      hl,0
        ret     nz
        ld      l,c             ; C = slots abertos
        ret

        PUBLIC  _mc_sd_modos_slots
_mc_sd_modos_slots:
        ld      a,$20
        call    mc_b_chama
        or      a
        ld      hl,0
        ret     nz
        ld      l,d             ; D = modos
        ret

        PUBLIC  _mc_sd_excluir
_mc_sd_excluir:                 ; fastcall: HL = caminho
        ld      a,$21
        call    mc_b_chama
        jp      mc_b_status

; (origem, destino): HL = origem, DE = destino, A em mc_b_dois_nomes
mc_b_dois_nomes:
        push    af
        ld      hl,6            ; origem em SP+4, +2 do push
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        push    de              ; origem
        ld      hl,6            ; destino em SP+2, +4 dos pushes
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = destino
        pop     hl              ; HL = origem
        pop     af
        call    mc_b_chama
        jp      mc_b_status

        PUBLIC  _mc_sd_renomear
_mc_sd_renomear:
        ld      a,$22
        jp      mc_b_dois_nomes

        PUBLIC  _mc_sd_copiar
_mc_sd_copiar:
        ld      a,$23
        jp      mc_b_dois_nomes

        PUBLIC  _mc_sd_mover
_mc_sd_mover:
        ld      a,$24
        jp      mc_b_dois_nomes

        PUBLIC  _mc_sd_consultar
_mc_sd_consultar:               ; (padrao, quantidade)
        ld      hl,4
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ex      de,hl           ; HL = padrao
        ld      a,$25
        call    mc_b_chama      ; C = quantidade saturada
        push    af
        push    bc
        ld      hl,6            ; quantidade em SP+2, +4 dos pushes
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ld      a,e
        or      d
        jr      z,consulta_fim
        pop     bc
        push    bc
        ld      a,c
        ld      (de),a
        inc     de
        xor     a
        ld      (de),a
consulta_fim:
        pop     bc
        pop     af
        jp      mc_b_status

; --- E/S da placa ----------------------------------------------------
        PUBLIC  _mc_es
_mc_es:                         ; (funcao, argumento, argumento2, valor, valor2)
        ld      hl,10
        add     hl,sp
        ld      b,(hl)          ; B = funcao mailbox
        ld      hl,8
        add     hl,sp
        ld      c,(hl)          ; C = argumento
        ld      hl,6
        add     hl,sp
        ld      d,(hl)          ; D = argumento2
        ld      a,$28
        call    mc_b_chama      ; A = resultado, C = valor, D = valor2
        push    af
        push    bc
        push    de
        ld      hl,10           ; valor em SP+4, +6 dos pushes
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ld      a,e
        or      d
        jr      z,es_valor2
        pop     bc              ; BC = valor2 (D estava em B)
        pop     hl              ; HL = valor (C estava em L)
        push    hl
        push    bc
        ld      a,l
        ld      (de),a
        inc     de
        xor     a
        ld      (de),a
es_valor2:
        ld      hl,8            ; valor2 em SP+2, +6 dos pushes
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ld      a,e
        or      d
        jr      z,es_fim
        pop     bc
        push    bc
        ld      a,b             ; B = valor2
        ld      (de),a
        inc     de
        xor     a
        ld      (de),a
es_fim:
        pop     de
        pop     bc
        pop     af
        jp      mc_b_status

; --- Texto COLUMN -----------------------------------------------------
        PUBLIC  _mc_coluna80
_mc_coluna80:
        ld      a,$30
        call    mc_b_chama
        jp      mc_b_status

        PUBLIC  _mc_coluna32
_mc_coluna32:
        ld      a,$31
        call    mc_b_chama
        jp      mc_b_status

        PUBLIC  _mc_coluna_desligar
_mc_coluna_desligar:
        ld      a,$32
        call    mc_b_chama
        jp      mc_b_status

        PUBLIC  _mc_cursor_ler
_mc_cursor_ler:                 ; (linha, coluna, linhas, colunas)
        ld      a,$33
        call    mc_b_chama      ; B=linha C=coluna D=linhas E=colunas
        push    af
        push    bc
        push    de
        ld      hl,14           ; linha em SP+8, +6 dos pushes
        add     hl,sp
        call    mc_cursor_grava_b
        ld      hl,12           ; coluna em SP+6, +6
        add     hl,sp
        call    mc_cursor_grava_c
        ld      hl,10           ; linhas em SP+4, +6
        add     hl,sp
        call    mc_cursor_grava_d
        ld      hl,8            ; colunas em SP+2, +6
        add     hl,sp
        call    mc_cursor_grava_e
        pop     de
        pop     bc
        pop     af
        jp      mc_b_status

; HL aponta o ponteiro do chamador na pilha; grava o byte indicado
; (dos registradores empilhados em SP+2=DE, SP+4=BC) se nao for nulo.
; Entrada pelo rotulo conforme o byte. Preserva a pilha.
mc_cursor_grava_b:
        ld      a,5             ; B esta em SP+5 (ret2 + DE2 + C1)
        jr      mc_cursor_grava
mc_cursor_grava_c:
        ld      a,4
        jr      mc_cursor_grava
mc_cursor_grava_d:
        ld      a,3
        jr      mc_cursor_grava
mc_cursor_grava_e:
        ld      a,2
mc_cursor_grava:
        push    hl              ; endereco do ponteiro na pilha
        ld      l,a
        ld      h,0
        add     hl,sp
        inc     hl              ; +2 do push (retorno ja contado)
        inc     hl
        ld      a,(hl)          ; A = byte
        pop     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)          ; DE = ponteiro do chamador
        ld      l,a
        ld      a,e
        or      d
        ret     z
        ld      a,l
        ld      (de),a
        inc     de
        xor     a
        ld      (de),a
        ret

        PUBLIC  _mc_cursor_posicionar
_mc_cursor_posicionar:          ; (linha, coluna)
        ld      hl,4
        add     hl,sp
        ld      b,(hl)          ; B = linha
        ld      hl,2
        add     hl,sp
        ld      c,(hl)          ; C = coluna
        ld      a,$34
        call    mc_b_chama
        jp      mc_b_status

; --- Inteiros de 32 bits ----------------------------------------------
        PUBLIC  _mc_i32_estouro
        PUBLIC  _mc_i32_erro

; A = funcao $40-$44; argumentos (a, b) long na pilha do chamador.
mc_i32_binaria:
        push    af
        ld      hl,8            ; a em SP+6, +2 do push
        add     hl,sp
        ld      de,mc_i32_a
        ld      bc,4
        ldir
        ld      hl,4            ; b em SP+2, +2 do push
        add     hl,sp
        ld      de,mc_i32_b
        ld      bc,4
        ldir
        ld      hl,mc_i32_destino
        ld      de,mc_i32_a
        ld      bc,mc_i32_b
        pop     af
        call    mc_b_chama      ; carry = estouro, A = status
        ld      (_mc_i32_erro),a
        jr      c,i32_estourou
        xor     a
        jr      i32_grava_estouro
i32_estourou:
        ld      a,1
i32_grava_estouro:
        ld      (_mc_i32_estouro),a
        ld      hl,(mc_i32_destino)
        ld      de,(mc_i32_destino+2)
        ret

        PUBLIC  _mc_i32_somar
_mc_i32_somar:
        ld      a,$40
        jp      mc_i32_binaria

        PUBLIC  _mc_i32_subtrair
_mc_i32_subtrair:
        ld      a,$41
        jp      mc_i32_binaria

        PUBLIC  _mc_i32_multiplicar
_mc_i32_multiplicar:
        ld      a,$42
        jp      mc_i32_binaria

        PUBLIC  _mc_i32_dividir
_mc_i32_dividir:
        ld      a,$43
        jp      mc_i32_binaria

        PUBLIC  _mc_i32_resto
_mc_i32_resto:
        ld      a,$44
        jp      mc_i32_binaria

        PUBLIC  _mc_i32_comparar
_mc_i32_comparar:               ; (a, b) long
        ld      hl,6
        add     hl,sp
        ld      de,mc_i32_a
        ld      bc,4
        ldir
        ld      hl,2
        add     hl,sp
        ld      de,mc_i32_b
        ld      bc,4
        ldir
        ld      de,mc_i32_a
        ld      bc,mc_i32_b
        ld      a,$45
        call    mc_b_chama      ; B = -1, 0 ou 1
        ld      (_mc_i32_erro),a
        xor     a
        ld      (_mc_i32_estouro),a
        ld      a,b
        ld      l,a
        add     a,a
        sbc     a,a
        ld      h,a
        ret

        PUBLIC  _mc_i32_negar
_mc_i32_negar:                  ; (a) long
        ld      hl,2
        add     hl,sp
        ld      de,mc_i32_a
        ld      bc,4
        ldir
        ld      hl,mc_i32_destino
        ld      de,mc_i32_a
        ld      a,$46
        call    mc_b_chama
        ld      (_mc_i32_erro),a
        jr      c,i32_neg_estourou
        xor     a
        jr      i32_neg_grava
i32_neg_estourou:
        ld      a,1
i32_neg_grava:
        ld      (_mc_i32_estouro),a
        ld      hl,(mc_i32_destino)
        ld      de,(mc_i32_destino+2)
        ret

        SECTION bss_clib
mc_b_mailbox_ok:
        defs    1
mc_b_mailbox:
        defs    48
mc_b_area_salva:
        defs    341
mc_b_buffer8:
        defs    8
mc_i32_destino:
        defs    4
mc_i32_a:
        defs    4
mc_i32_b:
        defs    4
_mc_i32_estouro:
        defs    1
_mc_i32_erro:
        defs    1
