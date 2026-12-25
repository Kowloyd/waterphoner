#pragma once
// ENGINE 6: rod-to-rod network. Linear coupling is a symmetric spring matrix acting on displacement, so it only
// moves energy around. Anything that can add energy passes through softBound() and the voice energy governor.
#include "../../Parameters/Parameters.h"
namespace wp
{
struct ResonanceNetwork
{
    int mode = 1; int partner[kMaxRods] {}; float sign[kMaxRods] {};
    float kSpring = 0, kColl = 0, kModal = 0, kFb = 0;
    void seed (uint32_t s, int rods)      // random mode: an involution (partner[partner[r]] == r) keeps the matrix symmetric
    {
        for (int r = 0; r < kMaxRods; ++r) { partner[r] = r; sign[r] = 1; }
        for (int r = 0; r < rods; ++r)
        {
            if (partner[r] != r) continue;
            const int q = (int) (hash01 ((uint32_t) r + 300u, s) * 0.9999f * (float) rods);
            if (q != r && partner[q] == q) { partner[r] = q; partner[q] = r; sign[r] = sign[q] = hash01 ((uint32_t) r, s + 5) > 0.5f ? 1.0f : -1.0f; }
        }
    }
    // wMin = angular frequency per sample of the lowest rod mode. A spring stiffer than the rod itself would turn the
    // oscillator into an exponential, so every stiffness is expressed as a fraction of wMin.
    void update (const float* p, float fs, float wMin, float loss, float waterMul, float rnd)
    {
        mode = (int) p[P::netMode];
        const float n = 48000.0f / fs, inst = std::max (0.0f, 1 + p[P::netInst] * 1.2f * rnd) * waterMul;
        kSpring = mode == 0 ? 0 : wMin * 0.20f * std::min (1.0f, p[P::netCpl] * p[P::netCpl] * inst);
        kColl   = 0.45f * wMin * p[P::netColl];
        kModal  = 0.02f * p[P::netModal] * p[P::netModal] * n;
        kFb     = 1.5f * loss * p[P::netFb] * p[P::netFb] * inst;
    }
    // d = displacement per rod, v = velocity per rod, out = force added to each rod
    template <int N> void tick (const float* d, const float* v, float* out, int rods) const
    {
        alignas (64) float nb[N], nv[N];
        if (mode == 1)
        {
            nb[0] = nv[0] = 0; for (int r = 1; r < N; ++r) { nb[r] = d[r - 1]; nv[r] = v[r - 1]; }
            for (int r = 0; r < N - 1; ++r) { nb[r] += d[r + 1]; nv[r] += v[r + 1]; }
        }
        else if (mode == 2)
        {
            float s = 0, q = 0; for (int r = 0; r < N; ++r) { s += d[r]; q += v[r]; }
            const float g = 2.0f / (float) std::max (2, rods);
            for (int r = 0; r < N; ++r) { nb[r] = (s - d[r]) * g; nv[r] = (q - v[r]) * g; }
        }
        else if (mode == 3) for (int r = 0; r < N; ++r) { const int j = partner[r]; const bool ok = j < N; nb[r] = ok ? sign[r] * d[j] : 0; nv[r] = ok ? sign[r] * v[j] : 0; }
        else for (int r = 0; r < N; ++r) { nb[r] = 0; nv[r] = v[r]; }
        for (int r = 0; r < N; ++r)
            out[r] += kSpring * nb[r] + kFb * softBound (6 * nv[r]) + kModal * softBound (4 * v[r] * v[r]);
        if (kColl > 0)          // neighbouring rods touch when they swing far enough: a one-sided contact spring
            for (int r = 0; r + 1 < std::min (N, rods); ++r)
            {
                const float over = std::max (0.0f, d[r] - d[r + 1] - 0.10f);
                const float f = kColl * softBound (over * 6) * 0.25f; out[r] -= f; out[r + 1] += f;
            }
    }
};
}
