#pragma once
// ENGINE 5: turns ideal bar partials into the final modal distribution (log2 frequency offsets + weights).
#include "../../Parameters/Parameters.h"
namespace wp
{
// (beta_n L) for a clamped-free Euler-Bernoulli bar: roots of cos(x)cosh(x) = -1.
constexpr float kBeta[kMaxModes] = { 1.875104f, 4.694091f, 7.854757f, 10.995541f, 14.137168f, 17.278760f, 20.420352f, 23.561945f, 26.703538f, 29.845130f };

struct InharmonicSpectrum
{
    // log2 ratio of partial m to partial 0. thickRatio = d / L.
    static void partials (const float* p, float thickRatio, float* lf)
    {
        const float exponent = 1.0f + 0.5f * p[P::specStr] - 0.5f * p[P::specCmp];
        const float gamma = std::exp2 (p[P::specDist] * 2.0f - 1.0f);
        const auto shear = [&] (float beta) { const float q = beta * thickRatio * 0.5f; return 1.0f / std::sqrt (1.0f + q * q); };  // Timoshenko-style lowering
        const float s0 = shear (kBeta[0]);
        for (int m = 0; m < kMaxModes; ++m)
        {
            const float bar = std::log2 ((kBeta[m] * kBeta[m]) / (kBeta[0] * kBeta[0]) * shear (kBeta[m]) / s0);
            lf[m] = lerp (std::log2 ((float) m + 1.0f), bar, p[P::inharm]) * exponent;
        }
        const float top = std::max (0.01f, lf[kMaxModes - 1]);
        for (int m = 1; m < kMaxModes; ++m) lf[m] = top * std::pow (std::max (0.0f, lf[m] / top), gamma);
    }
    // Clustering, detuning, dispersion and sync act on the absolute offset of rod r / partial m.
    static float place (const float* p, float lf, int r, int m, uint32_t seed)
    {
        if (r == 0 && m == 0) return lf;
        const float h = hashBi ((uint32_t) (r * 31 + m), seed + 77);
        lf += p[P::specDet] * h / 12.0f + p[P::specDisp] * 0.10f * (float) m * hashBi ((uint32_t) r + 500u, seed);
        lf = lerp (lf, std::round (lf / 1.5f) * 1.5f + 0.03f * h, p[P::specClus] * 0.95f);
        if (p[P::netSync] > 0.0f && lf > -3.0f)   // partial synchronisation: pull towards simple ratios of the root rod
            lf = lerp (lf, std::log2 (std::max (0.5f, std::round (std::exp2 (lf) * 2.0f) * 0.5f)), p[P::netSync]);
        return lf;
    }
    static float density (const float* p, int r, int m, int modes, uint32_t seed)
    {
        if (r == 0 && m == 0) return 1.0f;
        const float order = 0.40f * (float) m / (float) modes + 0.75f * hash01 ((uint32_t) (r * 17 + m * 5), seed + 9);
        return clamp01 ((p[P::specDens] * 1.2f - order) * 6.0f + 0.15f);
    }
};
}
