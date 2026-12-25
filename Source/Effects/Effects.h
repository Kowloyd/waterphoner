#pragma once
#include "../Parameters/Parameters.h"
#include <vector>
#include <complex>
namespace wp
{
struct DelayLine
{
    std::vector<float> b; int mask = 0, w = 0;
    void prepare (int maxLen) { int n = 1; while (n < maxLen + 4) n <<= 1; b.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
    void push (float v) { b[(size_t) w] = v; w = (w + 1) & mask; }
    float at (int d) const { return b[(size_t) ((w - 1 - d) & mask)]; }
    float read (float d) const { d = clampv (d, 0.0f, (float) (mask - 2)); const int i = (int) d; return lerp (at (i), at (i + 1), d - (float) i); }
};
// Topology-preserving state variable filter
struct Svf
{
    float a = 0, b = 0, g = 0.1f, k = 1, h = 1;
    void set (float hz, float q, float fs) { g = std::tan (kPi * clampv (hz, 10.0f, fs * 0.45f) / fs); k = 1 / q; h = 1 / (1 + g * (g + k)); }
    void tick (float x, float& lp, float& bp, float& hp) { hp = (x - (g + k) * a - b) * h; bp = g * hp + a; a = g * hp + bp; lp = g * bp + b; b = g * bp + lp; }
};
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {};
    void peak (float hz, float q, float db, float fs); void shelf (bool high, float hz, float db, float fs);
    float tick (float x, int ch) { const float y = b0 * x + z1[ch]; z1[ch] = b1 * x - a1 * y + z2[ch]; z2[ch] = b2 * x - a2 * y; return y; }
};
struct HalfBand2x      // short linear-phase half-band pair for the drive stage
{
    static constexpr int T = 23; float up[T] {}, dn[T] {}; static const float* taps();
    void upsample (float x, float* o); float down (const float* i);
};
struct Drive
{
    HalfBand2x hb[2]; float tone[2] {}, dc[2] {}, dcx[2] {};
    static float shapeSat (float x, float d) { const float g = 1 + d * d * 14; return std::tanh (x * g) / (0.35f + 0.65f * std::tanh (g)) / std::pow (g, 0.45f); }
    static float shapeDist (float x, float d) { const float g = 1 + d * d * 40; const float y = x * g + 0.12f * d; return std::sin (1.6f * std::tanh (y) + 0.5f * softBound (y * 2)) / std::pow (g, 0.35f); }
    void process (float* L, float* R, int n, const float* p, int os, float fs);
};
struct FreqShifter
{
    float z[2][2][4][2] {}, last[2] {}; double ph = 0;
    void process (float* L, float* R, int n, float hz, float mix, float fs);
};
struct ModFeedback
{
    DelayLine d[2]; float ph = 0, fb[2] {};
    void process (float* L, float* R, int n, const float* p, float fs);
};
struct ResonanceDelay
{
    DelayLine d[2]; Svf f[2]; float len = 0;
    void process (float* L, float* R, int n, const float* p, float bpm, float fs);
};
struct Fdn             // one 8-line feedback delay network, voiced three ways
{
    enum Type { Metallic, Hall, Infinite } type = Hall;
    DelayLine line[8], ap[2][2], pre[2]; float lp[8] {}, hp[8] {}, ph = 0, lenNow[8] {}, env = 0; float fs = 48000;
    void prepare (float sr, Type t); void clear();
    void process (const float* inL, const float* inR, float* wL, float* wR, int n, float size, float decay, float dark, bool hold);
};
struct SpectralFreeze
{
    using Cx = std::complex<float>;
    int N = 2048, hop = 512, pos = 0, cnt = 0; bool holding = false; int have = 0;
    std::vector<Cx> buf, tw; std::vector<float> inL, inR, outL, outR, win, magL, magR, phL, phR, dphL, dphR, prevL, prevR; std::vector<int> rev; Rng rng;
    void prepare (float fs); void clear(); void fft (Cx* a, bool inv);
    void frame (bool hold, float blur); void process (float* L, float* R, int n, float mix, bool hold, float blur);
};
struct GrainCloud      // ENGINE 7: grains cut from the instrument's own resonance
{
    struct G { bool on = false; float pos = 0, inc = 1, t = 0, dt = 0, gl = 0, gr = 0; };
    DelayLine d[2]; G g[48]; float next = 0, fbL = 0, fbR = 0; Rng rng; int live = 0;
    void prepare (float fs) { for (auto& x : d) x.prepare ((int) (fs * 4.2f)); clear(); }
    void clear() { for (auto& x : d) x.clear(); for (auto& x : g) x.on = false; next = 0; fbL = fbR = 0; live = 0; }
    void process (float* L, float* R, int n, const float* p, float fs, int maxGrains);
};
struct Spatializer
{
    DelayLine d[2]; float ph = 0, ap[2] {};
    void process (float* L, float* R, int n, float mix, float rate, float depth, float fs);
};
constexpr int kQualityOs (int q) { return q >= 2 ? 2 : 1; }
class EffectsChain
{
public:
    void prepare (float fs); void clear();
    void process (float* L, float* R, int n, const float* p, float bpm, int quality);
    void grains (float* L, float* R, int n, const float* p, int quality) { grain.process (L, R, n, p, fs, quality == 0 ? 12 : quality == 1 ? 24 : 48); }
private:
    void drive (float*, float*, int, const float*, int q); void tone (float*, float*, int, const float*);
    void moving (float*, float*, int, const float*); void space (float*, float*, int, const float*);
    float fs = 48000; Drive sat; Svf flt[2]; Biquad lo, mid, hi; FreqShifter fshift; ModFeedback mfb; ResonanceDelay rdel;
    Fdn metal, hall, inf; SpectralFreeze freeze; GrainCloud grain; Spatializer spat;
    static constexpr int kBlk = 64; float tL[kBlk], tR[kBlk], wL[kBlk], wR[kBlk], dL[kBlk], dR[kBlk];
};
}
