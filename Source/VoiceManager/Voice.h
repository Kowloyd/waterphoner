#pragma once
#include "../DSP/Excitation/Excitation.h"
#include "../DSP/ResonatorBody/ResonatorBody.h"
#include "../DSP/WaterMotion/WaterMotion.h"
#include "../DSP/ResonanceInteraction/ResonanceNetwork.h"
#include "../DSP/ExperimentalSynthesis/Morph.h"
#include "../Modulation/Modulation.h"
namespace wp
{
struct QualitySpec { int modes, rods, tick; int driveOs; };
constexpr QualitySpec kQuality[4] = { { 4, 8, 64, 1 }, { 6, 16, 32, 1 }, { 8, 16, 32, 2 }, { 10, 16, 16, 2 } };

struct NoteStart
{
    int key = 60, channel = 1; float pitch = 60, vel = 0.8f, pan = 0; bool accent = false;
    float lane[7] {};             // sequencer lanes: bow, strike, water, inharm, density, morph, instability
    double lfoStart[kNumLfos] {};
};
struct TickContext                // shared by all voices for one control tick
{
    const float* all; const QualitySpec* q; const double* lfoClock; float fs, dt, wheel, randGen; float globalBend;
};

class Voice
{
public:
    void prepare (float fs, uint32_t seed);
    void kill();
    void start (const NoteStart&, bool legato, float glideFrom);
    void stop (bool hard);
    void setTargetPitch (float n) { target = n; }
    void tick (const TickContext&);                       // control rate
    void render (float* L, float* R, int n);              // audio rate, adds to L/R

    bool active = false, held = false, sustained = false;
    int key = -1, channel = 1, rrId = 0; uint64_t order = 0;
    float bend = 0, pressure = 0, slide = 0;              // per-note expression (semitones, 0..1, 0..1)
    float energy = 0, rodEnergy[kMaxRods] {};
    float ep[kNumVoiceParams] {};                         // effective parameters after modulation
    float srcVal[kNumModSrc] {};
    WaterMotion water; RodBank rods;
    int activeRows() const { return rowsUsed; }

private:
    template <int N> void run (float*, float*, int);
    void updateSpectrum (const TickContext&);
    void clearState();

    float fs = 48000, noteP = 60, target = 60, vel = 0.8f, unisonPan = 0, age = 0, relTime = 0;
    bool strikePending = false, released = false, choking = false, geometryDirty = true; int geomCount = 0;
    NoteStart ns; Adsr ampEnv, modEnv; Rng rng;
    BowModel bow; PulseBank pulses; RubModel rub; ResonatorBody body; ResonanceNetwork net;

    // modal state: complex rotation per mode (x = velocity, y = displacement). |rotation| < 1 always, so it cannot diverge.
    alignas (64) float x[kMaxModes][kMaxRods], y[kMaxModes][kMaxRods], c[kMaxModes][kMaxRods], s[kMaxModes][kMaxRods], g[kMaxModes][kMaxRods], in[kMaxModes][kMaxRods];
    alignas (64) float outV[kMaxRods], outD[kMaxRods], bowV[kMaxRods], fbW[kMaxRods], hashMul[kMaxRods];
    alignas (64) float bx[kBodyModes], by[kBodyModes], bc[kBodyModes], bs[kBodyModes], bg[kBodyModes], bcpl[kBodyModes];
    float phiB[kMaxModes] {}, phiS[kMaxModes] {}, phiR[kMaxModes] {}, phiP[kMaxModes] {}, phiC[kMaxModes] {};
    bool row[kMaxModes] {}; int rowsUsed = 0, modes = 6, lanes = 16;
    float kBody = 0, bodyNL = 0, bodyMix = 0.5f, rodMix = 1, crossK = 0, nzAmt = 0, outGain = 1, outTarget = 1, levL = 1, levR = 1;
    float insWalk[kMaxRods] {}, insFast[kMaxRods] {}, insAmp[kMaxRods] {}, stabWalk[kMaxRods] {}, noteDev[kMaxRods] {};
    float cplRnd = 0, noiseEnv[kMaxRods] {}, governor = 0, bodyOut = 0;
    // resonance feedback path
    static constexpr int kFbSize = 16384; float fbBuf[kFbSize]; int fbPos = 0; float fbDelay = 500, fbDelayTarget = 500, fbLp = 0, fbHp = 0, fbA = 0.3f, fbGain = 0, fbPhase = 0;
};
}
