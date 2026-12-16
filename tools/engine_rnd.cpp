// Prova a confronto del motore: parametri e note a caso su tutto il campo; scrive l audio.
// Serve a confrontare due versioni del motore (o con e senza corsie: -DCRUCIBLE_NO_SIMD): i file devono uscire identici.
// uso: engine_rnd uscita.raw <casi> <seme> [v]
#include "../Source/CrucibleEngine.h"
#include <cstdio>
#include <cstdlib>
using namespace crucible;
static uint64_t st = 1;
static double u() { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return (double) (st >> 11) / 9007199254740992.0; }
static double r (double a, double b) { return a + (b - a) * u(); }
static int ri (int a, int b) { return a + (int) (u() * (b - a + 1)); }
static bool ch (double p) { return u() < p; }
int main (int argc, char** argv)
{
    const int cases = atoi (argv[2]); st = 88172645463325252ULL + (uint64_t) atoll (argv[3]); FILE* out = fopen (argv[1], "wb");
    for (int c = 0; c < cases; ++c)
    {
        Params p;
        p.waveA = ri (0, 2); p.waveB = ri (0, 2); p.ratioA = ch (.5) ? ri (1, 8) : r (.25, 16); p.ratioB = ch (.5) ? ri (1, 8) : r (.25, 16);
        p.fineA = r (-50, 50); p.fineB = r (-50, 50); p.levelA = r (0, 1); p.levelB = ch (.5) ? r (0, 1) : 0; p.xA = ch (.3) ? 0 : r (0, 1); p.yA = ch (.3) ? 0 : r (0, 1); p.xB = ch (.3) ? 0 : r (0, 1); p.yB = ch (.3) ? 0 : r (0, 1);
        p.fmBA = r (0, 6); p.fbA = r (0, 1); p.ratioC = r (.5, 12); p.amtC = ch (.5) ? r (0, 4) : 0; p.ratioD = r (.5, 12); p.amtD = ch (.5) ? r (0, 4) : 0; p.fmDecay = ch (.5) ? r (.01, 1) : 0;
        p.forgeType = ri (0, kNumDistTypes - 1); p.forgeSend = ch (.2) ? 0 : r (0, 1); p.forgeDrive = r (0, 8); p.forgeFeedback = r (0, .9); p.forgeToA = ch (.3) ? 0 : r (0, 2); p.forgeLevel = ch (.3) ? 0 : r (0, 1); p.forgeParam = ch (.3) ? 0 : r (0, 1);
        for (FilterParams* f : { &p.fA, &p.fB }) { f->type = ch (.25) ? 0 : ri (1, kNumFiltTypes - 1); f->pos = ri (0, 2); f->cutoff = 40 * std::pow (400.0, u()); f->res = r (0, 1); f->drive = ch (.5) ? 1 : r (1, 6); f->env = r (-3, 5); f->decay = r (.01, 1); f->key = r (0, 1); f->fm = ch (.35) ? r (0, 3) : 0; f->mix = ch (.5) ? 1 : r (0, 1); }
        p.routing = ri (0, 1); if (ch (.4)) p.fB.pos = p.fA.pos;
        p.driveType = ri (0, kNumDistTypes - 1); p.drive = ch (.15) ? 0 : r (0, 8); p.driveMix = ch (.5) ? 1 : r (0, 1); p.driveParam = ch (.3) ? 0 : r (0, 1); p.core = ch (.5) ? r (0, 1) : 0;
        p.heat = r (0, 1); p.temper = ch (.5) ? r (0, 1) : 0; p.att = ch (.5) ? .002 : r (.001, .2); p.dec = r (.01, 1); p.sus = r (0, 1); p.rel = ch (.5) ? r (.005, .05) : r (.05, .6);
        p.unison = ri (1, 5); p.detune = r (0, 40); p.width = r (0, 1); p.bite = ch (.4) ? r (0, 1) : 0; p.sub = ch (.4) ? r (0, 1) : 0; p.drift = r (0, 1);
        p.pEnvAmt = ch (.4) ? r (-48, 48) : 0; p.pEnvTime = r (.01, .5); p.pEnvCurve = r (0, 1); p.noise = ch (.3) ? r (0, 1) : 0; p.noiseDec = r (.01, .5);
        p.outGain = r (.3, 1); p.horde = ch (.4) ? r (0, 1) : 0; p.pressDest = ri (0, kNumDests - 1); p.slideDest = ri (0, kNumDests - 1); p.pressAmt = r (-1, 1); p.slideAmt = r (-1, 1);
        for (auto& m : p.matrix) { m.src = ch (.5) ? 0 : ri (1, kNumSources - 1); m.dest = ri (0, kNumDests - 1); m.amt = r (-1, 1); }
        for (auto& mo : p.motion)
        {
            mo.kind = ri (0, 5); mo.dest = ch (.3) ? 0 : ri (1, kNumDests - 1); mo.nSteps = ri (1, 16); mo.depth = r (-1, 1); mo.beats = ch (.5) ? .25 : r (.05, 4); mo.variation = ch (.5) ? 0 : r (0, 1);
            mo.shape = r (0, 1); mo.accel = r (-2, 4); mo.retrig = ch (.7); mo.loop = ch (.7); mo.lfo = ri (0, 4); mo.smooth = ch (.5);
            for (int k = 0; k < 16; ++k) { mo.steps[k] = r (-1, 1); mo.slide[k] = ch (.5) ? 0 : r (0, 1); } for (auto& v : mo.pts) v = r (-1, 1);
            mo.np = ri (0, 8); double x = 0; for (int k = 0; k < mo.np; ++k) { mo.px[k] = x; x += (1 - x) * u() * .5; mo.py[k] = r (-1, 1); mo.pc[k] = ch (.5) ? 0 : r (-1, 1); }
        }
        p.levelLock = ch (.3);
        const double SR = ch (.25) ? 96000.0 : (ch (.3) ? 44100.0 : 48000.0); const int q = ch (.3) ? 0 : 1;
        Engine e; e.setParams (p); e.prepare (SR, q); e.setTempo (r (90, 180));
        const int N = (int) (SR * 0.5); std::vector<float> L ((size_t) N), R ((size_t) N); int held[8]; int nh = 0; int pos = 0;
        while (pos < N)
        {
            if (ch (.02) && nh < 8) { const int n = ri (28, 84); held[nh++] = n; e.noteOn (n, r (.2, 1), ch (.3) ? ri (1, 15) : 0); }
            if (pos == 0) { for (int k = ri (1, 4); k > 0 && nh < 8; --k) { const int n = ri (28, 84); held[nh++] = n; e.noteOn (n, r (.2, 1)); } }
            if (ch (.012) && nh > 0) { const int k = ri (0, nh - 1); e.noteOff (held[k]); held[k] = held[--nh]; }
            if (ch (.01)) e.setPressure (u(), ri (0, 15)); if (ch (.01)) e.setSlide (u(), ri (0, 15)); if (ch (.01)) e.setPitchBend (r (-1, 1), ri (0, 15)); if (ch (.01)) e.setModWheel (u());
            if (ch (.004)) { p.heat = r (0, 1); p.fA.cutoff = 40 * std::pow (400.0, u()); p.xA = r (0, 1); e.setParams (p); }
            const int n = std::min (ri (1, 96), N - pos); e.render (L.data() + pos, R.data() + pos, n); pos += n;
        }
        double pk = 0; bool bad = false; for (int i = 0; i < N; ++i) { pk = std::max (pk, (double) std::abs (L[(size_t) i])); if (! std::isfinite (L[(size_t) i]) || ! std::isfinite (R[(size_t) i])) bad = true; }
        if (argc > 4) printf ("%d pk=%.3f%s u=%d fA=%d/%d fm=%.1f fB=%d/%d forge=%d drive=%d\n", c, pk, bad ? " NONFINITO" : "", p.unison, p.fA.type, p.fA.pos, p.fA.fm, p.fB.type, p.fB.pos, p.forgeType, p.driveType);
        fwrite (L.data(), 4, (size_t) N, out); fwrite (R.data(), 4, (size_t) N, out);
    }
    fclose (out); return 0;
}
