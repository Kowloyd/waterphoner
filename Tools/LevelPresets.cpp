// Measures every factory preset and writes the trim table; also reports how different the presets are.
#include "Render.h"
#include "../Source/Presets/FactoryPresets.h"
using namespace wp;
int main (int argc, char** argv)
{
    Engine e; const auto& f = factoryPresets(); std::vector<float> trimDb, v ((size_t) kNumParams); FILE* csv = argc > 2 ? std::fopen (argv[2], "w") : nullptr;
    const int shard = argc > 3 ? std::atoi (argv[3]) : -1; int idx = -1;
    for (auto& p : f)
    {
        ++idx; if (shard >= 0 && idx % 2 != shard) continue;
        applyPreset (p, v.data()); float t = 0; const float hold = std::max (5.0f, v[aAtk] * 1.3f); const int secs = (int) hold + 2;
        for (int it = 0; it < 3; ++it)
        {
            v[trim] = t; e.prepare (48000); const auto a = renderNotes (e, v.data(), { { 0, hold, 48, 0.8f }, { 0, hold, 55, 0.8f } }, (float) secs, 48000);
            float loud = 0; for (int w = 0; w + 9600 <= secs * 48000; w += 4800) loud = std::max (loud, std::sqrt (0.5f * (std::pow (rms (a.l, (size_t) w, (size_t) w + 9600), 2.0f) + std::pow (rms (a.r, (size_t) w, (size_t) w + 9600), 2.0f))));
            const float pk = std::max (peakOf (a.l), peakOf (a.r)); float want = 20 * std::log10 (0.15f / std::max (1e-6f, loud)); const float head = 20 * std::log10 (0.68f / std::max (1e-6f, pk)); if (pk < 0.72f) want = std::min (want, head); else want = std::min (want, -2.5f);
            t = clampv (t + want, -36.0f, 18.0f);
            if (it == 2 && csv) { std::fprintf (csv, "%d|%s|%s|%.4f|%.4f|%.1f", idx, p.name.c_str(), p.category.c_str(), loud, pk, t); 
                for (int s = 0; s < 7; ++s) std::fprintf (csv, "|%.4f", rms (a.l, (size_t) s * 48000, (size_t) (s + 1) * 48000)); std::fprintf (csv, "\n"); }
        }
        trimDb.push_back (t); 
        if (csv) { v[trim] = t; e.prepare (48000); const auto a = renderNotes (e, v.data(), { { 0, hold, 48, 0.8f }, { 0, hold, 55, 0.8f } }, (float) secs, 48000); char n[64]; std::snprintf (n, sizeof n, "/tmp/pr/%03d.f32", idx); if (FILE* o = std::fopen (n, "wb")) { std::fwrite (a.l.data(), 4, a.l.size(), o); std::fclose (o); } }
    }
    if (FILE* o = std::fopen (argv[1], "w")) { for (size_t i = 0; i < trimDb.size(); ++i) std::fprintf (o, "%.2ff,%s", trimDb[i], i % 16 == 15 ? "\n" : " "); std::fclose (o); } if (csv) std::fclose (csv);
}
