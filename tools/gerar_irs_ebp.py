#!/usr/bin/env python3
"""Gera IRs de amplificador EBP (autoria propria, redistribuiveis).

Dois tipos, como os do Convolution Amp/Cab do REAPER:
- capturas curtas de EQ (2048 amostras): cadeia de biquads (prateleiras/peaks)
  excitada por impulso unitario, uma por classe de amplificador;
- cabs longos (0,35 s): ruido filtrado com decaimento exponencial.

Saida: <destino>/<Classe>/*.wav  (uso: gerar_irs_ebp.py <pasta AmpModels>)
Licenca dos arquivos gerados: CC0 1.0.
"""
import math, os, random, struct, sys, wave

SR = 44100

def biquad(kind, f, gain_db, q):
    A = 10 ** (gain_db / 40.0)
    w0 = 2 * math.pi * f / SR
    cw, sw = math.cos(w0), math.sin(w0)
    alpha = sw / (2 * q)
    if kind == "low":
        b = [A * ((A + 1) - (A - 1) * cw + 2 * math.sqrt(A) * alpha),
             2 * A * ((A - 1) - (A + 1) * cw),
             A * ((A + 1) - (A - 1) * cw - 2 * math.sqrt(A) * alpha)]
        a = [(A + 1) + (A - 1) * cw + 2 * math.sqrt(A) * alpha,
             -2 * ((A - 1) + (A + 1) * cw),
             (A + 1) + (A - 1) * cw - 2 * math.sqrt(A) * alpha]
    elif kind == "high":
        b = [A * ((A + 1) + (A - 1) * cw + 2 * math.sqrt(A) * alpha),
             -2 * A * ((A - 1) + (A + 1) * cw),
             A * ((A + 1) + (A - 1) * cw - 2 * math.sqrt(A) * alpha)]
        a = [(A + 1) - (A - 1) * cw + 2 * math.sqrt(A) * alpha,
             2 * ((A - 1) - (A + 1) * cw),
             (A + 1) - (A - 1) * cw - 2 * math.sqrt(A) * alpha]
    else:  # peak
        b = [1 + alpha * A, -2 * cw, 1 - alpha * A]
        a = [1 + alpha / A, -2 * cw, 1 - alpha / A]
    return b, a

def run_chain(chain, n=2048):
    out = []
    states = [[[0.0, 0.0] for _ in chain]]
    x1 = x2 = y1 = y2 = 0.0
    coeffs = [biquad(*c) for c in chain]
    # processa amostra a amostra mantendo estado por estagio via variaveis simples:
    # como a cadeia e pequena, usa buffer de entrada por estagio
    inp = [1.0] + [0.0] * (n - 1)
    for (b, a) in coeffs:
        o = [0.0] * n
        x1 = x2 = y1 = y2 = 0.0
        for i in range(n):
            x = inp[i]
            y = (b[0] * x + b[1] * x1 + b[2] * x2 - a[1] * y1 - a[2] * y2) / a[0]
            o[i] = y
            x2, x1 = x1, x
            y2, y1 = y1, y
        inp = o
    return inp

def write_wav_float(path, samples):
    """WAV IEEE float 32-bit estereo (canais identicos), escrito manualmente."""
    import array as _arr
    os.makedirs(os.path.dirname(path), exist_ok=True)
    data = _arr.array("f", [v for s in samples for v in (s, s)]).tobytes()
    ch, sr, bits = 2, SR, 32
    block = ch * bits // 8
    byte_rate = sr * block
    header = b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVE"
    header += b"fmt " + struct.pack("<IHHIIHH", 16, 3, ch, sr, byte_rate, block, bits)
    header += b"data" + struct.pack("<I", len(data))
    with open(path, "wb") as f:
        f.write(header); f.write(data)

def write_wav(path, samples, dc_gain=None):
    if dc_gain:
        # EQ IRs: escala p/ ganho em DC (graves) ~ dc_gain, WAV float (permite >1.0)
        total = sum(samples)
        g = dc_gain / total if abs(total) > 1e-6 else 1.0
        write_wav_float(path, [v * g for v in samples])
        return
    peak = max(1e-9, max(abs(s) for s in samples))
    g = 0.89 / peak
    with wave.open(path, "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
        frames = b"".join(struct.pack("<hh", int(max(-32767, min(32767, s * g * 32767))),
                                     int(max(-32767, min(32767, s * g * 32767)))) for s in samples)
        w.writeframes(frames)

def cab_noise(fc, tau, seed, n):
    rng = random.Random(seed)
    coeff = 1 - math.exp(-2 * math.pi * fc / SR)
    lp1 = lp2 = 0.0; out = []
    for i in range(n):
        x = rng.uniform(-1, 1)
        lp1 += coeff * (x - lp1); lp2 += coeff * (lp1 - lp2)
        v = lp2 * math.exp(-(i / SR) / tau) * 2.2
        if i == 0: v += 0.35
        out.append(v)
    return out

EQ_CLASSES = {
    "Fender": {
        "EBP Bassman Round": [("low", 100, 3, 0.7), ("peak", 400, -2, 1.0), ("peak", 3000, 2, 1.2), ("high", 5000, -6, 0.7)],
        "EBP Bassman Bright": [("low", 100, 2, 0.7), ("peak", 800, 2, 1.0), ("peak", 3500, 4, 1.2), ("high", 6000, -3, 0.7)],
    },
    "Marshall": {
        "EBP Super Bass Growl": [("low", 80, 2, 0.7), ("peak", 700, 4, 1.1), ("peak", 2500, 2, 1.2), ("high", 4000, -8, 0.7)],
        "EBP Marshall Live": [("low", 90, 1, 0.7), ("peak", 600, 3, 1.0), ("high", 4500, -5, 0.7)],
    },
    "Mesa Boogie": {
        "EBP Mesa Scoop": [("low", 60, 4, 0.7), ("peak", 500, -4, 1.0), ("peak", 2500, 3, 1.2), ("high", 6000, -4, 0.7)],
        "EBP Mesa Modern": [("low", 70, 3, 0.7), ("peak", 400, -3, 1.0), ("peak", 3000, 4, 1.4), ("high", 7000, -2, 0.7)],
    },
    "Vox": {
        "EBP Vox Chime": [("low", 100, 1, 0.7), ("peak", 600, 3, 1.0), ("peak", 4000, 3, 1.3), ("high", 5000, -3, 0.7)],
    },
    "Dumble": {
        "EBP Dumble Smooth": [("low", 90, 2, 0.7), ("peak", 300, 2, 0.9), ("peak", 2500, 1, 1.1), ("high", 4000, -5, 0.7)],
    },
}

def main():
    dest = sys.argv[1] if len(sys.argv) > 1 else "AmpModels"
    total = 0
    for cls, models in EQ_CLASSES.items():
        for name, chain in models.items():
            write_wav(os.path.join(dest, cls, name + ".wav"), run_chain(chain), dc_gain=10.0)
            total += 1
    n = int(0.35 * SR)
    for name, fc, tau, seed in [("EBP Cab 4x10.wav", 950, 0.055, 1234), ("EBP Cab 1x15 Ported.wav", 480, 0.085, 1289)]:
        sam = cab_noise(fc, tau, seed, n)
        energy = math.sqrt(sum(v * v for v in sam)) or 1.0
        write_wav_float(os.path.join(dest, "EBP Cabs", name), [v * 2.0 / energy for v in sam])
    total += 2
    print(f"{total} IRs EBP gerados em {dest}")

if __name__ == "__main__":
    main()
