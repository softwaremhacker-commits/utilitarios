#!/usr/bin/env python3
"""Variantes de WAV de fita: polaridade, volume, DC, estereo, taxa,
velocidade, ruido, float e dois blocos. Usa test_converter --decode.
Uso: python3 tests/test_variants.py /tmp/test_converter fita.wav [fita2.wav]
"""
import math
import random
import struct
import subprocess
import sys
import wave


def read8(path):
    with wave.open(path, "rb") as w:
        assert w.getsampwidth() == 1 and w.getnchannels() == 1
        rate = w.getframerate()
        data = list(w.readframes(w.getnframes()))
    return rate, [(b - 128) / 128.0 for b in data]


def write_wav(path, rate, chans):
    """chans: lista de canais, cada um lista de floats -1..1 (16 bits)."""
    frames = len(chans[0])
    raw = bytearray()
    for i in range(frames):
        for ch in chans:
            v = max(-1.0, min(1.0, ch[i]))
            raw += struct.pack("<h", int(v * 32767))
    with wave.open(path, "wb") as w:
        w.setnchannels(len(chans))
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(bytes(raw))


def write_float(path, rate, samples):
    raw = b"".join(struct.pack("<f", v) for v in samples)
    data_len = len(raw)
    hdr = b"RIFF" + struct.pack("<I", 36 + data_len) + b"WAVEfmt "
    hdr += struct.pack("<IHHIIHH", 16, 3, 1, rate, rate * 4, 4, 32)
    hdr += b"data" + struct.pack("<I", data_len)
    with open(path, "wb") as f:
        f.write(hdr + raw)


def resample(samples, factor):
    """factor > 1 = fita mais lenta (mais amostras)."""
    n = int(len(samples) * factor)
    out = []
    for i in range(n):
        pos = i / factor
        j = int(pos)
        frac = pos - j
        a = samples[min(j, len(samples) - 1)]
        b = samples[min(j + 1, len(samples) - 1)]
        out.append(a + (b - a) * frac)
    return out


def decode(exe, path):
    r = subprocess.run([exe, "--decode", path], capture_output=True,
                       text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr


def main():
    exe, src = sys.argv[1], sys.argv[2]
    src2 = sys.argv[3] if len(sys.argv) > 3 else None
    rate, s = read8(src)
    random.seed(42)
    variants = {}

    variants["invertido"] = (rate, [[-v for v in s]])
    variants["baixo-dc"] = (rate, [[v * 0.15 + 0.35 for v in s]])
    variants["estereo-dir"] = (rate, [[0.0] * len(s), s])
    variants["22050"] = (22050, [resample(s, 0.5)])
    variants["48000"] = (48000, [resample(s, 48000 / rate)])
    variants["lento-1.18"] = (rate, [resample(s, 1.18)])
    variants["rapido-0.85"] = (rate, [resample(s, 0.85)])
    variants["ruido"] = (rate, [[v + random.uniform(-0.08, 0.08) for v in s]])
    variants["sem-silencio-inicial"] = (rate, [s[18000:]])

    failures = 0
    for name, (r, chans) in variants.items():
        path = f"/tmp/variante-{name}.wav"
        write_wav(path, r, chans)
        rc, out = decode(exe, path)
        ok = rc == 0 and "BLOCOS 1" in out and "paridade=0" in out \
            and "LINHAS" in out
        print(f"{'ok  ' if ok else 'FALHOU'} {name}")
        if not ok:
            failures += 1
            print(out[:800])

    path = "/tmp/variante-float.wav"
    write_float(path, rate, s)
    rc, out = decode(exe, path)
    ok = rc == 0 and "BLOCOS 1" in out and "paridade=0" in out
    print(f"{'ok  ' if ok else 'FALHOU'} float32")
    failures += 0 if ok else 1
    if not ok:
        print(out[:800])

    if src2:
        _, s2 = read8(src2)
        path = "/tmp/variante-dois-blocos.wav"
        write_wav(path, rate, [s + [0.0] * 22050 + s2])
        rc, out = decode(exe, path)
        ok = rc == 0 and "BLOCOS 2" in out
        print(f"{'ok  ' if ok else 'FALHOU'} dois-blocos")
        failures += 0 if ok else 1
        if not ok:
            print(out[:800])

    print("FALHAS:", failures)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
