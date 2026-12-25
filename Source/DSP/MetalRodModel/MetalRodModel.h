#pragma once
// ENGINE 1: clamped-free metal bars. Produces modal data (frequency, decay, gain, pan) for a rod collection.
#include "../InharmonicSpectrum/InharmonicSpectrum.h"
namespace wp
{
struct Material { float youngGPa, density, loss, hfLoss, tilt; };
constexpr Material kMaterials[6] = {
    { 193, 8000, 1.00f, 1.00f,  0.00f },   // stainless
    { 200, 7850, 1.45f, 2.20f, -0.22f },   // dark steel
    { 193, 8000, 1.25f, 0.70f,  0.22f },   // thin
    { 193, 8000, 0.75f, 1.50f, -0.12f },   // thick
    { 210, 7700, 0.62f, 0.55f,  0.14f },   // hardened
    { 116, 4500, 0.40f, 0.35f,  0.30f } }; // experimental (titanium-like)

struct RodBank
{
    alignas (64) float lf  [kMaxModes][kMaxRods] {};   // log2 frequency relative to the note
    alignas (64) float dec [kMaxModes][kMaxRods] {};   // 1 / T60
    alignas (64) float gain[kMaxModes][kMaxRods] {};
    alignas (64) float panL[kMaxRods] {}, panR[kMaxRods] {};
    int rods = 1, modes = 1;

    static float layoutOffset (int layout, int r, int n, uint32_t seed)   // 0..~1, multiplied by spread
    {
        if (r == 0) return 0;
        const float t = (float) r / (float) std::max (1, n - 1);
        switch (layout)
        {
            case 0: return clamp01 (t * 0.9f + 0.12f * hashBi ((uint32_t) r, seed));        // hand-cut: graduated but uneven
            case 1: return t;
            case 2: return (float) (r / 2) / (float) std::max (1, n / 2) + ((r & 1) ? 0.006f : 0.0f);  // beating pairs
            case 3: return (float) (r % 3) * 0.42f + 0.025f * hash01 ((uint32_t) r, seed);
            case 4: { const float g = (float) r * 0.61803399f; return g - std::floor (g); }
            case 5: { constexpr float s[] = { 0, 7, 12, 3, 19, 14, 24, 10, 17, 26, 5, 22, 29, 31, 2, 34 }; return s[r] / 24.0f; }
            default: return hash01 ((uint32_t) r + 91u, seed);
        }
    }
    // Physical fundamental of a round clamped bar in Hz (used by tests and by un-locked pitch).
    static float barHz (float lengthM, float diamMm, float youngGPa, float density)
    {
        return kBeta[0] * kBeta[0] / (2 * kPi * lengthM * lengthM) * (diamMm * 0.001f * 0.25f) * std::sqrt (youngGPa * 1.0e9f / density);
    }
    void compute (const float* p, const float* allParams, float noteHz, int modeCount, int rodLimit)
    {
        rods = clampv ((int) p[P::numRods], 1, rodLimit); modes = modeCount;
        const auto& mat = kMaterials[clampv ((int) p[P::material], 0, 5)];
        const auto seed = (uint32_t) p[P::rodSeed];
        const int layout = (int) p[P::rodLayout];
        const float E = mat.youngGPa * p[P::rodStiff], rho = mat.density * p[P::rodDensity];
        float base = p[P::rodTune] / 12.0f;
        if (p[P::rodLock] < 0.5f)
            base += std::log2 (barHz (p[P::rodLength], p[P::rodThick], E, rho) / barHz (0.3f, 3, 193, 8000));
        const float slope = lerp (-0.95f, 0.95f, p[P::rodPart]) + mat.tilt;
        const float hf = (0.12f + 7.0f * p[P::rodDamp] * p[P::rodDamp]) * mat.hfLoss * std::pow (3.0f / p[P::rodThick], 0.35f);
        const float invT = mat.loss / p[P::rodDecay];
        const float rot = p[P::specRot] * (float) modes;
        const float bump = 0.9f * std::min (1.0f, 6 * p[P::specRot]);     // rotating emphasis, so rotation is audible on a flat spectrum too
        float lfm[kMaxModes];

        for (int r = 0; r < kMaxRods; ++r)
        {
            if (r >= rods) { for (int m = 0; m < kMaxModes; ++m) gain[m][r] = 0; panL[r] = panR[r] = 0; continue; }
            const float* e = allParams + rodP (r, 0);
            const float len = p[P::rodLength] * std::exp2 (-0.5f * 2.0f * p[P::rodSpread] * layoutOffset (layout, r, rods, seed) + 0.5f * e[rfLen]);
            const float thk = p[P::rodThick] * std::exp2 (e[rfThk]);
            const float off = 2.0f * std::log2 (p[P::rodLength] / len) + std::log2 (thk / p[P::rodThick]);   // f ~ d / L^2
            InharmonicSpectrum::partials (p, thk * 0.001f / len, lfm);
            const float lvl = e[rfLvl] * e[rfLvl];
            const float dampMul = std::exp2 (2.5f * e[rfDmp]) * invT;
            for (int m = 0; m < modes; ++m)
            {
                const float l = base + InharmonicSpectrum::place (p, off + lfm[m], r, m, seed);
                const float hz = noteHz * std::exp2 (l), k = hz / 4000.0f;
                lf[m][r]  = l;
                dec[m][r] = dampMul * (1.0f + hf * k * std::sqrt (k));
                float idx = (float) m + rot; while (idx >= (float) modes) idx -= (float) modes;
                gain[m][r] = lvl * std::exp2 (slope * idx) * (1 + bump * std::cos (2 * kPi * idx / (float) modes)) * InharmonicSpectrum::density (p, r, m, modes, seed);
            }
            const float pan = clampv (p[P::rodStereo] * std::sin (2.399963f * (float) r) + e[rfPan], -1.0f, 1.0f);
            panL[r] = std::cos ((pan + 1) * kPi * 0.25f); panR[r] = std::sin ((pan + 1) * kPi * 0.25f);
        }
    }
};
// Normalised mode shape of a clamped-free bar at x in 0..1 (1 = free tip).
inline float modeShape (int m, float x)
{
    const float b = kBeta[m], bx = b * x;
    const float e = std::exp (-b), c = std::cos (b), s = std::sin (b);
    const float den = 1 - e * e + 2 * e * s, sig = (1 + e * e + 2 * e * c) / den;   // (cosh+cos)/(sinh+sin), scaled by 2e^-b
    // cosh(bx) - sig*sinh(bx) with (1 - sig) expanded by hand: in floats the direct form cancels to nothing
    const float hyp = (s - c - e) / den * std::exp (bx - b) + 0.5f * (1 + sig) * std::exp (-bx);
    return 0.5f * (hyp - std::cos (bx) + sig * std::sin (bx));
}
}
