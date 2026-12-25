#pragma once
// Offline host used by the tests, the preset level-matcher and the WAV renderer.
#include "../Source/Core/Engine.h"
#include <cstdio>
#include <string>
#include <vector>
namespace wp
{
struct Note { float t, len; int note; float vel; };
struct Audio { std::vector<float> l, r; float fs; };
inline Audio renderNotes (Engine& e, const float* p, const std::vector<Note>& notes, float secs, float fs, int block = 256, const std::vector<std::pair<float, Event>>& extra = {})
{
    Audio a; a.fs = fs; const int n = (int) (secs * fs); a.l.assign ((size_t) n, 0); a.r.assign ((size_t) n, 0);
    std::vector<std::pair<int, Event>> ev;
    for (auto& q : notes) { ev.push_back ({ (int) (q.t * fs), { Event::NoteOn, 0, 1, q.note, q.vel } }); ev.push_back ({ (int) ((q.t + q.len) * fs), { Event::NoteOff, 0, 1, q.note, 0 } }); }
    for (auto& q : extra) ev.push_back ({ (int) (q.first * fs), q.second });
    std::stable_sort (ev.begin(), ev.end(), [] (auto& x, auto& y) { return x.first < y.first; });
    size_t k = 0; std::vector<Event> b; Transport tr;
    for (int i = 0; i < n; i += block)
    {
        const int c = std::min (block, n - i); b.clear();
        while (k < ev.size() && ev[k].first < i + c) { auto q = ev[k++]; q.second.offset = q.first - i; b.push_back (q.second); }
        e.process (p, a.l.data() + i, a.r.data() + i, c, b.data(), (int) b.size(), tr);
    }
    return a;
}
inline bool writeWav (const std::string& path, const Audio& a)      // 24-bit stereo
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return false;
    const uint32_t n = (uint32_t) a.l.size(), data = n * 6, sr = (uint32_t) a.fs, rate = sr * 6, riff = 36 + data, sixteen = 16; const uint16_t pcm = 1, ch = 2, al = 6, bits = 24;
    auto w = [&] (const void* p, size_t s) { std::fwrite (p, 1, s, f); };
    w ("RIFF", 4); w (&riff, 4); w ("WAVEfmt ", 8); w (&sixteen, 4); w (&pcm, 2); w (&ch, 2); w (&sr, 4); w (&rate, 4); w (&al, 2); w (&bits, 2); w ("data", 4); w (&data, 4);
    for (uint32_t i = 0; i < n; ++i) for (float v : { a.l[i], a.r[i] }) { const int32_t s = (int32_t) (clampv (v, -1.0f, 1.0f) * 8388607.0f); w (&s, 3); }
    std::fclose (f); return true;
}
inline float rms (const std::vector<float>& v, size_t a, size_t b) { double s = 0; b = std::min (b, v.size()); for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return b > a ? (float) std::sqrt (s / (double) (b - a)) : 0; }
inline float peakOf (const std::vector<float>& v) { float m = 0; for (float x : v) m = std::max (m, std::fabs (x)); return m; }
}
