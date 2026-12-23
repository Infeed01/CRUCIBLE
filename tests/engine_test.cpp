// Test automatici del motore di CRUCIBLE (senza JUCE). Esce con 0 se tutto passa.
#include "../Source/CrucibleEngine.h"
#include <chrono>
#include <cstdio>
using namespace crucible;

static int fails = 0;
static void check (bool ok, const char* what) { printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }

struct Out { std::vector<float> L, R; };
static Out play (Engine& e, int note, double holdSecs, double totalSecs, double sr = 48000.0)
{
    const int N = (int) (totalSecs * sr), H = (int) (holdSecs * sr); Out o; o.L.resize ((size_t) N); o.R.resize ((size_t) N);
    e.noteOn (note, 1.0); int pos = 0; bool off = false;
    while (pos < N)
    {
        if (! off && pos >= H) { e.noteOff (note); off = true; }
        const int n = std::min (128, N - pos); e.render (o.L.data() + pos, o.R.data() + pos, n); pos += n;
    }
    return o;
}
static double rms (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += v[i] * v[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
static double peak (const std::vector<float>& v) { double p = 0; for (auto x : v) p = std::max (p, (double) std::abs (x)); return p; }
static bool finite (const std::vector<float>& v) { for (auto x : v) if (! std::isfinite (x)) return false; return true; }

int main()
{
    // 1. intonazione: seno puro, La 440
    {
        Params p; p.fmBA = 0; p.fbA = 0; p.forgeSend = 0; p.forgeLevel = 0; p.forgeToA = 0; p.drive = 0; p.heat = 0; p.drift = 0; p.levelA = 1; p.sus = 1;
        Engine e; e.setParams (p); e.prepare (48000.0);
        auto o = play (e, 69, 1.0, 1.0);
        int zc = 0; for (size_t i = 24001; i < 48000; ++i) if (o.L[i - 1] < 0 && o.L[i] >= 0) ++zc;
        printf ("     passaggi per lo zero in 0.5 s: %d (atteso 220)\n", zc);
        check (std::abs (zc - 220) <= 1, "intonazione del La 440");
        // purezza: le armoniche di un seno pulito devono stare sotto -70 dB
        double re1 = 0, im1 = 0, re3 = 0, im3 = 0;
        for (size_t i = 24000; i < 48000; ++i) { const double t = i / 48000.0; re1 += o.L[i] * std::cos (kTwoPi * 440 * t); im1 += o.L[i] * std::sin (kTwoPi * 440 * t); re3 += o.L[i] * std::cos (kTwoPi * 1320 * t); im3 += o.L[i] * std::sin (kTwoPi * 1320 * t); }
        const double h3 = 20 * std::log10 (std::hypot (re3, im3) / std::hypot (re1, im1) + 1e-12);
        printf ("     terza armonica del seno pulito: %.1f dB\n", h3);
        check (h3 < -70, "seno pulito con HEAT a zero");
    }
    // 2. volume stabile lungo HEAT
    {
        double lo = 1e9, hi = -1e9;
        for (double h = 0; h <= 1.0001; h += 0.125)
        {
            Params p; p.heat = h; p.drift = 0; p.sus = 1;
            Engine e; e.setParams (p); e.prepare (48000.0);
            auto o = play (e, 57, 0.8, 0.8); const double d = 20 * std::log10 (rms (o.L, 9600, 38400) + 1e-12);
            lo = std::min (lo, d); hi = std::max (hi, d);
        }
        printf ("     livello lungo HEAT: da %.1f a %.1f dB\n", lo, hi);
        check (hi - lo < 9.0, "volume stabile muovendo HEAT");
    }
    // 3. la voce si spegne davvero dopo il rilascio
    {
        Params p; p.rel = 0.05; Engine e; e.setParams (p); e.prepare (48000.0);
        auto o = play (e, 60, 0.2, 1.0);
        check (rms (o.L, 40000, 48000) < 1e-6, "silenzio dopo il rilascio");
        check (e.activeVoices() == 0, "nessuna voce rimasta accesa");
    }
    // 4. fuzz: 300 patch casuali, ogni filtro e distorsione, accordi a 8 voci
    {
        Rng r; r.s = 12345; bool allFinite = true; double worst = 0; int silent = 0;
        auto u = [&r] (double a, double b) { return a + (b - a) * (r.next() * 0.5 + 0.5); };
        for (int k = 0; k < 300; ++k)
        {
            Params p; p.waveA = (int) u (0, 2.99); p.waveB = (int) u (0, 2.99); p.ratioA = u (0.25, 8); p.ratioB = u (0.25, 16); p.levelB = u (0, 1); p.xA = u (0, 1); p.yA = u (0, 1); p.xB = u (0, 1); p.yB = u (0, 1);
            p.fmBA = u (0, 6); p.fbA = u (0, 1.5); p.amtC = u (0, 3); p.amtD = u (0, 3); p.ratioC = u (0.25, 16); p.ratioD = u (0.25, 16); p.fmDecay = u (0, 1);
            p.forgeType = k % kNumDistTypes; p.forgeSend = u (0, 1); p.forgeDrive = u (0, 5); p.forgeFeedback = u (0, 1); p.forgeToA = u (0, 1.5); p.forgeLevel = u (0, 1); p.forgeParam = u (0, 1);
            p.fA.type = k % kNumFiltTypes; p.fA.pos = (k / 3) % 3; p.fA.cutoff = u (20, 18000); p.fA.res = u (0, 0.97); p.fA.drive = u (1, 4); p.fA.env = u (0, 6); p.fA.fm = u (0, 4); p.fA.mix = u (0, 1);
            p.fB.type = (k / 2) % kNumFiltTypes; p.fB.pos = (k / 5) % 3; p.fB.cutoff = u (20, 18000); p.fB.res = u (0, 0.97); p.fB.drive = u (1, 4); p.fB.fm = u (0, 4); p.routing = k % 2;
            p.driveType = (k / 4) % kNumDistTypes; p.drive = u (0, 5); p.driveMix = u (0, 1); p.driveParam = u (0, 1); p.core = u (0, 1);
            for (int m = 0; m < 3; ++m)
            {
                auto& mo = p.motion[m]; mo.kind = (k + m) % 3; mo.dest = (k * 7 + m * 5) % kNumDests; mo.depth = u (-1, 1); mo.beats = u (0.05, 4); mo.variation = u (0, 1);
                mo.shape = u (0, 1); mo.accel = u (0, 4); mo.retrig = (k + m) % 2 == 0; mo.loop = k % 3 != 0; mo.nSteps = 1 + (k + m) % 16;
                for (auto& sv : mo.steps) sv = u (-1, 1); for (auto& sv : mo.slide) sv = u (0, 1); for (auto& sv : mo.pts) sv = u (-1, 1);
            }
            p.horde = u (0, 1);
            p.heat = u (0, 1); p.temper = u (0, 1); p.unison = 1 + k % kMaxUnison; p.bite = u (0, 1); p.sub = u (0, 1); p.att = u (0.001, 0.05); p.rel = u (0.01, 0.2);
            Engine e; e.setParams (p); e.prepare (k % 7 == 0 ? 96000.0 : (k % 5 == 0 ? 44100.0 : 48000.0));
            const int N = 9600; std::vector<float> L ((size_t) N), R ((size_t) N);
            for (int n = 0; n < 8; ++n) e.noteOn (30 + n * 9, 1.0);
            e.render (L.data(), R.data(), N / 2); e.allNotesOff(); e.render (L.data() + N / 2, R.data() + N / 2, N / 2);
            if (! finite (L) || ! finite (R)) allFinite = false;
            worst = std::max (worst, std::max (peak (L), peak (R))); if (peak (L) < 1e-5) ++silent;
        }
        printf ("     picco massimo su 300 patch a 8 voci: %.2f, patch mute: %d\n", worst, silent);
        check (allFinite, "nessun valore non valido (NaN/inf) su 300 patch casuali");
        check (worst < 24.0, "livello sotto controllo anche nei casi estremi");
    }
    // 4b. MOTION: una picchiata di un'ottava sul pitch deve dimezzare la frequenza
    {
        Params p; p.fmBA = 0; p.fbA = 0; p.forgeSend = 0; p.forgeLevel = 0; p.forgeToA = 0; p.drive = 0; p.heat = 0; p.drift = 0; p.levelA = 1; p.sus = 1;
        auto& mo = p.motion[0]; mo.kind = kMotionCurve; mo.dest = kDestPitch; mo.depth = 0.5; mo.beats = 1.0; mo.loop = false; for (int k = 0; k < 8; ++k) mo.pts[k] = -(k / 7.0);
        Engine e; e.setParams (p); e.prepare (48000.0); e.setTempo (120.0);
        auto o = play (e, 69, 1.5, 1.5);
        int zc = 0; for (size_t i = 48001; i < 72000; ++i) if (o.L[i - 1] < 0 && o.L[i] >= 0) ++zc;
        printf ("     dopo la picchiata: %d cicli in 0.5 s (atteso 110)\n", zc);
        check (std::abs (zc - 110) <= 1, "MOTION muove il pitch della quantita giusta");
    }
    // 4c. MPE: il bend di una nota non deve spostare le altre
    {
        Params p; p.fmBA = 0; p.fbA = 0; p.forgeSend = 0; p.forgeLevel = 0; p.forgeToA = 0; p.drive = 0; p.heat = 0; p.drift = 0; p.levelA = 1; p.sus = 1; p.pressDest = kDestOff;
        Engine e; e.setParams (p); e.prepare (48000.0);
        e.noteOn (69, 1.0, 2); e.setPitchBend (0.25, 3);   // il canale 3 non ha note: nessun effetto
        std::vector<float> L (48000), R (48000); e.render (L.data(), R.data(), 48000);
        int zc = 0; for (size_t i = 24001; i < 48000; ++i) if (L[i - 1] < 0 && L[i] >= 0) ++zc;
        check (std::abs (zc - 220) <= 1, "MPE: il bend di un altro canale non tocca la nota");
        e.setPitchBend (0.25, 2); e.render (L.data(), R.data(), 48000);   // +12 semitoni (48 x 0.25) sulla sua nota
        zc = 0; for (size_t i = 24001; i < 48000; ++i) if (L[i - 1] < 0 && L[i] >= 0) ++zc;
        printf ("     nota con bend MPE: %d cicli in 0.5 s (atteso 440)\n", zc);
        check (std::abs (zc - 440) <= 2, "MPE: il bend sul canale della nota la sposta di un'ottava");
    }
    // 4c. inviluppo di pitch: parte un'ottava sotto e arriva sulla nota
    {
        Params p; p.fmBA = 0; p.fbA = 0; p.forgeSend = 0; p.forgeLevel = 0; p.forgeToA = 0; p.drive = 0; p.heat = 0; p.drift = 0; p.levelA = 1; p.sus = 1;
        p.pEnvAmt = -12; p.pEnvTime = 0.2; p.pEnvCurve = 0;
        Engine e; e.setParams (p); e.prepare (48000.0); e.noteOn (69, 1.0);
        std::vector<float> L (48000), R (48000); e.render (L.data(), R.data(), 48000);
        int z0 = 0, z1 = 0; for (size_t i = 961; i < 1920; ++i) if (L[i - 1] < 0 && L[i] >= 0) ++z0;       // da 20 a 40 ms: circa 235-250 Hz
        for (size_t i = 24001; i < 48000; ++i) if (L[i - 1] < 0 && L[i] >= 0) ++z1;                          // dopo l'inviluppo: 440 Hz
        printf ("     inviluppo di pitch: %d cicli tra 20 e 40 ms (attesi 4-6), %d in 0.5 s dopo (attesi 220)\n", z0, z1);
        check (z0 >= 4 && z0 <= 6 && std::abs (z1 - 220) <= 1, "PITCH ENV: parte sotto e arriva esattamente sulla nota");
    }
    // 4d. matrice libera: Mod Wheel -> Pitch (+12 semitoni a fondo corsa), MOTION 2 usato solo dalla matrice
    {
        Params p; p.fmBA = 0; p.fbA = 0; p.forgeSend = 0; p.forgeLevel = 0; p.forgeToA = 0; p.drive = 0; p.heat = 0; p.drift = 0; p.levelA = 1; p.sus = 1;
        p.matrix[0].src = kSrcModWheel; p.matrix[0].dest = kDestPitch; p.matrix[0].amt = 0.5;
        Engine e; e.setParams (p); e.prepare (48000.0); e.noteOn (69, 1.0);
        std::vector<float> L (48000), R (48000); e.render (L.data(), R.data(), 24000);
        int z0 = 0; for (size_t i = 12001; i < 24000; ++i) if (L[i - 1] < 0 && L[i] >= 0) ++z0;
        e.setModWheel (1.0); e.render (L.data(), R.data(), 48000);
        int z1 = 0; for (size_t i = 24001; i < 48000; ++i) if (L[i - 1] < 0 && L[i] >= 0) ++z1;
        printf ("     matrice: %d cicli in 0.25 s senza mod wheel (attesi 110), %d in 0.5 s a fondo corsa (attesi 440)\n", z0, z1);
        check (std::abs (z0 - 110) <= 1 && std::abs (z1 - 440) <= 2, "MATRICE: Mod Wheel sposta il pitch della quantita giusta");
    }
    // 4e. LFO classico: Square sul pitch, +12 semitoni nella prima meta del ciclo e -12 nella seconda
    {
        Params p; p.fmBA = 0; p.fbA = 0; p.forgeSend = 0; p.forgeLevel = 0; p.forgeToA = 0; p.drive = 0; p.heat = 0; p.drift = 0; p.levelA = 1; p.sus = 1;
        p.motion[0].kind = kMotionLfo; p.motion[0].lfo = kLfoSquare; p.motion[0].shape = 0.5; p.motion[0].dest = kDestPitch; p.motion[0].depth = 0.5; p.motion[0].beats = 1.0;
        Engine e; e.setParams (p); e.prepare (48000.0); e.setTempo (120.0); e.noteOn (69, 1.0);
        std::vector<float> L (24000), R (24000); e.render (L.data(), R.data(), 24000);
        int hi = 0, lo = 0; for (size_t i = 2401; i < 9600; ++i) if (L[i - 1] < 0 && L[i] >= 0) ++hi;
        for (size_t i = 14401; i < 21600; ++i) if (L[i - 1] < 0 && L[i] >= 0) ++lo;
        printf ("     LFO quadra: %d cicli nella prima meta (attesi 132), %d nella seconda (attesi 33)\n", hi, lo);
        check (std::abs (hi - 132) <= 2 && std::abs (lo - 33) <= 2, "MOTION: LFO classico (quadra) giusto in altezza e tempo");
    }
    // 4f. curva a punti: tre punti, curvatura per tratto
    {
        Motion m; m.kind = kMotionPoints; m.np = 3; m.px[0] = 0; m.py[0] = -1; m.px[1] = 0.5; m.py[1] = 1; m.px[2] = 1; m.py[2] = -1;
        const bool lin = std::abs (evalPoints (m, 0.25)) < 1e-9 && std::abs (evalPoints (m, 0.5) - 1) < 1e-9;
        m.pc[0] = 0.6; const bool bent = evalPoints (m, 0.25) < -0.5;
        check (lin && bent, "MOTION: curva a punti (lineare e con curvatura)");
    }
    // 5. peso sulla CPU (informativo)
    {
        Params p; p.unison = 3; p.fA.type = kLadder; p.fB.type = kVox; p.fB.pos = kPost; p.waveA = kXY; p.xA = 0.5; p.yA = 0.4; p.core = 0.4; p.sus = 1;
        Engine e; e.setParams (p); e.prepare (48000.0);
        for (int n = 0; n < 4; ++n) e.noteOn (50 + n * 5, 1.0);
        std::vector<float> L (480), R (480); const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 300; ++i) e.render (L.data(), R.data(), 480);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        printf ("     CPU: 4 note x unison 3, due filtri: %.1f%% di un core (3 s di audio in %.2f s)\n", secs / 3.0 * 100, secs);
    }
    // ---- MONO, LEGATO, GLIDE e note rubate
    {
        auto clean = [] { Params p; p.heat = 0; p.fmBA = p.fbA = p.forgeSend = p.forgeLevel = p.forgeToA = p.drive = p.drift = 0; p.levelA = 0.8; p.att = 0.005; p.sus = 1; p.rel = 0.05; return p; };
        auto play = [] (Engine& e, double secs) { std::vector<float> L ((size_t) (secs * 48000)), R (L.size()); for (size_t i = 0; i < L.size(); i += 256) e.render (L.data() + i, R.data() + i, (int) std::min<size_t> (256, L.size() - i)); return L; };
        auto hz = [] (const std::vector<float>& x, size_t a, size_t b) { int z = 0; size_t f = 0, l = 0; for (size_t i = a + 1; i < b; ++i) if (x[i - 1] < 0 && x[i] >= 0) { if (! z) f = i; l = i; ++z; } return z > 1 ? 48000.0 * (z - 1) / (double) (l - f) : 0.0; };
        auto click = [] (const std::vector<float>& x, size_t a) { double m = 0; for (size_t i = std::max<size_t> (a, 3); i < x.size(); ++i) m = std::max (m, (double) std::abs (x[i] - 3 * x[i - 1] + 3 * x[i - 2] - x[i - 3]) / 4); return m; };
        auto cat = [] (std::vector<float>& a, const std::vector<float>& b) { a.insert (a.end(), b.begin(), b.end()); };
        { Engine e; auto p = clean(); p.mono = 1; e.setParams (p); e.prepare (48000.0); e.noteOn (57, 1); play (e, 0.2); e.noteOn (69, 1); auto x = play (e, 0.4); const int v = e.activeVoices(); const double f1 = hz (x, 9600, 19200);
          e.noteOff (69); x = play (e, 0.3); const double f2 = hz (x, 4800, 14400); e.noteOff (57); play (e, 0.6);
          printf ("     MONO: %d voce, %.1f Hz, lasciando il tasto torna a %.1f Hz, alla fine %d voci\n", v, f1, f2, e.activeVoices()); check (v == 1 && std::abs (f1 - 440) < 1 && std::abs (f2 - 220) < 1 && e.activeVoices() == 0, "MONO: una nota sola, torna al tasto ancora premuto, si spegne"); }
        { Engine e; auto p = clean(); p.mono = 2; p.glide = 0.4; e.setParams (p); e.prepare (48000.0); e.noteOn (57, 1); auto x = play (e, 0.3); const double f0 = hz (x, 4800, 14400); e.noteOn (69, 1); auto y = play (e, 0.8); const double mid = hz (y, 8640, 10560), end = hz (y, 24000, 38400); const double c = click (y, 0);
          printf ("     LEGATO: %.1f Hz, a meta di GLIDE %.1f Hz (atteso 311), fine %.1f Hz, scatto %.5f\n", f0, mid, end, c); check (std::abs (f0 - 220) < 1 && std::abs (mid - 311) < 8 && std::abs (end - 440) < 1 && c < 1e-3, "LEGATO + GLIDE: scivola nel tempo giusto, senza click"); }
        { Engine e; auto p = clean(); p.glide = 0.4; e.setParams (p); e.prepare (48000.0); e.noteOn (57, 1); auto x = play (e, 0.3); const double f0 = hz (x, 4800, 14400); e.noteOff (57); play (e, 0.5); e.noteOn (69, 1); auto y = play (e, 0.8); const double mid = hz (y, 8640, 10560);
          check (std::abs (f0 - 220) < 1 && std::abs (mid - 311) < 8, "POLY + GLIDE: la prima nota e ferma, la seconda parte da quella di prima"); }
        { Engine e; auto p = clean(); p.mono = 2; e.setParams (p); e.prepare (48000.0); e.setSustain (true); e.noteOn (57, 1); e.noteOff (57); play (e, 0.3); const int v = e.activeVoices(); e.setSustain (false); play (e, 0.6); check (v == 1 && e.activeVoices() == 0, "LEGATO con il pedale: tiene, poi si spegne"); }
        { Engine e; auto p = clean(); p.rel = 1.5; e.setParams (p); e.prepare (48000.0); for (int k = 0; k < 8; ++k) { e.noteOn (33 + 2 * k, 1); play (e, 0.05); } play (e, 0.3); std::vector<float> x = play (e, 0.05); const size_t a = x.size(); for (int k = 0; k < 4; ++k) e.noteOn (50 + k, 1); cat (x, play (e, 0.2));
          const double c = click (x, a); printf ("     12 note: ne suonano %d, scatto %.5f\n", e.activeVoices(), c); check (e.activeVoices() == 8 && c < 2e-3, "piu di 8 note: le vecchie sfumano senza click"); }
        { Engine e; auto p = clean(); e.setParams (p); e.prepare (48000.0); e.noteOn (45, 1); play (e, 0.3); p.fB.type = kLadder; p.fB.pos = kPost; p.driveType = kFold; e.setParams (p); const double c = click (play (e, 0.3), 0); printf ("     cambio di filtro e distorsione su una nota tenuta: scatto %.5f\n", c); check (c < 1e-3, "cambio di tipo mentre suona senza click"); }
    }
    printf (fails == 0 ? "TUTTI I TEST PASSATI\n" : "TEST FALLITI: %d\n", fails);
    return fails == 0 ? 0 : 1;
}
