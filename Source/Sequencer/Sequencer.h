#pragma once
#include "StepClock.h"
namespace wp
{
struct Sequencer
{
    int count = 0; Rng rng; int current = -1;
    void restart() { count = 0; current = -1; }
    int advance (const float* p)
    {
        const int len = clampv ((int) p[P::sqLen], 1, kSteps), c = count++;
        switch ((int) p[P::sqDir])
        {
            case 1: current = len - 1 - c % len; break;
            case 2: { const int cyc = std::max (1, 2 * len - 2), q = c % cyc; current = q < len ? q : cyc - q; break; }
            case 3: current = (int) (rng.uni() * 0.9999f * (float) len); break;
            default: current = c % len; break;
        }
        return current;
    }
    bool fires (const float* p, int step) { const float* s = p + stepP (step, 0); return s[stOn] > 0.5f && (s[stProb] >= 0.999f || rng.uni() < s[stProb]); }
};
}
