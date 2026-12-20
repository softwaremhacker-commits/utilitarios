#!/bin/sh
# Compila o aplicativo Windows 32 bits (Win32, sem runtime alem das
# DLLs do sistema) e roda os testes do nucleo.
set -e
cd "$(dirname "$0")"
mkdir -p pacote
# o icone vai em base64 na arvore de texto do repositorio
if [ ! -f src/app.ico ] && [ -f src/app.ico.b64 ]; then
    base64 -d src/app.ico.b64 > src/app.ico
fi

i686-w64-mingw32-windres src/app.rc -O coff -o /tmp/mc1000-wav-basic-res.o
i686-w64-mingw32-gcc -O2 -Wall -Wextra -std=c99 \
    -finput-charset=UTF-8 -fexec-charset=UTF-8 \
    -municode -mwindows \
    -o pacote/mc1000-wav-basic.exe \
    src/main_win.c src/converter.c /tmp/mc1000-wav-basic-res.o \
    -lcomdlg32 -lshell32 -lm -static-libgcc
i686-w64-mingw32-strip pacote/mc1000-wav-basic.exe

gcc -O2 -Wall -Wextra -std=c99 -o /tmp/test_mc1000_wav_basic \
    tests/test_converter.c src/converter.c -lm
/tmp/test_mc1000_wav_basic

file pacote/mc1000-wav-basic.exe
ls -l pacote/mc1000-wav-basic.exe
