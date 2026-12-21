#!/usr/bin/env python3
"""Testes do BASIC PARA C: ROM B real em emulador Z80 + CH376
simulado, programa como no TLOAD (bloco $0100, entrada $0200,
modo de jogo). Teclas no breakpoint KEY ($C31B), codigos crus
ENTER=$5B ESPACO=$5C DEL=$5D. O BASIC de exemplo e tokenizado
pela propria ROM (tokenize do harness) com links base $03D5,
como um SAVE de verdade.

Uso: ~/workspace/projects/mc1000-rom-analise/.venv/bin/python \
     tests/test_basic_para_c.py
"""
import os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PL48 = os.path.expanduser('~/workspace/projects/pl48-incorporada')
os.environ.setdefault(
    'PL48_IMAGE', os.path.join(PL48, 'pl48-rom-b.bin'))
sys.path.insert(0, PL48)
from test_inc import SessionSD  # noqa: E402

BIN = open(os.path.join(ROOT, 'basic-para-c.bin'), 'rb').read()
SYM = {}
for line in open(os.path.join(ROOT, 'basic-para-c.map')):
    m = re.match(r'(\w+)\s+= \$([0-9A-Fa-f]+)', line)
    if m:
        SYM[m.group(1)] = int(m.group(2), 16)

ok = tot = 0
ENTER, SPACE, DEL = 0x5B, 0x5C, 0x5D


def check(name, cond, extra=''):
    global ok, tot
    tot += 1
    ok += bool(cond)
    print(('OK  ' if cond else 'FAIL'), name, '' if cond else extra)


def bas_bytes(s, linhas):
    """Programa tokenizado com links base $03D5 (como SAVE)."""
    out = bytearray()
    addr = 0x03D5
    for num, texto in linhas:
        tok = s.tokenize(texto)
        link = addr + 4 + len(tok) + 1
        out += link.to_bytes(2, 'little')
        out += num.to_bytes(2, 'little')
        out += tok + b'\x00'
        addr = link
    out += b'\x00\x00'
    return bytes(out)


EXEMPLO = [
    (10, 'REM EXEMPLO'),
    (20, 'A=0:N$="MC"'),
    (30, 'FOR I=1 TO 3'),
    (40, 'A=A+I*2'),
    (50, 'NEXT I'),
    (60, 'IF A>5 THEN PRINT "A=";A'),
    (70, 'GOSUB 100'),
    (80, 'PRINT N$;LEN(N$),SQR(16)'),
    (90, 'END'),
    (100, 'PRINT "SUB";INT(3.7),LEFT$("ABC",2)'),
    (110, 'SOUND 1,2'),
    (120, 'RETURN'),
]


def load(s):
    for i, b in enumerate(BIN):
        s.wr(0x0100 + i, b)
    s.wr(0x0106, 0)
    s.keys = []
    s.m.sp = 0x0200
    s.m.pc = 0x0200
    s.bank = 0
    r = s.run_until([SYM['menu_key']])
    assert r == SYM['menu_key'], (hex(r) if isinstance(r, int) else r)
    return s


def run_keys(s, keys):
    s.keys = list(keys)
    while True:
        s.m.clear_breakpoint(SYM['menu_key'])
        s.m.step_over_breakpoint()
        r = s.run_until([SYM['menu_key']], max_ticks=400_000_000)
        assert r == SYM['menu_key'], (
            hex(r) if isinstance(r, int) else r, 'pc=%04x' % s.m.pc)
        if not s.keys:
            return s


def fresh(files=None, **kw):
    s = SessionSD(files=files, **kw)
    r, out, err = s.boot()
    assert r == 0xD88D, (r, out, err)
    return s


def var16(s, name):
    a = SYM[name]
    return s.rd(a) | s.rd(a + 1) << 8


def render_preview(s, path):
    from PIL import Image
    vram = s.mem(0x8000, 6144)
    pal = [(0, 192, 0), (255, 255, 0), (0, 0, 255), (255, 0, 0)]
    img = Image.new('RGB', (128, 192))
    px = img.load()
    for y in range(192):
        for x in range(128):
            byte = vram[y * 32 + x // 4]
            px[x, y] = pal[(byte >> (6 - 2 * (x % 4))) & 3]
    img = img.resize((512, 768), Image.NEAREST)
    img.save(path)


def main():
    # --- SD: ler .BAS, traduzir, gravar .C ---
    s = fresh()
    bas = bas_bytes(s, EXEMPLO)
    s.ch.files['PROG.BAS'] = bas
    load(s)
    check('menu: cartao pronto', s.rd(SYM['card_ok']) == 1)
    render_preview(s, os.path.join(ROOT, 'preview.png'))
    vram = s.mem(0x8000, 6144)
    check('menu CG6 desenhado', len(set(vram)) >= 3)
    # 2 ler SD (ENTER confirma nome), tecla msg; 3 traduzir, tecla;
    # 4 gravar SD (ENTER nome), tecla
    run_keys(s, [ord('2'), ENTER, SPACE,
                 ord('3'), SPACE,
                 ord('4'), ENTER, SPACE])
    check('SD: BASIC lido', s.rd(SYM['tem_basic']) == 1
          and var16(s, 'basic_len') == len(bas),
          (s.rd(SYM['tem_basic']), var16(s, 'basic_len'), len(bas)))
    check('SD: fonte gerado', s.rd(SYM['tem_c']) == 1
          and 0 < var16(s, 'out_len') <= 2816, var16(s, 'out_len'))
    fonte = bytes(s.ch.files.get('PROG.C', b'')).decode('latin1')
    check('SD: PROG.C gravado no cartao', len(fonte) > 500,
          list(s.ch.files))
    for trecho in ['Preparado por Marcelo Coelho Silva',
                   'zcc +mc1000', '#include "mc1000a.h"',
                   'linha_10:;', 'REM',
                   'static numero v_A;', 'static char s_N[64];',
                   'mc_real_somar', 'do{', '}while(con(&v_I',
                   'if(ver(', 'pret[rtop++]=0',
                   'goto linha_100', 'retorno_0:;',
                   'switch(pret[--rtop])', 'case 0:goto retorno_0;',
                   'mc_real_raiz', 'strlen(', 'strcpy(s_N',
                   'mc_real_parte_inteira', 'esq(sb[',
                   'NAO TRADUZIDO: SOUND', 'goto fim;']:
        check('fonte contem %r' % trecho, trecho in fonte,
              fonte[-400:])
    check('fonte sem token cru', '\x97' not in fonte)

    # compila o fonte gerado com a biblioteca
    bib = os.path.expanduser('~/workspace/projects/biblioteca-c-mc1000')
    z88 = os.path.expanduser(
        '~/workspace/projects/freeway-mc1000/tools/z88dk')
    with tempfile.TemporaryDirectory() as td:
        with open(os.path.join(td, 'prog.c'), 'w') as f:
            f.write(fonte)
        env = dict(os.environ, Z88DK_HOME=z88,
                   PATH=z88 + '/bin:' + os.environ['PATH'],
                   ZCCCFG=z88 + '/lib/config')
        r = subprocess.run(
            ['zcc', '+mc1000', '-subtype=gaming', '-create-app', '-m',
             '-O3', '-I' + bib + '/include', '-Cz--audio', '-Cz--fast',
             '-o', 'prog', 'prog.c', '-L' + bib, '-lmc1000a'],
            cwd=td, env=env, capture_output=True, text=True)
        check('fonte gerado compila com zcc +mc1000',
              r.returncode == 0 and os.path.exists(
                  os.path.join(td, 'prog')),
              r.stdout[-500:] + r.stderr[-500:])

    # --- cobertura extra: DATA/READ/INPUT/ON/POKE/PLOT/MID$/INKEY$ ---
    s = fresh()
    bas2 = bas_bytes(s, [(10, 'DATA 3,OLA'), (20, 'READ A,B$'),
                         (30, 'INPUT "N?";C'),
                         (40, 'ON C GOTO 60,70'),
                         (50, 'POKE 1000,1:PLOT 1,2:HOME'),
                         (60, 'PRINT B$;A+C:END'),
                         (70, 'PRINT CHR$(65);MID$("ABC",2,1);INKEY$')])
    s.ch.files['PROG.BAS'] = bas2
    load(s)
    run_keys(s, [ord('2'), ENTER, SPACE, ord('3'), SPACE,
                 ord('4'), ENTER, SPACE])
    fonte2 = bytes(s.ch.files.get('PROG.C', b'')).decode('latin1')
    for trecho in ['dados[]={"3","OLA",0}', 'goto linha_60',
                   'MC_PEEK(dei(', 'mc_plotar_ponto(dei(',
                   'mei_(sb[0]', 'mc_tecla_agora()']:
        check('extra contem %r' % trecho, trecho in fonte2,
              fonte2[-300:])
    with tempfile.TemporaryDirectory() as td:
        with open(os.path.join(td, 'prog.c'), 'w') as f:
            f.write(fonte2)
        r = subprocess.run(
            ['zcc', '+mc1000', '-subtype=gaming', '-create-app', '-m',
             '-O3', '-I' + bib + '/include',
             '-o', 'prog', 'prog.c', '-L' + bib, '-lmc1000a'],
            cwd=td, env=env, capture_output=True, text=True)
        check('extra compila com zcc +mc1000', r.returncode == 0,
              r.stdout[-300:] + r.stderr[-300:])

    # --- entrada grande demais recusada ---
    s = fresh(files={'PROG.BAS': b'\x00' * 2000})
    load(s)
    run_keys(s, [ord('2'), ENTER, SPACE])
    check('grande: recusado sem carregar',
          s.rd(SYM['tem_basic']) == 0)

    # --- sem cartao / sem chip: nao trava ---
    s = fresh(files={}, card=False)
    load(s)
    check('sem cartao: card_ok=0', s.rd(SYM['card_ok']) == 0)
    run_keys(s, [ord('2'), SPACE])
    check('sem cartao: opcao SD avisa e volta',
          s.rd(SYM['tem_basic']) == 0)
    s = fresh(files={}, present=False)
    load(s)
    check('sem chip: chip_ok=0', s.rd(SYM['chip_ok']) == 0)
    run_keys(s, [ord('4'), SPACE])
    check('sem chip: gravar SD avisa e volta',
          s.rd(SYM['tem_c']) == 0)

    # --- fita: ler BASIC e gravar fonte (captura CAS_SAVE) ---
    s = fresh(files={}, present=False)
    bas = bas_bytes(s, [(10, 'PRINT "OLA"'), (20, 'END')])
    s.tape = [('PROG', bas, True)]
    load(s)
    # captura do bloco gravado: breakpoint em CAS_SAVE $C4B7
    gravado = {}

    def run_fita(keys):
        s.keys = list(keys)
        s.m.clear_breakpoint(SYM['menu_key'])
        s.m.step_over_breakpoint()
        # run_until do harness trata fita; CAS_SAVE interno $C4B7
        s.m.set_breakpoint(0xC4B7)
        for _ in range(200):
            r = s.run_until([SYM['menu_key'], 0xC4B7],
                            max_ticks=100_000_000)
            if r == SYM['menu_key']:
                if not s.keys and gravado:
                    return
                s.m.clear_breakpoint(SYM['menu_key'])
                s.m.step_over_breakpoint()
                continue
            assert r == 0xC4B7, r
            ini = s.r16(0x00FB)
            fim = s.r16(0x00FD)
            gravado['nome'] = s.mem(0x018D, 6)
            gravado['dados'] = s.mem(ini, fim - ini)
            # retorna como gravado: A=1 carry=0
            sp = s.m.sp
            s.m.pc = s.r16(sp)
            s.m.sp = (sp + 2) & 0xFFFF
            s.m.a = 1
            s.m.f &= ~1
            s.m.clear_breakpoint(0xC4B7)
        raise AssertionError('fita nao voltou ao menu')

    run_fita([ord('1'), SPACE, SPACE,      # ler fita + msg
              ord('3'), SPACE,             # traduzir + msg
              ord('5'), ENTER, SPACE, SPACE])  # gravar fita
    check('fita: BASIC lido', s.rd(SYM['tem_basic']) == 1
          and var16(s, 'basic_len') == len(bas),
          (s.rd(SYM['tem_basic']), var16(s, 'basic_len')))
    dados = gravado.get('dados', b'').decode('latin1')
    check('fita: bloco com fonte C capturado',
          'linha_10:;' in dados and 'mc_imprimir_texto("OLA")' in dados,
          dados[-300:])
    check('fita: nome do bloco FONTE',
          gravado.get('nome', b'').startswith(b'FONTE'),
          gravado.get('nome'))

    print(f'\n{ok}/{tot} testes passaram')
    return 0 if ok == tot else 1


if __name__ == '__main__':
    sys.exit(main())
