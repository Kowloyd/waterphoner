#pragma once
#include "../Parameters/Parameters.h"
namespace wp
{
struct Adsr
{
    enum Stage { Idle, Attack, Decay, Sustain, Release } stage = Idle; float v = 0;
    void start (bool fromZero) { if (fromZero) v = 0; stage = Attack; }
    void release() { if (stage != Idle) stage = Release; }
    float update (float a, float d, float s, float r, float dt)
    {
        switch (stage)
        {
            case Attack:  v += dt / std::max (a, dt); if (v >= 1) { v = 1; stage = Decay; } break;
            case Decay:   v += (s - v) * (1 - std::exp (-dt * 4 / d)); if (std::fabs (v - s) < 1.0e-3f) stage = Sustain; break;
            case Sustain: v += (s - v) * (1 - std::exp (-dt * 30)); break;
            case Release: v *= std::exp (-dt * 5 / r); if (v < 1.0e-4f) { v = 0; stage = Idle; } break;
            default: break;
        }
        return v;
    }
};

// Stateless LFO: value depends only on (settings, cycles elapsed), so host-synced and per-voice phases stay exact.
struct Lfo
{
    static float shape (int wave, double cyc, int lfo, const float* all)
    {
        const double fl = std::floor (cyc); const float t = (float) (cyc - fl); const auto n = (uint32_t) (int64_t) fl;
        const auto id = (uint32_t) lfo + 11u;
        switch (wave)
        {
            case 0: return std::sin (2 * kPi * t);
            case 1: return t < 0.25f ? 4 * t : t < 0.75f ? 2 - 4 * t : 4 * t - 4;
            case 2: return t < 0.5f ? 1.0f : -1.0f;
            case 3: return 2 * t - 1;
            case 4: return 1 - 2 * t;
            case 5: return t < 0.18f ? 1.0f : -1.0f;
            case 6: { const auto q = (uint32_t) (t * 4); const float a = hashBi (n * 4 + q, id), b = hashBi (n * 4 + q + 1, id); return lerp (a, b, t * 4 - (float) q); }   // fast wandering
            case 7: return hashBi (n, id);
            case 8: { const float u = t * t * (3 - 2 * t); return lerp (hashBi (n, id), hashBi (n + 1, id), u); }
            default: { const float q = t * kLfoShape; const int i = (int) q; const float f = q - (float) i, u = f * f * (3 - 2 * f);
                       return lerp (all[shapeP (lfo, i % kLfoShape)], all[shapeP (lfo, (i + 1) % kLfoShape)], u); }
        }
    }
    // clock = free-running cycles of LFO l; start = value of clock at note-on; age = note age in seconds
    static float value (const float* all, int l, double clock, double start, float age, float extraPhase)
    {
        const float* p = all + lfoP (l, 0);
        if (p[lfDepth] <= 0) return 0;
        double c = clock - (p[lfRetrig] > 0.5f ? start : 0.0) + p[lfPhase] + extraPhase;
        const float a = age - p[lfDelay]; if (a < 0) return 0;
        const float fade = p[lfFade] > 0.001f ? std::min (1.0f, a / p[lfFade]) : 1.0f;
        return shape ((int) p[lfWave], c, l, all) * p[lfDepth] * fade;
    }
};

struct ParamInfo { float min, max, logSpan; bool isLog, isFloat; };
const ParamInfo* paramInfo();
// Depth of +-1 sweeps the whole range of the destination, in its natural (linear or logarithmic) scale.
inline void modulate (float* v, int param, float amt)
{
    const auto& i = paramInfo()[param];
    v[param] = clampv (i.isLog ? v[param] * std::exp (amt * i.logSpan) : v[param] + amt * (i.max - i.min), i.min, i.max);
}
constexpr int kExprParam[12] = { -1, P::bowPress, P::bowSpeed, P::strForce, P::watAmt, P::watMove, P::inharm, P::specDens, P::insDrift, P::insAmt, P::morph, P::fbAmt };
}
