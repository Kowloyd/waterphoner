#include "Randomiser.h"
#include "../Core/Engine.h"
namespace wp
{
void randomise (float* v, uint32_t cats, float amount, const bool* locks, uint32_t seed)
{
    Rng r; r.seed (seed); const auto& defs = paramDefs();
    auto on = [&] (Cat c) { return (cats >> (int) c & 1u) != 0; };
    auto put = [&] (int p, float x) { if (! (locks && locks[p])) v[p] = clampv (defs[(size_t) p].discrete() ? std::round (x) : x, defs[(size_t) p].min, defs[(size_t) p].max); };
    for (int p = 0; p < kNumParams; ++p)
    {
        const auto& d = defs[(size_t) p]; if (d.cat == Cat::None || ! on (d.cat) || (locks && locks[p])) continue;
        const float cur = d.toNorm (v[p]), t = r.uni(), pull = 0.25f * d.toNorm (d.def);     // light pull towards the designed centre keeps results playable
        if (d.discrete()) { if (r.uni() < amount) v[p] = d.fromNorm (r.uni()); }
        else v[p] = d.fromNorm (lerp (cur, 0.75f * t + pull, amount));
    }
    if (on (Cat::Exc))
    {   // choose one or two exciters rather than a bit of everything
        const int lv[4] = { P::bowLvl, P::strLvl, P::rubLvl, P::plkLvl }; const int a = (int) (r.uni() * 3.999f), b = r.uni() < 0.35f ? (int) (r.uni() * 3.999f) : a;
        if (amount > 0.35f) for (int i = 0; i < 4; ++i) put (lv[i], i == a ? 0.85f : i == b ? 0.5f : 0.0f);
        v[P::bowPress] = (locks && locks[P::bowPress]) ? v[P::bowPress] : std::max (0.2f, v[P::bowPress]);
    }
    if (on (Cat::Rod)) { put (P::numRods, std::max (2.0f, v[P::numRods])); put (P::rodDecay, clampv (v[P::rodDecay], 1.0f, 25.0f)); }
    if (on (Cat::Spc)) { put (P::specDens, std::max (0.25f, v[P::specDens])); if (v[P::specStr] > 0.5f && v[P::specCmp] > 0.5f) put (P::specCmp, 0); if (r.uni() > 0.25f * amount) put (P::netSync, 0); }
    if (on (Cat::Xpr)) { put (P::fbAmt, r.uni() < 0.4f ? 0.7f * r.uni() * amount : 0.0f); put (P::morphAmt, r.uni() < 0.35f ? r.uni() * amount : 0.0f); put (P::insAmt, 0.5f * r.uni() * amount); put (P::grMix, r.uni() < 0.35f ? 0.7f * r.uni() * amount : 0.0f); }
    if (on (Cat::Mod))
    {
        constexpr int musical[] = { 4, 5, 6, 10, 12, 13, 14, 17 };      // indices into modDests()
        const int n = 1 + (int) (r.uni() * 3.0f * amount); for (int s = 0; s < 4; ++s) { put (slotP (s, sfSrc), s < n ? (float) (1 + (int) (r.uni() * 4.99f)) : 0.0f); put (slotP (s, sfDst), (float) musical[(int) (r.uni() * 7.99f)]); put (slotP (s, sfAmt), 0.45f * r.bi() * amount); }
        for (int l = 0; l < kNumLfos; ++l) put (lfoP (l, lfRate), std::min (8.0f, v[lfoP (l, lfRate)]));
    }
    if (on (Cat::Fx))
    {
        for (int m : { P::satMix, P::disMix, P::flMix, P::fsMix, P::mfMix, P::dlMix, P::rmMix, P::irMix, P::spMix }) put (m, r.uni() < 0.22f + 0.2f * amount ? 0.6f * r.uni() : 0.0f);
        put (P::rhMix, 0.1f + 0.45f * r.uni()); for (int m : { P::eqLow, P::eqMid, P::eqHigh }) put (m, 5 * r.bi() * amount); put (P::width, 0.8f + 0.5f * r.uni()); put (P::flCut, std::max (500.0f, v[P::flCut])); put (P::dlFb, std::min (0.75f, v[P::dlFb]));
    }
}
bool autoLevel (float* v)
{
    auto e = std::make_unique<Engine>(); const int fs = 48000, n = (int) (fs * 2.5f); std::vector<float> l ((size_t) n), r ((size_t) n), p (v, v + kNumParams);
    p[P::trim] = 0; p[P::master] = 0; p[P::sqRun] = 0; p[P::sync] = 1; p[P::quality] = 1;
    float t = 0;
    for (int it = 0; it < 2; ++it)
    {
        p[P::trim] = t; e->prepare (fs); const Event on[2] = { { Event::NoteOn, 0, 1, 48, 0.8f }, { Event::NoteOn, 0, 1, 55, 0.8f } };
        for (int i = 0; i < n; i += 500) e->process (p.data(), l.data() + i, r.data() + i, 500, on, i == 0 ? 2 : 0, {});
        float best = 0, pk = 0; for (int i = 0; i + 9600 <= n; i += 4800) { double s = 0; for (int k = i; k < i + 9600; ++k) { s += (double) l[(size_t) k] * l[(size_t) k] + (double) r[(size_t) k] * r[(size_t) k]; pk = std::max (pk, std::fabs (l[(size_t) k])); } best = std::max (best, (float) std::sqrt (s / 19200)); }
        if (best < 2.0e-4f) return false;
        t = clampv (t + std::min (20 * std::log10 (0.14f / best), 20 * std::log10 (0.68f / std::max (1.0e-4f, pk))), -36.0f, 24.0f);
    }
    v[P::trim] = t; return true;
}
void randomiseMusically (float* v, uint32_t cats, float amount, const bool* locks, uint32_t seed)
{
    const std::vector<float> orig (v, v + kNumParams);
    for (uint32_t k = 0; k < 6; ++k) { std::copy (orig.begin(), orig.end(), v); randomise (v, cats, amount, locks, seed + k * 7919u); if (autoLevel (v)) return; }
    std::copy (orig.begin(), orig.end(), v);
}
void randomisePattern (float* v, uint32_t seed)
{
    Rng r; r.seed (seed); constexpr int scale[] = { 0, 0, 0, 3, 5, 7, 7, 10, 12, 1, -5, -12 };
    for (int s = 0; s < kSteps; ++s)
    {
        float* q = v + stepP (s, 0); const bool strong = s % 4 == 0;
        q[stOn] = r.uni() < (strong ? 0.85f : 0.42f); q[stVel] = 0.45f + 0.5f * r.uni(); q[stGate] = 0.2f + 0.75f * r.uni(); q[stAcc] = r.uni() < (strong ? 0.4f : 0.1f); q[stProb] = r.uni() < 0.25f ? 0.6f : 1.0f;
        q[stPitch] = (float) scale[(int) (r.uni() * 11.99f)]; q[stRatchet] = r.uni() < 0.1f ? 2.0f + (float) (r.next() % 2) : 1.0f;
        for (int k = stBow; k <= stInst; ++k) q[k] = r.uni() < 0.3f ? 0.5f * r.bi() : 0.0f;
    }
}
}
