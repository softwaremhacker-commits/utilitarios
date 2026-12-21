/* mc1000b.h - Biblioteca C do CCE MC-1000: ROM MC-1000B (PL48).
 *
 * Inclui a base comum e a extensao A/B, mais tudo o que a ROM B expoe
 * pelo despachante B_EXT ($C14E): cartao SD, comandos de arquivo,
 * E/S da placa (RS-232, PS/2, Centronics), texto COLUMN 80/32 e
 * inteiros de 32 bits. Ligue com mc1000b.lib.
 *
 * Convencoes: as funcoes devolvem o status no padrao do SD -
 * 0 ok, 1 sem cartao/chip, 2 nao encontrado, 3 sem arquivo/modo
 * errado, 5 ja existe, 6 argumento invalido/em uso, 7 erro generico/
 * timeout, 8 diretorio/caminho. Nunca param o programa. Slot 1 =
 * PR#3, slot 2 = PR#4, com o mesmo estado do BASIC: arquivo aberto
 * aqui conta em FRE(2) e fecha no EXIT, e vice-versa. Nomes sao 8.3
 * em maiusculas (minusculas normalizam). As funcoes de SD usam uma
 * moldura de ate 360 bytes na pilha do chamador: deixe pelo menos
 * 512 bytes livres de pilha.
 *
 * Todas as funcoes conferem a assinatura do B_EXT antes de chamar:
 * rodando na ROM A ou na original, devolvem 6 sem chamar nada.
 *
 * Preparado por Marcelo Coelho Silva.
 */
#ifndef MC1000B_H
#define MC1000B_H

#include "mc1000a.h"

/* Inicializa o estado da PL48 (SD, E/S, texto) zerando as areas de
 * sistema que o programa em modo de jogo sobrescreve ao carregar em
 * $0100. Chame uma vez no inicio do programa, antes de qualquer
 * funcao deste cabecalho. Nao chame com arquivos abertos pelo BASIC:
 * o estado deles e esquecido. Devolve 0, ou 6 sem ROM B. */
int mc_b_inicializar(void);
/* 1 se a ROM B esta presente (assinatura do B_EXT confere), 0 se nao. */
int mc_eh_rom_b(void);
/* Versao do B_EXT: alto = maior, baixo = menor (1.0 = $0100).
 * 0 se nao houver ROM B. */
unsigned int mc_b_versao(void);
/* Capacidades do B_EXT: bit0 SD, bit1 E/S, bit2 texto, bit3 inteiros.
 * 0 se nao houver ROM B. */
unsigned char mc_b_capacidades(void);

/* ------------------------------------------------------------------ */
/* Cartao SD: arquivos sequenciais (slots 1 e 2)                       */
/* ------------------------------------------------------------------ */

/* Abre para leitura / escrita (cria/trunca). Fecha o que estava no
 * slot; em falha o slot fica fechado. */
int mc_sd_abrir_leitura(int slot, const char *nome);
int mc_sd_abrir_escrita(int slot, const char *nome);
/* Le/grava bloco. Devolve os bytes transferidos (>= 0; na leitura,
 * menos que o pedido = fim de arquivo) ou o status negativo (-1 a -8)
 * em erro. */
int mc_sd_ler(int slot, void *buffer, unsigned int bytes);
int mc_sd_gravar(int slot, const void *buffer, unsigned int bytes);
/* Fecha um slot (vazio: 3) ou os dois (nenhum aberto: sucesso). */
int mc_sd_fechar(int slot) __z88dk_fastcall;
int mc_sd_fechar_todos(void);
/* Posiciona no arquivo; $FFFFFFFF = fim (acrescentar). A posicao
 * efetiva (limitada ao tamanho) vai para *efetiva, se nao for nulo. */
int mc_sd_posicionar(int slot, unsigned long posicao,
                     unsigned long *efetiva);
/* Posicao logica e tamanho do arquivo aberto no slot. */
int mc_sd_posicao_tamanho(int slot, unsigned long *posicao,
                          unsigned long *tamanho);
/* Enumeracao do diretorio corrente: registro FAT cru de 32 bytes
 * (0-7 nome, 8-10 extensao, 11 atributo, 28-31 tamanho). Fim da
 * enumeracao: 2. Qualquer outra operacao de SD cancela a enumeracao. */
int mc_sd_enumerar_primeiro(unsigned char registro[32])
    __z88dk_fastcall;
int mc_sd_enumerar_proximo(unsigned char registro[32])
    __z88dk_fastcall;
/* Apaga arquivo (aberto num slot: 6; diretorio: 8; inexistente: 2). */
int mc_sd_apagar(const char *nome) __z88dk_fastcall;
/* Cria diretorio sem entrar (ja existe: 5). */
int mc_sd_criar_diretorio(const char *nome) __z88dk_fastcall;
/* Entra em diretorio ("..", "/" ou nome). Trocar fecha os dois
 * arquivos, como LOAD "/NOME" do BASIC. */
int mc_sd_entrar_diretorio(const char *nome) __z88dk_fastcall;
/* Bytes livres exatos do cartao (como FRE(3), sem arredondar). */
int mc_sd_bytes_livres(unsigned long *bytes) __z88dk_fastcall;
/* Arquivos no diretorio corrente (FRE(1)) e em todo o cartao,
 * recursivo (FRE(4)). */
int mc_sd_contar_diretorio(unsigned long *arquivos) __z88dk_fastcall;
int mc_sd_contar_cartao(unsigned long *arquivos) __z88dk_fastcall;
/* Slots abertos: 0 a 2 (0 = seguro retirar o cartao), como FRE(2).
 * Nao acessa o cartao. */
int mc_sd_slots_abertos(void);
/* Modos dos slots: bits 0-1 slot 1, bits 2-3 slot 2 (1 escrita,
 * 2 leitura, 0 fechado). */
unsigned char mc_sd_modos_slots(void);

/* ------------------------------------------------------------------ */
/* Cartao SD: comandos de arquivo (como KILL/RENAME/COPY/MOVE/LIST)    */
/* Aceitam caminho "NOME", "/NOME" e "/DIR/NOME". Destino existente    */
/* nunca e sobrescrito.                                                */
/* ------------------------------------------------------------------ */

int mc_sd_excluir(const char *caminho) __z88dk_fastcall;
int mc_sd_renomear(const char *velho, const char *novo);
int mc_sd_copiar(const char *origem, const char *destino);
int mc_sd_mover(const char *origem, const char *destino);
/* Consulta como o LIST string, sem imprimir: padrao com * e ? ou nome
 * exato. Quantidade que casou (saturada em 255) em *quantidade, se
 * nao for nulo; contadores em MC_SD_CONTADOR/MC_SD_ERRO/MC_SD_BYTES.
 * Nome exato nao encontrado: 2. */
int mc_sd_consultar(const char *padrao, int *quantidade);

/* ------------------------------------------------------------------ */
/* E/S da placa (mailbox por registradores)                            */
/* ------------------------------------------------------------------ */

/* Chamada generica: funcao 0-21 da mailbox, ou $FF (tecla PS/2).
 * Resultado em *valor/*valor2, se nao forem nulos. Devolve o
 * resultado da mailbox: 0 ok, 1 timeout/sem dado, 2 erro,
 * 3 argumento invalido, 4 fila cheia. */
int mc_es(int funcao, int argumento, int argumento2,
          int *valor, int *valor2);

/* Atalhos nomeados (funcoes da mailbox entre parenteses). */
int mc_centronics_iniciar(void);              /* (1) */
int mc_centronics_estado(int *estado);        /* (2) */
int mc_centronics_enviar(unsigned char byte); /* (3) */
int mc_serial_baud(int nivel);   /* (4) 0=300 ... 5=9600 ... 9=115200 */
int mc_serial_enviar(unsigned char byte);     /* (5) */
int mc_serial_receber(int *byte);             /* (6) sem esperar */
int mc_serial_receber_espera(int decimos, int *byte); /* (7) */
int mc_serial_estado(int *estado);            /* (8) */
int mc_ps2_estado(int *estado);               /* (9) */
int mc_ps2_tecla(int *tecla);                 /* (10) */
int mc_ps2_tecla_espera(int decimos, int *tecla); /* (11) */
int mc_ps2_limpar(void);                      /* (12) */
int mc_es_iniciar(void);                      /* (13) inicializa a E/S */
int mc_centronics_controle(int controle);     /* (14) */
int mc_ps2_enviar(unsigned char byte);        /* (15) */
int mc_ps2_iniciar(int *resposta);            /* (16) */
int mc_ps2_resposta(int *resposta);           /* (17) */
int mc_ps2_layout(int abnt2);   /* (18) 0 US, 1 ABNT2 (padrao) */
int mc_ps2_editor(int ligado);  /* (19) INPUT pelo PS/2 junto */
int mc_serial_divisor(int divisor);           /* (20) */
int mc_serial_iniciar(void);    /* (21) 9600 8N1 se nao inicializada */

/* ------------------------------------------------------------------ */
/* Texto COLUMN 80/32                                                  */
/* ------------------------------------------------------------------ */

int mc_coluna80(void);        /* mono 64x32 */
int mc_coluna32(void);        /* colorido 32 colunas */
int mc_coluna_desligar(void); /* volta ao TEXT, sem limpar a VRAM */
/* Cursor atual e tamanho da grade; sem COLUMN ativo: 3. Qualquer
 * ponteiro pode ser nulo. */
int mc_cursor_ler(int *linha, int *coluna, int *linhas, int *colunas);
int mc_cursor_posicionar(int linha, int coluna);

/* ------------------------------------------------------------------ */
/* Inteiros de 32 bits da ROM B                                        */
/* Independentes do CLEAR2/FAC. Estouro com sinal liga mc_i32_estouro  */
/* (resultado modulo 2^32); divisao por zero devolve 0 e liga          */
/* mc_i32_erro. Nao reentrantes (buffers internos).                    */
/* ------------------------------------------------------------------ */

extern unsigned char mc_i32_estouro;
extern unsigned char mc_i32_erro;

long mc_i32_somar(long a, long b);
long mc_i32_subtrair(long a, long b);
long mc_i32_multiplicar(long a, long b);
long mc_i32_dividir(long a, long b); /* trunca para zero */
long mc_i32_resto(long a, long b);   /* sinal do dividendo */
int mc_i32_comparar(long a, long b); /* -1, 0, 1 */
long mc_i32_negar(long a);

#endif /* MC1000B_H */
