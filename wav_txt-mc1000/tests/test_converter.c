/* test_converter.c -- ida e volta TXT <-> CAS <-> WAV do nucleo.
 * Uso: test_converter [programa.bas programa.cas programa.wav]...
 * Sem argumentos, roda os casos embutidos. */
#include "../src/converter.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, ...) do { \
    if (!(cond)) { printf("FALHOU %s:%d: ", __FILE__, __LINE__); \
                   printf(__VA_ARGS__); printf("\n"); failures++; } \
} while (0)

static unsigned char *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    unsigned char *buf;
    long n;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    buf = malloc(n + 1);
    if (fread(buf, 1, n, f) != (size_t)n) { fclose(f); free(buf); return NULL; }
    fclose(f);
    buf[n] = 0;
    *len = n;
    return buf;
}

/* txt -> cas -> bloco -> txt -> cas: os dois CAS tem de ser iguais;
 * e cas -> wav -> bloco -> txt -> cas tambem. */
static void roundtrip(const char *label, const char *txt, const char *name) {
    char err[512];
    McBuf cas, wav, txt2, cas2;
    McBlocks blocks;
    McInfo info;
    mc_buf_init(&cas); mc_buf_init(&wav); mc_buf_init(&txt2); mc_buf_init(&cas2);
    blocks.v = NULL; blocks.n = 0; blocks.cap = 0;

    if (!mc_txt_to_cas(txt, name, &cas, &info, err, sizeof(err))) {
        CHECK(0, "%s: txt->cas: %s", label, err);
        goto done;
    }
    if (!mc_cas_to_blocks(cas.data, cas.len, &blocks, err, sizeof(err))) {
        CHECK(0, "%s: cas->blocos: %s", label, err);
        goto done;
    }
    CHECK(blocks.n == 1, "%s: %lu blocos no CAS", label, (unsigned long)blocks.n);
    CHECK(mc_block_is_basic(&blocks.v[0]), "%s: bloco nao reconhecido BASIC", label);
    if (!mc_block_to_txt(&blocks.v[0], &txt2, &info, err, sizeof(err))) {
        CHECK(0, "%s: bloco->txt: %s", label, err);
        goto done;
    }
    if (!mc_txt_to_cas((char *)txt2.data, name, &cas2, NULL, err, sizeof(err))) {
        CHECK(0, "%s: txt2->cas: %s\n%s", label, err, txt2.data);
        goto done;
    }
    CHECK(cas.len == cas2.len && memcmp(cas.data, cas2.data, cas.len) == 0,
          "%s: CAS da ida != CAS da volta (%lu x %lu bytes)\n%s",
          label, (unsigned long)cas.len, (unsigned long)cas2.len, txt2.data);
    mc_blocks_free(&blocks);

    /* via WAV, velocidades normal e rapida */
    {
        int fast;
        for (fast = 0; fast <= 1; fast++) {
            McBuf txt3, cas3;
            mc_buf_init(&txt3); mc_buf_init(&cas3);
            if (!mc_cas_to_wav(cas.data, cas.len, fast, &wav, err, sizeof(err)) ||
                !mc_wav_to_blocks(wav.data, wav.len, &blocks, err, sizeof(err))) {
                CHECK(0, "%s: wav fast=%d: %s", label, fast, err);
            } else {
                CHECK(blocks.n == 1, "%s: wav fast=%d deu %lu blocos",
                      label, fast, (unsigned long)blocks.n);
                CHECK(blocks.v[0].parity_errors == 0,
                      "%s: wav fast=%d com %d erros de paridade",
                      label, fast, blocks.v[0].parity_errors);
                if (mc_block_to_txt(&blocks.v[0], &txt3, NULL, err, sizeof(err)) &&
                    mc_txt_to_cas((char *)txt3.data, name, &cas3, NULL,
                                  err, sizeof(err))) {
                    CHECK(cas.len == cas3.len &&
                          memcmp(cas.data, cas3.data, cas.len) == 0,
                          "%s: CAS via WAV fast=%d difere", label, fast);
                } else {
                    CHECK(0, "%s: volta via WAV fast=%d: %s", label, fast, err);
                }
            }
            mc_blocks_free(&blocks);
            mc_buf_free(&txt3); mc_buf_free(&cas3);
        }
    }
done:
    mc_blocks_free(&blocks);
    mc_buf_free(&cas); mc_buf_free(&wav); mc_buf_free(&txt2); mc_buf_free(&cas2);
}

static const char *PROG_B =
    "10 REM TESTE ROM B - EXPANSAO DA A\n"
    "20 CLEAR2:AB%=30000:AB!=2000000000\n"
    "30 GR6:COLOR2=2:CIRCLE 64,96,40:HGR2\n"
    "40 BEEP:PRINT CHR$(7):NOBEEP\n"
    "50 PR#3\n"
    "60 SAVE \"DADOS.TXT\"\n"
    "70 PRINT \"PRINT FOR GOTO DENTRO DE ASPAS\"\n"
    "80 DATA PRINT,FOR,\"A:B\",123\n"
    "90 READ A$,B$,C$,D\n"
    "100 PR#0:PRINT A$;B$;C$;D\n"
    "110 X=INP(-1):Y=INP(-2):WAIT -1,1,0,0.5\n"
    "120 IF PEEK(62)=1 THEN PRINT \"TIMEOUT\"\n"
    "130 FORI=1TO10:PRINTI;:NEXT\n"
    "140 A$=\"minusculas preservadas\"\n"
    "150 PRINT LEFT$(A$,4);MID$(A$,5,3);RIGHT$(A$,2);STR$(AB!)\n"
    "160 COLUMN 80:PRINT \"TEXTO LARGO\":COLUMN 32\n"
    "170 TSAVE \"BINARIO\",512,256\n"
    "180 LOAD A$\n";

static const char *PROG_LITERAL =
    "10 REM LOAD SAVE PRINT NAO TOKENIZA AQUI\n"
    "20 PRINT \"BARRA \\\\ E BYTE \\x01 CRU\"\n"
    "30 DATA 1,2,\"X:Y\",FIM:PRINT \"DEPOIS DO DATA\"\n"
    "40 SAVE TESTE\n";

static const char *PROG_MIN =
    "0 PRINT \"OLA\"\n"
    "65529 END\n";

int main(int argc, char **argv) {
    int i;
    /* modo utilitario para testar variantes de WAV geradas fora:
     * test_converter --decode fita.wav  (imprime a listagem) */
    if (argc >= 3 && strcmp(argv[1], "--decode") == 0) {
        size_t len;
        unsigned char *data = read_file(argv[2], &len);
        char err[512];
        McBlocks blocks;
        McBuf txt;
        McInfo info;
        blocks.v = NULL; blocks.n = 0; blocks.cap = 0;
        mc_buf_init(&txt);
        if (!data) { printf("nao li %s\n", argv[2]); return 1; }
        if (!mc_wav_to_blocks(data, len, &blocks, err, sizeof(err))) {
            printf("ERRO: %s\n", err);
            return 1;
        }
        printf("BLOCOS %lu\n", (unsigned long)blocks.n);
        for (i = 0; (size_t)i < blocks.n; i++) {
            char desc[256];
            mc_block_describe(&blocks.v[i], desc, sizeof(desc));
            printf("BLOCO %d: %s paridade=%d\n", i + 1, desc,
                   blocks.v[i].parity_errors);
        }
        for (i = 0; (size_t)i < blocks.n; i++) {
            if (mc_block_is_basic(&blocks.v[i])) {
                if (!mc_block_to_txt(&blocks.v[i], &txt, &info, err,
                                     sizeof(err))) {
                    printf("ERRO: %s\n", err);
                    return 1;
                }
                printf("LINHAS %d\n%s", info.lines, txt.data);
                if (info.warnings[0]) printf("AVISOS:\n%s\n", info.warnings);
                break;
            }
        }
        return 0;
    }
    /* test_converter --encode programa.txt NOME prefixo */
    if (argc >= 5 && strcmp(argv[1], "--encode") == 0) {
        size_t len;
        unsigned char *data = read_file(argv[2], &len);
        char err[512], path[1024];
        McBuf cas, wav;
        McInfo info;
        FILE *f;
        mc_buf_init(&cas); mc_buf_init(&wav);
        if (!data) { printf("nao li %s\n", argv[2]); return 1; }
        if (!mc_txt_to_cas((char *)data, argv[3], &cas, &info, err,
                           sizeof(err)) ||
            !mc_cas_to_wav(cas.data, cas.len, 0, &wav, err, sizeof(err))) {
            printf("ERRO: %s\n", err);
            return 1;
        }
        snprintf(path, sizeof(path), "%s.cas", argv[4]);
        f = fopen(path, "wb"); fwrite(cas.data, 1, cas.len, f); fclose(f);
        snprintf(path, sizeof(path), "%s.wav", argv[4]);
        f = fopen(path, "wb"); fwrite(wav.data, 1, wav.len, f); fclose(f);
        printf("%d linhas, %lu bytes, novos: %s\n", info.lines,
               (unsigned long)info.program_bytes, info.new_tokens);
        if (info.warnings[0]) printf("AVISOS:\n%s\n", info.warnings);
        return 0;
    }
    roundtrip("rom-b", PROG_B, "TESTB");
    roundtrip("literal", PROG_LITERAL, "LIT");
    roundtrip("minimo", PROG_MIN, "");
    roundtrip("sem-nome", "10 PRINT 1+2\n20 GOTO 10\n", "");

    /* linhas fora de ordem e minusculas de codigo */
    {
        char err[256];
        McBuf cas; McInfo info;
        mc_buf_init(&cas);
        CHECK(mc_txt_to_cas("20 end\n10 print \"x\"\n", "AB", &cas, &info,
                            err, sizeof(err)), "fora-de-ordem: %s", err);
        CHECK(info.lines == 2, "fora-de-ordem: %d linhas", info.lines);
        mc_buf_free(&cas);
        /* erros claros */
        CHECK(!mc_txt_to_cas("PRINT \"SEM NUMERO\"\n", "AB", &cas, NULL,
                             err, sizeof(err)), "sem numero devia falhar");
        CHECK(!mc_txt_to_cas("10 PRINT \"A\"\n10 PRINT \"B\"\n", "AB", &cas,
                             NULL, err, sizeof(err)), "duplicada devia falhar");
        CHECK(!mc_txt_to_cas("10 PRINT \"OLA\"\n", "NOME LONGO", &cas, NULL,
                             err, sizeof(err)), "nome longo devia falhar");
        mc_buf_free(&cas);
    }

    /* arquivos reais: .bas + .cas + .wav gerados antes (revista INPUT) */
    for (i = 1; i + 2 < argc; i += 3) {
        size_t bas_len, cas_len, wav_len;
        unsigned char *bas = read_file(argv[i], &bas_len);
        unsigned char *cas_ref = read_file(argv[i + 1], &cas_len);
        unsigned char *wav = read_file(argv[i + 2], &wav_len);
        char err[512], name[6];
        McBuf cas, txt;
        McBlocks blocks;
        mc_buf_init(&cas); mc_buf_init(&txt);
        blocks.v = NULL; blocks.n = 0; blocks.cap = 0;
        CHECK(bas && cas_ref && wav, "nao li %s / %s / %s",
              argv[i], argv[i + 1], argv[i + 2]);
        if (!bas || !cas_ref || !wav) goto next;
        memcpy(name, cas_ref, 5); name[5] = 0;
        while (name[0] && name[strlen(name) - 1] == ' ')
            name[strlen(name) - 1] = 0;
        if (!mc_txt_to_cas((char *)bas, name, &cas, NULL, err, sizeof(err))) {
            CHECK(0, "%s: txt->cas: %s", argv[i], err);
            goto next;
        }
        CHECK(cas.len == cas_len && memcmp(cas.data, cas_ref, cas_len) == 0,
              "%s: CAS gerado difere do .cas de referencia (%lu x %lu)",
              argv[i], (unsigned long)cas.len, (unsigned long)cas_len);
        if (!mc_wav_to_blocks(wav, wav_len, &blocks, err, sizeof(err))) {
            CHECK(0, "%s: wav->blocos: %s", argv[i + 2], err);
            goto next;
        }
        CHECK(blocks.n == 1 && blocks.v[0].parity_errors == 0,
              "%s: %lu blocos, %d erros de paridade", argv[i + 2],
              (unsigned long)blocks.n,
              blocks.n ? blocks.v[0].parity_errors : -1);
        if (blocks.n == 1 &&
            mc_block_to_txt(&blocks.v[0], &txt, NULL, err, sizeof(err))) {
            McBuf cas2; mc_buf_init(&cas2);
            CHECK(mc_txt_to_cas((char *)txt.data, name, &cas2, NULL,
                                err, sizeof(err)),
                  "%s: volta txt->cas: %s", argv[i], err);
            CHECK(cas2.len == cas_len &&
                  memcmp(cas2.data, cas_ref, cas_len) == 0,
                  "%s: CAS da volta pelo WAV difere da referencia", argv[i]);
            mc_buf_free(&cas2);
        } else {
            CHECK(0, "%s: bloco->txt: %s", argv[i + 2], err);
        }
    next:
        mc_blocks_free(&blocks);
        mc_buf_free(&cas); mc_buf_free(&txt);
        free(bas); free(cas_ref); free(wav);
    }

    if (failures) {
        printf("%d FALHA(S)\n", failures);
        return 1;
    }
    printf("todos os testes passaram\n");
    return 0;
}
