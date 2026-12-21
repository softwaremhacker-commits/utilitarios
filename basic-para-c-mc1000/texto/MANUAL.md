# BASIC PARA C (texto) — Manual de uso e instalação

Preparado por Marcelo Coelho Silva

Programa em assembly Z80 para o CCE MC-1000 que traduz um
programa BASIC tokenizado para código-fonte C compilável com
`zcc +mc1000` e a Biblioteca C MC 1000 (`mc1000a.h`). Roda em
**16 KB ou 48 KB (PL48) de RAM**: a memória é detectada na
partida e os limites de entrada/saída se ajustam à memória
disponível. Modo de jogo, carregado por TLOAD, interface
em **texto puro**: menu numerado e mensagens pela rotina de
impressão da ROM (`PUTCHAR $C00C`, `HOME $C021`, 32
colunas), sem fonte 3×5, sem desenho CG6, sem caixas/cores;
teclado nativo ou PS/2 da ROM B. É a variante da versão CG6:
mesmo motor de tradução e mesma entrada/saída. A tela mostra
`TEXTO - RAM 16KB` ou `TEXTO - RAM 48KB PL48` e os tetos
vigentes.

## Instalação

### Fita (ROM A ou B)

1. No BASIC, digite `TLOAD` e dê PLAY no WAV
   `basic-para-c-texto.wav` (normal) ou `basic-para-c-texto-fast.wav`
   (rápido).
2. O programa entra sozinho no menu.

### Cartão SD (PL48/ROM B)

1. Copie `BASPARCT.BIN` para a raiz do cartão SD (FAT12/16/32,
   até 32 GB, nomes 8.3 — limite do CH376S).
2. No BASIC da ROM B, digite `TLOAD "BASPARCT.BIN"`.

Sem PL48/cartão o menu avisa (`SEM PL48: SO FITA` /
`SEM SD ERRO`) e as opções de SD não travam: na ROM A use a
fita para entrada e saída.

## Menu

| Tecla | Função |
|---|---|
| `1` | Ler BASIC da fita (bloco de programa `SAVE`) |
| `2` | Ler BASIC do SD (arquivo `.BAS` tokenizado) |
| `3` | Traduzir para C |
| `4` | Gravar fonte `.C` no SD |
| `5` | Gravar fonte em bloco de fita |
| `6` | Sair para o BASIC (reset frio) |

A tecla do número escolhe direto (sem seleção por ESPAÇO/
ENTER); `R` relê o cartão. A tela mostra os tamanhos atuais do BASIC
carregado e do fonte gerado e os limites.

Nomes de arquivo são editáveis (ENTER confirma, DEL apaga):
padrões `PROG.BAS` (entrada SD), `PROG.C` (saída SD) e
`FONTE` (bloco de fita, até 5 caracteres).

### Entrada

- **Fita:** aperte PLAY na fita com o BASIC gravado por
  `SAVE` e depois uma tecla. **Carregue só BASIC de até
  o limite mostrado na tela**: a rotina de cassete da ROM não
  devolve o tamanho, então um bloco maior pode passar do
  buffer antes da conferência.
- **SD:** o tamanho do `.BAS` é conferido antes de ler;
  arquivo maior que o limite vigente é recusado sem carregar.
  O programa precisa estar tokenizado (como o `SAVE` da ROM
  grava, links em qualquer base); texto BASIC puro é recusado
  como inválido.

### Saída

- **SD:** grava o fonte como arquivo `.C` (8.3), pronto para
  compilar no PC.
- **Fita:** grava um bloco com o fonte C (`CAS_SAVE`). No PC/
  emulador, leia o bloco e salve o conteúdo como arquivo
  `.C`. O bloco também serve para gerar WAV do fonte.

## Limites conforme a memória detectada

Na partida o programa sonda a RAM expandida: escreve e relê
dois padrões em `$4000`, `$7FFF`, `$A000` e `$BFEF` (fora da
janela de VRAM `$8000–$9FFF`), sempre restaurando o byte
original — a detecção não destrói conteúdo. Se os quatro
endereços responderem, é máquina de 48 KB (PL48) e os
buffers crescem; senão valem os tetos de 16 KB.

| Item | 16 KB | 48 KB (PL48) |
|---|---|---|
| BASIC de entrada | 2.048 bytes tokenizado | 7.936 bytes |
| Fonte C gerado | 2.831 bytes | 16.384 bytes |
| Variáveis distintas | 16 | 16 |
| FOR aninhado | 8 níveis | 8 níveis |
| GOSUB aninhado (retorno) | 8 | 8 |
| Temporários por expressão | 8 numéricos, 4 de texto | idem |

(Ajudantes do fonte gerado, ~1.100 bytes, contam no teto da
saída.) O programa em texto tem 10.849 bytes, **919 bytes
menor** que o CG6 (11.768): a economia medida da interface
foi toda realocada para os buffers de 16 KB — entrada
1.024 → 2.048 bytes e saída 2.816 → 2.831 bytes. (Os
~3.800 bytes de saída estimados antes exigiriam ~2 KB de
economia; a interface CG6 comprimida somava menos.) Mapa
16 KB: `$0100–$01FF` página do modo de jogo, `$0200–$2B60`
programa, `$2B61–$2C60` tabela de variáveis, `$2C61–$3460`
BASIC de entrada, `$3461–$3F6F` fonte C, `$3F70–$3FEF`
folga, pilha em `$3FF0`. Mapa 48 KB: programa,
tabela e pilha iguais; BASIC em `$A000–$BEFF`, fonte C em
`$4000–$7FFF`. Se o fonte passar do teto vigente a tradução
é recusada com mensagem e nada é gravado: divida o BASIC em
partes menores (ou use a PL48).

## O fonte C gerado

Cabeçalho com crédito e comando de compilação, ajudantes
(macros) e o programa traduzido com um rótulo por linha
(`linha_10:;`, `goto linha_60`). Compile com a Biblioteca C
MC 1000:

```sh
zcc +mc1000 -subtype=gaming -create-app -Iinclude \
  -o prog prog.c -L. -lmc1000a
```

Convenções:

- Número BASIC vira `numero` (= `mc_real`, ponto flutuante da
  ROM) — não é o `float` do C, que não funciona em modo de
  jogo. Variáveis: `v_NOME` (número), `s_NOME` (texto,
  `char[64]`), `a_NOME` (vetor `[64]` ou `[11][32]`).
  Sufixo `%` vira `_i`, `!` vira `_f`.
- `FOR/NEXT` vira `do{...}while(...)` com limite/passo
  avaliados uma vez (o corpo roda pelo menos uma vez, como
  no BASIC).
- `GOSUB/RETURN` usa pilha de retorno (`pret[]`) e rótulos
  `retorno_N`.
- `DATA/READ/RESTORE` viram tabela `dados[]` de textos.
- `PRINT` numérico imprime o número e um espaço; `;` não
  quebra linha, `,` imprime 8 espaços, `TAB(`/`SPC(` espaços,
  `VTAB(` quebras.

## Cobertura da tradução

Traduzidos: atribuição (com/sem `LET`, escalar e vetor),
`PRINT`, `INPUT` (com prompt; em vetor não), `IF/THEN`
(linha ou comandos), `GOTO`, `GOSUB/RETURN`, `ON...GOTO/
GOSUB`, `FOR/NEXT` (com `STEP`), `REM` (vira comentário),
`END/STOP`, `EXIT`, `DATA/READ/RESTORE`, `DIM` (nota: vetor
já declarado `[64]`/`[11][32]`, limites do `DIM` não são
honrados), `POKE`, `HOME/TEXT`, `COLOR`, `PLOT/UNPLOT`,
`BEEP/NOBEEP`, `GR6` (só marca o modo; a tela é do programa).

Expressões: `+ - * / ^`, comparações `= <> < > <= >=`,
`AND/OR/NOT`, unário `-`, concatenação de texto com `+` e
funções `SGN INT ABS SQR RND LOG EXP COS SIN TAN ATN PEEK
LEN VAL ASC STR$ CHR$ LEFT$ RIGHT$ MID$ INKEY$`.

Não traduzidos — saem como comentário com o texto BASIC
original, nunca silenciosamente errados:

```c
/* NAO TRADUZIDO: SOUND  1,2 */
```

É o caso de `SOUND`, `GR/HGR/HGR2/COLOR2/CIRCLE`, `DRAW/
UNDRAW/SET`, `CALL`, `OUT/WAIT`, `DEF/FN`, `USR/FRE/INP/POS`,
`PR#`, `LOAD/SAVE/NEW/TLOAD/TSAVE`, `LIST/CLEAR/CLEAR2/
COLUMN/WIDTH`, `AUTO/EDIT/DEBUG/CONT`, `FAST/SLOW/TEMPO`,
`INVERSE/NORMAL`, comandos de arquivo da ROM B
(`KILL/RENAME/COPY/MOVE`), comparação de textos, `INPUT`/
`READ` em vetor e qualquer comando cuja expressão passe dos
temporários. Revise esses pontos e reescreva à mão usando a
biblioteca (`mc1000a.h`/`mc1000b.h`).

## Testes

`tests/test_basic_para_c.py` roda o programa na ROM B real em
emulador Z80 com CH376 simulado, nos dois cenários de RAM
(48 KB PL48 e 16 KB simulada, com escrita acima de `$4000`
sem efeito fora da VRAM): detecção sem destruir memória,
tetos de entrada/saída de cada cenário (no teto aceita,
acima recusa), lê `.BAS` do SD, traduz, grava `.C`, compila
o fonte gerado com `zcc +mc1000` e a biblioteca, lê BASIC da
fita em 16 KB e captura o bloco de fonte gravado, e confere
sem cartão/sem chip. Resultado: **59/59**. Sem teste em
hardware real registrado.
