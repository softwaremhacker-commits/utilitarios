/* A biblioteca B rodando na ROM A: deteccao falha e nada e chamado. */
#include "mc1000b.h"

int main(void)
{
    __asm__("di\n"); /* IRQ da ROM nao encadeada */
    mc_tela_texto();
    mc_imprimir_texto("ROMB=");
    mc_imprimir_caractere((unsigned char)('0' + mc_eh_rom_b()));
    mc_imprimir_texto("\r\nSD=");
    mc_imprimir_caractere((unsigned char)(
        '0' + mc_sd_abrir_leitura(1, "TESTE.TXT")));
    mc_imprimir_texto("\r\nFIM\r\n");
    mc_sair_para_basic();
    return 0;
}
