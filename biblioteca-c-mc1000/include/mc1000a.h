/* mc1000a.h - Biblioteca C do CCE MC-1000: extensao das ROMs A e B.
 *
 * Inclui a base comum (mc1000.h) e os 6 vetores avulsos de salto, nos
 * mesmos enderecos na MC-1000A e na MC-1000B, mais o INKEY$ e o bip
 * de tecla. Programa que usa qualquer funcao deste cabecalho NAO roda
 * na ROM original. Ligue com mc1000a.lib (ROM A) ou mc1000b.lib (ROM B,
 * que inclui esta extensao e a da PL48/SD).
 *
 * Preparado por Marcelo Coelho Silva.
 */
#ifndef MC1000A_H
#define MC1000A_H

#include "mc1000.h"

/* $CCB7 PLOT_POINT: plota/apaga um ponto conforme MC_MODO_GRAFICO,
 * MC_COR e MC_DESENHA. Sem recorte de limites: coordenadas fora da
 * tela escrevem fora da area grafica. */
void mc_plotar_ponto(unsigned char x, unsigned char y);
/* $D48F LINE_DRAW: reta de (x1,y1) a (x2,y2), conforme
 * MC_MODO_GRAFICO, MC_COR e MC_DESENHA. */
void mc_desenhar_linha(unsigned char x1, unsigned char y1,
                       unsigned char x2, unsigned char y2);
/* $D4D9 GFX_CLEAR: limpa os 6 KiB da VRAM. */
void mc_grafico_limpar(void);
/* $DB39 VRAM_SHOW: torna a VRAM visivel a CPU. */
void mc_vram_mostrar(void);
/* $F8A4 VRAM_HIDE: oculta a VRAM da CPU (volta a RAM). */
void mc_vram_esconder(void);
/* $FCFD PRINT_INT: imprime inteiro decimal SEM SINAL (0 a 65535),
 * sem quebra de linha. Destroi o FAC do BASIC. */
void mc_imprimir_inteiro(unsigned int valor) __z88dk_fastcall;

/* Equivalente ao INKEY$ do BASIC, sem bloquear: codigo da tecla se
 * houver tecla pressionada, 0 se nao. Vale em modo BASIC
 * (MC_MODO = $FF); em modo de jogo use mc_varrer_teclado. */
unsigned char mc_tecla_agora(void);

/* Liga (1) ou desliga (0) so o bip de tecla, como BEEP/NOBEEP do
 * BASIC. Nao afeta o CHR$(7). Estado em MC_BIP_TECLA. */
void mc_bip_tecla(int ligado) __z88dk_fastcall;

#endif /* MC1000A_H */
