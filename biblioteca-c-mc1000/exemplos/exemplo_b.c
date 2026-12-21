/* Exemplo da biblioteca C na ROM MC-1000B (PL48 + SD).
 * Compilar:
 *   zcc +mc1000 -subtype=gaming -create-app -m -O3 -Iinclude \
 *       -Cz--audio -Cz--fast -o exemplo_b exemplos/exemplo_b.c -L. -lmc1000b
 * Preparado por Marcelo Coelho Silva. */
#include "mc1000b.h"
#include <string.h>

static void mostra(const char *rotulo, int valor)
{
    mc_imprimir_texto(rotulo);
    mc_imprimir_inteiro((unsigned int)valor);
    mc_imprimir_texto("\r\n");
}

int main(void)
{
    unsigned long livres, arquivos;
    char buffer[32];
    int lidos;

    /* IRQ propria vazia: nao encadear a IRQ de musica da ROM,
     * cujo estado foi sobrescrito pelo programa em modo de jogo */
    __asm__("ld hl,irq_vazia\nld ($0039),hl\nei\njp irq_pronta\n"
            "irq_vazia: ei\nreti\nirq_pronta:\n");
    mc_b_inicializar();
    mc_tela_texto();
    mc_imprimir_texto("BIBLIOTECA C MC-1000B\r\n");
    mostra("ROM B=", mc_eh_rom_b());
    mostra("B_EXT=", (int)mc_b_versao());
    mostra("CAPACIDADES=", mc_b_capacidades());

    mostra("ABRIR ESCRITA=",
           mc_sd_abrir_escrita(1, "EXEMPLO.TXT"));
    mostra("GRAVAR=",
           mc_sd_gravar(1, "OLA DO MC-1000\r\n", 16));
    mostra("FECHAR=", mc_sd_fechar(1));

    mostra("ABRIR LEITURA=",
           mc_sd_abrir_leitura(1, "EXEMPLO.TXT"));
    lidos = mc_sd_ler(1, buffer, sizeof(buffer) - 1);
    mostra("LER=", lidos);
    if (lidos > 0) {
        buffer[lidos] = 0;
        mc_imprimir_texto(buffer);
    }
    mostra("FECHAR=", mc_sd_fechar(1));
    mostra("SLOTS ABERTOS=", mc_sd_slots_abertos());

    if (mc_sd_bytes_livres(&livres) == 0) {
        mc_imprimir_texto("LIVRES MB=");
        mc_imprimir_inteiro((unsigned int)(livres >> 20));
        mc_imprimir_texto("\r\n");
    }
    if (mc_sd_contar_diretorio(&arquivos) == 0)
        mostra("ARQUIVOS=", (int)arquivos);

    mc_imprimir_texto("I32 100000*30000=");
    /* resultado nao cabe em 16 bits: confere estouro e resto */
    (void)mc_i32_multiplicar(100000L, 30000L);
    mostra("ESTOURO=", mc_i32_estouro);
    mostra("I32 100000/7=", (int)mc_i32_dividir(100000L, 7L));
    mostra("I32 RESTO=", (int)mc_i32_resto(100000L, 7L));

    mc_imprimir_texto("FIM\r\n");
    mc_sair_para_basic();
    return 0;
}
