# Strumenti comuni per i preset: id, valori di base, scrittura delle righe e misura con preset_check.
import re, subprocess, sys, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECK = os.environ.get("PRESET_CHECK", "/tmp/preset_check")
body = open(ROOT + "/Source/ParamMap.h").read().split("#define CRUCIBLE_PARAM_IDS(X)")[1].split("namespace pid")[0]
IDS = []
for m in re.finditer(r"CRUCIBLE_FILTER_IDS\(X, (\w)\)|CRUCIBLE_MOTION_IDS\(X, (\w+)\)|CRUCIBLE_MATRIX_IDS\(X, (\d)\)|X\((\w+)\)", body):
    if m.group(1): IDS += [b + m.group(1) for b in "fType fPos fCut fRes fDrive fEnv fDecay fKey fFm fMix".split()]
    elif m.group(2): IDS += [m.group(2) + b for b in "Form Dest Depth Rate Var Shape Accel Retrig Loop".split()]
    elif m.group(3): IDS += ["mx" + m.group(3) + b for b in ("Src", "Dest", "Amt")]
    else: IDS.append(m.group(4))
FORMS = ["EMO steps", "Octave steps", "Rise", "Dive", "Gesture", "Siren", "Custom", "Zap", "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H", "Smooth Random", "Scream steps", "Stutter steps", "Fifth steps", "Gallop steps", "Riser steps"]
F = {n: i for i, n in enumerate(FORMS)}
DEST = {n: i for i, n in enumerate(["Off", "Pitch", "A Ratio", "B Ratio", "FM B > A", "A X", "A Y", "B X", "B Y", "Filter A Cutoff", "Filter B Cutoff", "HEAT", "Drive", "Forge Drive", "B Level", "Echo Mix", "Reverb Mix", "Squash", "Shift", "TEMPER"])}
SRC = {n: i for i, n in enumerate(["Off", "MOTION 1", "MOTION 2", "MOTION 3", "Pressure", "Slide", "Velocity", "Key", "Random", "Mod Wheel"])}
FILT = {n: i for i, n in enumerate(["Off", "LP 12", "Ladder 24", "Band", "High", "Notch", "Comb +", "Comb -", "Phaser", "Ring", "Vox"])}
DIST = {n: i for i, n in enumerate(["Tube", "Fold", "Hard Clip", "Diode", "Rectify", "Lo-Fi", "Harmonic", "Bias", "Melt"])}
RATE = {n: i for i, n in enumerate(["1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars"])}

def parse(path):
    out = []
    for l in open(path):
        if not l.strip(): continue
        c, n, r = l.rstrip("\n").split("|")
        out.append([c, n, {k: float(x) for k, x in (t.split("=") for t in r.split())}])
    return out
def line(c, n, v):
    assert set(v) == set(IDS), set(v) ^ set(IDS)
    return f"{c}|{n}|" + " ".join(f"{k}={float(v[k]):.5g}" for k in IDS)
def measure(entries, mode=None, tag="m"):
    txt = f"/tmp/v100/{tag}.txt"; open(txt, "w").write("\n".join(line(*e) for e in entries) + "\n")
    o = subprocess.run([CHECK, txt, f"/tmp/v100/{tag}.raw"] + ([mode] if mode else []), capture_output=True, text=True)
    if o.returncode: sys.exit(o.stderr)
    return [{k: float(x) for k, x in (t.split("=") for t in l.split("|")[2].split())} for l in o.stdout.strip().split("\n")]
def free_slot(v):
    for k in range(1, 9):
        if v[f"mx{k}Src"] == 0: return k
    return None
def add_mx(v, src, dest, amt):
    k = free_slot(v); assert k, "matrice piena"
    v[f"mx{k}Src"], v[f"mx{k}Dest"], v[f"mx{k}Amt"] = SRC[src], DEST[dest], amt
# valori di base dei preset (gli stessi di make_presets.py)
_src = open(ROOT + "/tools/make_presets.py").read()
_ns = {"IDS": IDS}
exec(_src[_src.index("DEF = dict("):_src.index("R = random.Random")], _ns)
DEF = _ns["DEF"]
def new(**ov):
    v = dict(DEF); v.update(ov); return v
