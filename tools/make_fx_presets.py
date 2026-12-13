#!/usr/bin/env python3
"""6 preset in piu che mostrano gli effetti poco usati (CHOP, KICK LOCK, RESONATOR, SQUASH, SHIFT, WIDE, MOTION sugli effetti).
Partono da preset gia approvati, misurano validita e volume con preset_check e li aggiungono a presets/factory.txt."""
import subprocess, math
src = open("tools/make_presets.py").read().split("chosen = list(ANCH)")[0]
mp = {"__file__": "tools/make_presets.py"}; exec(src, mp); DEF, IDS = mp["DEF"], mp["IDS"]
def parse(l):
    c, n, r = l.rstrip("\n").split("|"); return c, n, {k: float(x) for k, x in (t.split("=") for t in r.split())}
fac = [parse(l) for l in open("presets/factory.txt") if l.strip()]
fac = [e for e in fac if e[1] not in ("Chop Siren", "Locked Rumble", "Foundry Bell", "Hollow Pipe", "Squash Blade", "Shifted Furnace")]
base = {n: dict(v) for c, n, v in fac}
def mk(cat, name, b, **kw):
    v = dict(DEF); v.update(base[b]); v.update(kw); return [cat, name, v]
REV = dict(rvOn=1, rvType=5, rvMix=.3, rvDecay=.65, rvTone=.75, rvDuck=.7, rvDuckRel=.15)
new = [
 mk("SCREECH", "Chop Siren", "Clean Scream", chOn=1, chPattern=0xEEEE, chRate=1, chDepth=1, chSmooth=.12, **REV),
 mk("BASS", "Locked Rumble", "Rust Reese", klOn=1, klDepth=.9, klRel=.2, klLows=1, rvOn=0, ecOn=0),
 mk("PLUCK", "Foundry Bell", "Cold Bell", rsOn=1, rsMat=2, rsDecay=.7, rsBright=.65, rsMix=.5, rsTune=0, **REV),
 mk("PAD", "Hollow Pipe", "Slow Melt", rsOn=1, rsMat=3, rsDecay=.8, rsBright=.4, rsMix=.45, rsTune=12, wdOn=1, wdAmt=.7, wdRate=.3),
 mk("LEAD", "Squash Blade", "Iron Voice", sqOn=1, sqAmt=.65, sqSpeed=.6, sqBright=.4, rsOn=1, rsMat=1, rsDecay=.35, rsBright=.7, rsMix=.25, **REV),
 mk("FX", "Shifted Furnace", "Blast Furnace", shOn=1, shHz=-37, shMix=1, shSpread=1, wdOn=1, wdAmt=.6, m3Dest=18, m3Form=2, m3Depth=.6, m3Rate=6, m3Loop=0, m3Retrig=1),
]
def line(c, n, v):
    d = dict(DEF); d.update(v); return f"{c}|{n}|" + " ".join(f"{k}={float(d[k]):.5g}" for k in IDS)
def measure(ents, mode=None):
    open("/tmp/nf.txt", "w").write("\n".join(line(*e) for e in ents) + "\n")
    o = subprocess.run(["/tmp/preset_check", "/tmp/nf.txt", "/tmp/nf.raw"] + ([mode] if mode else []), capture_output=True, text=True); assert o.returncode == 0, o.stderr
    return [{k: float(x) for k, x in (t.split("=") for t in l.split("|")[2].split())} for l in o.stdout.strip().split("\n")]
for _ in range(3):
    for e, r in zip(new, measure(new)): e[2]["out"] = max(-24.0, min(6.0, e[2].get("out", 0) + (-20.0 - r["rms"])))
for e, r in zip(new, measure(new, "demo")):
    if r["peak"] > 0.8: e[2]["out"] += 20 * math.log10(0.7 / r["peak"])
for e, r, rd in zip(new, measure(new), measure(new, "demo")):
    print("%-8s %-16s valid %d rms %.1f picco %.2f (sequenze %.2f)" % (e[0], e[1], r["valid"], r["rms"], r["peak"], rd["peak"]))
order = ["SCREECH", "LEAD", "BASS", "STAB", "PLUCK", "PAD", "FX"]
allp = [list(e) for e in fac] + new
allp.sort(key=lambda e: order.index(e[0]))
open("presets/factory.txt", "w").write("\n".join(line(*e) for e in allp) + "\n")
print(len(allp), "preset in tutto")
