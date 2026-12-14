# Preset DRUMS di CRUCIBLE: casse, rullanti, clap, charleston, tom e percussioni fatti con FM, PITCH ENV, BITE e feedback.
from presetlib import new, add_mx, FILT, DIST, F, DEST, RATE
OFF = dict(forgeSend=0, forgeLevel=0, forgeToA=0, levelB=0, fmBA=0, fbA=0, unison=1, drift=0, sub=0, heat=.3, att=.001, sus=0, rel=.04, fTypeA=0, fTypeB=0, core=0)
def kick(**o): return new(**{**OFF, "waveA": 0, "levelA": 1, "pEnvAmt": 40, "pEnvTime": .11, "pEnvCurve": .85, "dec": .35, "driveType": DIST["Tube"], "drive": 1.6, "driveMix": 1, "bite": .25, **o})
def noisy(**o):   # rumore (NOISE) con un po' di corpo tonale sotto
    return new(**{**OFF, "waveA": 0, "levelA": .25, "noise": 1, "noiseDec": .12, "dec": .4, "bite": .3, "driveType": DIST["Hard Clip"], "drive": 1.2, "driveMix": .6, **o})
DRUMS = [
 ("Iron Kick", kick()),
 ("Rumble Kick", kick(dec=.9, pEnvTime=.16, drive=2.4, driveType=DIST["Fold"], core=.4, sub=.5, rvOn=1, rvType=3, rvMix=.25, rvDecay=.55, rvLowCut=40, rvTone=.2)),
 ("Hard Kick", kick(pEnvAmt=46, pEnvTime=.07, dec=.45, drive=2.8, driveType=DIST["Hard Clip"], bite=.7, heat=.5, clOn=1, clDrive=8, clHard=.7)),
 ("Bochka Boom", kick(pEnvAmt=30, pEnvTime=.22, pEnvCurve=.7, dec=1.4, drive=2, sub=.6, core=.5, m1Form=F["Sine"], m1Dest=DEST["Pitch"], m1Depth=.06, m1Rate=RATE["1/8"], rsOn=1, rsMat=3, rsTune=-12, rsDecay=.35, rsMix=.25)),
 ("Steel Snare", noisy(ratioA=2, levelA=.7, noiseDec=.14, pEnvAmt=12, pEnvTime=.05, dec=.16, levelB=.5, ratioB=1, fmBA=.3, fTypeB=FILT["High"], fPosB=2, fCutB=180, fResB=.2)),
 ("Clap Shard", noisy(levelA=0, noiseDec=.16, dec=.3, bite=.6, drive=2.6, driveMix=1, heat=.5, clOn=1, clDrive=14, clHard=.4, fTypeA=FILT["Band"], fPosA=2, fCutA=1300, fResA=.45, rvOn=1, rvType=6, rvMix=.2, rvDecay=.35)),
 ("Closed Hat", noisy(levelA=.15, ratioA=9.7, fbA=1, noiseDec=.035, dec=.2, bite=.5, fTypeB=FILT["High"], fPosB=2, fCutB=7000, fResB=.3)),
 ("Open Hat", noisy(levelA=.15, ratioA=9.7, fbA=1, noiseDec=.35, dec=.5, bite=.4, fTypeB=FILT["High"], fPosB=2, fCutB=6500, fResB=.35)),
 ("Ride Metal", new(**{**OFF, "ratioA": 3.41, "levelA": 1, "fbA": .6, "levelB": .6, "ratioB": 7.83, "fmBA": 3, "fmDecay": .5, "dec": .9, "fTypeB": FILT["High"], "fPosB": 2, "fCutB": 3000, "rsOn": 1, "rsMat": 1, "rsMix": .3, "rsDecay": .4, "rsBright": .8})),
 ("Low Tom", kick(noise=.15, noiseDec=.04, pEnvAmt=12, pEnvTime=.18, pEnvCurve=.6, dec=.45, bite=.3, drive=1.4, ratioA=2)),
 ("Rim Spark", new(**{**OFF, "ratioA": 4, "levelA": 1, "levelB": .8, "ratioB": 11.2, "fmBA": 4, "fmDecay": .03, "dec": .05, "bite": 1, "pEnvAmt": 7, "pEnvTime": .02, "fTypeB": FILT["Band"], "fPosB": 2, "fCutB": 2500, "fResB": .5})),
 ("Pipe Hit", noisy(drive=2.4, driveMix=1, clOn=1, clDrive=12, clHard=.4, levelA=.4, ratioA=3, noiseDec=.04, dec=.07, bite=1, rsOn=1, rsMat=3, rsTune=7, rsDecay=.55, rsBright=.4, rsMix=.6)),
 ("Zap Perc", new(**{**OFF, "levelA": 1, "pEnvAmt": 48, "pEnvTime": .09, "pEnvCurve": .95, "dec": .12, "levelB": .5, "ratioB": 2, "fmBA": 2, "fmDecay": .06, "driveType": DIST["Fold"], "drive": 2, "ecOn": 1, "ecRate": 1, "ecMix": .25, "ecFeedback": .35, "ecDuck": .6, "ecDuckRel": .1})),
 ("Glitch Perc", noisy(levelA=.8, ratioA=4.2, fbA=.9, noise=.5, noiseDec=.05, dec=.08, bite=.6, m1Form=F["S&H"], m1Dest=DEST["A Ratio"], m1Depth=.8, m1Rate=RATE["1/32"], m1Retrig=0, driveType=DIST["Lo-Fi"], drive=2, driveMix=.8, shOn=1, shHz=220, shMix=.5)),
]
