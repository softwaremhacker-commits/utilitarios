#!/usr/bin/env python3
"""Monta o BASIC PARA C (variante em texto): z88dk-z80asm + appmake +mc.

Saidas: basic-para-c-texto.bin (bloco $0100), BASPARCT.BIN (SD, com
cabecalho de 4 bytes p/ TLOAD "BASPARCT.BIN"), .cas/.wav normal
e -fast. Antes de montar, gera src/textos.inc (dicionario) e
src/ajudantes.inc (LZ) a partir de src/textos.txt e
src/ajudantes.txt. Confere que o programa termina antes de
$2B61 (mapa 16 KB da variante texto: variaveis $2B61, BASIC
$2C61 max. 2048, fonte C $3461 max. 2831; com 48 KB detectada
os buffers vao p/ $A000/$4000, tetos 7936/16384).
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
Z88DK = os.environ.get(
    'Z88DK_HOME',
    os.path.expanduser('~/workspace/projects/freeway-mc1000/tools/z88dk'))
BIN = os.path.join(Z88DK, 'bin')


def run(*args):
    subprocess.run(args, cwd=HERE, check=True)


def comprime(dados):
    saida = bytearray()
    i = 0
    while i < len(dados):
        melhor_len = 0
        melhor_off = 0
        for off in range(1, min(256, i) + 1):
            n = 0
            while (i + n < len(dados) and n < 130
                   and dados[i + n] == dados[i + n - off]):
                n += 1
            if n > melhor_len:
                melhor_len, melhor_off = n, off
        if melhor_len >= 4:
            saida.append(128 + melhor_len - 3)
            saida.append(melhor_off - 1)
            i += melhor_len
        else:
            inicio = i
            i += 1
            while i < len(dados) and i - inicio < 127:
                # para se um match bom comeca aqui
                bom = False
                for off in range(1, min(256, i) + 1):
                    n = 0
                    while (i + n < len(dados) and n < 4
                           and dados[i + n] == dados[i + n - off]):
                        n += 1
                    if n >= 4:
                        bom = True
                        break
                if bom:
                    break
                i += 1
            saida.append(i - inicio)
            saida += dados[inicio:i]
    saida.append(0)
    return bytes(saida)


DICIONARIO = ['mc_real_', 'BASIC', 'FONTE', 'NAO ',
              'ERRO', 'FITA', 'linha_', 'goto ', '(&v_', '&t[',
              'numero', 'static ', 'char', 'texto',
              'TRADUZ', ');\n', ']);', ');', '/* ',
              ' */', 'mc_imprimir_texto', 'strcpy', 'return',
              'SEM ', 'NOME', 'ENTER', 'ESCOLHE', 'mc_', '(&', ']);\n', 'mc_real_comparar', 'mc_editar_linha', 'mc_real_de_texto']


def gera_textos():
    linhas = open(os.path.join(HERE, 'src', 'textos.txt'),
                  encoding='latin1').read().split('\n')
    saida = []
    total = codificado = 0
    for linha in linhas:
        if not linha:
            continue
        partes = linha.split('|')
        nome = partes[0]
        if len(partes) > 2 and partes[1] == 'DEFW':
            saida.append(f'{nome}: defw {partes[2]}')
            continue
        texto = '|'.join(partes[1:])
        dados = texto.encode('latin1').decode('unicode_escape') \
            .encode('latin1')
        total += len(dados)
        cod = bytearray()
        i = 0
        while i < len(dados):
            melhor = None
            for idx, entrada in enumerate(DICIONARIO):
                eb = entrada.encode('latin1').decode('unicode_escape') \
                    .encode('latin1')
                if dados[i:i + len(eb)] == eb and \
                        (melhor is None or len(eb) > melhor[1]):
                    melhor = (idx, len(eb))
            if melhor and melhor[1] >= 3:
                cod.append(128 + melhor[0])
                i += melhor[1]
            else:
                cod.append(dados[i])
                i += 1
        codificado += len(cod)
        saida.append(f'{nome}:')
        for k in range(0, len(cod), 16):
            saida.append('        defb '
                         + ','.join(str(b) for b in cod[k:k + 16]))
    saida.append('dicionario:')
    for entrada in DICIONARIO:
        eb = entrada.encode('latin1').decode('unicode_escape') \
            .encode('latin1')
        saida.append('        defb '
                     + ','.join(str(b) for b in eb + b'\0'))
    with open(os.path.join(HERE, 'src', 'textos.inc'), 'w') as f:
        f.write('\n'.join(saida) + '\n')
    print(f'textos {total} -> {codificado} bytes')


def main():
    gera_textos()
    texto = open(os.path.join(HERE, 'src', 'ajudantes.txt'), 'rb').read()
    comp = comprime(texto)
    with open(os.path.join(HERE, 'src', 'ajudantes.inc'), 'w') as f:
        for k in range(0, len(comp), 16):
            f.write('        defb '
                    + ','.join(str(b) for b in comp[k:k + 16]) + '\n')
    print(f'ajudantes {len(texto)} -> {len(comp)} bytes')
    run(os.path.join(BIN, 'z88dk-z80asm'), '-b', '-m',
        '-o=basic-para-c-texto.bin', 'src/basic-para-c.asm')
    data = open(os.path.join(HERE, 'basic-para-c-texto.bin'), 'rb').read()
    fim = 0x0100 + len(data)
    print(f'bloco $0100-${fim - 1:04X} ({len(data)} bytes)')
    if fim > 0x2B61:
        sys.exit(f'ERRO: programa passa de $2B61 (fim ${fim:04X}); '
                 'nao cabe no mapa dos 16 KB')
    # arquivo SD: cabecalho inicio/fim (exclusivo) + bloco
    with open(os.path.join(HERE, 'BASPARCT.BIN'), 'wb') as f:
        f.write(bytes([0x00, 0x01, fim & 0xFF, fim >> 8]))
        f.write(data)
    run(os.path.join(BIN, 'z88dk-appmake'), '+mc', '-b',
        'basic-para-c-texto.bin', '--org', '256', '--blockname', 'BASPARCT',
        '--audio', '-o', 'basic-para-c-texto.cas')
    run(os.path.join(BIN, 'z88dk-appmake'), '+mc', '-b',
        'basic-para-c-texto.bin', '--org', '256', '--blockname', 'BASPARCT',
        '--audio', '--fast', '-o', 'basic-para-c-texto-fast.cas')
    for nome in ('basic-para-c-texto.bin', 'BASPARCT.BIN', 'basic-para-c-texto.cas',
                 'basic-para-c-texto.wav', 'basic-para-c-texto-fast.wav'):
        caminho = os.path.join(HERE, nome)
        if os.path.exists(caminho):
            print(nome, os.path.getsize(caminho))


if __name__ == '__main__':
    main()
