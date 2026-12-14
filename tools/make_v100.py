#!/usr/bin/env python3
# CRUCIBLE: da 56 a 100 preset (14 dic 2026). Revisione dei 56 esistenti + 30 nuovi melodici + 14 DRUMS.
# Ogni preset nuovo parte da uno esistente approvato e aggiunge una funzione nuova (forme LFO classiche, matrice,
# RESONATOR, CHOP, SHIFT, SQUASH, WIDE, KICK LOCK, NOISE). Poi misura, pareggio del volume e scrittura di factory.txt.
import sys, os, copy
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import presetlib as P
from presetlib import F, DEST, SRC, FILT, DIST, RATE, add_mx
import drums

OLD = P.parse(sys.argv[1] if len(sys.argv) > 1 else P.ROOT + "/presets/factory.txt")
for c, n, v in OLD: v.setdefault("noise", 0); v.setdefault("noiseDec", .15)
BY = {n: v for c, n, v in OLD}
def B(name, **ov):
    v = copy.deepcopy(BY[name]); v.update(ov); return v

# ---------- revisione dei 56
for c, n, v in OLD:
    if c == "SCREECH" and v["pEnvAmt"] == 0:   # regola di Matteo: lo screech ha sempre l'inviluppo sul pitch
        v.update(pEnvAmt=-12 if n != "Zap Chain" else 12, pEnvTime=.18, pEnvCurve=.65)
    if P.free_slot(v): add_mx(v, "Mod Wheel", "HEAT", .45)   # la rotella scalda il suono (a zero non cambia nulla)

# ---------- nuovi melodici
NEW = [
 ("SCREECH", "Saw Siren", B("Clean Scream", m1Form=F["Saw Down"], m1Dest=DEST["B Ratio"], m1Depth=.6, m1Rate=RATE["1/8"], pEnvAmt=-14, pEnvTime=.2)),
 ("SCREECH", "Square Throat", B("Whistle Blade", m2Form=F["Square"], m2Dest=DEST["Filter A Cutoff"], m2Depth=.5, m2Rate=RATE["1/16"], m2Shape=.5, pEnvAmt=12, pEnvTime=.15)),
 ("SCREECH", "Random Rivet", B("Needle Rise", m1Form=F["S&H"], m1Dest=DEST["B Ratio"], m1Depth=.7, m1Rate=RATE["1/16"], chOn=1, chRate=1, chPattern=0xEEEE, chDepth=.8, chSmooth=.15)),
 ("SCREECH", "Resonant Shriek", B("EMO Girl", rsOn=1, rsMat=1, rsMix=.35, rsDecay=.45, rsBright=.7, pEnvAmt=-19, pEnvTime=.25)),
 ("SCREECH", "Shift Banshee", B("Glass Throat", shOn=1, shHz=260, shMix=.6, shSpread=1, m2Form=F["Smooth Random"], m2Dest=DEST["FM B > A"], m2Depth=.4, m2Rate=RATE["1/8"])),
 ("SCREECH", "Wheel Scream", B("Kettle Shriek")),
 ("SCREECH", "Kruelty Rise", B("Clean Scream", pEnvAmt=-24, pEnvTime=.28, pEnvCurve=.7, m3Form=F["Rise"], m3Dest=DEST["Filter A Cutoff"], m3Depth=.5, m3Rate=RATE["1 bar"], sqOn=1, sqAmt=.6)),
 ("LEAD", "Triangle Wire", B("Temper Line", m2Form=F["Triangle"], m2Dest=DEST["Pitch"], m2Depth=.012, m2Rate=RATE["1/8"])),
 ("LEAD", "Key Furnace", B("XY Furnace")),
 ("LEAD", "Echo Forge", B("Forge Hymn", ecOn=1, ecRate=2, ecMix=.3, ecFeedback=.5, ecPing=1, ecDuck=.6, m3Form=F["Saw Up"], m3Dest=DEST["Echo Mix"], m3Depth=.5, m3Rate=RATE["1 bar"])),
 ("LEAD", "Smooth Chrome", B("Chrome Tongue", m2Form=F["Smooth Random"], m2Dest=DEST["A X"], m2Depth=.5, m2Rate=RATE["1/4"])),
 ("BASS", "Kick Lock Reese", B("Rust Reese", klOn=1, klDepth=.85, klRel=.14)),
 ("BASS", "Velocity Grind", B("Pig Iron")),
 ("BASS", "Square Wobble", B("Low Furnace", m2Form=F["Square"], m2Dest=DEST["Filter A Cutoff"], m2Depth=.5, m2Rate=RATE["1/8"], m2Shape=.5, m2Retrig=0)),
 ("BASS", "S&H Bass", B("Cast Floor", m2Form=F["S&H"], m2Dest=DEST["B Ratio"], m2Depth=.5, m2Rate=RATE["1/16"], m2Retrig=0)),
 ("BASS", "Chop Sub", B("Sub Anvil", chOn=1, chRate=1, chPattern=0xB6DB, chDepth=1, chSmooth=.1)),
 ("BASS", "Squash Floor", B("Ballast", sqOn=1, sqAmt=.7, sqSpeed=.6, clOn=1, clDrive=6)),
 ("STAB", "Bell Stab", B("Rave Hammer", rsOn=1, rsMat=2, rsMix=.45, rsDecay=.5, rsBright=.7)),
 ("STAB", "Shift Stab", B("Fold Stab", shOn=1, shHz=-140, shMix=.5, shSpread=1)),
 ("STAB", "Chop Stab", B("Die Cast", chOn=1, chRate=0, chPattern=0x5555, chDepth=.9, chSmooth=.1, dec=.3, sus=.2, rel=.12)),
 ("STAB", "Velocity Stab", B("Rave Hammer")),
 ("PLUCK", "Key Bell", B("Cold Bell")),
 ("PLUCK", "Echo Spark", B("Spark", ecOn=1, ecRate=2, ecMix=.35, ecFeedback=.55, ecPing=1, ecDuck=0)),
 ("PLUCK", "Random Pin", B("Glass Pin")),
 ("PAD", "Wide Furnace", B("Cooling Steel", wdOn=1, wdAmt=.8, wdRate=.3, m2Form=F["Triangle"], m2Dest=DEST["Filter A Cutoff"], m2Depth=.4, m2Rate=RATE["4 bars"])),
 ("PAD", "Resonant Air", B("Kiln Air", rsOn=1, rsMat=3, rsMix=.35, rsDecay=.7, rsBright=.4)),
 ("PAD", "Wheel Pad", B("Oxide", m2Form=F["Saw Up"], m2Dest=DEST["HEAT"], m2Depth=.3, m2Rate=RATE["4 bars"])),
 ("FX", "Riser Furnace", B("Blast Furnace", m1Form=F["Rise"], m1Dest=DEST["Pitch"], m1Depth=.5, m1Rate=RATE["4 bars"], m1Loop=0)),
 ("FX", "Downlifter", B("Meltdown", m1Form=F["Dive"], m1Dest=DEST["Pitch"], m1Depth=1, m1Rate=RATE["2 bars"], m1Loop=0, rvMix=.5)),
 ("FX", "Glitch Storm", B("Pressure Valve", m3Form=F["S&H"], m3Dest=DEST["Pitch"], m3Depth=.25, m3Rate=RATE["1/32"], m3Retrig=0, chOn=1, chRate=0, chPattern=0xD6B5, shOn=1, shHz=400, shMix=.4)),
]
SEQ = [   # una nota tenuta e il preset suona da solo una sequenza a tempo
 ("SEQUENCE", "Octave Runner", B("Temper Line", m1Form=F["Octave steps"], m1Dest=DEST["Pitch"], m1Depth=1, m1Rate=RATE["1/16"], m1Retrig=1, m2Form=F["Saw Down"], m2Dest=DEST["Filter A Cutoff"], m2Depth=.4, m2Rate=RATE["1/16"], dec=.5, sus=.8)),
 ("SEQUENCE", "EMO Stepper", B("EMO Girl", m1Form=F["EMO steps"], m1Dest=DEST["B Ratio"], m1Depth=1, m1Rate=RATE["1/16"], chOn=1, chRate=1, chPattern=0xEFEF, chDepth=.8, chSmooth=.1, pEnvAmt=-12, pEnvTime=.15)),
 ("SEQUENCE", "Acid Furnace", B("Rolling Ingot", fTypeA=FILT["Ladder 24"], fResA=.85, m1Form=F["S&H"], m1Dest=DEST["Filter A Cutoff"], m1Depth=.6, m1Rate=RATE["1/16"], m1Retrig=0, dec=.4, sus=.6)),
 ("SEQUENCE", "Chop Gate", B("XY Furnace", chOn=1, chRate=1, chPattern=0xB6DB, chDepth=1, chSmooth=.12, ecOn=1, ecRate=2, ecMix=.2, ecFeedback=.35, ecDuck=.6)),
 ("SEQUENCE", "Random Timbre Seq", B("Harmonic Blade", clOn=1, clDrive=5, clHard=.5, m1Form=F["S&H"], m1Dest=DEST["B Ratio"], m1Depth=.6, m1Rate=RATE["1/16"], m1Retrig=0, chOn=1, chRate=1, chPattern=0xDB6D, chDepth=.9)),
 ("SEQUENCE", "Siren Pulse", B("Needle Rise", m1Form=F["Saw Down"], m1Dest=DEST["B Ratio"], m1Depth=.7, m1Rate=RATE["1/8"], chOn=1, chRate=1, chPattern=0xAAAA, chDepth=1, chSmooth=.08)),
 ("SEQUENCE", "Octave Bass Seq", B("Pig Iron", m1Form=F["Octave steps"], m1Dest=DEST["Pitch"], m1Depth=1, m1Rate=RATE["1/16"], m1Retrig=1, chOn=1, chRate=1, chPattern=0xEEEE, chDepth=1, chSmooth=.05, dec=.4, sus=.7)),
 ("SEQUENCE", "Glass Arp", B("Glass Pin", m1Form=F["Octave steps"], m1Dest=DEST["Pitch"], m1Depth=1, m1Rate=RATE["1/16"], m2Form=F["Square"], m2Dest=DEST["Filter B Cutoff"], m2Depth=.3, m2Rate=RATE["1/16"], chOn=1, chRate=1, chPattern=0xFFFF, chDepth=1, chSmooth=.3, dec=2, sus=.7, rel=.2)),
]
for c, n, v in SEQ:
    if v["m1Form"] == F["Octave steps"] and v["m1Dest"] == DEST["Pitch"]:   # MOTION 1 x3 sul pitch: i passi diventano ottave e quinte vere
        add_mx(v, "MOTION 1", "Pitch", 1); add_mx(v, "MOTION 1", "Pitch", 1)
    add_mx(v, "Velocity", "Filter A Cutoff", .2) if P.free_slot(v) else None
NEW += SEQ
X = {n: v for c, n, v in NEW}
add_mx(X["Wheel Scream"], "Mod Wheel", "B Ratio", .5); add_mx(X["Wheel Scream"], "Velocity", "HEAT", .25); X["Wheel Scream"].update(pEnvAmt=-16, pEnvTime=.22)
add_mx(X["Key Furnace"], "Key", "Filter A Cutoff", .4)
add_mx(X["Velocity Grind"], "Velocity", "Drive", .4)
add_mx(X["Velocity Stab"], "Velocity", "Filter A Cutoff", .4)
add_mx(X["Key Bell"], "Key", "FM B > A", -.4)
add_mx(X["Random Pin"], "Random", "B Ratio", .25)
add_mx(X["Wheel Pad"], "Mod Wheel", "Filter A Cutoff", .5)
for c, n, v in NEW:
    if P.free_slot(v) and not any(v[f"mx{k}Src"] == SRC["Mod Wheel"] and v[f"mx{k}Dest"] == DEST["HEAT"] for k in range(1, 9)): pass
    if c == "SCREECH": assert v["pEnvAmt"] != 0, n
DR = [("DRUMS", n, v) for n, v in drums.DRUMS]
for c, n, v in DR: add_mx(v, "Velocity", "Drive", .3)

ALL = [list(e) for e in OLD] + [list(e) for e in NEW] + [list(e) for e in DR]
assert len(ALL) == 108, len(ALL)
assert len({e[1] for e in ALL}) == 108, "nomi doppi"

# ---------- volume: melodici a -20 dB RMS sulle sequenze demo, batteria con il picco a 0.7
for it in range(3):
    mel = [e for e in ALL if e[0] != "DRUMS"]; dr = [e for e in ALL if e[0] == "DRUMS"]
    for e, r in zip(mel, P.measure(mel, "demo", "lev")):
        g = -20.0 - r["rms"]; import math
        g = min(g, 20 * math.log10(0.88 / max(1e-6, r["peak"])))   # mai oltre 0.88 di picco, neanche con gli accordi
        e[2]["out"] = max(-24.0, min(6.0, e[2]["out"] + g))
    for e, r in zip(dr, P.measure(dr, "demo", "levd")):
        import math; e[2]["out"] = max(-24.0, min(6.0, e[2]["out"] + 20 * math.log10(0.7 / max(1e-6, r["peak"]))))
ORDER = ["SCREECH", "LEAD", "BASS", "STAB", "PLUCK", "PAD", "SEQUENCE", "FX", "DRUMS"]
ALL.sort(key=lambda e: ORDER.index(e[0]))
open(P.ROOT + "/presets/factory.txt", "w").write("\n".join(P.line(*e) for e in ALL) + "\n")
res = P.measure(ALL, "demo", "fin"); res2 = P.measure(ALL, None, "fin2")
bad = 0
for e, r, r2 in zip(ALL, res, res2):
    flag = []
    if not r["valid"] or not r2["valid"]: flag.append("NON VALIDO")
    if r["peak"] > 0.98 or r2["peak"] > 0.98: flag.append("PICCO")
    if e[0] != "DRUMS" and abs(r["rms"] + 20) > 1.5: flag.append("VOLUME")
    bad += bool(flag)
    print("%-8s %-18s demo rms %6.1f pk %.2f | test rms %6.1f pk %.2f out %+.1f %s" % (e[0], e[1], r["rms"], r["peak"], r2["rms"], r2["peak"], e[2]["out"], " ".join(flag)))
from collections import Counter; print(Counter(e[0] for e in ALL), "problemi:", bad)
