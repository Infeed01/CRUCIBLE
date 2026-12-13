// Controllo dei preset: li rende con il motore e gli effetti veri, li misura e ne scrive l'audio.
// uso: preset_check factory.txt uscita.raw   (stampa una riga di misure per preset)
#include "../Source/ParamMap.h"
#include "../Source/Seed.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
struct Ev { double beat; bool on; int note; };
int main (int argc, char** argv)
{
    if (argc < 3) return 1;
    std::map<std::string, int> idx; for (int i = 0; i < pid::count; ++i) idx[pid::names[i]] = i;
    FILE* f = fopen (argv[1], "r"); if (! f) return 2; FILE* out = fopen (argv[2], "wb");
    static char line[65536]; const double SR = 48000.0, BPM = 150.0;
    while (fgets (line, sizeof line, f))
    {
        char* cat = strtok (line, "|"); char* name = strtok (nullptr, "|"); char* rest = strtok (nullptr, "\n");
        if (! cat || ! name || ! rest) continue;
        float v[pid::count]; bool seen[pid::count] = {}; int missing = 0;
        for (char* tok = strtok (rest, " "); tok; tok = strtok (nullptr, " "))
        {
            char* eq = strchr (tok, '='); if (! eq) continue; *eq = 0;
            auto it = idx.find (tok); if (it == idx.end()) { fprintf (stderr, "id sconosciuto %s in %s\n", tok, name); return 3; }
            v[it->second] = (float) atof (eq + 1); seen[it->second] = true;
        }
        for (bool s : seen) if (! s) ++missing;
        if (missing) { fprintf (stderr, "%s: mancano %d valori\n", name, missing); return 4; }
        const std::string c = cat; std::vector<Ev> ev; double beats = 8; int rule = seed::kLead;
        auto note = [&ev] (double b, double len, int n) { ev.push_back ({ b, true, n }); ev.push_back ({ b + len, false, n }); };
        if (c == "SCREECH") { rule = seed::kScreech; note (0, 2, 66); note (3, 1, 69); note (4, 2.5, 64); }
        else if (c == "LEAD") { note (0, 1.5, 66); note (1.5, 1, 69); note (2.5, 1.5, 64); note (4, 2.5, 66); }
        else if (c == "BASS") { rule = seed::kBass; for (int b = 0; b < 6; ++b) for (int s = 1; s < 4; ++s) note (b + s * 0.25, 0.21, b < 4 ? 33 : 31); }
        else if (c == "PAD") { rule = seed::kPad; for (int n : { 57, 60, 64 }) note (0, 6, n); }
        else if (c == "PLUCK") { rule = seed::kPluck; int a[8] = { 69, 72, 76, 74, 72, 69, 67, 69 }; for (int i = 0; i < 8; ++i) note (i * 0.75, 0.5, a[i]); }
        else if (c == "STAB") { for (double b : { 0.5, 1.5, 2.5, 3.25, 4.5, 5.5 }) for (int n : { 57, 60, 64 }) note (b, 0.2, n); }
        else { rule = seed::kFx; note (0, 6, 57); }
        if (argc > 3 && std::string (argv[3]) == "demo")
        {   // sequenze in fa diesis minore, 4 battute a 150 BPM
            ev.clear(); beats = 16;
            const int ch[4][3] = { { 66, 69, 73 }, { 62, 66, 69 }, { 64, 68, 71 }, { 61, 64, 68 } };   // F#m D E C#m
            if (c == "SCREECH") { const double q[10][3] = { {0,1.9,66},{2,.9,69},{3,.9,68},{4,1.9,73},{6,.9,74},{7,.9,73},{8,1.9,66},{10,.9,69},{11,.9,71},{12,3.4,73} }; for (auto& x : q) note (x[0], x[1], (int) x[2]); }
            else if (c == "LEAD") { const int r[4][8] = { {66,66,69,66,73,66,71,69},{66,66,69,66,74,73,71,69},{66,66,69,66,73,66,71,69},{64,64,68,64,71,69,68,64} }; for (int b = 0; b < 4; ++b) for (int i = 0; i < 8; ++i) if (! (b == 3 && i == 7)) note (b * 4 + i * 0.5, 0.4, r[b][i]); }
            else if (c == "BASS") { const int r[4] = { 30, 30, 26, 28 }; for (int b = 0; b < 16; ++b) for (int k = 1; k < 4; ++k) if (b < 15 || k < 3) note (b + k * 0.25, 0.21, r[b / 4]); }
            else if (c == "PAD") { for (int b = 0; b < 4; ++b) for (int n : ch[b]) note (b * 4, b == 3 ? 3.0 : 3.9, n); }
            else if (c == "PLUCK") { for (int b = 0; b < 4; ++b) for (int i = 0; i < 16; ++i) { const int o[8] = { 0, 1, 2, 3, 2, 1, 2, 1 }; const int k = o[i % 8]; if (b == 3 && i > 12) continue; note (b * 4 + i * 0.25, 0.2, k == 3 ? ch[b][0] + 12 : ch[b][k]); } }
            else if (c == "STAB") { for (int b = 0; b < 4; ++b) for (double t : { 0.5, 1.5, 2.5, 3.25, 3.5 }) if (! (b == 3 && t > 3)) for (int n : ch[b]) note (b * 4 + t, 0.2, n); }
            else note (0, 13, 54);
        }
        if (argc > 3 && std::string (argv[3]) == "long")   // note lunghe mono in fa diesis minore
        { ev.clear(); beats = 16; note (0, 7.9, 66); note (8, 3.9, 69); note (12, 3.5, 64); }
        if (argc > 3 && std::string (argv[3]) == "longf")  // note lunghe mono in fa minore, registro basso (riferimento: screech tenuti sul fa)
        { ev.clear(); beats = 16; note (0, 7.9, 53); note (8, 3.9, 56); note (12, 3.5, 51); }
        if (argc > 3 && std::string (argv[3]) == "zap")    // note mono riattaccate in fa minore: si sente l'inviluppo del pitch a ogni attacco
        { ev.clear(); beats = 16; note (0, 3.9, 70); note (4, 1.9, 70); note (6, 1.9, 72); note (8, 3.9, 68); note (12, 1.9, 70); note (14, 1.6, 65); }
        std::sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.beat < b.beat; });
        MotionData md[3]; int order[crucible::kNumFx]; for (int i = 0; i < crucible::kNumFx; ++i) order[i] = i;
        crucible::Engine e; e.setParams (paramsFromValues (v, md)); e.prepare (SR); e.setTempo (BPM);
        crucible::Fx fx; fx.prepare (SR); auto q = fxFromValues (v, order); q.bpm = BPM; fx.setParams (q);
        const int N = (int) (beats * 60.0 / BPM * SR); std::vector<float> L ((size_t) N), R ((size_t) N), M ((size_t) N); size_t ei = 0; int pos = 0;
        while (pos < N)
        {
            const double beat = pos / SR * BPM / 60.0;
            while (ei < ev.size() && ev[ei].beat <= beat) { if (ev[ei].on) e.noteOn (ev[ei].note, 1.0); else e.noteOff (ev[ei].note); ++ei; }
            const int n = std::min (64, N - pos); e.render (L.data() + pos, R.data() + pos, n); fx.process (L.data() + pos, R.data() + pos, n, beat); pos += n;
        }
        double pk = 0; for (int i = 0; i < N; ++i) { M[(size_t) i] = 0.5f * (L[(size_t) i] + R[(size_t) i]); pk = std::max ({ pk, (double) std::abs (L[(size_t) i]), (double) std::abs (R[(size_t) i]) }); }
        const auto ft = seed::analyze (M.data(), N, SR);
        // livello della parte che suona (sopra -40 dB dal picco)
        double s2 = 0; int cnt = 0; for (int i = 0; i < N; i += 480) { double a = 0; for (int k = i; k < std::min (N, i + 480); ++k) a += (double) M[(size_t) k] * M[(size_t) k]; a /= 480; if (a > pk * pk * 1e-4) { s2 += a; ++cnt; } }
        const double rms = cnt ? 10 * std::log10 (s2 / cnt + 1e-20) : -200;
        printf ("%s|%s|valid=%d score=%.2f rms=%.1f peak=%.2f cen=%.0f flat=%.5f low=%.3f high=%.3f\n", cat, name, (int) ft.valid, seed::ruleScore (ft, rule), rms, pk, ft.centroid, ft.flatness, ft.low, ft.high);
        for (int i = 0; i < N; ++i) { fwrite (&L[(size_t) i], 4, 1, out); fwrite (&R[(size_t) i], 4, 1, out); }
    }
    fclose (out); fclose (f); return 0;
}
