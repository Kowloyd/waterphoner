#pragma once
#include "../Parameters/Parameters.h"
namespace wp
{
struct HeldKey { int note = 0, ch = 1; float vel = 0; bool phys = true; };

struct Arpeggiator
{
    int step = 0, dirSign = 1; Rng rng;
    void restart() { step = 0; dirSign = 1; }
    struct Out { int count = 0; int note[kMaxVoices] {}; float vel[kMaxVoices] {}; };

    // keys = held notes in the order they were pressed
    Out next (const float* p, const HeldKey* keys, int n)
    {
        Out o; if (n <= 0) return o;
        n = std::min (n, 16); int idx[16]; for (int i = 0; i < n; ++i) idx[i] = i;
        const int mode = (int) p[P::arpMode], oct = std::max (1, (int) p[P::arpOct]);
        if (mode != 4) std::sort (idx, idx + n, [&] (int a, int b) { return keys[a].note < keys[b].note; });
        const int total = n * oct; int len = total;
        if (mode == 2) len = std::max (1, 2 * total - 2); else if (mode == 5) len = oct; else if (mode == 6) len = std::max (2, oct + 1); else if (mode == 7) len = 8;
        const int dir = (int) p[P::arpDir];
        int s = step % len; if (dir == 1 || (dir == 2 && dirSign < 0)) s = len - 1 - s;
        if (++step >= len) { step = 0; if (dir == 2) dirSign = -dirSign; }

        auto put = [&] (int i, int octave) { if (o.count < kMaxVoices) { const auto& k = keys[idx[i]]; o.note[o.count] = k.note + 12 * octave; o.vel[o.count++] = k.vel; } };
        switch (mode)
        {
            case 1: s = total - 1 - s; put (s % n, s / n); break;
            case 2: { const int q = s < total ? s : len - s; put (q % n, q / n); break; }
            case 3: { const int q = (int) (rng.uni() * 0.9999f * (float) total); put (q % n, q / n); break; }
            case 5: for (int i = 0; i < n; ++i) put (i, s); break;
            case 6: put (0, s); break;
            case 7: { const int c = (int) p[kArpBase + s]; if (c > 0) put ((c - 1) % n, ((c - 1) / n) % 4); break; }
            default: put (s % n, s / n); break;
        }
        return o;
    }
};
}
