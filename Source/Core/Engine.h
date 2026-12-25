#pragma once
#include "../VoiceManager/Voice.h"
#include "../Effects/Effects.h"
#include "../Arpeggiator/Arpeggiator.h"
#include "../Sequencer/Sequencer.h"
#include <atomic>
#include <functional>
#include <memory>
namespace wp
{
struct Event
{
    enum Type { NoteOn, NoteOff, Bend, Control, ChanPressure, PolyPressure, Clock, Start, Continue, Stop, AllOff } type = NoteOn;
    int offset = 0, ch = 1, a = 0; float v = 0;      // a = note or controller, v = 0..1 (bend: -1..1)
};
struct Transport { bool valid = false, playing = false; double ppq = 0, bpm = 0; };

// Written by the audio thread with relaxed atomics, read by the GUI. No locks.
struct Telemetry
{
    std::atomic<float> rod[kMaxRods] {}, waterX { 0 }, waterY { 0 }, voice[kMaxVoices] {}, peak { 0 };
    std::atomic<int> step { -1 }, activeVoices { 0 };
    static constexpr int kScope = 4096; std::atomic<float> scope[kScope] {}; std::atomic<int> scopePos { 0 };
};

class Engine
{
public:
    Engine();
    void prepare (double sampleRate);                       // allocates; never call from the audio callback
    void reset();
    void process (const float* targetParams, float* L, float* R, int n, const Event* ev, int numEv, const Transport& t);
    int  activeVoiceCount() const { int c = 0; for (auto& v : *voices) c += v.active; return c; }
    const Voice& voice (int i) const { return (*voices)[(size_t) i]; }
    double tailSeconds() const { return 20.0; }
    Telemetry telemetry;
    std::function<void (int note, float vel, int64_t sample)>* noteProbe = nullptr;   // test hook
    int64_t sampleClock() const { return clockSamples; }

private:
    struct Pending { bool used = false, on = false; int samples = 0, key = 0; float vel = 0; bool accent = false; float lane[7] {}; int gate = 0; };
    void handle (const Event&);
    void keyDown (int note, int ch, float vel); void keyUp (int note, int ch);
    void voiceOn (int note, int ch, float vel, const float* lanes, bool accent);
    void voiceOff (int note, int ch); void releaseAll (bool hard);
    Voice& allocate (int limit);
    void controlTick(); void schedule (const Pending&); void doArp(); void doSeq(); void playStepNote (int note, float vel, int gate, const float* lanes, bool acc, int ratchet, int stepLen);
    float curve (float v) const; bool generating() const { return cur[P::arpOn] > 0.5f || cur[P::sqOn] > 0.5f; }

    std::unique_ptr<std::array<Voice, kMaxVoices>> voices; EffectsChain fx;
    float fs = 48000; float cur[kNumParams] {}, coef[kNumParams] {}, fxp[kNumFixed] {}; bool first = true;
    int tickLeft = 0, tickLen = 32; uint64_t order = 0; int rr = 0;
    HeldKey held[32]; int numHeld = 0; bool sustain = false; float lastPitch = 60;
    float bendCh[17] {}, pressCh[17] {}, slideCh[17] {}, poly[128] {}, wheel = 0, wheelS = 0, bendS = 0, lastBend = 0;
    double lfoClock[kNumLfos] {}; float rgPhase = 0, rgFrom = 0, rgTo = 0, randGen = 0; Rng rng;
    Pending pend[128]; Arpeggiator arp; Sequencer seq; StepClock arpClock, seqClock;
    double beat = 0, bpmNow = 100; bool playing = false, wasPlaying = false, wasArp = false, wasSeq = false, wasChord = false; int lastMode = 0;
    int64_t midiTicks = -1; double midiBeat = 0, midiBpm = 100; int64_t lastClockSample = -1; bool midiRun = false; int64_t clockSamples = 0;
    float gain = 1, limEnv = 0, dcX[2] {}, dcY[2] {};
    static constexpr int kBlk = 64; float bl[kBlk], br[kBlk];
};
}
