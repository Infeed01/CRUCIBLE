// SEED: ascolto automatico dei suoni generati (senza JUCE, cosi si prova da solo).
// Misura un suono reso offline, gli da un voto secondo la categoria e secondo i gusti imparati.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace seed
{
enum Category { kScreech = 0, kLead, kBass, kPad, kPluck, kFx, kDrums, kSequence, kNumCategories };

struct Features { bool valid = false; double rms = 0, crest = 0, flatness = 0, centroid = 0, low = 0, high = 0, mov = 0; };   // mov: quanto cambia il volume da un pezzetto all'altro (sequenze)

inline void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -6.283185307179586 / (double) len; const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len) { std::complex<double> w (1, 0); for (size_t k = 0; k < len / 2; ++k) { const auto u = a[i + k], v = a[i + k + len / 2] * w; a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl; } }
    }
}

inline Features analyze (const float* x, int n, double sr)
{
    Features f; double sum = 0, pk = 0;
    for (int i = 0; i < n; ++i) { if (! std::isfinite (x[i])) return f; sum += (double) x[i] * x[i]; pk = std::max (pk, (double) std::abs (x[i])); }
    f.rms = std::sqrt (sum / std::max (1, n)); if (f.rms < 1e-4) return f;
    f.crest = pk / f.rms;
    {   // movimento: variazione del volume su finestre di 25 ms (una sequenza a sedicesimi cambia molto, una nota tenuta poco)
        const int W = (int) (0.025 * sr); std::vector<double> e;
        for (int s0 = 0; s0 + W <= n; s0 += W) { double a = 0; for (int i = 0; i < W; ++i) a += (double) x[s0 + i] * x[s0 + i]; e.push_back (std::sqrt (a / W)); }
        double m = 0, d = 0; for (double v : e) m += v; m /= std::max<size_t> (1, e.size()); for (double v : e) d += (v - m) * (v - m);
        f.mov = m > 0 ? std::sqrt (d / std::max<size_t> (1, e.size())) / m : 0;
    }
    const int N = 2048; std::vector<double> flats, cents; double eLow = 0, eHigh = 0, eAll = 0;
    std::vector<std::complex<double>> buf ((size_t) N);
    for (int start = 0; start + N <= n; start += N / 2)
    {
        double fe = 0;
        for (int i = 0; i < N; ++i) { const double w = 0.5 - 0.5 * std::cos (6.283185307179586 * i / (N - 1)); buf[(size_t) i] = w * x[start + i]; fe += (double) x[start + i] * x[start + i]; }
        if (std::sqrt (fe / N) < 0.05 * f.rms) continue;   // salta i silenzi
        fft (buf);
        // "rumorosita" misurata su 30 bande logaritmiche tra 100 Hz e 12 kHz (robusta rispetto al fondo)
        double band[30] = {}, lin = 0, cw = 0;
        for (int k = 2; k < N / 2; ++k)
        {
            const double p = std::norm (buf[(size_t) k]), hz = k * sr / N;
            lin += p; cw += hz * p; eAll += p; if (hz < 120) eLow += p; if (hz > 8000) eHigh += p;
            if (hz >= 100 && hz < 12000) band[std::min (29, (int) (30.0 * std::log (hz / 100.0) / std::log (120.0)))] += p;
        }
        double logSum = 0, bsum = 0;
        for (double b : band) { logSum += std::log (b + 1e-9 * lin); bsum += b; }
        flats.push_back (std::exp (logSum / 30.0) / (bsum / 30.0 + 1e-30)); cents.push_back (cw / (lin + 1e-30));
    }
    if (flats.empty()) return f;
    auto median = [] (std::vector<double> v) { std::nth_element (v.begin(), v.begin() + (long) (v.size() / 2), v.end()); return v[v.size() / 2]; };
    f.flatness = median (flats); f.centroid = median (cents); f.low = eLow / eAll; f.high = eHigh / eAll; f.valid = true;
    return f;
}

// voto secondo la categoria: 0 = dentro tutti gli intervalli, negativo = fuori
inline double ruleScore (const Features& f, int cat)
{
    if (! f.valid) return -99.0;
    double s = 0;
    auto band = [&s] (double v, double lo, double hi, double w) { if (v < lo) s -= w * (lo - v) / std::max (lo, 1e-9); else if (v > hi) s -= w * (v - hi) / hi; };
    // la rumorosita e il centroide si giudicano in scala logaritmica: penalita per ogni decade / ottava fuori intervallo
    auto noisy = [&s, &f] (double lo, double hi, double w) { const double v = std::log10 (f.flatness + 1e-6); if (v < std::log10 (lo)) s -= w * (std::log10 (lo) - v); else if (v > std::log10 (hi)) s -= w * (v - std::log10 (hi)); };
    auto bright = [&s, &f] (double lo, double hi, double w) { const double v = std::log2 (f.centroid + 1.0); if (v < std::log2 (lo)) s -= w * (std::log2 (lo) - v); else if (v > std::log2 (hi)) s -= w * (v - std::log2 (hi)); };
    switch (cat)   // intervalli tarati sui suoni approvati (screech EMO, lead 55 e 56, basso rolling, pluck pulito)
    {
        case kScreech: noisy (0.003, 0.06, 3); bright (500, 6000, 2); band (f.low, 0.0, 0.3, 2); band (f.high, 0.0, 0.15, 2); break;
        case kLead:    noisy (0.001, 0.04, 3); bright (350, 4000, 2); band (f.low, 0.0, 0.3, 2); band (f.high, 0.0, 0.08, 2); break;
        case kBass:    noisy (0.0005, 0.02, 3); bright (50, 600, 2); band (f.low, 0.2, 0.95, 3); band (f.high, 0.0, 0.02, 2); break;
        case kPad:     noisy (0.00001, 0.01, 3); bright (200, 2500, 2); band (f.high, 0.0, 0.03, 2); break;
        case kPluck:   noisy (0.000001, 0.005, 3); bright (300, 4000, 2); band (f.high, 0.0, 0.04, 2); break;
        case kDrums:   band (f.crest, 3.5, 60.0, 2); band (f.rms, 0.01, 0.3, 2); break;   // colpo: picco alto rispetto alla media
        case kSequence: noisy (0.0005, 0.06, 2); bright (180, 5000, 1); band (f.mov, 0.3, 3.0, 3); band (f.rms, 0.02, 0.35, 2); break;
        default: break;
    }
    return s;
}

// gusti: quanto il candidato assomiglia ai suoni tenuti, meno quanto assomiglia a quelli scartati
inline double tasteScore (const std::vector<float>& v, const std::vector<std::vector<float>>& likes, const std::vector<std::vector<float>>& dislikes)
{
    auto near = [&v] (const std::vector<std::vector<float>>& set)
    {
        if (set.empty()) return 0.0;
        double acc = 0;
        for (auto& o : set) { if (o.size() != v.size()) continue; double d = 0; for (size_t i = 0; i < v.size(); ++i) d += ((double) v[i] - o[i]) * ((double) v[i] - o[i]); acc += std::exp (-(d / (double) v.size()) / 0.03); }
        return acc / (double) set.size();
    };
    if (likes.size() + dislikes.size() < 5) return 0.0;   // troppo pochi giudizi per fidarsi
    return 1.5 * (near (likes) - near (dislikes));
}
} // namespace seed
