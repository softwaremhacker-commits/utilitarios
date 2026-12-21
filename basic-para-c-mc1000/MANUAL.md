# BASIC PARA C — Manual de uso e instalação

Preparado por Marcelo Coelho Silva

Programa em assembly Z80 para o CCE MC-1000 que traduz um
programa BASIC tokenizado para código-fonte C compilável com
`zcc +mc1000` e a Biblioteca C MC 1000 (`mc1000a.h`). Roda em
**16 KB de RAM**, em modo de jogo, carregado por TLOAD, com
interface gráfica CG6 (menu, fonte 3×5, teclado nativo ou
PS/2 da ROM B).

## Instalação

### Fita (ROM A ou B)

1. No BASIC, digite `TLOAD` e dê PLAY no WAV
   `basic-para-c.wav` (normal) ou `basic-para-c-fast.wav`
   (rápido).
2. O programa entra sozinho no menu.

### Cartão SD (PL48/ROM B)

1. Copie `BASPARAC.BIN` para a raiz do cartão SD (FAT12/16/32,
   até 32 GB, nomes 8.3 — limite do CH376S).
2. No BASIC da ROM B, digite `TLOAD "BASPARAC.BIN"`.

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

ESPAÇO move a seleção, ENTER entra na opção selecionada,
`R` relê o cartão. A tela mostra os tamanhos atuais do BASIC
carregado e do fonte gerado e os limites.

Nomes de arquivo são editáveis (ENTER confirma, DEL apaga):
padrões `PROG.BAS` (entrada SD), `PROG.C` (saída SD) e
`FONTE` (bloco de fita, até 5 caracteres).

### Entrada

- **Fita:** aperte PLAY na fita com o BASIC gravado por
  `SAVE` e depois uma tecla. **Carregue só BASIC de até
  1.024 bytes tokenizado**: a rotina de cassete da ROM não
  devolve o tamanho, então um bloco maior pode passar do
  buffer antes da conferência.
- **SD:** o tamanho do `.BAS` é conferido antes de ler;
  arquivo maior que 1.024 bytes é recusado sem carregar nada.
  O programa precisa estar tokenizado (como o `SAVE` da ROM
  grava, links em qualquer base); texto BASIC puro é recusado
  como inválido.

### Saída

- **SD:** grava o fonte como arquivo `.C` (8.3), pronto para
  compilar no PC.
- **Fita:** grava um bloco com o fonte C (`CAS_SAVE`). No PC/
  emulador, leia o bloco e salve o conteúdo como arquivo
  `.C`. O bloco também serve para gerar WAV do fonte.

## Limites dos 16 KB

| Item | Limite |
|---|---|
| BASIC de entrada | 1.024 bytes tokenizado |
| Fonte C gerado | 2.816 bytes (ajudantes inclusos, ~1.100) |
| Variáveis distintas | 16 |
| FOR aninhado | 8 níveis |
| GOSUB aninhado (retorno) | 8 |
| Temporários por expressão | 8 numéricos, 4 de texto |

Mapa de memória: `$0100–$01FF` página do modo de jogo,
`$0200–$2EFF` programa, `$2F00–$2FFF` tabela de variáveis,
`$3000–$33FF` BASIC de entrada, `$3400–$3EFF` fonte C,
`$3F00–$3FEF` folga, pilha em `$3FF0`. Se o fonte passar de
2.816 bytes a tradução é recusada com mensagem e nada é
gravado: divida o BASIC em partes menores.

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
emulador Z80 com CH376 simulado: lê `.BAS` do SD, traduz,
grava `.C`, compila o fonte gerado com `zcc +mc1000` e a
biblioteca, lê BASIC da fita e captura o bloco de fonte
gravado, recusa entrada grande demais e confere sem
cartão/sem chip. Resultado: **45/45**. Sem teste em hardware
real registrado.
