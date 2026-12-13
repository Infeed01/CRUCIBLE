// CRUCIBLE - sezione effetti globale (senza JUCE). Lavora alla frequenza dell'host, dopo le voci.
// SQUASH (multibanda su e giu), SHIFT (frequency shifter), CHOP (gate a 16 scalini), ECHO e REVERB con DUCK,
// WIDE, FREEZE, CLIP e KICK LOCK (duck a tempo su ogni quarto). Ordine libero; KICK LOCK sempre in fondo.
#pragma once
#include "CrucibleEngine.h"

namespace crucible
{
enum FxId { kFxSquash = 0, kFxShift, kFxChop, kFxEcho, kFxReverb, kFxWide, kFxFreeze, kFxClip, kNumFx };

struct FxParams
{
    int order[kNumFx] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    double heat = 0.5, bpm = 120;
    bool sqOn = false; double sqAmt = 0.5, sqSpeed = 0.5, sqBright = 0, sqLink = 0;
    bool shOn = false; double shHz = 50, shMix = 1, shLink = 0; bool shSpread = false;
    bool chOn = false; int chPattern = 0xB6DB; double chDepth = 1, chSmooth = 0.2, chBeats = 0.25, chLink = 0;
    bool ecOn = false; double ecBeats = 0.75, ecFeedback = 0.45, ecBurn = 0.2, ecTone = 0.6, ecMix = 0.3, ecDuck = 0, ecDuckRel = 0.3, ecLink = 0; bool ecPing = true;
    bool rvOn = false; int rvType = 5; double rvSize = 0.5, rvDecay = 0.5, rvPre = 0.02, rvTone = 0.6, rvLowCut = 200, rvMix = 0.3, rvDuck = 0, rvDuckRel = 0.3, rvLink = 0;
    bool wdOn = false; double wdAmt = 0.5, wdRate = 0.4, wdLink = 0;
    bool frOn = false; double frLen = 0.25, frLevel = 0.8;
    bool clOn = false; double clDrive = 6, clHard = 0.3, clLink = 0;
    bool klOn = false; double klDepth = 0.8, klRel = 0.15, klLows = 0;
};

class Fx
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        int n = 1; while (n < (int) (2.6 * sr)) n <<= 1;
        for (auto& b : echoBuf) b.assign ((size_t) n, 0.0f);
        echoMask = n - 1; echoW = 0; echoDelay = 0.3 * sr;
        for (auto& l : rvLine) l.assign (16384, 0.0f);
        rvW = 0;
        for (auto& l : rvAp) l.assign (2048, 0.0f);
        rvApW = 0;
        int pn = 1; while (pn < (int) (0.26 * sr)) pn <<= 1;
        for (auto& b : preBuf) b.assign ((size_t) pn, 0.0f);
        preMask = pn - 1; preW = 0;
        for (auto& b : wideBuf) b.assign (8192, 0.0f);
        wideW = 0;
        int fn = 1; while (fn < (int) (1.2 * sr)) fn <<= 1;
        for (auto& b : recBuf) b.assign ((size_t) fn, 0.0f);
        recMask = fn - 1; recW = 0;
        for (auto& b : loopBuf) b.assign ((size_t) (0.55 * sr) + 8, 0.0f);
        for (int c = 0; c < 2; ++c) { xl1[c].set (160, sr, false); xl2[c] = xl1[c]; xh1[c].set (160, sr, true); xh2[c] = xh1[c]; ml1[c].set (2500, sr, false); ml2[c] = ml1[c]; mh1[c].set (2500, sr, true); mh2[c] = mh1[c];
                                      klLp[c].set (200, sr, false); wideHp[c].set (180, sr, true); }
        reset();
    }
    void reset()
    {
        for (auto& b : echoBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& l : rvLine) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& l : rvAp) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& b : preBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : wideBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : recBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (int c = 0; c < 2; ++c) { xl1[c].reset(); xl2[c].reset(); xh1[c].reset(); xh2[c].reset(); ml1[c].reset(); ml2[c].reset(); mh1[c].reset(); mh2[c].reset(); klLp[c].reset(); wideHp[c].reset(); rvHp[c] = 0; ecLp[c] = ecHp[c] = 0; }
        for (auto& e : sqEnv) e = 1e-3;
        sqIn = sqOut = 1e-4; sqMake = 1;
        std::memset (hil, 0, sizeof (hil)); hilDelay[0] = hilDelay[1] = 0; shPhase = 0;
        chopGain = 1; ecDuckEnv = rvDuckEnv = 0; widePh = 0;
        for (auto& d : rvLp) d = 0;
        frGain = 0; frPos = 0; frLenS = 0; frWasOn = false; beats = 0;
    }
    void setParams (const FxParams& np) noexcept { p = np; }
    // se l'host suona passa la posizione in battiti dell'inizio del blocco, altrimenti un numero negativo
    void process (float* L, float* R, int n, double hostBeats) noexcept
    {
        if (hostBeats >= 0) beats = hostBeats;
        const double dBeat = p.bpm / 60.0 / sr;
        for (int i = 0; i < n; ++i)
        {
            double l = L[i], r = R[i];
            for (int k = 0; k < kNumFx; ++k)
                switch (p.order[k])
                {
                    case kFxSquash: if (p.sqOn) squash (l, r); break;
                    case kFxShift:  if (p.shOn) shift (l, r); break;
                    case kFxChop:   if (p.chOn) chop (l, r); break;
                    case kFxEcho:   if (p.ecOn) echo (l, r); break;
                    case kFxReverb: if (p.rvOn) reverb (l, r); break;
                    case kFxWide:   if (p.wdOn) wide (l, r); break;
                    case kFxFreeze: freeze (l, r); break;
                    case kFxClip:   if (p.clOn) clip (l, r); break;
                    default: break;
                }
            if (p.klOn) kickLock (l, r);
            L[i] = (float) l; R[i] = (float) r;
            beats += dBeat;
        }
    }

private:
    double sr = 48000, beats = 0; FxParams p;
    double amt (double a, double link) const noexcept { return clampd (a + link * p.heat, 0.0, 1.0); }

    // ---- SQUASH: tre bande, ognuna spinta verso un livello bersaglio (su e giu), volume finale pareggiato
    Biquad xl1[2], xl2[2], xh1[2], xh2[2], ml1[2], ml2[2], mh1[2], mh2[2]; double sqEnv[3] = { 1e-3, 1e-3, 1e-3 }, sqIn = 1e-4, sqOut = 1e-4, sqMake = 1;
    void squash (double& l, double& r) noexcept
    {
        const double a = amt (p.sqAmt, p.sqLink); if (a < 1e-4) return;
        double x[2] = { l, r }, band[3][2];
        for (int c = 0; c < 2; ++c)
        {
            band[0][c] = xl2[c].tick (xl1[c].tick (x[c]));
            const double rest = xh2[c].tick (xh1[c].tick (x[c]));
            band[1][c] = ml2[c].tick (ml1[c].tick (rest)); band[2][c] = mh2[c].tick (mh1[c].tick (rest));
        }
        static const double target[3] = { 0.09, 0.07, 0.045 };
        const double att = 1 - std::exp (-1.0 / (0.003 * sr)), rel = 1 - std::exp (-1.0 / ((0.04 + 0.3 * (1 - p.sqSpeed)) * sr));
        double oL = 0, oR = 0;
        for (int b = 0; b < 3; ++b)
        {
            const double pk = std::max (std::abs (band[b][0]), std::abs (band[b][1]));
            sqEnv[b] += (pk > sqEnv[b] ? att : rel) * (pk - sqEnv[b]);
            double g = std::pow (target[b] / (sqEnv[b] + 1e-5), 0.75 * a);
            g = clampd (g, 0.125, 16.0);
            if (b == 2) g *= std::pow (2.0, p.sqBright); else if (b == 0) g *= std::pow (2.0, -0.5 * p.sqBright);
            oL += band[b][0] * g; oR += band[b][1] * g;
        }
        const double k = 1 - std::exp (-1.0 / (0.3 * sr));
        sqIn += (l * l + r * r - sqIn) * k; sqOut += (oL * oL + oR * oR - sqOut) * k;
        sqMake += (clampd (std::sqrt ((sqIn + 1e-9) / (sqOut + 1e-9)), 0.05, 4.0) - sqMake) * 0.002;
        l = oL * sqMake; r = oR * sqMake;
    }

    // ---- SHIFT: sposta tutte le frequenze di tot Hz (coppia di Hilbert a passa-tutto)
    double hil[2][2][4][4] = {}, hilDelay[2] = { 0, 0 }, shPhase = 0;   // [canale][ramo][sezione][x1,x2,y1,y2]
    static double hilTick (double st[4][4], const double* c, double x) noexcept
    {
        for (int s = 0; s < 4; ++s) { const double y = c[s] * (x + st[s][3]) - st[s][1]; st[s][1] = st[s][0]; st[s][0] = x; st[s][3] = st[s][2]; st[s][2] = y; x = y; }
        return x;
    }
    void shift (double& l, double& r) noexcept
    {
        static const double c1[4] = { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 }, c2[4] = { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };
        const double mix = amt (p.shMix, p.shLink);
        shPhase += p.shHz / sr; shPhase -= ffloor (shPhase);
        const double cs = fastSinTurn (shPhase + 0.25), sn = fastSinTurn (shPhase);
        double x[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            const double i1 = hilTick (hil[c][0], c1, x[c]), q = hilTick (hil[c][1], c2, x[c]);
            const double in = hilDelay[c]; hilDelay[c] = i1;
            const double up = in * cs + q * sn, dn = in * cs - q * sn;
            x[c] += mix * (((c == 1 && p.shSpread) ? dn : up) - x[c]);
        }
        l = x[0]; r = x[1];
    }

    // ---- CHOP: gate a 16 scalini a tempo
    double chopGain = 1;
    void chop (double& l, double& r) noexcept
    {
        const double depth = amt (p.chDepth, p.chLink);
        const long long step = (long long) ffloor (beats / std::max (0.03, p.chBeats));
        const bool open = ((p.chPattern >> (int) (step & 15)) & 1) != 0;
        const double k = 1 - std::exp (-1.0 / ((0.0005 + 0.03 * p.chSmooth) * sr));
        chopGain += ((open ? 1.0 : 1.0 - depth) - chopGain) * k;
        l *= chopGain; r *= chopGain;
    }

    // ---- ECHO: delay a tempo, ping-pong, il ritorno passa da filtro e distorsione; DUCK sul suono asciutto
    std::vector<float> echoBuf[2]; int echoMask = 0, echoW = 0; double echoDelay = 1000, ecLp[2] = { 0, 0 }, ecHp[2] = { 0, 0 }, ecDuckEnv = 0;
    static double duckGain (double& env, double dry, double duck, double relSec, double sr) noexcept
    {
        // il controllo (0..1) sale subito quando c'e suono e scende con il tempo di rilascio appena il suono finisce
        const double c = clampd (dry * 6.0, 0.0, 1.0);
        const double a = c > env ? 1 - std::exp (-1.0 / (0.004 * sr)) : 1 - std::exp (-1.0 / (std::max (0.02, relSec) * sr));
        env += (c - env) * a;
        return 1.0 - duck * env;
    }
    void echo (double& l, double& r) noexcept
    {
        const double target = clampd (p.ecBeats * 60.0 / p.bpm * sr, 16.0, (double) echoMask - 8);
        echoDelay += (target - echoDelay) * 0.0008;
        double rp = echoW - echoDelay; if (rp < 0) rp += echoMask + 1;
        const int i0 = (int) rp; const double fr = rp - i0;
        double d[2];
        for (int c = 0; c < 2; ++c) d[c] = echoBuf[c][(size_t) (i0 & echoMask)] * (1 - fr) + echoBuf[c][(size_t) ((i0 + 1) & echoMask)] * fr;
        const double lpK = 1 - std::exp (-kTwoPi * (800.0 * std::pow (15.0, p.ecTone)) / sr), hpK = 1 - std::exp (-kTwoPi * 120.0 / sr), drv = 1 + 4 * p.ecBurn;
        double fb[2];
        for (int c = 0; c < 2; ++c)
        {
            ecLp[c] += lpK * (d[c] - ecLp[c]); ecHp[c] += hpK * (ecLp[c] - ecHp[c]);
            fb[c] = fastTanh (drv * (ecLp[c] - ecHp[c])) / drv * p.ecFeedback * (1 + 0.25 * p.ecBurn);
        }
        if (p.ecPing) { echoBuf[0][(size_t) echoW] = (float) (0.5 * (l + r) + fb[1]); echoBuf[1][(size_t) echoW] = (float) fb[0]; }
        else          { echoBuf[0][(size_t) echoW] = (float) (l + fb[0]); echoBuf[1][(size_t) echoW] = (float) (r + fb[1]); }
        echoW = (echoW + 1) & echoMask;
        const double g = amt (p.ecMix, p.ecLink) * duckGain (ecDuckEnv, std::max (std::abs (l), std::abs (r)), p.ecDuck, p.ecDuckRel, sr);
        l += d[0] * g; r += d[1] * g;
    }

    // ---- REVERB: rete di ritardi con matrice di Hadamard. Tipi 0-4 = le Room di RUST (4 linee), 5 Hall, 6 Plate (8 linee + diffusori)
    struct RvType { int lines; double ms[8]; double t0, tR, lpHz, gain, diff; };
    static const RvType& rvType (int t) noexcept
    {
        static const RvType k[7] = {
            { 4, { 7.3, 11.1, 13.7, 17.9, 0, 0, 0, 0 }, 0.25, 1.3, 6100, 1.0, 0 },      // Metal
            { 4, { 23.1, 29.7, 37.3, 43.9, 0, 0, 0, 0 }, 1.0, 3.2, 2400, 1.06, 0 },     // Tank
            { 4, { 3.1, 3.3, 6.2, 9.4, 0, 0, 0, 0 }, 0.4, 1.6, 8000, 0.72, 0 },         // Pipe
            { 4, { 2.3, 3.7, 4.9, 6.1, 0, 0, 0, 0 }, 0.15, 0.7, 9000, 0.75, 0 },        // Container
            { 4, { 31.7, 41.3, 53.9, 67.1, 0, 0, 0, 0 }, 1.2, 3.6, 4500, 1.0, 0 },      // Warehouse
            { 8, { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.1, 73.3 }, 0.8, 9.0, 7000, 0.8, 0.7 },   // Hall
            { 8, { 11.3, 13.7, 17.9, 19.3, 23.1, 26.9, 29.3, 31.7 }, 0.4, 4.5, 11000, 0.7, 0.75 } }; // Plate
        return k[t < 0 ? 0 : (t > 6 ? 6 : t)];
    }
    std::vector<float> rvLine[8], rvAp[4], preBuf[2]; int rvW = 0, rvApW = 0, preMask = 0, preW = 0; double rvLp[8] = {}, rvHp[2] = { 0, 0 }, rvDuckEnv = 0;
    void reverb (double& l, double& r) noexcept
    {
        const auto& t = rvType (p.rvType);
        // pre-delay e taglio dei bassi sull'ingresso
        preBuf[0][(size_t) preW] = (float) l; preBuf[1][(size_t) preW] = (float) r;
        const int pd = (int) clampd (p.rvPre * sr, 0.0, (double) preMask - 1);
        double in[2] = { preBuf[0][(size_t) ((preW - pd) & preMask)], preBuf[1][(size_t) ((preW - pd) & preMask)] };
        preW = (preW + 1) & preMask;
        const double hpK = 1 - std::exp (-kTwoPi * clampd (p.rvLowCut, 20.0, 1000.0) / sr);
        for (int c = 0; c < 2; ++c) { rvHp[c] += hpK * (in[c] - rvHp[c]); in[c] -= rvHp[c]; }
        if (t.diff > 0)   // diffusori: addensano l'attacco (Hall e Plate)
        {
            static const double apMs[4] = { 4.7, 3.6, 12.7, 9.3 };
            for (int a = 0; a < 4; ++a)
            {
                const int c = a & 1, d = (int) (apMs[a] * 0.001 * sr); auto& buf = rvAp[a];
                const double delayed = buf[(size_t) ((rvApW - d) & 2047)], v = in[c] + t.diff * delayed;
                buf[(size_t) (rvApW & 2047)] = (float) v; in[c] = delayed - t.diff * v;
            }
            rvApW = (rvApW + 1) & 2047;
        }
        const double size = 0.5 + p.rvSize, t60 = t.t0 + t.tR * p.rvDecay * p.rvDecay;
        const double lpK = 1 - std::exp (-kTwoPi * (t.lpHz * (0.25 + 1.5 * p.rvTone)) / sr);
        double rd[8];
        for (int k = 0; k < t.lines; ++k)
        {
            const double d = clampd (t.ms[k] * 0.001 * sr * size, 4.0, 16000.0);
            double rp = rvW - d; if (rp < 0) rp += 16384;
            const int i0 = (int) rp; const double fr = rp - i0;
            const double v = rvLine[k][(size_t) (i0 & 16383)] * (1 - fr) + rvLine[k][(size_t) ((i0 + 1) & 16383)] * fr;
            rvLp[k] += lpK * (v - rvLp[k]);
            rd[k] = (0.7 * rvLp[k] + 0.3 * v) * std::exp (-6.9078 * d / (sr * t60));
        }
        double h[8];
        if (t.lines == 4)
        {
            h[0] = 0.5 * (rd[0] + rd[1] + rd[2] + rd[3]); h[1] = 0.5 * (rd[0] - rd[1] + rd[2] - rd[3]); h[2] = 0.5 * (rd[0] + rd[1] - rd[2] - rd[3]); h[3] = 0.5 * (rd[0] - rd[1] - rd[2] + rd[3]);
            const double inj[4] = { in[0], in[1], in[0], -in[1] };
            for (int k = 0; k < 4; ++k) rvLine[k][(size_t) rvW] = (float) clampd (h[k] + 0.35 * inj[k], -4.0, 4.0);
        }
        else
        {
            for (int k = 0; k < 8; ++k) h[k] = rd[k];
            for (int len = 1; len < 8; len <<= 1) for (int i = 0; i < 8; i += len << 1) for (int j = i; j < i + len; ++j) { const double a = h[j], b = h[j + len]; h[j] = a + b; h[j + len] = a - b; }
            for (int k = 0; k < 8; ++k) rvLine[k][(size_t) rvW] = (float) clampd (h[k] * 0.35355339 + 0.3 * in[k & 1] * ((k & 2) ? -1.0 : 1.0), -4.0, 4.0);
        }
        rvW = (rvW + 1) & 16383;
        double oL, oR;
        if (t.lines == 4) { oL = rd[0] + rd[2] * 0.7 - rd[1] * 0.3; oR = rd[1] + rd[3] * 0.7 - rd[2] * 0.3; }
        else { oL = 0.6 * (rd[0] - rd[2] + rd[4] - rd[6]); oR = 0.6 * (rd[1] - rd[3] + rd[5] - rd[7]); }
        // 3.2: taratura misurata, con MIX al massimo la coda parte circa al livello del suono asciutto
        const double g = 3.2 * t.gain * amt (p.rvMix, p.rvLink) * duckGain (rvDuckEnv, std::max (std::abs (l), std::abs (r)), p.rvDuck, p.rvDuckRel, sr);
        l += oL * g; r += oR * g;
    }

    // ---- WIDE: due ritardi corti che ondeggiano; sotto i 180 Hz resta mono
    std::vector<float> wideBuf[2]; int wideW = 0; double widePh = 0; Biquad wideHp[2];
    void wide (double& l, double& r) noexcept
    {
        const double a = amt (p.wdAmt, p.wdLink);
        const double m = wideHp[0].tick (0.5 * (l + r));
        wideBuf[0][(size_t) wideW] = (float) m;
        widePh += (0.1 + 1.4 * p.wdRate) / sr; widePh -= ffloor (widePh);
        auto tap = [this] (double ms) { double rp = wideW - ms * 0.001 * sr; if (rp < 0) rp += 8192; const int i0 = (int) rp; const double fr = rp - i0; return wideBuf[0][(size_t) (i0 & 8191)] * (1 - fr) + wideBuf[0][(size_t) ((i0 + 1) & 8191)] * fr; };
        const double d1 = tap (9.0 + 3.0 * fastSinTurn (widePh)), d2 = tap (12.0 + 3.0 * fastSinTurn (widePh + 0.25));
        wideW = (wideW + 1) & 8191;
        l += a * 0.7 * (d1 - 0.5 * d2); r += a * 0.7 * (d2 - 0.5 * d1);
    }

    // ---- FREEZE: cattura l'ultimo istante e lo tiene sospeso sotto il suono
    std::vector<float> recBuf[2], loopBuf[2]; int recMask = 0, recW = 0, frPos = 0, frLenS = 0; double frGain = 0; bool frWasOn = false;
    void freeze (double& l, double& r) noexcept
    {
        recBuf[0][(size_t) recW] = (float) l; recBuf[1][(size_t) recW] = (float) r; recW = (recW + 1) & recMask;
        if (p.frOn && ! frWasOn)
        {
            frLenS = (int) (clampd (p.frLen, 0.04, 0.5) * sr); const int xf = frLenS / 4, start = recW - frLenS - xf;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < frLenS; ++i)
                {
                    double s = recBuf[c][(size_t) ((start + xf + i) & recMask)];
                    if (i >= frLenS - xf) { const double a = (double) (i - (frLenS - xf)) / xf; s = s * (1 - a) + recBuf[c][(size_t) ((start + i - (frLenS - xf)) & recMask)] * a; }
                    loopBuf[c][(size_t) i] = (float) s;
                }
            frPos = 0;
        }
        frWasOn = p.frOn;
        frGain += ((p.frOn ? 1.0 : 0.0) - frGain) * (1 - std::exp (-1.0 / (0.03 * sr)));
        if (frGain > 1e-4 && frLenS > 0)
        {
            l += loopBuf[0][(size_t) frPos] * frGain * p.frLevel; r += loopBuf[1][(size_t) frPos] * frGain * p.frLevel;
            if (++frPos >= frLenS) frPos = 0;
        }
    }

    // ---- CLIP: clipper finale, da morbido a duro
    void clip (double& l, double& r) noexcept
    {
        const double g = std::pow (10.0, 24.0 * amt (p.clDrive / 24.0, p.clLink) / 20.0), h = p.clHard;
        auto f = [g, h] (double x) { x *= g; const double hard = x > 1 ? 1 : (x < -1 ? -1 : x); return 0.97 * ((1 - h) * fastTanh (x) + h * hard); };
        l = f (l); r = f (r);
    }

    // ---- KICK LOCK: abbassa il suono a ogni quarto e lo fa risalire (per stare sotto il kick senza sidechain)
    Biquad klLp[2];
    void kickLock (double& l, double& r) noexcept
    {
        const double sinceBeat = (beats - ffloor (beats)) * 60.0 / p.bpm;
        const double e2 = sinceBeat < 0.002 ? sinceBeat / 0.002 : std::exp (-(sinceBeat - 0.002) / std::max (0.02, p.klRel));
        const double gLow = 1 - p.klDepth * e2, gHigh = 1 - p.klDepth * e2 * (1 - p.klLows);
        const double lowL = klLp[0].tick (l), lowR = klLp[1].tick (r);
        l = lowL * gLow + (l - lowL) * gHigh; r = lowR * gLow + (r - lowR) * gHigh;
    }
};
} // namespace crucible
