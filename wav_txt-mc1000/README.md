# wav_txt MC1000 — WAV ⇄ BASIC texto

Aplicativo **Windows 32 bits (Win32)** que converte o programa BASIC
gravado em fita do **CCE MC-1000** — o bloco que o comando `LOAD` lê,
com nome **sem aspas** — de **WAV para listagem em TXT** e de volta,
de **TXT para WAV** pronto para carregar com `LOAD`.

Preparado por Marcelo Coelho Silva.

**Baixe o pacote pronto na [Release v0.01](https://github.com/softwaremhacker-commits/utilitarios/releases/tag/v0.01)**
(`wav-txt-mc1000-0.01.zip`, com o executável, o manual em PDF e um
exemplo). Não há instalador nem runtime: descompacte e execute
`mc1000-wav-basic.exe` — roda no Windows de 32 e de 64 bits.

## ROM B e ROM A: a mesma tokenização

A tokenização é a da **ROM MC-1000B**, que é a mesma da **ROM
MC-1000A**: as 96 palavras originais (`$80`–`$DF`), sem alteração,
mais os 8 comandos novos com token próprio (`$E0`–`$E7`): `CIRCLE`,
`BEEP`, `NOBEEP`, `GR6`, `COLOR2`, `HGR2`, `CLEAR2` e `TSAVE`. O
BASIC da B apenas expande o da A (cartão SD, RS-232, teclado PS/2) —
não muda tokens nem o formato de fita. A mesma fita serve nas duas
ROMs, e o conversor avisa quando a listagem usa comandos novos ou
recursos que só a B tem (`PR#3`/`PR#4`/`PR#5`, `SAVE`/`LOAD` de SD
por nome entre aspas ou expressão string, `INP`/`OUT` negativos).

## O que ele faz

**WAV → TXT** — lê a fita (também aceita `.cas`), lista os blocos
encontrados para escolher qual converter e grava a listagem BASIC
em texto, uma linha numerada por linha do programa. A leitura aceita
gravação de verdade: PCM de 8/16/24/32 bits ou float, mono ou
estéreo, qualquer taxa, polaridade invertida, volume baixo,
deslocamento DC, ruído moderado e velocidade da fita fora do
nominal — o limiar entre bit curto e longo é calibrado pelo próprio
tom líder.

**TXT → WAV** — tokeniza as linhas numeradas exatamente como a ROM
(palavra-chave casa mesmo colada; `REM`/`DATA`/`LOAD`/`SAVE` têm o
resto da linha literal) e gera o WAV do `LOAD`, com nome na fita de
1 a 5 caracteres ou em branco (carrega com `LOAD` sem nome),
velocidade normal (a que carrega sempre nas ROMs A e B) ou rápida
(formato das fitas de jogos) e `.cas` opcional ao lado.

Arrastar o arquivo para a janela funciona. O mesmo executável tem
linha de comando, para converter em lote:

```
mc1000-wav-basic.exe --wav-para-txt entrada.wav [saida.txt] [--bloco N]
mc1000-wav-basic.exe --txt-para-wav entrada.txt [saida.wav] [--nome NOME] [--rapido] [--cas]
mc1000-wav-basic.exe --listar-blocos entrada.wav
```

Manual completo em
[`manual/manual-utilizacao-mc1000-wav-basic.md`](manual/manual-utilizacao-mc1000-wav-basic.md)
(e em PDF nos anexos da Release).

## Exemplo

[`exemplo/exemplo.txt`](exemplo/exemplo.txt) é a listagem de
exemplo (usa `GR6`, `COLOR2`, `CIRCLE`, `BEEP` e `NOBEEP`); o
`exemplo.wav`/`exemplo.cas` prontos vão nos anexos da Release.
Monte a fita, rebobine, digite **`LOAD EXEMP`** (sem aspas), dê
Play, espere o `OK` e depois `LIST`/`RUN`. Roda igual nas ROMs A
e B.

## Fontes e testes

- `src/converter.c/.h` — núcleo portátil: tokenizador e
  destokenizador fiéis à ROM, bloco CAS, modulação e demodulação
  do WAV.
- `src/main_win.c` — janela Win32 e linha de comando no mesmo EXE.
- `tests/` — ida e volta byte a byte, variantes de WAV e carga no
  EMU1000 (ROM A e ROM B/PL48).
- `build.sh` — compila o EXE com mingw i686 e roda os testes do
  núcleo. O ícone vai em base64 (`src/app.ico.b64`) e é decodificado
  na compilação.

Testes da versão 0.01: ida e volta TXT → CAS → TXT → CAS e
TXT → WAV → TXT byte a byte idênticas; fitas reais de programas
BASIC decodificadas e reconvertidas byte a byte; variantes de WAV
(polaridade, estéreo, float, 22050/48000 Hz, fita rápida/lenta,
ruído, dois blocos); `LOAD`/`LIST`/`RUN` do exemplo no EMU1000 com
a ROM A e com a ROM B/PL48, com a RAM conferindo com o payload; e
programa gravado com `SAVE` nas duas ROMs decodificado de volta
para a listagem exata.

## Limites

Bloco de máquina (o do `TLOAD`) e matriz (o do `LOAD*`) não viram
listagem — o conversor reconhece e explica. Programa BASIC com
código de máquina depois do fim converte só a parte BASIC e avisa
quantos bytes ficaram de fora. Byte fora do ASCII imprimível faz a
ida e volta como `\xNN` no TXT.
