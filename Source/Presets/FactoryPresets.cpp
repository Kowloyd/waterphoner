#include "FactoryPresets.h"
#include <locale>
#include <sstream>
namespace wp
{
static const char* const kBank[][2] = {
#define CAT(n) { "@", n },
#define P(s)   { s, "" },
#include "FactoryBank.inc"
#undef CAT
#undef P
};
static const float kTrim[] = {
#include "FactoryTrims.inc"
};
static const char* baseSettings (char b)
{
    switch (b)
    {
        case 'S': return "bowLvl=0 strLvl=.85 numRods=14 rodSpread=.65 rodPart=.55 watAmt=.5 aSus=1 rhMix=.25";
        case 'R': return "bowLvl=0 rubLvl=.85 numRods=14 rodSpread=.65 rodPart=.55 watAmt=.5 rhMix=.3 aAtk=.3 aRel=.6";
        case 'P': return "bowLvl=0 plkLvl=.9 numRods=12 rodSpread=.6 rodPart=.6 watAmt=.5 rhMix=.3";
        case 'M': return "bowLvl=.7 strLvl=.7 numRods=14 rodSpread=.65 rodPart=.6 watAmt=.55 rhMix=.3";
        case 'X': return "bowLvl=0 rubLvl=.6 plkLvl=.8 numRods=14 rodSpread=.7 rodPart=.6 watAmt=.6 rhMix=.35";
        default:  return "bowLvl=.85 numRods=14 rodSpread=.65 rodPart=.62 bowPos=.7 watAmt=.5 rhMix=.25";
    }
}
static float num (const std::string& s, bool& ok) { std::istringstream i (s); i.imbue (std::locale::classic()); float v = 0; i >> v; ok = ! i.fail(); return v; }

// Settings mini-language: id=value | mN=source>destination:depth | seq=pitch,.,... | prob= | ratchet=1 | inlane=1
static std::string applySettings (const std::string& text, float* v)
{
    static const std::map<std::string, int> src { { "lfo1", msLfo1 }, { "lfo2", msLfo2 }, { "lfo3", msLfo3 }, { "lfo4", msLfo4 }, { "env", msModEnv }, { "amp", msAmpEnv }, { "vel", msVel }, { "key", msKey }, { "wheel", msWheel }, { "press", msPress }, { "slide", msSlide }, { "bend", msBend }, { "rnd", msNoteRnd }, { "gen", msRandGen } };
    std::string err; std::istringstream in (text); std::string tok;
    while (in >> tok)
    {
        const auto eq = tok.find ('='); const auto key = tok.substr (0, eq), val = tok.substr (eq + 1); bool ok = true;
        if (key.size() == 2 && key[0] == 'm' && std::isdigit (key[1]) && val.find ('>') != std::string::npos)
        {
            const auto g = val.find ('>'), c = val.find (':'); const int slot = key[1] - '1'; const auto s = src.find (val.substr (0, g)); const int target = findParam (val.substr (g + 1, c - g - 1)); const float amt = num (val.substr (c + 1), ok);
            int d = -1; for (size_t i = 1; i < modDests().size(); ++i) if (modDests()[i].param == target) d = (int) i;
            if (amt == 0) continue;
            if (s == src.end() || d < 0 || ! ok) { err += tok + " "; continue; }
            v[slotP (slot, sfSrc)] = (float) s->second; v[slotP (slot, sfDst)] = (float) d; v[slotP (slot, sfAmt)] = amt;
        }
        else if (key == "seq")
        {
            std::istringstream l (val); std::string x; int i = 0; while (std::getline (l, x, ',') && i < kSteps) { v[stepP (i, stOn)] = x == "." ? 0.0f : 1.0f; if (x != ".") v[stepP (i, stPitch)] = num (x, ok); ++i; } if (i != kSteps) err += "seq-length ";
        }
        else if (key == "prob")    for (int i = 0; i < kSteps; ++i) v[stepP (i, stProb)] = num (val, ok);
        else if (key == "ratchet") for (int i = 0; i < kSteps; ++i) { v[stepP (i, stRatchet)] = i % 5 == 3 ? 3.0f : i % 7 == 6 ? 2.0f : 1.0f; v[stepP (i, stAcc)] = i % 4 == 0; }
        else if (key == "inlane")  for (int i = 0; i < kSteps; ++i) { v[stepP (i, stInharm)] = -0.5f + 0.065f * (float) i; v[stepP (i, stDens)] = 0.4f * std::sin ((float) i); v[stepP (i, stBow)] = (i % 3 == 0) ? 0.35f : 0.0f; }
        else
        {
            const int p = findParam (key); const float x = num (val, ok); if (p < 0 || ! ok) { err += tok + " "; continue; }
            const auto& d = paramDefs()[(size_t) p]; if (x < d.min - 1e-5f || x > d.max + 1e-5f) err += tok + "(range) "; v[p] = clampv (x, d.min, d.max);
        }
    }
    return err;
}
const std::vector<FactoryPreset>& factoryPresets()
{
    static const auto list = [] {
        std::vector<FactoryPreset> o; std::string cat; std::vector<float> tmp ((size_t) kNumParams);
        for (auto& row : kBank)
        {
            if (row[0][0] == '@') { cat = row[1]; continue; }
            const std::string s = row[0]; const auto a = s.find ('|'), b = s.find ('|', a + 1), c = s.find ('|', b + 1);
            FactoryPreset p { s.substr (0, a), cat, s.substr (a + 1, b - a - 1), std::string (baseSettings (s[b + 1])) + " " + s.substr (c + 1), "" };
            fillDefaults (tmp.data()); p.errors = applySettings (p.settings, tmp.data()); o.push_back (p);
        }
        return o; }();
    return list;
}
void applyPreset (const FactoryPreset& p, float* v)
{
    fillDefaults (v); applySettings (p.settings, v); const auto i = (size_t) (&p - factoryPresets().data()); if (i < std::size (kTrim)) v[trim] = kTrim[i];
}
std::string serialise (const float* v, const std::string& name, const std::string& cat, const std::string& tags)
{
    std::ostringstream o; o.imbue (std::locale::classic()); o.precision (9); o << "WATERPHONE 1\nname=" << name << "\ncategory=" << cat << "\ntags=" << tags << "\n";
    int i = 0; for (auto& d : paramDefs()) o << d.id << '=' << v[i++] << '\n';
    return o.str();
}
bool deserialise (const std::string& t, float* v, PresetText& info)
{
    std::istringstream in (t); std::string l; if (! std::getline (in, l) || l.rfind ("WATERPHONE", 0) != 0) return false; fillDefaults (v);
    while (std::getline (in, l))
    {
        if (! l.empty() && l.back() == '\r') l.pop_back();
        const auto e = l.find ('='); if (e == std::string::npos) continue; const auto k = l.substr (0, e), x = l.substr (e + 1);
        if (k == "name") info.name = x; else if (k == "category") info.category = x; else if (k == "tags") info.tags = x;
        else { const int p = findParam (k); bool ok = false; const float f = num (x, ok); if (p >= 0 && ok && std::isfinite (f)) { const auto& d = paramDefs()[(size_t) p]; v[p] = clampv (f, d.min, d.max); } }
    }
    return true;
}
}
