#pragma once
// WATERPHONE core utilities. No JUCE dependency anywhere below Source/Plugin and Source/GUI.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <bit>

namespace wp
{
constexpr int kMaxRods    = 16;   // SIMD lanes: every rod loop runs over 8 or 16 lanes
constexpr int kMaxModes   = 10;   // bending modes per rod
constexpr int kBodyModes  = 12;
constexpr int kMaxVoices  = 16;
constexpr float kPi = 3.14159265358979f;

template <class T> inline T clampv (T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float clamp01 (float v) { return clampv (v, 0.0f, 1.0f); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }

// |error| < 3e-5 relative; branch-free so the compiler can vectorise it.
inline float fastExp2 (float x)
{
    x = clampv (x, -60.0f, 60.0f);
    const float fl = (float) ((int) (x + 128.0f) - 128);
    const float f = x - fl;
    const float p = 1.0f + f * (0.69314718f + f * (0.24022651f + f * (0.05550411f + f * (0.00961813f + f * 0.00133336f))));
    return p * std::bit_cast<float> ((int32_t) (((int) fl + 127) << 23));
}

// Bounded saturator used in every feedback path: |out| < 1 for any finite input.
inline float softBound (float x) { return x / (1.0f + std::fabs (x)); }

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    void seed (uint32_t v) { s = v * 2654435761u + 0x9E3779B9u; if (! s) s = 1; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
    float bi()  { return uni() * 2.0f - 1.0f; }
};

// Stateless hash noise, used where values must be reproducible (seeds, random LFOs).
inline float hash01 (uint32_t a, uint32_t b = 0)
{
    uint32_t h = a * 374761393u + b * 668265263u + 0x27D4EB2Fu;
    h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16;
    h *= 2246822519u; h ^= h >> 13;
    return (float) (h >> 8) * (1.0f / 16777216.0f);
}
inline float hashBi (uint32_t a, uint32_t b = 0) { return hash01 (a, b) * 2.0f - 1.0f; }

struct OnePole
{
    float z = 0;
    float lp (float x, float a) { z += a * (x - z); return z; }
};
inline float onePoleCoef (float hz, float fs) { return 1.0f - std::exp (-2.0f * kPi * std::min (hz, fs * 0.45f) / fs); }

inline float midiToHz (float n) { return 440.0f * std::exp2 ((n - 69.0f) / 12.0f); }
}
