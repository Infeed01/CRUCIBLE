// Strumento da riga di comando: rende note con il motore e scrive float32 stereo grezzo a 48 kHz.
// uso: render_cli out.raw secondi chiave=valore ... note=nota:inizio:durata:vel ...
#include "../Source/CrucibleEngine.h"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
using namespace crucible;
struct Ev { double t; int on; int note; double vel; };
int main (int argc, char** argv)
{
    if (argc < 3) return 1;
    Params p; std::vector<Ev> ev; const double secs = atof (argv[2]); double bpm = 120;
    std::map<std::string, double*> d = { {"ratioA",&p.ratioA},{"fineA",&p.fineA},{"levelA",&p.levelA},{"xA",&p.xA},{"yA",&p.yA},{"ratioB",&p.ratioB},{"fineB",&p.fineB},{"levelB",&p.levelB},{"xB",&p.xB},{"yB",&p.yB},
        {"fmBA",&p.fmBA},{"fbA",&p.fbA},{"ratioC",&p.ratioC},{"amtC",&p.amtC},{"ratioD",&p.ratioD},{"amtD",&p.amtD},{"fmDecay",&p.fmDecay},
        {"forgeSend",&p.forgeSend},{"forgeDrive",&p.forgeDrive},{"forgeFeedback",&p.forgeFeedback},{"forgeToA",&p.forgeToA},{"forgeLevel",&p.forgeLevel},{"forgeParam",&p.forgeParam},
        {"cutA",&p.fA.cutoff},{"resA",&p.fA.res},{"drvA",&p.fA.drive},{"envA",&p.fA.env},{"decA",&p.fA.decay},{"keyA",&p.fA.key},{"fmA",&p.fA.fm},{"mixA",&p.fA.mix},{"mixB",&p.fB.mix},
        {"cutB",&p.fB.cutoff},{"resB",&p.fB.res},{"drvB",&p.fB.drive},{"envB",&p.fB.env},{"decB",&p.fB.decay},{"keyB",&p.fB.key},{"fmB",&p.fB.fm},
        {"drive",&p.drive},{"driveMix",&p.driveMix},{"driveParam",&p.driveParam},{"core",&p.core},{"heat",&p.heat},{"temper",&p.temper},
        {"att",&p.att},{"dec",&p.dec},{"sus",&p.sus},{"rel",&p.rel},{"detune",&p.detune},{"width",&p.width},{"bite",&p.bite},{"sub",&p.sub},{"drift",&p.drift},{"outGain",&p.outGain},{"horde",&p.horde} };
    std::map<std::string, int*> di = { {"waveA",&p.waveA},{"waveB",&p.waveB},{"forgeType",&p.forgeType},{"typeA",&p.fA.type},{"posA",&p.fA.pos},{"typeB",&p.fB.type},{"posB",&p.fB.pos},{"routing",&p.routing},{"driveType",&p.driveType},{"unison",&p.unison} };
    for (int i = 3; i < argc; ++i)
    {
        std::string a = argv[i]; auto eq = a.find ('='); if (eq == std::string::npos) continue;
        std::string k = a.substr (0, eq), v = a.substr (eq + 1);
        if (k == "note") { int n; double t, du, ve; if (sscanf (v.c_str(), "%d:%lf:%lf:%lf", &n, &t, &du, &ve) == 4) { ev.push_back ({ t, 1, n, ve }); ev.push_back ({ t + du, 0, n, 0 }); } }
        else if (k == "bpm") bpm = atof (v.c_str());
        else if (k[0] == 'm' && k.size() > 3 && k[2] == '.')   // m0.dest=3  m0.steps=a,b,c  m0.slide=...  m0.pts=...
        {
            Motion& mo = p.motion[k[1] - '0']; std::string f = k.substr (3);
            auto list = [&v] (double* dst, int maxN) { int n = 0; size_t st = 0; while (st <= v.size() && n < maxN) { size_t c2 = v.find (',', st); dst[n++] = atof (v.substr (st, c2 - st).c_str()); if (c2 == std::string::npos) break; st = c2 + 1; } return n; };
            if (f == "kind") mo.kind = atoi (v.c_str()); else if (f == "dest") mo.dest = atoi (v.c_str()); else if (f == "depth") mo.depth = atof (v.c_str());
            else if (f == "beats") mo.beats = atof (v.c_str()); else if (f == "variation") mo.variation = atof (v.c_str()); else if (f == "shape") mo.shape = atof (v.c_str());
            else if (f == "accel") mo.accel = atof (v.c_str()); else if (f == "retrig") mo.retrig = atoi (v.c_str()) != 0; else if (f == "loop") mo.loop = atoi (v.c_str()) != 0;
            else if (f == "steps") mo.nSteps = list (mo.steps, 16); else if (f == "slide") list (mo.slide, 16); else if (f == "pts") list (mo.pts, 8);
        }
        else if (d.count (k)) *d[k] = atof (v.c_str());
        else if (di.count (k)) *di[k] = atoi (v.c_str());
        else { fprintf (stderr, "chiave sconosciuta %s\n", k.c_str()); return 2; }
    }
    std::sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    Engine e; e.setParams (p); e.prepare (48000.0); e.setTempo (bpm);
    const int N = (int) (secs * 48000); std::vector<float> L ((size_t) N), R ((size_t) N); size_t ei = 0; int pos = 0;
    while (pos < N)
    {
        while (ei < ev.size() && (int) (ev[ei].t * 48000) <= pos) { if (ev[ei].on) e.noteOn (ev[ei].note, ev[ei].vel); else e.noteOff (ev[ei].note); ++ei; }
        int next = N; if (ei < ev.size()) next = std::min (N, (int) (ev[ei].t * 48000));
        const int n = std::max (1, std::min (next - pos, 256)); e.render (L.data() + pos, R.data() + pos, std::min (n, N - pos)); pos += n;
    }
    FILE* f = fopen (argv[1], "wb"); for (int i = 0; i < N; ++i) { fwrite (&L[(size_t) i], 4, 1, f); fwrite (&R[(size_t) i], 4, 1, f); } fclose (f);
    return 0;
}
