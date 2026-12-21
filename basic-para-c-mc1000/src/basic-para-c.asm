; ============================================================
; BASIC PARA C - MC 1000
; Tradutor de programa BASIC tokenizado para codigo-fonte C
; (zcc +mc1000 + biblioteca mc1000a/mc1000b), rodando no
; proprio CCE MC-1000 em 16 KB ou 48 KB (PL48) de RAM.
;
; Assembly Z80 puro, modo de jogo, carregado por TLOAD
; (fita ou TLOAD "BASPARAC.BIN" no cartao): bloco em $0100,
; entrada em $0200. Interface grafica CG6 no mesmo estilo do
; Format SD (fonte 3x5, menu, teclado pela rotina KEY da ROM:
; teclado nativo e PS/2 da ROM B).
;
; Entrada: programa BASIC tokenizado da fita (bloco SAVE) ou
; do cartao SD na PL48/ROM B (arquivo .BAS, CH376S direto nas
; portas $08/$09). Na ROM A so a fita; sem PL48/cartao o menu
; avisa e as opcoes de SD nao travam.
; Saida: arquivo .C no cartao SD e/ou bloco em fita com o
; fonte C (CAS_SAVE), para gerar o WAV no PC/emulador.
;
; A RAM e detectada na partida (sonda com restauracao, ver
; detect_ram) e os tetos da tela se ajustam:
; MAPA 16 KB: $0200-$2EFF programa, $2F00 tabela de variaveis,
;   BASIC $3000 (max. 1024), fonte C $3400 (max. 2816),
;   pilha SP=$3FF0.
; MAPA 48 KB (PL48): programa/tabela/pilha iguais; BASIC
;   $A000 (max. 7936), fonte C $4000-$7FFF (max. 16384) --
;   fora da janela de VRAM $8000-$9FFF.
; Entrada ou saida acima do limite e recusada com mensagem,
; sem corromper (no SD o tamanho e conferido antes de ler;
; na fita, carregue so BASIC de ate o limite mostrado).
; Textos da interface/emissores em src/textos.txt e ajudantes
; do fonte gerado em src/ajudantes.txt; build.py comprime os
; dois (dicionario + LZ) p/ caber nos 16 KB.
;
; Preparado por Marcelo Coelho Silva
; ============================================================

CHDAT   equ $08                 ; CH376S: dados
CHCMD   equ $09                 ; CH376S: comando/status
PORT80  equ $80                 ; MC6847 + banco VRAM
VRAM    equ $8000               ; CG6 128x192, 32 bytes/linha
ROM_KEY equ $C006               ; KEY: espera apertar e soltar
ROM_KEYQ equ $C009              ; KEY?: nao bloqueia
ROM_COLD equ $C000              ; reset frio p/ o BASIC
CAS_NAME equ $C00F
CAS_SAVE equ $C012
CAS_DATA equ $C015

COL_VERDE   equ 0
COL_AMARELO equ 1
COL_AZUL    equ 2
COL_VERM    equ 3

VARTAB          equ $2F00               ; 16 entradas de 16 bytes
VAR_MAX         equ 16
BASICBUF        equ $3000
BASIC_MAX       equ 1024
OUTBUF          equ $3400
OUT_MAX         equ 2816
READBUF         equ $2F00               ; descarte CH376 (antes da traducao)

        org $0100
        defs $0100,0            ; pagina do modo de jogo
                                ; entrada em $0200
start:
        di
        ld sp,$3FF0
        ld a,$C9
        ld ($0120),a            ; JOB = RET
        ld ($0130),a            ; JOBM = RET
        xor a
        ld ($012E),a
        ld ($011B),a
        ld a,$3F
        ld ($0150),a
        ld b,8
start_ay:
        call ay_write0
        inc b
        ld a,b
        cp 11
        jr nz,start_ay
        ld a,$98                ; CG6 paleta 1, VRAM visivel
        out (PORT80),a
        ld ($00F5),a
        call detect_ram         ; 16 KB ou 48 KB (PL48)
        call refresh_card
        jp menu_loop

ay_write0:
        ld a,b
        out ($20),a
        xor a
        out ($60),a
        ret

fill_mem:                       ; HL=destino BC=qtd A=byte
        ld e,a
fm_lp:
        ld a,e
        ld (hl),a
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,fm_lp
        ret

; ============================================================
; menu principal
; ============================================================
; ============================================================
; deteccao de RAM 48 KB (PL48): sonda escrita/leitura com
; restauracao do byte original em $4000/$7FFF/$A000/$BFEF
; (fora da janela de VRAM $8000-$9FFF). Dois padroes por
; endereco; qualquer divergencia = 16 KB e nada fica alterado.
; Com 48 KB: BASIC em $A000 (max. 7936, pilha segue em $3FF0)
; e fonte C em $4000-$7FFF (max. 16384). Sem 48 KB valem os
; buffers/tetos de 16 KB inicializados nas variaveis.
; ============================================================
detect_ram:
        ld hl,probe_addrs
        ld b,4
dr_lp:
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        push bc
        push hl
        ld a,(de)
        ld c,a                  ; byte original
        cpl
        ld (de),a
        ld a,(de)
        cpl
        cp c
        jr nz,dr_fail
        ld a,$A5
        ld (de),a
        ld a,(de)
        cp $A5
        jr nz,dr_fail
        ld a,$5A
        ld (de),a
        ld a,(de)
        cp $5A
        jr nz,dr_fail
        ld a,c
        ld (de),a               ; restaura original
        pop hl
        pop bc
        djnz dr_lp
        ld a,1
        ld (ram48),a
        ld hl,$A000
        ld (basic_buf),hl
        ld hl,7936
        ld (basic_max),hl
        ld hl,$4000
        ld (out_buf),hl
        ld hl,16384
        ld (out_max),hl
        ld hl,$8000
        ld (out_end),hl
        ret
dr_fail:
        ld a,c
        ld (de),a               ; restaura (inofensivo sem RAM)
        pop hl
        pop bc
        ret
probe_addrs:    defw $4000,$7FFF,$A000,$BFEF

menu_loop:
        call draw_menu
menu_key:
        call read_key
        cp $5B                  ; ENTER cru do modo de jogo
        jr z,menu_choose
        cp 13
        jr z,menu_choose
        cp $5C                  ; ESPACO
        jr z,menu_next
        cp ' '
        jr z,menu_next
        cp 'R'
        jr z,menu_refresh
        sub '1'
        jr c,menu_key
        cp 6
        jr nc,menu_key
        ld (sel),a
        jr menu_choose
menu_refresh:
        call refresh_card
        jr menu_loop
menu_next:
        ld a,(sel)
        inc a
        cp 6
        jr c,menu_next_ok
        xor a
menu_next_ok:
        ld (sel),a
        jr menu_loop
menu_choose:
        ld a,(sel)
        or a
        jp z,op_ler_fita
        dec a
        jp z,op_ler_sd
        dec a
        jp z,op_traduzir
        dec a
        jp z,op_gravar_sd
        dec a
        jp z,op_gravar_fita
        jp ROM_COLD             ; sair p/ o BASIC

draw_menu:
        call draw_header
        ld b,0
dm_item:
        ld a,b
        ld (dm_row),a
        add a,5
        ld b,a
        ld a,COL_AZUL
        call fill_text_row
        ld a,(dm_row)
        ld hl,sel
        cp (hl)
        jr nz,dm_normal
        ld a,COL_AMARELO
        call cor_azul
        jr dm_text
dm_normal:
        ld a,COL_VERDE
        call cor_azul
dm_text:
        ld a,(dm_row)
        add a,a
        ld e,a
        ld d,0
        ld hl,menu_itens
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        ex de,hl
        ld a,(dm_row)
        add a,5
        ld b,a
        ld c,1
        call print_at
        ld a,(dm_row)
        inc a
        ld b,a
        cp 6
        jr nz,dm_item
        ; estado: entrada/saida e limites
        ld a,COL_AMARELO
        call cor_azul
        call buf_reset
        ld hl,str_estado1
        call append_str
        ld hl,(basic_len)
        call append_u16
        ld hl,str_estado2
        call append_str
        ld hl,(out_len)
        call append_u16
        ld hl,str_estado3
        call append_str
        ld b,13
        ld c,1
        ld hl,linebuf
        call print_at
        ld a,COL_VERDE
        call cor_azul
        call buf_reset
        ld hl,str_limites1
        call append_str
        ld hl,(basic_max)
        call append_u16
        ld b,15
        ld c,1
        ld hl,linebuf
        call print_at
        call buf_reset
        ld hl,str_limites2
        call append_str
        ld hl,(out_max)
        call append_u16
        ld b,16
        ld c,1
        ld hl,linebuf
        call print_at
        ld b,17
        ld c,1
        ld hl,str_ajuda
        call print_at
        ret

draw_header:
        ld a,COL_AZUL
        call clear_screen
        ld b,0
        ld a,COL_VERM
        call fill_text_row
        ld a,COL_AMARELO
        ld b,COL_VERM
        call set_colors
        ld b,0
        ld c,7
        ld hl,str_title
        call print_at
        ld a,COL_VERDE
        call cor_azul
        ld hl,str_ram16
        ld a,(ram48)
        or a
        jr z,dh_ram
        ld hl,str_ram48
dh_ram:
        ld b,1
        ld c,3
        call print_at
        call draw_card_line
        ret

draw_card_line:
        ld hl,str_no_chip
        ld a,(chip_ok)
        or a
        jr z,dcl_print
        ld hl,str_no_card
        ld a,(card_ok)
        or a
        jr z,dcl_print
        ld hl,str_card_ok
dcl_print:
        push hl
        ld a,COL_AMARELO
        call cor_azul
        pop hl
        ld b,2
        ld c,1
        jp print_at

; tela de mensagem: HL=texto (linhas com \n), espera tecla
cor_azul:                       ; A=frente, fundo azul
        ld b,COL_AZUL
        jp set_colors

msg_menu:                       ; HL=mensagem, volta ao menu
        call msg_screen
        jp menu_loop

msg_screen:
        push hl
        call draw_header
        ld a,COL_VERDE
        call cor_azul
        pop hl
        ld b,5
        ld c,1
        call print_at
        ld a,COL_AMARELO
        call cor_azul
        ld b,22
        ld c,1
        ld hl,str_tecla
        call print_at
        jp read_key

; editor de nome simples: HL=buffer(16) B=maximo
; mostra na linha 8; ENTER confirma, DEL apaga
edit_name:
        ld (edit_buf),hl
        ld a,b
        ld (edit_max),a
        ld b,0                  ; comprimento atual
        ld hl,(edit_buf)
ed_len:
        ld a,(hl)
        or a
        jr z,ed_tela
        inc hl
        inc b
        jr ed_len
ed_tela:
        ld a,b
        ld (edit_len),a
        call draw_header
        ld a,COL_VERDE
        call cor_azul
        ld b,5
        ld c,1
        ld hl,str_nome
        call print_at
        ld b,9
        ld c,1
        ld hl,str_nome_ajuda
        call print_at
ed_loop:
        ld a,b
        ld (edit_len),a
        ld a,7
        ld b,a
        ld a,COL_AZUL
        call fill_text_row
        ld a,COL_AMARELO
        call cor_azul
        call buf_reset
        ld hl,(edit_buf)
        call append_str
        ld a,'_'
        call append_char
        ld b,7
        ld c,1
        ld hl,linebuf
        call print_at
        call read_key
        cp $5B
        ret z
        cp 13
        ret z
        cp $5D                  ; DEL cru
        jr z,ed_del
        cp 127
        jr z,ed_del
        cp ' '
        jp c,ed_loop
        cp 'Z'+1
        jp nc,ed_loop
        ld b,a
        ld a,(edit_len)
        ld hl,edit_max
        cp (hl)
        jp nc,ed_loop
        ld e,a
        ld d,0
        ld hl,(edit_buf)
        add hl,de
        ld (hl),b
        inc hl
        xor a
        ld (hl),a
        ld a,(edit_len)
        inc a
        ld b,a
        jp ed_loop
ed_del:
        ld a,(edit_len)
        or a
        jp z,ed_loop
        dec a
        ld e,a
        ld d,0
        ld hl,(edit_buf)
        add hl,de
        xor a
        ld (hl),a
        ld a,(edit_len)
        dec a
        ld b,a
        jp ed_loop

; ===== teclado e texto CG6 (do Format SD) =====
read_key:                       ; A=tecla (maiuscula normalizada)
        call ROM_KEY
        cp 'a'
        ret c
        cp 'z'+1
        ret nc
        sub 32
        ret

; ============================================================
; texto CG6: celula 4x8, fonte 3x5, 32 colunas x 24 linhas
; ============================================================
set_colors:                     ; A=frente B=fundo (0..3)
        ld (txt_fg),a
        ld a,b
        ld (txt_bg),a
        ret

color_byte:                     ; A=cor -> A=byte 4 pixels da cor
        ld hl,color_bytes
        ld e,a
        ld d,0
        add hl,de
        ld a,(hl)
        ret
color_bytes: defb $00,$55,$AA,$FF

clear_screen:                   ; A=cor de fundo
        call color_byte
        ld hl,VRAM
        ld bc,6144
        jp fill_mem

fill_text_row:                  ; B=linha A=cor de fundo
        push bc
        call color_byte
        pop bc
        ld h,b
        ld l,0                  ; HL=linha*256
        ld de,VRAM
        add hl,de
        ld bc,256
        jp fill_mem

print_at:                       ; B=linha C=coluna HL=texto
        ld a,b
        ld (txt_row),a
        ld a,c
        ld (txt_col),a
        jp print_str

print_str:                      ; HL=texto (dicionario >=128)
        ld a,(hl)
        or a
        ret z
        inc hl
        cp 10
        jr z,ps_newline
        cp 128
        jr nc,ps_dic
        push hl
        call put_char
        pop hl
        jr print_str
ps_dic:
        push hl
        ld hl,put_char
        call dic_expande
        pop hl
        jr print_str
ps_newline:
        ld a,(txt_row)
        inc a
        ld (txt_row),a
        xor a
        ld (txt_col),a
        jr print_str

put_char:                       ; A=caractere em txt_row/txt_col
        ld (pc_char),a
        ld a,(txt_col)
        cp 32
        jr nc,pc_advance        ; fora da tela: so avanca
        call draw_char
pc_advance:
        ld hl,txt_col
        inc (hl)
        ret

; desenha pc_char na celula txt_row/txt_col com txt_fg/txt_bg
draw_char:
        ; acha o glifo: indice no charset
        ld hl,charset
        ld b,0
dc_find:
        ld a,(hl)
        or a
        jr z,dc_space           ; desconhecido vira espaco
        ld a,(pc_char)
        cp (hl)
        jr z,dc_found
        inc hl
        inc b
        jr dc_find
dc_space:
        ld b,0
dc_found:
        ld l,b                  ; HL=font + indice*5
        ld h,0
        ld e,l
        ld d,h
        add hl,hl
        add hl,hl
        add hl,de
        ld de,font
        add hl,de
        ld (dc_glyph),hl
        ld a,(txt_bg)
        call color_byte
        ld (dc_bgbyte),a
        ld a,(txt_fg)           ; frente deslocada p/ 3 posicoes
        ld b,a
        add a,a
        add a,a
        add a,a
        add a,a
        add a,a
        add a,a
        ld (dc_fg0),a           ; fg<<6
        ld a,b
        add a,a
        add a,a
        add a,a
        add a,a
        ld (dc_fg1),a           ; fg<<4
        ld a,b
        add a,a
        add a,a
        ld (dc_fg2),a           ; fg<<2
        ld a,(txt_row)          ; DE=VRAM+linha*256+coluna+32
        add a,$80
        ld d,a
        ld a,(txt_col)
        ld e,a
        ld hl,32
        add hl,de
        ex de,hl                ; DE=destino (1a linha do glifo)
        ld hl,(dc_glyph)
        ld b,5
dc_row:
        push bc
        push hl
        push de
        ld a,(dc_bgbyte)
        ld c,a                  ; C=byte montado
        ld a,(hl)               ; bits 2,1,0 = pixels
        bit 2,a
        jr z,dc_p1
        ld a,c
        and $3F
        ld c,a
        ld a,(dc_fg0)
        or c
        ld c,a
dc_p1:
        pop de
        pop hl
        push hl
        push de
        ld a,(hl)
        bit 1,a
        jr z,dc_p2
        ld a,c
        and $CF
        ld c,a
        ld a,(dc_fg1)
        or c
        ld c,a
dc_p2:
        pop de
        pop hl
        push hl
        push de
        ld a,(hl)
        bit 0,a
        jr z,dc_store
        ld a,c
        and $F3
        ld c,a
        ld a,(dc_fg2)
        or c
        ld c,a
dc_store:
        pop de
        ld a,c
        ld (de),a
        ld hl,32
        add hl,de
        ex de,hl
        pop hl
        inc hl
        pop bc
        djnz dc_row
        ret

; ============================================================
; montagem de linha dinamica (linebuf) e numeros
; ============================================================
buf_reset:
        ld hl,linebuf
        ld (buf_ptr),hl
        xor a
        ld (hl),a
        ret

append_char:                    ; A=caractere
        ld hl,(buf_ptr)
        ld (hl),a
        inc hl
        ld (buf_ptr),hl
        xor a
        ld (hl),a
        ret

append_str:                     ; HL=texto (dicionario >=128)
        ld a,(hl)
        or a
        ret z
        inc hl
        cp 128
        jr nc,as_dic
        push hl
        call append_char
        pop hl
        jr append_str
as_dic:
        push hl
        ld hl,append_char
        call dic_expande
        pop hl
        jr append_str

append_u16:                     ; HL=valor decimal em linebuf
        ld de,numbuf+8
        xor a
        ld (de),a
au_lp:
        push de
        ld de,10
        call div16u             ; HL=quociente A=resto
        pop de
        add a,'0'
        dec de
        ld (de),a
        ld a,h
        or l
        jr nz,au_lp
        ex de,hl
        jp append_str

; HL/DE -> HL quociente, A resto (subtracoes)
div16u:
        ld a,0
        ld (div_rem),a
        ld b,16
du_lp:
        add hl,hl
        ld a,(div_rem)
        rla
        ld (div_rem),a
        cp e
        jr c,du_keep
        sub e
        ld (div_rem),a
        inc l
du_keep:
        djnz du_lp
        ld a,(div_rem)
        ret

; ============================================================
; cabecalho comum e linha do cartao
charset:
        defb " ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        defb "0123456789.,:;!?/-+()[]%*=<>#'"
        defb 92,124,95,34,0
font:
        defb %000,%000,%000,%000,%000  ; ' '
        defb %010,%101,%111,%101,%101  ; 'A'
        defb %110,%101,%110,%101,%110  ; 'B'
        defb %011,%100,%100,%100,%011  ; 'C'
        defb %110,%101,%101,%101,%110  ; 'D'
        defb %111,%100,%110,%100,%111  ; 'E'
        defb %111,%100,%110,%100,%100  ; 'F'
        defb %011,%100,%101,%101,%011  ; 'G'
        defb %101,%101,%111,%101,%101  ; 'H'
        defb %111,%010,%010,%010,%111  ; 'I'
        defb %001,%001,%001,%101,%010  ; 'J'
        defb %101,%110,%100,%110,%101  ; 'K'
        defb %100,%100,%100,%100,%111  ; 'L'
        defb %101,%111,%101,%101,%101  ; 'M'
        defb %101,%111,%111,%101,%101  ; 'N'
        defb %010,%101,%101,%101,%010  ; 'O'
        defb %110,%101,%110,%100,%100  ; 'P'
        defb %010,%101,%101,%110,%011  ; 'Q'
        defb %110,%101,%110,%101,%101  ; 'R'
        defb %011,%100,%010,%001,%110  ; 'S'
        defb %111,%010,%010,%010,%010  ; 'T'
        defb %101,%101,%101,%101,%111  ; 'U'
        defb %101,%101,%101,%101,%010  ; 'V'
        defb %101,%101,%101,%111,%101  ; 'W'
        defb %101,%101,%010,%101,%101  ; 'X'
        defb %101,%101,%010,%010,%010  ; 'Y'
        defb %111,%001,%010,%100,%111  ; 'Z'
        defb %111,%101,%101,%101,%111  ; '0'
        defb %010,%110,%010,%010,%111  ; '1'
        defb %110,%001,%010,%100,%111  ; '2'
        defb %110,%001,%010,%001,%110  ; '3'
        defb %101,%101,%111,%001,%001  ; '4'
        defb %111,%100,%110,%001,%110  ; '5'
        defb %011,%100,%110,%101,%010  ; '6'
        defb %111,%001,%010,%010,%010  ; '7'
        defb %010,%101,%010,%101,%010  ; '8'
        defb %010,%101,%011,%001,%110  ; '9'
        defb %000,%000,%000,%000,%010  ; '.'
        defb %000,%000,%000,%010,%100  ; ','
        defb %000,%010,%000,%010,%000  ; ':'
        defb %000,%010,%000,%010,%100  ; ';'
        defb %010,%010,%010,%000,%010  ; '!'
        defb %110,%001,%010,%000,%010  ; '?'
        defb %001,%001,%010,%100,%100  ; '/'
        defb %000,%000,%111,%000,%000  ; '-'
        defb %000,%010,%111,%010,%000  ; '+'
        defb %001,%010,%010,%010,%001  ; '('
        defb %100,%010,%010,%010,%100  ; ')'
        defb %011,%010,%010,%010,%011  ; '['
        defb %110,%010,%010,%010,%110  ; ']'
        defb %101,%001,%010,%100,%101  ; '%'
        defb %000,%101,%010,%101,%000  ; '*'
        defb %000,%111,%000,%111,%000  ; '='
        defb %001,%010,%100,%010,%001  ; '<'
        defb %100,%010,%001,%010,%100  ; '>'
        defb %101,%111,%101,%111,%101  ; '#'
        defb %010,%010,%100,%000,%000  ; "'"
        defb %100,%100,%010,%001,%001  ; '\\'
        defb %010,%010,%010,%010,%010  ; '|'
        defb %000,%000,%000,%000,%111  ; '_'
        defb %101,%101,%000,%000,%000  ; '"'

; ============================================================
; variaveis

; ===== primitivas CH376S (do Format SD) =====
ch_data_in:                     ; A=byte, carry=timeout (busy)
        push bc
        ld bc,0
cdi_lp:
        in a,(CHCMD)
        and $10
        jr z,cdi_ok
        dec bc
        ld a,b
        or c
        jr nz,cdi_lp
        pop bc
        ld a,$FF
        ld (last_err),a
        scf
        ret
cdi_ok:
        pop bc
        in a,(CHDAT)
        or a
        ret

ch_wait_status:                 ; espera INT#, A=status
        push bc
        push de
        ld d,8                  ; ~8x65536 voltas de polling
cws_out:
        ld bc,0
cws_lp:
        in a,(CHCMD)
        bit 7,a
        jr z,cws_got
        dec bc
        ld a,b
        or c
        jr nz,cws_lp
        dec d
        jr nz,cws_out
        pop de
        pop bc
        ld a,$FF
        ld (last_err),a
        scf
        ret
cws_got:
        pop de
        pop bc
        ld a,$22                ; CMD_GET_STATUS
        out (CHCMD),a
        call ch_data_in
        ret c
        ld (last_err),a
        or a
        ret

ch_cmd_status:                  ; A=comando -> A=status
        out (CHCMD),a
        jp ch_wait_status

ch_discard:                     ; descarta bloco RD_USB_DATA0
        ld a,$27
        out (CHCMD),a
        call ch_data_in
        ret c
        or a
        ret z
        ld b,a
        ld hl,READBUF
        ld c,CHDAT
        inir
        or a
        ret

ch_cmd_expect:                  ; A=comando C=dado B=resposta
        out (CHCMD),a
        ld a,c
        out (CHDAT),a
        call ch_data_in
        ret c
        cp b
        ret z
        ld (last_err),a
        scf
        ret

; presenca + modo SD (sem mount): carry=chip ausente
ch_present:
        ld a,$06                ; CMD_CHECK_EXIST
        ld c,$57
        ld b,$A8
        call ch_cmd_expect
        ret c
        ld a,$15                ; CMD_SET_USB_MODE
        ld c,3                  ; host SD
        ld b,$51
        jp ch_cmd_expect

; mount (volta p/ a raiz): A=status, carry=timeout
ch_mount:
        ld b,5
cm_lp:
        push bc
        ld a,$31                ; CMD_DISK_MOUNT
        call ch_cmd_status
        pop bc
        ret c
        cp $14
        jr z,cm_ok
        ld (mount_err),a
        djnz cm_lp
        ld a,(mount_err)
        or a                    ; carry=0, A=erro do mount
        ret
cm_ok:
        call ch_discard         ; identificacao (36 B)
        ret c
        ld a,$14
        or a
        ret

ch_init:                        ; presenca+modo+mount
        call ch_present
        ret c
        jp ch_mount

ch_set_name:                    ; HL=nome ASCIIZ (<=14 c/ NUL)
        ld a,$2F                ; CMD_SET_FILE_NAME
        out (CHCMD),a
csn_lp:
        ld a,(hl)
        out (CHDAT),a
        inc hl
        or a
        jr nz,csn_lp
        ret

ch_open:                        ; HL=nome -> A=status
        push hl
        call ch_set_name
        pop hl
        ld a,$32                ; CMD_FILE_OPEN
        jp ch_cmd_status

ch_create:                      ; HL=nome -> A=status
        push hl
        call ch_set_name
        pop hl
        ld a,$34                ; CMD_FILE_CREATE
        jp ch_cmd_status

ch_close:                       ; A=1 atualiza tamanho, 0 nao
        push af
        ld a,$36                ; CMD_FILE_CLOSE
        out (CHCMD),a
        pop af
        out (CHDAT),a
        jp ch_wait_status
cq_err:
        scf
        ret

refresh_card:
        xor a
        ld (chip_ok),a
        ld (card_ok),a
        ld (mount_err),a
        call ch_present
        ret c
        ld a,1
        ld (chip_ok),a
        call ch_mount
        ret c
        cp $14
        jr nz,rc_fail
        ld a,1
        ld (card_ok),a
        ret
rc_fail:
        ld a,(last_err)
        ld (mount_err),a
        ret

; ===== transferencia SD em blocos =====
; escreve BC bytes de xfer_src; carry=erro
write_chunk:
        ld (xfer_len),bc
        xor a
        ld (xfer_actual),a
        ld (xfer_actual+1),a
        ld a,$3C                ; CMD_BYTE_WRITE
        out (CHCMD),a
        ld a,c
        out (CHDAT),a
        ld a,b
        out (CHDAT),a
wc_wait:
        call ch_wait_status
        ret c
        cp $1E
        jr z,wc_block
        cp $14
        jr z,wc_done
        scf
        ret
wc_block:
        ld a,$2D                ; CMD_WR_REQ_DATA
        out (CHCMD),a
        call ch_data_in
        ret c
        or a
        jr z,wc_go
        ld b,a
        push bc
        ld hl,(xfer_src)
        ld c,CHDAT
        otir
        ld (xfer_src),hl
        pop bc
        ld a,b
        ld hl,(xfer_actual)
        ld e,a
        ld d,0
        add hl,de
        ld (xfer_actual),hl
wc_go:
        ld a,$3D                ; CMD_BYTE_WR_GO
        out (CHCMD),a
        jr wc_wait
wc_done:
        ld hl,(xfer_actual)
        ld de,(xfer_len)
        or a
        sbc hl,de
        ret z
        scf
        ret

; le BC bytes p/ xfer_dst; carry=erro; xfer_actual=lidos
read_chunk:
        ld (xfer_len),bc
        xor a
        ld (xfer_actual),a
        ld (xfer_actual+1),a
        ld a,$3A                ; CMD_BYTE_READ
        out (CHCMD),a
        ld a,c
        out (CHDAT),a
        ld a,b
        out (CHDAT),a
rc_wait:
        call ch_wait_status
        ret c
        cp $1D
        jr z,rc_block
        cp $14
        jr z,rc_done
        scf
        ret
rc_block:
        ld a,$27                ; CMD_RD_USB_DATA0
        out (CHCMD),a
        call ch_data_in
        ret c
        or a
        jr z,rc_go
        ld b,a
        push bc
        ld hl,(xfer_dst)
        ld c,CHDAT
        inir
        ld (xfer_dst),hl
        pop bc
        ld a,b
        ld hl,(xfer_actual)
        ld e,a
        ld d,0
        add hl,de
        ld (xfer_actual),hl
rc_go:
        ld a,$3B                ; CMD_BYTE_RD_GO
        out (CHCMD),a
        jr rc_wait
rc_done:
        ld hl,(xfer_actual)
        ld de,(xfer_len)
        or a
        sbc hl,de
        ret z
        scf
        ret

get_file_size32:                ; -> file_size32, carry=timeout
        ld a,$0C                ; CMD_GET_FILE_SIZE
        out (CHCMD),a
        ld a,$68
        out (CHDAT),a
        ld hl,file_size32
        ld b,4
gfs_lp:
        push bc
        push hl
        call ch_data_in
        pop hl
        pop bc
        ret c
        ld (hl),a
        inc hl
        djnz gfs_lp
        or a
        ret

; ============================================================
; operacoes do menu
; ============================================================
op_ler_sd:
        ld a,(card_ok)
        or a
        jr nz,olsd_nome
        call refresh_card
        ld a,(card_ok)
        or a
        jr nz,olsd_nome
        ld hl,str_sem_cartao
        jp msg_menu
olsd_nome:
        ld hl,nome_bas
        ld b,12
        call edit_name
        call ch_init
        jr c,olsd_erro
        cp $14
        jr nz,olsd_erro
        ld hl,nome_bas
        call ch_open
        jr c,olsd_erro
        cp $14
        jr nz,olsd_naoachou
        call get_file_size32
        jr c,olsd_erro
        ld hl,(file_size32+2)
        ld a,h
        or l
        jr nz,olsd_grande
        ld hl,(file_size32)
        ld de,(basic_max)
        inc de
        or a
        sbc hl,de
        jr nc,olsd_grande
        ld hl,(file_size32)
        ld (basic_len),hl
        ld bc,(basic_len)
        ld hl,(basic_buf)
        ld (xfer_dst),hl
        call read_chunk
        jr c,olsd_erro
        xor a
        call ch_close
        call valida_basic
        jr c,olsd_invalido
        ld a,1
        ld (tem_basic),a
        xor a
        ld (tem_c),a
        ld hl,str_lido_sd
        jp msg_menu
olsd_grande:
        xor a
        call ch_close
        ld hl,str_grande
        jp msg_menu
olsd_naoachou:
        ld hl,str_naoachou
        jp msg_menu
olsd_invalido:
        xor a
        ld (tem_basic),a
        ld hl,str_invalido
        jp msg_menu
olsd_erro:
        ld hl,str_erro_sd
        jp msg_menu

op_ler_fita:
        ld hl,str_fita_ler
        call msg_screen         ; espera tecla: PLAY na fita
        ld hl,$018D             ; nome esperado: qualquer um
        ld (hl),13
        call CAS_NAME
        jr nz,olf_erro
        ld hl,(basic_buf)
        ld ($00FB),hl
        call CAS_DATA
        jr nz,olf_erro
        ld a,$98                ; volta CG6 (fita mexe na porta)
        out (PORT80),a
        ld ($00F5),a
        call valida_basic_scan  ; acha o fim pelas linhas
        jr c,olf_invalido
        ld a,1
        ld (tem_basic),a
        xor a
        ld (tem_c),a
        ld hl,str_lido_fita
        jp msg_menu
olf_invalido:
        xor a
        ld (tem_basic),a
        ld hl,str_invalido
        jp msg_menu
olf_erro:
        ld a,$98
        out (PORT80),a
        ld ($00F5),a
        ld hl,str_erro_fita
        jp msg_menu

op_gravar_sd:
        ld a,(tem_c)
        or a
        jr nz,ogsd_card
        ld hl,str_sem_c
        jp msg_menu
ogsd_card:
        ld a,(card_ok)
        or a
        jr nz,ogsd_nome
        call refresh_card
        ld a,(card_ok)
        or a
        jr nz,ogsd_nome
        ld hl,str_sem_cartao
        jp msg_menu
ogsd_nome:
        ld hl,nome_c
        ld b,12
        call edit_name
        call ch_init
        jr c,ogsd_erro
        cp $14
        jr nz,ogsd_erro
        ld hl,nome_c
        call ch_create
        jr c,ogsd_erro
        cp $14
        jr nz,ogsd_erro
        ld hl,(out_buf)
        ld (xfer_src),hl
        ld bc,(out_len)
        call write_chunk
        jr c,ogsd_erro
        ld a,1
        call ch_close
        jr c,ogsd_erro
        cp $14
        jr nz,ogsd_erro
        ld hl,str_gravado_sd
        jp msg_menu
ogsd_erro:
        ld hl,str_erro_sd
        jp msg_menu

op_gravar_fita:
        ld a,(tem_c)
        or a
        jr nz,ogf_nome
        ld hl,str_sem_c
        jp msg_menu
ogf_nome:
        ld hl,nome_fita
        ld b,5
        call edit_name
        ld hl,str_fita_gravar
        call msg_screen         ; espera tecla: REC+PLAY
        ld hl,nome_fita         ; nome p/ $018D + CR
        ld de,$018D
        ld b,5
ogf_copy:
        ld a,(hl)
        or a
        jr z,ogf_cr
        ld (de),a
        inc hl
        inc de
        djnz ogf_copy
ogf_cr:
        ld a,13
        ld (de),a
        ld hl,(out_buf)
        ld ($00FB),hl
        ld hl,(out_len)
        ld de,(out_buf)
        add hl,de
        ld ($00FD),hl
        call CAS_SAVE
        jr c,ogf_erro
        ld a,$98
        out (PORT80),a
        ld ($00F5),a
        ld hl,str_gravado_fita
        jp msg_menu
ogf_erro:
        ld a,$98
        out (PORT80),a
        ld ($00F5),a
        ld hl,str_erro_fita
        jp msg_menu

op_traduzir:
        ld a,(tem_basic)
        or a
        jr nz,ot_go
        ld hl,str_sem_basic
        jp msg_menu
ot_go:
        call traduz
        jr c,ot_erro
        ld a,1
        ld (tem_c),a
        ld hl,str_traduzido
        jp msg_menu
ot_erro:
        xor a
        ld (tem_c),a
        ld hl,str_erro_trad
        jp msg_menu

; valida estrutura tokenizada em BASICBUF com basic_len conhecido
; carry=1 invalido. Conta linhas em basic_linhas.
valida_basic:
        ld hl,(basic_buf)
        ld de,(basic_len)
        add hl,de
        ld (basic_fim),hl
        jr valida_scan
; idem sem tamanho (fita): procura o fim ate BASIC_MAX
valida_basic_scan:
        ld hl,(basic_buf)
        ld de,(basic_max)
        add hl,de
        ld (basic_fim),hl
valida_scan:
        ld hl,(basic_buf)
        ld bc,0
        ld (basic_linhas),bc
        ld (valida_base),bc     ; 0 = ainda nao conhecida
vs_line:
        ld de,(basic_fim)
        push hl
        or a
        sbc hl,de
        pop hl
        jr nc,vs_bad            ; passou do limite sem fim
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld a,d
        or e
        jr z,vs_fim             ; link 0 = fim do programa
        ld a,(hl)               ; numero da linha
        inc hl
        ld a,(hl)
        inc hl
vs_tok:
        ld a,(hl)
        inc hl
        or a
        jr nz,vs_tok
        ; link pode ter qualquer base (SAVE da ROM: $03D5):
        ; 1a linha define a base, as demais conferem
        push hl
        ld bc,(basic_buf)
        or a
        sbc hl,bc               ; HL = deslocamento da proxima
        ex de,hl                ; DE=desloc, HL=link
        or a
        sbc hl,de               ; HL = base do link
        ld de,(valida_base)
        ld a,d
        or e
        jr nz,vs_base_confere
        ld (valida_base),hl
        jr vs_base_ok
vs_base_confere:
        or a
        sbc hl,de
        jr nz,vs_bad_pop
vs_base_ok:
        pop hl
        jr vs_conta
vs_bad_pop:
        pop hl
        jr vs_bad
vs_conta:
        ld bc,(basic_linhas)
        inc bc
        ld (basic_linhas),bc
        jr vs_line
vs_fim:
        ; basic_len = HL - BASICBUF
        ld de,(basic_buf)
        or a
        sbc hl,de
        ld (basic_len),hl
        ld a,h
        or l
        jr z,vs_bad             ; programa vazio (so o fim)
        ld bc,(basic_linhas)
        ld a,b
        or c
        jr z,vs_bad
        or a
        ret
vs_bad:
        scf
        ret

; ============================================================
; TRADUTOR BASIC -> C
; ============================================================
; Emissao no OUTBUF com limite OUT_MAX (carry/erro se passar)
em_char:                        ; A=caractere
        push hl
        push de
        ld hl,(out_ptr)
        ld de,(out_end)
        push hl
        or a
        sbc hl,de
        pop hl
        jr nc,em_cheio
        pop de
        ld (hl),a
        inc hl
        ld (out_ptr),hl
        pop hl
        ret
em_cheio:
        pop de
        pop hl
        ld a,1
        ld (trad_erro),a
        ret

em_str:                         ; HL=texto (dicionario >=128)
        ld a,(hl)
        or a
        ret z
        inc hl
        cp 128
        jr nc,em_str_dic
        push hl
        call em_char
        pop hl
        jr em_str
em_str_dic:
        push hl
        ld hl,em_char
        call dic_expande
        pop hl
        jr em_str

limpa_extra:
        ld hl,0
        ld (prefix_extra),hl
        ret

dic_expande:                    ; A=128+idx HL=rotina de caractere
        ld (dic_rot),hl
        call dic_entrada
dic_lp:
        ld a,(hl)
        or a
        ret z
        inc hl
        push hl
        ld hl,(dic_rot)
        call dic_call
        pop hl
        jr dic_lp
dic_call:
        jp (hl)

dic_entrada:                    ; A=128+idx -> HL=entrada
        sub 128
        ld b,a
        ld hl,dicionario
        inc b
de_lp:
        dec b
        ret z
de_skip:
        ld a,(hl)
        inc hl
        or a
        jr nz,de_skip
        jr de_lp

em_u16:                         ; HL=valor decimal
        push bc
        push de
        ld de,numbuf+8
        xor a
        ld (de),a
emu_lp:
        push de
        ld de,10
        call div16u
        pop de
        add a,'0'
        dec de
        ld (de),a
        ld a,h
        or l
        jr nz,emu_lp
        ex de,hl
        call em_str
        pop de
        pop bc
        ret

; insere texto HL na posicao DE do OUTBUF (desloca o resto)
em_insert:                      ; HL=texto DE=posicao
        push bc
        ld (ins_txt),hl
        ld (ins_pos),de
        ld b,0                  ; comprimento
ins_len:
        ld a,(hl)
        or a
        jr z,ins_shift
        inc hl
        inc b
        jr ins_len
ins_shift:
        ld a,b
        ld (ins_n),a
        ld hl,(out_ptr)         ; fim atual
        ld de,(ins_pos)
        or a
        sbc hl,de               ; BC = bytes a deslocar
        ld b,h
        ld c,l
        ld hl,(out_ptr)
        dec hl                  ; origem = fim-1
        ld a,(ins_n)
        ld e,a
        ld d,0
        push hl
        add hl,de
        ex de,hl                ; DE = destino fim-1+n
        pop hl
        ld a,b
        or c
        jr z,ins_copy
        lddr
ins_copy:
        ld hl,(out_ptr)
        ld a,(ins_n)
        ld e,a
        ld d,0
        add hl,de
        ld (out_ptr),hl
        ; confere limite
        ld de,(out_end)
        or a
        sbc hl,de
        jr c,ins_ok
        ld a,1
        ld (trad_erro),a
ins_ok:
        ld hl,(ins_txt)
        ld de,(ins_pos)
        ld a,(ins_n)
        ld c,a
        ld b,0
        ldir
        pop bc
        ret

; ---------- leitura do fluxo tokenizado ----------
; src_ptr aponta o token/char atual; src_next avanca
src_peek:                       ; A=atual (sem espacos), HL=ptr
        ld hl,(src_ptr)
sp_lp:
        ld a,(hl)
        cp ' '
        ret nz
        inc hl
        ld (src_ptr),hl
        jr sp_lp

src_next:                       ; consome atual, A=proximo
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        jp src_peek

src_raw:                        ; A=byte cru atual (preserva HL)
        push hl
        ld hl,(src_ptr)
        ld a,(hl)
        pop hl
        ret

; ---------- tabela de variaveis ----------
; entrada 16 B: nome ASCIIZ (ate 11) + tipo em +12
; tipo: 0 numero, 1 texto, 2 vetor numero, 3 vetor texto
var_busca:                      ; nome em id_buf, tipo em id_tipo
                                ; -> HL=entrada ou 0; carry=achou
        ld hl,VARTAB
        ld a,(var_count)
        or a
        jr z,vb_nao
        ld b,a
vb_lp:
        push bc
        push hl
        ld de,id_buf
vb_cmp:
        ld a,(de)
        cp (hl)
        jr nz,vb_diff
        or a
        jr z,vb_igual
        inc hl
        inc de
        jr vb_cmp
vb_diff:
        pop hl
        ld de,16
        add hl,de
        pop bc
        djnz vb_lp
vb_nao:
        ld hl,0
        or a
        ret
vb_igual:
        pop hl
        pop bc
        push hl
        ld de,12
        add hl,de
        ld a,(id_tipo)
        cp (hl)
        pop hl
        jr nz,vb_nao2
        scf
        ret
vb_nao2:
        ; mesmo nome, outro tipo: continua procurando nao serve;
        ; trata como nao achou (declaracao separada pelo tipo)
        ld hl,0
        or a
        ret

var_registra:                   ; id_buf/id_tipo; carry=erro (cheio)
        call var_busca
        ret c
        ld a,(var_count)
        cp VAR_MAX
        jr nc,vr_cheio
        inc a
        ld (var_count),a
        dec a
        ld l,a
        ld h,0
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl               ; *16
        ld de,VARTAB
        add hl,de
        push hl
        ld de,id_buf
        ex de,hl
        ld bc,12
        ldir
        pop hl
        push hl
        ld de,12
        add hl,de
        ld a,(id_tipo)
        ld (hl),a
        pop hl
        or a
        ret
vr_cheio:
        scf
        ret

; le identificador em src_ptr -> id_buf (nome C sem prefixo),
; id_tipo base (0 numero, 1 texto se $), avanca src_ptr.
; carry=1 se nao ha identificador.
le_id:
        call src_peek
        cp 'A'
        jr c,li_nao
        cp 'Z'+1
        jr nc,li_nao
        ld hl,id_buf
        ld (id_ptr),hl
        xor a
        ld (id_tipo),a
li_lp:
        call src_raw
        cp 'A'
        jr c,li_num
        cp 'Z'+1
        jr c,li_grava
li_num:
        cp '0'
        jr c,li_sufixo
        cp '9'+1
        jr nc,li_sufixo
li_grava:
        ld hl,(id_ptr)
        ld (hl),a
        inc hl
        ld (id_ptr),hl
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        jr li_lp
li_sufixo:
        cp '$'
        jr nz,li_pct
        ld a,1
        ld (id_tipo),a
        jr li_consume
li_pct:
        cp '%'
        jr nz,li_exc
        ld a,'_'
        call li_put
        ld a,'i'
        call li_put
        jr li_consume
li_exc:
        cp '!'
        jr nz,li_fim
        ld a,'_'
        call li_put
        ld a,'f'
        call li_put
li_consume:
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
li_fim:
        ld hl,(id_ptr)
        xor a
        ld (hl),a
        or a
        ret
li_nao:
        scf
        ret
li_put:
        ld hl,(id_ptr)
        ld (hl),a
        inc hl
        ld (id_ptr),hl
        ret

; emite nome C da variavel id_buf/id_tipo: v_X / s_X / a_X
em_var_nome:
        ld a,(id_tipo)
        cp 1
        jr z,evn_s
        cp 2
        jr nc,evn_a
        ld a,'v'
        jr evn_pre
evn_s:
        ld a,'s'
        jr evn_pre
evn_a:
        ld a,'a'
evn_pre:
        call em_char
        ld a,'_'
        call em_char
        ld hl,id_buf
        jp em_str

; ---------- destokenizar (p/ comentario) ----------
; emite o comando atual (de stmt_src ate ':' ou fim da linha)
; como texto, sem '*/' (troca '/' de '*' por ' ')
em_detok:
        ld hl,(stmt_src)
        ld (detok_ptr),hl
ed_lp:
        ld hl,(detok_ptr)
        ld a,(hl)
        or a
        ret z
        cp ':'
        ret z
        inc hl
        ld (detok_ptr),hl
        cp '"'
        jr z,ed_string
        cp $80
        jr nc,ed_token
        cp '*'
        jr nz,ed_char
        ld a,' '
        call em_char
        ld a,'*'
        call em_char
        jr ed_lp
ed_char:
        call em_char
        jr ed_lp
ed_string:
        call em_char            ; aspas
ed_str_lp:
        ld hl,(detok_ptr)
        ld a,(hl)
        or a
        ret z
        inc hl
        ld (detok_ptr),hl
        call em_char
        cp '"'
        jr nz,ed_str_lp
        jr ed_lp
ed_token:
        sub $80
        ld b,a
        ld hl,token_palavras
        ld a,b
        or a
        jr z,ed_tok_em
ed_tok_skip:
        ld a,(hl)
        inc hl
        or a
        jr nz,ed_tok_skip
        djnz ed_tok_skip
ed_tok_em:
        call em_str
        ld a,' '
        call em_char
        jr ed_lp

; pula comando atual no fluxo (ate ':' ou 0), respeitando string
pula_comando:
        call src_raw
        or a
        ret z
        cp ':'
        ret z
        cp '"'
        jr z,pc_string
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        jr pula_comando
pc_string:
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
pc_str_lp:
        call src_raw
        or a
        ret z
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        cp '"'
        jr nz,pc_str_lp
        jr pula_comando

; ============================================================
; passagem 1: coleta variaveis, DATA e GOSUBs
; ============================================================
passagem1:
        xor a
        ld (var_count),a
        ld (gosub_count),a
        ld hl,0
        ld (data_count),hl
        ld hl,(basic_buf)
p1_line:
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld a,d
        or e
        ret z
        inc hl
        inc hl                  ; pula numero da linha
        ld (src_ptr),hl
        call p1_statements
        ld hl,(src_ptr)
        inc hl
        jr p1_line

p1_statements:
p1_stmt:
        call src_peek
        or a
        ret z
        cp ':'
        jr nz,p1_tok
        call src_next
        jr p1_stmt
p1_tok:
        cp $8F                  ; REM: resto da linha e texto
        jp z,pula_linha
        cp $83                  ; DATA: conta itens, pula
        jr z,p1_data
        cp $8D                  ; GOSUB
        jr nz,p1_scan
        ld a,(gosub_count)
        inc a
        ld (gosub_count),a
p1_scan:
        ; varre o comando coletando identificadores
        call src_raw
        or a
        ret z
        cp ':'
        jr z,p1_stmt
        cp '"'
        jr z,p1_string
        cp $80
        jr nc,p1_avanca
        cp 'A'
        jr c,p1_avanca
        cp 'Z'+1
        jr nc,p1_avanca
        call le_id
        jr c,p1_scan
        call src_peek
        cp '('
        jr nz,p1_registra
        ld a,(id_tipo)
        add a,2                 ; vetor
        ld (id_tipo),a
p1_registra:
        call var_registra
        jr p1_scan
p1_string:
        call pula_string_src
        jr p1_scan
p1_avanca:
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        jr p1_scan
p1_data:
        call src_next           ; consome DATA
p1_data_item:
        ld hl,(data_count)
        inc hl
        ld (data_count),hl
p1_data_scan:
        call src_raw
        or a
        ret z
        cp ':'
        jr z,p1_stmt
        cp ','
        jr nz,p1_data_avanca
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        jr p1_data_item
p1_data_avanca:
        cp '"'
        jr z,p1_data_string
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        jr p1_data_scan
p1_data_string:
        call pula_string_src
        jr p1_data_scan

pula_string_src:                ; src_ptr em '"'
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
pss_lp:
        call src_raw
        or a
        ret z
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        cp '"'
        jr nz,pss_lp
        ret

pula_linha:
        call src_raw
        or a
        ret z
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        jr pula_linha

; ============================================================
; traducao completa: carry=1 se nao coube/erro
; ============================================================
traduz:
        xor a
        ld (trad_erro),a
        ld (gosub_seq),a
        ld (for_nivel),a
        ld (temp_sp),a
        ld hl,(out_buf)
        ld (out_ptr),hl
        call passagem1
        ld hl,str_ajudantes_comp
        call em_lz
        call emite_variaveis
        call emite_dados
        ld hl,str_main_ini
        call em_str
        ld hl,(basic_buf)
tr_line:
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld a,d
        or e
        jr z,tr_fim
        ld a,(hl)
        ld (linha_num),a
        inc hl
        ld a,(hl)
        ld (linha_num+1),a
        inc hl
        ld (src_ptr),hl
        ld hl,str_rotulo
        call em_str
        ld hl,(linha_num)
        call em_u16
        ld hl,str_rotulo_fim
        call em_str
        call emite_comandos
        ld hl,(src_ptr)
        inc hl                  ; proxima linha no buffer
        jr tr_line
tr_fim:
        ld hl,str_main_fim
        call em_str
        ld hl,(out_ptr)
        ld de,(out_buf)
        or a
        sbc hl,de
        ld (out_len),hl
        ld a,(trad_erro)
        or a
        ret z
        scf
        ret

emite_variaveis:
        ld a,(var_count)
        or a
        ret z
        ld b,a
        ld hl,VARTAB
ev_lp:
        push bc
        push hl
        ld de,12
        add hl,de
        ld a,(hl)
        pop hl
        push hl
        ld (ev_tipo),a
        ; nome p/ id_buf
        ld de,id_buf
        ld bc,12
        ldir
        ld a,(ev_tipo)
        ld (id_tipo),a
        or a
        jr z,ev_num
        cp 1
        jr z,ev_str
        cp 2
        jr z,ev_anum
        ld hl,str_decl_str
        call em_str
        call em_var_nome
        ld hl,str_decl_str_fim2
        call em_str
        jr ev_next
ev_num:
        ld hl,str_decl_num
        call em_str
        call em_var_nome
        ld hl,str_ponto_virg
        call em_str
        jr ev_next
ev_str:
        ld hl,str_decl_str
        call em_str
        call em_var_nome
        ld hl,str_decl_str_fim
        call em_str
        jr ev_next
ev_anum:
        ld hl,str_decl_num
        call em_str
        call em_var_nome
        ld hl,str_decl_num_fim
        call em_str
ev_next:
        pop hl
        ld de,16
        add hl,de
        pop bc
        djnz ev_lp
        ret

; emite dados[] a partir dos DATA (segunda varredura)
emite_dados:
        ld hl,str_dados_ini
        call em_str
        ld hl,(basic_buf)
ed_line:
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld a,d
        or e
        jr z,ed_fim
        inc hl
        inc hl
        ld (src_ptr),hl
        call ed_statements
        ld hl,(src_ptr)
        inc hl
        jr ed_line
ed_fim:
        ld hl,str_dados_fim
        jp em_str

ed_statements:
ed_stmt:
        call src_peek
        or a
        ret z
        cp ':'
        jr nz,ed_tok
        call src_next
        jr ed_stmt
ed_tok:
        cp $8F                  ; REM
        jp z,pula_linha
        cp $83                  ; DATA
        jr z,ed_data
        call pula_comando
        jr ed_stmt
ed_data:
        call src_next
ed_item:
        ld a,'"'
        call em_char
ed_item_lp:
        call src_raw
        or a
        jr z,ed_item_fim
        cp ':'
        jr z,ed_item_fim
        cp ','
        jr z,ed_item_virgula
        cp '"'
        jr z,ed_item_aspas
        cp 92
        jr nz,ed_item_char
        ld a,92
        call em_char
        ld a,92
        call em_char
        jr ed_item_avanca
ed_item_aspas:
        ; aspas dentro do item: so delimitam; nao emite
        jr ed_item_avanca
ed_item_char:
        call em_char
ed_item_avanca:
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        jr ed_item_lp
ed_item_virgula:
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        ld hl,str_dados_sep
        call em_str
        jr ed_item
ed_item_fim:
        ld hl,str_dados_sep
        call em_str
        jr ed_stmt

; ============================================================
; comandos de uma linha
; ============================================================
emite_comandos:
ec_stmt:
        call src_peek
        or a
        ret z
        cp ':'
        jr nz,ec_go
        call src_next
        jr ec_stmt
ec_go:
        ld hl,(src_ptr)
        ld (stmt_src),hl
        ld hl,(out_ptr)
        ld (stmt_out),hl
        xor a
        ld (expr_erro),a
        ld (temp_conta),a
        ld (sb_conta),a
        call emite_comando
        ld a,(expr_erro)
        or a
        jr z,ec_stmt
        ; volta atras e emite como nao traduzido
        ld hl,(stmt_out)
        ld (out_ptr),hl
        call emite_nao_traduzido
        ld hl,(stmt_src)
        ld (src_ptr),hl
        call pula_comando
        jr ec_stmt

emite_nao_traduzido:
        ld hl,str_nao_trad
        call em_str
        call em_detok
        ld hl,str_nao_trad_fim
        jp em_str

; um comando; src_ptr no inicio. Em caso de erro de expressao,
; expr_erro=1 e o chamador refaz como comentario.
emite_comando:
        call src_peek
        cp $80
        jr nc,ec_token
        ; atribuicao sem LET
        jp cmd_atribuicao
ec_token:
        cp $88                  ; LET
        jp z,cmd_let
        cp $97                  ; PRINT
        jp z,cmd_print
        cp $85                  ; INPUT
        jp z,cmd_input
        cp $8B                  ; IF
        jp z,cmd_if
        cp $89                  ; GOTO
        jp z,cmd_goto
        cp $8D                  ; GOSUB
        jp z,cmd_gosub
        cp $8E                  ; RETURN
        jp z,cmd_return
        cp $81                  ; FOR
        jp z,cmd_for
        cp $82                  ; NEXT
        jp z,cmd_next
        cp $8F                  ; REM
        jp z,cmd_rem
        cp $80                  ; END
        jp z,cmd_end
        cp $90                  ; STOP
        jp z,cmd_end
        cp $92                  ; ON
        jp z,cmd_on
        cp $83                  ; DATA
        jp z,cmd_data
        cp $87                  ; READ
        jp z,cmd_read
        cp $8C                  ; RESTORE
        jp z,cmd_restore
        cp $86                  ; DIM
        jp z,cmd_dim
        cp $96                  ; POKE
        jp z,cmd_poke
        cp $93                  ; HOME
        jp z,cmd_home
        cp $9D                  ; TEXT
        jp z,cmd_home
        cp $9C                  ; COLOR
        jp z,cmd_color
        cp $9E                  ; PLOT
        jp z,cmd_plot
        cp $A0                  ; UNPLOT
        jp z,cmd_unplot
        cp $84                  ; EXIT
        jp z,cmd_exit
        cp $E1                  ; BEEP
        jp z,cmd_beep
        cp $E2                  ; NOBEEP
        jp z,cmd_nobeep
        cp $E3                  ; GR6
        jp z,cmd_gr6
        ; demais: nao traduzido
        call emite_nao_traduzido
        jp pula_comando

cmd_let:
        call src_next
        jp cmd_atribuicao

; var = expr  /  var$ = expr$  /  vetor(idx) = expr
cmd_atribuicao:
        call le_id
        jp c,expr_falha
        call src_peek
        cp '('
        jr z,ca_vetor
        ld a,(id_tipo)
        or a
        jr nz,ca_texto
        call espera_igual
        ret c
        ld hl,str_atr
        call em_linha
        call em_var_nome
        ld hl,str_virgula
        call em_str
        call parse_expr_num
        ld hl,str_fecha_pv
        jp em_str
ca_texto:
        call espera_igual
        ret c
        ld hl,str_strcpy
        call em_linha
        call em_var_nome
        ld hl,str_virgula
        call em_str
        call parse_expr_str
        ld hl,str_fecha_pv
        jp em_str
ca_vetor:
        ld a,(id_tipo)
        add a,2
        ld (id_tipo),a
        push af
        call src_next           ; consome '('
        call em_indent
        pop af
        cp 3
        jr z,ca_vetor_str
        ld hl,str_atr
        call em_str
        call em_var_nome
        ld hl,str_indice_ini
        call em_str
        call parse_expr_num
        ld hl,str_indice_fim
        call em_str
        call espera_igual
        ret c
        ld hl,str_virgula
        call em_str
        call parse_expr_num
        ld hl,str_fecha_pv
        jp em_str
ca_vetor_str:
        ld hl,str_strcpy
        call em_str
        call em_var_nome
        ld hl,str_indice_ini
        call em_str
        call parse_expr_num
        ld hl,str_indice_fim
        call em_str
        call espera_igual
        ret c
        ld hl,str_virgula
        call em_str
        call parse_expr_str
        ld hl,str_fecha_pv
        jp em_str

; apos indice: parse_expr_num emitiu numero*; fecha com de_int
; (o '[' ja emitido; falta converter) - tratado em str_de_int_fim

espera_igual:
        call src_peek
        cp '='
        jr z,ei_ok
        cp $C6                  ; = tokenizado
        jr nz,expr_falha_c
ei_ok:
        call src_next
        or a
        ret
expr_falha_c:
        call expr_falha
        scf
        ret
consome_virgula:
        call src_peek
        cp ','
        jp nz,expr_falha
        jp src_next

expr_falha:
        ld a,1
        ld (expr_erro),a
        ret

em_linha:                       ; HL=texto com indentacao
        push hl
        call em_indent
        pop hl
        jp em_str

em_indent:
        ld hl,str_indent
        jp em_str

cmd_print:
        call src_next
        call src_peek
        or a
        jp z,cp_nl
        cp ':'
        jp z,cp_nl
cp_item:
        xor a
        ld (temp_conta),a
        ld (sb_conta),a
        call src_peek
        cp $B6                  ; TAB(
        jr z,cp_tab
        cp $B9                  ; SPC(
        jr z,cp_tab
        cp $BD                  ; VTAB(
        jr z,cp_vtab
        ; expressao numerica ou texto: decide pelo inicio
        call expr_eh_texto
        jr c,cp_texto
        ld hl,str_imp_num
        call em_linha
        call parse_expr_num
        ld hl,str_imp_num_fim
        call em_str
        jr cp_sep
cp_texto:
        ld hl,str_imp_txt
        call em_linha
        call parse_expr_str
        ld hl,str_fecha_pv
        call em_str
cp_sep:
        call src_peek
        cp ';'
        jr z,cp_semi
        cp ','
        jr z,cp_virgula
        jp cp_nl
cp_semi:
        call src_next
        call src_peek
        or a
        ret z
        cp ':'
        ret z
        jr cp_item
cp_virgula:
        call src_next
        ld hl,str_imp_tab
        call em_linha
        call src_peek
        or a
        ret z
        cp ':'
        ret z
        jr cp_item
cp_tab:
        ld hl,str_rep_esp
        jr cp_funcao
cp_vtab:
        ld hl,str_rep_que
cp_funcao:
        push hl
        call src_next
        ld hl,str_esp
        call em_linha
        call parse_expr_num
        pop hl
        call em_str
        call src_peek
        cp ')'
        jr nz,cp_sep
        call src_next
        jr cp_sep
cp_nl:
        call em_indent
        ld hl,str_imp_nl
        jp em_str

cmd_input:
        call src_next
        call src_peek
        cp '"'
        jr nz,ci_vars
        ld hl,str_imp_txt
        call em_linha
        call parse_expr_str
        ld hl,str_fecha_pv
        call em_str
        call src_peek
        cp ';'
        jr z,ci_consume
        cp ','
        jr nz,ci_vars
ci_consume:
        call src_next
ci_vars:
        call le_id
        jp c,expr_falha
        call src_peek
        cp '('
        jp z,expr_falha         ; INPUT em vetor: nao traduzido
        ld a,(id_tipo)
        or a
        jr nz,ci_texto
        ld hl,str_ler_num
        call em_linha
        call em_var_nome
        ld hl,str_ler_num_fim
        call em_str
        jr ci_mais
ci_texto:
        ld hl,str_ler_txt
        call em_linha
        call em_var_nome
        ld hl,str_ler_txt_fim
        call em_str
ci_mais:
        call src_peek
        cp ','
        ret nz
        call src_next
        jr ci_vars

cmd_if:
        call src_next
        ld hl,str_if
        call em_linha
        call parse_expr_num
        ld hl,str_if_fim
        call em_str
        call src_peek
        cp $BA                  ; THEN
        jp nz,expr_falha
        call src_next
        call src_peek
        cp '0'
        jr c,ci_stmts
        cp '9'+1
        jr nc,ci_stmts
        call le_numero_linha    ; HL=numero
        push hl
        ld hl,str_goto
        call em_linha
        pop hl
        call em_u16
        ld hl,str_ponto_virg
        call em_str
        call src_peek
        cp ':'
        jr nz,ci_fecha
        call src_next
        call emite_comandos
ci_fecha:
        call em_indent
        ld hl,str_fecha_chave
        jp em_str
ci_stmts:
        call emite_comandos
        jr ci_fecha

le_numero_linha:                ; HL=valor decimal em src
        ld hl,0
lnl_lp:
        call src_raw
        cp '0'
        ret c
        cp '9'+1
        ret nc
        sub '0'
        ld e,a
        ld d,0
        push de
        ld d,h
        ld e,l
        add hl,hl
        add hl,hl
        add hl,de
        add hl,hl               ; *10
        pop de
        add hl,de
        push hl
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        pop hl
        jr lnl_lp

cmd_goto:
        call src_next
        call le_numero_linha
        push hl
        ld hl,str_goto
        call em_linha
        pop hl
        call em_u16
        ld hl,str_ponto_virg
        jp em_str

cmd_gosub:
        call src_next
        call le_numero_linha
        ld (gosub_destino),hl
        ld a,(gosub_seq)
        ld (gosub_id),a
        inc a
        ld (gosub_seq),a
        ld hl,str_gosub_ini
        call em_linha
        ld a,(gosub_id)
        ld l,a
        ld h,0
        call em_u16
        ld hl,str_gosub_mei_
        call em_str
        ld hl,(gosub_destino)
        call em_u16
        ld hl,str_gosub_fim
        call em_str
        ld a,(gosub_id)
        ld l,a
        ld h,0
        call em_u16
        ld hl,str_rotulo_fim
        jp em_str

cmd_return:
        call src_next
        ld hl,str_return_ini
        call em_linha
        ld a,(gosub_count)
        or a
        jr z,cr_fim
        ld b,a
        ld c,0
cr_lp:
        push bc
        ld hl,str_case
        call em_linha
        pop bc
        push bc
        ld a,c
        ld l,a
        ld h,0
        call em_u16
        ld hl,str_case_goto
        call em_str
        pop bc
        push bc
        ld a,c
        ld l,a
        ld h,0
        call em_u16
        ld hl,str_ponto_virg
        call em_str
        pop bc
        inc c
        djnz cr_lp
cr_fim:
        call em_indent
        ld hl,str_return_fim
        jp em_str

cmd_for:
        call src_next
        call le_id
        jp c,expr_falha
        ld a,(id_tipo)
        or a
        jp nz,expr_falha
        ; guarda nome da variavel do FOR
        ld hl,id_buf
        ld de,for_nome
        ld bc,12
        ldir
        call espera_igual
        ret c
        ld hl,str_atr
        call em_linha
        ld a,'v'
        call em_char
        ld a,'_'
        call em_char
        ld hl,for_nome
        call em_str
        ld hl,str_virgula
        call em_str
        call parse_expr_num
        ld hl,str_fecha_pv
        call em_str
        call src_peek
        cp $B7                  ; TO
        jp nz,expr_falha
        call src_next
        ld a,(for_nivel)
        cp 8
        jp nc,expr_falha
        ld (for_id),a
        inc a
        ld (for_nivel),a
        ld a,(for_id)           ; guarda nome p/ o NEXT
        ld l,a
        ld h,0
        ld e,l
        ld d,h
        add hl,hl
        add hl,de
        add hl,hl
        add hl,hl               ; x12
        ld de,for_vars
        add hl,de
        ex de,hl
        ld hl,for_nome
        ld bc,12
        ldir
        ld hl,str_atr_lim
        call em_linha
        ld a,(for_id)
        add a,'0'
        call em_char
        ld hl,str_temp_fim
        call em_str
        call parse_expr_num
        ld hl,str_fecha_pv
        call em_str
        ; STEP opcional
        ld hl,str_atr_pas
        call em_linha
        ld a,(for_id)
        add a,'0'
        call em_char
        ld hl,str_temp_fim
        call em_str
        call src_peek
        cp $BC                  ; STEP
        jr nz,cf_step1
        call src_next
        call parse_expr_num
        jr cf_step_fim
cf_step1:
        ld hl,str_num_um
        call em_str
cf_step_fim:
        ld hl,str_fecha_pv
        call em_str
        call em_indent
        ld hl,str_do
        jp em_str

cmd_next:
        call src_next
        call src_peek
        cp 'A'
        jr c,cn_sem_nome
        cp 'Z'+1
        jr nc,cn_sem_nome
        call le_id              ; nome opcional, ignorado
cn_sem_nome:
        ld a,(for_nivel)
        or a
        jp z,expr_falha
        dec a
        ld (for_nivel),a
        ld (for_id),a
        ; soma(&v_N,&v_N,&pas[i]);}while(continua(&v_N,&lim[i],&pas[i]));
        ld hl,str_next_ini
        call em_linha
        call cn_nome
        ld hl,str_next_mei_
        call em_str
        call cn_nome
        ld hl,str_next_pas
        call em_str
        ld a,(for_id)
        add a,'0'
        call em_char
        ld hl,str_next_while
        call em_str
        call cn_nome
        ld hl,str_next_con
        call em_str
        call cn_nome
        ld hl,str_next_lim
        call em_str
        ld a,(for_id)
        add a,'0'
        call em_char
        ld hl,str_next_pas2
        call em_str
        ld a,(for_id)
        add a,'0'
        call em_char
        ld hl,str_next_fim2
        call em_str
        jp em_str
cn_nome:
        ld a,(for_id)
        ld l,a
        ld h,0
        ld e,l
        ld d,h
        add hl,hl
        add hl,de
        add hl,hl
        add hl,hl               ; x12
        ld de,for_vars
        add hl,de
        jp em_str

cmd_rem:
        ld hl,str_coment_ini
        call em_linha
        call em_detok
        ld hl,str_coment_fim
        call em_str
        jp pula_linha

cmd_end:
        call src_next
        call em_indent
        ld hl,str_goto_fim
        jp em_str

cmd_exit:
        call src_next
        call em_indent
        ld hl,str_sair
        jp em_str

cmd_on:
        call src_next
        ld hl,str_on_ini
        call em_linha
        call parse_expr_num
        ld hl,str_on_mei_
        call em_str
        call src_peek
        cp $89                  ; GOTO
        jr z,co_goto
        cp $8D                  ; GOSUB
        jp nz,expr_falha
        ld a,1
        ld (on_gosub),a
        jr co_lista
co_goto:
        xor a
        ld (on_gosub),a
co_lista:
        call src_next
        ld c,1                  ; caso
co_item:
        push bc
        call le_numero_linha
        ld (gosub_destino),hl
        ld hl,str_case
        call em_linha
        pop bc
        push bc
        ld a,c
        ld l,a
        ld h,0
        call em_u16
        ld a,(on_gosub)
        or a
        jr nz,co_item_gosub
        ld hl,str_case_linha
        call em_str
        ld hl,(gosub_destino)
        call em_u16
        ld hl,str_case_fim
        call em_str
        jr co_mais
co_item_gosub:
        ld a,(gosub_seq)
        ld (gosub_id),a
        inc a
        ld (gosub_seq),a
        ld hl,str_case_gosub
        call em_str
        ld a,(gosub_id)
        ld l,a
        ld h,0
        call em_u16
        ld hl,str_gosub_mei_
        call em_str
        ld hl,(gosub_destino)
        call em_u16
        ld hl,str_case_fim
        call em_str
        ld hl,str_retorno
        call em_linha
        ld a,(gosub_id)
        ld l,a
        ld h,0
        call em_u16
        ld hl,str_rotulo_fim
        call em_str
co_mais:
        pop bc
        call src_peek
        cp ','
        jr nz,co_fim
        call src_next
        inc c
        jp co_item
co_fim:
        call em_indent
        ld hl,str_on_fim
        jp em_str

cmd_data:
        ld hl,str_coment_ini
        call em_linha
        call em_detok
        ld hl,str_coment_fim
        call em_str
        jp pula_comando

cmd_read:
        call src_next
crd_var:
        call le_id
        jp c,expr_falha
        call src_peek
        cp '('
        jp z,expr_falha
        ld a,(id_tipo)
        or a
        jr nz,crd_texto
        ld hl,str_le_dado_num
        call em_linha
        call em_var_nome
        ld hl,str_le_dado_fim
        call em_str
        jr crd_mais
crd_texto:
        ld hl,str_le_dado_txt
        call em_linha
        call em_var_nome
        ld hl,str_le_dado_fim
        call em_str
crd_mais:
        call src_peek
        cp ','
        ret nz
        call src_next
        jr crd_var

cmd_restore:
        call src_next
        call em_indent
        ld hl,str_restore
        jp em_str

cmd_dim:
        ld hl,str_coment_ini
        call em_linha
        call em_detok
        ld hl,str_dim_nota
        call em_str
        jp pula_comando

cmd_poke:
        call src_next
        ld hl,str_poke
        call em_linha
        call parse_expr_num
        call consome_virgula
        ld hl,str_poke_mei
        call em_str
        call parse_expr_num
        ld hl,str_poke_fim
        jp em_str

cmd_home:
        call src_next
        call em_indent
        ld hl,str_home
        jp em_str

cmd_color:
        call src_next
        ld hl,str_color
        call em_linha
        call parse_expr_num
        ld hl,str_fecha_pv
        jp em_str

cmd_plot:
        call src_next
        ld hl,str_plot
        call em_linha
        call parse_expr_num
        call consome_virgula
        ld hl,str_virgula_deint
        call em_str
        call parse_expr_num
        ld hl,str_fecha_deint
        jp em_str

cmd_unplot:
        call src_next
        ld hl,str_unplot_ini
        call em_linha
        call parse_expr_num
        call consome_virgula
        ld hl,str_virgula_deint
        call em_str
        call parse_expr_num
        ld hl,str_unplot_fim
        jp em_str

cmd_beep:
        call src_next
        call em_indent
        ld hl,str_beep
        jp em_str

cmd_nobeep:
        call src_next
        call em_indent
        ld hl,str_nobeep
        jp em_str

cmd_gr6:
        call src_next
        call em_indent
        ld hl,str_gr6
        jp em_str

; ============================================================
; expressoes
; ============================================================
temp_alloc:                     ; A=indice 0..7
        ld a,(temp_conta)
        cp 8
        jr nc,ta_erro
        push af
        inc a
        ld (temp_conta),a
        pop af
        ret
ta_erro:
        call expr_falha
        xor a
        ret

sb_alloc:
        ld a,(sb_conta)
        cp 4
        jr nc,ta_erro
        push af
        inc a
        ld (sb_conta),a
        pop af
        ret

; insere "HL(&t[N]," na marca DE (out_ptr guardado)
binop_prefix:                   ; HL=nome, DE=marca
        push de
        ld de,ins_buf
        ld (ins_ptr),de
        ld a,'('
        ld (de),a
        inc de
        ld (ins_ptr),de
bp_copy:
        ld (ins_ptr),de
        call bp_append
        ld de,(ins_ptr)
bp_temp:
        ld hl,str_temp_ini
        call bp_append
        call temp_alloc
        call temp_push
        add a,'0'
        ld hl,(ins_ptr)
        ld (hl),a
        inc hl
        ld (ins_ptr),hl
        ld hl,str_temp_fim
        call bp_append
        ld hl,(prefix_extra)
        ld a,h
        or l
        jr z,bp_sem_extra
        call bp_append
bp_sem_extra:
        ld hl,(ins_ptr)
        xor a
        ld (hl),a
        ld hl,ins_buf
        pop de
        jp em_insert
bp_append:                      ; HL=texto -> ins_buf (dicionario)
        ld de,(ins_ptr)
bpa_lp:
        ld a,(hl)
        or a
        jr z,bpa_fim
        inc hl
        cp 128
        jr nc,bpa_dic
        ld (de),a
        inc de
        jr bpa_lp
bpa_dic:
        push hl
        push de
        call dic_entrada
        pop de
bpa_dic_lp:
        ld a,(hl)
        or a
        jr z,bpa_dic_fim
        ld (de),a
        inc hl
        inc de
        jr bpa_dic_lp
bpa_dic_fim:
        pop hl
        jr bpa_lp
bpa_fim:
        ld (ins_ptr),de
        ret

; idem p/ texto: "HL(&sb[N],"
cat_prefix:
        push de
        ld de,ins_buf
        ld (ins_ptr),de
        ld a,'('
        ld (de),a
        inc de
        ld (ins_ptr),de
cp_copy:
        ld (ins_ptr),de
        call bp_append
        ld de,(ins_ptr)
cp_temp:
        ld hl,str_sb_ini
        call bp_append
        call sb_alloc
        or $80
        call temp_push
        and $7F
        add a,'0'
        ld hl,(ins_ptr)
        ld (hl),a
        inc hl
        ld (ins_ptr),hl
        ld hl,str_temp_fim
        call bp_append
        ld hl,(prefix_extra)
        ld a,h
        or l
        jr z,np_sem_extra
        call bp_append
np_sem_extra:
        ld hl,(ins_ptr)
        xor a
        ld (hl),a
        ld hl,ins_buf
        pop de
        jp em_insert

temp_push:                      ; A=indice (bit7=sb), retorna A
        push hl
        push de
        ld e,a
        ld a,(temp_sp)
        ld l,a
        inc a
        ld (temp_sp),a
        ld h,0
        ld d,h
        ld a,l
        ld l,a
        push de
        ld de,temp_stack
        add hl,de
        pop de
        ld (hl),e
        ld a,e
        pop de
        pop hl
        ret

em_sufixo:                      ; "),&t[N])" ou "),&sb[N])"
        ld a,(temp_sp)
        dec a
        ld (temp_sp),a
        ld e,a
        ld d,0
        ld hl,temp_stack
        add hl,de
        ld a,(hl)
        ld (sufixo_idx),a
        bit 7,a
        jr nz,es_ini_sb
        ld hl,str_sufixo_ini
        jr es_ini
es_ini_sb:
        ld hl,str_sufixo_ini_sb
es_ini:
        call em_str
        ld a,(sufixo_idx)
        bit 7,a
        jr nz,es_sb
        ld hl,str_sufixo_t
        call em_str
        ld a,(sufixo_idx)
        jr es_num
es_sb:
        ld hl,str_sufixo_sb
        call em_str
        ld a,(sufixo_idx)
        and $7F
es_num:
        add a,'0'
        call em_char
        ld hl,str_sufixo_fim
        jp em_str

em_sufixo_sb:
        ld a,(temp_sp)
        dec a
        ld (temp_sp),a
        ld e,a
        ld d,0
        ld hl,temp_stack
        add hl,de
        ld a,(hl)
        and $7F
        ld (sb_id),a
        ld hl,str_sufixo_sb2
        call em_str
        call em_sb_id
        ld a,']'
        call em_char
        ld a,')'
        jp em_char

parse_expr_num:
        jp parse_or

parse_or:
        ld hl,parse_and
        ld de,ops_or
        jp binop_nivel
parse_and:
        ld hl,parse_not
        ld de,ops_and
        jp binop_nivel
parse_add:
        ld hl,parse_term
        ld de,ops_add
        jp binop_nivel
parse_term:
        ld hl,parse_unary
        ld de,ops_term
        jp binop_nivel
ops_or:         defb $C4,0
                defw str_cmp,str_ver,str_ou_suf
                defb 0
ops_and:        defb $C3,0
                defw str_cmp,str_ver,str_e_suf
                defb 0
ops_add:        defb '+',$BE
                defw str_som,0,str_virgula
                defb '-',$BF
                defw str_sub,0,str_virgula
                defb 0
ops_term:       defb '*',$C0
                defw str_mul,0,str_virgula
                defb '/',$C1
                defw str_div,0,str_virgula
                defb 0
; HL=subparser DE=tabela (char,char,nome16)*,0
binop_nivel:
        push hl                 ; subparser
        push de                 ; tabela
        ld hl,(out_ptr)
        push hl                 ; marca
        ld hl,(nivel_sub)
        push hl
        ld hl,(nivel_ops)
        push hl
        ld hl,6
        add hl,sp
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld (nivel_ops),de
        inc hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld (nivel_sub),de
        call nivel_call
bn_lp:
        call src_peek
        ld (nivel_char),a
        ld hl,(nivel_ops)
bn_scan:
        ld a,(hl)
        or a
        jp z,bn_fim
        ld b,a
        inc hl
        ld a,(hl)
        ld (nivel_char2),a
        inc hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld (nivel_nome_tmp),de
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld (nivel_extra_tmp),de
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld (nivel_suf_tmp),de
        ld (nivel_next),hl
        ld de,(nivel_nome_tmp)
        ld a,(nivel_char)
        cp b
        jr z,bn_match
        ld a,(nivel_char2)
        or a
        jr z,bn_next
        ld b,a
        ld a,(nivel_char)
        cp b
        jr z,bn_match
bn_next:
        ld hl,(nivel_next)
        jr bn_scan
bn_match:
        ld (nivel_nome),de
        ld de,(nivel_extra_tmp)
        ld (prefix_extra),de
        ld de,(nivel_suf_tmp)
        ld (nivel_suf),de
        call src_next
        ld hl,4
        add hl,sp
        ld e,(hl)
        inc hl
        ld d,(hl)               ; marca
        ld hl,(nivel_nome)
        call binop_prefix
        call limpa_extra
        ld hl,(nivel_suf)
        call em_str
        call nivel_call
        ld hl,(nivel_extra_tmp)
        ld a,h
        or l
        jr z,bn_sem_fecha
        ld a,')'
        call em_char
bn_sem_fecha:
        call em_sufixo
        jp bn_lp
bn_fim:
        pop hl
        ld (nivel_ops),hl
        pop hl
        ld (nivel_sub),hl
        pop hl                  ; marca
        pop de                  ; tabela
        pop hl                  ; subparser
        ret
nivel_call:
        ld hl,(nivel_sub)
        jp (hl)

parse_not:
        call src_peek
        cp $BB                  ; NOT
        jr nz,parse_cmp
        call src_next
        ld hl,str_nao_extra
        ld (prefix_extra),hl
        ld hl,str_cmp
        ld de,(out_ptr)
        call binop_prefix
        call limpa_extra
        call parse_not
        ld a,')'
        call em_char
        jp em_sufixo

parse_cmp:
        ld hl,(out_ptr)
        push hl
        call parse_add
        call src_peek
        cp '='
        jr z,pc_igual
        cp '<'
        jr z,pc_menor
        cp '>'
        jr z,pc_maior
        cp $C5                  ; > token
        jr z,pc_maior_tok
        cp $C6                  ; = token
        jr z,pc_igual_tok
        cp $C7                  ; < token
        jr z,pc_menor_tok
        pop hl
        ret
pc_igual:
        call src_next
        ld hl,str_igu
        jr pc_go
pc_igual_tok:
        call src_next
        ld hl,str_igu
        jr pc_go
pc_maior_tok:
        call src_next
        call src_peek
        cp '='
        jr z,pc_maiorig
        cp $C6
        jr z,pc_maiorig
        ld hl,str_mai
        jr pc_go
pc_maior:
        call src_next
        call src_peek
        cp '='
        jr z,pc_maiorig
        cp $C6
        jr z,pc_maiorig
        ld hl,str_mai
        jr pc_go
pc_maiorig:
        call src_next
        ld hl,str_maa
        jr pc_go
pc_menor_tok:
        call src_next
        jr pc_menor2
pc_menor:
        call src_next
pc_menor2:
        call src_peek
        cp '='
        jr z,pc_menorig
        cp $C6
        jr z,pc_menorig
        cp '>'
        jr z,pc_diferente
        cp $C5
        jr z,pc_diferente
        ld hl,str_men
        jr pc_go
pc_menorig:
        call src_next
        ld hl,str_mei
        jr pc_go
pc_diferente:
        call src_next
        ld hl,str_dif
pc_go:
        ld (pc_op),hl
        pop de
        ld hl,str_comparar
        ld (prefix_extra),hl
        ld hl,str_cmp
        call binop_prefix
        call limpa_extra
        ld a,','
        call em_char
        call parse_add
        ld hl,(pc_op)
        call em_str
        jp em_sufixo

parse_unary:
        call src_peek
        cp '-'
        jr z,pu_neg
        cp $BF
        jr z,pu_neg
        cp '+'
        jr z,pu_mais
        cp $BE
        jr z,pu_mais
        jp parse_power
pu_mais:
        call src_next
        jp parse_unary
pu_neg:
        call src_next
        ld hl,str_neg
        ld de,(out_ptr)
        call binop_prefix
        call parse_unary
        jp em_sufixo

parse_power:
        ld hl,(out_ptr)
        push hl
        call parse_primary
        call src_peek
        cp '^'
        jr z,pp_go
        cp $C2
        jr z,pp_go
        pop hl
        ret
pp_go:
        call src_next
        pop de
        ld hl,str_pot
        call binop_prefix
        ld a,','
        call em_char
        call parse_unary
        jp em_sufixo

parse_primary:
        call src_peek
        cp '('
        jr z,ppr_paren
        cp '"'
        jp z,expr_falha
        cp '0'
        jr c,ppr_id
        cp '9'+1
        jr c,ppr_numero
        cp '.'
        jr z,ppr_numero
ppr_id:
        cp 'A'
        jp c,ppr_token
        cp 'Z'+1
        jp nc,ppr_token
        call le_id
        jp c,expr_falha
        ld a,(id_tipo)
        or a
        jp nz,expr_falha        ; variavel texto em expr numerica
        call src_peek
        cp '('
        jr z,ppr_vetor
        ld a,'&'
        call em_char
        jp em_var_nome
ppr_vetor:
        ld a,2
        ld (id_tipo),a
        call src_next
        ld a,'&'
        call em_char
        call em_var_nome
        ld hl,str_indice_ini
        call em_str
        call parse_expr_num
        ld hl,str_indice_fim
        call em_str
        call src_peek
        cp ')'
        jp nz,expr_falha
        jp src_next
ppr_paren:
        call src_next
        ld a,'('
        call em_char
        call parse_expr_num
        ld a,')'
        call em_char
        call src_peek
        cp ')'
        jp nz,expr_falha
        jp src_next
ppr_numero:
        ld hl,str_num_ini
        call em_str
        call temp_alloc
        add a,'0'
        call em_char
        ld hl,str_num_mei_
        call em_str
ppr_num_lp:
        call src_raw
        cp '0'
        jr c,ppr_num_ponto
        cp '9'+1
        jr c,ppr_num_char
ppr_num_ponto:
        cp '.'
        jr z,ppr_num_char
        cp 'E'
        jr z,ppr_num_exp
        jr ppr_num_fim
ppr_num_exp:
        call em_char
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        call src_raw
        cp '+'
        jr z,ppr_num_char
        cp '-'
        jr z,ppr_num_char
        jr ppr_num_lp
ppr_num_char:
        call em_char
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        jr ppr_num_lp
ppr_num_fim:
        ld hl,str_num_fim
        jp em_str
ppr_token:
        cp $C8
        jp c,expr_falha
        cp $E0
        jr c,ppr_funcao
        jp expr_falha
ppr_funcao:
        ; A=token $C8-$DF
        ld (func_token),a
        cp $CB                  ; USR
        jp z,expr_falha
        cp $CC                  ; FRE
        jp z,expr_falha
        cp $CD                  ; INP
        jp z,expr_falha
        cp $CE                  ; POS
        jp z,expr_falha
        cp $D9                  ; STR$ texto
        jp z,expr_falha
        cp $DC                  ; CHR$
        jp z,expr_falha
        cp $DD
        jp z,expr_falha
        cp $DE
        jp z,expr_falha
        cp $DF
        jp z,expr_falha
        call src_next           ; consome token
        call src_peek
        cp '('
        jp nz,expr_falha
        call src_next
        ; nome do ajudante pela tabela
        ld a,(func_token)
        sub $C8
        ld b,a
        ld hl,func_nomes
        ld a,b
        or a
        jr z,ppr_func_nome
ppr_func_skip:
        ld a,(hl)
        inc hl
        or a
        jr nz,ppr_func_skip
        djnz ppr_func_skip
ppr_func_nome:
        push hl
        call limpa_extra
        ld a,(func_token)
        ld c,a
        ld hl,func_extras
pfn_lp:
        ld b,(hl)
        inc hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld a,c
        cp b
        jr z,pfn_set
        ld a,b
        or a
        jr nz,pfn_lp
        jr pfn_go
pfn_set:
        ex de,hl
        ld (prefix_extra),hl
pfn_go:
        pop hl
        jr pfn_prefix
func_extras:
        defb $C8
        defw str_extra_sin
        defb $D7
        defw str_extra_pek
        defb $D8
        defw str_extra_tam
        defb $DB
        defw str_extra_cod
        defb 0
        defw 0
pfn_prefix:
        ld de,(out_ptr)
        call binop_prefix       ; nome(&t[N],
        call limpa_extra
        ld a,(func_token)
        cp $D8                  ; LEN(texto)
        jr z,ppr_arg_texto
        cp $DA                  ; VAL(texto)
        jr z,ppr_arg_texto
        cp $DB                  ; ASC(texto)
        jr z,ppr_arg_texto
        call parse_expr_num
        jr ppr_func_fim
ppr_arg_texto:
        call parse_expr_str
ppr_func_fim:
        ld a,(func_token)
        cp $DB
        jr nz,pff_1
        ld hl,str_cod_fim
        call em_str
        jr pff_go
pff_1:
        cp $C8
        jr z,pff_fecha
        cp $D7
        jr z,pff_fecha
        cp $D8
        jr nz,pff_go
pff_fecha:
        ld a,')'
        call em_char
pff_go:
        call em_sufixo
        call src_peek
        cp ')'
        jp nz,expr_falha
        jp src_next

; ---------- expressao de texto ----------
parse_expr_str:
        ld hl,(out_ptr)
        push hl
        call parse_str_primary
pes_lp:
        call src_peek
        cp '+'
        jr z,pes_cat
        cp $BE
        jr z,pes_cat
        pop hl
        ret
pes_cat:
        call src_next
        pop de
        push de
        ld hl,str_cat
        call cat_prefix
        ld a,','
        call em_char
        call parse_str_primary
        call em_sufixo
        jr pes_lp

parse_str_primary:
        call src_peek
        cp '"'
        jr z,psp_literal
        cp '('
        jp z,psp_paren
        cp $E8                  ; INKEY$
        jp z,psp_inkey
        cp $D9                  ; STR$
        jp z,psp_str
        cp $DC                  ; CHR$
        jp z,psp_chr
        cp $DD                  ; LEFT$
        jp z,psp_left
        cp $DE                  ; RIGHT$
        jp z,psp_right
        cp $DF                  ; MID$
        jp z,psp_mid
        cp 'A'
        jp c,expr_falha
        cp 'Z'+1
        jp nc,expr_falha
        call le_id
        jp c,expr_falha
        ld a,(id_tipo)
        cp 1
        jp nz,expr_falha
        call src_peek
        cp '('
        jr z,psp_vetor
        jp em_var_nome
psp_vetor:
        ld a,3
        ld (id_tipo),a
        call src_next
        call em_var_nome
        ld hl,str_indice_ini
        call em_str
        call parse_expr_num
        ld hl,str_indice_fim
        call em_str
        call src_peek
        cp ')'
        jp nz,expr_falha
        jp src_next
psp_literal:
        call src_next           ; consome aspas
        ld a,'"'
        call em_char
psp_lit_lp:
        call src_raw
        or a
        jp z,expr_falha
        cp '"'
        jr z,psp_lit_fim
        cp 92
        jr nz,psp_lit_char
        ld a,92
        call em_char
        ld a,92
        call em_char
        jr psp_lit_avanca
psp_lit_char:
        call em_char
psp_lit_avanca:
        ld hl,(src_ptr)
        inc hl
        ld (src_ptr),hl
        jr psp_lit_lp
psp_lit_fim:
        call src_next
        ld a,'"'
        jp em_char
psp_paren:
        call src_next
        ld a,'('
        call em_char
        call parse_expr_str
        ld a,')'
        call em_char
        call src_peek
        cp ')'
        jp nz,expr_falha
        jp src_next
psp_inkey:
        call src_next
        call sb_alloc
        ld (sb_id),a
        ld hl,str_tecla_ini
        call em_str
        call em_sb_id
        ld hl,str_tecla_mei
        call em_str
        call em_sb_id
        ld hl,str_tecla_fim
        call em_str
        call em_sb_id
        ld a,']'
        call em_char
        ld a,')'
        jp em_char
em_sb_id:
        ld a,(sb_id)
        add a,'0'
        jp em_char

psp_str:
        ld hl,str_texto_num
        jr psp_func_num
psp_chr:
        ld hl,str_chr_
psp_func_num:
        push hl
        call src_next
        call src_peek
        cp '('
        jp nz,expr_falha
        call src_next
        pop hl
        ld de,(out_ptr)
        call cat_prefix
        call parse_expr_num
        call em_sufixo
        call src_peek
        cp ')'
        jp nz,expr_falha
        jp src_next
psp_left:
        ld hl,str_esq
        jr psp_func_2
psp_right:
        ld hl,str_dir
psp_func_2:
        push hl
        call src_next
        call src_peek
        cp '('
        jp nz,expr_falha
        call src_next
        pop hl
        ld de,(out_ptr)
        call cat_prefix
        call parse_expr_str
        call consome_virgula
        ld hl,str_virgula_dei
        call em_str
        call parse_expr_num
        ld hl,str_fecha_dei
        call em_str
        call em_sufixo
        call src_peek
        cp ')'
        jp nz,expr_falha
        jp src_next
psp_mid:
        call src_next
        call src_peek
        cp '('
        jp nz,expr_falha
        call src_next
        ld hl,str_mei_
        ld de,(out_ptr)
        call cat_prefix
        call parse_expr_str
        call consome_virgula
        ld hl,str_virgula_dei
        call em_str
        call parse_expr_num
        call src_peek
        cp ','
        jr nz,psp_mid_2
        call src_next
        ld hl,str_virgula_deint
        call em_str
        call parse_expr_num
        ld hl,str_fecha_dei2
        call em_str
        jr psp_mid_fim
psp_mid_2:
        ld hl,str_mei__2
        call em_str
psp_mid_fim:
        call em_sufixo_sb
        call src_peek
        cp ')'
        jp nz,expr_falha
        jp src_next

; carry=1 se a expressao comeca como texto
expr_eh_texto:
        ld hl,(src_ptr)
        push hl
        call eet_scan
        pop hl
        ld (src_ptr),hl
        ret
eet_scan:
        call src_peek
        cp '"'
        jr z,eet_sim
        cp $D9
        jr z,eet_sim
        cp $DC
        jr z,eet_sim
        cp $DD
        jr z,eet_sim
        cp $DE
        jr z,eet_sim
        cp $DF
        jr z,eet_sim
        cp $E8
        jr z,eet_sim
        cp '('
        jr z,eet_paren
        cp 'A'
        jr c,eet_nao
        cp 'Z'+1
        jr nc,eet_nao
        call le_id
        ld a,(id_tipo)
        cp 1
        jr z,eet_sim
eet_nao:
        or a
        ret
eet_sim:
        scf
        ret
eet_paren:
        call src_next
        jr eet_scan

str_ajudantes_comp:
        include "ajudantes.inc"
        include "textos.inc"
; ============================================================
; variaveis
; ============================================================
sel:            defb 0
chip_ok:        defb 0
card_ok:        defb 0
mount_err:      defb 0
last_err:       defb 0
txt_fg:         defb 1
txt_bg:         defb 2
txt_row:        defb 0
txt_col:        defb 0
pc_char:        defb 0
dc_glyph:       defw 0
dc_bgbyte:      defb 0
dc_fg0:         defb 0
dc_fg1:         defb 0
dc_fg2:         defb 0
dm_row:         defb 0
buf_ptr:        defw 0
linebuf:        defs 22,0
numbuf:         defs 9,0
div_rem:        defw 0
xfer_len:       defw 0
xfer_actual:    defw 0
xfer_src:       defw 0
xfer_dst:       defw 0
file_size32:    defs 4,0
edit_buf:       defw 0
edit_max:       defb 0
edit_len:       defb 0
tem_basic:      defb 0
tem_c:          defb 0
basic_len:      defw 0
basic_linhas:   defw 0
basic_fim:      defw 0
out_len:        defw 0
ram48:          defb 0
basic_buf:      defw BASICBUF
basic_max:      defw BASIC_MAX
out_buf:        defw OUTBUF
out_max:        defw OUT_MAX
out_end:        defw OUTBUF+OUT_MAX
nome_bas:       defb "PROG.BAS",0
                defs 7,0
nome_c:         defb "PROG.C",0
                defs 9,0
nome_fita:      defb "FONTE",0
                defs 10,0
; tradutor
src_ptr:        defw 0
out_ptr:        defw 0
stmt_src:       defw 0
stmt_out:       defw 0
detok_ptr:      defw 0
linha_num:      defw 0
trad_erro:      defb 0
expr_erro:      defb 0
temp_conta:     defb 0
sb_conta:       defb 0
sb_id:          defb 0
var_count:      defb 0
gosub_count:    defb 0
gosub_seq:      defb 0
gosub_id:       defb 0
gosub_destino:  defw 0
data_count:     defw 0
for_nivel:      defb 0
for_id:         defb 0
on_gosub:       defb 0
func_token:     defb 0
ev_tipo:        defb 0
id_tipo:        defb 0
id_ptr:         defw 0
id_buf:         defs 12,0
for_nome:       defs 12,0
for_vars:       defs 8*12,0
ins_txt:        defw 0
ins_pos:        defw 0
ins_ptr:        defw 0
ins_n:          defb 0
ins_buf:        defs 36,0
temp_stack:     defs 8,0
temp_sp:        defb 0
sufixo_idx:     defb 0
nivel_sub:      defw 0
nivel_ops:      defw 0
nivel_next:     defw 0
nivel_nome:     defw 0
nivel_char:     defb 0
nivel_char2:    defb 0
nivel_nome_tmp: defw 0
nivel_extra_tmp: defw 0
nivel_suf_tmp:  defw 0
nivel_suf:      defw 0
prefix_extra:   defw 0
pc_op:          defw 0
valida_base:    defw 0
dic_rot:        defw 0

; descompacta LZ (literal/match janela 256) de HL p/ OUTBUF
em_lz:
        ld (lz_src),hl
lz_lp:
        ld hl,(lz_src)
        ld a,(hl)
        inc hl
        ld (lz_src),hl
        or a
        ret z
        cp 128
        jr c,lz_literal
        sub 128-3               ; comprimento do match
        ld b,a
        ld hl,(lz_src)
        ld a,(hl)
        inc hl
        ld (lz_src),hl
        inc a                   ; deslocamento p/ tras
        ld e,a
        ld d,0
        ld hl,(out_ptr)
        or a
        sbc hl,de
lz_match:
        ld a,(hl)
        push hl
        push bc
        call em_char
        pop bc
        pop hl
        inc hl
        djnz lz_match
        jr lz_lp
lz_literal:
        ld b,a
lz_lit_lp:
        ld hl,(lz_src)
        ld a,(hl)
        inc hl
        ld (lz_src),hl
        push bc
        call em_char
        pop bc
        djnz lz_lit_lp
        jr lz_lp
lz_src:         defw 0
