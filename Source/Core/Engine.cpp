#include "Engine.h"
#if defined(__SSE__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif
namespace wp
{
// Flush denormals for the duration of a block, then restore the host's floating-point state.
struct DenormalGuard
{
   #if defined(__SSE__) || defined(_M_X64)
    unsigned old = _mm_getcsr(); DenormalGuard() { _mm_setcsr (old | 0x8040); } ~DenormalGuard() { _mm_setcsr (old); }
   #elif defined(__aarch64__)
    uint64_t old; DenormalGuard() { asm volatile ("mrs %0, fpcr" : "=r" (old)); asm volatile ("msr fpcr, %0" : : "r" (old | (1ull << 24))); } ~DenormalGuard() { asm volatile ("msr fpcr, %0" : : "r" (old)); }
   #endif
};
const ParamInfo* paramInfo()
{
    static const auto t = [] { std::array<ParamInfo, kNumParams> a {}; size_t i = 0;
        for (auto& d : paramDefs()) { const bool lg = d.kind == Kind::L; a[i++] = { d.min, d.max, lg ? std::log (d.max / d.min) : 0.0f, lg, ! d.discrete() }; } return a; }();
    return t.data();
}
Engine::Engine() : voices (std::make_unique<std::array<Voice, kMaxVoices>>()) { paramInfo(); modDests(); }

void Engine::prepare (double sr)
{
    fs = (float) sr; uint32_t s = 1; for (auto& v : *voices) { v.prepare (fs, 7919u * s); v.rrId = (int) s++; }
    fx.prepare (fs); rng.seed (4242); reset();
}
void Engine::reset()
{
    for (auto& v : *voices) v.kill();
    fx.clear(); numHeld = 0; sustain = false; for (auto& p : pend) p.used = false;
    first = true; tickLeft = 0; arpClock.stop(); seqClock.stop(); arp.restart(); seq.restart();
    for (int i = 0; i < 17; ++i) bendCh[i] = pressCh[i] = slideCh[i] = 0;
    for (auto& p : poly) p = 0;
    wheel = wheelS = bendS = lastBend = 0; limEnv = 0; dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0; lastClockSample = -1; midiRun = false; beat = midiBeat = 0; wasPlaying = false;
}
float Engine::curve (float v) const
{
    switch ((int) cur[P::velCurve]) { case 1: v = std::sqrt (v); break; case 2: v = v * v; break; case 3: v = v * v * (3 - 2 * v); break; case 4: v = 0.8f; break; default: break; }
    return lerp (0.8f, v, cur[P::velSens]);
}
Voice& Engine::allocate (int limit)
{
    Voice* best = nullptr; const int mode = (int) cur[P::voAlloc];
    int used = 0; for (auto& v : *voices) used += v.active;
    if (used < limit)
    {
        for (int i = 0; i < kMaxVoices; ++i) { auto& v = (*voices)[(size_t) ((rr + i) % kMaxVoices)]; if (! v.active) { rr = (rr + i + 1) % kMaxVoices; return v; } }
    }
    float score = 1.0e30f;      // steal released voices first, then by the chosen rule
    for (int i = 0; i < kMaxVoices; ++i)
    {
        auto& v = (*voices)[(size_t) i]; if (! v.active) continue;
        const float base = (v.held || v.sustained) ? 1.0e12f : 0.0f;
        const float q = base + (mode == 1 ? v.energy * 1.0e6f : mode == 2 ? (float) ((i - rr + kMaxVoices) % kMaxVoices) : (float) (v.order & 0xFFFFFF));
        if (q < score) { score = q; best = &v; }
    }
    if (mode == 2) rr = (int) ((best - voices->data()) + 1) % kMaxVoices;
    best->active = false;       // start() clears the old resonance
    return *best;
}
void Engine::voiceOn (int note, int ch, float vel, const float* lanes, bool accent)
{
    if (noteProbe) (*noteProbe) (note, vel, clockSamples);
    const int mode = (int) cur[P::voMode], gm = (int) cur[P::glMode]; const float vv = curve (vel);
    NoteStart ns; ns.key = note; ns.channel = ch; ns.vel = vv; ns.accent = accent; ns.pitch = (float) note;
    if (lanes) std::copy (lanes, lanes + 7, ns.lane);
    for (int l = 0; l < kNumLfos; ++l) ns.lfoStart[l] = lfoClock[l];
    bool anyHeld = false; for (auto& v : *voices) anyHeld |= v.active && v.held;
    const float from = gm == 2 || (gm == 1 && anyHeld) ? lastPitch : -1000.0f;
    lastPitch = (float) note;
    if (mode == 1 || mode == 2)
    {
        Voice* m = nullptr; for (auto& v : *voices) if (v.active && (v.held || v.sustained)) { if (! m) m = &v; else v.stop (true); }
        const bool leg = mode == 2 && m && m->held;
        if (! m) { for (auto& v : *voices) if (v.active) v.stop (true); m = &allocate (kMaxVoices); }
        m->order = ++order; m->start (ns, leg, from); return;
    }
    // same key again: re-excite the voice that is already ringing, as a player would the same rod
    if (mode == 0) for (auto& v : *voices) if (v.active && v.key == note && v.channel == ch) { v.order = ++order; v.start (ns, false, from); return; }
    const int uni = mode == 3 ? (int) cur[P::voUni] : 1, limit = std::max (uni, (int) cur[P::voPoly]);
    for (int u = 0; u < uni; ++u)
    {
        const float t = uni > 1 ? 2.0f * (float) u / (float) (uni - 1) - 1 : 0;
        NoteStart n = ns; n.pitch += t * cur[P::voDet] * 0.01f; n.pan = t * cur[P::voSpr]; n.vel = vv / std::sqrt ((float) uni) * (uni > 1 ? 1.15f : 1.0f);
        auto& v = allocate (limit); v.order = ++order; v.start (n, false, from > -999 ? from + (n.pitch - ns.pitch) : from);
        v.bend = 0; v.pressure = 0; v.slide = slideCh[ch & 15];
    }
}
void Engine::voiceOff (int note, int ch)
{
    for (auto& v : *voices) if (v.active && v.held && v.key == note && v.channel == ch)
    {
        if (sustain) { v.held = false; v.sustained = true; } else v.stop ((int) cur[P::tailMode] == 2);
    }
}
void Engine::releaseAll (bool hard) { for (auto& v : *voices) if (v.active) v.stop (hard); for (auto& p : pend) p.used = false; }

void Engine::keyDown (int note, int ch, float vel)
{
    const bool latch = cur[P::chHold] > 0.5f || (cur[P::arpOn] > 0.5f && cur[P::arpHold] > 0.5f);
    if (latch)
    {
        bool phys = false; for (int i = 0; i < numHeld; ++i) phys |= held[i].phys;
        if (! phys && numHeld > 0) { if (! generating()) for (int i = 0; i < numHeld; ++i) voiceOff (held[i].note, held[i].ch); numHeld = 0; }
    }
    for (int i = 0; i < numHeld; ++i) if (held[i].note == note && held[i].ch == ch) { for (int j = i; j + 1 < numHeld; ++j) held[j] = held[j + 1]; --numHeld; break; }
    if (numHeld == 32) { for (int j = 0; j < 31; ++j) held[j] = held[j + 1]; --numHeld; }
    held[numHeld++] = { note, ch, vel, true };
    if (generating())
    {
        if (numHeld == 1)
        {
            if (cur[P::arpRetrig] > 0.5f) arp.restart();
            if (! playing) { arpClock.start (beat); if (cur[P::sqRun] < 0.5f) { seqClock.start (beat); seq.restart(); } }
            else { arpClock.lock (beat, kDivBeats[(int) cur[P::arpRate]]); if (cur[P::sqRun] < 0.5f) { seqClock.lock (beat, kDivBeats[(int) cur[P::sqRate]]); seq.restart(); } }
            if (cur[P::arpSync] < 0.5f) arpClock.start (beat);
        }
    }
    else voiceOn (note, ch, vel, nullptr, false);
}
void Engine::keyUp (int note, int ch)
{
    const bool latch = cur[P::chHold] > 0.5f || (cur[P::arpOn] > 0.5f && cur[P::arpHold] > 0.5f);
    for (int i = 0; i < numHeld; ++i) if (held[i].note == note && held[i].ch == ch)
    {
        if (latch) { held[i].phys = false; return; }
        for (int j = i; j + 1 < numHeld; ++j) held[j] = held[j + 1];
        --numHeld; break;
    }
    if (generating()) return;
    const int mode = (int) cur[P::voMode];
    if ((mode == 1 || mode == 2) && numHeld > 0)      // return to the previous held key
    {
        for (auto& v : *voices) if (v.active && v.held && v.key == note && v.channel == ch)
        { const auto& k = held[numHeld - 1]; v.key = k.note; v.channel = k.ch; v.setTargetPitch ((float) k.note); lastPitch = (float) k.note; }
        return;
    }
    voiceOff (note, ch);
}
void Engine::handle (const Event& e)
{
    const int ch = clampv (e.ch, 1, 16);
    switch (e.type)
    {
        case Event::NoteOn:  if (e.v > 0) { poly[e.a & 127] = 0; keyDown (e.a, ch, e.v); } else keyUp (e.a, ch); break;
        case Event::NoteOff: keyUp (e.a, ch); break;
        case Event::Bend:    bendCh[ch] = e.v; lastBend = e.v; break;
        case Event::ChanPressure: pressCh[ch] = e.v; if (cur[P::mpe] < 0.5f) for (auto& p : pressCh) p = e.v; break;
        case Event::PolyPressure: poly[e.a & 127] = e.v; break;
        case Event::Control:
            if (e.a == 1) wheel = e.v;
            else if (e.a == 74) slideCh[ch] = e.v;
            else if (e.a == 64) { sustain = e.v >= 0.5f; if (! sustain) for (auto& v : *voices) if (v.active && v.sustained) v.stop ((int) cur[P::tailMode] == 2); }
            else if (e.a == 120 || e.a == 123) { numHeld = 0; releaseAll (e.a == 120); }
            break;
        case Event::Clock:
            if (lastClockSample >= 0)
            {
                const double d = (double) (clockSamples - lastClockSample) / fs;
                if (d > 0.004 && d < 0.2) midiBpm += 0.2 * (60.0 / (24.0 * d) - midiBpm);
            }
            lastClockSample = clockSamples; if (midiRun) midiBeat = (double) ++midiTicks / 24.0;
            break;
        case Event::Start:    midiRun = true; midiTicks = -1; midiBeat = -1.0 / 24.0; seq.restart(); break;
        case Event::Continue: midiRun = true; break;
        case Event::Stop:     midiRun = false; for (auto& p : pend) if (p.used && p.on) p.used = false; break;
        case Event::AllOff:   numHeld = 0; releaseAll (false); break;
    }
}
void Engine::schedule (const Pending& p) { for (auto& q : pend) if (! q.used) { q = p; q.used = true; return; } }
void Engine::playStepNote (int note, float vel, int gate, const float* lanes, bool acc, int ratchet, int stepLen)
{
    note = clampv (note, 0, 127); const int gap = stepLen / std::max (1, ratchet); gate = std::max (32, ratchet > 1 ? gate / ratchet : gate);
    for (int r = 0; r < ratchet; ++r)
    {
        Pending p; p.on = true; p.samples = r * gap; p.key = note; p.vel = vel; p.accent = acc; p.gate = gate; if (lanes) std::copy (lanes, lanes + 7, p.lane);
        schedule (p);
    }
}
void Engine::doArp()
{
    const double div = cur[P::arpSync] > 0.5f ? kDivBeats[(int) cur[P::arpRate]] : bpmNow / 60.0 / cur[P::arpHz];
    const int len = (int) (div * 60.0 / bpmNow * fs); const auto o = arp.next (cur, held, numHeld);
    for (int i = 0; i < o.count; ++i) playStepNote (o.note[i], lerp (0.8f, o.vel[i], cur[P::arpVel]), (int) ((float) len * cur[P::arpGate]), nullptr, false, 1, len);
}
void Engine::doSeq()
{
    const int s = seq.advance (cur); telemetry.step.store (s, std::memory_order_relaxed); if (! seq.fires (cur, s)) return;
    const float* q = cur + stepP (s, 0); const int len = (int) (kDivBeats[(int) cur[P::sqRate]] * 60.0 / bpmNow * fs), gate = (int) ((float) len * q[stGate]);
    float lanes[7]; for (int i = 0; i < 7; ++i) lanes[i] = q[stBow + i];
    const int pitch = (int) q[stPitch], rat = (int) q[stRatchet]; const bool acc = q[stAcc] > 0.5f;
    if (cur[P::arpOn] > 0.5f && numHeld > 0) { const auto o = arp.next (cur, held, numHeld); for (int i = 0; i < o.count; ++i) playStepNote (o.note[i] + pitch, q[stVel], gate, lanes, acc, rat, len); }
    else if (numHeld > 0) for (int i = 0; i < numHeld; ++i) playStepNote (held[i].note + pitch, q[stVel] * lerp (1.0f, held[i].vel, 0.5f), gate, lanes, acc, rat, len);
    else playStepNote ((int) cur[P::sqRoot] + pitch, q[stVel], gate, lanes, acc, rat, len);
}
void Engine::controlTick()
{
    const auto& q = kQuality[clampv ((int) cur[P::quality], 0, 3)];
    tickLen = std::max (16, (int) ((float) q.tick * fs / 48000.0f)); if (tickLen > kBlk) tickLen = kBlk;
    const float dt = (float) tickLen / fs;
    // free-running modulators
    for (int l = 0; l < kNumLfos; ++l)
    {
        const float* p = cur + lfoP (l, 0);
        if (p[lfSync] > 0.5f) lfoClock[l] = beat / kDivBeats[(int) p[lfDiv]]; else lfoClock[l] += p[lfRate] * dt;
    }
    rgPhase += cur[P::rgRate] * dt; if (rgPhase >= 1) { rgPhase -= std::floor (rgPhase); rgFrom = rgTo; rgTo = rng.bi(); }
    { const float w = std::max (0.001f, cur[P::rgSlew]), t = std::min (1.0f, rgPhase / w); randGen = lerp (rgFrom, rgTo, t * t * (3 - 2 * t)); }
    const float sm = 1 - std::exp (-dt * 90); wheelS += sm * (wheel - wheelS);
    const bool mpe = cur[P::mpe] > 0.5f;
    bendS += sm * ((mpe ? bendCh[1] : lastBend) * cur[P::bendRng] - bendS);
    const TickContext cx { cur, &q, lfoClock, fs, dt, wheelS, randGen, bendS };

    const Voice* newest = nullptr;
    for (auto& v : *voices)
    {
        if (! v.active) continue;
        if (mpe) v.bend += sm * ((v.channel > 1 ? bendCh[v.channel] : 0) * cur[P::mpeRng] - v.bend); else v.bend = 0;
        v.pressure += sm * (std::max (pressCh[v.channel], poly[clampv (v.key, 0, 127)]) - v.pressure);
        v.slide += sm * ((mpe ? slideCh[v.channel] : 0) - v.slide);
        v.tick (cx); if (! newest || v.order > newest->order) newest = &v;
    }
    // effect-level modulation follows the most recent voice for note-based sources
    std::memcpy (fxp, cur, sizeof fxp);
    for (int k = 0; k < kNumSlots; ++k)
    {
        const float* sl = cur + slotP (k, 0); const int src = (int) sl[sfSrc], dst = (int) sl[sfDst]; if (! src || ! dst || sl[sfAmt] == 0) continue;
        const int prm = modDests()[(size_t) dst].param; if (prm < kNumVoiceParams) continue;
        float s = 0;
        if (src >= msLfo1 && src <= msLfo4) s = Lfo::value (cur, src - msLfo1, lfoClock[src - msLfo1], 0, 1.0e6f, 0);
        else if (src == msRandGen) s = randGen; else if (src == msWheel) s = wheelS; else if (newest) s = newest->srcVal[src];
        modulate (fxp, prm, sl[sfAmt] * s);
    }
    // telemetry
    if (newest) { for (int r = 0; r < kMaxRods; ++r) telemetry.rod[r].store (std::sqrt (newest->rodEnergy[r]), std::memory_order_relaxed);
                  telemetry.waterX.store (newest->water.x, std::memory_order_relaxed); telemetry.waterY.store (newest->water.y, std::memory_order_relaxed); }
    else for (auto& r : telemetry.rod) r.store (0, std::memory_order_relaxed);
    int c = 0; for (int i = 0; i < kMaxVoices; ++i) { const auto& v = (*voices)[(size_t) i]; c += v.active; telemetry.voice[i].store (v.active ? std::sqrt (v.energy) + 0.02f : 0, std::memory_order_relaxed); }
    telemetry.activeVoices.store (c, std::memory_order_relaxed);
}

void Engine::process (const float* tgt, float* L, float* R, int n, const Event* ev, int numEv, const Transport& tr)
{
    const DenormalGuard guard; const auto* info = paramInfo();
    if (first) { std::memcpy (cur, tgt, sizeof cur); first = false; lastMode = (int) cur[P::voMode]; wasArp = cur[P::arpOn] > 0.5f; wasSeq = cur[P::sqOn] > 0.5f; wasChord = cur[P::chHold] > 0.5f; }
    const float a = 1 - std::exp (-64.0f / (0.012f * fs));
    for (int i = 0; i < kNumParams; ++i) coef[i] = info[i].isFloat ? a : 1.0f;
    const int src = (int) tgt[P::sync];
    int done = 0, e = 0, smooth = 0;
    while (done < n)
    {
        if (smooth <= 0) { for (int i = 0; i < kNumParams; ++i) cur[i] += coef[i] * (tgt[i] - cur[i]); smooth = 64;
            for (int i = 0; i < kNumParams; ++i) if (coef[i] == 1.0f) cur[i] = tgt[i]; }
        // ---- clock source
        const bool hostClock = src == 0 && tr.valid;
        if (hostClock) { bpmNow = tr.bpm > 1 ? tr.bpm : cur[P::bpm]; playing = tr.playing; if (tr.playing) beat = tr.ppq + (double) done * bpmNow / 60.0 / fs; }
        else if (src == 2) { bpmNow = clampv (midiBpm, 20.0, 400.0); playing = midiRun; if (midiRun) beat = midiBeat; }
        else { bpmNow = cur[P::bpm]; playing = false; }
        const double bps = bpmNow / 60.0 / fs;

        while (e < numEv && ev[e].offset <= done) { handle (ev[e]); ++e; if (src == 2 && midiRun) beat = midiBeat; }

        // ---- mode changes
        const bool arpOn = cur[P::arpOn] > 0.5f, seqOn = cur[P::sqOn] > 0.5f, chord = cur[P::chHold] > 0.5f;
        if (arpOn != wasArp || seqOn != wasSeq)
        {
            if ((arpOn || seqOn) != (wasArp || wasSeq)) releaseAll (false);
            if (numHeld > 0) { arpClock.start (beat); if (cur[P::sqRun] < 0.5f) seqClock.start (beat); }
            if (! seqOn) { seqClock.stop(); telemetry.step.store (-1, std::memory_order_relaxed); }
            wasArp = arpOn; wasSeq = seqOn;
        }
        if (wasChord && ! chord) { for (int i = 0; i < numHeld;) if (! held[i].phys) { voiceOff (held[i].note, held[i].ch); for (int j = i; j + 1 < numHeld; ++j) held[j] = held[j + 1]; --numHeld; } else ++i; }
        wasChord = chord;
        if ((int) cur[P::voMode] != lastMode) { releaseAll (true); lastMode = (int) cur[P::voMode]; }

        // ---- step generators
        const double sdiv = kDivBeats[(int) cur[P::sqRate]], adiv = cur[P::arpSync] > 0.5f ? kDivBeats[(int) cur[P::arpRate]] : bpmNow / 60.0 / cur[P::arpHz];
        int until = n - done;
        if (seqOn)
        {
            const bool want = cur[P::sqRun] > 0.5f ? (playing || src == 1) : numHeld > 0;
            if (! want) { if (seqClock.running) { seqClock.stop(); telemetry.step.store (-1, std::memory_order_relaxed); } }
            else if (! seqClock.running) { seq.restart(); if (playing) seqClock.lock (beat, sdiv); else seqClock.start (beat); }
            if (seqClock.running)
            {
                seqClock.relockIfJumped (beat, sdiv);
                if (cur[P::sqRun] > 0.5f && playing) seq.count = (int) (seqClock.k & 0xFFFFFF);       // pattern position follows the timeline
                if (seqClock.samplesUntil (beat, bps, sdiv, cur[P::sqSwing]) == 0) { doSeq(); ++seqClock.k; }
                until = std::min (until, std::max (1, seqClock.samplesUntil (beat, bps, sdiv, cur[P::sqSwing])));
            }
        }
        if (arpOn && ! seqOn && numHeld > 0 && arpClock.running)
        {
            arpClock.relockIfJumped (beat, adiv);
            if (arpClock.samplesUntil (beat, bps, adiv, cur[P::arpSwing]) == 0) { doArp(); ++arpClock.k; }
            until = std::min (until, std::max (1, arpClock.samplesUntil (beat, bps, adiv, cur[P::arpSwing])));
        }
        // note-offs first so a repeated key re-triggers cleanly
        for (auto& p : pend) if (p.used && ! p.on && p.samples <= 0) { p.used = false; voiceOff (p.key, 0); }
        for (auto& p : pend) if (p.used && p.on && p.samples <= 0)
        {
            for (auto& q : pend) if (q.used && ! q.on && q.key == p.key) q.used = false;
            voiceOn (p.key, 0, p.vel, p.lane, p.accent); p.on = false; p.samples = p.gate;
        }
        for (auto& p : pend) if (p.used) until = std::min (until, std::max (1, p.samples));

        if (tickLeft <= 0) { controlTick(); tickLeft = tickLen; }
        int c = std::min ({ until, tickLeft, smooth, kBlk }); if (e < numEv) c = std::min (c, std::max (1, ev[e].offset - done));

        // ---- audio
        for (int i = 0; i < c; ++i) bl[i] = br[i] = 0;
        for (auto& v : *voices) if (v.active) v.render (bl, br, c);
        fx.grains (bl, br, c, fxp, (int) cur[P::quality]);
        const float g = std::pow (10.0f, (cur[P::master] + cur[P::trim]) / 20) * 0.9f, trimG = std::pow (10.0f, cur[P::trim] / 20);
        for (int i = 0; i < c; ++i) { bl[i] *= trimG; br[i] *= trimG; }                              // trim before the drive stage keeps its character level-independent
        fx.process (bl, br, c, fxp, (float) bpmNow, (int) cur[P::quality]);
        const float gt = g / trimG, gs = (gt - gain) / (float) c, rel = 1 - std::exp (-1 / (0.15f * fs)); float pk = 0;
        for (int i = 0; i < c; ++i)
        {
            gain += gs; float o[2] = { bl[i] * gain, br[i] * gain };
            for (int k = 0; k < 2; ++k) { if (! std::isfinite (o[k])) o[k] = 0; const float y = o[k] - dcX[k] + (1 - 30.0f / fs) * dcY[k]; dcX[k] = o[k]; dcY[k] = y; o[k] = y; }
            const float m = std::max (std::fabs (o[0]), std::fabs (o[1])); limEnv = m > limEnv ? m : limEnv + rel * (m - limEnv);
            const float lg = limEnv > 0.7f ? (0.7f + 0.28f * std::tanh ((limEnv - 0.7f) / 0.28f)) / limEnv : 1.0f;      // output ceiling: 0.98
            L[done + i] = o[0] * lg; R[done + i] = o[1] * lg; pk = std::max (pk, m * lg);
            const int sp = telemetry.scopePos.load (std::memory_order_relaxed); telemetry.scope[sp].store ((o[0] + o[1]) * 0.5f * lg, std::memory_order_relaxed); telemetry.scopePos.store ((sp + 1) & (Telemetry::kScope - 1), std::memory_order_relaxed);
        }
        telemetry.peak.store (std::max (pk, telemetry.peak.load (std::memory_order_relaxed) * 0.995f), std::memory_order_relaxed);
        done += c; tickLeft -= c; smooth -= c; clockSamples += c; beat += c * bps; if (midiRun) midiBeat = std::min (midiBeat + c * bps, ((double) midiTicks + 0.98) / 24.0);   // glide between ticks, never past the next
        for (auto& p : pend) if (p.used) p.samples -= c;
    }
}
}
