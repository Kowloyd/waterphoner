#include "Voice.h"
namespace wp
{
void Voice::prepare (float sr, uint32_t seed)
{
    fs = sr; rng.seed (seed); net.seed (1, 16);
    for (int r = 0; r < kMaxRods; ++r) hashMul[r] = 0;
    clearState(); active = false;
}
void Voice::clearState()
{
    std::memset (x, 0, sizeof x); std::memset (y, 0, sizeof y); std::memset (in, 0, sizeof in);
    for (int r = 0; r < kMaxRods; ++r) outV[r] = outD[r] = bowV[r] = rodEnergy[r] = insWalk[r] = insFast[r] = insAmp[r] = stabWalk[r] = noiseEnv[r] = 0;
    for (int i = 0; i < kBodyModes; ++i) bx[i] = by[i] = 0;
    std::memset (fbBuf, 0, sizeof fbBuf); fbLp = fbHp = 0; bodyOut = 0; energy = 0; governor = 0;
    bow.reset(); rub.reset(); pulses.reset (rng.next()); water.reset (rng.next());
}
void Voice::kill() { active = held = sustained = false; key = -1; clearState(); ampEnv = {}; modEnv = {}; }

void Voice::start (const NoteStart& n, bool legato, float glideFrom)
{
    ns = n; key = n.key; channel = n.channel; vel = n.vel; target = n.pitch; unisonPan = n.pan;
    if (glideFrom > -999.0f) noteP = glideFrom;
    else if (! legato) noteP = target;
    held = true; sustained = released = choking = false; relTime = 0;
    if (! legato || ! active)
    {
        if (! active) { clearState(); outGain = 0; }       // a voice that is still ringing keeps its resonance when re-struck
        else { bow.reset(); }
        age = 0; strikePending = true;
        ampEnv.start (! active); modEnv.start (true);
        for (auto& d : noteDev) d = rng.bi();
        srcVal[msNoteRnd] = rng.bi();
    }
    outTarget = 1; active = true; geometryDirty = true;
}
void Voice::stop (bool hard) { held = sustained = false; released = true; ampEnv.release(); modEnv.release(); if (hard) choking = true; }

void Voice::tick (const TickContext& cx)
{
    const float* all = cx.all; const float dt = cx.dt;
    std::memcpy (ep, all, sizeof ep);

    // ---- performance and modulation -------------------------------------------------------------
    const float env = ampEnv.update (all[P::aAtk], all[P::aDec], all[P::aSus], all[P::aRel], dt);
    const float menv = modEnv.update (all[P::mAtk], all[P::mDec], all[P::mSus], all[P::mRel], dt);
    const float keepRnd = srcVal[msNoteRnd];
    for (int l = 0; l < kNumLfos; ++l) srcVal[msLfo1 + l] = Lfo::value (all, l, cx.lfoClock[l], ns.lfoStart[l], age, 0);
    srcVal[msModEnv] = menv; srcVal[msAmpEnv] = env; srcVal[msVel] = vel; srcVal[msKey] = (target - 60) / 48.0f;
    srcVal[msWheel] = cx.wheel; srcVal[msPress] = pressure; srcVal[msSlide] = slide; srcVal[msBend] = clampv (bend / 12.0f, -1.0f, 1.0f);
    srcVal[msNoteRnd] = keepRnd; srcVal[msRandGen] = cx.randGen;

    levL = levR = 1;
    for (int k = 0; k < kNumSlots; ++k)
    {
        const float* sl = all + slotP (k, 0); const int src = (int) sl[sfSrc], dst = (int) sl[sfDst];
        if (src == 0 || dst == 0 || sl[sfAmt] == 0) continue;
        const int prm = modDests()[(size_t) dst].param; if (prm < 0 || prm >= kNumVoiceParams) continue;
        if (prm == P::rodInt && src >= msLfo1 && src <= msLfo4 && all[lfoP (src - msLfo1, lfStereo)] > 0.001f)
        {   // level modulation honours the LFO's stereo phase offset
            const int l = src - msLfo1; const float o = Lfo::value (all, l, cx.lfoClock[l], ns.lfoStart[l], age, all[lfoP (l, lfStereo)]);
            levL *= clampv (1 + sl[sfAmt] * srcVal[src], 0.0f, 2.0f); levR *= clampv (1 + sl[sfAmt] * o, 0.0f, 2.0f);
        }
        else modulate (ep, prm, sl[sfAmt] * srcVal[src]);
    }
    auto express = [&] (int choice, float v) { if (v > 0 && kExprParam[choice] >= 0) modulate (ep, kExprParam[choice], v * 0.6f); };
    express ((int) all[P::wheelTo], cx.wheel); express ((int) all[P::pressTo], pressure); express ((int) all[P::slideTo], slide);
    constexpr int laneP[7] = { P::bowPress, P::strForce, P::watMove, P::inharm, P::specDens, P::morph, P::insAmt };
    for (int i = 0; i < 7; ++i) if (ns.lane[i] != 0) modulate (ep, laneP[i], ns.lane[i]);
    applyMorph (ep);
    const float accent = ns.accent ? 1.35f : 1.0f;

    // ---- pitch -------------------------------------------------------------------------------
    const int gm = (int) all[P::glMode];
    noteP = gm == 0 && std::fabs (noteP - target) > 0 ? target : noteP + (target - noteP) * (1 - std::exp (-dt * 4 / all[P::glTime]));

    modes = cx.q->modes;
    const int rodCount = std::min ((int) ep[P::numRods], cx.q->rods);
    lanes = rodCount <= 8 ? 8 : 16;
    if (rodCount != rods.rods) geometryDirty = true;      // rod data and SIMD width must always agree
    if (geometryDirty || --geomCount <= 0) { updateSpectrum (cx); geomCount = std::max (2, (int) (0.0027f / dt)); }

    // ---- water, instability -------------------------------------------------------------------
    water.update (ep, rodCount, dt);
    const float amt = ep[P::watAmt], ins = ep[P::insAmt];
    const float cplxRate = 0.6f + 14 * ep[P::insCplx] * ep[P::insMot], sq = std::sqrt (dt);
    cplRnd += (1 - std::exp (-dt * 7)) * (rng.bi() * 3 - cplRnd);
    alignas (64) float ratio[kMaxRods], damp[kMaxRods], amp[kMaxRods];
    const float tail = released ? (int) all[P::tailMode] == 0 ? std::exp2 ((0.7f - all[P::tailLen]) * 6) : (int) all[P::tailMode] == 1 ? 3 + 30 * (1 - all[P::tailLen]) : 60 : 1;
    const float chokeMul = choking ? 200.0f : 1.0f;
    const float overshoot = std::max (0.0f, energy - 3.0f);        // energy governor: extra loss once the voice is loud
    governor = 0.6f * overshoot;
    for (int r = 0; r < lanes; ++r)
    {
        const float h = water.h[r];
        insWalk[r] += sq * rng.bi() * (0.4f + 2.0f * ep[P::insMot]) - insWalk[r] * dt * 0.5f;
        insFast[r] += (1 - std::exp (-dt * cplxRate)) * (rng.bi() * 2.2f - insFast[r]);
        insAmp[r]  += (1 - std::exp (-dt * (1 + 9 * ep[P::insMot]))) * (rng.bi() * 2.2f - insAmp[r]);
        stabWalk[r] += (1 - std::exp (-dt * 1.7f)) * (rng.bi() * 2.5f - stabWalk[r]);
        const float left = r > 0 ? rodEnergy[r - 1] : 0, right = r + 1 < lanes ? rodEnergy[r + 1] : 0;
        const float semis = amt * ep[P::watDrift] * 1.5f * h                                       // water loading
                          + amt * ep[P::watInst] * 0.7f * h * water.hh[(r + 5) & 15]
                          + (1 - ep[P::rodStab]) * 0.55f * stabWalk[r]
                          + ins * (ep[P::insDev] * 1.6f * noteDev[r] + ep[P::insCplx] * 0.8f * insFast[r])
                          + ep[P::insDrift] * (0.35f + 0.65f * ins) * 1.8f * insWalk[r]
                          + ep[P::specNL] * 1.6f * std::min (1.0f, rodEnergy[r])                   // tension: louder rods go sharp
                          - ep[P::netFreq] * 1.8f * std::min (1.0f, left + right);                 // neighbours pull flat
        ratio[r] = semis / 12.0f;
        damp[r]  = std::exp2 (clampv (amt * ep[P::watDamp] * 2.4f * h, -2.0f, 3.0f)) * tail * chokeMul;
        amp[r]   = std::max (0.0f, 1 + amt * ep[P::watRes] * 0.9f * h + ins * ep[P::insRes] * 0.8f * insAmp[r]);
    }

    // ---- modal coefficients --------------------------------------------------------------------
    const float hz0 = midiToHz (noteP + bend + cx.globalBend), wScale = kPi / fs;     // half angle
    const float shift = ep[P::specShift], decScale = 6.9078f / fs, nyq = 0.44f * fs, gov = governor / fs * 60;
    alignas (64) float hzr[kMaxRods]; for (int r = 0; r < lanes; ++r) hzr[r] = hz0 * fastExp2 (ratio[r]);
    const float waterSpec = amt * ep[P::watRes] * 0.55f, waterCplx = amt * ep[P::watInst] * 0.012f;
    rowsUsed = 0;
    const bool excited = bow.on || rub.on || pulses.count > 0 || strikePending;
    for (int m = 0; m < modes; ++m)
    {
        float e = 0; bool any = false;
        const float* wrow = water.hh + ((m * 3) & 15);
        for (int r = 0; r < lanes; ++r)
        {
            const float ww = wrow[r];
            const float hz = std::fabs (hzr[r] * fastExp2 (rods.lf[m][r]) * (1 + waterCplx * (float) m * ww) + shift);
            const float ok = hz < nyq ? 1.0f : 0.0f;
            const float u = std::min (hz, nyq) * wScale, u2 = u * u;
            const float t = u * (945 - 105 * u2 + u2 * u2) / (945 - 420 * u2 + 15 * u2 * u2);   // tan(u); keeps c^2+s^2 = 1 exactly
            const float rad = clampv (1 - rods.dec[m][r] * damp[r] * decScale - gov, 0.0f, 0.9999997f);
            const float inv = rad / (1 + t * t);
            c[m][r] = (1 - t * t) * inv; s[m][r] = 2 * t * inv;
            g[m][r] = ok * rods.gain[m][r] * amp[r] * std::max (0.0f, 1 + waterSpec * ww);
            in[m][r] = ok * (rods.gain[m][r] > 0 ? 1.0f : 0.0f);
            e += x[m][r] * x[m][r] + y[m][r] * y[m][r]; any |= g[m][r] > 0;
        }
        row[m] = any && (excited || e > 1.0e-10f || fbGain > 0);
        if (! row[m]) for (int r = 0; r < lanes; ++r) x[m][r] = y[m][r] = 0;
        rowsUsed += row[m];
    }
    for (int i = 0; i < kBodyModes; ++i)
    {
        const float hz = std::min (body.hz[i] * (1 + 0.05f * amt * ep[P::watDrift] * water.mean * (i == 0 ? 2.0f : -1.0f) + ep[P::bodyNL] * 0.05f * std::min (1.0f, energy)), nyq);
        const float a = 2 * kPi * hz / fs, rad = std::max (0.0f, 1 - body.dec[i] * decScale * (choking ? 50.0f : 1.0f) - gov);
        bc[i] = rad * std::cos (a); bs[i] = rad * std::sin (a); bg[i] = body.gain[i]; bcpl[i] = body.couple[i];
    }

    // ---- energy metering -----------------------------------------------------------------------
    float tot = 0;
    for (int r = 0; r < lanes; ++r)
    {
        float e = 0; for (int m = 0; m < modes; ++m) e += x[m][r] * x[m][r] + y[m][r] * y[m][r];
        rodEnergy[r] = e; tot += e; noiseEnv[r] = std::sqrt (std::min (e, 1.0f));
    }
    for (int r = lanes; r < kMaxRods; ++r) rodEnergy[r] = 0;
    for (int i = 0; i < kBodyModes; ++i) tot += bx[i] * bx[i] + by[i] * by[i];
    if (! std::isfinite (tot) || tot > 1.0e6f) { clearState(); tot = 0; }
    energy = tot;

    // ---- network and body ------------------------------------------------------------------------
    const float n48 = 48000.0f / fs, cw = 1 + amt * ep[P::watCpl] * 1.2f * water.h[0];
    float lowLf = 99; for (int r = 0; r < rodCount; ++r) if (rods.gain[0][r] > 0) lowLf = std::min (lowLf, rods.lf[0][r] + ratio[r]);
    const float wMin = 2 * kPi * clampv (std::fabs (hz0 * std::exp2 (std::min (lowLf, 0.0f)) + shift), 5.0f, nyq) / fs;
    const float lossPerSample = decScale * 1.5f / std::min (12.0f, ep[P::rodDecay]);
    net.update (ep, fs, wMin, lossPerSample, std::max (0.0f, cw), cplRnd);
    // Two coupled oscillators stay passive while k^2 < w1 w2; the norms account for the number of rods and modes sharing the body.
    float bn = 0, wBody = 9; for (int i = 0; i < kBodyModes; ++i) { bn += bcpl[i] * bcpl[i]; wBody = std::min (wBody, 2 * kPi * body.hz[i] / fs); }
    const float kLimit = 0.6f * std::sqrt (wMin * wBody / (2.0f * (float) rodCount * std::max (0.1f, bn)));
    kBody = kLimit * std::min (1.0f, ep[P::bodyCpl] * (0.4f + 1.2f * ep[P::netXfer]) * std::max (0.0f, cw));
    crossK = ep[P::netCross]; bodyNL = ep[P::bodyNL] * 2.5f; bodyMix = ep[P::bodyMix] * 1.8f; rodMix = 1 - 0.55f * ep[P::bodyMix];
    nzAmt = 0.012f * ep[P::specNoise] * n48;

    // ---- excitation --------------------------------------------------------------------------
    bow.update (ep, env, vel * accent, rodCount, dt, fs, rng);
    rub.update (ep, env, vel * accent, rodCount, dt, fs, rng);
    pulses.hard = ep[P::strHard]; pulses.chr = ep[P::strChar];
    if (strikePending)
    {
        strikePending = false;
        pulses.strike (ep, vel * accent, rodCount, fs, 0);
        pulses.pluck (ep, vel * accent, rodCount, fs);
        if (pulses.count > 0) water.kick (0.8f * vel * ep[P::watCpl] * 2 * kPi * ep[P::watSpeed]);
    }
    // ---- resonance feedback ---------------------------------------------------------------------
    fbPhase += dt * 0.31f; fbPhase -= std::floor (fbPhase);
    const float fa = ep[P::fbAmt];
    fbGain = fa <= 0.001f ? 0 : 1.8f * fa * fa * lossPerSample * lerp (1.6f, 0.7f, ep[P::fbStab]);      // relative to the rods' own losses: sings above ~50 %, self-limits
    fbA = onePoleCoef (ep[P::fbFilt] * lerp (1.0f, 0.3f, ep[P::fbDamp]), fs);
    fbDelayTarget = clampv (fs * (0.006f + 0.004f * ep[P::fbMod] * (std::sin (2 * kPi * fbPhase) + (1 - ep[P::fbStab]) * cplRnd)), 8.0f, (float) kFbSize - 8);
    const int tgt = (int) ep[P::fbTgt];
    for (int r = 0; r < kMaxRods; ++r)
        fbW[r] = r >= rodCount ? 0.0f : tgt == 0 ? 1.0f : tgt == 1 ? (float) (r % 2 == 0) : tgt == 2 ? (float) (r % 2 == 1) : tgt == 3 ? (float) (r * 2 < rodCount) : (float) (r * 2 >= rodCount || rodCount == 1);

    const float lev = ep[P::rodInt] * ep[P::rodInt] * lerp (1.0f, vel * accent, 0.35f) * 4.5f;
    outTarget = choking && relTime > 0.03f ? 0 : lev;
    levL *= std::min (1.0f, 1 - unisonPan); levR *= std::min (1.0f, 1 + unisonPan);

    age += dt; if (released) relTime += dt;
    if (! held && ! sustained && ampEnv.stage == Adsr::Idle && pulses.count == 0 && (energy < 1.0e-8f || (choking && relTime > 0.06f))) active = false;
    // held but silent (a finished strike): stop burning CPU on it, the manager may still release it normally
    if (held && energy < 1.0e-11f && ! bow.on && ! rub.on && pulses.count == 0 && age > 1.0f && fbGain == 0) rowsUsed = 0;
}

void Voice::updateSpectrum (const TickContext& cx)
{
    geometryDirty = false;
    rods.compute (ep, cx.all, midiToHz (noteP), modes, cx.q->rods);
    body.compute (ep, fs);
    net.seed ((uint32_t) ep[P::rodSeed] + 1, rods.rods);
    for (int m = 0; m < kMaxModes; ++m)
    {
        phiB[m] = modeShape (m, ep[P::bowPos]); phiS[m] = modeShape (m, ep[P::strPos]);
        phiR[m] = modeShape (m, 0.45f + 0.5f * ep[P::rubSpeed]); phiP[m] = modeShape (m, ep[P::plkPos]) / (1 + 0.25f * (float) m);
        phiC[m] = 1.0f / (1.0f + 0.35f * (float) m);            // motion transmitted through the clamped base
    }
}

void Voice::render (float* L, float* R, int n)
{
    if (! active || rowsUsed == 0) return;
    if (lanes == 8) run<8> (L, R, n); else run<16> (L, R, n);
}

template <int N> void Voice::run (float* L, float* R, int n)
{
    alignas (64) float fB[N], fS[N], fR[N], fP[N], fC[N], nz[N] = {}, oV[N], oD[N], bV[N];
    alignas (64) uint32_t mul[N];
    for (int r = 0; r < N; ++r) mul[r] = 2654435761u * (uint32_t) (2 * r + 1) + 0x5bd1e994u;
    const bool useRub = rub.on, useNoise = nzAmt > 0 || rub.on || bow.on, useFb = fbGain > 0;
    const float n48 = 48000.0f / fs, gStep = (outTarget - outGain) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        for (int r = 0; r < N; ++r) fB[r] = fS[r] = fR[r] = fP[r] = fC[r] = 0;
        if (useNoise) { const uint32_t q = rng.next(); for (int r = 0; r < N; ++r) { uint32_t h = (q ^ mul[r]) * mul[r]; h ^= h >> 15; nz[r] = (float) (int32_t) h * 4.6566e-10f; } }
        if (bow.on) for (int r = 0; r < N; ++r) fB[r] = bow.w[r] * bow.k * BowModel::friction ((bow.vel - bowV[r]) * bow.invVs, bow.mu) * (1 + bow.noise * nz[r]);
        float hit = 0;
        if (pulses.count > 0)
        {
            hit = pulses.tick (fS, fP, N);
            if (crossK > 0) for (int r = 0; r < N; ++r) fC[r] += hit * crossK * 0.12f;        // impact shakes every rod through the base
        }
        if (useRub) rub.tick (fR, nz, rods.rods, N, n48, rng);
        if (nzAmt > 0) for (int r = 0; r < N; ++r) fR[r] += nzAmt * nz[r] * noiseEnv[r];

        // body: driven by the rods' displacement and by impacts; pushes back on every rod
        float sumD = 0; for (int r = 0; r < N; ++r) sumD += outD[r];
        float bD = 0, bO = 0;
        const float bIn = kBody * sumD + hit * 0.10f * (0.3f + crossK);
        for (int k = 0; k < kBodyModes; ++k)
        {
            const float a = bx[k] + bIn * bcpl[k], b = by[k];
            bD += bcpl[k] * b;                     // same instant as sumD: kick-then-rotate is symplectic, so no numerical energy gain
            bx[k] = bc[k] * a - bs[k] * b; by[k] = bs[k] * a + bc[k] * b;
            bO += bg[k] * bx[k];
        }
        for (int r = 0; r < N; ++r) fC[r] += kBody * bD;
        net.tick<N> (outD, outV, fC, rods.rods);

        if (useFb)
        {
            fbDelay += 0.0005f * (fbDelayTarget - fbDelay);
            const float rp = (float) fbPos - fbDelay + (float) kFbSize; const int ip = (int) rp; const float fr = rp - (float) ip;
            const float d = lerp (fbBuf[ip & (kFbSize - 1)], fbBuf[(ip + 1) & (kFbSize - 1)], fr);
            fbLp += fbA * (d - fbLp); fbHp += 0.002f * (fbLp - fbHp);
            const float f = fbGain * softBound (3 * (fbLp - fbHp));
            for (int r = 0; r < N; ++r) fC[r] += f * fbW[r];
        }

        for (int r = 0; r < N; ++r) oV[r] = oD[r] = bV[r] = 0;
        for (int m = 0; m < modes; ++m)
        {
            if (! row[m]) continue;
            const float pb = phiB[m], ps = phiS[m], pr = phiR[m], pp = phiP[m], pc = phiC[m];
            float* xm = x[m]; float* ym = y[m]; const float* cm = c[m]; const float* sm = s[m]; const float* gm = g[m]; const float* im = in[m];
            for (int r = 0; r < N; ++r)
            {
                const float a = xm[r] + im[r] * (pb * fB[r] + ps * fS[r] + pr * fR[r] + pp * fP[r] + pc * fC[r]), b = ym[r];
                const float nx = cm[r] * a - sm[r] * b, ny = sm[r] * a + cm[r] * b;
                xm[r] = nx; ym[r] = ny; oV[r] += gm[r] * nx; oD[r] += pc * ny; bV[r] += pb * nx;
            }
        }
        float l = 0, rr = 0;
        for (int r = 0; r < N; ++r) { outV[r] = oV[r]; outD[r] = oD[r]; bowV[r] = bV[r]; }
        for (int r = 0; r < N; ++r) { l += oV[r] * rods.panL[r]; rr += oV[r] * rods.panR[r]; }
        const float b = (bO + bodyNL * bO * std::fabs (softBound (bO))) * bodyMix * 0.7f;
        if (useFb) { fbBuf[fbPos] = (l + rr) * 0.5f + b; fbPos = (fbPos + 1) & (kFbSize - 1); }
        outGain += gStep;
        L[i] += (l * rodMix + b) * outGain * levL; R[i] += (rr * rodMix + b) * outGain * levR;
    }
    outGain = outTarget;
}
}
