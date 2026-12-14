// CRUCIBLE - motore di sintesi (senza dipendenze da JUCE, cosi si prova da solo).
// FM a 4 oscillatori (A, B principali con XY phase distortion; C, D modulatori) con la
// distorsione FORGE dentro la matrice FM, due filtri spostabili prima / dentro / dopo
// la distorsione, DRIVE con mix parallelo e CORE (fondamentale pulito), macro HEAT e TEMPER.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace crucible
{
static constexpr double kTwoPi = 6.283185307179586;
static constexpr double kPi = 3.141592653589793;
static constexpr int kMaxVoices = 8;
static constexpr int kMaxUnison = 5;
static constexpr int kCtl = 32;        // campioni sovracampionati tra un aggiornamento di controllo e l'altro
static constexpr int kCombSize = 8192; // potenza di 2

enum Wave { kSine = 0, kSaw, kXY };
enum FiltType { kOff = 0, kLP12, kLadder, kBP, kHP, kNotch, kCombPlus, kCombMinus, kPhaser, kRing, kVox, kNumFiltTypes };
enum FiltPos { kPre = 0, kLoop, kPost };
enum DistType { kTube = 0, kFold, kClip, kDiode, kRectify, kLoFi, kHarmonic, kBias, kMelt, kNumDistTypes };

enum MotionKind { kMotionSteps = 0, kMotionCurve, kMotionSiren, kMotionLfo, kMotionRandom, kMotionPoints };
enum LfoShape { kLfoSine = 0, kLfoTriangle, kLfoSawUp, kLfoSawDown, kLfoSquare };
constexpr int kMaxPoints = 32;
enum MotionDest { kDestOff = 0, kDestPitch, kDestRatioA, kDestRatioB, kDestFmBA, kDestXA, kDestYA, kDestXB, kDestYB, kDestCutA, kDestCutB, kDestHeat, kDestDrive, kDestForgeDrive, kDestLevelB, kDestEchoMix, kDestReverbMix, kDestSquash, kDestShift, kDestTemper, kNumDests };

// MOTION: un movimento che riparte a ogni nota (o gira libero) e muove una destinazione.
// matrice di modulazione libera (stile Serum): sorgente -> destinazione, quantita
enum MatrixSource { kSrcOff = 0, kSrcMotion1, kSrcMotion2, kSrcMotion3, kSrcPressure, kSrcSlide, kSrcVelocity, kSrcKey, kSrcRandom, kSrcModWheel, kNumSources };
constexpr int kNumMatrix = 8;
struct MatrixSlot { int src = kSrcOff, dest = 0; double amt = 0; };

struct Motion
{
    int kind = kMotionSteps, dest = kDestOff, nSteps = 16;
    double depth = 0;        // -1..1
    double beats = 0.25;     // STEPS: durata di uno step; CURVE: durata totale; SIREN: durata di un ciclo (in battiti)
    double variation = 0;    // ogni nota leggermente diversa
    double shape = 0.3;      // SIREN: da morbida a squadrata
    double accel = 0;        // SIREN: ottave di velocita in piu per battuta
    bool retrig = true, loop = true;
    double steps[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    double slide[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    double pts[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    int lfo = kLfoSine;      // LFO: forma classica (SQUARE: SHAPE = larghezza dell'impulso)
    bool smooth = false;     // RANDOM: false = sample & hold a gradini, true = random morbido
    int np = 0;              // POINTS (editor stile Serum): punti x 0..1 crescenti, y -1..1, curvatura del tratto che parte dal punto -1..1
    double px[kMaxPoints] = {}, py[kMaxPoints] = {}, pc[kMaxPoints] = {};
};

// valore di una curva a punti in u (0..1): curvatura esponenziale per tratto, come gli editor di LFO a punti
inline double evalPoints (const Motion& mo, double u) noexcept
{
    const int n = mo.np;
    if (n <= 0) return 0.0;
    if (n == 1 || u <= mo.px[0]) return mo.py[0];
    if (u >= mo.px[n - 1]) return mo.py[n - 1];
    int i = 0; while (i < n - 2 && u >= mo.px[i + 1]) ++i;
    const double dx = mo.px[i + 1] - mo.px[i];
    if (dx <= 1e-9) return mo.py[i + 1];
    double t = (u - mo.px[i]) / dx;
    const double c = mo.pc[i];
    if (std::abs (c) > 1e-4) { const double k = c * 10.0; t = (std::exp (k * t) - 1.0) / (std::exp (k) - 1.0); }
    return mo.py[i] + (mo.py[i + 1] - mo.py[i]) * t;
}
// numero pseudo-casuale -1..1 da un intero (stesso valore per tutte le voci a parita di ingresso)
inline double hashUnit (uint64_t x) noexcept
{
    x ^= x >> 33; x *= 0xff51afd7ed558ccdULL; x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ULL; x ^= x >> 33;
    return (double) (x >> 11) / 9007199254740992.0 * 2.0 - 1.0;
}

struct FilterParams
{
    int type = kOff, pos = kPre;
    double cutoff = 1000, res = 0.4, drive = 1, env = 0, decay = 0.15, key = 0.5, fm = 0, mix = 1;
};

struct Params
{
    int waveA = kSine, waveB = kSine;
    double ratioA = 1, fineA = 0, levelA = 0.7, xA = 0, yA = 0;
    double ratioB = 2, fineB = 0, levelB = 0, xB = 0, yB = 0;
    double fmBA = 1.0, fbA = 0.3;
    double ratioC = 3, amtC = 0, ratioD = 1, amtD = 0; // C modula B, D modula A
    double fmDecay = 0;                                 // 0 = indice FM fisso
    int forgeType = kTube;
    double forgeSend = 0.5, forgeDrive = 2, forgeFeedback = 0, forgeToA = 0.3, forgeLevel = 0.4, forgeParam = 0.5;
    FilterParams fA, fB;
    int routing = 0; // 0 serie, 1 parallelo (se i due filtri sono nella stessa posizione)
    int driveType = kTube;
    double drive = 1.5, driveMix = 1, driveParam = 0, core = 0;
    double heat = 0.5, temper = 0;
    double att = 0.002, dec = 0.3, sus = 0.8, rel = 0.05;
    int unison = 1;
    double detune = 12, width = 0.6, bite = 0, sub = 0, drift = 0.3;
    double pEnvAmt = 0, pEnvTime = 0.2, pEnvCurve = 0.6;
    double noise = 0, noiseDec = 0.15;   // NOISE: rumore bianco prima dei filtri, con il suo decadimento (rullanti, charleston, clap)   // inviluppo di pitch: parte a pEnvAmt semitoni dalla nota e ci cade sopra in pEnvTime secondi
    double bendRange = 12, outGain = 1;
    Motion motion[3];
    double horde = 0; // ogni voce dell'unison esegue i MOTION a modo suo
    // espressione per nota (MPE) o globale: pressione e slide muovono una destinazione
    int pressDest = kDestHeat, slideDest = kDestOff;
    double pressAmt = 0.5, slideAmt = 0.5, mpeBendRange = 48;
    MatrixSlot matrix[kNumMatrix];
};

// ---------- matematica veloce ----------
inline double ffloor (double x) noexcept { const double t = (double) (long long) x; return t > x ? t - 1.0 : t; }
inline double fastSinTurn (double p) noexcept // seno di una fase espressa in giri
{
    double x = p - ffloor (p + 0.5);
    if (x > 0.25) x = 0.5 - x; else if (x < -0.25) x = -0.5 - x;
    const double y = kTwoPi * x, y2 = y * y;
    return y * (1 + y2 * (-1.0 / 6 + y2 * (1.0 / 120 + y2 * (-1.0 / 5040 + y2 * (1.0 / 362880)))));
}
inline double fastTanh (double x) noexcept
{
    if (x > 4.6) return 1;
    if (x < -4.6) return -1;
    const double a = x * x;
    return x * (135135 + a * (17325 + a * (378 + a))) / (135135 + a * (62370 + a * (3150 + a * 28)));
}
inline double tanApprox (double x) noexcept { const double a = x * x; return x * (1 + a * (1.0 / 3 + a * (2.0 / 15 + a * 17.0 / 315))); }
inline double clampd (double v, double lo, double hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }

struct Rng
{
    uint32_t s = 1;
    double next() noexcept { s = s * 1664525u + 1013904223u; return ((s >> 8) / 16777216.0) * 2 - 1; }
};

struct Biquad
{
    double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (double fc, double fs, bool hp) noexcept
    {
        const double w = kTwoPi * fc / fs, c = std::cos (w), s = std::sin (w), al = s / (2 * 0.70710678), a0 = 1 + al;
        if (hp) { b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; }
        else    { b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0;  b2 = b0; }
        a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
    void reset() noexcept { z1 = z2 = 0; }
    double tick (double x) noexcept { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};

// ---------- distorsioni (le stesse per FORGE e DRIVE) ----------
struct DistState { double hold = 0; int cnt = 0; };

inline double distort (DistState& ds, double x, double d, int type, double p, double fundTurn, double fs) noexcept
{
    if (d < 1e-4) return x;
    double z;
    switch (type)
    {
        case kFold:    return fastSinTurn (d * x / kTwoPi);
        case kClip:    z = d * x; return z > 1 ? 1 : (z < -1 ? -1 : z);
        case kDiode:   { z = d * x; const double t = fastTanh (z); return z / (1 + std::abs (z)) + 0.3 * fastTanh (3 * z) * std::abs (t); }
        case kRectify: z = fastTanh (d * x); return (1 - p) * z + p * (2 * std::abs (z) - 0.64);
        case kLoFi:
        {
            z = fastTanh (d * x);
            if (ds.cnt <= 0) { const double q = std::pow (2.0, 16 - 13 * p); ds.hold = ffloor (z * q + 0.5) / q; ds.cnt = 1 + (int) (p * p * 300 * fs / 384000.0); }
            ds.cnt--; return ds.hold;
        }
        case kHarmonic:
        {
            z = fastTanh (0.8 * d * x); const double z2 = z * z;
            const double T2 = 2 * z2 - 1, T3 = z * (4 * z2 - 3), T4 = 8 * z2 * z2 - 8 * z2 + 1, T5 = z * (16 * z2 * z2 - 20 * z2 + 5);
            const double h2 = 0.8 * (1 - p), h3 = 0.8 * p, h4 = 0.3 * (1 - p), h5 = 0.3 * p;
            return (z + h2 * T2 + h3 * T3 + h4 * T4 + h5 * T5) / (1 + h2 + h3 + h4 + h5);
        }
        case kBias:
        {
            const double b = 0.8 * p; z = fastTanh (d * (x + b)) - fastTanh (d * b);
            const double gt = 0.15 * p + 1e-6; if (std::abs (x) < gt) z *= std::abs (x) / gt; return z;
        }
        case kMelt:
        {
            const double m = 0.5 + 0.5 * fastSinTurn (fundTurn * (1 + ffloor (p * 3.99)));
            return (1 - m) * fastTanh (d * x) + m * fastSinTurn (1.3 * d * x / kTwoPi);
        }
        default: // tube: p sfuma verso il wavefold
        {
            const double t = fastTanh (d * x);
            return p > 1e-4 ? (1 - p) * t + p * fastSinTurn (d * x / kTwoPi) : t;
        }
    }
}

// ---------- filtri ----------
static constexpr double kFormF[5][3] = { { 800, 1150, 2900 }, { 400, 1700, 2600 }, { 290, 2200, 3000 }, { 450, 800, 2830 }, { 325, 700, 2530 } };

struct FiltCoef { double g = 0, gl = 0, per = 100, ap = 0, inc = 0, vg[3] = { 0, 0, 0 }, inv = 1, vinv[3] = { 1, 1, 1 }; };   // inv = 1/(1+2Rg+g^2), calcolato una volta sola

struct FiltState
{
    double lp = 0, bp = 0, s[4] = { 0, 0, 0, 0 }, ts[4] = { 0, 0, 0, 0 }, vl[3] = { 0, 0, 0 }, vb[3] = { 0, 0, 0 }, ap[6] = { 0, 0, 0, 0, 0, 0 }, fbk = 0, rph = 0;
    std::vector<float> cb; int cw = 0;
    void reset() noexcept
    {
        lp = bp = fbk = rph = 0; cw = 0;
        for (auto& v : s) v = 0;
        for (auto& v : ts) v = 0;
        for (auto& v : vl) v = 0;
        for (auto& v : vb) v = 0;
        for (auto& v : ap) v = 0;
        if (! cb.empty()) std::fill (cb.begin(), cb.end(), 0.0f);
    }
};

inline void filtCoef (FiltCoef& c, int type, double fc, double fs, double res) noexcept
{
    fc = clampd (fc, 20.0, 0.2 * fs);
    switch (type)
    {
        case kLadder: c.gl = 1 - std::exp (-kTwoPi * fc / fs); break;
        case kCombPlus: case kCombMinus: c.per = clampd (fs / fc, 2.0, (double) (kCombSize - 4)); break;
        case kPhaser: { const double tt = tanApprox (kPi * fc / fs); c.ap = (tt - 1) / (tt + 1); break; }
        case kRing: c.inc = fc / fs; break;
        case kVox:
        {
            const double v = 4 * clampd (std::log2 (std::max (fc, 100.0) / 200.0) / 5.0, 0.0, 1.0);
            int v0 = (int) v; if (v0 > 3) v0 = 3; const double vf = v - v0;
            const double R = 1.0 - 0.98 * (0.6 + 0.4 * res);
            for (int q = 0; q < 3; ++q) { c.vg[q] = tanApprox (kPi * (kFormF[v0][q] * (1 - vf) + kFormF[v0 + 1][q] * vf) / fs); c.vinv[q] = 1.0 / (1 + 2 * R * c.vg[q] + c.vg[q] * c.vg[q]); }
            break;
        }
        default: { c.g = tanApprox (kPi * fc / fs); const double R = 1.0 - 0.97 * res; c.inv = 1.0 / (1 + 2 * R * c.g + c.g * c.g); break; }
    }
}

inline double filtTick (FiltState& st, const FiltCoef& c, int type, double x, double res, double drive) noexcept
{
    if (drive > 1.001) x = fastTanh (drive * x) / fastTanh (drive);
    switch (type)
    {
        case kLadder:
        {
            const double g = c.gl, k = 4.2 * res, in = x - k * st.s[3];
            // una sola saturazione, sull'ingresso con il ritorno: gli stadi restano lineari (costa meno di meta)
            st.s[0] += g * (fastTanh (in) - st.s[0]);
            st.s[1] += g * (st.s[0] - st.s[1]);
            st.s[2] += g * (st.s[1] - st.s[2]);
            st.s[3] += g * (st.s[2] - st.s[3]);
            return st.s[3] * (1 + 0.6 * k);
        }
        case kCombPlus: case kCombMinus:
        {
            double rp = st.cw - c.per; if (rp < 0) rp += kCombSize;
            const int i0 = (int) rp; const double fr = rp - i0;
            const double d = st.cb[(size_t) (i0 & (kCombSize - 1))] * (1 - fr) + st.cb[(size_t) ((i0 + 1) & (kCombSize - 1))] * fr;
            const double y = x + (type == kCombPlus ? 0.97 : -0.97) * res * d;
            st.cb[(size_t) st.cw] = (float) fastTanh (y); st.cw = (st.cw + 1) & (kCombSize - 1);
            return y * (1 - 0.5 * res);
        }
        case kPhaser:
        {
            double y = x + 0.92 * res * st.fbk;
            for (int q = 0; q < 6; ++q) { const double yy = c.ap * y + st.ap[q]; st.ap[q] = y - c.ap * yy; y = yy; }
            st.fbk = fastTanh (y); return 0.5 * (x + y) * (1 + res);
        }
        case kRing:
            st.rph += c.inc; st.rph -= ffloor (st.rph);
            return x * ((1 - res) * 0.5 + (0.5 + 0.5 * res) * fastSinTurn (st.rph)) * 1.4;
        case kVox:
        {
            const double R = 1.0 - 0.98 * (0.6 + 0.4 * res); double acc = 0;
            for (int q = 0; q < 3; ++q)
            {
                const double g = c.vg[q], hh = (x - (2 * R + g) * st.vb[q] - st.vl[q]) * c.vinv[q];
                const double bb = g * hh + st.vb[q]; st.vb[q] = g * hh + bb; const double ll = g * bb + st.vl[q]; st.vl[q] = g * bb + ll;
                acc += (q == 2 ? 2.0 : 1.0) * bb * 2 * R * 3.0;
            }
            return acc;
        }
        default:
        {
            const double g = c.g, R = 1.0 - 0.97 * res;
            const double hp = (x - (2 * R + g) * st.bp - st.lp) * c.inv;
            const double b = g * hp + st.bp; st.bp = g * hp + b; const double l = g * b + st.lp; st.lp = g * b + l;
            if (type == kLP12) return l;
            if (type == kBP) return b * 2 * R * 1.5;
            if (type == kHP) return hp;
            return x - 2 * R * b;
        }
    }
}

// oscillatore XY a phase distortion: X piega la fase, Y aggiunge il ciclo risonante
inline double oscXY (double phase, double x, double y) noexcept
{
    const double p = phase - ffloor (phase);
    if (x < 1e-4 && y < 1e-4) return fastSinTurn (p);
    const double d = 0.5 - 0.47 * x, w = p < d ? 0.5 * p / d : 0.5 + 0.5 * (p - d) / (1 - d);
    const double base = fastSinTurn (w);
    if (y < 1e-4) return base;
    return (1 - y) * base + y * (1 - p) * fastSinTurn (w * (1 + 7 * y)) * 1.6;
}
inline double oscWave (int wave, double phase, double x, double y) noexcept
{
    if (wave == kSaw) { const double p = phase - ffloor (phase); return 2 * p - 1; }
    if (wave == kXY) return oscXY (phase, x, y);
    return fastSinTurn (phase);
}

// ---------- una voce dell'unison ----------
struct Strand
{
    bool active = false;
    int stage = 0; double env = 0;                     // 0 attacco, 1 decadimento/sustain, 2 rilascio
    double note = 60, vel = 1, cents = 0, idxv = 1, gl = 0.7, gr = 0.7;
    double ph[4] = { 0, 0, 0, 0 }, pc = 0, y[4] = { 0, 0, 0, 0 }, yp[4] = { 0, 0, 0, 0 }, F = 0, Fp = 0;
    double eNoise = 1, eBiteP = 1, eBiteM = 1, eBiteN = 1, eIdx = 1, eFA = 1, eFB = 1; // inviluppi esponenziali
    FiltState fsA, fsB; FiltCoef cA, cB; DistState dF, dD;
    double rin = 1e-4, rout = 1e-4, ag = 1, agT = 1, dcx = 0, dcy = 0;
    Biquad cl1, cl2, ch1, ch2, sh1, sh2;
    Rng noise;
    // valori di controllo (aggiornati ogni kCtl campioni)
    double inc[4] = { 0, 0, 0, 0 }, incC = 0, fcA = 1000, fcB = 1000, freq = 440;
    int ch = 0; double press = 0, slide = 0, rnd = 0; uint64_t noteId = 0;
    double tSec = 0, tBeats = 0, sirenPh[3] = { 0, 0, 0 }, mvar[3][16], hordeRate = 1, hordeDepth = 1, mod[kNumDests];

    void start (double n, double v, double centsIn, double pan, double unisonGain, uint32_t seed, const Params& p) noexcept
    {
        Rng r; r.s = seed;
        note = n; vel = v; cents = r.next() * 8 * p.drift + centsIn; idxv = 1 + r.next() * 0.08 * p.drift;
        for (auto& v2 : ph) v2 = std::abs (r.next()); // fasi libere come nel prototipo: ogni nota leggermente diversa
        { Rng rr; rr.s = seed ^ 0x9E3779B9u; rnd = rr.next(); }   // sorgente Random della matrice: generatore a parte, cosi i suoni gia fatti non cambiano
        pc = 0;
        for (int i = 0; i < 4; ++i) y[i] = yp[i] = 0;
        F = Fp = 0; stage = 0; env = 0; active = true;
        eNoise = eBiteP = eBiteM = eBiteN = eIdx = eFA = eFB = 1;
        fsA.reset(); fsB.reset(); dF = DistState(); dD = DistState();
        rin = rout = 1e-4; ag = 1; agT = 1; dcx = dcy = 0;
        cl1.reset(); cl2.reset(); ch1.reset(); ch2.reset(); sh1.reset(); sh2.reset();
        noise.s = seed ^ 0x9e3779b9u;
        gl = std::cos ((pan + 1) * kPi / 4) * unisonGain; gr = std::sin ((pan + 1) * kPi / 4) * unisonGain;
        tBeats = 0; tSec = 0; press = 0; slide = 0;
        for (int k = 0; k < 3; ++k) { sirenPh[k] = 0; for (int j = 0; j < 16; ++j) mvar[k][j] = r.next(); }
        hordeRate = 1 + 0.3 * p.horde * r.next(); hordeDepth = 1 + 0.25 * p.horde * r.next();
        for (auto& m : mod) m = 0;
    }
};

struct Voice { bool active = false; int note = -1; uint64_t age = 0; bool held = false; };

// ---------- motore ----------
class Engine
{
public:
    // quality: 0 = Eco (meta sovracampionamento, meta CPU), 1 = High
    void prepare (double sampleRate, int quality = 1)
    {
        sr = sampleRate; os = sampleRate > 50000.0 ? 2 : 4;
        if (quality == 0) os = std::max (1, os / 2);
        curQuality = quality;
#ifdef CRUCIBLE_FORCE_OS
        os = CRUCIBLE_FORCE_OS;
#endif
        fs = sr * os;
        for (auto& s : strands) { s.fsA.cb.assign ((size_t) kCombSize, 0.0f); s.fsB.cb.assign ((size_t) kCombSize, 0.0f); s.active = false; }
        for (auto& v : voices) v = Voice();
        designDecimator();
        histL.assign ((size_t) kTaps, 0.0); histR.assign ((size_t) kTaps, 0.0); histPos = 0;
        bufL.assign ((size_t) (64 * 8), 0.0); bufR.assign ((size_t) (64 * 8), 0.0);
        sm = p; ctlCount = 0; counter = 0;
    }
    void setParams (const Params& np) noexcept { p = np; }
    int quality() const noexcept { return curQuality; }
    // canale 0 = globale (o canale master MPE); 1..16 = espressione della singola nota (MPE)
    void setPitchBend (double normalised, int channel = 0) noexcept { chBend[channel & 31] = normalised; }
    void setPressure (double v, int channel = 0) noexcept { chPress[channel & 31] = clampd (v, 0.0, 1.0); }
    void setSlide (double v, int channel = 0) noexcept { chSlide[channel & 31] = clampd (v, 0.0, 1.0); }
    void setModWheel (double v) noexcept { modWheel = clampd (v, 0.0, 1.0); }
    void setTempo (double beatsPerMinute) noexcept { bpm = clampd (beatsPerMinute, 20.0, 400.0); }

    void noteOn (int note, double vel, int channel = 0) noexcept
    {
        int vi = -1; uint64_t oldest = UINT64_MAX;
        for (int i = 0; i < kMaxVoices; ++i) if (! voiceSounding (i)) { vi = i; break; }
        if (vi < 0) for (int i = 0; i < kMaxVoices; ++i) if (voices[i].age < oldest) { oldest = voices[i].age; vi = i; }
        voices[vi].active = true; voices[vi].note = note; voices[vi].held = true; voices[vi].age = ++counter;
        const int U = std::max (1, std::min (kMaxUnison, p.unison));
        const double ug = 1.0 / std::sqrt ((double) U);
        for (int u = 0; u < kMaxUnison; ++u)
        {
            auto& s = strands[(size_t) (vi * kMaxUnison + u)];
            if (u >= U) { s.active = false; continue; }
            const double x = U > 1 ? (double) u / (U - 1) * 2 - 1 : 0;
            s.start (note, vel, x * p.detune, x * p.width, ug, (uint32_t) (counter * 7919u + (uint32_t) note * 31u + (uint32_t) u * 104729u), p);
            s.ch = channel & 31; s.noteId = counter;
            if (u == 0) { auto& vp = vpost[vi]; for (int c = 0; c < 2; ++c) { vp.ch1[c].reset(); vp.ch2[c].reset(); vp.cl1[c].reset(); vp.cl2[c].reset(); vp.sh1[c].set (110.0, fs, true); vp.sh2[c] = vp.sh1[c]; vp.sh1[c].reset(); vp.sh2[c].reset(); } }   // uguale per tutte le voci dell'unison della stessa nota
            if (u == 0) leadStrand = vi * kMaxUnison;
            s.sh1.set (110.0, fs, true); s.sh2 = s.sh1; s.sh1.reset(); s.sh2.reset();
            control (s);
        }
    }
    void noteOff (int note) noexcept
    {
        for (int i = 0; i < kMaxVoices; ++i)
            if (voices[i].active && voices[i].held && voices[i].note == note)
            {
                voices[i].held = false;
                for (int u = 0; u < kMaxUnison; ++u) { auto& s = strands[(size_t) (i * kMaxUnison + u)]; if (s.active) s.stage = 2; }
            }
    }
    void allNotesOff() noexcept { for (int n = 0; n < 128; ++n) noteOff (n); }
    // movimento dei MOTION destinato agli effetti (che sono globali): si prende dalla nota piu recente
    double fxMod (int k) const noexcept { return fxModOut[k & 3]; }
    // frequenza della nota piu recente (per il RESONATOR); resta l'ultima quando non suona niente
    double leadHz() noexcept
    {
        if (leadStrand >= 0 && strands[(size_t) leadStrand].active) lastLeadHz = 440.0 * std::pow (2.0, (strands[(size_t) leadStrand].note - 69.0) / 12.0);
        return lastLeadHz;
    }
    int activeVoices() const noexcept { int c = 0; for (int i = 0; i < kMaxVoices; ++i) if (voiceSounding (i)) ++c; return c; }
    int activeStrands() const noexcept { int c = 0; for (const auto& s : strands) if (s.active) ++c; return c; }   // voci vere: note x copie dell'unison

    // scrive n campioni stereo alla frequenza dell'host
    void render (float* outL, float* outR, int n)
    {
        int done = 0;
        while (done < n)
        {
            const int chunk = std::min (64, n - done), osn = chunk * os;
            if ((int) bufL.size() < osn) { bufL.resize ((size_t) osn); bufR.resize ((size_t) osn); }
            std::fill (bufL.begin(), bufL.begin() + osn, 0.0); std::fill (bufR.begin(), bufR.begin() + osn, 0.0);
            int pos = 0;
            while (pos < osn)
            {
                if (ctlCount <= 0) { smooth(); freeBeats += kCtl / fs * bpm / 60.0; for (auto& s : strands) if (s.active) control (s); blockCoefs(); ctlCount = kCtl; }
                const int run = std::min (ctlCount, osn - pos);
                if ((sm.core > 0 || sm.sub > 0) && sm.horde < 1e-6) for (int v = 0; v < kMaxVoices; ++v) runVoicePost (v, bufL.data() + pos, bufR.data() + pos, run);
                else for (auto& s : strands) if (s.active) runStrand<false> (s, bufL.data() + pos, bufR.data() + pos, run);
                pos += run; ctlCount -= run;
            }
            for (int i = 0; i < chunk; ++i)
            {
                for (int k = 0; k < os; ++k)
                {
                    histL[(size_t) histPos] = bufL[(size_t) (i * os + k)]; histR[(size_t) histPos] = bufR[(size_t) (i * os + k)];
                    histPos = (histPos + 1) % kTaps;
                }
                double aL = 0, aR = 0; int idx = histPos;
                for (int t = 0; t < kTaps; ++t) { aL += fir[(size_t) t] * histL[(size_t) idx]; aR += fir[(size_t) t] * histR[(size_t) idx]; if (++idx == kTaps) idx = 0; }
                outL[done + i] = (float) (aL * sm.outGain); outR[done + i] = (float) (aR * sm.outGain);
            }
            for (int i = 0; i < kMaxVoices; ++i) if (voices[i].active && ! voiceSounding (i)) voices[i].active = false;
            if (leadStrand >= 0 && ! strands[(size_t) leadStrand].active) { leadStrand = -1; for (auto& m : fxModOut) m = 0; }
            done += chunk;
        }
    }

private:
    static constexpr int kTaps = 127;
    double sr = 48000, fs = 192000; int os = 4, curQuality = 1;
    double fxModOut[4] = { 0, 0, 0, 0 }, lastLeadHz = 110.0; int leadStrand = -1;
    Params p, sm; double bpm = 120, freeBeats = 0, chBend[32] = {}, chPress[32] = {}, chSlide[32] = {}, modWheel = 0;
    Voice voices[kMaxVoices];
    std::array<Strand, kMaxVoices * kMaxUnison> strands;
    std::vector<double> bufL, bufR, histL, histR, fir; int histPos = 0, ctlCount = 0; uint64_t counter = 0;

    bool voiceSounding (int i) const noexcept
    {
        for (int u = 0; u < kMaxUnison; ++u) if (strands[(size_t) (i * kMaxUnison + u)].active) return true;
        return false;
    }
    static double bessel0 (double x) noexcept { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }
    void designDecimator()
    {
        fir.assign ((size_t) kTaps, 0.0);
        const double fc = 0.46 / os, beta = 8.0, M = kTaps - 1; double sum = 0;
        for (int i = 0; i < kTaps; ++i)
        {
            const double m = i - M / 2, sinc = std::abs (m) < 1e-9 ? 2 * fc : std::sin (kTwoPi * fc * m) / (kPi * m);
            const double r = 2 * i / M - 1, w = bessel0 (beta * std::sqrt (std::max (0.0, 1 - r * r))) / bessel0 (beta);
            fir[(size_t) i] = sinc * w; sum += fir[(size_t) i];
        }
        for (auto& c : fir) c /= sum;
    }
    void smooth() noexcept
    {
        const double a = 1 - std::exp (-kCtl / (0.006 * fs));
        Params t = p; // i valori discreti passano subito, quelli continui scivolano
        auto sl = [a] (double& cur, double target) { cur += (target - cur) * a; };
        double heat = sm.heat, temper = sm.temper, cA = sm.fA.cutoff, cB = sm.fB.cutoff, drive = sm.drive, mix = sm.driveMix, core = sm.core,
               lA = sm.levelA, lB = sm.levelB, fmBA = sm.fmBA, fbA = sm.fbA, fl = sm.forgeLevel, fd = sm.forgeDrive, fta = sm.forgeToA, og = sm.outGain,
               xA = sm.xA, yA = sm.yA, xB = sm.xB, yB = sm.yB, rA = sm.fA.res, rB = sm.fB.res, sub = sm.sub, fs2 = sm.forgeSend;
        sl (heat, p.heat); sl (temper, p.temper); sl (drive, p.drive); sl (mix, p.driveMix); sl (core, p.core); sl (lA, p.levelA); sl (lB, p.levelB);
        sl (fmBA, p.fmBA); sl (fbA, p.fbA); sl (fl, p.forgeLevel); sl (fd, p.forgeDrive); sl (fta, p.forgeToA); sl (og, p.outGain);
        sl (xA, p.xA); sl (yA, p.yA); sl (xB, p.xB); sl (yB, p.yB); sl (rA, p.fA.res); sl (rB, p.fB.res); sl (sub, p.sub); sl (fs2, p.forgeSend);
        cA *= std::pow (p.fA.cutoff / std::max (1.0, cA), a); cB *= std::pow (p.fB.cutoff / std::max (1.0, cB), a);
        sm = t; sm.heat = heat; sm.temper = temper; sm.fA.cutoff = cA; sm.fB.cutoff = cB; sm.drive = drive; sm.driveMix = mix; sm.core = core;
        sm.levelA = lA; sm.levelB = lB; sm.fmBA = fmBA; sm.fbA = fbA; sm.forgeLevel = fl; sm.forgeDrive = fd; sm.forgeToA = fta; sm.outGain = og;
        sm.xA = xA; sm.yA = yA; sm.xB = xB; sm.yB = yB; sm.fA.res = rA; sm.fB.res = rB; sm.sub = sub; sm.forgeSend = fs2;
    }
    // inviluppo di pitch: semitoni da sommare alla nota, t secondi dopo l'attacco
    double pitchEnv (double t) const noexcept
    {
        if (sm.pEnvAmt == 0.0 || t >= sm.pEnvTime) return 0.0;
        const double k = 0.5 + 7.0 * sm.pEnvCurve, e1 = std::exp (-k), u = t / std::max (1e-3, sm.pEnvTime);
        return sm.pEnvAmt * (std::exp (-k * u) - e1) / (1.0 - e1);
    }

    void control (Strand& s) noexcept
    {
        static const double TC[4] = { 1.0, 1.41421356, 1.25992105, 1.61803399 };
        for (auto& m : s.mod) m = 0;
        const double dBeats = kCtl / fs * bpm / 60.0 * s.hordeRate;
        double mval[3] = { 0, 0, 0 };
        bool used[3] = { false, false, false };
        for (const auto& ms : sm.matrix) if (ms.src >= kSrcMotion1 && ms.src <= kSrcMotion3 && ms.dest != kDestOff && std::abs (ms.amt) > 1e-5) used[ms.src - kSrcMotion1] = true;
        for (int k = 0; k < 3; ++k)
        {
            const Motion& mo = sm.motion[k];
            const bool own = mo.dest != kDestOff && std::abs (mo.depth) >= 1e-5;
            if (! own && ! used[k]) continue;
            const double tb = mo.retrig ? s.tBeats : freeBeats, len = std::max (1e-3, mo.beats);
            double v = 0;
            if (mo.kind == kMotionSteps)
            {
                const int nS = std::max (1, std::min (16, mo.nSteps)); const double sp = tb / len;
                long long idx = (long long) sp; const double fr = sp - (double) idx;
                if (! mo.loop && idx >= nS) idx = nS - 1;
                const int c = (int) (idx % nS), pv = (int) ((idx + nS - 1) % nS);
                const double cur = mo.steps[c] + mo.variation * 0.25 * s.mvar[k][c], prev = mo.steps[pv] + mo.variation * 0.25 * s.mvar[k][pv];
                const double gw = (idx == 0 && mo.retrig) ? 1.0 : (mo.slide[c] > 1e-4 ? std::min (1.0, fr / mo.slide[c]) : 1.0);
                v = prev + (cur - prev) * gw;
            }
            else if (mo.kind == kMotionCurve)
            {
                double u = tb / len; if (mo.loop) u -= ffloor (u); else u = std::min (u, 1.0);
                const double x = u * 7; int a = (int) x; if (a > 6) a = 6; const double fr = x - a;
                v = (mo.pts[a] + mo.variation * 0.25 * s.mvar[k][a]) * (1 - fr) + (mo.pts[a + 1] + mo.variation * 0.25 * s.mvar[k][a + 1]) * fr;
            }
            else if (mo.kind == kMotionLfo)
            {
                double u = tb / len; if (mo.loop) u -= ffloor (u); else u = std::min (u, 0.9999);
                switch (mo.lfo)
                {
                    case kLfoSine:     v = std::sin (kTwoPi * u); break;
                    case kLfoTriangle: v = u < 0.25 ? 4 * u : (u < 0.75 ? 2 - 4 * u : 4 * u - 4); break;
                    case kLfoSawUp:    v = 2 * u - 1; break;
                    case kLfoSawDown:  v = 1 - 2 * u; break;
                    default:           v = u < clampd (0.05 + 0.9 * (1 - mo.shape), 0.05, 0.95) ? 1.0 : -1.0; break;
                }
            }
            else if (mo.kind == kMotionRandom)
            {
                const double cyc = mo.loop ? tb / len : std::min (tb / len, 0.0);
                const double c0 = ffloor (cyc), fr = cyc - c0;
                const uint64_t base = (uint64_t) (k + 1) * 0x9E3779B97F4A7C15ULL + (mo.retrig ? s.noteId * 2654435761ULL : 0ULL);
                const double a = hashUnit (base + (uint64_t) (int64_t) c0);
                if (mo.smooth) { const double b = hashUnit (base + (uint64_t) (int64_t) c0 + 1), w = 0.5 - 0.5 * std::cos (kPi * fr); v = a + (b - a) * w; }
                else v = a;
            }
            else if (mo.kind == kMotionPoints)
            {
                double u = tb / len; if (mo.loop) u -= ffloor (u); else u = std::min (u, 1.0);
                v = evalPoints (mo, u);
            }
            else
            {
                const double rate = std::min (64.0, std::pow (2.0, mo.accel * tb / 4.0) * (1 + mo.variation * 0.15 * s.mvar[k][0])) / len;
                s.sirenPh[k] += rate * dBeats; s.sirenPh[k] -= ffloor (s.sirenPh[k]);
                const double ph = s.sirenPh[k], tri = ph < 0.5 ? 4 * ph - 1 : 3 - 4 * ph;
                v = (1 - mo.shape) * tri + mo.shape * fastTanh (6 * tri);
            }
            mval[k] = v * s.hordeDepth;
            if (own) s.mod[mo.dest] += v * mo.depth * s.hordeDepth;   // stesso ordine di calcolo di prima: i suoni gia fatti restano identici
        }
        s.tBeats += dBeats; s.tSec += kCtl / fs;
        {
            const double pt = std::max (chPress[0], chPress[s.ch]), st = std::max (chSlide[0], chSlide[s.ch]);
            s.press += (pt - s.press) * 0.03; s.slide += (st - s.slide) * 0.03;
            if (sm.pressDest != kDestOff) s.mod[sm.pressDest] += sm.pressAmt * s.press;
            if (sm.slideDest != kDestOff) s.mod[sm.slideDest] += sm.slideAmt * s.slide;
        }
        for (const auto& ms : sm.matrix)
        {
            if (ms.src == kSrcOff || ms.dest <= kDestOff || ms.dest >= kNumDests || std::abs (ms.amt) < 1e-5) continue;
            double v = 0;
            switch (ms.src)
            {
                case kSrcMotion1: case kSrcMotion2: case kSrcMotion3: v = mval[ms.src - kSrcMotion1]; break;
                case kSrcPressure: v = s.press; break;
                case kSrcSlide:    v = s.slide; break;
                case kSrcVelocity: v = s.vel; break;
                case kSrcKey:      v = clampd ((s.note - 60.0) / 48.0, -1.0, 1.0); break;
                case kSrcRandom:   v = s.rnd; break;
                case kSrcModWheel: v = modWheel; break;
                default: break;
            }
            s.mod[ms.dest] += v * ms.amt;
        }
        if (leadStrand >= 0 && &s == &strands[(size_t) leadStrand]) for (int k = 0; k < 4; ++k) fxModOut[k] = s.mod[kDestEchoMix + k];
        const double semis = s.note - 69 + s.cents / 100 + chBend[0] * sm.bendRange + (s.ch > 0 ? chBend[s.ch] * sm.mpeBendRange : 0.0) + sm.bite * 12 * s.eBiteP + 24 * s.mod[kDestPitch] + pitchEnv (s.tSec);
        s.freq = 440.0 * std::pow (2.0, semis / 12.0);
        const double ratio[4] = { sm.ratioA * std::pow (2.0, sm.fineA / 1200 + 6 * s.mod[kDestRatioA]), sm.ratioB * std::pow (2.0, sm.fineB / 1200 + 6 * s.mod[kDestRatioB]), sm.ratioC, sm.ratioD };
        const double tp = s.mod[kDestTemper] != 0 ? clampd (sm.temper + s.mod[kDestTemper], 0.0, 1.0) : sm.temper;   // TEMPER modulabile
        for (int i = 0; i < 4; ++i) s.inc[i] = s.freq * ratio[i] * std::pow (TC[i], tp) / fs;
        s.incC = s.freq / fs;
        s.fcA = sm.fA.cutoff * std::pow (2.0, sm.fA.env * s.eFA + sm.fA.key * (s.note - 60) / 12.0 + 5 * s.mod[kDestCutA]);
        s.fcB = sm.fB.cutoff * std::pow (2.0, sm.fB.env * s.eFB + sm.fB.key * (s.note - 60) / 12.0 + 5 * s.mod[kDestCutB]);
        if (sm.fA.type != kOff) filtCoef (s.cA, sm.fA.type, s.fcA, fs, sm.fA.res);
        if (sm.fB.type != kOff) filtCoef (s.cB, sm.fB.type, s.fcB, fs, sm.fB.res);
        if (sm.core > 0)
        {
            const double cf = std::min (s.freq * 3.0, fs * 0.2);
            s.cl1.set (cf, fs, false); s.cl2.b0 = s.cl1.b0; s.cl2.b1 = s.cl1.b1; s.cl2.b2 = s.cl1.b2; s.cl2.a1 = s.cl1.a1; s.cl2.a2 = s.cl1.a2;
            s.ch1.set (cf, fs, true);  s.ch2.b0 = s.ch1.b0; s.ch2.b1 = s.ch1.b1; s.ch2.b2 = s.ch1.b2; s.ch2.a1 = s.ch1.a1; s.ch2.a2 = s.ch1.a2;
        }
    }
    // ---- CORE e SUB per nota (una volta per nota invece che per ogni copia dell'unison)
    struct VoicePost { Biquad ch1[2], ch2[2], cl1[2], cl2[2], sh1[2], sh2[2]; };
    VoicePost vpost[kMaxVoices];
    std::vector<double> vA[2], vC[2], vS[2], vE;
    void runVoicePost (int v, double* L, double* R, int n) noexcept
    {
        double fsum = 0; int na = 0;
        for (int u = 0; u < kMaxUnison; ++u) { const auto& s = strands[(size_t) (v * kMaxUnison + u)]; if (s.active) { fsum += s.freq; ++na; } }
        if (na == 0) return;
        if ((int) vE.size() < n) { for (int c = 0; c < 2; ++c) { vA[c].resize ((size_t) n); vC[c].resize ((size_t) n); vS[c].resize ((size_t) n); } vE.resize ((size_t) n); }
        for (int c = 0; c < 2; ++c) { std::fill (vA[c].begin(), vA[c].begin() + n, 0.0); std::fill (vC[c].begin(), vC[c].begin() + n, 0.0); std::fill (vS[c].begin(), vS[c].begin() + n, 0.0); }
        std::fill (vE.begin(), vE.begin() + n, 0.0);
        bool first = true;
        for (int u = 0; u < kMaxUnison; ++u) { auto& s = strands[(size_t) (v * kMaxUnison + u)]; if (s.active) { runStrand<true> (s, L, R, n, first); first = false; } }
        auto& vp = vpost[v];
        if (sm.core > 0)
        {
            const double cf = std::min (fsum / na * 3.0, fs * 0.2);
            for (int c = 0; c < 2; ++c)
            {
                vp.cl1[c].set (cf, fs, false); vp.cl2[c].b0 = vp.cl1[c].b0; vp.cl2[c].b1 = vp.cl1[c].b1; vp.cl2[c].b2 = vp.cl1[c].b2; vp.cl2[c].a1 = vp.cl1[c].a1; vp.cl2[c].a2 = vp.cl1[c].a2;
                vp.ch1[c].set (cf, fs, true);  vp.ch2[c].b0 = vp.ch1[c].b0; vp.ch2[c].b1 = vp.ch1[c].b1; vp.ch2[c].b2 = vp.ch1[c].b2; vp.ch2[c].a1 = vp.ch1[c].a1; vp.ch2[c].a2 = vp.ch1[c].a2;
            }
        }
        for (int c = 0; c < 2; ++c)
        {
            double* out = c ? R : L;
            for (int i = 0; i < n; ++i)
            {
                double x = vA[c][(size_t) i];
                if (sm.core > 0) x = (1 - sm.core) * x + sm.core * (vp.ch2[c].tick (vp.ch1[c].tick (x)) + vp.cl2[c].tick (vp.cl1[c].tick (vC[c][(size_t) i])));
                if (sm.sub > 0) x = vp.sh2[c].tick (vp.sh1[c].tick (x)) + sm.sub * vS[c][(size_t) i];
                out[i] += x * vE[(size_t) i];
            }
        }
    }

    // valori che dipendono solo dai parametri (non dalla voce): una volta per blocco invece che per ogni voce
    struct BlockCoefs { double kNz, aInc, dCo, rCo, kBP, kBM, kBN, kIdx, kFA, kFB, g1, g2, dcR; bool fa[3], fb[3]; } bc {};
    void blockCoefs() noexcept
    {
        bc.aInc = 1.0 / (std::max (1e-4, sm.att) * fs); bc.dCo = std::exp (-1.0 / (std::max (1e-4, sm.dec) * fs)); bc.rCo = std::exp (-4.0 / (std::max (1e-3, sm.rel) * fs));
        bc.kBP = std::exp (-1.0 / (0.008 * fs)); bc.kBM = std::exp (-1.0 / (0.012 * fs)); bc.kBN = std::exp (-1.0 / (0.006 * fs));
        bc.kNz = std::exp (-1.0 / (std::max (1e-3, sm.noiseDec) * fs));
        bc.kIdx = sm.fmDecay > 1e-4 ? std::exp (-1.0 / (sm.fmDecay * fs)) : 1.0;
        bc.kFA = std::exp (-1.0 / (std::max (1e-3, sm.fA.decay) * fs)); bc.kFB = std::exp (-1.0 / (std::max (1e-3, sm.fB.decay) * fs));
        bc.g1 = 1 - std::exp (-1.0 / (0.026 * fs)); bc.g2 = 1 - std::exp (-1.0 / (0.0087 * fs)); bc.dcR = 1 - kTwoPi * 15.0 / fs;
        for (int p = 0; p < 3; ++p) { bc.fa[p] = sm.fA.type != kOff && sm.fA.pos == p; bc.fb[p] = sm.fB.type != kOff && sm.fB.pos == p; }
    }
    inline double stage (Strand& s, int pos, double x, double modB) noexcept
    {
        const bool a = bc.fa[pos], b = bc.fb[pos];
        if (! a && ! b) return x;
        if (a && sm.fA.fm > 1e-4) filtCoef (s.cA, sm.fA.type, s.fcA * std::exp (0.693147 * sm.fA.fm * modB), fs, sm.fA.res);
        if (b && sm.fB.fm > 1e-4) filtCoef (s.cB, sm.fB.type, s.fcB * std::exp (0.693147 * sm.fB.fm * modB), fs, sm.fB.res);
        if (a && b && sm.routing == 1)
            return 0.5 * (x + sm.fA.mix * (filtTick (s.fsA, s.cA, sm.fA.type, x, sm.fA.res, sm.fA.drive) - x))
                 + 0.5 * (x + sm.fB.mix * (filtTick (s.fsB, s.cB, sm.fB.type, x, sm.fB.res, sm.fB.drive) - x));
        if (a) x += sm.fA.mix * (filtTick (s.fsA, s.cA, sm.fA.type, x, sm.fA.res, sm.fA.drive) - x);
        if (b) x += sm.fB.mix * (filtTick (s.fsB, s.cB, sm.fB.type, x, sm.fB.res, sm.fB.drive) - x);
        return x;
    }
    template <bool VP> void runStrand (Strand& s, double* L, double* R, int n, bool firstOfVoice = false) noexcept
    {
        const double heat = clampd (sm.heat + s.mod[kDestHeat], 0.0, 1.0), hc = std::pow (heat, 1.6), h2 = hc * hc;
        const double fbs = 0.2 + hc, fd = std::max (0.0, sm.forgeDrive + 3 * s.mod[kDestForgeDrive]) * (0.4 + 3.0 * h2), hd = std::max (0.0, sm.drive + 3 * s.mod[kDestDrive]) * (0.5 + 2.0 * hc);
        const double xA = clampd (sm.xA + s.mod[kDestXA], 0.0, 1.0), yA = clampd (sm.yA + s.mod[kDestYA], 0.0, 1.0), xB = clampd (sm.xB + s.mod[kDestXB], 0.0, 1.0), yB = clampd (sm.yB + s.mod[kDestYB], 0.0, 1.0);
        const double fmBA = std::max (0.0, sm.fmBA + 3 * s.mod[kDestFmBA]), levelB = clampd (sm.levelB + s.mod[kDestLevelB], 0.0, 1.0);
        const double aInc = bc.aInc, dCo = bc.dCo, rCo = bc.rCo, kBP = bc.kBP, kBM = bc.kBM, kBN = bc.kBN, kIdx = bc.kIdx, kFA = bc.kFA, kFB = bc.kFB, g1 = bc.g1, g2 = bc.g2, dcR = bc.dcR;
        const double sendA = sm.forgeSend, sendB = sm.forgeSend * 0.4;
        const bool useForge = sm.forgeSend > 1e-4 && (sm.forgeLevel > 1e-4 || sm.forgeToA > 1e-4);
        for (int i = 0; i < n; ++i)
        {
            if (s.stage == 0) { s.env += aInc; if (s.env >= 1) { s.env = 1; s.stage = 1; } }
            else if (s.stage == 1) s.env = sm.sus + (s.env - sm.sus) * dCo;
            else { s.env *= rCo; if (s.env < 1e-4) { s.active = false; return; } }
            const double ienv = sm.fmDecay > 1e-4 ? s.eIdx : 1.0;
            const double ms = (0.25 + 1.75 * hc) * (0.35 + 0.65 * ienv) * s.idxv * (1 + sm.bite * 3 * s.eBiteM);
            const double aA = 0.5 * (s.y[0] + s.yp[0]), aB = 0.5 * (s.y[1] + s.yp[1]), aC = 0.5 * (s.y[2] + s.yp[2]), aD = 0.5 * (s.y[3] + s.yp[3]), aF = 0.5 * (s.F + s.Fp);
            double yn[4];
            yn[3] = sm.amtD > 1e-4 ? fastSinTurn (s.ph[3]) : 0.0;
            yn[2] = sm.amtC > 1e-4 ? fastSinTurn (s.ph[2]) : 0.0;
            yn[1] = oscWave (sm.waveB, s.ph[1] + (sm.amtC * ms * aC) / kTwoPi, xB, yB);
            yn[0] = oscWave (sm.waveA, s.ph[0] + (fmBA * ms * aB + sm.amtD * ms * aD + sm.fbA * fbs * aA + sm.forgeToA * ms * aF) / kTwoPi, xA, yA);
            double Fn = 0;
            if (useForge)
            {
                double fin = sm.forgeFeedback * aF + sendA * yn[0] + sendB * yn[1];
                fin = stage (s, kLoop, fin, yn[1]);
                if (sm.bite > 0) fin += sm.bite * 1.5 * s.noise.next() * s.eBiteN;
                Fn = distort (s.dF, fin, fd, sm.forgeType, sm.forgeParam, s.pc, fs);
            }
            for (int j = 0; j < 4; ++j) { s.yp[j] = s.y[j]; s.y[j] = yn[j]; }
            s.Fp = s.F; s.F = Fn;
            double X = sm.forgeLevel * Fn + sm.levelA * yn[0] + levelB * yn[1];
            if (sm.noise > 0) { X += sm.noise * 1.2 * s.noise.next() * s.eNoise; s.eNoise *= bc.kNz; }
            X = stage (s, kPre, X, yn[1]);
            double D = distort (s.dD, X, hd, sm.driveType, sm.driveParam, s.pc, fs);
            D = (1 - sm.driveMix) * X + sm.driveMix * D;
            s.rin += (X * X - s.rin) * g1; s.rout += (D * D - s.rout) * g1;
            if ((i & 3) == 0) s.agT = std::sqrt (s.rin / (s.rout + 1e-9));
            s.ag += (s.agT - s.ag) * g2; D *= s.ag;
            s.dcy = D - s.dcx + dcR * s.dcy; s.dcx = D; D = s.dcy;
            double out = stage (s, kPost, D, yn[1]);
            if constexpr (VP)
            {   // CORE e SUB sono filtri lineari uguali per tutte le copie dell'unison: si sommano le copie e si filtra una volta per nota
                // (sin 2x e sin 3x di CORE dalle identita trigonometriche: due seni invece di tre)
                const double w = s.vel * 0.4;
                vA[0][(size_t) i] += out * w * s.gl; vA[1][(size_t) i] += out * w * s.gr;
                if (sm.core > 0) { const double s1 = fastSinTurn (s.pc), c1 = fastSinTurn (s.pc + 0.25), cs = 0.75 * (s1 + 0.35 * 2 * s1 * c1 + 0.12 * s1 * (3 - 4 * s1 * s1)) * w; vC[0][(size_t) i] += cs * s.gl; vC[1][(size_t) i] += cs * s.gr; }
                if (sm.sub > 0) { const double sn = fastSinTurn (s.pc) * w; vS[0][(size_t) i] += sn * s.gl; vS[1][(size_t) i] += sn * s.gr; }
                if (firstOfVoice) vE[(size_t) i] = s.env;
            }
            else
            {
                if (sm.core > 0)
                {
                    const double halo = s.ch2.tick (s.ch1.tick (out));
                    const double cs = 0.75 * (fastSinTurn (s.pc) + 0.35 * fastSinTurn (2 * s.pc) + 0.12 * fastSinTurn (3 * s.pc));
                    out = (1 - sm.core) * out + sm.core * (halo + s.cl2.tick (s.cl1.tick (cs)));
                }
                if (sm.sub > 0) { out = s.sh2.tick (s.sh1.tick (out)); out += sm.sub * fastSinTurn (s.pc); }
                const double v = out * s.env * s.vel * 0.4;
                L[i] += v * s.gl; R[i] += v * s.gr;
            }
            for (int j = 0; j < 4; ++j) { s.ph[j] += s.inc[j]; while (s.ph[j] >= 1.0) s.ph[j] -= 1.0; }   // fasi sempre >= 0: identico a togliere floor()
            s.pc += s.incC; while (s.pc >= 1.0) s.pc -= 1.0;
            s.eBiteP *= kBP; s.eBiteM *= kBM; s.eBiteN *= kBN; s.eIdx *= kIdx; s.eFA *= kFA; s.eFB *= kFB;
        }
    }
};
} // namespace crucible
