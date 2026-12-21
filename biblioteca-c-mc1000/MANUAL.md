# Biblioteca C para o CCE MC-1000 — Manual de uso

Biblioteca em C, com nomes em português, para chamar de um programa
compilado com o z88dk (`zcc +mc1000`) as rotinas das ROMs do MC-1000:
a tabela de saltos `$C000` e os endereços padronizados de leitura
(base comum à ROM original, à MC-1000A e à MC-1000B), os 6 vetores
avulsos e o `INKEY$` das ROMs A/B, o ponto flutuante do BASIC e,
na ROM B, tudo o que o despachante B_EXT expõe da expansão PL48:
cartão SD, comandos de arquivo, E/S da placa (RS-232, PS/2,
Centronics), texto COLUMN 80/32 e inteiros de 32 bits.

Preparado por Marcelo Coelho Silva.

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| `include/mc1000.h` | base comum: tabela `$C000`, endereços de leitura, ponto flutuante |
| `include/mc1000a.h` | extensão A/B: vetores avulsos, `INKEY$`, bip de tecla |
| `include/mc1000b.h` | ROM B: SD, E/S, COLUMN, inteiros de 32 bits |
| `mc1000a.lib` | biblioteca para a ROM A (base + extensão A/B) |
| `mc1000b.lib` | biblioteca para a ROM B (base + extensão A/B + PL48) |
| `src/` | fontes assembly (e os atalhos de E/S em C) |
| `exemplos/` | programa de exemplo para cada ROM |
| `tests/` | programas de teste e o roteiro que os roda nas ROMs reais em emulador |

## Compilar um programa

Modo de jogo (carregado por `TLOAD`, da fita ou do cartão SD), ROM A:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -Iinclude \
    -Cz--audio -Cz--fast -o jogo jogo.c -L. -lmc1000a
```

ROM B: troque `-lmc1000a` por `-lmc1000b` e inclua `mc1000b.h`.
Só entram no binário os módulos da biblioteca que o programa usar.

```c
#include "mc1000a.h"

int main(void)
{
    __asm__("di\n");            /* ver "Interrupções" abaixo */
    mc_tela_texto();
    mc_imprimir_texto("OLA\r\n");
    mc_imprimir_inteiro(42);
    mc_imprimir_texto("\r\n");
    mc_sair_para_basic();       /* não retorna */
    return 0;
}
```

## Interrupções (leia antes)

Em modo de jogo o programa ocupa `$0100` em diante, inclusive a
página do sistema e a área do BASIC. O CRT do z88dk encadeia a IRQ
de música da ROM, cujo estado (vozes em `$0139` em diante) foi
sobrescrito pelo programa: deixar essa IRQ rodando corrompe a
execução. Duas saídas, como nos exemplos:

- ROM A: `__asm__("di\n");` no início do `main` (a biblioteca não
  precisa de IRQ; as operações de ponto flutuante desligam e
  religam as interrupções sozinhas, preservando o estado).
- ROM B: instalar uma IRQ própria vazia e manter `ei`, porque o
  driver do SD e a E/S da placa trabalham melhor com interrupções
  ligadas:

```c
__asm__("ld hl,irq_vazia\nld ($0039),hl\nei\njp irq_pronta\n"
        "irq_vazia: ei\nreti\nirq_pronta:\n");
```

## Base comum (`mc1000.h`)

Chama só a tabela de saltos `$C000` — os mesmos 33 vetores, nos
mesmos endereços, na ROM original, na A e na B. Programa que usa só
esta base roda nas três ROMs.

- Sistema: `mc_reiniciar` e `mc_sair_para_basic` (**não retornam**;
  na A/B o `EXIT` preserva o programa e, na B, fecha os arquivos do
  SD), `mc_esperar`.
- Teclado e texto: `mc_tecla` (espera apertar e soltar),
  `mc_tecla_sem_espera`, `mc_varrer_teclado` (modo de jogo: até 4
  teclas cruas em `MC_TECLA0`–`MC_TECLA3`), `mc_imprimir_caractere`,
  `mc_imprimir_texto`, `mc_editar_linha`, `mc_tela_texto`.
- Fita: `mc_fita_ler_nome`, `mc_fita_gravar`, `mc_fita_carregar`,
  `mc_fita_executar` (`TLOAD`, **não retorna**).
- Matemática inteira da ROM: `mc_multiplicar8`, `mc_dividir16_8`
  (devolve −1 em estouro).
- Vídeo e modo de jogo (pressupõem a VRAM visível à CPU):
  `mc_vram_limpar`, `mc_vram_preencher`, `mc_desenhar_5linhas`,
  `mc_tela_placar`, `mc_desenhar_numero`, `mc_desenhar_placar`,
  `mc_desenhar_digito`, `mc_desenhar_numero2`, `mc_desenhar_forma`,
  `mc_desenhar_forma_colisao`, `mc_topico_jogo` (com CTRL-H em modo
  de jogo **não retorna**), `mc_tela_recordes` (**não retorna**),
  `mc_registrar_recorde`.
- Impressora e som: `mc_impressora_enviar` (na A/B, timeout de
  ~1,4 s devolve 1), `mc_impressora_ocupada`, `mc_bip`.

Endereços padronizados de leitura vêm como defines e ponteiros
`volatile`: `MC_TECLA0`–`MC_TECLA3`, `MC_PLACAR_A/B`, `MC_COLISAO`,
`MC_MODO`, `MC_ALEATORIO`, `MC_COR`, `MC_MODO_GRAFICO`, `MC_DESENHA`,
`MC_BIP_TECLA` (`PEEK(244)`), `MC_SD_CONTADOR`/`MC_SD_ERRO`/
`MC_SD_BYTES` (contadores do SD), `MC_VRAM` (`$8000`) e `MC_PEEK(n)`
para qualquer outro endereço documentado.

## Ponto flutuante do BASIC (`mc_real`)

`mc_real` é o formato da ROM (MBF32, 4 bytes, o mesmo das variáveis
do BASIC) — não é o `float` do C. As operações chamam as rotinas
internas da ROM (mesmos endereços nas três ROMs) e devolvem 0 se
ok, 6 se argumento inválido: divisão por zero e raiz/log de
negativo são barrados antes da chamada. Estouro de faixa continua
sendo erro do BASIC (`?SE`): a rotina salta para o tratador de
erros e não retorna.

```c
mc_real a, b, c;
char texto[17];
mc_real_de_texto(&a, "3.5");
mc_real_de_inteiro(&b, 2);
mc_real_multiplicar(&c, &a, &b);
mc_imprimir_texto(mc_real_para_texto(&c, texto));   /* " 7" */
```

Funções: `mc_real_de_inteiro`, `mc_real_para_inteiro` (piso),
`mc_real_somar`, `mc_real_subtrair`, `mc_real_multiplicar`,
`mc_real_dividir`, `mc_real_comparar`, `mc_real_sinal`,
`mc_real_absoluto`, `mc_real_parte_inteira`, `mc_real_raiz`,
`mc_real_potencia`, `mc_real_exp`, `mc_real_log`, `mc_real_seno`,
`mc_real_cosseno`, `mc_real_tangente`, `mc_real_arcotangente`,
`mc_real_aleatorio`, `mc_real_semear_aleatorio`, `mc_real_de_texto`,
`mc_real_para_texto`. O destino pode ser um dos operandos.

Em modo de jogo, a área do BASIC (`$0300`–`$03D4`, onde moram o
FAC e o buffer de impressão) é código do programa: a biblioteca
salva essa área, instala o modelo da ROM, opera e restaura — o
programa não precisa se preocupar. O mesmo vale para
`mc_imprimir_inteiro`.

## Extensão A/B (`mc1000a.h`)

Os 6 vetores avulsos, nos mesmos endereços na A e na B. Programa
que usa qualquer função deste cabeçalho **não roda na ROM
original**:

- `mc_plotar_ponto(x, y)` e `mc_desenhar_linha(x1, y1, x2, y2)`,
  conforme `MC_MODO_GRAFICO` (0 TEXT, 1 GR, 2 HGR, 3 GR6), `MC_COR`
  e `MC_DESENHA` (1 desenha, 0 apaga). Sem recorte de limites.
  O modo gráfico da tela (portas de vídeo) é do programa: ajuste
  `MC_MODO_GRAFICO` para o modo em que a tela já está.
- `mc_grafico_limpar`, `mc_vram_mostrar`, `mc_vram_esconder`.
- `mc_imprimir_inteiro` — decimal **sem sinal** (0 a 65535), sem
  quebra de linha.
- `mc_tecla_agora` — equivalente ao `INKEY$`, sem bloquear, em
  modo BASIC; em modo de jogo use `mc_varrer_teclado`.
- `mc_bip_tecla(ligado)` — só o bip de tecla, como `BEEP`/`NOBEEP`;
  não afeta o `CHR$(7)`.

## ROM B (`mc1000b.h`)

Tudo da base e da extensão A/B, mais o despachante B_EXT (`$C14E`).
Toda chamada confere antes a assinatura do B_EXT: rodando na ROM A
ou na original, as funções devolvem 6 sem chamar nada, e
`mc_eh_rom_b()` devolve 0.

**Chame `mc_b_inicializar()` uma vez no início do programa**, antes
de qualquer outra função deste cabeçalho: ela zera o estado da
PL48 (SD, E/S, texto) que o programa em modo de jogo sobrescreve
ao carregar em `$0100`. Não chame com arquivos abertos pelo BASIC —
o estado deles é esquecido.

Convenções: retorno é o status no padrão do SD — 0 ok, 1 sem
cartão/chip, 2 não encontrado, 3 sem arquivo/modo errado, 5 já
existe, 6 argumento inválido/em uso, 7 erro genérico/timeout,
8 diretório/caminho. Nunca param o programa. Slot 1 = `PR#3`,
slot 2 = `PR#4`, com o mesmo estado do BASIC: arquivo aberto aqui
conta em `FRE(2)` e fecha no `EXIT`, e vice-versa. Nomes são 8.3
(minúsculas normalizam). As funções de SD usam uma moldura de até
360 bytes na pilha do chamador: deixe pelo menos 512 bytes livres
de pilha. Como o driver usa buffers em `$0280`–`$03D4` (código do
programa em modo de jogo), a biblioteca salva e restaura essa área
a cada chamada, preservando o estado da mailbox entre chamadas.

- Detecção: `mc_eh_rom_b`, `mc_b_versao`, `mc_b_capacidades`.
- Arquivos sequenciais: `mc_sd_abrir_leitura`, `mc_sd_abrir_escrita`
  (cria/trunca), `mc_sd_ler`/`mc_sd_gravar` (devolvem os bytes
  transferidos ou o status negativo), `mc_sd_fechar`,
  `mc_sd_fechar_todos`, `mc_sd_posicionar`, `mc_sd_posicao_tamanho`,
  `mc_sd_enumerar_primeiro`/`mc_sd_enumerar_proximo` (registro FAT
  cru de 32 bytes), `mc_sd_apagar`, `mc_sd_criar_diretorio`,
  `mc_sd_entrar_diretorio` (trocar fecha os dois arquivos),
  `mc_sd_bytes_livres` (exato, sem o arredondamento do `FRE(3)`),
  `mc_sd_contar_diretorio`, `mc_sd_contar_cartao`,
  `mc_sd_slots_abertos` (0 = seguro retirar o cartão),
  `mc_sd_modos_slots`.
- Comandos de arquivo (como `KILL`/`RENAME`/`COPY`/`MOVE`/LIST
  string, aceitam caminho `"/DIR/NOME"`; destino existente nunca é
  sobrescrito): `mc_sd_excluir`, `mc_sd_renomear`, `mc_sd_copiar`,
  `mc_sd_mover`, `mc_sd_consultar` (padrão com `*`/`?` ou nome
  exato, sem imprimir; contadores em `MC_SD_CONTADOR`,
  `MC_SD_ERRO` e `MC_SD_BYTES`).
- E/S da placa: `mc_es` genérica (funções 0–21 da mailbox, ou
  `$FF`) e os atalhos nomeados `mc_centronics_*`, `mc_serial_*`
  (baud 0=300 … 5=9600 … 9=115200) e `mc_ps2_*` (layout 0 US,
  1 ABNT2; editor liga o `INPUT` pelo teclado PS/2).
- Texto: `mc_coluna80`, `mc_coluna32`, `mc_coluna_desligar`,
  `mc_cursor_ler`, `mc_cursor_posicionar`.
- Inteiros de 32 bits da ROM: `mc_i32_somar`, `mc_i32_subtrair`,
  `mc_i32_multiplicar`, `mc_i32_dividir` (trunca para zero),
  `mc_i32_resto` (sinal do dividendo), `mc_i32_comparar`,
  `mc_i32_negar`. Estouro com sinal liga `mc_i32_estouro`
  (resultado módulo 2³²); divisão por zero devolve 0 e liga
  `mc_i32_erro`. Não são reentrantes (buffers internos).

## Reconstruir as bibliotecas

```sh
Z88DK_HOME=/caminho/do/z88dk sh build.sh
```

## Testes

`tests/test_biblioteca.py` compila três programas de teste e os
roda nas ROMs A e B reais em emulador Z80 (CH376 simulado na B),
carregados como no `TLOAD`: 17 verificações cobrindo inteiros da
ROM, ponto flutuante, gráfico, bip, detecção do B_EXT, SD
(escrita/leitura/seek/consulta/enumeração/cópia/renomear/excluir),
inteiros de 32 bits, COLUMN/cursor, E/S serial e a biblioteca B
rodando na ROM A sem chamar o B_EXT.
