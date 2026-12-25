#pragma once
#include "../Parameters/Parameters.h"
namespace wp
{
// Musical grid shared by arpeggiator and sequencer. Works in beats, so steps land on exact samples at any
// tempo, block size or sample rate, and re-locks after a host loop or jump.
struct StepClock
{
    double origin = 0; int64_t k = 0; bool running = false;
    void start (double beat) { origin = beat; k = 0; running = true; }
    void lock (double beat, double div) { origin = 0; k = (int64_t) std::ceil (beat / div - 1.0e-6); running = true; }
    void stop() { running = false; }
    double time (int64_t i, double div, double swing) const { return origin + (double) i * div + ((i & 1) ? swing * div * 0.6 : 0.0); }
    // samples until the next step (0 = due now)
    int samplesUntil (double beat, double beatsPerSample, double div, double swing) const
    {
        const double d = (time (k, div, swing) - beat) / beatsPerSample;
        return d <= 0.5 ? 0 : (int) std::min (1.0e8, std::floor (d + 0.5));
    }
    void relockIfJumped (double beat, double div)
    {
        const double e = time (k, div, 0) - beat;
        if (e > div * 2.5 || e < -div * 1.5) k = (int64_t) std::ceil ((beat - origin) / div - 1.0e-6);
    }
};
}
