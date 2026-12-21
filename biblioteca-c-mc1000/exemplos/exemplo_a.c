/* Exemplo da biblioteca C na ROM MC-1000A (tambem roda na B).
 * Compilar:
 *   zcc +mc1000 -subtype=gaming -create-app -m -O3 -Iinclude \
 *       -Cz--audio -Cz--fast -o exemplo_a exemplos/exemplo_a.c -L. -lmc1000a
 * Preparado por Marcelo Coelho Silva. */
#include "mc1000a.h"

static void mostra(const char *rotulo, int valor)
{
    mc_imprimir_texto(rotulo);
    mc_imprimir_inteiro((unsigned int)valor);
    mc_imprimir_texto("\r\n");
}

int main(void)
{
    mc_real a, b, c;
    char texto[17];
    unsigned char resto;

    __asm__("di\n"); /* IRQ da ROM nao encadeada */
    mc_tela_texto();
    mc_imprimir_texto("BIBLIOTECA C MC-1000A\r\n");

    mostra("7*6=", (int)mc_multiplicar8(7, 6));
    mostra("100/7=", mc_dividir16_8(100, 7, &resto));
    mostra("resto=", resto);

    mc_real_de_texto(&a, "3.5");
    mc_real_de_inteiro(&b, 2);
    mc_real_multiplicar(&c, &a, &b);
    mc_imprimir_texto("3.5*2=");
    mc_imprimir_texto(mc_real_para_texto(&c, texto));
    mc_imprimir_texto("\r\n");

    mc_real_raiz(&c, &b);
    mc_imprimir_texto("RAIZ(2)=");
    mc_imprimir_texto(mc_real_para_texto(&c, texto));
    mc_imprimir_texto("\r\n");

    mc_bip();
    mc_imprimir_texto("APERTE UMA TECLA\r\n");
    while (mc_varrer_teclado() == 0)
        ;
    mc_imprimir_texto("TECLA=");
    mc_imprimir_inteiro(MC_TECLA0);
    mc_imprimir_texto("\r\nFIM\r\n");
    mc_sair_para_basic();
    return 0;
}
