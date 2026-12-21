# Biblioteca C MC 1000

Biblioteca em C, com nomes em português, para programas do CCE
MC-1000 compilados com o z88dk (`zcc +mc1000`): tabela de saltos
`$C000` e endereços padronizados de leitura (ROM original, MC-1000A
e MC-1000B), vetores avulsos e `INKEY$` das ROMs A/B, ponto
flutuante do BASIC e, na ROM B, cartão SD, comandos de arquivo,
E/S da PL48 (RS-232, PS/2, Centronics), texto COLUMN 80/32 e
inteiros de 32 bits pelo despachante B_EXT.

Preparado por Marcelo Coelho Silva.

- `include/mc1000.h` — base comum
- `include/mc1000a.h` — extensão das ROMs A/B
- `include/mc1000b.h` — ROM B (PL48)
- `mc1000a.lib` / `mc1000b.lib` — bibliotecas prontas para ligar
- `src/` — fontes
- `exemplos/` — programa de exemplo para cada ROM
- `MANUAL.md` — manual de uso e instalação

Compilar (modo de jogo, ROM A):

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -Iinclude \
    -Cz--audio -Cz--fast -o jogo jogo.c -L. -lmc1000a
```

Na ROM B, inclua `mc1000b.h`, ligue com `-lmc1000b` e chame
`mc_b_inicializar()` no início do programa. Veja o MANUAL.md,
inclusive a seção de interrupções.
