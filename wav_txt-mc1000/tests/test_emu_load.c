/* test_emu_load.c -- carrega o WAV gerado no EMU1000 (ROM A ou B/PL48),
 * confere a RAM do programa contra o payload do .cas, da LIST e RUN e
 * procura um texto na tela.
 * Compilar apontando para as fontes do EMU1000 (projeto MC 1000 Life):
 *   gcc -O2 -I CAMINHO/emu1000/src -o /tmp/test_emu_load \
 *     tests/test_emu_load.c CAMINHO/emu1000/src/machine.c \
 *     CAMINHO/emu1000/src/z80.c CAMINHO/emu1000/src/ch376.c -lm
 * Uso: test_emu_load rom-a|rom-b DIR_DA_ROM fita.wav "LOAD NOME" \
 *        programa.cas "TEXTO ESPERADO NO RUN" */
#include "machine.h"
#include <stdlib.h>
#include <string.h>

static Machine m;

static void run_s(double s) { machine_run(&m, (int)(s * MC_CPU_HZ)); }

static void screen_text(char *out, size_t cap) {
    static const char *map =
        "@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_ !\"#$%&'()*+,-./0123456789:;<=>?";
    size_t n = 0;
    int x, y;
    for (y = 0; y < 16 && n + 34 < cap; y++) {
        for (x = 0; x < 32; x++)
            out[n++] = map[m.vram[y * 32 + x] & 0x3F];
        out[n++] = '\n';
    }
    out[n] = 0;
}

static void type_line(const char *s, double espera) {
    for (; *s; s++) {
        machine_type_char(&m, *s, 1);
        run_s(0.07);
        machine_type_char(&m, *s, 0);
        m.key_shift = 0;
        run_s(0.07);
    }
    machine_type_char(&m, '\r', 1);
    run_s(0.07);
    machine_type_char(&m, '\r', 0);
    run_s(espera);
}

int main(int argc, char **argv) {
    char tela[1024];
    FILE *f;
    unsigned char cas[65536];
    size_t cas_len, payload_at, payload_len;
    int is_b;
    if (argc != 7) {
        printf("uso: %s rom-a|rom-b DIR fita.wav \"LOAD NOME\" prog.cas \"TEXTO\"\n",
               argv[0]);
        return 2;
    }
    is_b = strcmp(argv[1], "rom-b") == 0;
    machine_init(&m);
    if (is_b) {
        if (!machine_load_rom_b(&m, argv[2])) {
            printf("nao carregou ROM B de %s\n", argv[2]);
            return 1;
        }
        m.exp_pl48 = 1;
    } else {
        if (!machine_load_rom_a(&m, argv[2])) {
            printf("nao carregou ROM A de %s\n", argv[2]);
            return 1;
        }
        m.exp_pl48 = 0;
    }
    m.exp_em1000 = 0;
    machine_reset(&m);
    run_s(2.5);
    screen_text(tela, sizeof(tela));
    printf("--- boot %s ---\n%s", argv[1], tela);

    if (!machine_tape_insert(&m, argv[3])) {
        printf("nao inseriu fita %s\n", argv[3]);
        return 1;
    }
    printf("fita %.1f s, velocidade do player %.3f\n",
           machine_tape_seconds(&m), m.tape_speed);
    type_line(argv[4], 0.6);
    machine_tape_play(&m);
    run_s(machine_tape_seconds(&m) + 4);
    machine_tape_stop(&m);
    screen_text(tela, sizeof(tela));
    printf("--- depois do LOAD ---\n%s", tela);
    if (!strstr(tela, "OK")) {
        printf("FALHOU: sem OK depois do LOAD\n");
        return 1;
    }

    /* RAM em $03D5 == payload do .cas */
    f = fopen(argv[5], "rb");
    if (!f) { printf("nao li %s\n", argv[5]); return 1; }
    cas_len = fread(cas, 1, sizeof(cas), f);
    fclose(f);
    payload_at = 0;
    while (payload_at < cas_len && cas[payload_at] != 0x0D) payload_at++;
    payload_at += 5;
    payload_len = cas_len - payload_at - 1; /* sem o byte extra */
    if (memcmp(m.ram + 0x03D5, cas + payload_at, payload_len) != 0) {
        size_t i;
        printf("FALHOU: RAM difere do payload do CAS\n");
        for (i = 0; i < payload_len; i++)
            if (m.ram[0x03D5 + i] != cas[payload_at + i]) {
                printf("primeira diferenca em $%04X: RAM %02X, CAS %02X\n",
                       (unsigned)(0x03D5 + i), m.ram[0x03D5 + i],
                       cas[payload_at + i]);
                break;
            }
        return 1;
    }
    printf("RAM confere com o payload (%lu bytes)\n",
           (unsigned long)payload_len);

    type_line("LIST", 2.0);
    screen_text(tela, sizeof(tela));
    printf("--- LIST ---\n%s", tela);

    type_line("RUN", 8.0);
    screen_text(tela, sizeof(tela));
    printf("--- RUN ---\n%s", tela);
    if (!strstr(tela, argv[6])) {
        printf("FALHOU: RUN nao mostrou \"%s\"\n", argv[6]);
        return 1;
    }
    printf("OK %s\n", argv[1]);
    return 0;
}
