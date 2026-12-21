#!/bin/sh
# Monta mc1000a.lib e mc1000b.lib a partir das fontes em src/.
# Requer o z88dk com o alvo +mc1000; aponte Z88DK_HOME para a arvore.
# Preparado por Marcelo Coelho Silva.
set -e
cd "$(dirname "$0")"
Z88DK_HOME=${Z88DK_HOME:-$HOME/workspace/projects/freeway-mc1000/tools/z88dk}
export PATH="$Z88DK_HOME/bin:$PATH"
export ZCCCFG="$Z88DK_HOME/lib/config"

mkdir -p build
BASE="sistema teclado_texto fita matematica video_jogo impressora_som real"
for m in $BASE extensao_a rom_b; do
    z88dk-z80asm -o=build/$m.o src/$m.asm
done
zcc +mc1000 -subtype=gaming -Iinclude -c -o build/es_nomes.o src/es_nomes.c

OBJS_A=""
for m in $BASE extensao_a; do OBJS_A="$OBJS_A build/$m.o"; done
z88dk-z80asm -x=mc1000a.lib $OBJS_A
z88dk-z80asm -x=mc1000b.lib $OBJS_A build/rom_b.o build/es_nomes.o

ls -l mc1000a.lib mc1000b.lib
