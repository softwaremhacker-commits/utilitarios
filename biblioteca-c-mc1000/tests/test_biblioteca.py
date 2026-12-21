#!/usr/bin/env python3
"""Testes da biblioteca C: programas compilados com zcc +mc1000
rodando nas ROMs A e B reais em emulador Z80 (CH376 simulado na B),
carregados como no TLOAD (bloco em $0100, entrada $0200, modo de
jogo). A saida e capturada no PUTCHAR ($C897).

Uso: ~/workspace/projects/mc1000-rom-analise/.venv/bin/python \
     tests/test_biblioteca.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PL48 = os.path.expanduser('~/workspace/projects/pl48-incorporada')
CLEAR2 = os.path.expanduser(
    '~/workspace/projects/mc1000-rom-analise/correcoes/clear2')
os.environ['PL48_IMAGE'] = (
    os.path.expanduser('~/workspace/projects/pl48-incorporada/'
                       'pl48-rom-b.bin'))
sys.path.insert(0, PL48)
sys.path.insert(0, CLEAR2)
from test_inc import SessionSD  # noqa: E402
from test_clear2 import Session  # noqa: E402

Z88DK = os.path.expanduser(
    '~/workspace/projects/freeway-mc1000/tools/z88dk')
ENV = dict(os.environ,
           PATH=Z88DK + '/bin:' + os.environ['PATH'],
           ZCCCFG=Z88DK + '/lib/config')

ok = tot = 0


def check(name, cond, extra=''):
    global ok, tot
    tot += 1
    ok += bool(cond)
    print(('OK  ' if cond else 'FAIL'), name, '' if cond else extra)


def compila(fonte, lib, saida):
    subprocess.run(
        ['zcc', '+mc1000', '-subtype=gaming', '-create-app', '-m',
         '-O3', '-Iinclude', '-o', saida, fonte, '-L.', '-l' + lib],
        cwd=ROOT, env=ENV, check=True, capture_output=True, text=True)
    return open(os.path.join(ROOT, saida), 'rb').read()


def roda(sessao, binario):
    r, out, err = sessao.boot()
    assert r == 0xD88D, (r, out, err)
    for i, b in enumerate(binario):
        sessao.wr(0x0100 + i, b)
    sessao.wr(0x0106, 0)        # modo de jogo
    if hasattr(sessao, 'bank'):
        sessao.bank = 0
    sessao.m.sp = 0x0200
    sessao.m.pc = 0x0200
    r = sessao.run_until([0xD88D], max_ticks=2_000_000_000)
    return r, sessao.outstr(), sessao.err


def rom_a_atual():
    import zipfile
    z = zipfile.ZipFile(os.path.expanduser(
        '~/workspace/your_files/MC1000_ROM_A.zip'))
    # ic17 = $C000-$DFFF (comeca com JP $C063), ic12 = $E000-$FFFF
    return z.read('mc1000.ic17') + z.read('mc1000.ic12')


def contem(out, trechos):
    return all(t in out for t in trechos)


# --- ROM A -----------------------------------------------------------
bin_a = compila('tests/teste_a.c', 'mc1000a', 'build/teste_a')
r, out, err = roda(Session(rom_a_atual()), bin_a)
print(out)
check('teste A volta ao BASIC', r == 0xD88D, f'{r!r} {err!r}')
check('inteiros da ROM', contem(out, ['MUL=600', 'DIV=142', 'RESTO=6',
                                      'DIVESTOURO=-1']))
check('real operacoes', contem(out, ['3.5*2= 7', '3.5/2= 1.75',
                                     '3.5-2= 1.5', '3.5+2= 5.5']))
check('real raiz/potencia', 'RAIZ2= 1.41421' in out
      and '2^3.5= 11.3137' in out, out)
check('real cmp/sinal/int', contem(out, ['CMP=1', 'SINAL=1', 'INT=-4',
                                         'PISO=-4', 'ABS= 3.7']))
check('real divisao por zero barrada',
      contem(out, ['DIVZERO2=6', 'RNDSINAL=1']))
check('grafico A', contem(out, ['VRAM=1', 'FORMA=0', 'FORMA2=1']))
check('bip de tecla', contem(out, ['BIP=0', 'BIP2=1']))

# --- ROM B -----------------------------------------------------------
bin_b = compila('tests/teste_b.c', 'mc1000b', 'build/teste_b')
s = SessionSD(files={})
r, out, err = roda(s, bin_b)
print(out)
check('teste B volta ao BASIC', r == 0xD88D, f'{r!r} {err!r}')
check('deteccao B_EXT', contem(out, ['ROMB=1', 'VERSAO=256', 'CAP=15']))
check('SD escrita/leitura', contem(
    out, ['ABREW=0', 'GRAVA=10', 'FECHA=0', 'SLOTS=0', 'ABRER=0',
          'TAM=10', 'LE=4', 'DADOS=ABCD', 'SEEK=0', 'LE2=10']))
check('SD consulta/enumera', contem(
    out, ['CONSULTA=0', 'QTD=1', 'BYTES=10', 'ENUM=0',
          'NOME=TESTE']))
check('SD copia/renomeia/exclui',
      contem(out, ['COPIA=0', 'RENOMEIA=0', 'EXCLUI=0', 'LIVRES=0']))
check('i32', contem(out, ['I32SOMA=334', 'I32SUB=-134',
                          'I32MUL=2000', 'I32DIV=-14285',
                          'I32RESTO=-5', 'I32CMP=-1', 'I32NEG=12345',
                          'I32ESTOURO=1', 'I32ERRO=6']))
check('COLUMN/cursor', contem(
    out, ['COL80=0', 'CURSOR=0', 'LINHAS=32', 'COLUNAS=64',
          'POSCURSOR=0', 'COLOFF=0']))
check('arquivo no cartao simulado',
      s.ch.files.get('TESTE.TXT') == b'ABCDEFGHIJ',
      repr(s.ch.files))

# --- biblioteca B na ROM A -------------------------------------------
bin_ba = compila('tests/teste_b_na_a.c', 'mc1000b', 'build/teste_b_na_a')
r, out, err = roda(Session(rom_a_atual()), bin_ba)
print(out)
check('B na A nao chama B_EXT', contem(out, ['ROMB=0', 'SD=6', 'FIM']))

print(f'\n{ok}/{tot}')
sys.exit(0 if ok == tot else 1)
