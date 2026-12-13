#!/usr/bin/env python3
"""Screech tenuti e densi, orientati sulle misure di una traccia di riferimento (non una copia: solo il profilo dello spettro e la velocita del movimento).
Uso: python3 tools/make_screech_ref.py riferimento_44k_mono.wav"""
import sys, subprocess, random, numpy as np
from scipy.io import wavfile
REF = sys.argv[1]; sys.argv = sys.argv[:1]
sys.path.insert(0, "tools"); import make_screech_evo as ev
DEF, IDS, cand, CHECK, line = ev.DEF, ev.IDS, ev.cand, ev.CHECK, ev.line
R = random.Random(161); U = R.uniform; P = lambda *a: R.choice(a)
SR = 48000; N = int(16 * 60 / 150 * SR); EDGES = np.geomspace(344, 16000, 12)
def prof(m, sr, n=8192):
    S = np.mean([np.abs(np.fft.rfft(m[i:i + n] * np.hanning(n))) ** 2 for i in range(0, len(m) - n, n // 2)], 0); f = np.fft.rfftfreq(n, 1 / sr)
    b = np.array([S[(f >= a) & (f < c)].sum() for a, c in zip(EDGES[:-1], EDGES[1:])]) + 1e-12; return 10 * np.log10(b / b.sum())
sr, x = wavfile.read(REF); x = x / 32768.0
TARGET = np.mean([prof(x[int(a * sr):int(b * sr)], sr) for a, b in [(59.0, 59.9), (60.6, 61.4), (72.4, 74.4)]], 0)
def kru():
    d = cand("SCREECH")
    d.update(waveA=P(1, 2, 2), waveB=P(0, 2), ratioB=P(2, 3, 4, 4, 4), fmBA=U(1.2, 2.6), ratioC=P(.5, 1, 3, 7), amtC=U(.2, 1), fbA=U(.1, .6), forgeFeedback=U(0, .5), forgeSend=U(.4, .8), forgeDrive=U(2, 3),
             fTypeA=P(10, 10, 3, 8, 6), fPosA=P(0, 1, 1), fCutA=U(600, 1500), fResA=U(.5, .9), fMixA=U(.35, .75), fKeyA=0, driveType=P(1, 2, 2, 4, 6, 8), drive=U(1.8, 3), driveMix=U(.6, 1), heat=U(.65, .95),
             unison=P(3, 4, 5), detune=U(14, 30), horde=U(.3, 1), width=U(.7, 1), bite=U(0, .4), temper=U(0, .4), att=.02, sus=.9, rel=.25,
             m1Dest=1, m1Form=2, m1Depth=U(.012, .035), m1Rate=P(6, 7), m1Loop=0, m1Retrig=1, m1Var=0)                   # la nota sale piano (mezzo semitono circa)
    d.update(m2Dest=P(9, 4, 5, 6, 3), m2Form=P(4, 5, 5, 0), m2Depth=U(.35, .9), m2Rate=P(3, 4, 4), m2Var=U(0, .5), m2Shape=U(0, .6), m2Accel=0, m2Loop=1)   # respiro del timbro ogni 1-2 battiti
    d.update(m3Dest=P(11, 13, 4, 9), m3Form=P(2, 2, 4), m3Depth=U(.4, 1), m3Rate=P(6, 7), m3Loop=1, m3Accel=0)                # crescita lunga
    d.update(rvOn=1, rvType=P(0, 2, 4, 5), rvMix=U(.2, .35), rvDecay=U(.55, .8), rvDuck=U(.3, .7), rvDuckRel=.15, ecOn=0, sqOn=P(0, 1), sqAmt=U(.3, .6))
    return d
def measure(entries, raw="/tmp/ref.raw"):
    open("/tmp/ref.txt", "w").write("\n".join(line(n, e) for n, e in entries) + "\n")
    out = subprocess.run([CHECK, "/tmp/ref.txt", raw, "longf"], capture_output=True, text=True)
    if out.returncode: sys.exit(out.stderr)
    res = [{k: float(v) for k, v in (t.split("=") for t in l.split("|")[2].split())} for l in out.stdout.strip().split("\n")]
    X = np.fromfile(raw, np.float32).reshape(len(entries), N, 2).mean(2)
    for r, m in zip(res, X):
        seg = m[int(.3 * SR): int(7.8 * .4 * SR)]; r["prof"] = prof(seg, SR); r["dist"] = float(np.sqrt(((r["prof"] - TARGET) ** 2).mean()))
        q = np.array([prof(c, SR, 4096) for c in np.array_split(seg, 4)]); r["slow"] = float(np.abs(np.diff(np.maximum(q, -40), axis=0)).mean())
        e = np.array([np.sqrt((seg[i:i + 2048] ** 2).mean()) for i in range(0, len(seg) - 2048, 2048)]); r["hole"] = float(20 * np.log10(e.max() / (np.percentile(e, 5) + 1e-9)))
    return res
if __name__ == "__main__":
    print("profilo di riferimento (dB per banda da 344 Hz):", np.round(TARGET, 1))
    pool = [("c%d" % i, kru()) for i in range(120)]; res = measure(pool)
    print("distanza dal riferimento: mediana %.1f dB, migliore %.1f dB" % (np.median([r["dist"] for r in res]), min(r["dist"] for r in res)))
    ok = sorted([(e, r) for e, r in zip(pool, res) if r["valid"] and r["peak"] < 3 and r["hole"] < 12 and r["slow"] > .8], key=lambda t: t[1]["dist"])
    picked = []
    for e, r in ok:
        if len(picked) == 8: break
        if all(np.abs(r["prof"] - o["prof"]).mean() > 1.0 or abs(e[1]["fTypeA"] - pe[1]["fTypeA"]) + abs(e[1]["driveType"] - pe[1]["driveType"]) > 0 for pe, o in picked): picked.append((e, r))
    names = ["Shriek Hold", "Tritone Wire", "Blade Choir", "Cold Scream", "Rising Bile", "Nerve Drill", "Hollow Howl", "Last Breath"]
    final = [(names[i], e[1]) for i, (e, r) in enumerate(picked)]
    for _ in range(2):
        for (n, e), r in zip(final, measure(final)): e["out"] = max(-24.0, min(6.0, e.get("out", 0) + (-20.0 - r["rms"])))
    for (n, e), r in zip(final, measure(final)):
        print("%-13s dist %.1f dB  rms %.1f peak %.2f slow %.1f hole %.1f  flt %d drive %d uni %d ratioB %g" % (n, r["dist"], r["rms"], r["peak"], r["slow"], r["hole"], e["fTypeA"], e["driveType"], e["unison"], e["ratioB"]))
    open("presets/screech_ref.txt", "w").write("\n".join(line(n, e) for n, e in final) + "\n")
    # per confronto: quanto distano gli screech "che si muovono" di prima
    old = [(l.split("|")[1], {k: float(v) for k, v in (t.split("=") for t in l.split("|")[2].split())}) for l in open("presets/screech_evo.txt").read().strip().split("\n")]
    print("screech di prima, distanza media dal riferimento: %.1f dB" % np.mean([r["dist"] for r in measure(old, "/tmp/ref_old.raw")]))
    measure(final)
