# BASIC PARA C — MC 1000 (variante em texto)

Tradutor de programa BASIC tokenizado para código-fonte C,
rodando no próprio CCE MC-1000 em **16 KB ou 48 KB (PL48)
de RAM** — a memória é detectada na partida e os limites
se ajustam (a tela mostra `TEXTO - RAM 16KB`/`TEXTO - RAM 48KB PL48` e os
tetos vigentes). Assembly
Z80 puro, modo de jogo, carregado por TLOAD, interface em
**texto puro** (menu numerado e mensagens pela rotina
`PUTCHAR`/`HOME` da ROM, sem fonte 3×5, sem desenho CG6, sem
caixas/cores). É a variante da versão CG6 (pasta acima):
mesmo motor de tradução, mesma entrada/saída fita/SD.

Preparado por Marcelo Coelho Silva

## Uso rápido

- Fita: carregue `basic-para-c-texto.wav` (ou `-fast`) com `TLOAD`.
- Cartão SD (PL48/ROM B): copie `BASPARCT.BIN` para a raiz do
  cartão e digite `TLOAD "BASPARCT.BIN"`.
- Menu: `1` ler BASIC da fita, `2` ler BASIC do SD (`.BAS`),
  `3` traduzir para C, `4` gravar `.C` no SD, `5` gravar fonte
  em fita, `6` sair. Tecla do número escolhe direto, `R` relê
  o cartão. Nos nomes de arquivo, ENTER confirma e DEL apaga.
- Na ROM A (sem PL48) só a fita; as opções de SD avisam e voltam.

## Limites (detectados na partida)

| Item | 16 KB | 48 KB (PL48) |
|---|---|---|
| BASIC de entrada | **2.048 bytes** | **7.936 bytes** |
| Fonte C gerado | **2.831 bytes** | **16.384 bytes** |
| Variáveis | 16 | 16 |
| FOR aninhado | 8 | 8 |
| GOSUB (pilha de retorno) | 8 | 8 |

Programa tradutor: bloco `$0100–$2B60` (10.849 bytes) —
**919 bytes menor** que a versão CG6 (11.768), economia da
interface em texto realocada para os buffers. Mapa 16 KB:
`$0200–$2B60` programa, `$2B61–$2C60` tabela de variáveis,
`$2C61–$3460` BASIC (2.048), `$3461–$3F6F` fonte C (2.831),
folga `$3F70–$3FEF`, pilha em `$3FF0`. Com 48 KB detectada, BASIC vai para
`$A000` e o fonte C para `$4000–$7FFF` (fora da janela de
VRAM `$8000–$9FFF`); programa, tabela e pilha não mudam.
Detecção: sonda de escrita/leitura com restauração do byte
original em `$4000/$7FFF/$A000/$BFEF`, sem destruir memória.
Entrada/saída acima do limite vigente é recusada com
mensagem, sem corromper (no SD o tamanho é conferido antes
de ler; na fita, carregue só BASIC de até o limite da tela).

Em 16 KB a economia não chega aos ~2 KB estimados: a
interface CG6 (fonte, desenho, caixas) somava menos que isso
depois da compressão de textos, e o ganho medido é de
919 bytes — foi todo para a entrada (1.024 → 2.048) e um
pouco para a saída (2.816 → 2.831). Com a PL48/48 KB os
tetos são os mesmos da versão CG6.

O fonte gerado inclui cabeçalho com o comando de compilação:

```sh
zcc +mc1000 -subtype=gaming -create-app -Iinclude \
  -o prog prog.c -L. -lmc1000a
```

usando a Biblioteca C MC 1000 (`mc1000a.h`/`mc1000a.lib`).
Detalhes, cobertura da tradução e o que sai como
`/* NAO TRADUZIDO: ... */` estão no [MANUAL.md](MANUAL.md).

## Arquivos

- `src/basic-para-c.asm` — fonte assembly comentado
- `src/textos.txt`, `src/ajudantes.txt` — textos da interface/
  emissores e ajudantes do fonte gerado (o `build.py` comprime
  os dois para caber nos 16 KB)
- `build.py` — monta com z88dk-z80asm + appmake `+mc`
- `basic-para-c-texto.bin` — bloco `$0100` (entrada `$0200`)
- `BASPARCT.BIN` — arquivo SD com cabeçalho de 4 bytes
- `basic-para-c-texto.cas` / `.wav` / `-fast.wav` — fita
- `preview.png` / `preview.txt` — tela do menu em texto (48 KB)
- `tests/test_basic_para_c.py` — testes em emulador
