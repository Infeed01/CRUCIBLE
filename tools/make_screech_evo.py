#!/usr/bin/env python3
"""Screech che si muovono nel tempo (parenti dei preset FX), provati su note lunghe mono.
Uso: python3 tools/make_screech_evo.py  -> presets/screech_evo.txt e /tmp/evo.raw"""
import importlib.util, subprocess, sys, math, random, numpy as np
src = open("tools/make_presets.py").read().split("chosen = list(ANCH)")[0]
mp = {"__file__": "tools/make_presets.py"}; exec(src, mp)
DEF, IDS, cand, HALL, ECHO, CHECK = mp["DEF"], mp["IDS"], mp["cand"], mp["HALL"], mp["ECHO"], mp["CHECK"]
R = random.Random(77); U = R.uniform; P = lambda *a: R.choice(a)
SR = 48000; N = int(16 * 60 / 150 * SR)
SLOW = [("cut", dict(Dest=9)), ("heat", dict(Dest=11)), ("fm", dict(Dest=4)), ("x", dict(Dest=5)), ("y", dict(Dest=6)), ("forge", dict(Dest=13)), ("ratio", dict(Dest=3))]
def evo():
    d = cand("SCREECH")
    d.update(fTypeA=P(6, 7, 8, 9, 10, 10, 2), fPosA=P(0, 0, 1), fMixA=U(.5, 1), forgeFeedback=U(0, .55), unison=P(2, 3, 3, 4), horde=U(.1, .8), detune=U(8, 20), temper=U(0, .5), att=.02, rel=.25, sus=.85, waveA=P(1, 2, 2), fKeyA=.3)
    kinds = R.sample(SLOW, 2)
    if R.random() < .4:    # il primo MOTION resta il gesto veloce dello screech, altrimenti tutto lento
        d.update(m1Dest=0, m1Depth=0)
    for slot, (nm, k) in zip((2, 3), kinds):
        siren = R.random() < .35
        d.update({f"m{slot}Dest": k["Dest"], f"m{slot}Form": 5 if siren else P(2, 3, 4, 4), f"m{slot}Depth": U(.45, 1) * P(1, 1, -1), f"m{slot}Rate": P(4, 5, 5, 6) if siren else P(5, 6, 6, 7),
                  f"m{slot}Accel": U(.5, 2.5) if siren else 0, f"m{slot}Shape": U(0, .6), f"m{slot}Var": U(0, .4), f"m{slot}Loop": 1, f"m{slot}Retrig": 1})
    if R.random() < .45:   # la nota resta, ma respira o cade: poca intonazione
        s = 1 if d["m1Depth"] == 0 else None
        if s: d.update(m1Dest=1, m1Form=P(5, 3), m1Depth=U(.02, .09), m1Rate=P(3, 4, 6), m1Accel=U(0, 2), m1Loop=1)
    d.update(rvOn=1, rvType=P(0, 2, 4, 5, 5), rvMix=U(.22, .4), rvDecay=U(.55, .8), rvDuck=U(.4, .8), rvDuckRel=.15)
    if R.random() < .3: d.update(ECHO)
    if R.random() < .3: d.update(shOn=1, shHz=U(-80, 80), shSpread=1)
    return d
def line(name, ov):
    v = dict(DEF); v.update(ov); return "SCREECH|%s|" % name + " ".join(f"{k}={float(v[k]):.5g}" for k in IDS)
def measure(entries, raw="/tmp/evo.raw"):
    open("/tmp/evo.txt", "w").write("\n".join(line(n, e) for n, e in entries) + "\n")
    out = subprocess.run([CHECK, "/tmp/evo.txt", raw, "long"], capture_output=True, text=True)
    if out.returncode: sys.exit(out.stderr)
    res = [{k: float(x) for k, x in (t.split("=") for t in l.split("|")[2].split())} for l in out.stdout.strip().split("\n")]
    x = np.fromfile(raw, np.float32).reshape(len(entries), N, 2).mean(2)
    edges = np.geomspace(80, 16000, 25); fr = np.fft.rfftfreq(4096, 1 / SR); win = np.hanning(4096)
    for r, m in zip(res, x):
        seg = m[: int(7.8 * 60 / 150 * SR)]          # la prima nota lunga
        S = np.array([np.abs(np.fft.rfft(seg[i:i + 4096] * win)) ** 2 for i in range(0, len(seg) - 4096, 2048)])
        B = np.array([[s[(fr >= a) & (fr < b)].sum() for a, b in zip(edges[:-1], edges[1:])] for s in S]) + 1e-12
        dB = 10 * np.log10(B / B.sum(1, keepdims=True)); dB = np.maximum(dB, -50)
        q = np.array([c.mean(0) for c in np.array_split(dB, 4)])
        r["slow"] = float(np.abs(np.diff(q, axis=0)).mean())                     # quanto cambia il timbro tra un quarto e l'altro della nota
        lev = 10 * np.log10(B.sum(1)); r["hole"] = float(lev.max() - np.percentile(lev[2:], 5))   # buchi di volume durante la nota
        r["sig"] = q.flatten() / 10
    return res
if __name__ == "__main__":
    pool = [("c%d" % i, evo()) for i in range(96)]
    res = measure(pool)
    ok = [(e, r) for e, r in zip(pool, res) if r["valid"] and r["score"] > -0.6 and r["peak"] < 3 and r["hole"] < 14 and r["slow"] > 1.5]
    ok.sort(key=lambda t: -(t[1]["slow"] + 2 * min(0, t[1]["score"])))
    picked = []
    for e, r in ok:
        if len(picked) == 12: break
        if all(np.abs(r["sig"] - o["sig"]).mean() > 0.35 for _, o in picked): picked.append((e, r))
    print("candidati", len(pool), "validi", len(ok), "presi", len(picked))
    names = ["Slow Burn", "Rust Bloom", "Furnace Door", "Bending Rail", "Wire Howl", "Molten Throat", "Steam Knife", "Iron Lung", "Black Flare", "Tension Rod", "Slag Tide", "Arc Drift"]
    final = [(names[i], e[1]) for i, (e, r) in enumerate(picked)]
    for _ in range(2):
        for (n, e), r in zip(final, measure(final)): e["out"] = max(-24.0, min(6.0, e.get("out", 0) + (-20.0 - r["rms"])))
    res = measure(final)
    for (n, e), r in zip(final, res):
        mo = " | ".join("M%d %s>%s %sb" % (s, ["EMO", "Oct", "Rise", "Dive", "Gesture", "Siren"][int(e.get(f"m{s}Form", DEF[f"m{s}Form"]))], int(e.get(f"m{s}Dest", 0)), [.125, .25, .5, 1, 2, 4, 8, 16][int(e.get(f"m{s}Rate", DEF[f"m{s}Rate"]))]) for s in (1, 2, 3) if e.get(f"m{s}Dest", 0))
        print("%-14s score %5.2f rms %5.1f peak %.2f slow %.1f hole %.1f flt %d  %s" % (n, r["score"], r["rms"], r["peak"], r["slow"], r["hole"], e["fTypeA"], mo))
    open("presets/screech_evo.txt", "w").write("\n".join(line(n, e) for n, e in final) + "\n")
