/* Biblioteca C do MC-1000 - atalhos nomeados da E/S da PL48.
 * Cada um chama mc_es com a funcao da mailbox indicada.
 * Preparado por Marcelo Coelho Silva. */
#include "mc1000b.h"

int mc_centronics_iniciar(void) { return mc_es(1, 0, 0, 0, 0); }
int mc_centronics_estado(int *estado)
{
    return mc_es(2, 0, 0, estado, 0);
}
int mc_centronics_enviar(unsigned char byte)
{
    return mc_es(3, byte, 0, 0, 0);
}
int mc_serial_baud(int nivel) { return mc_es(4, nivel, 0, 0, 0); }
int mc_serial_enviar(unsigned char byte)
{
    return mc_es(5, byte, 0, 0, 0);
}
int mc_serial_receber(int *byte) { return mc_es(6, 0, 0, byte, 0); }
int mc_serial_receber_espera(int decimos, int *byte)
{
    return mc_es(7, decimos, 0, byte, 0);
}
int mc_serial_estado(int *estado)
{
    return mc_es(8, 0, 0, estado, 0);
}
int mc_ps2_estado(int *estado) { return mc_es(9, 0, 0, estado, 0); }
int mc_ps2_tecla(int *tecla) { return mc_es(10, 0, 0, tecla, 0); }
int mc_ps2_tecla_espera(int decimos, int *tecla)
{
    return mc_es(11, decimos, 0, tecla, 0);
}
int mc_ps2_limpar(void) { return mc_es(12, 0, 0, 0, 0); }
int mc_es_iniciar(void) { return mc_es(13, 0, 0, 0, 0); }
int mc_centronics_controle(int controle)
{
    return mc_es(14, controle, 0, 0, 0);
}
int mc_ps2_enviar(unsigned char byte)
{
    return mc_es(15, byte, 0, 0, 0);
}
int mc_ps2_iniciar(int *resposta)
{
    return mc_es(16, 0, 0, resposta, 0);
}
int mc_ps2_resposta(int *resposta)
{
    return mc_es(17, 0, 0, resposta, 0);
}
int mc_ps2_layout(int abnt2) { return mc_es(18, abnt2, 0, 0, 0); }
int mc_ps2_editor(int ligado) { return mc_es(19, ligado, 0, 0, 0); }
int mc_serial_divisor(int divisor)
{
    return mc_es(20, divisor, 0, 0, 0);
}
int mc_serial_iniciar(void) { return mc_es(21, 0, 0, 0, 0); }
