#pragma once
// ENGINE 4: reduced-order water model. The first sloshing mode of a round basin is two coupled damped
// oscillators (tilt along x and y). Every rod sees the surface height at its own angle, plus turbulence that
// travels round the basin and an optional chaotic (Lorenz) component. An approximation, not a fluid solver.
#include "../../Parameters/Parameters.h"
namespace wp
{
struct WaterProfile { float drive, turb, chaos, rate; };
constexpr WaterProfile kWater[6] = { { 0.06f, 0.05f, 0, 0.5f }, { 0.7f, 0.15f, 0, 0.45f }, { 1, 0.3f, 0, 1 },
                                     { 1, 1.4f, 0.15f, 1.5f }, { 0.6f, 0.7f, 1, 1.6f }, { 1.2f, 1, 0.7f, 2.7f } };
struct WaterMotion
{
    float x = 0, y = 0, vx = 0, vy = 0, phase = 0, lx = 1, ly = 1, lz = 20, tx = 0, ty = 0;
    alignas (64) float turb[kMaxRods] {}, h[kMaxRods] {};
    float hh[kMaxRods * 2] {};          // h stored twice so rotated reads stay contiguous
    float mean = 0;
    Rng rng;

    void reset (uint32_t seed)
    {
        rng.seed (seed);
        phase = rng.uni(); x = 0.4f * rng.bi(); y = 0.4f * rng.bi(); vx = vy = tx = ty = mean = 0;
        lx = 1 + 4 * rng.bi(); ly = 1 + 4 * rng.bi(); lz = 20 + 4 * rng.bi();
        for (int i = 0; i < kMaxRods; ++i) turb[i] = h[i] = hh[i] = hh[i + kMaxRods] = 0;
    }
    void kick (float v) { const float a = rng.uni() * 2 * kPi; vx += v * std::cos (a); vy += v * std::sin (a); }   // strikes disturb the water

    void update (const float* p, int rods, float dt)
    {
        const auto& pr = kWater[clampv ((int) p[P::watProf], 0, 5)];
        const float w = 2 * kPi * p[P::watSpeed] * pr.rate, move = p[P::watMove], dir = p[P::watDir];
        const float sq = std::sqrt (dt);
        // forcing: rotating (direction) or rocking push + random gusts, all in units of w so amplitude is rate independent
        phase += p[P::watSpeed] * pr.rate * 0.93f * dt; phase -= std::floor (phase);
        const float fx = std::cos (2 * kPi * phase), fy = std::sin (2 * kPi * phase) * dir + 0.35f * std::sin (2 * kPi * phase * 1.0f + 0.7f) * (1 - std::fabs (dir));
        const float gust = p[P::watRand] * move * 1.4f * std::min (1.0f, pr.drive);
        const float z = 0.16f;           // damping ratio
        const float steps = std::max (1.0f, std::ceil (w * dt * 4)); const float d = dt / steps;
        const float drive = pr.drive * move * 0.42f * w * w;
        for (int s = 0; s < (int) steps; ++s)
        {
            vx += d * (drive * fx - w * w * x - 2 * z * w * vx); vy += d * (drive * fy - w * w * y - 2 * z * w * vy);
            x += d * vx; y += d * vy;
        }
        vx += gust * w * std::sqrt (w) * sq * rng.bi(); vy += gust * w * std::sqrt (w) * sq * rng.bi();
        x = clampv (x, -2.0f, 2.0f); y = clampv (y, -2.0f, 2.0f); vx = clampv (vx, -4 * w, 4 * w); vy = clampv (vy, -4 * w, 4 * w);
        float cx = 0;
        if (pr.chaos > 0)
        {
            float t = std::min (0.02f, dt * p[P::watSpeed] * pr.rate * 1.3f) * 0.5f;
            for (int s = 0; s < 2; ++s) { const float a = 10 * (ly - lx), b = lx * (28 - lz) - ly, c = lx * ly - 2.6667f * lz; lx += t * a; ly += t * b; lz += t * c; }
            lx = clampv (lx, -30.0f, 30.0f); ly = clampv (ly, -40.0f, 40.0f); lz = clampv (lz, 0.0f, 60.0f);
            cx = lx * 0.05f * pr.chaos * move;
        }
        const float ta = 1 - std::exp (-dt * w * 1.6f), tg = p[P::watTurb] * pr.turb * move * 1.5f / std::sqrt (std::max (ta, 1.0e-6f)) * std::sqrt (2.0f) ;
        const float sm = 1 - std::exp (-dt / (0.002f + 0.35f * p[P::watSmooth] * p[P::watSmooth]));
        float sum = 0;
        for (int r = 0; r < kMaxRods; ++r)
        {
            const float th = 2 * kPi * (float) (r % std::max (1, rods)) / (float) std::max (1, rods);
            turb[r] += ta * (tg * rng.bi() - turb[r]);
            const float target = clampv (x * std::cos (th) + y * std::sin (th) + turb[r] + cx * std::cos (th * 2 + lz * 0.1f), -1.5f, 1.5f);
            h[r] += sm * (target - h[r]); hh[r] = hh[r + kMaxRods] = h[r]; sum += h[r];
        }
        mean = sum / kMaxRods;
    }
};
}
