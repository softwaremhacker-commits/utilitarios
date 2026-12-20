#include "converter.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PROG_ADDR 0x03D5u

static void set_err(char *err, size_t cap, const char *fmt, ...) {
    va_list ap;
    if (!err || cap == 0) return;
    va_start(ap, fmt);
    vsnprintf(err, cap, fmt, ap);
    va_end(ap);
}

static void add_warning(McInfo *info, const char *fmt, ...) {
    size_t used;
    va_list ap;
    if (!info) return;
    used = strlen(info->warnings);
    if (used + 2 >= sizeof(info->warnings)) return;
    if (used) {
        info->warnings[used++] = '\n';
        info->warnings[used] = 0;
    }
    va_start(ap, fmt);
    vsnprintf(info->warnings + used, sizeof(info->warnings) - used, fmt, ap);
    va_end(ap);
}

/* ---------------- buffer dinâmico ---------------- */

void mc_buf_init(McBuf *b) { b->data = NULL; b->len = 0; b->cap = 0; }
void mc_buf_free(McBuf *b) { free(b->data); mc_buf_init(b); }

int mc_buf_add(McBuf *b, const void *data, size_t len) {
    if (b->len + len + 1 > b->cap) {
        size_t ncap = b->cap ? b->cap : 256;
        unsigned char *nd;
        while (ncap < b->len + len + 1) ncap *= 2;
        nd = (unsigned char *)realloc(b->data, ncap);
        if (!nd) return 0;
        b->data = nd;
        b->cap = ncap;
    }
    if (len) memcpy(b->data + b->len, data, len);
    b->len += len;
    b->data[b->len] = 0;
    return 1;
}
int mc_buf_add_str(McBuf *b, const char *s) { return mc_buf_add(b, s, strlen(s)); }
int mc_buf_add_ch(McBuf *b, int ch) {
    unsigned char c = (unsigned char)ch;
    return mc_buf_add(b, &c, 1);
}

void mc_info_init(McInfo *info) {
    if (!info) return;
    memset(info, 0, sizeof(*info));
}

void mc_blocks_free(McBlocks *bs) {
    size_t i;
    if (!bs) return;
    for (i = 0; i < bs->n; i++) free(bs->v[i].payload);
    free(bs->v);
    bs->v = NULL; bs->n = 0; bs->cap = 0;
}

static McBlock *blocks_new(McBlocks *bs) {
    McBlock *b;
    if (bs->n == bs->cap) {
        size_t ncap = bs->cap ? bs->cap * 2 : 4;
        McBlock *nv = (McBlock *)realloc(bs->v, ncap * sizeof(McBlock));
        if (!nv) return NULL;
        bs->v = nv; bs->cap = ncap;
    }
    b = &bs->v[bs->n++];
    memset(b, 0, sizeof(*b));
    b->extra_byte = -1;
    return b;
}

/* ---------------- tabela de tokens (ROM B = ROM A) ---------------- */

static const char *const KEYWORDS[104] = {
    /* $80-$DF: as 96 originais, na ordem da tabela da ROM */
    "END","FOR","NEXT","DATA","EXIT","INPUT","DIM","READ","LET","GOTO",
    "RUN","IF","RESTORE","GOSUB","RETURN","REM","STOP","OUT","ON","HOME",
    "WAIT","DEF","POKE","PRINT","PR#","SOUND","GR","HGR","COLOR","TEXT",
    "PLOT","TRO","UNPLOT","SET","CALL","DRAW","UNDRAW","TEMPO","WIDTH",
    "CONT","LIST","CLEAR","LOAD","SAVE","NEW","TLOAD","COLUMN","AUTO",
    "FAST","SLOW","EDIT","INVERSE","NORMAL","DEBUG","TAB(","TO","FN",
    "SPC(","THEN","NOT","STEP","VTAB(","+","-","*","/","^","AND","OR",
    ">","=","<","SGN","INT","ABS","USR","FRE","INP","POS","SQR","RND",
    "LOG","EXP","COS","SIN","TAN","ATN","PEEK","LEN","STR$","VAL","ASC",
    "CHR$","LEFT$","RIGHT$","MID$",
    /* $E0-$E7: comandos novos das ROMs A e B */
    "CIRCLE","BEEP","NOBEEP","GR6","COLOR2","HGR2","CLEAR2","TSAVE"
};
#define TOK_DATA  0x83
#define TOK_REM   0x8F
#define TOK_LOAD  0xA9
#define TOK_SAVE  0xAA

/* indices ordenados por comprimento decrescente (COLOR2 antes de
 * COLOR, INPUT antes de INP, CLEAR2 antes de CLEAR etc.) */
static int kw_order[104];
static int kw_order_ready = 0;
static void kw_order_init(void) {
    int i, j;
    if (kw_order_ready) return;
    for (i = 0; i < 104; i++) kw_order[i] = i;
    for (i = 0; i < 104; i++)
        for (j = i + 1; j < 104; j++)
            if (strlen(KEYWORDS[kw_order[j]]) > strlen(KEYWORDS[kw_order[i]])) {
                int t = kw_order[i]; kw_order[i] = kw_order[j]; kw_order[j] = t;
            }
    kw_order_ready = 1;
}

enum { ST_CODE, ST_STRING, ST_DATA, ST_LITERAL };

static int hexval(int ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

/* Tokeniza o texto de uma linha (sem o número) como a ROM: palavra
 * casa em qualquer posição, mesmo colada (TOTAL -> TO+TAL); letras
 * de código viram maiúsculas; dentro de aspas, depois de REM e
 * depois de LOAD/SAVE o resto e literal; depois de DATA e literal
 * até o ':' fora de aspas. Espacos sao preservados.
 * Extensao do TXT: \xNN grava o byte NN cru e \\ grava uma barra;
 * e assim que bytes fora do ASCII imprimivel fazem a ida e volta. */
static int tokenize_line(const char *text, McBuf *out, unsigned char *used) {
    size_t i = 0, n = strlen(text);
    int state = ST_CODE;
    int data_string = 0;
    kw_order_init();
    while (i < n) {
        unsigned char ch = (unsigned char)text[i];
        /* escape \xNN / \\ */
        if (ch == '\\' && i + 1 < n &&
            (text[i + 1] == '\\' ||
             (text[i + 1] == 'x' && i + 3 < n &&
              hexval((unsigned char)text[i + 2]) >= 0 &&
              hexval((unsigned char)text[i + 3]) >= 0))) {
            int byte;
            if (text[i + 1] == '\\') { byte = '\\'; i += 2; }
            else {
                byte = hexval((unsigned char)text[i + 2]) * 16 +
                       hexval((unsigned char)text[i + 3]);
                i += 4;
            }
            if (!mc_buf_add_ch(out, byte)) return 0;
            if (state == ST_CODE) {
                if (byte == '"') state = ST_STRING;
                else if (byte == TOK_REM || byte == TOK_LOAD || byte == TOK_SAVE)
                    state = ST_LITERAL;
                else if (byte == TOK_DATA) { state = ST_DATA; data_string = 0; }
            } else if (state == ST_STRING) {
                if (byte == '"') state = ST_CODE;
            } else if (state == ST_DATA) {
                if (byte == '"') data_string = !data_string;
                else if (byte == ':' && !data_string) state = ST_CODE;
            }
            continue;
        }
        if (state == ST_STRING) {
            if (!mc_buf_add_ch(out, ch)) return 0;
            i++;
            if (ch == '"') state = ST_CODE;
            continue;
        }
        if (state == ST_LITERAL) {
            if (!mc_buf_add_ch(out, ch)) return 0;
            i++;
            continue;
        }
        if (state == ST_DATA) {
            if (!mc_buf_add_ch(out, ch)) return 0;
            i++;
            if (ch == '"') data_string = !data_string;
            else if (ch == ':' && !data_string) state = ST_CODE;
            continue;
        }
        /* ST_CODE */
        if (ch == '"') {
            if (!mc_buf_add_ch(out, ch)) return 0;
            i++;
            state = ST_STRING;
            continue;
        }
        {
            int k, matched = -1;
            for (k = 0; k < 104; k++) {
                int idx = kw_order[k];
                size_t wlen = strlen(KEYWORDS[idx]);
                size_t m;
                if (i + wlen > n) continue;
                for (m = 0; m < wlen; m++)
                    if (toupper((unsigned char)text[i + m]) != KEYWORDS[idx][m])
                        break;
                if (m == wlen) { matched = idx; break; }
            }
            if (matched >= 0) {
                int tok = 0x80 + matched;
                if (!mc_buf_add_ch(out, tok)) return 0;
                if (used) used[tok] = 1;
                i += strlen(KEYWORDS[matched]);
                if (tok == TOK_REM || tok == TOK_LOAD || tok == TOK_SAVE)
                    state = ST_LITERAL;
                else if (tok == TOK_DATA) { state = ST_DATA; data_string = 0; }
                continue;
            }
        }
        if (!mc_buf_add_ch(out, isalpha(ch) ? toupper(ch) : ch)) return 0;
        i++;
    }
    return 1;
}

/* Byte -> texto: imprimivel como esta; barra vira \\; o resto \xNN. */
static int emit_text_byte(McBuf *out, int byte) {
    char tmp[8];
    if (byte == '\\') return mc_buf_add_str(out, "\\\\");
    if (byte >= 32 && byte < 127) return mc_buf_add_ch(out, byte);
    snprintf(tmp, sizeof(tmp), "\\x%02X", byte);
    return mc_buf_add_str(out, tmp);
}

/* Inverso de tokenize_line. */
static int detokenize_line(const unsigned char *data, size_t len,
                           McBuf *out, unsigned char *used) {
    size_t i = 0;
    int state = ST_CODE;
    int data_string = 0;
    while (i < len) {
        int b = data[i++];
        if (state == ST_STRING) {
            if (!emit_text_byte(out, b)) return 0;
            if (b == '"') state = ST_CODE;
            continue;
        }
        if (state == ST_LITERAL) {
            if (!emit_text_byte(out, b)) return 0;
            continue;
        }
        if (state == ST_DATA) {
            if (!emit_text_byte(out, b)) return 0;
            if (b == '"') data_string = !data_string;
            else if (b == ':' && !data_string) state = ST_CODE;
            continue;
        }
        if (b >= 0x80 && b <= 0xE7) {
            if (!mc_buf_add_str(out, KEYWORDS[b - 0x80])) return 0;
            if (used) used[b] = 1;
            if (b == TOK_REM || b == TOK_LOAD || b == TOK_SAVE)
                state = ST_LITERAL;
            else if (b == TOK_DATA) { state = ST_DATA; data_string = 0; }
        } else {
            if (!emit_text_byte(out, b)) return 0;
            if (b == '"') state = ST_STRING;
        }
    }
    return 1;
}

static void collect_new_tokens(McInfo *info, const unsigned char *used) {
    int tok;
    if (!info) return;
    info->new_tokens[0] = 0;
    for (tok = 0xE0; tok <= 0xE7; tok++) {
        if (used[tok]) {
            if (info->new_tokens[0]) strcat(info->new_tokens, " ");
            strcat(info->new_tokens, KEYWORDS[tok - 0x80]);
        }
    }
}

/* ---------------- TXT -> CAS ---------------- */

typedef struct {
    int num;
    char *text;
} BasLine;

static int cmp_basline(const void *a, const void *b) {
    return ((const BasLine *)a)->num - ((const BasLine *)b)->num;
}

/* Aceita UTF-8 (com ou sem BOM) e UTF-16LE/BE com BOM (Bloco de
 * Notas). Devolve texto ASCII novo ou NULL com erro. */
static char *normalize_text(const char *txt, char *err, size_t errcap) {
    const unsigned char *p = (const unsigned char *)txt;
    McBuf out;
    mc_buf_init(&out);
    if (p[0] == 0xFF && p[1] == 0xFE) {          /* UTF-16LE */
        size_t i;
        for (i = 2; p[i] || p[i + 1]; i += 2) {
            unsigned cp = p[i] | (p[i + 1] << 8);
            if (cp >= 128) goto nonascii;
            if (!mc_buf_add_ch(&out, (int)cp)) goto oom;
        }
    } else if (p[0] == 0xFE && p[1] == 0xFF) {   /* UTF-16BE */
        size_t i;
        for (i = 2; p[i] || p[i + 1]; i += 2) {
            unsigned cp = (p[i] << 8) | p[i + 1];
            if (cp >= 128) goto nonascii;
            if (!mc_buf_add_ch(&out, (int)cp)) goto oom;
        }
    } else {
        if (p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) p += 3;
        if (!mc_buf_add(&out, p, strlen((const char *)p))) goto oom;
    }
    if (!out.data) mc_buf_add_ch(&out, 0), out.len = 0;
    return (char *)out.data;
nonascii:
    mc_buf_free(&out);
    set_err(err, errcap, "o TXT tem caractere fora do conjunto do MC-1000 "
            "(sem acentos; use só ASCII imprimivel)");
    return NULL;
oom:
    mc_buf_free(&out);
    set_err(err, errcap, "sem memória");
    return NULL;
}

int mc_txt_to_cas(const char *txt, const char *tape_name, McBuf *cas,
                  McInfo *info, char *err, size_t errcap) {
    char *norm = NULL;
    BasLine *lines = NULL;
    size_t nlines = 0, caplines = 0, i;
    McBuf program;
    unsigned char used[256];
    char name5[6];
    int ok = 0;
    int long_line = 0;

    mc_buf_init(&program);
    memset(used, 0, sizeof(used));
    if (info) mc_info_init(info);

    /* nome da fita */
    memset(name5, ' ', 5);
    name5[5] = 0;
    if (tape_name && tape_name[0]) {
        size_t nl = strlen(tape_name), k;
        if (nl > 5) {
            set_err(err, errcap, "nome na fita: no máximo 5 caracteres");
            return 0;
        }
        for (k = 0; k < nl; k++) {
            int ch = toupper((unsigned char)tape_name[k]);
            if (!isalnum(ch)) {
                set_err(err, errcap,
                        "nome na fita: só letras e números (1 a 5)");
                return 0;
            }
            name5[k] = (char)ch;
        }
    }

    norm = normalize_text(txt, err, errcap);
    if (!norm) return 0;

    /* le as linhas numeradas */
    {
        char *cursor = norm;
        while (cursor && *cursor) {
            char *raw = cursor;
            char *nl = strchr(cursor, '\n');
            if (nl) { *nl = 0; cursor = nl + 1; }
            else cursor = NULL;
            char *s = raw;
            size_t rl = strlen(s);
            long num = 0;
            int ndigits = 0;
            if (rl && s[rl - 1] == '\r') s[--rl] = 0;
            while (*s == ' ' || *s == '\t') s++;
            if (*s) {
                char *text;
                size_t k;
                while (isdigit((unsigned char)*s)) {
                    num = num * 10 + (*s - '0');
                    s++; ndigits++;
                    if (num > 999999) break;
                }
                if (!ndigits) {
                    set_err(err, errcap,
                            "linha sem número no TXT: \"%s\" "
                            "(cada linha do BASIC começa com o número)", raw);
                    goto done;
                }
                if (num > 65529) {
                    set_err(err, errcap, "número de linha grande demais: %ld "
                            "(máximo 65529)", num);
                    goto done;
                }
                text = s;
                if (*text == ' ' || *text == '\t') text++;
                for (k = 0; text[k]; k++) {
                    unsigned char ch = (unsigned char)text[k];
                    if (ch >= 128 || (ch < 32 && ch != '\t')) {
                        set_err(err, errcap,
                                "caractere fora do conjunto do MC-1000 na "
                                "linha %ld (sem acentos; use só ASCII "
                                "imprimivel)", num);
                        goto done;
                    }
                }
                for (k = 0; k < nlines; k++)
                    if (lines[k].num == (int)num) {
                        set_err(err, errcap, "linha duplicada: %ld", num);
                        goto done;
                    }
                if (nlines == caplines) {
                    caplines = caplines ? caplines * 2 : 64;
                    lines = (BasLine *)realloc(lines, caplines * sizeof(BasLine));
                    if (!lines) { set_err(err, errcap, "sem memória"); goto done; }
                }
                lines[nlines].num = (int)num;
                lines[nlines].text = (char *)malloc(strlen(text) + 1);
                if (!lines[nlines].text) {
                    set_err(err, errcap, "sem memória"); goto done;
                }
                strcpy(lines[nlines].text, text);
                nlines++;
            }
        }
    }
    if (nlines == 0) {
        set_err(err, errcap, "programa vazio: nenhuma linha numerada no TXT");
        goto done;
    }
    qsort(lines, nlines, sizeof(BasLine), cmp_basline);

    /* monta a imagem do programa em $03D5 */
    {
        unsigned addr = PROG_ADDR;
        for (i = 0; i < nlines; i++) {
            McBuf tok;
            unsigned link;
            unsigned char hdr[4];
            mc_buf_init(&tok);
            if (!tokenize_line(lines[i].text, &tok, used)) {
                mc_buf_free(&tok);
                set_err(err, errcap, "sem memória");
                goto done;
            }
            if (strlen(lines[i].text) > 254) long_line = lines[i].num;
            link = addr + 4 + (unsigned)tok.len + 1;
            hdr[0] = link & 0xFF; hdr[1] = (link >> 8) & 0xFF;
            hdr[2] = lines[i].num & 0xFF; hdr[3] = (lines[i].num >> 8) & 0xFF;
            if (!mc_buf_add(&program, hdr, 4) ||
                !mc_buf_add(&program, tok.data, tok.len) ||
                !mc_buf_add_ch(&program, 0)) {
                mc_buf_free(&tok);
                set_err(err, errcap, "sem memória");
                goto done;
            }
            mc_buf_free(&tok);
            addr = link;
        }
        if (!mc_buf_add(&program, "\0\0", 2)) {
            set_err(err, errcap, "sem memória");
            goto done;
        }
        if (addr + 2 >= 0xC000) {
            set_err(err, errcap, "programa grande demais: %lu bytes "
                    "tokenizados não cabem na RAM do BASIC",
                    (unsigned long)program.len);
            goto done;
        }
        if (info) {
            info->lines = (int)nlines;
            info->program_bytes = program.len;
            collect_new_tokens(info, used);
            if (long_line)
                add_warning(info, "linha %d passa de 254 caracteres: carrega "
                            "e roda, mas não da para editar no editor da ROM",
                            long_line);
            if (addr + 2 > 0x4000)
                add_warning(info, "o programa passa de $4000: só cabe na "
                            "ROM B com a PL48 (48 KB), não na ROM A/original "
                            "de 16 KB");
            else if (addr + 2 > 0x3800)
                add_warning(info, "sobra pouca RAM de 16 KB para variáveis "
                            "e strings");
        }
    }

    /* bloco CAS: nome + 0Dh + início + fim + programa + 0FFh */
    {
        unsigned end = PROG_ADDR + (unsigned)program.len;
        unsigned char hdr[4];
        hdr[0] = PROG_ADDR & 0xFF; hdr[1] = (PROG_ADDR >> 8) & 0xFF;
        hdr[2] = end & 0xFF;       hdr[3] = (end >> 8) & 0xFF;
        cas->len = 0;
        if (!mc_buf_add(cas, name5, 5) || !mc_buf_add_ch(cas, 0x0D) ||
            !mc_buf_add(cas, hdr, 4) ||
            !mc_buf_add(cas, program.data, program.len) ||
            !mc_buf_add_ch(cas, 0xFF)) {
            set_err(err, errcap, "sem memória");
            goto done;
        }
    }
    ok = 1;
done:
    for (i = 0; i < nlines; i++) free(lines[i].text);
    free(lines);
    free(norm);
    mc_buf_free(&program);
    return ok;
}

/* ---------------- CAS -> WAV ---------------- */

int mc_cas_to_wav(const unsigned char *cas, size_t len, int fast,
                  McBuf *wav, char *err, size_t errcap) {
    int half1 = fast ? 14 : 16;
    int half0 = fast ? 27 : 31;
    size_t i;
    int k;
    unsigned char hdr[44];
    McBuf samples;
    mc_buf_init(&samples);

#define ADD_RUN(byte, count)                                            \
    do {                                                                \
        int c_ = (count);                                               \
        while (c_-- > 0)                                                \
            if (!mc_buf_add_ch(&samples, (byte))) goto oom;             \
    } while (0)
#define ADD_BIT(b)                                                      \
    do {                                                                \
        int h_ = (b) ? half1 : half0;                                   \
        ADD_RUN(0x20, h_);                                              \
        ADD_RUN(0xE0, h_);                                              \
    } while (0)

    ADD_RUN(0x80, 0x5000);                 /* silêncio inicial */
    for (i = 0; i < 4096; i++) ADD_BIT(1); /* líder */
    for (i = 0; i < 256; i++) ADD_BIT(0);
    for (i = 0; i < len; i++) {
        int ones = 0;
        ADD_BIT(1);                        /* bit de início */
        for (k = 0; k < 8; k++) {
            int b = (cas[i] >> k) & 1;
            ones += b;
            ADD_BIT(b);
        }
        ADD_BIT(ones & 1 ? 0 : 1);         /* paridade: total impar */
    }
    ADD_RUN(0x80, 0x1500);                 /* silêncio final */

    memset(hdr, 0, sizeof(hdr));
    memcpy(hdr, "RIFF", 4);
    hdr[4] = (36 + samples.len) & 0xFF;
    hdr[5] = ((36 + samples.len) >> 8) & 0xFF;
    hdr[6] = ((36 + samples.len) >> 16) & 0xFF;
    hdr[7] = ((36 + samples.len) >> 24) & 0xFF;
    memcpy(hdr + 8, "WAVEfmt ", 8);
    hdr[16] = 16;                          /* tamanho do fmt */
    hdr[20] = 1;                           /* PCM */
    hdr[22] = 1;                           /* mono */
    hdr[24] = 44100 & 0xFF; hdr[25] = (44100 >> 8) & 0xFF;
    hdr[28] = 44100 & 0xFF; hdr[29] = (44100 >> 8) & 0xFF;
    hdr[32] = 1;                           /* block align */
    hdr[34] = 8;                           /* bits */
    memcpy(hdr + 36, "data", 4);
    hdr[40] = samples.len & 0xFF;
    hdr[41] = (samples.len >> 8) & 0xFF;
    hdr[42] = (samples.len >> 16) & 0xFF;
    hdr[43] = (samples.len >> 24) & 0xFF;
    wav->len = 0;
    if (!mc_buf_add(wav, hdr, 44) ||
        !mc_buf_add(wav, samples.data, samples.len))
        goto oom;
    mc_buf_free(&samples);
    return 1;
oom:
    mc_buf_free(&samples);
    set_err(err, errcap, "sem memória");
    return 0;
#undef ADD_BIT
#undef ADD_RUN
}

/* ---------------- bloco -> TXT ---------------- */

static unsigned rd16(const unsigned char *p) { return p[0] | (p[1] << 8); }

/* Percorre o payload como programa BASIC. Com txt != NULL, escreve a
 * listagem. Devolve 1 se parseou até o 00 00 final. */
static int walk_basic(const McBlock *block, McBuf *txt, McInfo *info,
                      char *err, size_t errcap) {
    const unsigned char *p = block->payload;
    size_t len = block->payload_len;
    size_t pos = 0;
    int prev_num = -1;
    unsigned char used[256];
    memset(used, 0, sizeof(used));
    if (info) {
        info->lines = 0;
        info->program_bytes = 0;
        info->trailing_bytes = 0;
    }
    if (len < 2) {
        set_err(err, errcap, "bloco curto demais para ser programa BASIC");
        return 0;
    }
    for (;;) {
        unsigned link, num;
        size_t nul;
        if (pos + 2 > len) {
            set_err(err, errcap, "programa sem o fim 00 00 (bloco truncado?)");
            return 0;
        }
        link = rd16(p + pos);
        if (link == 0) {
            pos += 2;
            break;
        }
        if (pos + 4 > len) {
            set_err(err, errcap, "linha truncada no fim do bloco");
            return 0;
        }
        num = rd16(p + pos + 2);
        nul = pos + 4;
        while (nul < len && p[nul] != 0) nul++;
        if (nul >= len) {
            set_err(err, errcap, "linha %u sem o zero final (bloco truncado "
                    "ou não e BASIC)", num);
            return 0;
        }
        if (info) {
            unsigned expected = block->start + (unsigned)(nul + 1);
            if (link != expected)
                add_warning(info, "link da linha %u e $%04X, esperado $%04X "
                            "(a listagem segue a ordem física do bloco)",
                            num, link, expected);
            if ((int)num <= prev_num)
                add_warning(info, "linha %u fora de ordem crescente", num);
            info->lines++;
        }
        prev_num = (int)num;
        if (txt) {
            char numbuf[16];
            snprintf(numbuf, sizeof(numbuf), "%u", num);
            if (!mc_buf_add_str(txt, numbuf)) goto oom;
            if (nul > pos + 4) {
                if (!mc_buf_add_ch(txt, ' ')) goto oom;
                if (!detokenize_line(p + pos + 4, nul - (pos + 4), txt, used))
                    goto oom;
            }
            if (!mc_buf_add_str(txt, "\r\n")) goto oom;
        } else {
            /* só confere e coleta tokens novos */
            McBuf sink;
            mc_buf_init(&sink);
            if (!detokenize_line(p + pos + 4, nul - (pos + 4), &sink, used)) {
                mc_buf_free(&sink);
                goto oom;
            }
            mc_buf_free(&sink);
        }
        pos = nul + 1;
    }
    if (info) {
        info->program_bytes = pos;
        info->trailing_bytes = len - pos;
        collect_new_tokens(info, used);
        if (info->trailing_bytes)
            add_warning(info, "%lu bytes depois do fim do programa BASIC "
                        "(código de máquina?) não vao para o TXT; o WAV "
                        "original continua sendo a copia completa",
                        (unsigned long)info->trailing_bytes);
        if (block->start != PROG_ADDR)
            add_warning(info, "endereço inicial do bloco e $%04X, não $03D5 "
                        "(o LOAD poe o programa em $03D5 de qualquer jeito)",
                        block->start);
        if (block->parity_errors)
            add_warning(info, "%d byte(s) com erro de paridade na fita: "
                        "confira a listagem, algum caractere pode ter "
                        "vindo errado", block->parity_errors);
        if (block->truncated)
            add_warning(info, "a fita acabou antes do fim do bloco "
                        "(%lu de %lu bytes de payload)",
                        (unsigned long)block->payload_len,
                        (unsigned long)block->payload_expected);
    }
    return 1;
oom:
    set_err(err, errcap, "sem memória");
    return 0;
}

int mc_block_is_basic(const McBlock *block) {
    char err[8];
    McInfo info;
    mc_info_init(&info);
    if (block->payload_len < 2) return 0;
    return walk_basic(block, NULL, &info, err, sizeof(err)) && info.lines > 0;
}

int mc_block_to_txt(const McBlock *block, McBuf *txt, McInfo *info,
                    char *err, size_t errcap) {
    McInfo local;
    if (!info) { mc_info_init(&local); info = &local; }
    else mc_info_init(info);
    txt->len = 0;
    if (!walk_basic(block, txt, info, err, errcap)) {
        /* mensagem mais útil para bloco de máquina/matriz */
        char detail[512];
        snprintf(detail, sizeof(detail), "%s", err ? err : "");
        set_err(err, errcap,
                "o bloco \"%s\" ($%04X-$%04X) não e um programa BASIC do "
                "LOAD: %s. Bloco de máquina (TLOAD) e matriz (LOAD*) "
                "não viram listagem.",
                block->name[0] ? block->name : "(sem nome)",
                block->start, block->end, detail);
        return 0;
    }
    if (info->lines == 0)
        add_warning(info, "programa vazio (só o fim 00 00)");
    return 1;
}

void mc_block_describe(const McBlock *block, char *buf, size_t cap) {
    snprintf(buf, cap, "%s - $%04X-$%04X, %lu bytes%s%s",
             block->name[0] ? block->name : "(sem nome)",
             block->start, block->end,
             (unsigned long)block->payload_expected,
             mc_block_is_basic(block) ? ", BASIC" : ", não-BASIC",
             block->truncated ? ", truncado" : "");
}

/* ---------------- CAS -> blocos ---------------- */

/* Cabecalho plausivel em p[0..len)? Devolve o tamanho do nome ou -1. */
static int cas_header_at(const unsigned char *p, size_t len,
                         unsigned *start, unsigned *end) {
    size_t i;
    for (i = 0; i < len && i < 16; i++) {
        if (p[i] == 0x0D) {
            if (i + 5 > len) return -1;
            *start = rd16(p + i + 1);
            *end = rd16(p + i + 3);
            if (*end <= *start) return -1;
            if ((size_t)(*end - *start) > len - (i + 5)) return -1;
            return (int)i;
        }
        if (p[i] < 32 || p[i] > 126) return -1;
    }
    return -1;
}

int mc_cas_to_blocks(const unsigned char *cas, size_t len,
                     McBlocks *out, char *err, size_t errcap) {
    size_t pos = 0;
    out->v = NULL; out->n = 0; out->cap = 0;
    while (pos < len) {
        unsigned start, end;
        int namelen = cas_header_at(cas + pos, len - pos, &start, &end);
        McBlock *b;
        size_t payload_at, payload_len, after;
        if (namelen < 0) {
            if (out->n == 0) {
                set_err(err, errcap, "não reconheci o formato do bloco "
                        "(esperado nome + 0Dh + endereços + payload)");
                return 0;
            }
            break; /* lixo depois do último bloco */
        }
        payload_at = pos + namelen + 5;
        payload_len = end - start;
        after = payload_at + payload_len;
        b = blocks_new(out);
        if (!b) { set_err(err, errcap, "sem memória"); goto fail; }
        {
            int nl = namelen;
            while (nl > 0 && cas[pos + nl - 1] == ' ') nl--;
            if (nl > 16) nl = 16;
            memcpy(b->name, cas + pos, nl);
            b->name[nl] = 0;
        }
        b->start = start; b->end = end;
        b->payload_expected = payload_len;
        b->payload_len = payload_len;
        b->payload = (unsigned char *)malloc(payload_len ? payload_len : 1);
        if (!b->payload) { set_err(err, errcap, "sem memória"); goto fail; }
        memcpy(b->payload, cas + payload_at, payload_len);
        /* byte extra: presente se sobra byte que não inicia bloco */
        if (after < len) {
            unsigned s2, e2;
            if (cas_header_at(cas + after, len - after, &s2, &e2) >= 0 &&
                after + 1 <= len &&
                cas_header_at(cas + after + 1, len - after - 1, &s2, &e2) < 0) {
                pos = after; /* sem byte extra */
            } else {
                b->extra_byte = cas[after];
                pos = after + 1;
            }
        } else {
            pos = after;
        }
    }
    if (out->n == 0) {
        set_err(err, errcap, "nenhum bloco encontrado");
        return 0;
    }
    return 1;
fail:
    mc_blocks_free(out);
    return 0;
}

/* ---------------- WAV -> blocos ---------------- */

typedef struct {
    int format;      /* 1 PCM, 3 float */
    int channels;
    int rate;
    int bits;
    const unsigned char *data;
    size_t data_len;
} WavFmt;

static unsigned rd32(const unsigned char *p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8) |
           ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

static int parse_wav(const unsigned char *wav, size_t len, WavFmt *f,
                     char *err, size_t errcap) {
    size_t pos = 12;
    int have_fmt = 0, have_data = 0;
    memset(f, 0, sizeof(*f));
    if (len < 44 || memcmp(wav, "RIFF", 4) != 0 ||
        memcmp(wav + 8, "WAVE", 4) != 0) {
        set_err(err, errcap, "o arquivo não e um WAV (RIFF/WAVE)");
        return 0;
    }
    while (pos + 8 <= len) {
        unsigned chunk_len = rd32(wav + pos + 4);
        const unsigned char *chunk = wav + pos + 8;
        if (chunk_len > len - (pos + 8)) chunk_len = (unsigned)(len - pos - 8);
        if (memcmp(wav + pos, "fmt ", 4) == 0 && chunk_len >= 16) {
            f->format = rd16(chunk);
            f->channels = rd16(chunk + 2);
            f->rate = (int)rd32(chunk + 4);
            f->bits = rd16(chunk + 14);
            if (f->format == 0xFFFE && chunk_len >= 40)
                f->format = rd16(chunk + 24); /* WAVE_FORMAT_EXTENSIBLE */
            have_fmt = 1;
        } else if (memcmp(wav + pos, "data", 4) == 0 && !have_data) {
            f->data = chunk;
            f->data_len = chunk_len;
            have_data = 1;
        }
        pos += 8 + chunk_len + (chunk_len & 1);
    }
    if (!have_fmt || !have_data) {
        set_err(err, errcap, "WAV sem trecho fmt/data reconhecível");
        return 0;
    }
    if (f->channels < 1 || f->channels > 8 || f->rate < 4000) {
        set_err(err, errcap, "WAV com canais/taxa não suportados (%d canais, "
                "%d Hz)", f->channels, f->rate);
        return 0;
    }
    if (!((f->format == 1 &&
           (f->bits == 8 || f->bits == 16 || f->bits == 24 || f->bits == 32)) ||
          (f->format == 3 && (f->bits == 32 || f->bits == 64)))) {
        set_err(err, errcap, "formato de WAV não suportado (formato %d, "
                "%d bits); grave em PCM 8/16 bits", f->format, f->bits);
        return 0;
    }
    return 1;
}

static double sample_at(const WavFmt *f, size_t frame, int channel) {
    int bytes = f->bits / 8;
    const unsigned char *p = f->data + (frame * f->channels + channel) * bytes;
    if (f->format == 3) {
        if (f->bits == 32) {
            float v; memcpy(&v, p, 4); return v;
        } else {
            double v; memcpy(&v, p, 8); return v;
        }
    }
    switch (f->bits) {
    case 8:  return (p[0] - 128) / 128.0;
    case 16: {
        int v = (short)rd16(p);
        return v / 32768.0;
    }
    case 24: {
        int v = p[0] | (p[1] << 8) | (p[2] << 16);
        if (v & 0x800000) v -= 0x1000000;
        return v / 8388608.0;
    }
    default: {
        int v = (int)rd32(p);
        return v / 2147483648.0;
    }
    }
}

/* Extrai as duracoes das meias-ondas (segundos) do canal mais forte.
 * Limiar no meio entre os níveis (percentis 1/99, imune a silêncio e
 * a deslocamento DC), com histerese contra ruido. */
static int extract_halves(const WavFmt *f, double **halves_out,
                          size_t *nhalves_out, char *err, size_t errcap) {
    size_t frames = f->data_len / ((f->bits / 8) * f->channels);
    int channel = 0, c;
    double best_peak = -1;
    double *vals = NULL, *halves = NULL;
    size_t nh = 0, caph = 0, i;
    long hist[2048];
    double lo, hi, thr, hyst;
    long total = 0, acc;
    int state = 0; /* -1 baixo, +1 alto, 0 indefinido */
    double last_cross = -1, prev_val = 0;

    if (frames < 100) {
        set_err(err, errcap, "WAV curto demais");
        return 0;
    }
    for (c = 0; c < f->channels; c++) {
        double peak = 0;
        size_t step = frames > 200000 ? frames / 200000 : 1;
        for (i = 0; i < frames; i += step) {
            double v = fabs(sample_at(f, i, c));
            if (v > peak) peak = v;
        }
        if (peak > best_peak) { best_peak = peak; channel = c; }
    }
    vals = (double *)malloc(frames * sizeof(double));
    if (!vals) { set_err(err, errcap, "sem memória"); return 0; }
    for (i = 0; i < frames; i++) vals[i] = sample_at(f, i, channel);
    /* suavizacao leve contra ruido de gravação */
    if (f->rate >= 22050 && frames > 2) {
        double a = vals[0], b = vals[1];
        for (i = 1; i + 1 < frames; i++) {
            double cur = vals[i];
            vals[i] = (a + 2.0 * cur + vals[i + 1]) / 4.0;
            a = cur;
            (void)b;
        }
    }
    memset(hist, 0, sizeof(hist));
    for (i = 0; i < frames; i++) {
        int bin = (int)((vals[i] + 1.0) * 1024.0);
        if (bin < 0) bin = 0;
        if (bin > 2047) bin = 2047;
        hist[bin]++;
        total++;
    }
    acc = 0; lo = -1;
    for (i = 0; i < 2048; i++) {
        acc += hist[i];
        if (acc >= total / 100) { lo = i / 1024.0 - 1.0; break; }
    }
    acc = 0; hi = 1;
    for (i = 2048; i-- > 0;) {
        acc += hist[i];
        if (acc >= total / 100) { hi = i / 1024.0 - 1.0; break; }
    }
    if (hi - lo < 0.02) {
        free(vals);
        set_err(err, errcap, "sinal da fita fraco demais ou WAV em silêncio");
        return 0;
    }
    thr = (lo + hi) / 2.0;
    hyst = (hi - lo) * 0.12;

    for (i = 0; i < frames; i++) {
        double v = vals[i];
        int ns = state;
        if (v > thr + hyst) ns = 1;
        else if (v < thr - hyst) ns = -1;
        if (ns != 0 && state != 0 && ns != state) {
            /* cruzamento do limiar entre a amostra anterior e esta */
            double frac = 0.5;
            if (v != prev_val) {
                frac = (thr - prev_val) / (v - prev_val);
                if (frac < 0) frac = 0;
                if (frac > 1) frac = 1;
            }
            {
                double cross = (i - 1 + frac) / f->rate;
                if (last_cross >= 0) {
                    if (nh == caph) {
                        caph = caph ? caph * 2 : 8192;
                        halves = (double *)realloc(halves, caph * sizeof(double));
                        if (!halves) {
                            free(vals);
                            set_err(err, errcap, "sem memória");
                            return 0;
                        }
                    }
                    halves[nh++] = cross - last_cross;
                }
                last_cross = cross;
            }
        }
        if (ns != 0) state = ns;
        prev_val = v;
    }
    free(vals);
    if (nh < 100) {
        free(halves);
        set_err(err, errcap, "não achei o tom da fita no WAV "
                "(meias-ondas insuficientes)");
        return 0;
    }
    *halves_out = halves;
    *nhalves_out = nh;
    return 1;
}

/* Limiar curto(1)/longo(0): dois agrupamentos em escala log sobre as
 * meias-ondas plausiveis; adapta a velocidade da fita/gravação. */
static double halves_threshold(const double *halves, size_t n) {
    double c1 = log(0.00035), c0 = log(0.00068);
    int iter;
    size_t i;
    for (iter = 0; iter < 30; iter++) {
        double s1 = 0, s0 = 0;
        long n1 = 0, n0 = 0;
        for (i = 0; i < n; i++) {
            double h = halves[i];
            double lh;
            if (h < 0.00015 || h > 0.0016) continue;
            lh = log(h);
            if (fabs(lh - c1) < fabs(lh - c0)) { s1 += lh; n1++; }
            else { s0 += lh; n0++; }
        }
        if (!n1 || !n0) break;
        c1 = s1 / n1;
        c0 = s0 / n0;
    }
    if (c1 > c0) { double t = c1; c1 = c0; c0 = t; }
    return exp((c1 + c0) / 2.0);
}

/* Decodifica os quadros de 10 bits a partir de bits[pos], montando
 * blocos. Para quando o bloco esperado termina e procura o próximo
 * líder. Devolve quantos blocos montou nesta tentativa. */
static int decode_bits(const unsigned char *bits, size_t nbits,
                       McBlocks *out) {
    size_t pos = 0;
    int made = 0;
    while (pos < nbits) {
        size_t i, run1, run0;
        McBuf bytes;
        McBlock *b;
        size_t expected = 0; /* total de bytes do bloco, 0 = não sei ainda */
        int parity_errors = 0, start_errors = 0, bad_streak = 0;
        int header_ok = 0;

        /* procura líder: muitos 1, depois zeros, depois o início 1 */
        i = pos;
        for (;;) {
            run1 = 0;
            while (i + run1 < nbits && bits[i + run1] == 1) run1++;
            if (run1 >= 40) {
                size_t j = i + run1;
                run0 = 0;
                while (j + run0 < nbits && bits[j + run0] == 0) run0++;
                if (run0 >= 20 && j + run0 < nbits && bits[j + run0] == 1) {
                    pos = j + run0;
                    break;
                }
            }
            if (i >= nbits) return made;
            i++;
            if (i - pos > 200000) return made;
        }

        mc_buf_init(&bytes);
        while (pos + 10 <= nbits) {
            int byte = 0, ones = 0, k;
            if (expected && bytes.len >= expected) break;
            if (bits[pos] != 1) {
                start_errors++;
                pos++;
                if (++bad_streak > 30) break;
                continue;
            }
            bad_streak = 0;
            for (k = 0; k < 8; k++) {
                byte |= bits[pos + 1 + k] << k;
                ones += bits[pos + 1 + k];
            }
            if (((ones + bits[pos + 9]) & 1) == 0) parity_errors++;
            pos += 10;
            if (!mc_buf_add_ch(&bytes, byte)) { mc_buf_free(&bytes); return made; }
            if (!expected) {
                /* já da para ler nome + endereços? */
                size_t cr;
                for (cr = 0; cr < bytes.len && cr < 16; cr++)
                    if (bytes.data[cr] == 0x0D) break;
                if (cr < bytes.len && cr < 16 && bytes.len >= cr + 5) {
                    unsigned start = rd16(bytes.data + cr + 1);
                    unsigned end = rd16(bytes.data + cr + 3);
                    if (end > start && end - start <= 0xC000) {
                        expected = cr + 5 + (end - start) + 1;
                        header_ok = 1;
                    } else {
                        break; /* cabeçalho invalido: não e bloco */
                    }
                } else if (bytes.len > 20) {
                    break; /* sem 0Dh no nome: não e bloco */
                }
            }
        }
        if (!header_ok || bytes.len < 6) {
            mc_buf_free(&bytes);
            if (pos >= nbits) break;
            pos++; /* tenta achar outro líder mais adiante */
            continue;
        }
        b = blocks_new(out);
        if (!b) { mc_buf_free(&bytes); return made; }
        {
            size_t cr = 0;
            int nl;
            unsigned start, end;
            size_t payload_at, avail;
            while (bytes.data[cr] != 0x0D) cr++;
            nl = (int)cr;
            while (nl > 0 && bytes.data[nl - 1] == ' ') nl--;
            if (nl > 16) nl = 16;
            memcpy(b->name, bytes.data, nl);
            b->name[nl] = 0;
            start = rd16(bytes.data + cr + 1);
            end = rd16(bytes.data + cr + 3);
            payload_at = cr + 5;
            b->start = start; b->end = end;
            b->payload_expected = end - start;
            avail = bytes.len > payload_at ? bytes.len - payload_at : 0;
            if (avail > b->payload_expected) {
                b->extra_byte = bytes.data[payload_at + b->payload_expected];
                avail = b->payload_expected;
            }
            b->payload_len = avail;
            b->truncated = avail < b->payload_expected;
            b->parity_errors = parity_errors;
            b->start_errors = start_errors;
            b->payload = (unsigned char *)malloc(avail ? avail : 1);
            if (b->payload && avail)
                memcpy(b->payload, bytes.data + payload_at, avail);
            made++;
        }
        mc_buf_free(&bytes);
    }
    return made;
}

static int blocks_score(const McBlocks *bs) {
    size_t i;
    int score = 0;
    for (i = 0; i < bs->n; i++) {
        const McBlock *b = &bs->v[i];
        score += 100;
        if (mc_block_is_basic(b)) score += 1000;
        score -= b->parity_errors * 10;
        score -= b->start_errors * 5;
        if (b->truncated) score -= 50;
    }
    return score;
}

int mc_wav_to_blocks(const unsigned char *wav, size_t len,
                     McBlocks *out, char *err, size_t errcap) {
    WavFmt f;
    double *halves = NULL;
    size_t nh = 0, i;
    double thr;
    static const double factors[3] = { 1.0, 0.92, 1.08 };
    McBlocks best;
    int best_score = -1000000;
    int fi, offset;

    out->v = NULL; out->n = 0; out->cap = 0;
    best.v = NULL; best.n = 0; best.cap = 0;
    if (!parse_wav(wav, len, &f, err, errcap)) return 0;
    if (!extract_halves(&f, &halves, &nh, err, errcap)) return 0;
    thr = halves_threshold(halves, nh);

    /* Cada bit sao duas meias-ondas iguais; amostrar uma em cada duas
     * (nas duas paridades) e variar o limiar um pouco, ficando com a
     * decodificacao de melhor pontuacao (blocos BASIC validos, menos
     * erros de paridade). Intervalos longos = silêncio entre blocos. */
    for (fi = 0; fi < 3; fi++) {
        for (offset = 0; offset < 2; offset++) {
            McBlocks attempt;
            unsigned char *bits;
            size_t nbits = 0;
            int score;
            attempt.v = NULL; attempt.n = 0; attempt.cap = 0;
            bits = (unsigned char *)malloc(nh + 1);
            if (!bits) continue;
            for (i = offset; i < nh; i += 2) {
                double h = halves[i];
                if (h > 0.0018) {
                    /* silêncio: fecha o trecho e decodifica */
                    if (nbits) decode_bits(bits, nbits, &attempt);
                    nbits = 0;
                    continue;
                }
                if (h < 0.00010) continue; /* ruido/clique */
                bits[nbits++] = h < thr * factors[fi] ? 1 : 0;
            }
            if (nbits) decode_bits(bits, nbits, &attempt);
            free(bits);
            score = blocks_score(&attempt);
            if (attempt.n > 0 && score > best_score) {
                mc_blocks_free(&best);
                best = attempt;
                best_score = score;
            } else {
                mc_blocks_free(&attempt);
            }
        }
    }
    free(halves);
    if (best.n == 0) {
        set_err(err, errcap, "não achei bloco de fita do MC-1000 neste WAV "
                "(líder + nome + programa). Confira se e a gravação do "
                "SAVE/LOAD, sem cortes no começo.");
        return 0;
    }
    *out = best;
    return 1;
}
