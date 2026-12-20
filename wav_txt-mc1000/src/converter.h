/* converter.h -- nucleo portatil do conversor WAV/CAS <-> BASIC texto
 * do CCE MC-1000 (ROM MC-1000B e, por compatibilidade, MC-1000A).
 *
 * Tokenizacao: 96 palavras originais ($80-$DF) + 8 novas ($E0-$E7:
 * CIRCLE BEEP NOBEEP GR6 COLOR2 HGR2 CLEAR2 TSAVE), identicas nas
 * ROMs A e B. O BASIC da B e uma expansao do da A (PR#3/PR#4/PR#5,
 * SAVE/LOAD de SD por nome entre aspas ou expressao string, INP/OUT
 * negativos, WAIT com tempo), mas a tabela de tokens e o formato de
 * fita do LOAD/SAVE sem aspas sao os mesmos.
 *
 * Bloco de fita (o .cas): nome completado com espacos ate 5 chars +
 * 0Dh + endereco inicial (LE) + endereco final (LE) + payload +
 * 1 byte extra. Programa BASIC: inicial $03D5, payload = linhas
 * [link][numero][tokens]00 ... 00 00.
 *
 * WAV: lider de 4096 bits 1 + 256 bits 0; cada byte = bit de inicio
 * 1, 8 bits LSB-primeiro, paridade impar. Bit = ciclo quadrado,
 * '1' curto, '0' longo.
 */
#ifndef MC1000_CONVERTER_H
#define MC1000_CONVERTER_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    unsigned char *data;
    size_t len;
    size_t cap;
} McBuf;

typedef struct {
    char name[17];          /* nome na fita, sem espacos finais; "" = em branco */
    unsigned start;         /* endereco inicial do cabecalho */
    unsigned end;           /* endereco final do cabecalho */
    unsigned char *payload; /* copia dos bytes do payload recebidos */
    size_t payload_len;     /* bytes de payload recebidos */
    size_t payload_expected;/* end - start */
    int parity_errors;
    int start_errors;
    int truncated;          /* fita acabou antes do fim do bloco */
    int extra_byte;         /* byte extra apos o payload, -1 se ausente */
    char note[256];
} McBlock;

typedef struct {
    McBlock *v;
    size_t n;
    size_t cap;
} McBlocks;

typedef struct {
    int lines;
    size_t program_bytes;   /* tamanho do programa tokenizado */
    size_t trailing_bytes;  /* bytes apos o 00 00 final (ex.: codigo de maquina) */
    char new_tokens[160];   /* comandos $E0-$E7 usados, separados por espaco */
    char warnings[1536];
} McInfo;

void mc_buf_init(McBuf *b);
void mc_buf_free(McBuf *b);
int mc_buf_add(McBuf *b, const void *data, size_t len);
int mc_buf_add_str(McBuf *b, const char *s);
int mc_buf_add_ch(McBuf *b, int ch);

void mc_blocks_free(McBlocks *bs);
void mc_info_init(McInfo *info);

/* Texto BASIC (linhas numeradas) -> bloco CAS. tape_name: "" (em
 * branco, carrega com LOAD sem nome) ou 1-5 caracteres alfanumericos. */
int mc_txt_to_cas(const char *txt, const char *tape_name, McBuf *cas,
                  McInfo *info, char *err, size_t errcap);

/* Bloco CAS -> WAV 44100 Hz, 8 bits, mono. fast=0: meias-ondas
 * 16/31 amostras (velocidade normal, a que carrega sempre nas ROMs
 * A e B); fast=1: 14/27 (formato rapido das fitas de jogos). */
int mc_cas_to_wav(const unsigned char *cas, size_t len, int fast,
                  McBuf *wav, char *err, size_t errcap);

/* WAV de fita (PCM 8/16/24/32 bits ou float, mono ou estereo,
 * qualquer taxa) -> blocos encontrados. Aceita polaridade invertida,
 * nivel baixo, deslocamento DC e velocidade da fita fora do nominal
 * (o limiar curto/longo e calibrado pelo proprio lider). */
int mc_wav_to_blocks(const unsigned char *wav, size_t len,
                     McBlocks *out, char *err, size_t errcap);

/* Arquivo .cas (um ou mais blocos concatenados) -> blocos. */
int mc_cas_to_blocks(const unsigned char *cas, size_t len,
                     McBlocks *out, char *err, size_t errcap);

/* Bloco -> listagem BASIC em texto (CRLF, ASCII). Falha se o payload
 * nao for um programa BASIC (ex.: bloco de maquina do TLOAD). */
int mc_block_to_txt(const McBlock *block, McBuf *txt, McInfo *info,
                    char *err, size_t errcap);

/* 1 se o bloco parece programa BASIC do LOAD (payload parseavel). */
int mc_block_is_basic(const McBlock *block);

/* Descricao curta do bloco para listas: nome, enderecos, tamanho. */
void mc_block_describe(const McBlock *block, char *buf, size_t cap);

#ifdef __cplusplus
}
#endif
#endif
