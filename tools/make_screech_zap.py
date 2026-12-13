#!/usr/bin/env python3
"""Screech con inviluppo di pitch (forma Zap): salita veloce sulla nota e poi lenta discesa, orientati sulle misure di uno screech pulito di riferimento.
Uso: python3 tools/make_screech_zap.py riferimento_44k_mono.wav inizio fine"""
import sys, subprocess, random, numpy as np
from scipy.io import wavfile
REF, T0, T1 = sys.argv[1], float(sys.argv[2]), float(sys.argv[3]); sys.argv = sys.argv[:1]
sys.path.insert(0, "tools"); import make_screech_evo as ev
DEF, IDS, CHECK, line = ev.DEF, ev.IDS, ev.CHECK, ev.line
for k in ("ratioA", "ratioD", "amtD"): assert k in IDS, k
R = random.Random(23); U = R.uniform; P = lambda *a: R.choice(a)
SR = 48000; N = int(16 * 60 / 150 * SR); EDGES = np.geomspace(344, 16000, 12)
def prof(m, sr, n=4096):
    S = np.mean([np.abs(np.fft.rfft(m[i:i + n] * np.hanning(n))) ** 2 for i in range(0, len(m) - n, n // 4)], 0); f = np.fft.rfftfreq(n, 1 / sr)
    b = np.array([S[(f >= a) & (f < c)].sum() for a, c in zip(EDGES[:-1], EDGES[1:])]) + 1e-12; return 10 * np.log10(b / b.sum())
sr, x = wavfile.read(REF); TARGET = prof(x[int(T0 * sr):int(T1 * sr)] / 32768.0, sr)
def zap(kind):
    d = dict(waveA=P(0, 0, 2), xA=U(0, .5), yA=U(0, .4), ratioA=4, levelA=.85, levelB=U(0, .3), ratioB=P(.5, 1, 2), fmBA=U(.3, 1.6), fbA=U(.15, .8), ratioD=P(.5, 1, 3), amtD=U(0, .6),
             forgeType=P(0, 1, 4, 7), forgeSend=U(.2, .6), forgeDrive=U(1.5, 2.6), forgeLevel=U(.1, .45), forgeToA=U(0, .5), forgeFeedback=U(0, .4),
             fTypeA=P(3, 3, 4, 10, 0), fPosA=P(0, 2), fCutA=U(900, 2200), fKeyA=P(0, .5, 1), fResA=U(.3, .8), fMixA=U(.5, 1), driveType=P(0, 2, 3, 6), drive=U(1, 2.4), driveMix=U(.4, .9), heat=U(.4, .8),
             unison=P(1, 2, 3), detune=U(5, 15), width=U(.5, .9), att=.005, dec=.4, sus=.85, rel=.15,
             m3Dest=P(4, 9, 11), m3Form=2, m3Depth=U(.2, .6), m3Rate=P(5, 6), m3Loop=0,
             rvOn=1, rvType=P(0, 4, 5), rvMix=U(.2, .35), rvDecay=U(.55, .8), rvDuck=U(.3, .7), rvDuckRel=.15)
    if kind == "up":      # sale veloce sulla nota (circa 12-19 semitoni in mezzo battito), poi scende piano
        d.update(waveA=P(0, 0, 0, 2), ratioB=P(2, 4, 8), ratioD=P(2, 4, 6), levelB=U(0, .2), fTypeA=P(3, 4, 4), fPosA=2, fCutA=U(1100, 2000), fKeyA=0, fResA=U(.2, .6), fMixA=1, fbA=U(.5, 1), drive=U(.6, 2))
        d.update(m1Dest=1, m1Form=7, m1Depth=-U(.5, .8), m1Rate=P(2, 3, 3), m1Loop=0, m1Retrig=1, m1Var=0, m2Dest=1, m2Form=3, m2Depth=U(.06, .14), m2Rate=P(5, 6), m2Loop=0, m2Var=0)
    elif kind == "down":  # cade sulla nota dall'alto, armoniche piene
        d.update(waveA=P(1, 2), ratioA=2, m1Dest=1, m1Form=7, m1Depth=U(.4, .9), m1Rate=P(3, 4), m1Loop=0, m1Retrig=1, m1Var=0, m2Dest=1, m2Form=5, m2Depth=U(.01, .03), m2Rate=P(2, 3), m2Accel=U(0, 1.5))
    else:                 # colpi ripetuti: l'inviluppo riparte a tempo
        d.update(m1Dest=1, m1Form=7, m1Depth=U(.4, .8) * P(1, -1), m1Rate=P(3, 4), m1Loop=1, m1Retrig=1, m1Var=U(0, .3), m2Dest=P(9, 4), m2Form=7, m2Depth=U(.3, .7), m2Rate=P(3, 4), m2Loop=1)
    return d
def measure(entries, raw="/tmp/zap.raw"):
    open("/tmp/zap.txt", "w").write("\n".join(line(n, e) for n, e in entries) + "\n")
    out = subprocess.run([CHECK, "/tmp/zap.txt", raw, "zap"], capture_output=True, text=True)
    if out.returncode: sys.exit(out.stderr)
    res = [{k: float(v) for k, v in (t.split("=") for t in l.split("|")[2].split())} for l in out.stdout.strip().split("\n")]
    X = np.fromfile(raw, np.float32).reshape(len(entries), N, 2).mean(2); f = np.fft.rfftfreq(4096, 1 / SR)
    for r, m in zip(res, X):
        seg = m[int(.35 * SR): int(1.5 * SR)]; r["prof"] = prof(seg, SR); r["dist"] = float(np.sqrt(((r["prof"] - TARGET) ** 2).mean()))
        pk = [f[np.argmax(np.abs(np.fft.rfft(m[i:i + 4096] * np.hanning(4096)))[20:700]) + 20] for i in (int(.02 * SR), int(.6 * SR), int(1.4 * SR))]
        r["sweep"] = float(12 * np.log2(pk[1] / pk[0])); r["drift"] = float(12 * np.log2(pk[2] / pk[1])); r["top"] = pk[1]
        e = np.array([np.sqrt((seg[i:i + 2048] ** 2).mean()) for i in range(0, len(seg) - 2048, 2048)]); r["hole"] = float(20 * np.log10(e.max() / (np.percentile(e, 5) + 1e-9)))
    return res
if __name__ == "__main__":
    print("riferimento %.1f-%.1f s, dB per banda da 344 Hz:" % (T0, T1), np.round(TARGET, 1))
    final = []; names = {"up": ["Clean Scream", "Whistle Blade", "Needle Rise", "Kettle Shriek", "Glass Throat"], "down": ["Falling Saw", "Drop Wire"], "loop": ["Zap Chain"]}
    for kind, n in (("up", 5), ("down", 2), ("loop", 1)):
        pool = [("c%d" % i, zap(kind)) for i in range(110 if kind == "up" else 24)]; res = measure(pool)
        ok = sorted([(e, r) for e, r in zip(pool, res) if r["peak"] < 3 and r["rms"] > -45 and r["hole"] < 12], key=lambda t: t[1]["dist"])
        got = []
        for e, r in ok:
            if len(got) == n: break
            if all(np.abs(r["prof"] - o["prof"]).mean() > 1.0 for _, o in got): got.append((e, r))
        print(kind, "candidati", len(pool), "validi", len(ok), "distanza migliore %.1f dB, mediana %.1f dB" % (ok[0][1]["dist"], np.median([r["dist"] for _, r in ok])))
        final += [(names[kind][i], e[1]) for i, (e, r) in enumerate(got)]
    for _ in range(2):
        for (n, e), r in zip(final, measure(final)): e["out"] = max(-24.0, min(6.0, e.get("out", 0) + (-20.0 - r["rms"])))
    for (n, e), r in zip(final, measure(final)):
        print("%-14s dist %4.1f dB  rms %.1f peak %.2f  salita %+5.1f st, poi %+4.1f st, picco tenuto %4.0f Hz  valid %d" % (n, r["dist"], r["rms"], r["peak"], r["sweep"], r["drift"], r["top"], r["valid"]))
    open("presets/screech_zap.txt", "w").write("\n".join(line(n, e) for n, e in final) + "\n")
