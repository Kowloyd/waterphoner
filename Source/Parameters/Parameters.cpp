#include "Parameters.h"
#include <unordered_map>
namespace wp
{
static std::vector<std::string> split (const std::string& s)
{
    std::vector<std::string> o; size_t a = 0;
    for (;;) { auto b = s.find ('|', a); o.push_back (s.substr (a, b - a)); if (b == std::string::npos) break; a = b + 1; }
    return o;
}
const std::vector<ModDest>& modDests()
{
    static const std::vector<ModDest> d {
        { "Off", -1 }, { "Rod Resonance", P::rodInt }, { "Rod Tune", P::rodTune }, { "Decay Time", P::rodDecay },
        { "Bow Pressure", P::bowPress }, { "Bow Speed", P::bowSpeed }, { "Bow Position", P::bowPos }, { "Strike Intensity", P::strForce },
        { "Rub Density", P::rubDens }, { "Water Amount", P::watAmt }, { "Water Movement", P::watMove }, { "Resonance Coupling", P::netCpl },
        { "Inharmonicity", P::inharm }, { "Spectral Density", P::specDens }, { "Spectral Rotation", P::specRot }, { "Frequency Shift", P::specShift },
        { "Feedback Amount", P::fbAmt }, { "Spectral Morph", P::morph }, { "Instability", P::insAmt }, { "Frequency Drift", P::insDrift },
        // global (effect) destinations
        { "Stereo Width", P::width }, { "Grain Mix", P::grMix }, { "Grain Pitch", P::grPitch }, { "Filter Cutoff", P::flCut },
        { "Freq Shifter Hz", P::fsHz }, { "Mod Feedback Mix", P::mfMix }, { "Delay Mix", P::dlMix }, { "Delay Resonance Hz", P::dlFreq },
        { "Metallic Reverb Mix", P::rmMix }, { "Dark Hall Mix", P::rhMix }, { "Infinite Res Mix", P::irMix }, { "Distortion Mix", P::disMix } };
    return d;
}
static std::vector<ParamDef> build()
{
    std::vector<ParamDef> v; v.reserve (kNumParams);
#define F(id,n,g,a,b,d,c) v.push_back ({ #id, n, Group::g, Kind::F, (float)(a), (float)(b), (float)(d), Cat::c, {} });
#define L(id,n,g,a,b,d,c) v.push_back ({ #id, n, Group::g, Kind::L, (float)(a), (float)(b), (float)(d), Cat::c, {} });
#define I(id,n,g,a,b,d,c) v.push_back ({ #id, n, Group::g, Kind::I, (float)(a), (float)(b), (float)(d), Cat::c, {} });
#define B(id,n,g,d,c)     v.push_back ({ #id, n, Group::g, Kind::B, 0, 1, (float)(d), Cat::c, { "Off", "On" } });
#define C(id,n,g,s,d,c)   { auto ch = split (s); v.push_back ({ #id, n, Group::g, Kind::C, 0, (float) ch.size() - 1, (float)(d), Cat::c, ch }); }
#include "ParameterList.h"
#undef F
#undef L
#undef I
#undef B
#undef C
    auto add = [&] (std::string id, std::string n, Group g, Kind k, float a, float b, float d, Cat c, std::vector<std::string> ch = {})
    { v.push_back ({ std::move (id), std::move (n), g, k, a, b, d, c, std::move (ch) }); };

    for (int r = 0; r < kMaxRods; ++r)
    {
        const auto i = std::to_string (r + 1); const auto n = "Rod " + i + " "; const auto id = "rod" + i;
        add (id + "Len", n + "Length",    Group::RodEdit, Kind::F, -1, 1, 0, Cat::None);
        add (id + "Thk", n + "Thickness", Group::RodEdit, Kind::F, -1, 1, 0, Cat::None);
        add (id + "Dmp", n + "Damping",   Group::RodEdit, Kind::F, -1, 1, 0, Cat::None);
        add (id + "Lvl", n + "Intensity", Group::RodEdit, Kind::F,  0, 1, 1, Cat::None);
        add (id + "Pan", n + "Position",  Group::RodEdit, Kind::F, -1, 1, 0, Cat::None);
    }
    const auto divs = split ("1/1|1/2|1/2T|1/4|1/4T|1/8|1/8T|1/16|1/16T|1/32");
    for (int l = 0; l < kNumLfos; ++l)
    {
        const auto i = std::to_string (l + 1); const auto n = "LFO " + i + " "; const auto id = "lfo" + i;
        const auto waves = split ("Sine|Triangle|Square|Saw Up|Saw Down|Pulse|Random|Sample & Hold|Smooth Random|Custom");
        add (id + "Wave",   n + "Wave",         Group::Lfo, Kind::C, 0, (float) waves.size() - 1, l == 3 ? 8.0f : 0.0f, Cat::Mod, waves);
        add (id + "Sync",   n + "BPM Sync",     Group::Lfo, Kind::B, 0, 1, 0, Cat::None, { "Off", "On" });
        add (id + "Rate",   n + "Rate Hz",      Group::Lfo, Kind::L, 0.01f, 40, 0.2f + 0.3f * (float) l, Cat::Mod);
        add (id + "Div",    n + "Division",     Group::Lfo, Kind::C, 0, (float) divs.size() - 1, 3, Cat::Mod, divs);
        add (id + "Phase",  n + "Phase",        Group::Lfo, Kind::F, 0, 1, 0, Cat::Mod);
        add (id + "Depth",  n + "Depth",        Group::Lfo, Kind::F, 0, 1, 1, Cat::None);
        add (id + "Fade",   n + "Fade In s",    Group::Lfo, Kind::F, 0, 10, 0, Cat::Mod);
        add (id + "Delay",  n + "Delay s",      Group::Lfo, Kind::F, 0, 10, 0, Cat::None);
        add (id + "Retrig", n + "Retrigger",    Group::Lfo, Kind::B, 0, 1, 0, Cat::None, { "Off", "On" });
        add (id + "Stereo", n + "Stereo Phase", Group::Lfo, Kind::F, 0, 1, 0, Cat::Mod);
    }
    for (int l = 0; l < kNumLfos; ++l) for (int i = 0; i < kLfoShape; ++i)
        add ("lfo" + std::to_string (l + 1) + "Shape" + std::to_string (i + 1), "LFO " + std::to_string (l + 1) + " Shape " + std::to_string (i + 1),
             Group::LfoShape, Kind::F, -1, 1, std::sin (2 * kPi * (float) i / kLfoShape), Cat::None);
    const auto srcs = split ("Off|LFO 1|LFO 2|LFO 3|LFO 4|Mod Env|Amp Env|Velocity|Key Track|Mod Wheel|Pressure|MPE Slide|Pitch Bend|Note Random|Random Gen");
    std::vector<std::string> dsts; for (auto& d : modDests()) dsts.push_back (d.name);
    for (int s = 0; s < kNumSlots; ++s)
    {
        const auto i = std::to_string (s + 1);
        add ("mod" + i + "Src", "Mod " + i + " Source",      Group::Matrix, Kind::C, 0, (float) srcs.size() - 1, 0, Cat::None, srcs);
        add ("mod" + i + "Dst", "Mod " + i + " Destination", Group::Matrix, Kind::C, 0, (float) dsts.size() - 1, 0, Cat::None, dsts);
        add ("mod" + i + "Amt", "Mod " + i + " Depth",       Group::Matrix, Kind::F, -1, 1, 0, Cat::None);
    }
    for (int i = 0; i < 8; ++i)
        add ("arpCustom" + std::to_string (i + 1), "Arp Custom " + std::to_string (i + 1), Group::ArpCustom, Kind::I, 0, 8, (float) (i % 4 + 1), Cat::None);
    for (int s = 0; s < kSteps; ++s)
    {
        const auto i = std::to_string (s + 1); const auto n = "Step " + i + " "; const auto id = "st" + i;
        auto f = [&] (const char* a, const char* b, float lo, float hi, float d) { add (id + a, n + b, Group::SeqStep, Kind::F, lo, hi, d, Cat::None); };
        add (id + "On", n + "On", Group::SeqStep, Kind::B, 0, 1, s % 4 == 0 ? 1.0f : 0.0f, Cat::None, { "Off", "On" });
        f ("Vel", "Velocity", 0, 1, 0.8f); f ("Gate", "Gate Length", 0.05f, 1, 0.6f);
        add (id + "Acc", n + "Accent", Group::SeqStep, Kind::B, 0, 1, 0, Cat::None, { "Off", "On" });
        f ("Prob", "Probability", 0, 1, 1);
        add (id + "Pitch", n + "Pitch Offset", Group::SeqStep, Kind::I, -24, 24, 0, Cat::None);
        add (id + "Rat", n + "Ratchet", Group::SeqStep, Kind::I, 1, 8, 1, Cat::None);
        f ("Bow", "Bow Pressure", -1, 1, 0); f ("Strike", "Strike Intensity", -1, 1, 0); f ("Water", "Water Movement", -1, 1, 0);
        f ("Inharm", "Inharmonicity", -1, 1, 0); f ("Dens", "Resonance Density", -1, 1, 0); f ("Morph", "Spectral Morph", -1, 1, 0); f ("Inst", "Instability", -1, 1, 0);
    }
    return v;
}
const std::vector<ParamDef>& paramDefs() { static const auto d = build(); return d; }
int findParam (const std::string& id)
{
    static const auto m = [] { std::unordered_map<std::string, int> r; int i = 0; for (auto& d : paramDefs()) r[d.id] = i++; return r; }();
    auto it = m.find (id); return it == m.end() ? -1 : it->second;
}
void fillDefaults (float* v) { int i = 0; for (auto& d : paramDefs()) v[i++] = d.def; }
}
