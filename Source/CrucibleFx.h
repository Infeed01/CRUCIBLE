// CRUCIBLE - sezione effetti globale (senza JUCE). Lavora alla frequenza dell'host, dopo le voci.
// SQUASH (multibanda su e giu), SHIFT (frequency shifter), CHOP (gate a 16 scalini), ECHO e REVERB con DUCK,
// WIDE, RESONATOR (risonanze intonate sulla nota) e CLIP. Ordine libero.
// Niente click: le manopole scivolano in pochi millisecondi, accendere, spegnere o cambiare tipo passa per una sfumata.
#pragma once
#include "CrucibleEngine.h"

namespace crucible
{
enum FxId { kFxSquash = 0, kFxShift, kFxChop, kFxEcho, kFxReverb, kFxWide, kFxResonator, kFxClip, kNumFx };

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
    bool rsOn = false; double rsTune = 0, rsDecay = 0.5, rsBright = 0.5, rsMix = 0.4, rsLink = 0; int rsMat = 1; double rsHz = 110;   // rsHz: nota suonata (la passa il plugin)
    bool clOn = false; double clDrive = 6, clHard = 0.3, clLink = 0;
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
        int rn = 1; while (rn < (int) (sr / 25.0) + 8) rn <<= 1;
        for (auto& ch : rsBuf) for (auto& b : ch) b.assign ((size_t) rn, 0.0f);
        rsMask = rn - 1; rsW = 0;
        for (int c = 0; c < 2; ++c) { xl1[c].set (160, sr, false); xl2[c] = xl1[c]; xh1[c].set (160, sr, true); xh2[c] = xh1[c]; ml1[c].set (2500, sr, false); ml2[c] = ml1[c]; mh1[c].set (2500, sr, true); mh2[c] = mh1[c]; wideHp[c].set (180, sr, true); }
        reset();
    }
    void reset()
    {
        for (auto& b : echoBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& l : rvLine) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& l : rvAp) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& b : preBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : wideBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& ch : rsBuf) for (auto& b : ch) std::fill (b.begin(), b.end(), 0.0f);
        for (int c = 0; c < 2; ++c) { xl1[c].reset(); xl2[c].reset(); xh1[c].reset(); xh2[c].reset(); ml1[c].reset(); ml2[c].reset(); mh1[c].reset(); mh2[c].reset(); wideHp[c].reset(); rvHp[c] = 0; ecLp[c] = ecHp[c] = 0; }
        for (auto& e : sqEnv) e = 1e-3;
        sqIn = sqOut = 1e-4; sqMake = 1;
        std::memset (hil, 0, sizeof (hil)); hilDelay[0] = hilDelay[1] = 0; shPhase = 0;
        chopGain = 1; ecDuckEnv = rvDuckEnv = 0; widePh = 0;
        for (auto& d : rvLp) d = 0;
        for (auto& ch : rsLp) for (auto& v : ch) v = 0;
        rsHzS = 0; rsGain = 0; beats = 0; prD = -1; snap = true; moving = false; orderG = 1;
        kFast = 1 - std::exp (-1.0 / (0.003 * sr)); kSlow = 1 - std::exp (-1.0 / (0.04 * sr));
    }
    // il primo giro dopo prepare/reset prende i valori cosi come sono; dopo, quelli continui scivolano (step) e gli altri passano per una sfumata (runFx)
    void setParams (const FxParams& np) noexcept
    {
        tg = np;
        if (snap)
        {
            p = np; snap = false; pingG = np.ecPing ? 1 : 0;
            for (int k = 0; k < kNumFx; ++k) { st[k].want = st[k].active = isOn (np, k); st[k].g = st[k].in = 1; st[k].warm = 0; }
            return;
        }
        // subito: tempo, nota, disegno del CHOP (hanno gia la loro sfumata)
        p.bpm = np.bpm; p.rsHz = np.rsHz; p.rsTune = np.rsTune; p.rvPre = np.rvPre; p.ecBeats = np.ecBeats; p.chBeats = np.chBeats; p.chPattern = np.chPattern; p.ecPing = np.ecPing; p.rsOn = np.rsOn;
        for (int k = 0; k < kNumFx; ++k) st[k].want = isOn (np, k);
        moving = false;
        for (auto m : kSmooth) if (p.*m != tg.*m) moving = true;
        if (p.rvSize != tg.rvSize) moving = true;
    }
    // se l'host suona passa la posizione in battiti dell'inizio del blocco, altrimenti un numero negativo
    void process (float* L, float* R, int n, double hostBeats) noexcept
    {
        if (hostBeats >= 0) beats = hostBeats;
        const double dBeat = p.bpm / 60.0 / sr;
        for (int i = 0; i < n; ++i)
        {
            double l = L[i], r = R[i];
            if (moving) step();
            bool reorder = false; for (int k = 0; k < kNumFx; ++k) reorder = reorder || p.order[k] != tg.order[k];
            for (int k = 0; k < kNumFx; ++k) runFx (p.order[k], l, r);
            if (reorder || orderG < 1)
            {   // ordine cambiato: si sfuma, si cambia a volume zero, si risale
                orderG = clampd (orderG + (reorder ? -1.0 : 1.0) / (0.004 * sr), 0.0, 1.0); const double g = orderG * orderG * (3 - 2 * orderG); l *= g; r *= g;
                if (reorder && orderG <= 0) std::copy (tg.order, tg.order + kNumFx, p.order);
            }
            L[i] = (float) l; R[i] = (float) r;
            beats += dBeat;
        }
    }

private:
    // ---- sfumate
    struct State { bool active = false, want = false; double g = 1, in = 1; int warm = 0; } st[kNumFx];   // g: quanto se ne sente; in: ingresso degli effetti con memoria, che parte da zero
    FxParams tg; bool snap = true, moving = false; double kFast = 0.01, kSlow = 0.001, orderG = 1, pingG = 1, prD = -1;
    static constexpr double FxParams::* kSmooth[] = { &FxParams::heat, &FxParams::sqAmt, &FxParams::sqSpeed, &FxParams::sqBright, &FxParams::sqLink, &FxParams::shHz, &FxParams::shMix, &FxParams::shLink,
        &FxParams::chDepth, &FxParams::chSmooth, &FxParams::chLink, &FxParams::ecFeedback, &FxParams::ecBurn, &FxParams::ecTone, &FxParams::ecMix, &FxParams::ecDuck, &FxParams::ecDuckRel, &FxParams::ecLink,
        &FxParams::rvDecay, &FxParams::rvTone, &FxParams::rvLowCut, &FxParams::rvMix, &FxParams::rvDuck, &FxParams::rvDuckRel, &FxParams::rvLink, &FxParams::wdAmt, &FxParams::wdRate, &FxParams::wdLink,
        &FxParams::rsDecay, &FxParams::rsBright, &FxParams::rsMix, &FxParams::rsLink, &FxParams::clDrive, &FxParams::clHard, &FxParams::clLink };
    void step() noexcept
    {
        moving = false;
        auto go = [this] (double& v, double t, double k) { if (v == t) return; v += (t - v) * k; if (std::abs (t - v) < 1e-6 * (1 + std::abs (t))) v = t; else moving = true; };
        for (auto m : kSmooth) go (p.*m, tg.*m, kFast);
        go (p.rvSize, tg.rvSize, kSlow);   // la grandezza sposta i ritardi: piu lenta
    }
    static bool isOn (const FxParams& q, int k) noexcept
    {
        switch (k) { case kFxSquash: return q.sqOn; case kFxShift: return q.shOn; case kFxChop: return q.chOn; case kFxEcho: return q.ecOn; case kFxReverb: return q.rvOn; case kFxWide: return q.wdOn; case kFxResonator: return q.rsOn; default: return q.clOn; }
    }
    bool typePending (int k) const noexcept { return (k == kFxReverb && p.rvType != tg.rvType) || (k == kFxShift && p.shSpread != tg.shSpread) || (k == kFxResonator && p.rsMat != tg.rsMat); }
    // prima di riaccendere (o cambiare tipo): memoria pulita, cosi non torna fuori la coda di prima, e il tipo nuovo
    void wake (int k) noexcept
    {
        auto zero = [] (std::vector<float>& b) { std::fill (b.begin(), b.end(), 0.0f); };
        double warm = 0;
        switch (k)
        {
            case kFxSquash: for (int c = 0; c < 2; ++c) { xl1[c].reset(); xl2[c].reset(); xh1[c].reset(); xh2[c].reset(); ml1[c].reset(); ml2[c].reset(); mh1[c].reset(); mh2[c].reset(); }
                            for (auto& e : sqEnv) e = 1e-3; sqIn = sqOut = 1e-4; sqMake = 1; warm = 0.03; break;
            case kFxShift:  std::memset (hil, 0, sizeof (hil)); hilDelay[0] = hilDelay[1] = 0; p.shSpread = tg.shSpread; warm = 0.005; break;
            case kFxChop:   chopGain = 1; break;
            case kFxEcho:   zero (echoBuf[0]); zero (echoBuf[1]); for (int c = 0; c < 2; ++c) ecLp[c] = ecHp[c] = 0; ecDuckEnv = 0; break;
            case kFxReverb: for (auto& b : rvLine) zero (b); for (auto& b : rvAp) zero (b); for (auto& b : preBuf) zero (b); for (auto& d : rvLp) d = 0; rvHp[0] = rvHp[1] = 0; rvDuckEnv = 0; p.rvType = tg.rvType; break;
            case kFxWide:   zero (wideBuf[0]); wideHp[0].reset(); warm = 0.02; break;
            case kFxResonator: for (auto& ch : rsBuf) for (auto& b : ch) zero (b); for (auto& ch : rsLp) for (auto& v : ch) v = 0; rsHzS = 0; rsGain = 0; p.rsMat = tg.rsMat; warm = 0.04; break;
            default: break;
        }
        st[k].warm = (int) (warm * sr); st[k].in = 0;
    }
    void runFx (int k, double& l, double& r) noexcept
    {
        auto& s = st[k];
        if (! s.active) { if (! s.want) return; wake (k); s.active = true; s.g = 0; }
        const double x = l, y = r; const bool fadeIn = s.in < 1 && (k == kFxEcho || k == kFxReverb || k == kFxWide || k == kFxResonator);
        double a = 1; if (fadeIn) { s.in = std::min (1.0, s.in + 1.0 / (0.01 * sr)); a = s.in * s.in * (3 - 2 * s.in); l *= a; r *= a; }
        switch (k)
        {
            case kFxSquash: squash (l, r); break;
            case kFxShift:  shift (l, r); break;
            case kFxChop:   chop (l, r); break;
            case kFxEcho:   echo (l, r); break;
            case kFxReverb: reverb (l, r); break;
            case kFxWide:   wide (l, r); break;
            case kFxResonator: resonator (l, r); break;
            default:        clip (l, r); break;
        }
        if (fadeIn) { l += x * (1 - a); r += y * (1 - a); }
        const bool pend = typePending (k), up = s.want && ! pend;
        if (up && s.g >= 1) return;
        if (s.warm > 0 && up) --s.warm; else s.g = clampd (s.g + (up ? 1.0 : -1.0) / (0.008 * sr), 0.0, 1.0);
        const double g = s.g * s.g * (3 - 2 * s.g);
        l = x + g * (l - x); r = y + g * (r - y);
        if (! up && s.g <= 0) { if (s.want) wake (k); else s.active = false; }
    }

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
        if (const double t = p.ecPing ? 1.0 : 0.0; pingG != t) pingG = t > pingG ? std::min (1.0, pingG + 1.0 / (0.008 * sr)) : std::max (0.0, pingG - 1.0 / (0.008 * sr));
        const double pp[2] = { 0.5 * (l + r) + fb[1], fb[0] }, st2[2] = { l + fb[0], r + fb[1] };
        for (int c = 0; c < 2; ++c) echoBuf[c][(size_t) echoW] = (float) (pingG >= 1 ? pp[c] : pingG <= 0 ? st2[c] : st2[c] + pingG * (pp[c] - st2[c]));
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
        const double pdT = std::floor (clampd (p.rvPre * sr, 0.0, (double) preMask - 2));
        if (prD < 0) prD = pdT; else if (prD != pdT) { prD += (pdT - prD) * kSlow; if (std::abs (pdT - prD) < 1e-3) prD = pdT; }
        const int pd = (int) prD; const double pf = prD - pd;
        double in[2];
        for (int c = 0; c < 2; ++c) { in[c] = preBuf[c][(size_t) ((preW - pd) & preMask)]; if (pf > 0) in[c] += pf * (preBuf[c][(size_t) ((preW - pd - 1) & preMask)] - in[c]); }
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

    // ---- RESONATOR: 4 risonatori a pettine per canale accordati sulla nota suonata; il materiale sceglie i rapporti
    //      (armonico, metallo, campana, tubo), DECAY la coda, BRIGHT lo smorzamento, MIX quanto se ne sente
    std::vector<float> rsBuf[2][4]; int rsMask = 0, rsW = 0; double rsLp[2][4] = {}, rsHzS = 0, rsGain = 0;
    void resonator (double& l, double& r) noexcept
    {
        rsGain += ((p.rsOn ? 1.0 : 0.0) - rsGain) * (1 - std::exp (-1.0 / (0.02 * sr)));
        if (rsGain < 1e-5 && ! p.rsOn) return;
        static const double R[4][4] = { { 1, 2, 3, 4 }, { 1, 2.32, 4.25, 6.63 }, { 1, 2.76, 5.40, 8.93 }, { 1, 3, 5, 7 } };
        static const double G[4] = { 1.0, 0.7, 0.5, 0.35 };
        const double target = clampd (p.rsHz * std::pow (2.0, p.rsTune / 12.0), 25.0, 4000.0);
        if (rsHzS <= 0) rsHzS = target;
        rsHzS += (target - rsHzS) * (1 - std::exp (-1.0 / (0.01 * sr)));          // cambio di nota senza scatti
        const int m = std::max (0, std::min (3, p.rsMat));
        const double tail = 0.05 + 2.5 * p.rsDecay * p.rsDecay, damp = 0.12 + 0.85 * p.rsBright;
        const double mix = amt (p.rsMix, p.rsLink) * rsGain;
        double x[2] = { l, r }, wet[2] = { 0, 0 };
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k)
            {
                const double fr = rsHzS * R[m][k] * (c ? 1.004 : 1.0);
                if (fr > sr * 0.3) continue;
                const double d = std::min ((double) rsMask - 2, sr / fr), fb = std::pow (0.001, 1.0 / (fr * tail));
                double rp = rsW - d; if (rp < 0) rp += rsMask + 1;
                const int i0 = (int) rp; const double f = rp - i0;
                const double y = rsBuf[c][k][(size_t) (i0 & rsMask)] * (1 - f) + rsBuf[c][k][(size_t) ((i0 + 1) & rsMask)] * f;
                rsLp[c][k] += (y - rsLp[c][k]) * damp;
                rsBuf[c][k][(size_t) rsW] = (float) (x[c] * (1 - fb) * 2.5 + rsLp[c][k] * fb);
                wet[c] += G[k] * y;
            }
        rsW = (rsW + 1) & rsMask;
        static const double MG[4] = { 0.7, 1.0, 1.0, 1.0 };                   // volume pareggiato tra materiali, code lunghe scure e corte chiare
        const double lev = 0.5 * MG[m] / std::max (0.3, 1.0 - 0.9 * p.rsDecay * p.rsDecay * (1.0 - p.rsBright));
        for (int c = 0; c < 2; ++c) wet[c] = fastTanh (wet[c] * lev * 1.2) / 1.2;
        l = (1 - mix) * l + mix * wet[0]; r = (1 - mix) * r + mix * wet[1];
    }

    // ---- CLIP: clipper finale, da morbido a duro
    void clip (double& l, double& r) noexcept
    {
        const double g = std::pow (10.0, 24.0 * amt (p.clDrive / 24.0, p.clLink) / 20.0), h = p.clHard;
        auto f = [g, h] (double x) { x *= g; const double hard = x > 1 ? 1 : (x < -1 ? -1 : x); return 0.97 * ((1 - h) * fastTanh (x) + h * hard); };
        l = f (l); r = f (r);
    }

    public:
    // ---- protezione in uscita: fino a +6 dB non tocca niente, sopra piega e non supera mai +12 dB; un valore non valido diventa silenzio
    static float safety (float x) noexcept
    {
        if (! std::isfinite (x)) return 0.0f;
        const float a = std::abs (x);
        if (a <= 2.0f) return x;
        const float y = 2.0f + 2.0f * (float) std::tanh ((a - 2.0f) * 0.5f);
        return x < 0 ? -y : y;
    }
};
} // namespace crucible
