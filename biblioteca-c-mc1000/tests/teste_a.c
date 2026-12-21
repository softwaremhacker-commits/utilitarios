/* Programa de teste da biblioteca na ROM A (sem esperar tecla). */
#include "mc1000a.h"

static void mostra(const char *rotulo, int valor)
{
    char buf[8];
    int n = 0, negativo = valor < 0;
    unsigned int v = negativo ? (unsigned int)-valor
                              : (unsigned int)valor;
    mc_imprimir_texto(rotulo);
    if (negativo)
        mc_imprimir_caractere('-');
    do {
        buf[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (n)
        mc_imprimir_caractere((unsigned char)buf[--n]);
    mc_imprimir_texto("\r\n");
}

static void mostra_real(const char *rotulo, const mc_real *valor)
{
    char texto[17];
    mc_imprimir_texto(rotulo);
    mc_imprimir_texto(mc_real_para_texto(valor, texto));
    mc_imprimir_texto("\r\n");
}

int main(void)
{
    mc_real a, b, c;
    unsigned char resto;
    static const unsigned char forma[] = {0, 0xFF, 1, 0xFF, 0xFF};

    __asm__("di\n"); /* IRQ da ROM nao encadeada */
    mc_tela_texto();
    mostra("MUL=", (int)mc_multiplicar8(200, 3));
    mostra("DIV=", mc_dividir16_8(1000, 7, &resto));
    mostra("RESTO=", resto);
    mostra("DIVESTOURO=", mc_dividir16_8(0x1234, 7, &resto));

    mc_real_de_texto(&a, "3.5");
    mc_real_de_inteiro(&b, 2);
    mc_real_multiplicar(&c, &a, &b);
    mostra_real("3.5*2=", &c);
    mc_real_dividir(&c, &a, &b);
    mostra_real("3.5/2=", &c);
    mc_real_subtrair(&c, &a, &b);
    mostra_real("3.5-2=", &c);
    mc_real_somar(&c, &a, &b);
    mostra_real("3.5+2=", &c);
    mc_real_raiz(&c, &b);
    mostra_real("RAIZ2=", &c);
    mc_real_potencia(&c, &b, &a);
    mostra_real("2^3.5=", &c);
    mostra("CMP=", mc_real_comparar(&a, &b));
    mostra("SINAL=", mc_real_sinal(&a));
    mc_real_de_texto(&a, "-3.7");
    mostra("INT=", mc_real_para_inteiro(&a));
    mc_real_parte_inteira(&c, &a);
    mostra_real("PISO=", &c);
    mc_real_absoluto(&c, &a);
    mostra_real("ABS=", &c);
    mostra("DIVZERO=", mc_real_dividir(&c, &b, &c));
    mc_real_de_inteiro(&c, 0);
    mostra("DIVZERO2=", mc_real_dividir(&c, &b, &c));
    mc_real_aleatorio(&c);
    mostra("RNDSINAL=", mc_real_sinal(&c));

    mc_vram_mostrar();
    mc_grafico_limpar();
    MC_MODO_GRAFICO = 3;
    MC_COR = 1;
    MC_DESENHA = 1;
    mc_plotar_ponto(10, 10);
    mc_desenhar_linha(0, 0, 127, 191);
    {
        int i, soma = 0;
        for (i = 0; i < 6144; i++)
            soma += MC_VRAM[i] != 0;
        mostra("VRAM=", soma > 100);
    }
    mc_vram_limpar(0xFF);
    mostra("FORMA=", mc_desenhar_forma_colisao(MC_VRAM, forma));
    mc_vram_limpar(0);
    mostra("FORMA2=", mc_desenhar_forma_colisao(MC_VRAM, forma));
    mc_desenhar_numero(42, 0);
    mc_desenhar_digito(7, MC_VRAM + 100, 0);
    mc_bip_tecla(0);
    mostra("BIP=", MC_BIP_TECLA);
    mc_bip_tecla(1);
    mostra("BIP2=", MC_BIP_TECLA);
    mostra("IMPRESSORA=", mc_impressora_ocupada());
    mc_imprimir_texto("FIM\r\n");
    mc_sair_para_basic();
    return 0;
}
