/* mc1000.h - Biblioteca C do CCE MC-1000: base comum.
 *
 * Funcoes que chamam a tabela de saltos $C000 (33 vetores, mesmos
 * enderecos na ROM original, na MC-1000A e na MC-1000B), os enderecos
 * padronizados de leitura e o ponto flutuante do BASIC (FAC, formato
 * MBF32 de 4 bytes). Para os recursos da ROM A inclua "mc1000a.h";
 * para os da ROM B (PL48/SD), "mc1000b.h". Ligue com -L. -lmc1000a ou
 * -L. -lmc1000b conforme a ROM alvo.
 *
 * Preparado por Marcelo Coelho Silva.
 */
#ifndef MC1000_H
#define MC1000_H

/* ------------------------------------------------------------------ */
/* Enderecos padronizados (leitura; escrita so onde indicado)          */
/* ------------------------------------------------------------------ */

#define MC_PEEK(n) (*(volatile unsigned char *)(n))

#define MC_MODO_TEXTO     MC_PEEK(0x000F) /* 0 = 32 colunas, !=0 = 80 */
#define MC_SD_CONTADOR    MC_PEEK(240)    /* arquivos (LIST/FRE(1)); reservado na A */
#define MC_SD_ERRO        MC_PEEK(241)    /* codigo de erro SD 0-8; reservado na A */
#define MC_SD_BYTES_BAIXO (*(volatile unsigned int *)242)
#define MC_BIP_TECLA      MC_PEEK(244)    /* A/B: 1 ligado, 0 desligado */
#define MC_SOMBRA_VIDEO   MC_PEEK(245)    /* sombra da porta $80 */
#define MC_COR            MC_PEEK(246)    /* cor de desenho atual, 0-3 */
#define MC_MUSICA         MC_PEEK(0x0103)
#define MC_PLACAR_TELA    MC_PEEK(0x0104) /* valor exibido pela tela de placar */
#define MC_MODO           MC_PEEK(0x0106) /* $FF = BASIC, $00 = jogo */
#define MC_ALEATORIO      (*(volatile unsigned int *)0x0107)
#define MC_RECORDES       ((volatile unsigned char *)0x010B) /* 8 pares A/B */
#define MC_LARGURA_LINHA  (*(volatile unsigned int *)0x0113)
#define MC_TECLA0         MC_PEEK(0x011B) /* ultima tecla varrida (283) */
#define MC_TECLA1         MC_PEEK(0x011C)
#define MC_TECLA2         MC_PEEK(0x011D) /* modo BASIC (A/B): $FF = pressionada (285) */
#define MC_TECLA3         MC_PEEK(0x011E)
#define MC_PLACAR_A       MC_PEEK(0x0123)
#define MC_PLACAR_B       MC_PEEK(0x0124)
#define MC_COLISAO        MC_PEEK(0x0125) /* 1 = colisao na forma */
#define MC_DESTINO_PR     MC_PEEK(0x0128) /* 0 tela, 1 impressora, 2 ambos; B: 3/4 SD, 5 serial */
#define MC_SD_BYTES_ALTO  (*(volatile unsigned int *)469)
#define MC_TECLA_PENDENTE MC_PEEK(0x012E)
#define MC_SOMBRA_AY7     MC_PEEK(0x0150)
#define MC_CURSOR         (*(volatile unsigned int *)0x015B)
#define MC_VRAM_TEXTO     (*(volatile unsigned int *)0x0163)
#define MC_NOME_FITA_LIDO ((volatile unsigned char *)0x017F)
#define MC_NOME_FITA      ((volatile unsigned char *)0x018D)
#define MC_PALETA         MC_PEEK(0x0353) /* A/B: 0 paleta 1, 1 paleta 2 */
#define MC_DESENHA        MC_PEEK(0x0354) /* 1 desenha, 0 apaga */
#define MC_MODO_GRAFICO   MC_PEEK(0x0358) /* 0 TEXT, 1 GR, 2 HGR, 3 GR6 (A/B) */
#define MC_LENTO          MC_PEEK(0x0360) /* 0 FAST, 1 SLOW */
#define MC_VRAM           ((volatile unsigned char *)0x8000)

/* Bytes do contador de 32 bits do SD (LIST/FRE(3)/copia/leitura). */
#define MC_SD_BYTES ((unsigned long)MC_SD_BYTES_BAIXO + \
                     ((unsigned long)MC_SD_BYTES_ALTO << 16))

/* ------------------------------------------------------------------ */
/* Sistema                                                             */
/* ------------------------------------------------------------------ */

/* $C000 RESET: inicializacao fria completa. NAO RETORNA. */
void mc_reiniciar(void);
/* $C003 EXIT: volta ao BASIC. NAO RETORNA. Na A/B preserva o programa
 * e restaura IRQ/ganchos/video/AY (na B fecha os arquivos do SD);
 * na original apaga o programa. */
void mc_sair_para_basic(void);
/* $C048 DELAY: atraso de aprox. contagem x 210 x 13 ciclos
 * (0 = 65536 voltas). */
void mc_esperar(unsigned int contagem) __z88dk_fastcall;

/* ------------------------------------------------------------------ */
/* Teclado e texto                                                     */
/* ------------------------------------------------------------------ */

/* $C006 KEY: espera apertar e soltar; devolve o codigo da tecla. */
unsigned char mc_tecla(void);
/* $C009 KEY?: sem bloquear; $FF se ha tecla estavel (codigo em
 * MC_TECLA0), 0 se nao ha. */
unsigned char mc_tecla_sem_espera(void);
/* $C027 KEY_SCAN: varre a matriz (modo jogo: ate 4 teclas cruas em
 * MC_TECLA0..MC_TECLA3; modo BASIC: 1 tecla traduzida). Devolve $FF
 * com tecla, 0 sem. Avanca MC_ALEATORIO e chama os ganchos JOB/JOBM. */
unsigned char mc_varrer_teclado(void);
/* $C00C PUTCHAR: imprime caractere/controle (7 bip, 8 BS, 10 LF,
 * 13 CR, 26 limpa, 27 ESC = linha coluna, 30 home, 127 DEL). */
void mc_imprimir_caractere(unsigned char c) __z88dk_fastcall;
/* $C018 PRINT_STR: imprime texto terminado em zero via PUTCHAR. */
void mc_imprimir_texto(const char *texto) __z88dk_fastcall;
/* $C01E LINE_EDITOR: edita uma linha (ate 254 caracteres) e copia
 * para o buffer do chamador, terminada em zero. Devolve 0, ou 1 se
 * CTRL-C. O buffer deve ter 255 bytes. */
int mc_editar_linha(char *buffer) __z88dk_fastcall;
/* $C021 HOME: inicializa o texto (32 ou 80 colunas conforme
 * MC_MODO_TEXTO), limpa e posiciona o cursor. */
void mc_tela_texto(void);

/* ------------------------------------------------------------------ */
/* Fita                                                                */
/* ------------------------------------------------------------------ */

/* $C00F CAS_NAME: le lider e nome do bloco; nome lido em
 * MC_NOME_FITA_LIDO. Devolve 0 se leu, diferente de 0 em erro
 * (na A/B; na original sempre 0 e volta com interrupcoes desligadas). */
int mc_fita_ler_nome(void);
/* $C012 CAS_SAVE: grava bloco [inicio, fim) com o nome em
 * MC_NOME_FITA. Devolve 0 se gravou, 1 se rejeitado na validacao
 * da A/B (sem tocar a fita). */
int mc_fita_gravar(void *inicio, void *fim);
/* $C015 CAS_DATA: le o bloco da fita para o destino. Devolve 0 se
 * leu, diferente de 0 em erro/validacao (A/B). */
int mc_fita_carregar(void *destino) __z88dk_fastcall;
/* $C01B TLOAD: carrega o bloco para $0100 e entra em modo de jogo
 * saltando para $0200. NAO RETORNA. */
void mc_fita_executar(void);

/* ------------------------------------------------------------------ */
/* Matematica inteira da ROM                                           */
/* ------------------------------------------------------------------ */

/* $C02A MUL8: produto de dois bytes. */
unsigned int mc_multiplicar8(unsigned char a, unsigned char b);
/* $C02D DIV16_8: divide 16 por 8 bits (exige o byte alto do dividendo
 * menor que o divisor). Devolve o quociente e o resto em *resto;
 * -1 em estouro (byte alto >= divisor). */
int mc_dividir16_8(unsigned int dividendo, unsigned char divisor,
                   unsigned char *resto);

/* ------------------------------------------------------------------ */
/* Video e modo de jogo                                                */
/* Pressupoem a VRAM visivel a CPU (bit 0 da porta $80 = 0).           */
/* ------------------------------------------------------------------ */

/* $C030 VRAM_CLEAR: preenche $8000-$87FF com o byte. */
void mc_vram_limpar(unsigned char byte) __z88dk_fastcall;
/* $C033 VRAM_FILL: preenche do inicio ate $87FF com o byte. */
void mc_vram_preencher(void *inicio, unsigned char byte);
/* $C036 DRAW_5LINES: copia 5 bytes, um por linha da VRAM (passo 32). */
void mc_desenhar_5linhas(const unsigned char *fonte, void *vram);
/* $C039 SCORE_SCREEN: tela de placar (forca GR, limpa a VRAM);
 * numero grande a partir de MC_PLACAR_TELA. */
void mc_tela_placar(void);
/* $C03C DRAW_NUMBER: numero de 2 digitos grande em $8040; fundo soma
 * o byte dado a cada byte do desenho. */
void mc_desenhar_numero(unsigned char valor, unsigned char fundo);
/* $C03F DRAW_SCORE_NUM: 2 digitos com zero a esquerda suprimido
 * (A/B limita a 99), no destino da VRAM. */
void mc_desenhar_placar(unsigned char valor, void *vram,
                        unsigned char fundo);
/* $C042 DRAW_DIGIT: digito de 5 linhas x 2 bytes (14 = branco). */
void mc_desenhar_digito(unsigned char digito, void *vram,
                        unsigned char fundo);
/* $C057 DRAW_NUMBER2: 2 digitos com controle do zero a esquerda. */
void mc_desenhar_numero2(unsigned char valor, void *vram,
                         unsigned char fundo, int mostra_zero);
/* $C051 SHAPE: desenha lista de pares (deslocamento com sinal, valor)
 * terminada em $FF, a partir da base na VRAM. */
void mc_desenhar_forma(void *vram, const unsigned char *lista);
/* $C054 SHAPE_COLL: como mc_desenhar_forma, devolvendo 1 se houve
 * colisao (byte diferente ou fora da VRAM), 0 se nao. */
int mc_desenhar_forma_colisao(void *vram, const unsigned char *lista);
/* $C045 GAME_TOPIC: trata tecla/topico do modo de jogo. Se a tecla
 * for CTRL-H (8) em modo de jogo, salta pelo topico e NAO RETORNA;
 * qualquer outra tecla retorna normalmente. */
void mc_topico_jogo(unsigned char tecla) __z88dk_fastcall;
/* $C04B RECORD_SCREEN: tela de recordes. NAO RETORNA (laco esperando
 * tecla; sai pelo topico/reset). */
void mc_tela_recordes(void);
/* $C04E RECORD_ADD: anexa MC_PLACAR_A/MC_PLACAR_B aos recordes. */
void mc_registrar_recorde(void);

/* ------------------------------------------------------------------ */
/* Impressora e som                                                    */
/* ------------------------------------------------------------------ */

/* $C05A PRN_SEND: envia caractere a impressora (portas $04/$05).
 * Devolve 0 se enviou, 1 se nao (na A/B, timeout de ~1,4 s; na
 * original bloqueia ate aceitar). */
int mc_impressora_enviar(unsigned char c) __z88dk_fastcall;
/* $C05D PRN_STATUS: 1 se ocupada, 0 se livre. */
int mc_impressora_ocupada(void);
/* $C060 BEEP: bip no canal C do AY. */
void mc_bip(void);

/* ------------------------------------------------------------------ */
/* Ponto flutuante do BASIC (FAC, MBF32)                               */
/*                                                                     */
/* mc_real e o formato da ROM: 4 bytes, o mesmo das variaveis do       */
/* BASIC. Nao e o float do C. As operacoes chamam as rotinas internas  */
/* da ROM (mesmos enderecos na original, A e B) e devolvem 0 se ok,    */
/* 6 se argumento invalido (divisao por zero, raiz/log de negativo     */
/* etc. sao barrados antes). Estouro de faixa continua sendo erro do   */
/* BASIC (?SE): a rotina salta para o tratador de erros e nao retorna. */
/* O destino pode ser um dos operandos.                                */
/* ------------------------------------------------------------------ */

typedef struct { unsigned char b[4]; } mc_real;

void mc_real_de_inteiro(mc_real *destino, int valor);
int mc_real_para_inteiro(const mc_real *valor); /* parte inteira (piso) */
int mc_real_somar(mc_real *destino, const mc_real *a, const mc_real *b);
int mc_real_subtrair(mc_real *destino, const mc_real *a, const mc_real *b);
int mc_real_multiplicar(mc_real *destino, const mc_real *a,
                        const mc_real *b);
int mc_real_dividir(mc_real *destino, const mc_real *a, const mc_real *b);
int mc_real_comparar(const mc_real *a, const mc_real *b); /* -1, 0, 1 */
int mc_real_sinal(const mc_real *valor);                  /* -1, 0, 1 */
int mc_real_absoluto(mc_real *destino, const mc_real *valor);
int mc_real_parte_inteira(mc_real *destino, const mc_real *valor);
int mc_real_raiz(mc_real *destino, const mc_real *valor);
int mc_real_potencia(mc_real *destino, const mc_real *base,
                     const mc_real *expoente);
int mc_real_exp(mc_real *destino, const mc_real *valor);
int mc_real_log(mc_real *destino, const mc_real *valor);
int mc_real_seno(mc_real *destino, const mc_real *radianos);
int mc_real_cosseno(mc_real *destino, const mc_real *radianos);
int mc_real_tangente(mc_real *destino, const mc_real *radianos);
int mc_real_arcotangente(mc_real *destino, const mc_real *valor);
/* RND do BASIC: avanca o gerador e devolve valor em [0,1). */
void mc_real_aleatorio(mc_real *destino);
/* Semeia o RND com um valor negativo (semantica do RND do BASIC) e
 * devolve o primeiro valor em [0,1). */
int mc_real_semear_aleatorio(mc_real *destino, const mc_real *semente);
/* Le numero de texto (aceita ponto e expoente). Devolve quantos
 * caracteres foram consumidos. */
int mc_real_de_texto(mc_real *destino, const char *texto);
/* Escreve o numero com 6 digitos significativos, terminado em zero.
 * O buffer deve ter 17 bytes. Devolve o buffer. */
char *mc_real_para_texto(const mc_real *valor, char *buffer);

#endif /* MC1000_H */
