// Mappa dei parametri di CRUCIBLE, senza JUCE: gli id, e come i loro valori diventano i parametri del motore e degli effetti.
// Serve al plugin e agli strumenti di prova (preset, test) allo stesso modo.
#pragma once
#include "CrucibleEngine.h"
#include "CrucibleFx.h"
#include <algorithm>
#include <cmath>

// elenco unico degli id dei parametri: da qui nascono sia l'enum sia la tabella dei nomi
#define CRUCIBLE_FILTER_IDS(X, S) X(fType##S) X(fPos##S) X(fCut##S) X(fRes##S) X(fDrive##S) X(fEnv##S) X(fDecay##S) X(fKey##S) X(fFm##S) X(fMix##S)
#define CRUCIBLE_MOTION_IDS(X, M) X(M##Form) X(M##Dest) X(M##Depth) X(M##Rate) X(M##Var) X(M##Shape) X(M##Accel) X(M##Retrig) X(M##Loop)
#define CRUCIBLE_MATRIX_IDS(X, N) X(mx##N##Src) X(mx##N##Dest) X(mx##N##Amt)
#define CRUCIBLE_PARAM_IDS(X) \
    X(heat) X(temper) \
    X(waveA) X(ratioA) X(fineA) X(levelA) X(xA) X(yA) X(fbA) \
    X(waveB) X(ratioB) X(fineB) X(levelB) X(xB) X(yB) X(fmBA) \
    X(ratioC) X(amtC) X(ratioD) X(amtD) X(fmDecay) \
    X(forgeType) X(forgeSend) X(forgeDrive) X(forgeParam) X(forgeFeedback) X(forgeToA) X(forgeLevel) \
    CRUCIBLE_FILTER_IDS(X, A) CRUCIBLE_FILTER_IDS(X, B) X(routing) \
    X(driveType) X(drive) X(driveParam) X(driveMix) X(core) \
    X(att) X(dec) X(sus) X(rel) \
    X(unison) X(detune) X(width) X(bite) X(sub) X(drift) X(bendRange) X(out) X(horde) X(pEnvAmt) X(pEnvTime) X(pEnvCurve) X(noise) X(noiseDec) X(lvlLock) \
    CRUCIBLE_MOTION_IDS(X, m1) CRUCIBLE_MOTION_IDS(X, m2) CRUCIBLE_MOTION_IDS(X, m3) \
    X(mpe) X(pressDest) X(pressAmt) X(slideDest) X(slideAmt) \
    CRUCIBLE_MATRIX_IDS(X, 1) CRUCIBLE_MATRIX_IDS(X, 2) CRUCIBLE_MATRIX_IDS(X, 3) CRUCIBLE_MATRIX_IDS(X, 4) CRUCIBLE_MATRIX_IDS(X, 5) CRUCIBLE_MATRIX_IDS(X, 6) CRUCIBLE_MATRIX_IDS(X, 7) CRUCIBLE_MATRIX_IDS(X, 8) \
    X(sqOn) X(sqAmt) X(sqSpeed) X(sqBright) X(sqLink) X(shOn) X(shHz) X(shMix) X(shSpread) X(shLink) X(chOn) X(chPattern) X(chDepth) X(chSmooth) X(chRate) X(chLink) X(ecOn) X(ecRate) X(ecFeedback) X(ecBurn) X(ecTone) X(ecMix) X(ecDuck) X(ecDuckRel) X(ecPing) X(ecLink) X(rvOn) X(rvType) X(rvSize) X(rvDecay) X(rvPre) X(rvTone) X(rvLowCut) X(rvMix) X(rvDuck) X(rvDuckRel) X(rvLink) X(wdOn) X(wdAmt) X(wdRate) X(wdLink) X(rsOn) X(rsTune) X(rsMat) X(rsDecay) X(rsBright) X(rsMix) X(rsLink) X(clOn) X(clDrive) X(clHard) X(clLink) X(klOn) X(klDepth) X(klRel) X(klLows) X(klSrc) X(klSens) X(quality)

namespace pid
{
#define X(name) name,
enum Id { CRUCIBLE_PARAM_IDS(X) count };
#undef X
#define X(name) #name,
inline const char* const names[count] = { CRUCIBLE_PARAM_IDS(X) };
#undef X
}

struct MotionData
{
    int kind = 0, n = 16;                 // 0 scalini, 1 curva a 8 punti (vecchia), 2 punti liberi (editor stile Serum)
    float steps[16] = {}, slide[16] = {}, pts[8] = {};
    int np = 0;                           // punti liberi: x 0..1 crescenti, y -1..1, curvatura -1..1
    float px[crucible::kMaxPoints] = {}, py[crucible::kMaxPoints] = {}, pc[crucible::kMaxPoints] = {};
};


// forme pronte dei MOTION
inline constexpr double kEmo[16] = { 5.0, 5.25, 4.4, 4.65, 3.2, 2.87, 3.94, 3.94, 4.3, 1.91, 3.94, 3.94, 1.71, 2.87, 1.91, 1.91 }; // ottave, dallo screech di riferimento
inline constexpr double kEmoSlide[16] = { 0.1, 1.0, 0.1, 1.0, 0.3, 0.1, 0.1, 0.1, 0.1, 0.9, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1 };
inline constexpr double kOct[8] = { 0.0, 1.0, 0.58, 1.58, 1.0, 2.0, 0.58, 0.0 };
// forme a scalini in stile EMO steps (dal 0.9.4), in ottave come kEmo; forme 15-19
inline constexpr double kSt0[16] = { 2, 2.5, 3, 3.5, 4, 4.5, 5, 5.5, 5, 4, 3, 2.5, 2, 1.5, 1, 0.5 }, kSt0S[16] = { 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3 };   // Scream steps
inline constexpr double kSt1[16] = { 4, 1, 4, 1, 4.5, 1, 4.5, 1, 5, 1.5, 5, 1.5, 3, 1, 3, 1 }, kSt1S[16] = { 0.08, 0.08, 0.08, 0.08, 0.08, 0.08, 0.08, 0.08, 0.08, 0.08, 0.08, 0.08, 0.08, 0.08, 0.08, 0.08 };   // Stutter steps
inline constexpr double kSt2[16] = { 0, 0.58, 1, 0.58, 1.58, 1, 2, 1.58, 0, 1, 0.58, 1.58, 1, 2, 2.58, 2 }, kSt2S[16] = { 0.15, 0.15, 0.15, 0.15, 0.15, 0.15, 0.15, 0.15, 0.15, 0.15, 0.15, 0.15, 0.15, 0.15, 0.15, 0.15 };   // Fifth steps
inline constexpr double kSt3[16] = { 3, 3, 4.5, 3, 3, 4.5, 2, 2, 3.5, 2, 2, 3.5, 1, 1, 4, 1 }, kSt3S[16] = { 0.1, 0.1, 0.6, 0.1, 0.1, 0.6, 0.1, 0.1, 0.6, 0.1, 0.1, 0.6, 0.1, 0.1, 0.8, 0.1 };   // Gallop steps
inline constexpr double kSt4[16] = { 0, 0, 0.5, 0.5, 1, 1, 1.5, 1.5, 2, 2, 2.5, 2.5, 3, 3.5, 4, 5 }, kSt4S[16] = { 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5 };   // Riser steps
inline constexpr double kUp[8] = { 0.0, 0.03, 0.1, 0.2, 0.35, 0.55, 0.78, 1.0 };
inline constexpr double kGesture[8] = { 0.0, 0.9, 0.6, -0.3, 0.4, 1.0, 0.7, -0.8 };
inline constexpr double kZap[8] = { 1.0, 0.52, 0.27, 0.14, 0.07, 0.03, 0.01, 0.0 };   // inviluppo: parte in alto e cade sul valore della nota
inline constexpr double kBeats[8] = { 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0 };


// dai valori dei parametri (nell'ordine di pid::Id) ai parametri del motore
inline crucible::Params paramsFromValues (const float* v, const MotionData* md)
{
    crucible::Params p;
    auto d = [v] (pid::Id i) { return (double) v[(size_t) i]; };
    auto n = [v] (pid::Id i) { return (int) std::lround (v[(size_t) i]); };
    p.heat = d (pid::heat); p.temper = d (pid::temper);
    p.waveA = n (pid::waveA); p.ratioA = d (pid::ratioA); p.fineA = d (pid::fineA); p.levelA = d (pid::levelA); p.xA = d (pid::xA); p.yA = d (pid::yA); p.fbA = d (pid::fbA);
    p.waveB = n (pid::waveB); p.ratioB = d (pid::ratioB); p.fineB = d (pid::fineB); p.levelB = d (pid::levelB); p.xB = d (pid::xB); p.yB = d (pid::yB); p.fmBA = d (pid::fmBA);
    p.ratioC = d (pid::ratioC); p.amtC = d (pid::amtC); p.ratioD = d (pid::ratioD); p.amtD = d (pid::amtD); p.fmDecay = d (pid::fmDecay);
    p.forgeType = n (pid::forgeType); p.forgeSend = d (pid::forgeSend); p.forgeDrive = d (pid::forgeDrive); p.forgeParam = d (pid::forgeParam);
    p.forgeFeedback = d (pid::forgeFeedback); p.forgeToA = d (pid::forgeToA); p.forgeLevel = d (pid::forgeLevel);
    p.fA.type = n (pid::fTypeA); p.fA.pos = n (pid::fPosA); p.fA.cutoff = d (pid::fCutA); p.fA.res = d (pid::fResA); p.fA.drive = d (pid::fDriveA);
    p.fA.env = d (pid::fEnvA); p.fA.decay = d (pid::fDecayA); p.fA.key = d (pid::fKeyA); p.fA.fm = d (pid::fFmA); p.fA.mix = d (pid::fMixA);
    p.fB.type = n (pid::fTypeB); p.fB.pos = n (pid::fPosB); p.fB.cutoff = d (pid::fCutB); p.fB.res = d (pid::fResB); p.fB.drive = d (pid::fDriveB);
    p.fB.env = d (pid::fEnvB); p.fB.decay = d (pid::fDecayB); p.fB.key = d (pid::fKeyB); p.fB.fm = d (pid::fFmB); p.fB.mix = d (pid::fMixB);
    p.routing = n (pid::routing);
    p.driveType = n (pid::driveType); p.drive = d (pid::drive); p.driveParam = d (pid::driveParam); p.driveMix = d (pid::driveMix); p.core = d (pid::core);
    p.att = d (pid::att); p.dec = d (pid::dec); p.sus = d (pid::sus); p.rel = d (pid::rel);
    p.unison = n (pid::unison); p.detune = d (pid::detune); p.width = d (pid::width); p.bite = d (pid::bite); p.sub = d (pid::sub); p.drift = d (pid::drift);
    p.bendRange = d (pid::bendRange); p.outGain = std::pow (10.0, d (pid::out) / 20.0); p.horde = d (pid::horde);
    p.pEnvAmt = d (pid::pEnvAmt); p.pEnvTime = d (pid::pEnvTime); p.pEnvCurve = d (pid::pEnvCurve); p.noise = d (pid::noise); p.noiseDec = d (pid::noiseDec); p.levelLock = d (pid::lvlLock) > 0.5;
    p.pressDest = n (pid::pressDest); p.pressAmt = d (pid::pressAmt); p.slideDest = n (pid::slideDest); p.slideAmt = d (pid::slideAmt);
    for (int k = 0; k < crucible::kNumMatrix; ++k)
    {
        const int b = (int) pid::mx1Src + 3 * k;
        p.matrix[k].src = (int) std::lround (v[b]); p.matrix[k].dest = (int) std::lround (v[b + 1]); p.matrix[k].amt = v[b + 2];
    }

    static const pid::Id first[3] = { pid::m1Form, pid::m2Form, pid::m3Form };
    for (int i = 0; i < 3; ++i)
    {
        const int base = (int) first[i];
        auto mv = [v, base] (int off) { return (double) v[(size_t) (base + off)]; };   // ordine: Form Dest Depth Rate Var Shape Accel Retrig Loop
        auto& mo = p.motion[i];
        const int form = (int) std::lround (mv (0));
        mo.dest = (int) std::lround (mv (1)); mo.depth = mv (2);
        mo.beats = kBeats[std::max (0, std::min (7, (int) std::lround (mv (3))))];
        mo.variation = mv (4); mo.shape = mv (5); mo.accel = mv (6); mo.retrig = mv (7) > 0.5; mo.loop = mv (8) > 0.5;
        switch (form)
        {
            case 0: mo.kind = crucible::kMotionSteps; mo.nSteps = 16; for (int k = 0; k < 16; ++k) { mo.steps[k] = kEmo[k] / 6.0; mo.slide[k] = kEmoSlide[k]; } break;
            case 1: mo.kind = crucible::kMotionSteps; mo.nSteps = 8; for (int k = 0; k < 8; ++k) { mo.steps[k] = kOct[k] / 6.0; mo.slide[k] = 0.15; } break;
            case 2: mo.kind = crucible::kMotionCurve; for (int k = 0; k < 8; ++k) mo.pts[k] = kUp[k]; break;
            case 3: mo.kind = crucible::kMotionCurve; for (int k = 0; k < 8; ++k) mo.pts[k] = -kUp[k]; break;
            case 4: mo.kind = crucible::kMotionCurve; for (int k = 0; k < 8; ++k) mo.pts[k] = kGesture[k]; break;
            case 5: mo.kind = crucible::kMotionSiren; break;
            case 8: case 9: case 10: case 11: case 12: mo.kind = crucible::kMotionLfo; mo.lfo = form - 8; break;   // Sine, Triangle, Saw Up, Saw Down, Square
            case 13: mo.kind = crucible::kMotionRandom; mo.smooth = false; break;                                 // S&H
            case 14: mo.kind = crucible::kMotionRandom; mo.smooth = true; break;                                  // Smooth Random
            case 7: mo.kind = crucible::kMotionCurve; for (int k = 0; k < 8; ++k) mo.pts[k] = kZap[k]; break;
            case 15: mo.kind = crucible::kMotionSteps; mo.nSteps = 16; for (int k = 0; k < 16; ++k) { mo.steps[k] = kSt0[k] / 6.0; mo.slide[k] = kSt0S[k]; } break;
            case 16: mo.kind = crucible::kMotionSteps; mo.nSteps = 16; for (int k = 0; k < 16; ++k) { mo.steps[k] = kSt1[k] / 6.0; mo.slide[k] = kSt1S[k]; } break;
            case 17: mo.kind = crucible::kMotionSteps; mo.nSteps = 16; for (int k = 0; k < 16; ++k) { mo.steps[k] = kSt2[k] / 6.0; mo.slide[k] = kSt2S[k]; } break;
            case 18: mo.kind = crucible::kMotionSteps; mo.nSteps = 16; for (int k = 0; k < 16; ++k) { mo.steps[k] = kSt3[k] / 6.0; mo.slide[k] = kSt3S[k]; } break;
            case 19: mo.kind = crucible::kMotionSteps; mo.nSteps = 16; for (int k = 0; k < 16; ++k) { mo.steps[k] = kSt4[k] / 6.0; mo.slide[k] = kSt4S[k]; } break;
            default: // disegnato a mano
                if (md[i].kind == 2 && md[i].np >= 2)
                {
                    mo.kind = crucible::kMotionPoints; mo.np = std::min (md[i].np, crucible::kMaxPoints);
                    double last = 0.0;
                    for (int k = 0; k < mo.np; ++k)
                    {
                        last = std::max (last, std::min (1.0, std::max (0.0, (double) md[i].px[k])));   // x sempre crescente
                        mo.px[k] = last; mo.py[k] = std::max (-1.0, std::min (1.0, (double) md[i].py[k])); mo.pc[k] = std::max (-1.0, std::min (1.0, (double) md[i].pc[k]));
                    }
                    mo.px[0] = 0.0; mo.px[mo.np - 1] = 1.0;
                    break;
                }
                mo.kind = md[i].kind == 1 ? crucible::kMotionCurve : crucible::kMotionSteps;
                mo.nSteps = std::max (1, std::min (16, md[i].n));
                for (int k = 0; k < 16; ++k) { mo.steps[k] = md[i].steps[k]; mo.slide[k] = md[i].slide[k]; }
                for (int k = 0; k < 8; ++k) mo.pts[k] = md[i].pts[k];
                break;
        }
    }
    return p;
}

inline crucible::FxParams fxFromValues (const float* v, const int* order)
{
    crucible::FxParams q;
    auto d = [v] (pid::Id i) { return (double) v[(size_t) i]; };
    auto on = [v] (pid::Id i) { return v[(size_t) i] > 0.5f; };
    auto n = [v] (pid::Id i) { return (int) std::lround (v[(size_t) i]); };
    for (int i = 0; i < crucible::kNumFx; ++i) q.order[i] = std::max (0, std::min ((int) crucible::kNumFx - 1, order[i]));
    q.heat = d (pid::heat);
    q.sqOn = on (pid::sqOn); q.sqAmt = d (pid::sqAmt); q.sqSpeed = d (pid::sqSpeed); q.sqBright = d (pid::sqBright); q.sqLink = d (pid::sqLink);
    q.shOn = on (pid::shOn); q.shHz = d (pid::shHz); q.shMix = d (pid::shMix); q.shSpread = on (pid::shSpread); q.shLink = d (pid::shLink);
    static const double chB[4] = { 0.125, 0.25, 0.5, 1.0 }, ecB[6] = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0 };
    q.chOn = on (pid::chOn); q.chPattern = n (pid::chPattern); q.chDepth = d (pid::chDepth); q.chSmooth = d (pid::chSmooth); q.chBeats = chB[std::max (0, std::min (3, n (pid::chRate)))]; q.chLink = d (pid::chLink);
    q.ecOn = on (pid::ecOn); q.ecBeats = ecB[std::max (0, std::min (5, n (pid::ecRate)))]; q.ecFeedback = d (pid::ecFeedback); q.ecBurn = d (pid::ecBurn); q.ecTone = d (pid::ecTone); q.ecMix = d (pid::ecMix);
    q.ecDuck = d (pid::ecDuck); q.ecDuckRel = d (pid::ecDuckRel); q.ecPing = on (pid::ecPing); q.ecLink = d (pid::ecLink);
    q.rvOn = on (pid::rvOn); q.rvType = n (pid::rvType); q.rvSize = d (pid::rvSize); q.rvDecay = d (pid::rvDecay); q.rvPre = d (pid::rvPre); q.rvTone = d (pid::rvTone); q.rvLowCut = d (pid::rvLowCut);
    q.rvMix = d (pid::rvMix); q.rvDuck = d (pid::rvDuck); q.rvDuckRel = d (pid::rvDuckRel); q.rvLink = d (pid::rvLink);
    q.wdOn = on (pid::wdOn); q.wdAmt = d (pid::wdAmt); q.wdRate = d (pid::wdRate); q.wdLink = d (pid::wdLink);
    q.rsOn = on (pid::rsOn); q.rsTune = d (pid::rsTune); q.rsMat = (int) std::lround (d (pid::rsMat)); q.rsDecay = d (pid::rsDecay); q.rsBright = d (pid::rsBright); q.rsMix = d (pid::rsMix); q.rsLink = d (pid::rsLink);
    q.clOn = on (pid::clOn); q.clDrive = d (pid::clDrive); q.clHard = d (pid::clHard); q.clLink = d (pid::clLink);
    q.klOn = on (pid::klOn); q.klDepth = d (pid::klDepth); q.klRel = d (pid::klRel); q.klLows = d (pid::klLows); q.klSrc = (int) std::lround (d (pid::klSrc)); q.klSens = d (pid::klSens);
    return q;
}

