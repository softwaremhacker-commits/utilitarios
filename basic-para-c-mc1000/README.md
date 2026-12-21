# BASIC PARA C — MC 1000

Tradutor de programa BASIC tokenizado para código-fonte C,
rodando no próprio CCE MC-1000 em **16 KB de RAM**. Assembly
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

## Limites (16 KB)

| Item | Limite |
|---|---|
| Programa tradutor | bloco `$0100–$2EFD` (11.774 bytes) |
| BASIC de entrada | **1.024 bytes** tokenizado |
| Fonte C gerado | **2.816 bytes** |
| Variáveis | 16 |
| FOR aninhado | 8 |
| GOSUB (pilha de retorno) | 8 |

Mapa: `$0200–$2EFF` programa, `$2F00–$2FFF` tabela de
variáveis, `$3000–$33FF` BASIC, `$3400–$3EFF` fonte C,
pilha em `$3FF0`. Entrada/saída acima do limite é recusada
com mensagem, sem corromper (no SD o tamanho é conferido
antes de ler; na fita, carregue só BASIC de até 1.024 bytes).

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
