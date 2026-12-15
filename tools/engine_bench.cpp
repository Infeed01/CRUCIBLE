// Misura del motore: tempo del solo motore per preset (5 note tenute, 2 s a 48 kHz), in % di un core.
// uso: engine_bench factory.txt [unison forzato o 0] [qualita 0/1] [nome] [v]
#include "../Source/ParamMap.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
int main (int argc, char** argv)
{
    std::map<std::string, int> idx; for (int i = 0; i < pid::count; ++i) idx[pid::names[i]] = i;
    FILE* f = fopen (argv[1], "r"); if (! f) return 2;
    const int forceU = argc > 2 ? atoi (argv[2]) : 0; const int quality = argc > 3 ? atoi (argv[3]) : 1;
    const char* only = argc > 4 ? argv[4] : nullptr;
    static char line[65536]; const double SR = 48000.0; double tot = 0, worst = 0; std::string wn; int cnt = 0;
    while (fgets (line, sizeof line, f))
    {
        char* cat = strtok (line, "|"); char* name = strtok (nullptr, "|"); char* rest = strtok (nullptr, "\n");
        if (! cat || ! name || ! rest) continue;
        if (only && ! strstr (name, only)) continue;
        float v[pid::count] = {};
        for (char* tok = strtok (rest, " "); tok; tok = strtok (nullptr, " "))
        { char* eq = strchr (tok, '='); if (! eq) continue; *eq = 0; auto it = idx.find (tok); if (it != idx.end()) v[it->second] = (float) atof (eq + 1); }
        if (forceU) v[pid::unison] = (float) forceU;
        MotionData md[3]; crucible::Engine e; e.setParams (paramsFromValues (v, md)); e.prepare (SR, quality); e.setTempo (150);
        const int N = (int) (2 * SR); std::vector<float> L ((size_t) N), R ((size_t) N);
        for (int n : { 45, 52, 57, 60, 64 }) e.noteOn (n, 1.0);
        const auto t0 = std::chrono::steady_clock::now();
        for (int pos = 0; pos < N; pos += 64) e.render (L.data() + pos, R.data() + pos, std::min (64, N - pos));
        const double dt = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const double pct = dt / 2.0 * 100; tot += pct; ++cnt; if (pct > worst) { worst = pct; wn = name; }
        if (argc > 5 || only) printf ("%6.1f%%  strands=%d  %s|%s\n", pct, e.activeStrands(), cat, name);
    }
    printf ("media %.1f%%  peggiore %.1f%% (%s)  su %d preset\n", tot / cnt, worst, wn.c_str(), cnt);
}
