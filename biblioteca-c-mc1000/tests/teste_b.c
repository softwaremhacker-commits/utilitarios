/* Programa de teste da biblioteca na ROM B. */
#include "mc1000b.h"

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

int main(void)
{
    unsigned long livres, pos, tam;
    unsigned char registro[32];
    char buffer[32];
    int linha, coluna, linhas, colunas, quantidade;

    /* IRQ propria vazia: nao encadear a IRQ de musica da ROM,
     * cujo estado foi sobrescrito pelo programa em modo de jogo */
    __asm__("ld hl,irq_vazia\nld ($0039),hl\nei\njp irq_pronta\n"
            "irq_vazia: ei\nreti\nirq_pronta:\n");
    mc_b_inicializar();
    mc_tela_texto();
    mostra("ROMB=", mc_eh_rom_b());
    mostra("VERSAO=", (int)mc_b_versao());
    mostra("CAP=", mc_b_capacidades());

    mostra("RAIZ=", mc_sd_entrar_diretorio("/"));
    mostra("ABREW=", mc_sd_abrir_escrita(1, "TESTE.TXT"));
    mostra("GRAVA=", mc_sd_gravar(1, "ABCDEFGHIJ", 10));
    mostra("FECHA=", mc_sd_fechar(1));
    mostra("SLOTS=", mc_sd_slots_abertos());
    mostra("ABRER=", mc_sd_abrir_leitura(1, "TESTE.TXT"));
    mostra("POS=", mc_sd_posicao_tamanho(1, &pos, &tam));
    mostra("TAM=", (int)tam);
    mostra("LE=", mc_sd_ler(1, buffer, 4));
    buffer[4] = 0;
    mc_imprimir_texto("DADOS=");
    mc_imprimir_texto(buffer);
    mc_imprimir_texto("\r\n");
    mostra("SEEK=", mc_sd_posicionar(1, 0, &pos));
    mostra("LE2=", mc_sd_ler(1, buffer, 10));
    mostra("FECHA2=", mc_sd_fechar(1));
    mostra("CONSULTA=", mc_sd_consultar("TESTE.TXT", &quantidade));
    mostra("QTD=", quantidade);
    mostra("BYTES=", (int)MC_SD_BYTES);
    mostra("ENUM=", mc_sd_enumerar_primeiro(registro));
    mc_imprimir_texto("NOME=");
    registro[8] = 0;
    mc_imprimir_texto((char *)registro);
    mc_imprimir_texto("\r\n");
    mostra("COPIA=", mc_sd_copiar("TESTE.TXT", "COPIA.TXT"));
    mostra("RENOMEIA=", mc_sd_renomear("COPIA.TXT", "COPIA2.TXT"));
    mostra("EXCLUI=", mc_sd_excluir("COPIA2.TXT"));
    mostra("LIVRES=", mc_sd_bytes_livres(&livres));
    mostra("LIVRESKB=", (int)(livres >> 10));

    mostra("I32SOMA=", (int)(mc_i32_somar(100000L, 234567L) / 1000L));
    mostra("I32SUB=", (int)(mc_i32_subtrair(100000L, 234567L) / 1000L));
    mostra("I32MUL=", (int)(mc_i32_multiplicar(1000L, 2000L) / 1000L));
    mostra("I32DIV=", (int)mc_i32_dividir(-100000L, 7L));
    mostra("I32RESTO=", (int)mc_i32_resto(-100000L, 7L));
    mostra("I32CMP=", mc_i32_comparar(5L, 9L));
    mostra("I32NEG=", (int)mc_i32_negar(-12345L));
    (void)mc_i32_multiplicar(100000L, 30000L);
    mostra("I32ESTOURO=", mc_i32_estouro);
    (void)mc_i32_dividir(1L, 0L);
    mostra("I32ERRO=", mc_i32_erro);

    mostra("COL80=", mc_coluna80());
    mostra("CURSOR=", mc_cursor_ler(&linha, &coluna, &linhas, &colunas));
    mostra("LINHAS=", linhas);
    mostra("COLUNAS=", colunas);
    mostra("POSCURSOR=", mc_cursor_posicionar(2, 5));
    mostra("COLOFF=", mc_coluna_desligar());
    mostra("SERIAL=", mc_serial_estado(&linha));
    mostra("BAUD=", mc_serial_baud(5));
    mc_imprimir_texto("FIM\r\n");
    mc_sair_para_basic();
    return 0;
}
