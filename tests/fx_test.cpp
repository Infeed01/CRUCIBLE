// Test automatici della sezione effetti di CRUCIBLE (senza JUCE). Esce con 0 se tutto passa.
#include "../Source/CrucibleFx.h"
#include <chrono>
#include <cstdio>
using namespace crucible;
static int fails = 0;
static void check (bool ok, const char* what) { printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }
static double rms (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += v[i] * v[i]; return std::sqrt (s / (double) (b - a)); }
static double tone (const std::vector<float>& v, size_t a, size_t b, double hz, double sr) { double re = 0, im = 0; for (size_t i = a; i < b; ++i) { re += v[i] * std::cos (kTwoPi * hz * i / sr); im += v[i] * std::sin (kTwoPi * hz * i / sr); } return 2 * std::hypot (re, im) / (double) (b - a); }
struct Sig { std::vector<float> L, R; };
static Sig burst (int n, int on, double hz = 440.0) { Sig s; s.L.resize ((size_t) n); s.R.resize ((size_t) n); for (int i = 0; i < n; ++i) s.L[(size_t) i] = s.R[(size_t) i] = i < on ? (float) (0.5 * std::sin (kTwoPi * hz * i / 48000.0)) : 0.0f; return s; }
static void run (Fx& fx, Sig& s, double beat0 = -1) { for (size_t pos = 0; pos < s.L.size(); pos += 256) { const int n = (int) std::min<size_t> (256, s.L.size() - pos); fx.process (s.L.data() + pos, s.R.data() + pos, n, beat0 < 0 ? -1 : beat0 + pos / 48000.0 * 2.0); } }

int main()
{
    const double sr = 48000;
    { Fx fx; fx.prepare (sr); FxParams p; fx.setParams (p); auto s = burst (48000, 48000); auto ref = s; run (fx, s);
      double d = 0; for (size_t i = 0; i < s.L.size(); ++i) d = std::max (d, (double) std::abs (s.L[i] - ref.L[i])); check (d == 0.0, "tutto spento: il suono passa identico"); }
    { Fx fx; fx.prepare (sr); FxParams p; p.shOn = true; p.shHz = 200; p.shMix = 1; fx.setParams (p); auto s = burst (48000, 48000, 1000.0); run (fx, s);
      const double up = tone (s.L, 24000, 48000, 1200, sr), orig = tone (s.L, 24000, 48000, 1000, sr), down = tone (s.L, 24000, 48000, 800, sr);
      printf ("     SHIFT +200 Hz su 1000 Hz: 1200 Hz %.3f, 1000 Hz %.4f, 800 Hz %.4f\n", up, orig, down);
      check (up > 0.4 && orig < 0.02 && down < 0.02, "SHIFT sposta la frequenza senza residui"); }
    { Fx fx; fx.prepare (sr); FxParams p; p.bpm = 120; p.chOn = true; p.chPattern = 0x5555; p.chDepth = 1; p.chSmooth = 0; p.chBeats = 0.25; fx.setParams (p); auto s = burst (48000, 48000); run (fx, s, 0.0);
      const double open = rms (s.L, 1000, 5000), shut = rms (s.L, 7000, 11000);   // scalino 0 aperto, scalino 1 chiuso (6000 campioni l'uno)
      printf ("     CHOP: scalino aperto %.3f, chiuso %.5f\n", open, shut); check (open > 0.3 && shut < 0.005, "CHOP apre e chiude a tempo"); }
    { Fx fx; fx.prepare (sr); FxParams p; p.bpm = 120; p.ecOn = true; p.ecBeats = 0.5; p.ecMix = 1; p.ecFeedback = 0.5; p.ecPing = false; fx.setParams (p); auto s = burst (96000, 2400); run (fx, s);
      const double first = rms (s.L, 12000, 14400), second = rms (s.L, 24000, 26400), gap = rms (s.L, 6000, 9000);
      printf ("     ECHO 1/8 a 120: prima ripetizione %.3f, seconda %.3f, tra le due %.4f\n", first, second, gap); check (first > 0.1 && second > 0.03 && second < first && gap < 0.01, "ECHO ripete a tempo e cala"); }
    for (int type = 0; type < 7; ++type)
    { Fx fx; fx.prepare (sr); FxParams p; p.rvOn = true; p.rvType = type; p.rvMix = 1; p.rvDecay = 0.5; p.rvPre = 0; fx.setParams (p); auto s = burst (48000 * 12, 4800); run (fx, s);
      const double early = rms (s.L, 9600, 19200), late = rms (s.L, 48000 * 11, 48000 * 12); bool fin = true; for (auto x : s.L) if (! std::isfinite (x)) fin = false;
      printf ("     REVERB tipo %d: coda subito %.4f, dopo 11 s %.6f\n", type, early, late); check (fin && early > 0.002 && late < early * 0.05, "REVERB: la coda c'e e si spegne"); }
    { FxParams p; p.rvOn = true; p.rvType = 5; p.rvMix = 1; p.rvPre = 0; Fx a; a.prepare (sr); a.setParams (p); p.rvDuck = 1; Fx b; b.prepare (sr); b.setParams (p);
      auto s1 = burst (72000, 48000), s2 = s1, dry = s1; run (a, s1); run (b, s2);
      for (size_t i = 0; i < s1.L.size(); ++i) { s1.L[i] -= dry.L[i]; s2.L[i] -= dry.L[i]; }
      const double w1 = rms (s1.L, 24000, 47000), w2 = rms (s2.L, 24000, 47000), t1 = rms (s1.L, 60000, 72000), t2 = rms (s2.L, 60000, 72000);
      printf ("     DUCK: coda mentre la nota suona %.4f -> %.4f, dopo la nota %.4f -> %.4f\n", w1, w2, t1, t2); check (w2 < w1 * 0.3 && t2 > t1 * 0.5, "DUCK: coda bassa durante la nota, risale dopo"); }
    { Fx fx; fx.prepare (sr); FxParams p; p.sqOn = true; p.sqAmt = 1; fx.setParams (p);
      Sig s = burst (96000, 96000); for (size_t i = 48000; i < 96000; ++i) { s.L[i] *= 0.05f; s.R[i] *= 0.05f; } run (fx, s);
      const double loud = rms (s.L, 30000, 47000), quiet = rms (s.L, 80000, 95000); printf ("     SQUASH: parte forte %.3f, parte piano (-26 dB in ingresso) %.3f\n", loud, quiet); check (quiet > loud * 0.12, "SQUASH tira su le parti piano"); }
    { // RESONATOR: un rumore breve deve diventare un suono intonato sulla nota (picchi sui multipli di 220 Hz) con una coda che si spegne
      Fx fx; fx.prepare (sr); FxParams p; p.rsOn = true; p.rsMat = 0; p.rsHz = 220; p.rsDecay = 0.8; p.rsBright = 0.8; p.rsMix = 1; fx.setParams (p);
      Sig a; a.L.assign (144000, 0.0f); uint32_t s = 7; for (int i = 0; i < 2400; ++i) { s = s * 1664525u + 1013904223u; a.L[(size_t) i] = ((s >> 8) / 16777216.0f - 0.5f); } a.R = a.L; run (fx, a);
      double best = 0; int bestF = 0; for (int f = 100; f <= 1000; f += 2) { double re = 0, im = 0; for (int i = 4800; i < 28800; ++i) { re += a.L[(size_t) i] * std::cos (6.283185307 * f * i / sr); im += a.L[(size_t) i] * std::sin (6.283185307 * f * i / sr); } const double m = re * re + im * im; if (m > best) { best = m; bestF = f; } }
      double pk = 0; for (auto v : a.L) pk = std::max (pk, (double) std::abs (v));
      const double t1 = rms (a.L, 24000, 36000), t2 = rms (a.L, 96000, 108000), harm = std::abs (bestF / 220.0 - std::round (bestF / 220.0));
      printf ("     RESONATOR: picco a %d Hz (multiplo di 220), coda a 0.5 s %.4f, a 2 s %.4f, picco %.2f\n", bestF, t1, t2, pk);
      check (harm < 0.03 && t1 > 2e-4 && t2 < t1 * 0.1 && pk < 1.5, "RESONATOR intonato sulla nota, con coda che si spegne, sotto controllo"); }
    { // tutto acceso insieme, parametri estremi: niente valori non validi
      Fx fx; fx.prepare (sr); FxParams p; p.sqOn = p.shOn = p.chOn = p.ecOn = p.rvOn = p.wdOn = p.clOn = true; p.rsOn = true; p.ecFeedback = 0.95; p.ecBurn = 1; p.rvDecay = 1; p.rvSize = 1; p.clDrive = 24; p.heat = 1; p.sqLink = p.ecLink = p.rvLink = 1;
      fx.setParams (p); auto s = burst (48000 * 6, 48000 * 6, 80.0); run (fx, s, 0.0); bool fin = true; double pk = 0; for (auto x : s.L) { if (! std::isfinite (x)) fin = false; pk = std::max (pk, (double) std::abs (x)); }
      printf ("     tutto acceso al massimo: picco %.2f\n", pk); check (fin && pk <= 1.0, "catena completa stabile e chiusa dal CLIP"); }
    { Fx fx; fx.prepare (sr); FxParams p; p.sqOn = p.shOn = p.chOn = p.ecOn = p.rvOn = p.wdOn = p.clOn = true; fx.setParams (p); Sig s = burst (48000 * 4, 48000 * 4);
      const auto t0 = std::chrono::steady_clock::now(); run (fx, s, 0.0); const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
      printf ("     CPU effetti tutti accesi: %.1f%% di un core\n", secs / 4.0 * 100); }
    { // accendere, spegnere, cambiare tipo o ordine mentre suona: niente scatti (derivata terza su un seno a 110 Hz)
      double worst = 0; int bad = -1;
      for (int k = 0; k < kNumFx + 4; ++k)
      {
          Fx fx; fx.prepare (sr); FxParams p; p.bpm = 120; p.ecBeats = 0.5; if (k > kNumFx) p.rvOn = p.shOn = p.rsOn = p.ecOn = true; fx.setParams (p); Sig s = burst (144000, 144000, 110.0);
          auto on = [&] (bool v) { switch (k) { case 0: p.sqOn = v; break; case 1: p.shOn = v; break; case 2: p.chOn = v; p.chPattern = 0xFFFF; break; case 3: p.ecOn = v; break; case 4: p.rvOn = v; break; case 5: p.wdOn = v; break; case 6: p.rsOn = v; break; case 7: p.clOn = v; break;
                                             case 8: p.order[0] = v ? 7 : 0; p.order[7] = v ? 0 : 7; break; case 9: p.rvType = v ? 1 : 5; break; case 10: p.shSpread = v; break; default: p.rvSize = v ? 1 : 0.5; p.rvPre = v ? 0.1 : 0.02; p.rvMix = v ? 0.8 : 0.3; p.ecPing = ! v; break; } };
          for (size_t pos = 0; pos < s.L.size(); pos += 256) { if (pos == 48128) on (true); if (pos == 96000) on (false); fx.setParams (p); fx.process (s.L.data() + pos, s.R.data() + pos, (int) std::min<size_t> (256, s.L.size() - pos), pos / 24000.0); }
          double m = 0; for (size_t i = 47000; i < s.L.size(); ++i) for (auto* c : { &s.L, &s.R }) m = std::max (m, (double) std::abs ((*c)[i] - 3 * (*c)[i - 1] + 3 * (*c)[i - 2] - (*c)[i - 3]) / 4);
          if (m > worst) { worst = m; bad = k; }
      }
      printf ("     scatto peggiore %.5f (caso %d)\n", worst, bad); check (worst < 3e-3, "effetti accesi, spenti, cambiati mentre suona: niente click"); }
    printf (fails == 0 ? "TUTTI I TEST PASSATI\n" : "TEST FALLITI: %d\n", fails);
    return fails == 0 ? 0 : 1;
}
