// waterphone_render <outdir>            renders the demo set (each excitation alone and combined, plus factory presets)
// waterphone_render <out.wav> <preset name | file.wpreset> [note] [seconds] [sample rate]
#include "Render.h"
#include "../Source/Presets/FactoryPresets.h"
#include <fstream>
#include <sstream>
using namespace wp;
static bool load (const std::string& n, float* v)
{
    for (auto& p : factoryPresets()) if (p.name == n) { applyPreset (p, v); return true; }
    std::ifstream f (n); std::stringstream s; s << f.rdbuf(); PresetText t; return f && deserialise (s.str(), v, t);
}
int main (int argc, char** argv)
{
    if (argc < 2) { std::puts ("usage: waterphone_render <outdir> | <out.wav> <preset> [note] [seconds] [rate]"); return 1; }
    auto e = std::make_unique<Engine>(); std::vector<float> v ((size_t) kNumParams); const std::string out = argv[1];
    if (argc > 2)
    {
        if (! load (argv[2], v.data())) { std::printf ("preset not found: %s\n", argv[2]); return 1; }
        const int note = argc > 3 ? std::atoi (argv[3]) : 48; const float secs = argc > 4 ? (float) std::atof (argv[4]) : 10, fs = argc > 5 ? (float) std::atof (argv[5]) : 48000; e->prepare (fs);
        return writeWav (out, renderNotes (*e, v.data(), { { 0, secs * 0.6f, note, 0.8f } }, secs, fs)) ? 0 : 1;
    }
    struct X { const char* n; float b, s, r, p; }; const X ex[] = { { "bow", 0.85f, 0, 0, 0 }, { "strike", 0, 0.9f, 0, 0 }, { "rub", 0, 0, 0.85f, 0 }, { "pluck", 0, 0, 0, 0.9f }, { "bow+strike", 0.7f, 0.7f, 0, 0 }, { "rub+pluck", 0, 0, 0.6f, 0.8f }, { "all", 0.6f, 0.6f, 0.5f, 0.6f } };
    for (auto& x : ex) { fillDefaults (v.data()); v[P::bowLvl] = x.b; v[P::strLvl] = x.s; v[P::rubLvl] = x.r; v[P::plkLvl] = x.p; v[P::rhMix] = 0; e->prepare (48000); writeWav (out + "/excitation_" + x.n + ".wav", renderNotes (*e, v.data(), { { 0.1f, 4, 55, 0.8f } }, 8, 48000)); }
    for (auto& p : factoryPresets()) if ((&p - factoryPresets().data()) % 25 == 0) { applyPreset (p, v.data()); e->prepare (48000); writeWav (out + "/preset_" + p.name + ".wav", renderNotes (*e, v.data(), { { 0, 5, 48, 0.8f }, { 1.5f, 3.5f, 55, 0.7f } }, 9, 48000)); }
    return 0;
}
