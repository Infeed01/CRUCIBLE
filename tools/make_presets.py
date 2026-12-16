#!/usr/bin/env python3
# Genera i 50 preset di fabbrica di CRUCIBLE. Parte dai suoni approvati, aggiunge candidati per famiglia,
# li fa rendere e misurare da preset_check, tiene i migliori e piu diversi, e pareggia il volume.
import random, re, subprocess, sys, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECK = sys.argv[1] if len(sys.argv) > 1 else "/tmp/preset_check"
ids = re.findall(r"X\((\w+)\)", open(ROOT + "/Source/ParamMap.h").read().split("#define CRUCIBLE_PARAM_IDS(X)")[1].split("namespace pid")[0])
body = open(ROOT + "/Source/ParamMap.h").read().split("#define CRUCIBLE_PARAM_IDS(X)")[1].split("namespace pid")[0]
IDS = []
for m in re.finditer(r"CRUCIBLE_FILTER_IDS\(X, (\w)\)|CRUCIBLE_MOTION_IDS\(X, (\w+)\)|CRUCIBLE_MATRIX_IDS\(X, (\d)\)|X\((\w+)\)", body):
    if m.group(1): IDS += [b + m.group(1) for b in "fType fPos fCut fRes fDrive fEnv fDecay fKey fFm fMix".split()]
    elif m.group(2): IDS += [m.group(2) + b for b in "Form Dest Depth Rate Var Shape Accel Retrig Loop".split()]
    elif m.group(3): IDS += ["mx" + m.group(3) + b for b in ("Src", "Dest", "Amt")]
    else: IDS.append(m.group(4))

DEF = dict(heat=.5, temper=0, waveA=0, ratioA=1, fineA=0, levelA=.7, xA=0, yA=0, fbA=.3, waveB=0, ratioB=2, fineB=0, levelB=0, xB=0, yB=0, fmBA=1,
           ratioC=3, amtC=0, ratioD=1, amtD=0, fmDecay=0, forgeType=0, forgeSend=.5, forgeDrive=2, forgeParam=.5, forgeFeedback=0, forgeToA=.3, forgeLevel=.4,
           routing=0, driveType=0, drive=1.5, driveParam=0, driveMix=1, core=0, att=.002, dec=.3, sus=.8, rel=.05,
           unison=1, detune=12, width=.6, bite=0, sub=0, drift=.3, bendRange=12, out=0, horde=0, pEnvAmt=0, pEnvTime=.2, pEnvCurve=.6, noise=0, noiseDec=.15, lvlLock=0, **{f'mx{k}{n}': 0 for k in range(1, 9) for n in ('Src', 'Dest', 'Amt')}, mpe=0, pressDest=11, pressAmt=.5, slideDest=5, slideAmt=.5,
           sqOn=0, sqAmt=.5, sqSpeed=.5, sqBright=0, sqLink=0, shOn=0, shHz=50, shMix=1, shSpread=0, shLink=0, chOn=0, chPattern=0xB6DB, chDepth=1, chSmooth=.2, chRate=1, chLink=0,
           ecOn=0, ecRate=2, ecFeedback=.45, ecBurn=.2, ecTone=.6, ecMix=.3, ecDuck=0, ecDuckRel=.3, ecPing=1, ecLink=0,
           rvOn=0, rvType=5, rvSize=.5, rvDecay=.5, rvPre=.02, rvTone=.6, rvLowCut=200, rvMix=.3, rvDuck=0, rvDuckRel=.3, rvLink=0,
           wdOn=0, wdAmt=.5, wdRate=.4, wdLink=0, rsOn=0, rsTune=0, rsMat=1, rsDecay=.5, rsBright=.5, rsMix=.4, rsLink=0, clOn=0, clDrive=6, clHard=.3, clLink=0, klOn=0, klDepth=.8, klRel=.15, klLows=0, klSrc=0, klSens=.35, quality=1)
for s in "AB":
    DEF.update({"fType"+s: 0, "fPos"+s: 0 if s == "A" else 2, "fCut"+s: 1000 if s == "A" else 4000, "fRes"+s: .4, "fDrive"+s: 1, "fEnv"+s: 0, "fDecay"+s: .15, "fKey"+s: .5, "fFm"+s: 0, "fMix"+s: 1})
for i in (1, 2, 3):
    DEF.update({f"m{i}Form": [0, 4, 5][i-1], f"m{i}Dest": 0, f"m{i}Depth": 0, f"m{i}Rate": [1, 5, 2][i-1], f"m{i}Var": 0, f"m{i}Shape": .3, f"m{i}Accel": 0, f"m{i}Retrig": 1, f"m{i}Loop": 1})
assert set(DEF) == set(IDS), (set(DEF) ^ set(IDS))

R = random.Random(2026)
U = R.uniform
def P(*a): return R.choice(a)
def LG(a, b): import math; return math.exp(U(math.log(a), math.log(b)))
HALL = dict(rvOn=1, rvType=5, rvMix=.3, rvDecay=.6, rvTone=.8, rvDuck=.7, rvDuckRel=.15)
ECHO = dict(ecOn=1, ecRate=2, ecFeedback=.45, ecMix=.22, ecBurn=.3, ecDuck=.7, ecDuckRel=.15)
EMO = dict(waveA=1, ratioB=4, fmBA=1.3, fbA=0, levelA=.9, levelB=.6, forgeSend=.4, forgeToA=.15, forgeDrive=1.8, forgeLevel=.3, fTypeA=10, fCutA=1500, fResA=.6, fKeyA=0, fMixA=.5,
           driveType=2, drive=2.4, driveMix=.55, unison=2, detune=10, width=.7, heat=.6, m1Form=0, m1Dest=3, m1Depth=1, m1Rate=1)
L56 = dict(waveA=2, waveB=2, xA=.6, yA=.45, xB=.35, ratioB=2, fmBA=1, ratioC=3, amtC=.3, fbA=.3, forgeSend=.4, forgeToA=.2, forgeDrive=2, levelA=.7, forgeLevel=.4, fTypeA=2, fResA=.6, fCutA=900,
           fKeyA=.6, fEnvA=1.8, fDecayA=.18, driveType=6, drive=2, driveParam=.6, driveMix=.8, core=.4, unison=4, detune=14, width=.85, dec=.5, sus=.75, rel=.08, heat=.6)
BASS = dict(ratioB=1, ratioC=2, fmBA=1.2, amtC=.7, fbA=.5, forgeSend=.6, forgeToA=.5, forgeDrive=2.5, forgeParam=.3, levelA=.6, forgeLevel=.5, fTypeA=2, fResA=.55, fCutA=300, fDecayA=.12, fKeyA=.6,
            fDriveA=1.5, fEnvA=3, driveType=6, driveParam=.5, drive=2.4, core=.5, sub=.45, fmDecay=.07, dec=.08, sus=.25, rel=.03, heat=.6)

# ---- i suoni di partenza, fatti a mano (quelli approvati per primi)
ANCH = [
 ("SCREECH", "EMO Girl", {**EMO, **HALL}),
 ("SCREECH", "Alarm Timbre", {**L56, "fTypeA": 10, "fCutA": 1200, "fMixA": .4, "fEnvA": 0, "driveType": 0, "drive": 1.8, "driveMix": .7, "unison": 3, "m1Form": 5, "m1Dest": 3, "m1Depth": .2, "m1Rate": 2, "m1Shape": .3, **HALL}),
 ("SCREECH", "Horde", {**EMO, "unison": 5, "detune": 18, "horde": .9, "m1Form": 4, "m1Dest": 3, "m1Depth": .45, "m1Rate": 3, "m1Var": .5, "bite": .5, **HALL}),
 ("SCREECH", "Dive Bomb", {**EMO, "m1Form": 3, "m1Dest": 1, "m1Depth": .5, "m1Rate": 4, "m1Loop": 0, "m2Form": 5, "m2Dest": 3, "m2Depth": .12, "m2Rate": 1, "bite": .7, **HALL, **ECHO}),
 ("LEAD", "Iron Voice", {**EMO, "m1Form": 1, "m1Depth": .5, "dec": .6, "rel": .06, "core": .3, **HALL}),
 ("LEAD", "XY Furnace", {**L56, "m1Form": 2, "m1Dest": 5, "m1Depth": .4, "m1Rate": 3, **HALL}),
 ("LEAD", "Harmonic Blade", {**L56, "waveA": 1, "waveB": 0, "fTypeA": 3, "fCutA": 1400, "fResA": .7, "fEnvA": 1, "driveParam": .9, "unison": 2, **ECHO}),
 ("BASS", "Rolling Ingot", {**BASS, "clOn": 1, "clDrive": 4}),
 ("BASS", "Rust Reese", dict(waveA=1, ratioB=1, fineB=5, fmBA=.35, fbA=0, forgeSend=.4, forgeLevel=.25, forgeDrive=1.5, levelA=.9, fTypeA=2, fCutA=500, fResA=.45, fKeyA=.4, drive=1.6, driveMix=.7, core=.6, sub=.4,
                              unison=4, detune=28, width=.9, att=.01, dec=1, sus=1, rel=.2, heat=.45, m1Form=5, m1Dest=9, m1Depth=.25, m1Rate=6, m1Retrig=0, m1Shape=0)),
 ("BASS", "Sub Anvil", {**BASS, "fTypeA": 1, "fCutA": 180, "fEnvA": 2, "drive": 1.4, "core": .8, "sub": .6, "forgeLevel": .25, "heat": .4}),
 ("PAD", "Slow Melt", dict(ratioB=2, fmBA=.8, ratioC=3, amtC=.4, fbA=.15, forgeSend=.3, forgeLevel=.15, forgeToA=.1, fTypeA=1, fCutA=700, fResA=.35, fKeyA=.3, drive=1, driveMix=.4, core=.3, unison=5, detune=18, width=1,
                           att=.9, dec=2, sus=.9, rel=1.2, heat=.2, m1Form=2, m1Dest=11, m1Depth=.4, m1Rate=7, m1Loop=0, rvOn=1, rvType=5, rvMix=.4, rvDecay=.7, wdOn=1, wdAmt=.5)),
 ("PAD", "Bent Iron", dict(waveA=2, xA=.3, yA=.2, ratioB=2, fmBA=.6, fbA=.1, forgeSend=.25, forgeLevel=.15, forgeToA=.1, fTypeA=2, fCutA=900, fResA=.3, fKeyA=.3, drive=.8, driveMix=.5, core=.3, unison=5, detune=20, width=1,
                           att=.7, dec=2, sus=.9, rel=1.5, heat=.25, temper=.1, m1Form=2, m1Dest=5, m1Depth=.3, m1Rate=7, m2Form=5, m2Dest=9, m2Depth=.2, m2Rate=6, m2Retrig=0, m2Shape=0, rvOn=1, rvType=6, rvMix=.4, rvDecay=.7)),
 ("PLUCK", "Cold Bell", dict(ratioB=1, fmBA=5, fbA=0, ratioD=14, amtD=2.5, fmDecay=.18, forgeSend=0, forgeLevel=0, forgeToA=0, levelA=1, drive=0, heat=0, att=.001, dec=.45, sus=0, rel=.35,
                             fTypeB=2, fPosB=2, fCutB=2500, fEnvB=1.5, fResB=.3, unison=2, detune=6, **{**ECHO, "ecDuck": 0})),
 ("PLUCK", "Glass Pin", dict(ratioB=3, fmBA=3, fbA=0, fmDecay=.12, forgeSend=0, forgeLevel=0, forgeToA=0, levelA=1, drive=.4, heat=.1, att=.001, dec=.3, sus=0, rel=.25, unison=2, detune=5, rvOn=1, rvType=6, rvMix=.25, rvDecay=.5)),
 ("STAB", "Rave Hammer", dict(ratioB=1, fmBA=1.4, ratioD=3, amtD=.6, fbA=.3, forgeSend=.5, forgeToA=.2, forgeDrive=2, forgeParam=.4, levelA=.7, forgeLevel=.4, fTypeA=8, fPosA=0, fCutA=900, fResA=.8, fKeyA=0,
                              driveType=4, driveParam=.6, drive=1.8, unison=3, detune=10, width=.8, fmDecay=.08, dec=.09, sus=0, rel=.06, heat=.65, **{**HALL, "rvDuck": .3})),
 ("STAB", "Fold Stab", dict(waveA=1, ratioB=2, fmBA=1.2, fbA=.2, forgeSend=.5, forgeType=1, forgeDrive=2, forgeLevel=.4, fTypeA=2, fCutA=1200, fResA=.5, fEnvA=2.5, fDecayA=.08, driveType=1, drive=1.6, driveMix=.8,
                            unison=3, detune=12, width=.8, dec=.1, sus=0, rel=.08, heat=.6, **ECHO)),
 ("FX", "Blast Furnace", dict(ratioB=2, ratioC=3, amtC=.8, fmBA=1.5, fbA=.5, forgeSend=.6, forgeToA=.5, forgeDrive=2.5, forgeLevel=.6, forgeFeedback=.3, fTypeA=9, fPosA=0, fCutA=200, fResA=.6, fKeyA=0, driveType=1, drive=1.8, driveMix=.8,
                              unison=5, detune=25, horde=1, width=1, att=.5, dec=3, sus=1, rel=.3, heat=.3, m1Form=2, m1Dest=11, m1Depth=.7, m1Rate=6, m1Loop=0, m2Form=2, m2Dest=1, m2Depth=.5, m2Rate=6, m2Loop=0,
                              m3Form=5, m3Dest=9, m3Depth=.4, m3Rate=2, m3Accel=2, rvOn=1, rvType=4, rvMix=.4, rvDecay=.7)),
 ("FX", "Meltdown", {**EMO, "m1Form": 3, "m1Dest": 1, "m1Depth": 1, "m1Rate": 6, "m1Loop": 0, "temper": .6, "shOn": 1, "shHz": -120, "shSpread": 1, "rvOn": 1, "rvType": 4, "rvMix": .5, "rvDecay": .8}),
]

def cand(cat):
    if cat in ("SCREECH", "LEAD"):
        sc = cat == "SCREECH"
        d = dict(heat=U(.45, .85) if sc else U(.35, .7), waveA=P(0, 1, 2, 2), waveB=P(0, 0, 2), ratioB=P(.5, 1, 2, 3, 4, 5, 7), levelA=U(.6, .9), levelB=U(0, .5), xA=U(0, .8), yA=U(0, .7), xB=U(0, .5), fbA=U(0, .5), fmBA=U(.5, 2),
                 forgeType=P(0, 0, 1, 4, 7, 8), forgeSend=U(.3, .7), forgeDrive=U(1.5, 2.8), forgeParam=U(0, .8), forgeToA=U(0, .7), forgeLevel=U(.2, .7), fTypeA=P(0, 2, 3, 6, 8, 10, 10), fPosA=P(0, 0, 1), fCutA=LG(300, 3000),
                 fResA=U(.3, .9), fMixA=U(.4, 1), fKeyA=.3, driveType=P(0, 1, 2, 3, 4, 6, 8), drive=U(1, 3), driveMix=U(.4, 1), driveParam=U(0, 1), core=U(.2 if not sc else 0, .5), unison=P(1, 2, 3, 4), detune=U(6, 18),
                 bite=U(0, .6), dec=.5 if not sc else .3, sus=.75, rel=.08 if not sc else .05, m1Dest=P(3, 3, 3, 5, 9, 4), m1Var=U(0, .5))
        if sc: d.update(pEnvAmt=P(-19, -16, -14, -12, -12, 12, 16), pEnvTime=LG(.12, .5), pEnvCurve=U(.45, .8))   # lo screech ha sempre un inviluppo sul pitch
        if d["m1Dest"] == 3:
            d.update(m1Form=P(0, 1, 1, 2, 4), m1Depth=U(.4, 1), m1Rate=P(1, 1, 2))
            if d["m1Form"] == 0: d["ratioB"] = P(1, 2, 4)
        else: d.update(m1Form=P(2, 4, 5), m1Depth=U(.4, 1), m1Rate=P(2, 3, 5))
        d.update(HALL if R.random() < .7 else {}); d.update(ECHO if R.random() < .35 else {})
        if R.random() < .3: d.update(sqOn=1, sqAmt=U(.3, .7))
        return d
    if cat == "BASS":
        d = dict(heat=U(.3, .75), waveA=P(0, 1), ratioB=P(.5, 1, 2), fmBA=U(.3, 1.5), fbA=U(0, .5), levelB=0, ratioC=P(1, 2), amtC=U(0, .8), forgeSend=U(.3, .7), forgeDrive=U(1.5, 2.6), forgeToA=U(0, .5), forgeLevel=U(.2, .6),
                 forgeParam=U(0, .5), fTypeA=P(2, 2, 1, 6), fPosA=0, fCutA=LG(150, 800), fResA=U(.3, .85), fEnvA=U(1, 4), fDecayA=U(.04, .15), fKeyA=.5, fDriveA=1.4, driveType=P(0, 2, 3, 4, 6), drive=U(1.2, 2.8), driveMix=U(.5, 1),
                 driveParam=U(0, 1), core=U(.3, .9), sub=U(.3, .6), unison=1, fmDecay=U(.04, .12), dec=U(.08, .2), sus=U(.2, .5), rel=.03)
        if R.random() < .5: d.update(clOn=1, clDrive=U(3, 8))
        return d
    if cat == "PAD":
        return dict(heat=U(.1, .5), waveA=P(0, 2), waveB=P(0, 2), xA=U(0, .5), yA=U(0, .4), ratioB=P(1, 2, 3), fmBA=U(.3, 1.2), fbA=U(0, .3), amtC=U(0, .5), forgeSend=U(.2, .4), forgeLevel=U(.1, .3), forgeToA=U(0, .3),
                    fTypeA=P(1, 2), fCutA=LG(400, 2500), fResA=U(.2, .5), fKeyA=.3, drive=U(.5, 1.5), driveMix=U(.3, .7), core=U(.2, .5), unison=P(4, 5), detune=U(12, 25), width=U(.8, 1), temper=U(0, .3), att=U(.3, 1.2), dec=2, sus=.9,
                    rel=U(.8, 2), m1Dest=P(11, 9, 5), m1Form=P(2, 4), m1Rate=P(6, 7), m1Depth=U(.2, .5), rvOn=1, rvType=P(5, 6), rvMix=U(.3, .5), rvDecay=U(.6, .8), wdOn=P(0, 1), wdAmt=.5)
    if cat == "PLUCK":
        return dict(heat=U(0, .3), ratioB=P(1, 2, 3, 4, 7), fmBA=U(2, 5), fbA=0, fmDecay=U(.1, .3), ratioC=P(3, 7, 14), amtC=U(0, 1.5), forgeSend=0, forgeLevel=0, forgeToA=0, levelA=1, drive=U(0, .8), fTypeB=P(0, 2), fPosB=2,
                    fCutB=LG(1500, 5000), fEnvB=U(0, 2), fResB=U(.2, .4), att=.001, dec=U(.3, .6), sus=0, rel=.3, unison=P(1, 2), detune=5, **{**(ECHO if R.random() < .5 else {}), "ecDuck": 0}, rvOn=P(0, 1), rvType=6, rvMix=.25)
    if cat == "STAB":
        return dict(heat=U(.45, .75), waveA=P(0, 1, 2), xA=U(0, .6), yA=U(0, .5), ratioB=P(1, 2, 3), fmBA=U(.8, 1.8), fbA=U(0, .4), forgeType=P(0, 1, 4), forgeSend=U(.3, .6), forgeDrive=U(1.5, 2.5), forgeLevel=U(.2, .5), forgeToA=U(0, .4),
                    fTypeA=P(2, 3, 8, 6), fCutA=LG(600, 2500), fResA=U(.4, .85), fEnvA=U(0, 3), fDecayA=U(.05, .1), driveType=P(0, 1, 2, 4, 6), drive=U(1.2, 2.4), driveMix=U(.6, 1), driveParam=U(0, 1), unison=P(3, 4), detune=U(8, 14),
                    width=.8, fmDecay=U(.05, .12), dec=U(.07, .14), sus=0, rel=.07, **(HALL if R.random() < .6 else ECHO))
    d = cand("SCREECH")   # FX
    d.update(temper=U(.3, 1), fTypeA=P(6, 7, 8, 9, 10), m2Dest=1, m2Form=P(2, 3, 5), m2Depth=U(-1, 1), m2Rate=P(5, 6, 7), m2Accel=U(0, 3), unison=P(3, 4, 5), horde=U(.3, 1), forgeFeedback=U(0, .6), att=.05, rel=.4,
             rvOn=1, rvType=P(0, 2, 4, 5), rvMix=U(.3, .5), rvDecay=U(.6, .85))
    if R.random() < .5: d.update(shOn=1, shHz=U(-300, 300), shSpread=P(0, 1))
    return d

QUOTA = dict(SCREECH=12, LEAD=10, BASS=8, PAD=5, PLUCK=5, STAB=4, FX=6)
NAMES = dict(
 SCREECH=["Slag Siren", "Anvil Scream", "White Heat", "Banshee Rod", "Crowbar", "Grinder", "Rivet Gun", "Arc Welder", "Shrapnel", "Torch", "Razor Wire", "Hot Shear"],
 LEAD=["Temper Line", "Forge Hymn", "Chrome Tongue", "Smelter", "Wire Choir", "Hard Edge", "Carbon Lead", "Ember Voice", "Quench", "Ironworks"],
 BASS=["Pig Iron", "Low Furnace", "Cast Floor", "Ballast", "Hammer Drop", "Girder", "Black Slag", "Press Brake"],
 PAD=["Cooling Steel", "Kiln Air", "Oxide", "Foundry Fog", "Patina"],
 PLUCK=["Tin Drop", "Spark", "Needle", "Wire Ping", "Mallet"],
 STAB=["Die Cast", "Punch Press", "Sheet Hit", "Bolt"],
 FX=["Core Breach", "Pressure Valve", "Molten Rain", "Flare Stack", "Scrapyard", "Overheat"])

def line(cat, name, ov):
    v = dict(DEF); v.update(ov)
    return f"{cat}|{name}|" + " ".join(f"{k}={float(v[k]):.5g}" for k in IDS)
def measure(entries):
    open("/tmp/pc.txt", "w").write("\n".join(line(*e) for e in entries) + "\n")
    out = subprocess.run([CHECK, "/tmp/pc.txt", "/tmp/pc.raw"], capture_output=True, text=True)
    if out.returncode: sys.exit(out.stderr)
    res = []
    for l in out.stdout.strip().split("\n"):
        res.append({k: float(x) for k, x in (t.split("=") for t in l.split("|")[2].split())})
    return res

chosen = list(ANCH)
m = measure(chosen)
for e, r in zip(chosen, m): print("mano  %-8s %-16s score %.2f rms %.1f" % (e[0], e[1], r["score"], r["rms"]))
for cat, quota in QUOTA.items():
    have = [e for e in chosen if e[0] == cat]; need = quota - len(have)
    pool = [(cat, "c%d" % i, cand(cat)) for i in range(need * 8)]
    res = measure(pool)
    ok = [(e, r) for e, r in zip(pool, res) if r["valid"] and r["score"] > -0.3 and r["peak"] < 3]
    ok.sort(key=lambda t: -t[1]["score"])
    picked = []; feats = [None]
    import math
    fv = lambda r: (math.log2(r["cen"] + 1) / 3, math.log10(r["flat"] + 1e-6), r["low"] * 3)
    base = [fv(r) for e, r in zip(chosen, m) if e[0] == cat]
    for e, r in ok:   # prende i piu diversi tra quelli validi
        if len(picked) == need: break
        if all(sum((a - b) ** 2 for a, b in zip(fv(r), o)) > 0.02 for o in base):
            picked.append(e); base.append(fv(r))
    for e, r in ok:
        if len(picked) == need: break
        if e not in picked: picked.append(e)
    names = [n for n in NAMES[cat]]
    for e in picked: chosen.append((cat, names.pop(0), e[2]))
    print(f"{cat}: candidati {len(pool)}, validi {len(ok)}, presi {len(picked)} di {need}")
assert len(chosen) == 50, len(chosen)
# volume: tutti alla stessa intensita
for _ in range(2):
    res = measure(chosen)
    for e, r in zip(chosen, res): e[2]["out"] = max(-24.0, min(6.0, e[2].get("out", 0) + (-20.0 - r["rms"])))
res = measure(chosen)
order = ["SCREECH", "LEAD", "BASS", "STAB", "PLUCK", "PAD", "FX"]
final = sorted(zip(chosen, res), key=lambda t: order.index(t[0][0]))
open(ROOT + "/presets/factory.txt", "w").write("\n".join(line(*e) for e, _ in final) + "\n")
for e, r in final: print("%-8s %-16s score %5.2f rms %6.1f picco %.2f out %+.1f" % (e[0], e[1], r["score"], r["rms"], r["peak"], e[2]["out"]))
measure([e for e, _ in final])
