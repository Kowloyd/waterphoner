#pragma once
// ENGINE 3: bow, strike, rub and pluck. Each produces one force per rod per sample; the voice
// projects that force on the rod's modes using the mode shape at the contact position.
#include "../MetalRodModel/MetalRodModel.h"
namespace wp
{
struct BowModel
{
    alignas (64) float w[kMaxRods] {};      // contact weight per rod
    float vel = 0, k = 0, invVs = 1, mu = 0.5f, noise = 0, centre = 0, wob = 0;
    bool on = false;
    void reset() { centre = wob = 0; on = false; k = 0; for (auto& v : w) v = 0; }
    void update (const float* p, float env, float vel01, int rods, float dt, float fs, Rng& rng)
    {
        const float lvl = p[P::bowLvl] * env * lerp (1.0f, vel01, p[P::bowDyn]);
        on = lvl > 1.0e-4f;
        if (! on) { k = 0; return; }
        const float unst = 1 - p[P::bowStab];
        wob += (1 - std::exp (-dt * 9)) * (rng.bi() * 3.0f - wob);
        const float speed = p[P::bowSpeed];
        // the bow travels round the crown of rods: faster and less steady strokes wander further
        centre += dt * (0.15f + 3.0f * speed) * unst * (0.6f + wob); 
        if (centre > (float) rods) centre -= (float) rods;
        if (centre < 0) centre += (float) rods;
        vel   = (0.02f + 0.20f * speed * speed) * std::max (0.1f, 1 + 0.7f * unst * wob) * std::sqrt (lvl);
        invVs = 1.0f / (0.012f + 0.35f * vel);
        const float press = p[P::bowPress] * lerp (0.6f, 1.0f, lvl);
        k     = (0.0005f + 0.0036f * press * press) * (0.35f + vel * 6.0f) * lvl * std::max (0.15f, 1 + 0.5f * unst * wob) * 48000.0f / fs;
        mu    = p[P::bowFric]; noise = p[P::bowNoise] * 1.6f;
        const float widthRods = 0.35f + p[P::bowCont] * p[P::bowCont] * (float) rods * 0.6f;
        for (int r = 0; r < kMaxRods; ++r)
        {
            float d = std::fabs ((float) r - centre); d = std::min (d, (float) rods - d) / widthRods;
            w[r] = r < rods ? std::max (0.0f, 1.0f / (1.0f + d * d * d * d) - 0.02f) : 0.0f;
        }
    }
    // Friction curve 2n/(1+n^2): sticks for small slip, force falls as slip grows. That negative slope is
    // what lets the rod draw energy from the bow; |force| <= 1 so the bow can never blow up.
    static float friction (float eta, float mu) { return (0.45f + 0.75f * mu) * 2 * eta / (1 + eta * eta) + (1 - mu) * 0.12f * softBound (eta); }
};

struct PulseEvent { int delay = 0, len = 0, pos = 0, rod = 0; float amp = 0; bool pluck = false; };

// Strikes and plucks are short force pulses, scheduled per rod.
struct PulseBank
{
    static constexpr int kMax = 64;
    std::array<PulseEvent, kMax> ev; int count = 0;
    float hard = 0.5f, chr = 0.3f, plkRel = 0.5f; Rng rng;
    void reset (uint32_t seed) { count = 0; rng.seed (seed); }
    void add (const PulseEvent& e) { if (count < kMax) ev[(size_t) count++] = e; }

    void strike (const float* p, float vel, int rods, float fs, int first)
    {
        const float amp = p[P::strLvl] * (0.08f + 0.92f * p[P::strForce]) * vel * lerp (0.4f, 1.2f, p[P::strRes]);
        if (amp < 1.0e-4f) return;
        const int pat = (int) p[P::strPat];
        const int hit = std::max (1, (int) std::round (p[P::strRods] * (float) rods));
        const float gap = p[P::strTime] * 0.001f * fs;
        const int len = std::max (2, (int) (p[P::strDur] * 0.001f * fs * lerp (1.9f, 0.35f, p[P::strHard])));
        const int reps = pat == 1 ? 2 : pat == 2 ? 3 : pat == 6 ? 8 : 1;
        for (int k = 0; k < reps; ++k)
            for (int i = 0; i < hit; ++i)
            {
                PulseEvent e;
                e.rod = pat == 4 ? (hit - 1 - i) : pat == 5 ? (int) (rng.uni() * 0.9999f * (float) rods) : (first + i) % rods;
                float t = (float) k * gap;
                if (pat == 3 || pat == 4) t = (float) i * gap * 0.35f;
                if (pat == 5) t = rng.uni() * gap * 4;
                e.delay = (int) (t + (pat < 3 || pat == 6 ? rng.uni() * 0.0012f * fs * (float) (i > 0) : 0.0f));
                e.len = std::max (2, (int) ((float) len * (1 + 0.15f * rng.bi())));
                e.amp = amp * (1 - 0.22f * (float) (k % 3)) * (i == 0 ? 1.0f : 0.75f / std::sqrt ((float) hit) + 0.12f) * (1 + 0.15f * rng.bi());
                add (e);
            }
    }
    void pluck (const float* p, float vel, int rods, float fs)
    {
        const float amp = p[P::plkLvl] * (0.1f + 0.9f * p[P::plkStr]) * vel * lerp (0.4f, 1.3f, p[P::plkDisp]);
        if (amp < 1.0e-4f) return;
        PulseEvent e; e.pluck = true; e.amp = amp;
        e.len = std::max (8, (int) (fs * lerp (0.004f, 0.0006f, p[P::plkTens]))); plkRel = p[P::plkRel];
        add (e);
        if (rods > 2) { e.rod = 1 + (int) (rng.uni() * 0.999f * (float) (rods - 1)); e.amp *= 0.35f; e.delay = (int) (0.004f * fs); add (e); }
    }
    // Adds this sample's forces; returns the total struck force (for the body thump).
    float tick (float* fs_, float* fp, int lanes)
    {
        float total = 0;
        for (int i = 0; i < count;)
        {
            auto& e = ev[(size_t) i];
            if (e.delay > 0) { --e.delay; ++i; continue; }
            if (e.rod >= lanes) { ev[(size_t) i] = ev[(size_t) --count]; continue; }     // the rod was removed while its strike was pending
            const float t = ((float) e.pos + 0.5f) / (float) e.len;
            if (e.pluck)    // load slowly, let go: the release edge is what excites the rod
            {
                const float edge = lerp (0.6f, 0.94f, plkRel);
                const float f = t < edge ? t / edge : 1.0f - (t - edge) / (1.0f - edge);
                fp[e.rod] += e.amp * 1.7f * f / (float) e.len;
            }
            else
            {
                float f = 0.5f - 0.5f * std::cos (2 * kPi * t);
                f *= 1 + chr * 2.2f * rng.bi();           // attack character: smooth felt -> gritty metal contact
                f *= e.amp * 1.5f / (float) e.len; fs_[e.rod] += f; total += f;
            }
            if (++e.pos >= e.len) ev[(size_t) i] = ev[(size_t) --count]; else ++i;
        }
        return total;
    }
};

struct RubModel
{
    float amp = 0, dens = 0, noiseAmt = 0, irr = 0, lpA = 0.2f, lp[kMaxRods] {}, imp = 0, impDec = 0.9f, hum = 0, humInc = 0, slow = 0; int rod = 0; bool on = false;
    alignas (64) float w[kMaxRods] {};
    void reset() { amp = 0; on = false; imp = 0; slow = 0; for (auto& v : lp) v = 0; }
    void update (const float* p, float env, float vel, int rods, float dt, float fs, Rng& rng)
    {
        amp = p[P::rubLvl] * env * vel * (0.15f + 0.85f * p[P::rubFric]); on = amp > 1.0e-4f; if (! on) return;
        irr = p[P::rubIrreg]; noiseAmt = p[P::rubNoise];
        slow += (1 - std::exp (-dt * (1 + 12 * p[P::rubSpeed]))) * (rng.uni() * 2.4f - 0.2f - slow);
        amp *= std::max (0.05f, lerp (1.0f, slow, irr));
        dens = (2.0f + 260.0f * p[P::rubDens] * p[P::rubDens]) * (0.3f + 1.7f * p[P::rubSpeed]) / fs;
        lpA = onePoleCoef (250 + 9000 * p[P::rubSpeed] * (1 - 0.6f * p[P::rubPress]), fs);
        impDec = std::exp (-1.0f / (fs * lerp (0.0002f, 0.0016f, p[P::rubPress])));
        const float spread = 1.0f / (1 + 3 * p[P::rubPress]);
        for (int r = 0; r < kMaxRods; ++r) w[r] = r < rods ? lerp (1.0f / (1 + 0.6f * (float) r), 1.0f, spread) : 0;
    }
    void tick (float* f, const float* noise, int rods, int lanes, float norm, Rng& rng)
    {
        if (rng.uni() < dens) { rod = (int) (rng.uni() * 0.9999f * (float) rods); imp += (0.4f + 0.6f * rng.uni()) * (rng.next() & 1 ? 1.0f : -1.0f); }
        if (rod >= rods) rod = 0;
        const float a = amp * noiseAmt * 0.007f * norm;
        for (int r = 0; r < lanes; ++r) { lp[r] += lpA * (noise[r] - lp[r]); f[r] += a * lp[r] * w[r]; }
        f[rod] += amp * imp * 0.016f * norm; imp *= impDec;
    }
};
}
