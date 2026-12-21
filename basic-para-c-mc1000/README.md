# BASIC PARA C — MC 1000

Tradutor de programa BASIC tokenizado para código-fonte C,
rodando no próprio CCE MC-1000 em **16 KB ou 48 KB (PL48)
de RAM** — a memória é detectada na partida e os limites
se ajustam (a tela mostra `RAM 16KB`/`RAM 48KB PL48` e os
tetos vigentes). Assembly
Z80 puro, modo de jogo, carregado por TLOAD, interface gráfica
CG6 no mesmo estilo do Format SD.

Preparado por Marcelo Coelho Silva

## Uso rápido

- Fita: carregue `basic-para-c.wav` (ou `-fast`) com `TLOAD`.
- Cartão SD (PL48/ROM B): copie `BASPARAC.BIN` para a raiz do
  cartão e digite `TLOAD "BASPARAC.BIN"`.
- Menu: `1` ler BASIC da fita, `2` ler BASIC do SD (`.BAS`),
  `3` traduzir para C, `4` gravar `.C` no SD, `5` gravar fonte
  em fita, `6` sair. ESPAÇO move, ENTER entra, `R` relê o cartão.
- Na ROM A (sem PL48) só a fita; as opções de SD avisam e voltam.

## Limites (detectados na partida)

| Item | 16 KB | 48 KB (PL48) |
|---|---|---|
| BASIC de entrada | **1.024 bytes** | **7.936 bytes** |
| Fonte C gerado | **2.816 bytes** | **16.384 bytes** |
| Variáveis | 16 | 16 |
| FOR aninhado | 8 | 8 |
| GOSUB (pilha de retorno) | 8 | 8 |

Programa tradutor: bloco `$0100–$2EF7` (11.768 bytes).
Mapa 16 KB: `$0200–$2EFF` programa, `$2F00–$2FFF` tabela de
variáveis, `$3000–$33FF` BASIC, `$3400–$3EFF` fonte C,
pilha em `$3FF0`. Com 48 KB detectada, BASIC vai para
`$A000` e o fonte C para `$4000–$7FFF` (fora da janela de
VRAM `$8000–$9FFF`); programa, tabela e pilha não mudam.
Detecção: sonda de escrita/leitura com restauração do byte
original em `$4000/$7FFF/$A000/$BFEF`, sem destruir memória.
Entrada/saída acima do limite vigente é recusada com
mensagem, sem corromper (no SD o tamanho é conferido antes
de ler; na fita, carregue só BASIC de até o limite da tela).

Há também a **variante com interface em texto** em
[`texto/`](texto/README.md): sem CG6, o programa é 919 bytes
menor e, em 16 KB, os tetos sobem para 2.048/2.831 bytes;
em 48 KB os tetos são os mesmos desta versão.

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
- `basic-para-c.bin` — bloco `$0100` (entrada `$0200`)
- `BASPARAC.BIN` — arquivo SD com cabeçalho de 4 bytes
- `basic-para-c.cas` / `.wav` / `-fast.wav` — fita
- `preview.png` — tela do menu (CG6)
- `tests/test_basic_para_c.py` — testes em emulador
