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
static constexpr int kPolyphony = 8;    // note che suonano insieme
static constexpr int kMaxVoices = 16;   // posti: le 8 note piu 8 per quelle rubate, che sfumano in pochi millisecondi invece di essere tagliate (click)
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
enum MotionDest { kDestOff = 0, kDestPitch, kDestRatioA, kDestRatioB, kDestFmBA, kDestXA, kDestYA, kDestXB, kDestYB, kDestCutA, kDestCutB, kDestHeat, kDestDrive, kDestForgeDrive, kDestLevelB, kDestEchoMix, kDestReverbMix, kDestSquash, kDestShift, kDestTemper, kDestGen0, kNumDests = kDestGen0 + 128 };   // dalla kDestGen0: controlli qualsiasi (tabella in ParamMap.h), mossi dalla nota piu recente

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
    bool levelLock = false;   // LEVEL LOCK: tiene costante il volume della voce quando cambia il timbro (FM, filtri, drive); l'inviluppo AMP resta libero
    int mono = 0;             // 0 = POLY, 1 = MONO (ogni nota riparte), 2 = LEGATO (le note legate cambiano solo altezza)
    double glide = 0;         // GLIDE: secondi per scivolare dalla nota di prima (in LEGATO solo tra note legate)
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

// ---------- calcolo a corsie: le stesse formule girano su un double (1 corsia) o su 2 double insieme (2 corsie, SIMD) ----------
// Ogni corsia fa esattamente gli stessi conti, nello stesso ordine, della versione a una corsia: il suono e identico.
#if ! defined (CRUCIBLE_NO_SIMD) && (defined (__clang__) || defined (__GNUC__)) && (defined (__SSE2__) || defined (__aarch64__))
 #define CRUCIBLE_SIMD 1
#else
 #define CRUCIBLE_SIMD 0
#endif
} // namespace crucible
#if CRUCIBLE_SIMD
 #if defined (__SSE2__)
  #include <emmintrin.h>
 #else
  #include <arm_neon.h>
 #endif
#endif
namespace crucible
{
#if defined (__clang__) || defined (__GNUC__)
 #define CRUCIBLE_INLINE inline __attribute__ ((always_inline))
#else
 #define CRUCIBLE_INLINE inline
#endif
namespace sd
{
template <class T> struct Lanes { static constexpr int n = 1; };
inline double sel (bool m, double a, double b) noexcept { return m ? a : b; }
inline bool all (bool m) noexcept { return m; }
inline bool any (bool m) noexcept { return m; }
inline double lane (double v, int) noexcept { return v; }
inline void setLane (double& v, int, double x) noexcept { v = x; }
inline double tfloor (double x) noexcept { return ffloor (x); }
inline double tabs (double x) noexcept { return std::abs (x); }
inline double tsqrt (double x) noexcept { return std::sqrt (x); }
template <class T> inline T bcast (double x) noexcept { return x; }
#if CRUCIBLE_SIMD
typedef double v2d __attribute__ ((vector_size (16)));
typedef long long v2i __attribute__ ((vector_size (16)));
typedef decltype (v2d() < v2d()) v2m;   // tipo del risultato di un confronto (dipende dal compilatore)
template <> struct Lanes<v2d> { static constexpr int n = 2; };
inline v2d sel (v2m m, v2d a, v2d b) noexcept { return (v2d) (((v2i) a & (v2i) m) | ((v2i) b & ~(v2i) m)); }
#if defined (__SSE2__)
inline bool all (v2m m) noexcept { return _mm_movemask_pd ((__m128d) m) == 3; }
inline bool any (v2m m) noexcept { return _mm_movemask_pd ((__m128d) m) != 0; }
#else
inline bool all (v2m m) noexcept { return vminvq_u32 ((uint32x4_t) m) != 0; }
inline bool any (v2m m) noexcept { return vmaxvq_u32 ((uint32x4_t) m) != 0; }
#endif
inline double lane (v2d v, int l) noexcept { return v[l]; }
inline void setLane (v2d& v, int l, double x) noexcept { v[l] = x; }
template <> inline v2d bcast<v2d> (double x) noexcept { return v2d { x, x }; }
inline v2d tabs (v2d x) noexcept { return (v2d) ((v2i) x & v2i { 0x7fffffffffffffffLL, 0x7fffffffffffffffLL }); }
 #if defined (__SSE2__)
inline v2d tsqrt (v2d x) noexcept { return (v2d) _mm_sqrt_pd ((__m128d) x); }
inline v2d tfloor (v2d x) noexcept
{
    // con SSE2 la conversione veloce passa da interi a 32 bit: fuori da quel campo si fa una corsia alla volta
    if (_mm_movemask_pd (_mm_cmpnlt_pd ((__m128d) tabs (x), _mm_set1_pd (2147483648.0))) != 0) return v2d { ffloor (x[0]), ffloor (x[1]) };
    const v2d t = (v2d) _mm_cvtepi32_pd (_mm_cvttpd_epi32 ((__m128d) x));
    return sel (t > x, t - 1.0, t);
}
 #else
inline v2d tsqrt (v2d x) noexcept { return (v2d) vsqrtq_f64 ((float64x2_t) x); }
inline v2d tfloor (v2d x) noexcept { const v2d t = __builtin_convertvector (__builtin_convertvector (x, v2i), v2d); return sel (t > x, t - 1.0, t); }
 #endif
#endif
template <class T> struct PairOf { static T make (double a, double) noexcept { return a; } };   // carica due voci in una variabile a corsie (o la prima sola)
inline void unpair (double v, double& a, double&, const bool* keep) noexcept { if (keep[0]) a = v; }
#if CRUCIBLE_SIMD
template <> struct PairOf<v2d> { static v2d make (double a, double b) noexcept { return v2d { a, b }; } };
inline void unpair (v2d v, double& a, double& b, const bool* keep) noexcept { if (keep[0]) a = v[0]; if (keep[1]) b = v[1]; }
#endif
template <class T> inline T fromLanes (const double* a) noexcept { T v = bcast<T> (a[0]); for (int l = 1; l < Lanes<T>::n; ++l) setLane (v, l, a[l]); return v; }
} // namespace sd

template <class T> CRUCIBLE_INLINE T sinTurnT (T p) noexcept
{
    T x = p - sd::tfloor (p + 0.5);
    x = sd::sel (x > 0.25, 0.5 - x, sd::sel (x < -0.25, -0.5 - x, x));
    const T y = kTwoPi * x, y2 = y * y;
    return y * (1.0 + y2 * (-1.0 / 6 + y2 * (1.0 / 120 + y2 * (-1.0 / 5040 + y2 * (1.0 / 362880)))));
}
template <class T> CRUCIBLE_INLINE T tanhT (T x) noexcept
{
    const T a = x * x;
    const T r = x * (135135.0 + a * (17325.0 + a * (378.0 + a))) / (135135.0 + a * (62370.0 + a * (3150.0 + a * 28.0)));
    return sd::sel (x > 4.6, sd::bcast<T> (1.0), sd::sel (x < -4.6, sd::bcast<T> (-1.0), r));
}
template <class T> CRUCIBLE_INLINE T oscXYT (T phase, T x, T y) noexcept
{
    const T p = phase - sd::tfloor (phase);
    const auto m0 = (x < 1e-4) & (y < 1e-4);
    if (sd::all (m0)) return sinTurnT (p);
    // una divisione sola: prima si sceglie numeratore e denominatore del ramo giusto (stesso risultato)
    const T d = 0.5 - 0.47 * x; const auto lo = p < d;
    const T q = sd::sel (lo, 0.5 * p, 0.5 * (p - d)) / sd::sel (lo, d, 1.0 - d), w = sd::sel (lo, q, 0.5 + q);
    const T base = sinTurnT (w);
    const auto my = y < 1e-4;
    T r = base;
    if (! sd::all (my)) r = sd::sel (my, base, (1.0 - y) * base + y * (1.0 - p) * sinTurnT (w * (1.0 + 7.0 * y)) * 1.6);
    if (sd::any (m0)) r = sd::sel (m0, sinTurnT (p), r);
    return r;
}
template <class T> CRUCIBLE_INLINE T oscWaveT (int wave, T phase, T x, T y) noexcept
{
    if (wave == kSaw) { const T p = phase - sd::tfloor (phase); return 2.0 * p - 1.0; }
    if (wave == kXY) return oscXYT (phase, x, y);
    return sinTurnT (phase);
}
template <class T> CRUCIBLE_INLINE T distortT (DistState* const* ds, T x, T d, int type, double p, T fundTurn, double fs) noexcept
{
    const auto off = d < 1e-4;
    if (sd::all (off)) return x;
    T r, z;
    switch (type)
    {
        case kFold:    r = sinTurnT (d * x / kTwoPi); break;
        case kClip:    z = d * x; r = sd::sel (z > 1.0, sd::bcast<T> (1.0), sd::sel (z < -1.0, sd::bcast<T> (-1.0), z)); break;
        case kDiode:   { z = d * x; const T t = tanhT (z); r = z / (1.0 + sd::tabs (z)) + 0.3 * tanhT (3.0 * z) * sd::tabs (t); break; }
        case kRectify: z = tanhT (d * x); r = (1 - p) * z + p * (2.0 * sd::tabs (z) - 0.64); break;
        case kLoFi:    // tiene un campione per un po: ogni corsia ha il suo contatore
            r = x; for (int l = 0; l < sd::Lanes<T>::n; ++l) sd::setLane (r, l, distort (*ds[l], sd::lane (x, l), sd::lane (d, l), kLoFi, p, 0.0, fs));
            return r;
        case kHarmonic:
        {
            z = tanhT (0.8 * d * x); const T z2 = z * z;
            const T T2 = 2.0 * z2 - 1.0, T3 = z * (4.0 * z2 - 3.0), T4 = 8.0 * z2 * z2 - 8.0 * z2 + 1.0, T5 = z * (16.0 * z2 * z2 - 20.0 * z2 + 5.0);
            const double h2 = 0.8 * (1 - p), h3 = 0.8 * p, h4 = 0.3 * (1 - p), h5 = 0.3 * p;
            r = (z + h2 * T2 + h3 * T3 + h4 * T4 + h5 * T5) / (1 + h2 + h3 + h4 + h5); break;
        }
        case kBias:
        {
            const double b = 0.8 * p; z = tanhT (d * (x + b)) - tanhT (d * b);
            const double gt = 0.15 * p + 1e-6; const T ax = sd::tabs (x); r = sd::sel (ax < gt, z * (ax / gt), z); break;
        }
        case kMelt:
        {
            const T m = 0.5 + 0.5 * sinTurnT (fundTurn * (1 + ffloor (p * 3.99)));
            r = (1.0 - m) * tanhT (d * x) + m * sinTurnT (1.3 * d * x / kTwoPi); break;
        }
        default:
        {
            const T t = tanhT (d * x);
            r = p > 1e-4 ? (1 - p) * t + p * sinTurnT (d * x / kTwoPi) : t; break;
        }
    }
    return sd::any (off) ? sd::sel (off, x, r) : r;
}

template <class T> struct BiquadT
{
    T b0, b1, b2, a1, a2, z1, z2;
    T tick (T x) noexcept { const T y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};
template <class T> struct FiltCoefT { T g, gl, per, ap, inc, vg[3], inv, vinv[3]; };
template <class T> struct FiltNumT { T lp, bp, s[4], vl[3], vb[3], ap[6], fbk, rph; };

inline double combTick (FiltState& st, double per, bool plus, double x, double res) noexcept
{
    double rp = st.cw - per; if (rp < 0) rp += kCombSize;
    const int i0 = (int) rp; const double fr = rp - i0;
    const double d = st.cb[(size_t) (i0 & (kCombSize - 1))] * (1 - fr) + st.cb[(size_t) ((i0 + 1) & (kCombSize - 1))] * fr;
    const double y = x + (plus ? 0.97 : -0.97) * res * d;
    st.cb[(size_t) st.cw] = (float) fastTanh (y); st.cw = (st.cw + 1) & (kCombSize - 1);
    return y * (1 - 0.5 * res);
}
template <class T> CRUCIBLE_INLINE T filtTickT (FiltNumT<T>& st, const FiltCoefT<T>& c, FiltState* const* comb, int type, T x, double res, double drive) noexcept
{
    if (drive > 1.001) x = tanhT (drive * x) / fastTanh (drive);
    switch (type)
    {
        case kLadder:
        {
            const T g = c.gl; const double k = 4.2 * res; const T in = x - k * st.s[3];
            st.s[0] += g * (tanhT (in) - st.s[0]);
            st.s[1] += g * (st.s[0] - st.s[1]);
            st.s[2] += g * (st.s[1] - st.s[2]);
            st.s[3] += g * (st.s[2] - st.s[3]);
            return st.s[3] * (1 + 0.6 * k);
        }
        case kCombPlus: case kCombMinus:
        {
            T y = x; for (int l = 0; l < sd::Lanes<T>::n; ++l) sd::setLane (y, l, combTick (*comb[l], sd::lane (c.per, l), type == kCombPlus, sd::lane (x, l), res));
            return y;
        }
        case kPhaser:
        {
            T y = x + 0.92 * res * st.fbk;
            for (int q = 0; q < 6; ++q) { const T yy = c.ap * y + st.ap[q]; st.ap[q] = y - c.ap * yy; y = yy; }
            st.fbk = tanhT (y); return 0.5 * (x + y) * (1 + res);
        }
        case kRing:
            st.rph += c.inc; st.rph -= sd::tfloor (st.rph);
            return x * ((1 - res) * 0.5 + (0.5 + 0.5 * res) * sinTurnT (st.rph)) * 1.4;
        case kVox:
        {
            const double R = 1.0 - 0.98 * (0.6 + 0.4 * res); T acc = sd::bcast<T> (0.0);
            for (int q = 0; q < 3; ++q)
            {
                const T g = c.vg[q], hh = (x - (2 * R + g) * st.vb[q] - st.vl[q]) * c.vinv[q];
                const T bb = g * hh + st.vb[q]; st.vb[q] = g * hh + bb; const T ll = g * bb + st.vl[q]; st.vl[q] = g * bb + ll;
                acc += (q == 2 ? 2.0 : 1.0) * bb * 2.0 * R * 3.0;
            }
            return acc;
        }
        default:
        {
            const T g = c.g; const double R = 1.0 - 0.97 * res;
            const T hp = (x - (2 * R + g) * st.bp - st.lp) * c.inv;
            const T b = g * hp + st.bp; st.bp = g * hp + b; const T l = g * b + st.lp; st.lp = g * b + l;
            if (type == kLP12) return l;
            if (type == kBP) return b * 2.0 * R * 1.5;
            if (type == kHP) return hp;
            return x - 2 * R * b;
        }
    }
}
// stato di una voce usato a ogni campione: si carica in variabili locali all'inizio del tratto e si riscrive alla fine
template <class T> struct HotT
{
    T ph[4], y[4], yp[4], inc[4], pc, incC, F, Fp;
    T eNoise, eBiteP, eBiteM, eBiteN, eIdx, eFA, eFB;
    FiltNumT<T> fA, fB; FiltCoefT<T> cA, cB;
    T rin, rout, ag, agT, dcx, dcy, lv, lvT, lvG, lvZ;
    BiquadT<T> cl1, cl2, ch1, ch2, sh1, sh2;
};

constexpr double kLockTarget = 0.35;   // livello di riferimento di LEVEL LOCK (valore efficace della voce prima dell'inviluppo)

// ---------- una voce dell'unison ----------
struct Strand
{
    bool active = false;
    int stage = 0; double env = 0;                     // 0 attacco, 1 decadimento/sustain, 2 rilascio, 3 sfumata veloce (nota rubata)
    double note = 60, vel = 1, cents = 0, idxv = 1, gl = 0.7, gr = 0.7;
    double ph[4] = { 0, 0, 0, 0 }, pc = 0, y[4] = { 0, 0, 0, 0 }, yp[4] = { 0, 0, 0, 0 }, F = 0, Fp = 0;
    double eNoise = 1, eBiteP = 1, eBiteM = 1, eBiteN = 1, eIdx = 1, eFA = 1, eFB = 1; // inviluppi esponenziali
    FiltState fsA, fsB; FiltCoef cA, cB; DistState dF, dD;
    double rin = 1e-4, rout = 1e-4, ag = 1, agT = 1, dcx = 0, dcy = 0;
    double lv = kLockTarget * kLockTarget, lvT = 1, lvG = 1, lvZ = 0;   // LEVEL LOCK: potenza misurata, guadagno voluto, guadagno applicato
    Biquad cl1, cl2, ch1, ch2, sh1, sh2;
    Rng noise;
    // valori di controllo (aggiornati ogni kCtl campioni)
    double inc[4] = { 0, 0, 0, 0 }, incC = 0, fcA = 1000, fcB = 1000, freq = 440;
    int ch = 0; double press = 0, slide = 0, rnd = 0; uint64_t noteId = 0;
    double gOff = 0, gStep = 0;   // GLIDE: semitoni che mancano alla nota, e quanti se ne fanno a ogni controllo
    double pitchNow() const noexcept { return note + gOff; }
    double tSec = 0, tBeats = 0, sirenPh[3] = { 0, 0, 0 }, mvar[3][16], hordeRate = 1, hordeDepth = 1, mod[kNumDests], msv[3] = { 0, 0, 0 }; bool msOk[3] = { false, false, false };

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
        rin = rout = 1e-4; ag = 1; agT = 1; dcx = dcy = 0; lv = kLockTarget * kLockTarget; lvT = 1; lvG = 1; lvZ = 0;
        cl1.reset(); cl2.reset(); ch1.reset(); ch2.reset(); sh1.reset(); sh2.reset();
        noise.s = seed ^ 0x9e3779b9u;
        gl = std::cos ((pan + 1) * kPi / 4) * unisonGain; gr = std::sin ((pan + 1) * kPi / 4) * unisonGain;
        tBeats = 0; tSec = 0; press = 0; slide = 0; gOff = gStep = 0;
        for (int k = 0; k < 3; ++k) { msOk[k] = false; msv[k] = 0; } 
        for (int k = 0; k < 3; ++k) { sirenPh[k] = 0; for (int j = 0; j < 16; ++j) mvar[k][j] = r.next(); }
        hordeRate = 1 + 0.3 * p.horde * r.next(); hordeDepth = 1 + 0.25 * p.horde * r.next();
        for (auto& m : mod) m = 0;
    }
};

struct Voice { bool active = false; int note = -1; uint64_t age = 0; bool held = false; bool pedal = false; bool fading = false; };   // pedal: tasto lasciato ma tenuto dal pedale sustain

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
        sm = p; ctlCount = 0; counter = 0; nHeld = 0; lastPitch = -1000; mwS = modWheel; ogPrev = p.outGain; dip = 1; dipDown = false; blockCoefs();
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
        dropHeld (note); if (nHeld == kHeldMax) { for (int i = 1; i < nHeld; ++i) heldKeys[i - 1] = heldKeys[i]; --nHeld; }
        heldKeys[nHeld++] = { note, channel & 31 };
        const double from = leadStrand >= 0 && strands[(size_t) leadStrand].active ? strands[(size_t) leadStrand].pitchNow() : lastPitch;
        if (p.mono > 0)
        {
            const int cur = monoVoice();
            if (p.mono == 2 && cur >= 0) { retarget (cur, note, channel & 31); return; }
            for (int i = 0; i < kMaxVoices; ++i) if (voiceSounding (i)) fadeOut (i);
        }
        else
            for (;;)
            {   // piu di 8 note: la piu vecchia (prima quelle gia lasciate) sfuma in un posto libero
                int cnt = 0, steal = -1;
                for (int i = 0; i < kMaxVoices; ++i)
                {
                    if (voices[i].fading || ! voiceSounding (i)) continue;
                    ++cnt; const bool rel = ! voices[i].held && ! voices[i].pedal, best = steal >= 0 && ! voices[steal].held && ! voices[steal].pedal;
                    if (steal < 0 || (rel && ! best) || (rel == best && voices[i].age < voices[steal].age)) steal = i;
                }
                if (cnt < kPolyphony) break;
                fadeOut (steal);
            }
        int vi = -1; uint64_t oldest = UINT64_MAX;
        for (int i = 0; i < kMaxVoices; ++i) if (! voiceSounding (i)) { vi = i; break; }
        if (vi < 0) for (int i = 0; i < kMaxVoices; ++i) if (voices[i].fading && voices[i].age < oldest) { oldest = voices[i].age; vi = i; }
        if (vi < 0) vi = 0;
        voices[vi].active = true; voices[vi].note = note; voices[vi].held = true; voices[vi].pedal = false; voices[vi].fading = false; voices[vi].age = ++counter;
        const int U = std::max (1, std::min (kMaxUnison, p.unison));
        const double ug = 1.0 / std::sqrt ((double) U);
        for (int u = 0; u < kMaxUnison; ++u)
        {
            auto& s = strands[(size_t) (vi * kMaxUnison + u)];
            if (u >= U) { s.active = false; continue; }
            const double x = U > 1 ? (double) u / (U - 1) * 2 - 1 : 0;
            s.start (note, vel, x * p.detune, x * p.width, ug, (uint32_t) (counter * 7919u + (uint32_t) note * 31u + (uint32_t) u * 104729u), p);
            s.ch = channel & 31; s.noteId = counter;
            if (p.glide > 1e-3 && p.mono != 2 && from > -999) startGlide (s, from - note, p.glide);
            if (u == 0) { auto& vp = vpost[vi]; vp.lv = -1; vp.lvT = 1; vp.lvG = 1; vp.lvZ[0] = vp.lvZ[1] = 0; for (int c = 0; c < 2; ++c) { vp.ch1[c].reset(); vp.ch2[c].reset(); vp.cl1[c].reset(); vp.cl2[c].reset(); vp.sh1[c].set (110.0, fs, true); vp.sh2[c] = vp.sh1[c]; vp.sh1[c].reset(); vp.sh2[c].reset(); } }   // uguale per tutte le voci dell'unison della stessa nota
            if (u == 0) leadStrand = vi * kMaxUnison;
            s.sh1.set (110.0, fs, true); s.sh2 = s.sh1; s.sh1.reset(); s.sh2.reset();
            control (s);
        }
        lastPitch = note;
    }
    // pedale sustain (CC 64): le note lasciate a pedale giu restano finche il pedale non si alza
    void setSustain (bool down) noexcept
    {
        sustainDown = down;
        if (! down) for (int i = 0; i < kMaxVoices; ++i) if (voices[i].active && voices[i].pedal) { voices[i].pedal = false; releaseVoice (i); }
    }
    void releaseVoice (int i) noexcept { for (int u = 0; u < kMaxUnison; ++u) { auto& s = strands[(size_t) (i * kMaxUnison + u)]; if (s.active && s.stage != 3) s.stage = 2; } }
    void noteOff (int note) noexcept
    {
        dropHeld (note);
        for (int i = 0; i < kMaxVoices; ++i)
            if (voices[i].active && voices[i].held && voices[i].note == note)
            {
                if (p.mono > 0 && nHeld > 0) { retarget (i, heldKeys[nHeld - 1].note, heldKeys[nHeld - 1].ch); continue; }   // MONO e LEGATO: si torna al tasto ancora premuto
                voices[i].held = false;
                if (sustainDown) { voices[i].pedal = true; continue; }
                releaseVoice (i);
            }
    }
    void allNotesOff() noexcept { setSustain (false); nHeld = 0; for (int n = 0; n < 128; ++n) noteOff (n); }
    // movimento dei MOTION destinato agli effetti (che sono globali): si prende dalla nota piu recente
    double fxMod (int k) const noexcept { return fxModOut[k & 3]; }
    double genMod (int k) const noexcept { return (k >= 0 && k < kNumDests - kDestGen0) ? genModOut[k] : 0.0; }
    // frequenza della nota piu recente (per il RESONATOR); resta l'ultima quando non suona niente
    double leadHz() noexcept
    {
        if (leadStrand >= 0 && strands[(size_t) leadStrand].active) lastLeadHz = 440.0 * std::pow (2.0, (strands[(size_t) leadStrand].pitchNow() - 69.0) / 12.0);
        return lastLeadHz;
    }
    int activeVoices() const noexcept { int c = 0; for (int i = 0; i < kMaxVoices; ++i) if (! voices[i].fading && voiceSounding (i)) ++c; return c; }
    int activeStrands() const noexcept { int c = 0; for (const auto& s : strands) if (s.active) ++c; return c; }   // voci vere: note x copie dell'unison

    // VARIATION della nota piu recente (per CAPTURE: la variazione che senti diventa una forma Custom)
    double leadVariation (int slot, int step) const noexcept { return leadVar[slot][step]; }
    bool leadVariationOk() const noexcept { return leadVarOk; }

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
                if (ctlCount <= 0) { smooth(); mwS += (modWheel - mwS) * 0.03; blockCoefs(); freeBeats += kCtl / fs * bpm / 60.0; for (auto& s : strands) if (s.active) control (s); ctlCount = kCtl; }
                const int run = std::min (ctlCount, osn - pos);
                runAll (bufL.data() + pos, bufR.data() + pos, run);
                if (dip < 1 || dipDown)
                    for (int i = pos; i < pos + run; ++i)
                    {   // cambio di tipo mentre suona: si scende in 4 ms, si cambia a volume zero, si risale
                        dip = clampd (dip + (dipDown ? -1.0 : 1.0) / (0.004 * fs), 0.0, 1.0); const double g = dip * dip * (3 - 2 * dip);
                        bufL[(size_t) i] *= g; bufR[(size_t) i] *= g;
                    }
                pos += run; ctlCount -= run;
            }
            for (int i = 0; i < chunk; ++i)
            {
                for (int k = 0; k < os; ++k)
                {
                    histL[(size_t) histPos] = bufL[(size_t) (i * os + k)]; histR[(size_t) histPos] = bufR[(size_t) (i * os + k)];
                    histPos = (histPos + 1) % kTaps;
                }
                double aL = 0, aR = 0;   // stessa somma nello stesso ordine, in due tratti senza il controllo del giro a ogni passo
                { const double* f = fir.data(); const double* hl = histL.data(); const double* hr = histR.data(); const int first = kTaps - histPos;
                  for (int t = 0; t < first; ++t) { aL += f[t] * hl[histPos + t]; aR += f[t] * hr[histPos + t]; }
                  for (int t = first; t < kTaps; ++t) { aL += f[t] * hl[t - first]; aR += f[t] * hr[t - first]; } }
                const double og = ogPrev + (sm.outGain - ogPrev) * (i + 1) / chunk;   // OUT sale campione per campione, non a gradini
                outL[done + i] = (float) (aL * og); outR[done + i] = (float) (aR * og);
            }
            ogPrev = sm.outGain;
            for (int i = 0; i < kMaxVoices; ++i) if (voices[i].active && ! voiceSounding (i)) { voices[i].active = false; voices[i].fading = false; }
            if (leadStrand >= 0 && ! strands[(size_t) leadStrand].active) leadStrand = -1;
            if (leadStrand < 0)
            {   // finita la nota, quello che MOTION muoveva torna al suo valore in circa 0.3 s: prima scattava, e si sentiva nella coda degli effetti
                const double k = std::exp (-chunk / (0.1 * sr)); auto back = [k] (double& m) { m = std::abs (m) < 1e-4 ? 0.0 : m * k; };
                for (auto& m : fxModOut) back (m); for (auto& m : genModOut) back (m);
            }
            done += chunk;
        }
    }

private:
    static constexpr int kTaps = 127;
    double sr = 48000, fs = 192000; int os = 4, curQuality = 1;
    double fxModOut[4] = { 0, 0, 0, 0 }, genModOut[kNumDests - kDestGen0] = {}, lastLeadHz = 110.0;
    int leadStrand = -1;
    double leadVar[3][16] = {}; bool leadVarOk = false;   // VARIATION della nota piu recente (per CAPTURE: la variazione che senti diventa una forma Custom)
    Params p, sm; double bpm = 120, freeBeats = 0, chBend[32] = {}, chPress[32] = {}, chSlide[32] = {}, modWheel = 0;
    Voice voices[kMaxVoices];
    std::array<Strand, kMaxVoices * kMaxUnison> strands;
    std::vector<double> bufL, bufR, histL, histR, fir; int histPos = 0, ctlCount = 0; uint64_t counter = 0;

    struct Key { int note = 0, ch = 0; };
    static constexpr int kHeldMax = 32;
    Key heldKeys[kHeldMax]; int nHeld = 0;                       // tasti premuti, nell'ordine (per MONO e LEGATO)
    double lastPitch = -1000, mwS = 0, ogPrev = 1, dip = 1; bool dipDown = false;
    void dropHeld (int note) noexcept { int w = 0; for (int i = 0; i < nHeld; ++i) if (heldKeys[i].note != note) heldKeys[w++] = heldKeys[i]; nHeld = w; }
    void fadeOut (int i) noexcept { voices[i].fading = true; voices[i].held = voices[i].pedal = false; for (int u = 0; u < kMaxUnison; ++u) strands[(size_t) (i * kMaxUnison + u)].stage = 3; }
    int monoVoice() const noexcept
    {
        int b = -1; for (int i = 0; i < kMaxVoices; ++i) if (voices[i].active && ! voices[i].fading && (voices[i].held || voices[i].pedal) && voiceSounding (i) && (b < 0 || voices[i].age > voices[b].age)) b = i;
        return b;
    }
    void startGlide (Strand& s, double off, double secs) noexcept { s.gOff = off; s.gStep = -off * kCtl / (std::max (0.003, secs) * fs); }
    // la nota che suona cambia altezza senza ripartire (scivolando se c'e GLIDE; 3 ms al minimo, cosi il filtro non scatta)
    void retarget (int v, int note, int ch) noexcept
    {
        voices[v].note = note; voices[v].held = true; voices[v].pedal = false; lastPitch = note;
        for (int u = 0; u < kMaxUnison; ++u) { auto& s = strands[(size_t) (v * kMaxUnison + u)]; if (! s.active) continue; const double from = s.pitchNow(); s.note = note; s.ch = ch; startGlide (s, from - note, p.glide); }
    }
    // valori a scelta (tipi, posizioni, forme d'onda): cambiati di colpo mentre una nota suona fanno click
    static bool sameTypes (const Params& a, const Params& b) noexcept
    {
        return a.waveA == b.waveA && a.waveB == b.waveB && a.forgeType == b.forgeType && a.driveType == b.driveType && a.routing == b.routing && a.levelLock == b.levelLock
            && a.fA.type == b.fA.type && a.fA.pos == b.fA.pos && a.fB.type == b.fB.type && a.fB.pos == b.fB.pos;
    }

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
        Params t = p; // quelli continui scivolano; i tipi cambiano subito se non suona niente, altrimenti a volume zero (vedi dip in render)
        if (! sameTypes (sm, p))
        {
            bool any = false; for (const auto& s : strands) any = any || s.active;
            if (any && dip > 0)
            {
                dipDown = true;
                t.waveA = sm.waveA; t.waveB = sm.waveB; t.forgeType = sm.forgeType; t.driveType = sm.driveType; t.routing = sm.routing; t.levelLock = sm.levelLock;
                t.fA.type = sm.fA.type; t.fA.pos = sm.fA.pos; t.fB.type = sm.fB.type; t.fB.pos = sm.fB.pos;
            }
            else
            {
                dipDown = false;
                for (auto& s : strands) if (s.active) { if (sm.fA.type != p.fA.type) s.fsA.reset(); if (sm.fB.type != p.fB.type) s.fsB.reset(); }
            }
        }
        else dipDown = false;
        auto sl = [a] (double& cur, double target) { cur += (target - cur) * a; };
        double heat = sm.heat, temper = sm.temper, cA = sm.fA.cutoff, cB = sm.fB.cutoff, drive = sm.drive, mix = sm.driveMix, core = sm.core,
               lA = sm.levelA, lB = sm.levelB, fmBA = sm.fmBA, fbA = sm.fbA, fl = sm.forgeLevel, fd = sm.forgeDrive, fta = sm.forgeToA, og = sm.outGain,
               xA = sm.xA, yA = sm.yA, xB = sm.xB, yB = sm.yB, rA = sm.fA.res, rB = sm.fB.res, sub = sm.sub, fs2 = sm.forgeSend,
               aC = sm.amtC, aD = sm.amtD, ff = sm.forgeFeedback, mA = sm.fA.mix, mB = sm.fB.mix;
        sl (aC, p.amtC); sl (aD, p.amtD); sl (ff, p.forgeFeedback); sl (mA, p.fA.mix); sl (mB, p.fB.mix);
        sl (heat, p.heat); sl (temper, p.temper); sl (drive, p.drive); sl (mix, p.driveMix); sl (core, p.core); sl (lA, p.levelA); sl (lB, p.levelB);
        sl (fmBA, p.fmBA); sl (fbA, p.fbA); sl (fl, p.forgeLevel); sl (fd, p.forgeDrive); sl (fta, p.forgeToA); sl (og, p.outGain);
        sl (xA, p.xA); sl (yA, p.yA); sl (xB, p.xB); sl (yB, p.yB); sl (rA, p.fA.res); sl (rB, p.fB.res); sl (sub, p.sub); sl (fs2, p.forgeSend);
        cA *= std::pow (p.fA.cutoff / std::max (1.0, cA), a); cB *= std::pow (p.fB.cutoff / std::max (1.0, cB), a);
        sm = t; sm.heat = heat; sm.temper = temper; sm.fA.cutoff = cA; sm.fB.cutoff = cB; sm.drive = drive; sm.driveMix = mix; sm.core = core;
        sm.levelA = lA; sm.levelB = lB; sm.fmBA = fmBA; sm.fbA = fbA; sm.forgeLevel = fl; sm.forgeDrive = fd; sm.forgeToA = fta; sm.outGain = og;
        sm.xA = xA; sm.yA = yA; sm.xB = xB; sm.yB = yB; sm.fA.res = rA; sm.fB.res = rB; sm.sub = sub; sm.forgeSend = fs2;
        sm.amtC = aC; sm.amtD = aD; sm.forgeFeedback = ff; sm.fA.mix = mA; sm.fB.mix = mB;
    }
    // inviluppo di pitch: semitoni da sommare alla nota, t secondi dopo l'attacco
    double pitchEnv (double t) const noexcept
    {
        if (sm.pEnvAmt == 0.0 || t >= sm.pEnvTime) return 0.0;
        const double k = 0.5 + 7.0 * sm.pEnvCurve, e1 = std::exp (-k), u = t / std::max (1e-3, sm.pEnvTime);
        return sm.pEnvAmt * (std::exp (-k * u) - e1) / (1.0 - e1);
    }

    static constexpr double TC[4] = { 1.0, 1.41421356, 1.25992105, 1.61803399 };
    void control (Strand& s) noexcept
    {
        for (auto& m : s.mod) m = 0;
        if (s.gOff != 0) { const double g = s.gOff + s.gStep; s.gOff = (g > 0) == (s.gOff > 0) ? g : 0.0; }
        const double np = s.pitchNow();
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
            // DECLICK: i salti (Square, Saw, S&H, scalini) scivolano in circa 2 ms invece che di colpo: niente click sul filtro, sul timbro o sul volume
            if (! s.msOk[k]) { s.msv[k] = v; s.msOk[k] = true; } else { s.msv[k] += (v - s.msv[k]) * bc.mSm; v = s.msv[k]; }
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
                case kSrcKey:      v = clampd ((np - 60.0) / 48.0, -1.0, 1.0); break;
                case kSrcRandom:   v = s.rnd; break;
                case kSrcModWheel: v = mwS; break;
                default: break;
            }
            s.mod[ms.dest] += v * ms.amt;
        }
        if (leadStrand >= 0 && &s == &strands[(size_t) leadStrand]) { for (int k = 0; k < 4; ++k) fxModOut[k] = s.mod[kDestEchoMix + k]; for (int k = 0; k < kNumDests - kDestGen0; ++k) genModOut[k] = s.mod[kDestGen0 + k]; for (int k = 0; k < 3; ++k) for (int j = 0; j < 16; ++j) leadVar[k][j] = s.mvar[k][j]; leadVarOk = true; }
        const double semis = np - 69 + s.cents / 100 + chBend[0] * sm.bendRange + (s.ch > 0 ? chBend[s.ch] * sm.mpeBendRange : 0.0) + sm.bite * 12 * s.eBiteP + 24 * s.mod[kDestPitch] + pitchEnv (s.tSec);
        s.freq = 440.0 * std::pow (2.0, semis / 12.0);
        // senza modulazione su quella destinazione il valore e lo stesso per tutte le voci: si usa quello gia calcolato per il blocco
        const double ratio[4] = { sm.ratioA * (s.mod[kDestRatioA] == 0 ? bc.fineA : std::pow (2.0, sm.fineA / 1200 + 6 * s.mod[kDestRatioA])),
                                  sm.ratioB * (s.mod[kDestRatioB] == 0 ? bc.fineB : std::pow (2.0, sm.fineB / 1200 + 6 * s.mod[kDestRatioB])), sm.ratioC, sm.ratioD };
        if (s.mod[kDestTemper] != 0)
        {   // TEMPER modulabile
            const double tp = clampd (sm.temper + s.mod[kDestTemper], 0.0, 1.0);
            for (int i = 0; i < 4; ++i) s.inc[i] = s.freq * ratio[i] * std::pow (TC[i], tp) / fs;
        }
        else for (int i = 0; i < 4; ++i) s.inc[i] = s.freq * ratio[i] * bc.tc[i] / fs;
        s.incC = s.freq / fs;
        s.fcA = sm.fA.cutoff * std::pow (2.0, sm.fA.env * s.eFA + sm.fA.key * (np - 60) / 12.0 + 5 * s.mod[kDestCutA]);
        s.fcB = sm.fB.cutoff * std::pow (2.0, sm.fB.env * s.eFB + sm.fB.key * (np - 60) / 12.0 + 5 * s.mod[kDestCutB]);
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
    struct VoicePost { Biquad ch1[2], ch2[2], cl1[2], cl2[2], sh1[2], sh2[2]; double lv = -1, lvT = 1, lvG = 1, lvZ[2] = { 0, 0 }; };
    VoicePost vpost[kMaxVoices];
    bool sustainDown = false;
    struct VoiceBuf { double A[2][kCtl], C[2][kCtl], S[2][kCtl], E[kCtl]; };
    VoiceBuf vbuf[kMaxVoices];

    // un tratto (al massimo kCtl campioni) di tutte le voci: a coppie dove si puo (2 corsie), la dispari da sola
    void runAll (double* L, double* R, int n) noexcept
    {
        Strand* act[kMaxVoices * kMaxUnison]; int na = 0;
        for (auto& s : strands) if (s.active) act[na++] = &s;
        if (na == 0) return;
        const bool vp = (sm.core > 0 || sm.sub > 0) && sm.horde < 1e-6;
        bool first[kMaxVoices * kMaxUnison]; VoiceBuf* vb[kMaxVoices * kMaxUnison]; double fsum[kMaxVoices] = {}; int cnt[kMaxVoices] = {}; double tgt[kMaxVoices] = {};
        for (int i = 0; i < na; ++i)
        {
            const int v = (int) (act[i] - strands.data()) / kMaxUnison;
            first[i] = cnt[v] == 0; vb[i] = &vbuf[v]; fsum[v] += act[i]->freq; ++cnt[v];
            { const double w = kLockTarget * act[i]->vel * 0.4; tgt[v] += w * w * (act[i]->gl * act[i]->gl + act[i]->gr * act[i]->gr); }   // potenza di riferimento della nota per LEVEL LOCK
        }
        if (vp) for (int v = 0; v < kMaxVoices; ++v) if (cnt[v] > 0)
        {
            auto& q = vbuf[v];
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { q.A[c][i] = 0; q.C[c][i] = 0; q.S[c][i] = 0; }
            for (int i = 0; i < n; ++i) q.E[i] = 0;
        }
        int i = 0;
#if CRUCIBLE_SIMD
        for (; i + 1 < na; i += 2) { if (vp) runKernel<sd::v2d, true> (act + i, first + i, vb + i, L, R, n); else runKernel<sd::v2d, false> (act + i, first + i, vb + i, L, R, n); }
#endif
        for (; i < na; ++i) { if (vp) runKernel<double, true> (act + i, first + i, vb + i, L, R, n); else runKernel<double, false> (act + i, first + i, vb + i, L, R, n); }
        if (vp) for (int v = 0; v < kMaxVoices; ++v) if (cnt[v] > 0) voicePost (v, fsum[v] / cnt[v], tgt[v], L, R, n);
    }
    void voicePost (int v, double favg, double tgt, double* L, double* R, int n) noexcept
    {
        auto& vp = vpost[v]; const auto& q = vbuf[v];
        if (sm.core > 0)
        {
            const double cf = std::min (favg * 3.0, fs * 0.2);
            for (int c = 0; c < 2; ++c)
            {
                vp.cl1[c].set (cf, fs, false); vp.cl2[c].b0 = vp.cl1[c].b0; vp.cl2[c].b1 = vp.cl1[c].b1; vp.cl2[c].b2 = vp.cl1[c].b2; vp.cl2[c].a1 = vp.cl1[c].a1; vp.cl2[c].a2 = vp.cl1[c].a2;
                vp.ch1[c].set (cf, fs, true);  vp.ch2[c].b0 = vp.ch1[c].b0; vp.ch2[c].b1 = vp.ch1[c].b1; vp.ch2[c].b2 = vp.ch1[c].b2; vp.ch2[c].a1 = vp.ch1[c].a1; vp.ch2[c].a2 = vp.ch1[c].a2;
            }
        }
        const double core = sm.core, sub = sm.sub;
        double xs[2][kCtl];
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                double x = q.A[c][i];
                if (core > 0) x = (1 - core) * x + core * (vp.ch2[c].tick (vp.ch1[c].tick (x)) + vp.cl2[c].tick (vp.cl1[c].tick (q.C[c][i])));
                if (sub > 0) x = vp.sh2[c].tick (vp.sh1[c].tick (x)) + sub * q.S[c][i];
                xs[c][i] = x;
            }
        if (sm.levelLock)
        {   // LEVEL LOCK per nota (dopo CORE e SUB, prima dell'inviluppo AMP): stessa regola della voce singola
            if (vp.lv < 0) vp.lv = tgt;
            for (int i = 0; i < n; ++i)
            {
                double pw = 0;
                for (int c = 0; c < 2; ++c) { vp.lvZ[c] += (xs[c][i] - vp.lvZ[c]) * bc.gSh; const double dt = xs[c][i] + 0.585 * (xs[c][i] - vp.lvZ[c]); pw += dt * dt; }
                vp.lv += (pw - vp.lv) * bc.gLv;
                if ((i & 3) == 0) vp.lvT = clampd (std::sqrt (tgt / (vp.lv + 1e-12)), 0.0625, 16.0);
                vp.lvG += (vp.lvT - vp.lvG) * bc.gLv; xs[0][i] *= vp.lvG; xs[1][i] *= vp.lvG;
            }
        }
        for (int c = 0; c < 2; ++c) { double* out = c ? R : L; for (int i = 0; i < n; ++i) out[i] += xs[c][i] * q.E[i]; }
    }

    // valori che dipendono solo dai parametri (non dalla voce): una volta per blocco invece che per ogni voce
    struct BlockCoefs
    {
        double kNz, aInc, dCo, rCo, fCo, kBP, kBM, kBN, kIdx, kFA, kFB, g1, g2, dcR; bool fa[3], fb[3];
        // copia dei parametri che servono a ogni campione
        FilterParams fA, fB; int routing, waveA, waveB, forgeType, driveType;
        double tc[4], fineA, fineB, hc0, gLv, gSh, mSm; bool lock;
        double amtC, amtD, fbA, forgeToA, forgeFeedback, forgeParam, forgeLevel, forgeSend, levelA, noise, bite, fmDecay, driveParam, driveMix, core, sub, sus;
    } bc {};
    void blockCoefs() noexcept
    {
        bc.aInc = 1.0 / (std::max (1e-4, sm.att) * fs); bc.dCo = std::exp (-1.0 / (std::max (1e-4, sm.dec) * fs)); bc.rCo = std::exp (-4.0 / (std::max (1e-3, sm.rel) * fs));
        bc.fCo = std::exp (-1.0 / (0.001 * fs));
        bc.kBP = std::exp (-1.0 / (0.008 * fs)); bc.kBM = std::exp (-1.0 / (0.012 * fs)); bc.kBN = std::exp (-1.0 / (0.006 * fs));
        bc.kNz = std::exp (-1.0 / (std::max (1e-3, sm.noiseDec) * fs));
        bc.kIdx = sm.fmDecay > 1e-4 ? std::exp (-1.0 / (sm.fmDecay * fs)) : 1.0;
        bc.kFA = std::exp (-1.0 / (std::max (1e-3, sm.fA.decay) * fs)); bc.kFB = std::exp (-1.0 / (std::max (1e-3, sm.fB.decay) * fs));
        bc.g1 = 1 - std::exp (-1.0 / (0.026 * fs)); bc.g2 = 1 - std::exp (-1.0 / (0.0087 * fs)); bc.dcR = 1 - kTwoPi * 15.0 / fs;
        for (int p = 0; p < 3; ++p) { bc.fa[p] = sm.fA.type != kOff && sm.fA.pos == p; bc.fb[p] = sm.fB.type != kOff && sm.fB.pos == p; }
        for (int i = 0; i < 4; ++i) bc.tc[i] = std::pow (TC[i], sm.temper);
        bc.fineA = std::pow (2.0, sm.fineA / 1200 + 6 * 0.0); bc.fineB = std::pow (2.0, sm.fineB / 1200 + 6 * 0.0);
        bc.hc0 = std::pow (clampd (sm.heat + 0.0, 0.0, 1.0), 1.6);
        bc.lock = sm.levelLock; bc.mSm = 1 - std::exp (-kCtl / (0.002 * fs)); bc.gLv = 1 - std::exp (-1.0 / (0.040 * fs)); bc.gSh = 1 - std::exp (-kTwoPi * 1500.0 / fs);
        bc.fA = sm.fA; bc.fB = sm.fB; bc.routing = sm.routing; bc.waveA = sm.waveA; bc.waveB = sm.waveB; bc.forgeType = sm.forgeType; bc.driveType = sm.driveType;
        bc.amtC = sm.amtC; bc.amtD = sm.amtD; bc.fbA = sm.fbA; bc.forgeToA = sm.forgeToA; bc.forgeFeedback = sm.forgeFeedback; bc.forgeParam = sm.forgeParam;
        bc.forgeLevel = sm.forgeLevel; bc.forgeSend = sm.forgeSend; bc.levelA = sm.levelA; bc.noise = sm.noise; bc.bite = sm.bite; bc.fmDecay = sm.fmDecay;
        bc.driveParam = sm.driveParam; bc.driveMix = sm.driveMix; bc.core = sm.core; bc.sub = sm.sub; bc.sus = sm.sus;
    }

    // passaggio dello stato tra la voce e le variabili locali del tratto (un elenco solo, usato per caricare e per riscrivere)
    template <class T, class F> static CRUCIBLE_INLINE void hotXfer (HotT<T>& h, Strand& s, Strand& t, bool fA, bool fB, bool post, F&& f) noexcept
    {
        for (int j = 0; j < 4; ++j) { f (h.ph[j], s.ph[j], t.ph[j]); f (h.y[j], s.y[j], t.y[j]); f (h.yp[j], s.yp[j], t.yp[j]); f (h.inc[j], s.inc[j], t.inc[j]); }
        f (h.pc, s.pc, t.pc); f (h.incC, s.incC, t.incC); f (h.F, s.F, t.F); f (h.Fp, s.Fp, t.Fp);
        f (h.eNoise, s.eNoise, t.eNoise); f (h.eBiteP, s.eBiteP, t.eBiteP); f (h.eBiteM, s.eBiteM, t.eBiteM); f (h.eBiteN, s.eBiteN, t.eBiteN); f (h.eIdx, s.eIdx, t.eIdx); f (h.eFA, s.eFA, t.eFA); f (h.eFB, s.eFB, t.eFB);
        f (h.rin, s.rin, t.rin); f (h.rout, s.rout, t.rout); f (h.ag, s.ag, t.ag); f (h.agT, s.agT, t.agT); f (h.dcx, s.dcx, t.dcx); f (h.dcy, s.dcy, t.dcy); f (h.lv, s.lv, t.lv); f (h.lvT, s.lvT, t.lvT); f (h.lvG, s.lvG, t.lvG); f (h.lvZ, s.lvZ, t.lvZ);
        auto filt = [&f] (FiltNumT<T>& a, FiltState& b, FiltState& b2, FiltCoefT<T>& ca, FiltCoef& cb, FiltCoef& cb2)
        {
            f (a.lp, b.lp, b2.lp); f (a.bp, b.bp, b2.bp); f (a.fbk, b.fbk, b2.fbk); f (a.rph, b.rph, b2.rph);
            for (int k = 0; k < 4; ++k) f (a.s[k], b.s[k], b2.s[k]);
            for (int k = 0; k < 3; ++k) { f (a.vl[k], b.vl[k], b2.vl[k]); f (a.vb[k], b.vb[k], b2.vb[k]); f (ca.vg[k], cb.vg[k], cb2.vg[k]); f (ca.vinv[k], cb.vinv[k], cb2.vinv[k]); }
            for (int k = 0; k < 6; ++k) f (a.ap[k], b.ap[k], b2.ap[k]);
            f (ca.g, cb.g, cb2.g); f (ca.gl, cb.gl, cb2.gl); f (ca.per, cb.per, cb2.per); f (ca.ap, cb.ap, cb2.ap); f (ca.inc, cb.inc, cb2.inc); f (ca.inv, cb.inv, cb2.inv);
        };
        if (fA) filt (h.fA, s.fsA, t.fsA, h.cA, s.cA, t.cA);
        if (fB) filt (h.fB, s.fsB, t.fsB, h.cB, s.cB, t.cB);
        if (post)
        {
            auto bq = [&f] (BiquadT<T>& a, Biquad& b, Biquad& b2) { f (a.b0, b.b0, b2.b0); f (a.b1, b.b1, b2.b1); f (a.b2, b.b2, b2.b2); f (a.a1, b.a1, b2.a1); f (a.a2, b.a2, b2.a2); f (a.z1, b.z1, b2.z1); f (a.z2, b.z2, b2.z2); };
            bq (h.cl1, s.cl1, t.cl1); bq (h.cl2, s.cl2, t.cl2); bq (h.ch1, s.ch1, t.ch1); bq (h.ch2, s.ch2, t.ch2); bq (h.sh1, s.sh1, t.sh1); bq (h.sh2, s.sh2, t.sh2);
        }
    }
    // Filter FM: il taglio segue l'oscillatore B a ogni campione (i coefficienti si rifanno una corsia alla volta)
    template <class T> void fmCoef (FiltCoefT<T>& c, Strand* const* ss, bool isA, const FilterParams& fp, T modB) noexcept
    {
        for (int l = 0; l < sd::Lanes<T>::n; ++l)
        {
            Strand& s = *ss[l]; FiltCoef& sc = isA ? s.cA : s.cB;
            filtCoef (sc, fp.type, (isA ? s.fcA : s.fcB) * std::exp (0.693147 * fp.fm * sd::lane (modB, l)), fs, fp.res);
            sd::setLane (c.g, l, sc.g); sd::setLane (c.gl, l, sc.gl); sd::setLane (c.per, l, sc.per); sd::setLane (c.ap, l, sc.ap); sd::setLane (c.inc, l, sc.inc); sd::setLane (c.inv, l, sc.inv);
            for (int k = 0; k < 3; ++k) { sd::setLane (c.vg[k], l, sc.vg[k]); sd::setLane (c.vinv[k], l, sc.vinv[k]); }
        }
    }
    template <class T> CRUCIBLE_INLINE T stageT (HotT<T>& h, Strand* const* ss, FiltState* const* cA, FiltState* const* cB, const BlockCoefs& c, int pos, T x, T modB) noexcept
    {
        const bool a = c.fa[pos], b = c.fb[pos];
        if (! a && ! b) return x;
        if (a && c.fA.fm > 1e-4) fmCoef (h.cA, ss, true, c.fA, modB);
        if (b && c.fB.fm > 1e-4) fmCoef (h.cB, ss, false, c.fB, modB);
        if (a && b && c.routing == 1)
            return 0.5 * (x + c.fA.mix * (filtTickT (h.fA, h.cA, cA, c.fA.type, x, c.fA.res, c.fA.drive) - x))
                 + 0.5 * (x + c.fB.mix * (filtTickT (h.fB, h.cB, cB, c.fB.type, x, c.fB.res, c.fB.drive) - x));
        if (a) x += c.fA.mix * (filtTickT (h.fA, h.cA, cA, c.fA.type, x, c.fA.res, c.fA.drive) - x);
        if (b) x += c.fB.mix * (filtTickT (h.fB, h.cB, cB, c.fB.type, x, c.fB.res, c.fB.drive) - x);
        return x;
    }
    // il conto vero, campione per campione. T = double: una voce; T = v2d: due voci insieme.
    template <class T, bool VP> void runKernel (Strand* const* ss, const bool* firstOfVoice, VoiceBuf* const* vb, double* L, double* R, int n) noexcept
    {
        constexpr int NL = sd::Lanes<T>::n;
        const BlockCoefs c = bc; const double fsr = fs;
        double t0[2], t1[2], t2[2], t3[2];
        for (int l = 0; l < NL; ++l)
        {
            const Strand& s = *ss[l];
            const double hc = s.mod[kDestHeat] == 0 ? c.hc0 : std::pow (clampd (sm.heat + s.mod[kDestHeat], 0.0, 1.0), 1.6), h2 = hc * hc;
            t0[l] = hc; t1[l] = 0.2 + hc;
            t2[l] = std::max (0.0, sm.forgeDrive + 3 * s.mod[kDestForgeDrive]) * (0.4 + 3.0 * h2);
            t3[l] = std::max (0.0, sm.drive + 3 * s.mod[kDestDrive]) * (0.5 + 2.0 * hc);
        }
        const T hc = sd::fromLanes<T> (t0), fbs = sd::fromLanes<T> (t1), fd = sd::fromLanes<T> (t2), hd = sd::fromLanes<T> (t3);
        auto pk = [ss] (auto fn) { double a[2]; for (int l = 0; l < NL; ++l) a[l] = fn (*ss[l]); return sd::fromLanes<T> (a); };
        const T xA = pk ([this] (const Strand& s) { return clampd (sm.xA + s.mod[kDestXA], 0.0, 1.0); }), yA = pk ([this] (const Strand& s) { return clampd (sm.yA + s.mod[kDestYA], 0.0, 1.0); });
        const T xB = pk ([this] (const Strand& s) { return clampd (sm.xB + s.mod[kDestXB], 0.0, 1.0); }), yB = pk ([this] (const Strand& s) { return clampd (sm.yB + s.mod[kDestYB], 0.0, 1.0); });
        const T fmBA = pk ([this] (const Strand& s) { return std::max (0.0, sm.fmBA + 3 * s.mod[kDestFmBA]); }), levelB = pk ([this] (const Strand& s) { return clampd (sm.levelB + s.mod[kDestLevelB], 0.0, 1.0); });
        const T idxv = pk ([] (const Strand& s) { return s.idxv; }), velv = pk ([] (const Strand& s) { return s.vel; });
        double gl[2] = { 0, 0 }, gr[2] = { 0, 0 }; for (int l = 0; l < NL; ++l) { gl[l] = ss[l]->gl; gr[l] = ss[l]->gr; }
        const T wv = pk ([] (const Strand& s) { return s.vel * 0.4; });
        const double sendA = c.forgeSend, sendB = c.forgeSend * 0.4;
        const bool useForge = c.forgeSend > 1e-4 && (c.forgeLevel > 1e-4 || c.forgeToA > 1e-4);
        const bool anyA = c.fA.type != kOff, anyB = c.fB.type != kOff, post = ! VP && (c.core > 0 || c.sub > 0);
        const bool idxOn = c.fmDecay > 1e-4, biteNz = useForge && c.bite > 0, nzOn = c.noise > 0;
        DistState* dF[2]; DistState* dD[2]; FiltState* cbA[2]; FiltState* cbB[2]; bool alive[2] = { false, false };
        HotT<T> h; Strand& sLo = *ss[0]; Strand& sHi = *ss[NL - 1];
        for (int l = 0; l < NL; ++l) { Strand& s = *ss[l]; dF[l] = &s.dF; dD[l] = &s.dD; cbA[l] = &s.fsA; cbB[l] = &s.fsB; alive[l] = true; }
        hotXfer (h, sLo, sHi, anyA, anyB, post, [] (T& v, double& a, double& b) { v = sd::PairOf<T>::make (a, b); });
        const T one = sd::bcast<T> (1.0);
        bool wrap1 = true;
        for (int l = 0; l < NL; ++l) { const Strand& s = *ss[l]; for (int j = 0; j < 4; ++j) wrap1 = wrap1 && s.inc[j] >= 0.0 && s.inc[j] < 1.0 && s.ph[j] <= 1.0; wrap1 = wrap1 && s.incC >= 0.0 && s.incC < 1.0 && s.pc <= 1.0; }
        for (int i = 0; i < n; ++i)
        {
            double ev[2] = { 0, 0 }; bool anyAlive = false;
            for (int l = 0; l < NL; ++l)
            {
                if (! alive[l]) continue;
                Strand& s = *ss[l];
                if (s.stage == 0) { s.env += c.aInc; if (s.env >= 1) { s.env = 1; s.stage = 1; } }
                else if (s.stage == 1) s.env = c.sus + (s.env - c.sus) * c.dCo;
                else { s.env *= s.stage == 3 ? c.fCo : c.rCo; if (s.env < 1e-4) { s.active = false; alive[l] = false; continue; } }
                ev[l] = s.env; anyAlive = true;
            }
            if (! anyAlive) break;
            const T ienv = idxOn ? h.eIdx : one;
            const T ms = (0.25 + 1.75 * hc) * (0.35 + 0.65 * ienv) * idxv * (1.0 + c.bite * 3 * h.eBiteM);
            const T aA = 0.5 * (h.y[0] + h.yp[0]), aB = 0.5 * (h.y[1] + h.yp[1]), aC = 0.5 * (h.y[2] + h.yp[2]), aD = 0.5 * (h.y[3] + h.yp[3]), aF = 0.5 * (h.F + h.Fp);
            T yn[4];
            yn[3] = c.amtD > 1e-4 ? sinTurnT (h.ph[3]) : sd::bcast<T> (0.0);
            yn[2] = c.amtC > 1e-4 ? sinTurnT (h.ph[2]) : sd::bcast<T> (0.0);
            yn[1] = oscWaveT (c.waveB, h.ph[1] + (c.amtC * ms * aC) / kTwoPi, xB, yB);
            yn[0] = oscWaveT (c.waveA, h.ph[0] + (fmBA * ms * aB + c.amtD * ms * aD + c.fbA * fbs * aA + c.forgeToA * ms * aF) / kTwoPi, xA, yA);
            T Fn = sd::bcast<T> (0.0);
            if (useForge)
            {
                T fin = c.forgeFeedback * aF + sendA * yn[0] + sendB * yn[1];
                fin = stageT (h, ss, cbA, cbB, c, kLoop, fin, yn[1]);
                if (biteNz) { double z[2]; for (int l = 0; l < NL; ++l) z[l] = ss[l]->noise.next(); fin += c.bite * 1.5 * sd::fromLanes<T> (z) * h.eBiteN; }
                Fn = distortT (dF, fin, fd, c.forgeType, c.forgeParam, h.pc, fsr);
            }
            for (int j = 0; j < 4; ++j) { h.yp[j] = h.y[j]; h.y[j] = yn[j]; }
            h.Fp = h.F; h.F = Fn;
            T X = c.forgeLevel * Fn + c.levelA * yn[0] + levelB * yn[1];
            if (nzOn) { double z[2]; for (int l = 0; l < NL; ++l) z[l] = ss[l]->noise.next(); X += c.noise * 1.2 * sd::fromLanes<T> (z) * h.eNoise; h.eNoise *= c.kNz; }
            X = stageT (h, ss, cbA, cbB, c, kPre, X, yn[1]);
            T D = distortT (dD, X, hd, c.driveType, c.driveParam, h.pc, fsr);
            D = (1 - c.driveMix) * X + c.driveMix * D;
            h.rin += (X * X - h.rin) * c.g1; h.rout += (D * D - h.rout) * c.g1;
            if ((i & 3) == 0) h.agT = sd::tsqrt (h.rin / (h.rout + 1e-9));
            h.ag += (h.agT - h.ag) * c.g2; D *= h.ag;
            h.dcy = D - h.dcx + c.dcR * h.dcy; h.dcx = D; D = h.dcy;
            T out = stageT (h, ss, cbA, cbB, c, kPost, D, yn[1]);
            if constexpr (VP)
            {   // CORE e SUB sono filtri lineari uguali per tutte le copie dell'unison: si sommano le copie e si filtra una volta per nota
                // (sin 2x e sin 3x di CORE dalle identita trigonometriche: due seni invece di tre)
                const T ow = out * wv;   // le somme finali restano una corsia alla volta, scritte come nella versione a una voce
                for (int l = 0; l < NL; ++l) if (alive[l]) { vb[l]->A[0][i] += sd::lane (ow, l) * gl[l]; vb[l]->A[1][i] += sd::lane (ow, l) * gr[l]; }
                if (c.core > 0)
                {
                    const T s1 = sinTurnT (h.pc), c1 = sinTurnT (h.pc + 0.25), cs = 0.75 * (s1 + 0.35 * 2 * s1 * c1 + 0.12 * s1 * (3.0 - 4.0 * s1 * s1)) * wv;
                    for (int l = 0; l < NL; ++l) if (alive[l]) { vb[l]->C[0][i] += sd::lane (cs, l) * gl[l]; vb[l]->C[1][i] += sd::lane (cs, l) * gr[l]; }
                }
                if (c.sub > 0)
                {
                    const T sn = sinTurnT (h.pc) * wv;
                    for (int l = 0; l < NL; ++l) if (alive[l]) { vb[l]->S[0][i] += sd::lane (sn, l) * gl[l]; vb[l]->S[1][i] += sd::lane (sn, l) * gr[l]; }
                }
                for (int l = 0; l < NL; ++l) if (alive[l] && firstOfVoice[l]) vb[l]->E[i] = ev[l];
            }
            else
            {
                if (c.core > 0)
                {
                    const T halo = h.ch2.tick (h.ch1.tick (out));
                    const T cs = 0.75 * (sinTurnT (h.pc) + 0.35 * sinTurnT (2.0 * h.pc) + 0.12 * sinTurnT (3.0 * h.pc));
                    out = (1 - c.core) * out + c.core * (halo + h.cl2.tick (h.cl1.tick (cs)));
                }
                if (c.sub > 0) { out = h.sh2.tick (h.sh1.tick (out)); out += c.sub * sinTurnT (h.pc); }
                if (c.lock)
                {   // LEVEL LOCK: misura la potenza della voce prima dell'inviluppo AMP (40 ms) e la riporta al livello di riferimento, entro +-24 dB
                    h.lvZ += (out - h.lvZ) * c.gSh; const T dt = out + 0.585 * (out - h.lvZ);   // gli alti pesano 4 dB in piu, come li sente l'orecchio
                    h.lv += (dt * dt - h.lv) * c.gLv;
                    if ((i & 3) == 0) { const T g = kLockTarget / sd::tsqrt (h.lv + 1e-9); h.lvT = sd::sel (g > 16.0, sd::bcast<T> (16.0), sd::sel (g < 0.0625, sd::bcast<T> (0.0625), g)); }
                    h.lvG += (h.lvT - h.lvG) * c.gLv; out *= h.lvG;
                }
                const T v = out * sd::fromLanes<T> (ev) * velv * 0.4;
                for (int l = 0; l < NL; ++l) if (alive[l]) { L[i] += sd::lane (v, l) * gl[l]; R[i] += sd::lane (v, l) * gr[l]; }
            }
            // fasi sempre >= 0: identico a togliere floor(). Se ogni passo e minore di un giro basta togliere un giro al massimo.
            if (wrap1)
            {
                for (int j = 0; j < 4; ++j) { h.ph[j] += h.inc[j]; h.ph[j] = sd::sel (h.ph[j] >= 1.0, h.ph[j] - 1.0, h.ph[j]); }
                h.pc += h.incC; h.pc = sd::sel (h.pc >= 1.0, h.pc - 1.0, h.pc);
            }
            else
            {
                for (int j = 0; j < 4; ++j) { h.ph[j] += h.inc[j]; while (sd::any (h.ph[j] >= 1.0)) h.ph[j] = sd::sel (h.ph[j] >= 1.0, h.ph[j] - 1.0, h.ph[j]); }
                h.pc += h.incC; while (sd::any (h.pc >= 1.0)) h.pc = sd::sel (h.pc >= 1.0, h.pc - 1.0, h.pc);
            }
            h.eBiteP *= c.kBP; h.eBiteM *= c.kBM; h.eBiteN *= c.kBN; h.eIdx *= c.kIdx; h.eFA *= c.kFA; h.eFB *= c.kFB;
        }
        if (alive[0] || alive[NL - 1]) hotXfer (h, sLo, sHi, anyA, anyB, post, [&alive] (T& v, double& a, double& b) { sd::unpair (v, a, b, alive); });
    }
};
} // namespace crucible
