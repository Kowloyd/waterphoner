#include "Effects.h"
namespace wp
{
void Biquad::peak (float hz, float q, float db, float fs)
{
    const float A = std::pow (10.0f, db / 40), w = 2 * kPi * std::min (hz, fs * 0.45f) / fs, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al / A;
    b0 = (1 + al * A) / a0; b1 = -2 * c / a0; b2 = (1 - al * A) / a0; a1 = b1; a2 = (1 - al / A) / a0;
}
void Biquad::shelf (bool high, float hz, float db, float fs)
{
    const float A = std::pow (10.0f, db / 40), w = 2 * kPi * std::min (hz, fs * 0.45f) / fs, c = std::cos (w) * (high ? -1.0f : 1.0f), al = std::sin (w) * 0.70711f, r = 2 * std::sqrt (A) * al, sg = high ? -1.0f : 1.0f;
    const float a0 = (A + 1) + (A - 1) * c + r;
    b0 = A * ((A + 1) - (A - 1) * c + r) / a0; b1 = sg * 2 * A * ((A - 1) - (A + 1) * c) / a0; b2 = A * ((A + 1) - (A - 1) * c - r) / a0;
    a1 = sg * -2 * ((A - 1) + (A + 1) * c) / a0; a2 = ((A + 1) + (A - 1) * c - r) / a0;
}
const float* HalfBand2x::taps()
{
    static const std::array<float, T> t = [] {
        std::array<float, T> h {}; float s = 0;
        for (int i = 0; i < T; ++i) { const float x = (float) (i - T / 2); const float w = 0.42f + 0.5f * std::cos (2 * kPi * x / (T + 1)) + 0.08f * std::cos (4 * kPi * x / (T + 1));
            h[(size_t) i] = (x == 0 ? 0.5f : std::sin (kPi * x * 0.5f) / (kPi * x)) * w; s += h[(size_t) i]; }
        for (auto& v : h) v /= s;
        return h; }();
    return t.data();
}
void HalfBand2x::upsample (float x, float* o)
{
    const float* h = taps();
    for (int k = 0; k < 2; ++k)
    {
        std::memmove (up + 1, up, sizeof (float) * (T - 1)); up[0] = k == 0 ? 2 * x : 0;
        float s = 0; for (int i = 0; i < T; ++i) s += h[i] * up[i];
        o[k] = s;
    }
}
float HalfBand2x::down (const float* in)
{
    const float* h = taps(); std::memmove (dn + 2, dn, sizeof (float) * (T - 2)); dn[1] = in[0]; dn[0] = in[1];
    float s = 0; for (int i = 0; i < T; ++i) s += h[i] * dn[i];
    return s;
}
void Drive::process (float* L, float* R, int n, const float* p, int os, float fs)
{
    const float sm = p[P::satMix], sd = p[P::satDrv], dm = p[P::disMix], dd = p[P::disDrv];
    const float ta = onePoleCoef (600.0f * std::pow (25.0f, p[P::disTone]), fs);
    for (int ch = 0; ch < 2; ++ch)
    {
        float* x = ch ? R : L;
        for (int i = 0; i < n; ++i)
        {
            float u[2] {}; if (os == 2) hb[ch].upsample (x[i], u); else u[0] = x[i];
            float dry[2] = { u[0], u[1] };
            for (int k = 0; k < os; ++k)
            {
                if (sm > 0) u[k] = lerp (u[k], shapeSat (u[k], sd), sm);
                dry[k] = u[k]; if (dm > 0) u[k] = shapeDist (u[k], dd); else u[k] = 0;
            }
            float wet = u[0], d = dry[0];
            if (os == 2) { float mix[2] = { lerp (dry[0], u[0], dm), lerp (dry[1], u[1], dm) }; const float y = hb[ch].down (mix); tone[ch] += ta * (y - tone[ch]); x[i] = lerp (y, tone[ch], dm); }
            else { tone[ch] += ta * (wet - tone[ch]); x[i] = lerp (d, tone[ch], dm); }
            const float y = x[i] - dcx[ch] + 0.9995f * dc[ch]; dcx[ch] = x[i]; dc[ch] = y; x[i] = y;
        }
    }
}
void FreqShifter::process (float* L, float* R, int n, float hz, float mix, float fs)
{
    // Two 4-stage allpass chains (O. Niemitalo's coefficients) approximate a Hilbert pair.
    static constexpr float A[2][4] = { { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f }, { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f } };
    const double inc = hz / fs;
    for (int i = 0; i < n; ++i)
    {
        ph += inc; ph -= std::floor (ph); const float c = std::cos (2 * kPi * (float) ph), s = std::sin (2 * kPi * (float) ph);
        for (int ch = 0; ch < 2; ++ch)
        {
            float* x = ch ? R : L; float o[2];
            for (int b = 0; b < 2; ++b)
            {
                float v = x[i];
                for (int k = 0; k < 4; ++k)     // y[n] = a^2 (x[n] + y[n-2]) - x[n-2]
                {
                    auto& st = z[ch][b][k]; const float a2 = A[b][k] * A[b][k];
                    // st[0], st[1]: transposed two-sample state
                    const float y = a2 * v + st[0]; st[0] = st[1]; st[1] = a2 * y - v; v = y;
                }
                o[b] = v;
            }
            const float re = last[ch]; last[ch] = o[0]; const float im = o[1];
            x[i] = lerp (x[i], re * c + im * s, mix);
        }
    }
}
void ModFeedback::process (float* L, float* R, int n, const float* p, float fs)
{
    const float mix = p[P::mfMix], dep = p[P::mfDepth], g = p[P::mfFb], inc = p[P::mfRate] / fs;
    for (int i = 0; i < n; ++i)
    {
        ph += inc; if (ph >= 1) ph -= 1;
        for (int ch = 0; ch < 2; ++ch)
        {
            float* x = ch ? R : L; const float m = 0.5f + 0.5f * std::sin (2 * kPi * (ph + 0.25f * (float) ch));
            d[ch].push (x[i] + g * softBound (fb[1 - ch]) * 1.4f);
            const float w = d[ch].read (fs * (0.0012f + 0.011f * dep * m)); fb[ch] = w; x[i] = lerp (x[i], (x[i] + w) * 0.7f, mix);
        }
    }
}
void ResonanceDelay::process (float* L, float* R, int n, const float* p, float bpm, float fs)
{
    const float target = clampv (kDivBeats[(int) p[P::dlDiv]] * 60.0f / std::max (20.0f, bpm) * fs, 32.0f, fs * 3.9f);
    if (len == 0) len = target;
    const float mix = p[P::dlMix], g = p[P::dlFb], res = p[P::dlRes];
    for (int c = 0; c < 2; ++c) f[c].set (p[P::dlFreq] * (c ? 1.07f : 1.0f), 0.6f + 9 * res * res, fs);
    for (int i = 0; i < n; ++i)
    {
        len += 0.0004f * (target - len); float o[2];
        for (int c = 0; c < 2; ++c)
        {
            const float w = d[c].read (len * (c ? 0.985f : 1.0f)); float lp, bp, hp; f[c].tick (w, lp, bp, hp);
            o[c] = lerp (w, bp * f[c].k, res);                 // unity-peak band-pass keeps loop gain below 1
            if (std::fabs (o[c]) > 1.5f) o[c] = 1.5f * std::tanh (o[c] / 1.5f);
        }
        d[0].push (L[i] + g * o[1]); d[1].push (R[i] + g * o[0]);
        L[i] += mix * o[0] * (1 + res); R[i] += mix * o[1] * (1 + res);
    }
}
void Fdn::prepare (float sr, Type t)
{
    fs = sr; type = t;
    for (auto& l : line) l.prepare ((int) (sr * 0.32f));
    for (auto& a : ap) for (auto& l : a) l.prepare ((int) (sr * 0.05f));
    for (auto& l : pre) l.prepare ((int) (sr * 0.1f));
    clear();
}
void Fdn::clear() { for (auto& l : line) l.clear(); for (auto& a : ap) for (auto& l : a) l.clear(); for (auto& l : pre) l.clear(); for (int i = 0; i < 8; ++i) lp[i] = hp[i] = lenNow[i] = 0; env = 0; }
void Fdn::process (const float* inL, const float* inR, float* wL, float* wR, int n, float size, float decay, float dark, bool hold)
{
    static constexpr float ms[3][8] = { { 4.31f, 5.87f, 7.79f, 9.13f, 11.93f, 14.33f, 17.71f, 21.17f },      // short and mutually inharmonic: audible metal modes
                                        { 41.3f, 49.7f, 57.1f, 63.9f, 74.3f, 83.9f, 97.1f, 109.7f }, { 53.9f, 61.7f, 71.3f, 79.1f, 89.3f, 101.9f, 118.1f, 131.7f } };
    const float scale = type == Metallic ? lerp (0.6f, 3.0f, size) : lerp (0.35f, 2.2f, size);
    const float t60 = type == Metallic ? lerp (0.4f, 9.0f, decay * decay) : type == Hall ? lerp (0.8f, 22.0f, decay * decay) : hold ? 1.0e5f : lerp (20.0f, 90.0f, decay);
    const float cut = type == Metallic ? 9000.0f - 5000 * dark : type == Hall ? 700.0f * std::pow (14.0f, 1 - dark) : lerp (1200.0f, 14000.0f, 1 - dark);
    const float a = onePoleCoef (cut, fs), ha = onePoleCoef (type == Metallic ? 180.0f : 35.0f, fs);
    float g[8], tgt[8]; for (int i = 0; i < 8; ++i) { tgt[i] = ms[type][i] * scale * 0.001f * fs; g[i] = std::pow (10.0f, -3.0f * tgt[i] / (fs * t60)); if (lenNow[i] == 0) lenNow[i] = tgt[i]; }
    const float apc = type == Metallic ? 0.78f : 0.62f, inc = (type == Metallic ? 0.7f : 0.23f) / fs, dep = (type == Metallic ? 1.2f : 9.0f) * fs / 48000;
    const int predelay = type == Hall ? (int) (0.018f * fs) : 1;
    for (int i = 0; i < n; ++i)
    {
        ph += inc; if (ph >= 1) ph -= 1;
        float in[2] = { inL[i], inR[i] };
        if (type == Infinite) { const float duck = 1.0f / (1 + 6 * env); in[0] *= duck; in[1] *= duck; if (hold) in[0] = in[1] = 0; }   // self-levelling input
        for (int c = 0; c < 2; ++c)
        {
            pre[c].push (in[c]); float x = pre[c].at (predelay);
            for (int k = 0; k < 2; ++k) { const int D = (int) (fs * (k ? 0.0113f : 0.0047f) * (c ? 1.09f : 1.0f)); const float z = ap[c][k].at (D - 1); const float v = x + apc * z; ap[c][k].push (v); x = z - apc * v; }
            in[c] = x;
        }
        float v[8], s = 0;
        for (int k = 0; k < 8; ++k)
        {
            lenNow[k] += 0.0003f * (tgt[k] - lenNow[k]);
            const float w = std::sin (2 * kPi * (ph + (float) k * 0.125f)) * dep; float y = line[k].read (lenNow[k] + dep + w);
            const float full = hold ? y : (lp[k] += a * (y - lp[k])); hp[k] += ha * (full - hp[k]); v[k] = (hold ? y : full - hp[k]) * g[k]; s += v[k];
        }
        s *= 0.25f;                                                // Householder: lossless mixing, all loss is in g[] and the filters
        float l = 0, r = 0;
        for (int k = 0; k < 8; ++k) { line[k].push (v[k] - s + in[k & 1] * 0.35f); if (k & 1) r += (k & 2 ? -v[k] : v[k]); else l += (k & 2 ? -v[k] : v[k]); }
        if (type == Infinite) env += 0.0002f * (std::fabs (l) + std::fabs (r) - env);
        wL[i] = l; wR[i] = r;
    }
}
// ------------------------------------------------------------------------------------------------ freeze
void SpectralFreeze::prepare (float fs)
{
    N = fs > 100000 ? 8192 : fs > 50000 ? 4096 : 2048; hop = N / 4; const auto n = (size_t) N;
    buf.assign (n, {}); tw.resize (n / 2); rev.resize (n); win.resize (n);
    for (size_t i = 0; i < n / 2; ++i) tw[i] = std::polar (1.0f, -2 * kPi * (float) i / (float) N);
    int bits = 0; while ((1 << bits) < N) ++bits;
    for (int i = 0; i < N; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i >> b & 1) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; win[(size_t) i] = 0.5f - 0.5f * std::cos (2 * kPi * (float) i / (float) N); }
    for (auto* v : { &inL, &inR, &outL, &outR }) v->assign (n, 0.0f);
    for (auto* v : { &magL, &magR, &phL, &phR, &dphL, &dphR, &prevL, &prevR }) v->assign (n / 2 + 1, 0.0f);
    pos = cnt = have = 0; holding = false;
}
void SpectralFreeze::clear() { for (auto* v : { &inL, &inR, &outL, &outR, &magL, &magR }) std::fill (v->begin(), v->end(), 0.0f); have = 0; holding = false; }
void SpectralFreeze::fft (Cx* a, bool inv)
{
    for (int i = 0; i < N; ++i) if (rev[(size_t) i] > i) std::swap (a[i], a[rev[(size_t) i]]);
    for (int len = 2; len <= N; len <<= 1)
    {
        const int h = len / 2, st = N / len;
        for (int i = 0; i < N; i += len) for (int k = 0; k < h; ++k)
        {
            const Cx t = tw[(size_t) (k * st)]; const float wr = t.real(), wi = inv ? -t.imag() : t.imag(); const Cx q = a[i + k + h], u = a[i + k];
            const Cx v (q.real() * wr - q.imag() * wi, q.real() * wi + q.imag() * wr); a[i + k] = u + v; a[i + k + h] = u - v;
        }
    }
}
void SpectralFreeze::frame (bool hold, float blur)
{
    const int H = N / 2;
    if (! hold || have < 6)       // keep analysing until held; both channels share one complex FFT
    {
        for (int i = 0; i < N; ++i) { const auto j = (size_t) ((pos + i) & (N - 1)); buf[(size_t) i] = { inL[j] * win[(size_t) i], inR[j] * win[(size_t) i] }; }
        fft (buf.data(), false);
        for (int k = 0; k <= H; ++k)
        {
            const Cx a = buf[(size_t) (k & (N - 1))], b = std::conj (buf[(size_t) ((N - k) & (N - 1))]); const auto K = (size_t) k;
            const Cx l = 0.5f * (a + b), r = Cx (0, -0.5f) * (a - b); const float pl = std::arg (l), pr = std::arg (r);
            magL[K] += 0.35f * (std::abs (l) - magL[K]); magR[K] += 0.35f * (std::abs (r) - magR[K]);
            dphL[K] = pl - prevL[K]; dphR[K] = pr - prevR[K]; prevL[K] = phL[K] = pl; prevR[K] = phR[K] = pr;
        }
        ++have;
    }
    for (int k = 0; k <= H; ++k)
    {
        const auto K = (size_t) k; const float j = blur * blur * 2.2f;
        auto wrap = [] (float v) { return v - 2 * kPi * std::floor (v / (2 * kPi)); };
        phL[K] = wrap (phL[K] + dphL[K] + j * rng.bi()); phR[K] = wrap (phR[K] + dphR[K] + j * rng.bi());
        const Cx l = std::polar (magL[K], phL[K]), r = std::polar (magR[K], phR[K]);
        buf[K] = l + Cx (0, 1) * r; if (k > 0 && k < H) buf[(size_t) (N - k)] = std::conj (l) + Cx (0, 1) * std::conj (r);
    }
    fft (buf.data(), true);
    const float sc = 1.0f / ((float) N * 1.5f);
    for (int i = 0; i < N; ++i) { const auto j = (size_t) ((pos + i) & (N - 1)); outL[j] += buf[(size_t) i].real() * win[(size_t) i] * sc; outR[j] += buf[(size_t) i].imag() * win[(size_t) i] * sc; }
}
void SpectralFreeze::process (float* L, float* R, int n, float mix, bool hold, float blur)
{
    if (! hold) have = std::min (have, 6);
    for (int i = 0; i < n; ++i)
    {
        const auto p = (size_t) pos; const float a = outL[p], b = outR[p]; outL[p] = outR[p] = 0; inL[p] = L[i]; inR[p] = R[i];
        if (hold) { L[i] = lerp (L[i], a, mix); R[i] = lerp (R[i], b, mix); }
        else { L[i] += mix * 0.6f * (a - L[i]) ; R[i] += mix * 0.6f * (b - R[i]); }
        pos = (pos + 1) & (N - 1);
        if (++cnt >= hop) { cnt = 0; frame (hold, blur); }
    }
}
// ------------------------------------------------------------------------------------------------ grains
void GrainCloud::process (float* L, float* R, int n, const float* p, float fs, int maxGrains)
{
    const float mix = p[P::grMix], size = p[P::grSize] * 0.001f * fs, rnd = p[P::grRand], spr = p[P::grSpread], fb = p[P::grFb] * 0.75f;
    const float norm = 1.0f / std::sqrt (std::max (1.0f, p[P::grDens] * p[P::grSize] * 0.001f * 0.6f));
    for (int i = 0; i < n; ++i)
    {
        d[0].push (L[i] + fb * softBound (fbL) * 1.2f); d[1].push (R[i] + fb * softBound (fbR) * 1.2f);
        if (mix <= 0 && live == 0) continue;
        if ((next -= 1) <= 0 && mix > 0)
        {
            next = fs / p[P::grDens] * std::max (0.05f, 1 + rnd * rng.bi());
            for (int k = 0; k < maxGrains; ++k) if (! g[k].on)
            {
                auto& q = g[k]; const float len = std::max (32.0f, size * (1 + 0.5f * rnd * rng.bi()));
                float st = p[P::grPitch] + rnd * rnd * 7 * rng.bi(); if (rnd > 0.6f && rng.uni() < (rnd - 0.6f)) st += rng.next() & 1 ? 12.0f : -12.0f;
                q.inc = std::exp2 (st / 12); q.t = 0; q.dt = 1 / len;
                const float need = std::max (0.0f, (q.inc - 1) * len) + 8;       // read head must never pass the write head
                q.pos = need + (p[P::grPos] * 1.6f + 0.5f * rnd * rng.uni()) * fs;
                const float pan = 0.5f + 0.5f * spr * rng.bi(); q.gl = std::cos (pan * kPi / 2) * 1.2f; q.gr = std::sin (pan * kPi / 2) * 1.2f; q.on = true; ++live; break;
            }
        }
        float l = 0, r = 0;
        for (int k = 0; k < maxGrains; ++k)
        {
            auto& q = g[k]; if (! q.on) continue;
            const float w = 4 * q.t * (1 - q.t), v = w * w; l += d[0].read (q.pos) * v * q.gl; r += d[1].read (q.pos) * v * q.gr;
            q.pos += 1 - q.inc; q.t += q.dt; if (q.t >= 1) { q.on = false; --live; }
        }
        fbL = l * norm; fbR = r * norm; L[i] = lerp (L[i], fbL * 1.5f, mix); R[i] = lerp (R[i], fbR * 1.5f, mix);
    }
}
void Spatializer::process (float* L, float* R, int n, float mix, float rate, float depth, float fs)
{
    const float inc = rate / fs;        // the sound orbits the listener: level, arrival time and head shadow move together
    for (int i = 0; i < n; ++i)
    {
        ph += inc; if (ph >= 1) ph -= 1;
        const float m = (L[i] + R[i]) * 0.5f, s = (L[i] - R[i]) * 0.5f; const float a = std::sin (2 * kPi * ph) * depth, fr = std::cos (2 * kPi * ph) * depth;
        d[0].push (m); d[1].push (m); float w[2];
        for (int c = 0; c < 2; ++c)
        {
            const float side = c ? a : -a; const float t = d[c].read (fs * 0.0004f * (1 - side)); const float shade = std::max (0.0f, -side) * 0.75f + std::max (0.0f, -fr) * 0.3f;
            ap[c] += (0.16f * 48000 / fs) * (t - ap[c]); w[c] = lerp (t, ap[c], shade) * (1 + 0.45f * side);
        }
        L[i] = lerp (L[i], w[0] + s * 0.7f, mix); R[i] = lerp (R[i], w[1] - s * 0.7f, mix);
    }
}
// ------------------------------------------------------------------------------------------------ chain
void EffectsChain::prepare (float sr)
{
    fs = sr; metal.prepare (sr, Fdn::Metallic); hall.prepare (sr, Fdn::Hall); inf.prepare (sr, Fdn::Infinite); freeze.prepare (sr); grain.prepare (sr);
    for (auto& l : mfb.d) l.prepare ((int) (sr * 0.03f));
    for (auto& l : rdel.d) l.prepare ((int) (sr * 4));
    for (auto& l : spat.d) l.prepare ((int) (sr * 0.01f));
    HalfBand2x::taps(); clear();
}
void EffectsChain::clear()
{
    metal.clear(); hall.clear(); inf.clear(); freeze.clear(); grain.clear(); for (auto& l : mfb.d) l.clear(); for (auto& l : rdel.d) l.clear(); for (auto& l : spat.d) l.clear();
    sat = {}; fshift = {}; mfb.fb[0] = mfb.fb[1] = 0; rdel.len = 0; for (auto& f : rdel.f) f.a = f.b = 0; for (auto& f : flt) f.a = f.b = 0;
    for (auto* b : { &lo, &mid, &hi }) *b = {};
}
void EffectsChain::drive (float* L, float* R, int n, const float* p, int q) { if (p[P::satMix] > 0.0005f || p[P::disMix] > 0.0005f) sat.process (L, R, n, p, kQualityOs (q), fs); }
void EffectsChain::tone (float* L, float* R, int n, const float* p)
{
    if (p[P::flMix] > 0.0005f)
    {
        const float q = 0.6f + 14 * p[P::flRes] * p[P::flRes]; const int t = (int) p[P::flType];
        for (int c = 0; c < 2; ++c)
        {
            flt[c].set (p[P::flCut], q, fs); float* x = c ? R : L;
            for (int i = 0; i < n; ++i) { float l, b, h; flt[c].tick (x[i], l, b, h); const float y = t == 0 ? l : t == 1 ? b * flt[c].k : t == 2 ? h : l + h; x[i] = lerp (x[i], y, p[P::flMix]); }
        }
    }
    if (std::fabs (p[P::eqLow]) + std::fabs (p[P::eqMid]) + std::fabs (p[P::eqHigh]) > 0.02f)
    {
        lo.shelf (false, 180, p[P::eqLow], fs); mid.peak (p[P::eqFreq], 0.8f, p[P::eqMid], fs); hi.shelf (true, 5200, p[P::eqHigh], fs);
        for (int c = 0; c < 2; ++c) { float* x = c ? R : L; for (int i = 0; i < n; ++i) x[i] = hi.tick (mid.tick (lo.tick (x[i], c), c), c); }
    }
}
void EffectsChain::moving (float* L, float* R, int n, const float* p)
{
    if (p[P::fsMix] > 0.0005f) fshift.process (L, R, n, p[P::fsHz], p[P::fsMix], fs);
    if (p[P::mfMix] > 0.0005f) mfb.process (L, R, n, p, fs);
}
void EffectsChain::space (float* L, float* R, int n, const float* p)
{
    std::memcpy (tL, L, sizeof (float) * (size_t) n); std::memcpy (tR, R, sizeof (float) * (size_t) n);
    struct U { Fdn& f; int mix; float size, dec, dark, gain; bool hold; };
    const U units[3] = { { metal, P::rmMix, p[P::rmSize], p[P::rmDec], 0.3f, 0.9f, false }, { hall, P::rhMix, p[P::rhSize], p[P::rhDec], p[P::rhDark], 0.8f, false },
                         { inf, P::irMix, 0.6f, 0.5f, 1 - p[P::irTone], 1.0f, p[P::irHold] > 0.5f } };
    for (auto& u : units)
    {
        const float mix = p[u.mix]; if (mix <= 0.0005f) continue;
        const float feed = u.f.type == Fdn::Infinite ? p[P::irFeed] : 1.0f;
        for (int i = 0; i < n; ++i) { dL[i] = tL[i] * feed; dR[i] = tR[i] * feed; }
        u.f.process (dL, dR, wL, wR, n, u.size, u.dec, u.dark, u.hold);
        const float dry = 1 - 0.6f * mix * mix;
        for (int i = 0; i < n; ++i) { L[i] = L[i] * dry + wL[i] * mix * u.gain; R[i] = R[i] * dry + wR[i] * mix * u.gain; }
    }
}
void EffectsChain::process (float* L, float* R, int n, const float* p, float bpm, int q)
{
    auto delay = [&] (float* a, float* b) { if (p[P::dlMix] > 0.0005f) rdel.process (a, b, n, p, bpm, fs); };
    switch ((int) p[P::fxRoute])
    {
        case 0: drive (L, R, n, p, q); tone (L, R, n, p); moving (L, R, n, p); delay (L, R); space (L, R, n, p); break;
        case 1: space (L, R, n, p); drive (L, R, n, p, q); tone (L, R, n, p); moving (L, R, n, p); delay (L, R); break;
        case 2:
        {   // space is fed by the clean voices and mixed back beside the processed path
            float a[kBlk], b[kBlk], ca[kBlk], cb[kBlk]; std::memcpy (a, L, sizeof (float) * (size_t) n); std::memcpy (b, R, sizeof (float) * (size_t) n);
            std::memcpy (ca, a, sizeof a); std::memcpy (cb, b, sizeof b); space (a, b, n, p);
            drive (L, R, n, p, q); tone (L, R, n, p); moving (L, R, n, p); delay (L, R);
            for (int i = 0; i < n; ++i) { L[i] += a[i] - ca[i]; R[i] += b[i] - cb[i]; } break;
        }
        default: tone (L, R, n, p); moving (L, R, n, p); delay (L, R); space (L, R, n, p); drive (L, R, n, p, q); break;
    }
    if (p[P::szMix] > 0.0005f) freeze.process (L, R, n, p[P::szMix], p[P::szHold] > 0.5f, p[P::szBlur]);
    if (p[P::spMix] > 0.0005f) spat.process (L, R, n, p[P::spMix], p[P::spRate], p[P::spDepth], fs);
    const float w = p[P::width];
    if (std::fabs (w - 1) > 0.001f) for (int i = 0; i < n; ++i) { const float m = (L[i] + R[i]) * 0.5f, s = (L[i] - R[i]) * 0.5f * w; L[i] = m + s; R[i] = m - s; }
}
}
