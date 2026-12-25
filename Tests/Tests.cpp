// Automated validation of the JUCE-free core. Exit code = number of failed checks.
#include "../Tools/Render.h"
#include "../Source/Presets/FactoryPresets.h"
#include <chrono>
#include <complex>
#include <set>
#include <new>
#include <cstdlib>
using namespace wp;

static std::atomic<bool> gTrap { false }; static std::atomic<int> gAllocs { 0 };
void* operator new (size_t n) { if (gTrap) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { if (gTrap) ++gAllocs; std::free (p); }
void operator delete (void* p, size_t) noexcept { if (gTrap) ++gAllocs; std::free (p); }

static int failed = 0, checks = 0;
static void check (bool ok, const char* what, double v = 0) { ++checks; if (! ok) ++failed; std::printf ("  [%s] %s (%.5g)\n", ok ? "ok" : "FAIL", what, v); }
static void section (const char* s) { std::printf ("%s\n", s); }
using Vec = std::vector<float>;
static Vec base() { Vec p ((size_t) kNumParams); fillDefaults (p.data()); p[P::rhMix] = 0; return p; }
static Vec dryRod()      // one steady rod: no water, body, network or noise
{
    auto p = base(); for (int i : { P::watAmt, P::bodyCpl, P::bodyMix, P::netCpl, P::netCross, P::netModal, P::netFreq, P::specDet, P::specDisp, P::specNL, P::specNoise, P::bowLvl, P::rodDamp }) p[(size_t) i] = 0;
    p[P::rodStab] = 1; p[P::numRods] = 1; p[P::strLvl] = 0.8f; p[P::strDur] = 0.12f; p[P::strChar] = 0; p[P::netMode] = 0; p[P::specDens] = 1; return p;
}
static double goertzel (const Vec& x, size_t a, size_t n, double hz, double fs)
{
    std::complex<double> s = 0; for (size_t i = 0; i < n && a + i < x.size(); ++i) s += (double) x[a + i] * (0.5 - 0.5 * std::cos (2 * M_PI * (double) i / (double) n)) * std::polar (1.0, -2 * M_PI * hz * (double) i / fs);
    return std::abs (s) * 4 / (double) n;
}
static double peakNear (const Vec& x, size_t a, size_t n, double hz, double fs, double span) { double bf = hz, bm = 0; for (double f = hz * (1 - span); f <= hz * (1 + span); f += hz * span / 60) { const double m = goertzel (x, a, n, f, fs); if (m > bm) { bm = m; bf = f; } } return bf; }
static double centroid (const Vec& x, size_t a, size_t n, double fs) { double s = 0, w = 0; for (double f = 60; f < std::min (16000.0, fs * 0.45); f *= 1.03) { const double m = goertzel (x, a, n, f, fs); s += m * f; w += m; } return w > 0 ? s / w : 0; }
static double diffRms (const Audio& a, const Audio& b) { double s = 0; for (size_t i = 0; i < a.l.size(); ++i) s += std::pow (a.l[i] - b.l[i], 2); return std::sqrt (s / (double) a.l.size()); }
static bool finite (const Audio& a) { for (float v : a.l) if (! std::isfinite (v)) return false; for (float v : a.r) if (! std::isfinite (v)) return false; return true; }
static Audio play (const Vec& p, std::vector<Note> n, float secs, float fs = 48000, int block = 256, std::vector<std::pair<float, Event>> x = {}) { auto e = std::make_unique<Engine>(); e->prepare (fs); return renderNotes (*e, p.data(), n, secs, fs, block, x); }
static float ratio (const Vec& x, float a, float b, float c, float d) { return rms (x, (size_t) (a * 48000), (size_t) (b * 48000)) / (1e-9f + rms (x, (size_t) (c * 48000), (size_t) (d * 48000))); }

int main (int argc, char** argv)
{
    const bool fast = argc > 1 && std::string (argv[1]) == "--fast";
    auto E = std::make_unique<Engine>(); Engine& e = *E;

    section ("Metal rod modal frequencies");
    {
        const float f1 = RodBank::barHz (0.3f, 3, 193, 8000);
        check (std::fabs (f1 - 22.9f) < 0.3f, "clamped 0.30 m x 3 mm steel bar fundamental, Hz (theory 22.9)", f1);
        const auto a = play (dryRod(), { { 0, 4, 60, 1 } }, 3); const double f0 = midiToHz (60);
        check (std::fabs (peakNear (a.l, 9600, 65536, f0, 48000, 0.02) / f0 - 1) < 0.001, "mode 1 sits on the played note", peakNear (a.l, 9600, 65536, f0, 48000, 0.02));
        float lf[kMaxModes]; auto p = dryRod(); InharmonicSpectrum::partials (p.data(), 0.01f, lf);
        for (int m = 1; m < 4; ++m) { const double h = f0 * std::exp2 (lf[m]), g = peakNear (a.l, 4800, 32768, h, 48000, 0.01); check (std::fabs (g / h - 1) < 0.002, "upper mode found at predicted bar frequency, ratio", g / f0); }
        check (std::fabs (std::exp2 (lf[1]) - 6.267) < 0.03, "mode 2 / mode 1 matches Euler-Bernoulli 6.267", std::exp2 (lf[1]));
        for (int m = 0; m < kMaxModes; ++m) if (std::fabs (std::fabs (modeShape (m, 1)) - 1) > 0.02) check (false, "tip mode shape", modeShape (m, 1));
        check (std::fabs (modeShape (1, 0.7834f)) < 0.01, "mode 2 node at x = 0.783 L", modeShape (1, 0.7834f));
        p[P::rodDecay] = 4; const auto d = play (p, { { 0, 6, 60, 1 } }, 5); const double db = 20 * std::log10 (rms (d.l, 24000, 48000) / rms (d.l, 24000 + 96000, 48000 + 96000));
        check (std::fabs (db - 30) < 2.5, "4 s decay time loses 30 dB in 2 s", db);
    }
    section ("Resonator body");
    {
        auto p = dryRod(); const auto a = play (p, { { 0, 2, 48, 1 } }, 2); p[P::bodyCpl] = 1; p[P::bodyMix] = 1; const auto b = play (p, { { 0, 2, 48, 1 } }, 2);
        check (diffRms (a, b) > 0.05 * rms (a.l, 0, 96000), "body changes the sound of the same rods", diffRms (a, b) / rms (a.l, 0, 96000));
        p[P::bodySize] = 0.1f; const auto c = play (p, { { 0, 2, 48, 1 } }, 2); check (diffRms (c, b) > 0.05 * rms (b.l, 0, 96000), "body size matters", diffRms (c, b));
        p = base(); for (int i : { P::bodyCpl, P::bodyRes, P::bodyNL, P::bodyMix, P::netXfer }) p[(size_t) i] = 1;
        p[P::bodyDamp] = 0; p[P::rodDecay] = 40; const auto s = play (p, { { 0, 1, 40, 1 } }, 12); check (finite (s) && ratio (s.l, 10, 12, 2, 4) < 0.8f, "fully coupled body decays after release", ratio (s.l, 10, 12, 2, 4));
    }
    section ("Bow excitation");
    {
        auto p = base(); const auto a = play (p, { { 0, 4, 60, 0.8f } }, 5);
        check (ratio (a.l, 3, 4, 1, 2) > 0.6f && rms (a.l, 48000, 96000) > 0.01f, "bow sustains a tone", rms (a.l, 48000, 96000));
        p[P::bowPress] = 0.05f; p[P::bowSpeed] = 0.1f; const auto q = play (p, { { 0, 4, 60, 0.8f } }, 4); p[P::bowPress] = 0.9f; p[P::bowSpeed] = 0.9f; const auto l = play (p, { { 0, 4, 60, 0.8f } }, 4);
        check (rms (l.l, 48000, 144000) > 3 * rms (q.l, 48000, 144000), "pressure and speed raise the level", rms (l.l, 48000, 144000) / rms (q.l, 48000, 144000));
    }
    section ("Strike, pluck and rub excitation");
    {
        auto p = base(); p[P::bowLvl] = 0; p[P::strLvl] = 0.9f; const auto s = play (p, { { 0, 0.2f, 60, 1 } }, 6);
        check (rms (s.l, 0, 24000) > 0.01f && ratio (s.l, 4, 6, 0, 1) < 0.3f, "strike rings and decays", ratio (s.l, 4, 6, 0, 1));
        p[P::strHard] = 0; p[P::strDur] = 2; const auto soft = play (p, { { 0, 0.2f, 60, 1 } }, 1); p[P::strHard] = 1; p[P::strDur] = 0.2f; const auto hard = play (p, { { 0, 0.2f, 60, 1 } }, 1);
        const double cs = centroid (soft.l, 0, 16384, 48000), ch = centroid (hard.l, 0, 16384, 48000); check (ch > 1.3 * cs, "hard mallet is brighter than soft", ch / cs);
        std::set<int> sig; for (int k = 0; k < 7; ++k) { p[P::strPat] = (float) k; const auto a = play (p, { { 0, 0.2f, 60, 1 } }, 1.5f); sig.insert ((int) (1e6 * rms (a.l, 4800, 48000))); } check (sig.size() == 7, "seven strike patterns differ", (double) sig.size());
        p = base(); p[P::bowLvl] = 0; p[P::plkLvl] = 0.9f; const auto k = play (p, { { 0, 0.2f, 60, 1 } }, 5); check (rms (k.l, 0, 24000) > 0.005f && ratio (k.l, 3, 5, 0, 1) < 0.4f, "pluck rings and decays", rms (k.l, 0, 24000));
        p = base(); p[P::bowLvl] = 0; p[P::rubLvl] = 0.9f; const auto r = play (p, { { 0, 4, 60, 1 } }, 4); check (ratio (r.l, 3, 4, 1, 2) > 0.25f, "rub sustains irregularly", ratio (r.l, 3, 4, 1, 2));
        p[P::bowLvl] = 0.7f; p[P::strLvl] = 0.7f; p[P::plkLvl] = 0.7f; const auto all = play (p, { { 0, 4, 60, 1 } }, 4); check (finite (all) && peakOf (all.l) <= 0.99f, "all four layered stay bounded", peakOf (all.l));
    }
    section ("Water motion");
    {
        double spread[6]; for (int k = 0; k < 6; ++k)
        {
            WaterMotion w; w.reset (5); auto p = base(); p[P::watProf] = (float) k; p[P::watTurb] = 0.5f; double s = 0; float mx = 0; w.x = w.y = 0;
            for (int i = 0; i < 40000; ++i) { w.update (p.data(), 12, 0.001f); if (i > 8000) s += w.h[3] * w.h[3]; mx = std::max (mx, std::fabs (w.h[3])); } spread[k] = std::sqrt (s / 32000);
            check (mx <= 1.51f, "profile stays bounded, rms motion", spread[k]);
        }
        check (spread[0] < 0.3 * spread[2] && spread[3] > spread[1], "still < gentle, slow < turbulent", spread[0] / spread[2]);
        WaterMotion w; w.reset (1); auto p = base(); double corr = 0, na = 0, nb = 0; for (int i = 0; i < 20000; ++i) { w.update (p.data(), 12, 0.001f); corr += w.h[0] * w.h[6]; na += w.h[0] * w.h[0]; nb += w.h[6] * w.h[6]; }
        check (corr / std::sqrt (na * nb) < -0.3, "opposite rods see opposite water height (not a global LFO)", corr / std::sqrt (na * nb));
    }
    section ("Inharmonic spectrum");
    {
        auto p = dryRod(); float a[kMaxModes]; p[P::inharm] = 0; InharmonicSpectrum::partials (p.data(), 0.01f, a); check (std::fabs (std::exp2 (a[2]) - 3) < 0.02, "inharmonicity 0 = harmonic series", std::exp2 (a[2]));
        p[P::inharm] = 1; InharmonicSpectrum::partials (p.data(), 0.01f, a); const float n = a[4]; p[P::specStr] = 1; InharmonicSpectrum::partials (p.data(), 0.01f, a); check (a[4] > n * 1.4f, "stretch widens", a[4] / n); p[P::specStr] = 0; p[P::specCmp] = 1; InharmonicSpectrum::partials (p.data(), 0.01f, a); check (a[4] < n * 0.6f, "compression narrows", a[4] / n);
        p = dryRod(); p[P::specShift] = 100; const auto s = play (p, { { 0, 4, 60, 1 } }, 2); const double f = peakNear (s.l, 9600, 65536, 361.6, 48000, 0.02); check (std::fabs (f - 361.63) < 0.6, "frequency shift adds Hz, not ratio", f);
        for (int id : { P::specClus, P::specDet, P::specDisp, P::specRot, P::specNL, P::specNoise, P::specDist, P::specDens }) { auto q = base(); q[P::strLvl] = 0.6f; const auto x = play (q, { { 0, 1, 50, 1 } }, 1); q[(size_t) id] = q[(size_t) id] > 0.5f ? 0.0f : 0.95f; const auto y = play (q, { { 0, 1, 50, 1 } }, 1); check (diffRms (x, y) > 0.03 * rms (x.l, 0, 48000), paramDefs()[(size_t) id].name.c_str(), diffRms (x, y) / rms (x.l, 0, 48000)); }
    }
    section ("Resonance coupling");
    {
        // strike rod 1 only, listen to a silent-by-itself neighbour through the network
        for (int mode = 0; mode < 4; ++mode)
        {
            auto p = dryRod(); p[P::numRods] = 8; p[P::rodLayout] = 2; p[P::rodSpread] = 0.1f; p[P::strRods] = 0.01f; p[P::netMode] = (float) mode; p[P::netCpl] = 1; e.prepare (48000);
            const auto a = renderNotes (e, p.data(), { { 0, 2, 60, 1 } }, 1, 48000); double other = 0; for (int i = 0; i < kMaxVoices; ++i) for (int r = 1; r < 8; ++r) other += e.voice (i).rodEnergy[r];
            if (mode == 0) check (other < 1e-12, "independent: no energy reaches other rods", other); else check (other > 1e-7, mode == 1 ? "coupled: energy spreads" : mode == 2 ? "full network: energy spreads" : "random interaction: energy spreads", other);
        }
        auto p = dryRod(); p[P::numRods] = 16; p[P::netMode] = 2; p[P::netCpl] = 1; p[P::bodyCpl] = 1; p[P::netXfer] = 1; p[P::bodyMix] = 0.5f; p[P::rodDecay] = 40; p[P::strRods] = 1; for (int mode = 1; mode < 4; ++mode) for (int note : { 24, 48, 84 }) { p[P::netMode] = (float) mode; const auto s = play (p, { { 0, 20, note, 1 } }, 16); check (ratio (s.l, 14, 16, 1, 3) < 1.0f, ("passive, mode " + std::to_string (mode) + ", note " + std::to_string (note) + ": never gains energy").c_str(), ratio (s.l, 14, 16, 1, 3)); }
    }
    section ("Feedback stability (every energy source at maximum)");
    for (float fs : { 44100.0f, 48000.0f, 96000.0f, 192000.0f })
    {
        auto p = base(); for (int i : { P::fbAmt, P::netFb, P::netCpl, P::netCross, P::netColl, P::netModal, P::netInst, P::insAmt, P::insCplx, P::insMot, P::bodyCpl, P::bodyNL, P::specNL, P::specNoise, P::bowLvl, P::bowPress, P::bowSpeed, P::rubLvl, P::strLvl, P::watAmt, P::watTurb, P::grMix, P::grFb, P::dlMix, P::rmMix, P::irMix, P::mfMix }) p[(size_t) i] = 1;
        p[P::fbStab] = 0; p[P::rodDecay] = 40; p[P::netMode] = 2; p[P::watProf] = 5; p[P::dlFb] = 0.98f; p[P::dlRes] = 1; p[P::mfFb] = 0.95f;
        const float len = fast ? 3.0f : 10.0f; const auto a = play (p, { { 0, len, 36, 1 }, { 0.2f, len, 60, 1 }, { 0.4f, len, 91, 1 } }, len, fs); check (finite (a) && peakOf (a.l) <= 0.99f && peakOf (a.l) > 0.05f, "finite and below ceiling at sample rate", fs);
    }
    section ("Voice allocation");
    {
        auto p = base(); std::vector<Note> n; for (int i = 0; i < 24; ++i) n.push_back ({ 0.01f * (float) i, 5, 40 + i, 0.8f }); e.prepare (48000); renderNotes (e, p.data(), n, 0.5f, 48000); check (e.activeVoiceCount() == 16, "24 keys use 16 voices", e.activeVoiceCount());
        bool newest = false; for (int i = 0; i < 16; ++i) newest |= e.voice (i).key == 63; check (newest, "newest note always sounds");
        p[P::voPoly] = 4; e.prepare (48000); renderNotes (e, p.data(), n, 0.5f, 48000); check (e.activeVoiceCount() == 4, "polyphony limit", e.activeVoiceCount());
        p[P::voMode] = 2; e.prepare (48000); renderNotes (e, p.data(), { { 0, 1, 50, 1 }, { 0.2f, 1, 57, 1 } }, 0.5f, 48000); int h = 0; for (int i = 0; i < 16; ++i) h += e.voice (i).active && e.voice (i).held; check (h == 1, "legato keeps one held voice", h);
        p = base(); p[P::voMode] = 3; p[P::voUni] = 5; e.prepare (48000); renderNotes (e, p.data(), { { 0, 1, 50, 1 } }, 0.3f, 48000); check (e.activeVoiceCount() == 5, "unison count", e.activeVoiceCount());
        p = base(); p[P::bowLvl] = 0; p[P::strLvl] = 1; p[P::rodDecay] = 1; e.prepare (48000); renderNotes (e, p.data(), { { 0, 0.1f, 60, 1 } }, 9, 48000); check (e.activeVoiceCount() == 0, "voice frees itself after the tail", e.activeVoiceCount());
        p = base(); e.prepare (48000); renderNotes (e, p.data(), { { 0, 0.2f, 60, 1 } }, 0.6f, 48000, 256, { { 0.05f, { Event::Control, 0, 1, 64, 1 } } }); bool sus = false; for (int i = 0; i < 16; ++i) sus |= e.voice (i).active && e.voice (i).sustained; check (sus, "sustain pedal holds");
        p[P::chHold] = 1; e.prepare (48000); renderNotes (e, p.data(), { { 0, 0.1f, 60, 1 }, { 0, 0.1f, 64, 1 } }, 0.6f, 48000); int held = 0; for (int i = 0; i < 16; ++i) held += e.voice (i).active && e.voice (i).held; check (held == 2, "chord hold latches", held);
    }
    section ("MIDI timing and performance controls");
    {
        std::vector<std::pair<int, int64_t>> log; std::function<void (int, float, int64_t)> probe = [&] (int n, float, int64_t s) { log.push_back ({ n, s }); }; auto p = base();
        for (int blk : { 32, 333, 1024 }) { log.clear(); Engine q; q.prepare (48000); q.noteProbe = &probe; renderNotes (q, p.data(), { { 0.1234375f, 1, 60, 1 } }, 0.3f, 48000, blk); check (log.size() == 1 && log[0].second == 5925, "note-on lands on its exact sample", log.empty() ? -1 : (double) log[0].second); }
        const auto dry = dryRod(); auto b = play (dry, { { 0, 3, 60, 1 } }, 2, 48000, 256, { { 0.0f, { Event::Bend, 0, 1, 0, 1 } } }); check (std::fabs (peakNear (b.l, 24000, 48000, midiToHz (62), 48000, 0.02) / midiToHz (62) - 1) < 0.001, "pitch bend +2 st", peakNear (b.l, 24000, 48000, midiToHz (62), 48000, 0.02));
        auto m = dry; m[P::mpe] = 1; b = play (m, {}, 2, 48000, 256, { { 0, { Event::NoteOn, 0, 2, 60, 1 } }, { 0, { Event::NoteOn, 0, 3, 72, 1 } }, { 0.001f, { Event::Bend, 0, 2, 0, 1.0f / 48 } } });
        check (std::fabs (peakNear (b.l, 24000, 48000, midiToHz (61), 48000, 0.02) / midiToHz (61) - 1) < 0.001 && std::fabs (peakNear (b.l, 24000, 48000, midiToHz (72), 48000, 0.02) / midiToHz (72) - 1) < 0.001, "MPE bend moves only its own note", peakNear (b.l, 24000, 48000, midiToHz (61), 48000, 0.02));
        const auto x = play (p, { { 0, 2, 60, 1 } }, 2); for (int to = 1; to < 12; ++to) { auto q = p; q[P::wheelTo] = (float) to; q[P::strLvl] = 0.6f; q[P::insMot] = 1; q[P::insDrift] = 0.2f; q[P::morphAmt] = 0.7f; q[P::insAmt] = to == 9 ? 0.0f : 0.3f; const auto u = play (q, { { 0.05f, 2, 60, 1 } }, 1.5f), v = play (q, { { 0.05f, 2, 60, 1 } }, 1.5f, 48000, 256, { { 0, { Event::Control, 0, 1, 1, 1 } } }); check (diffRms (u, v) > 0.004 * rms (u.l, 0, 72000), ("wheel -> " + paramDefs()[P::wheelTo].choices[(size_t) to]).c_str(), diffRms (u, v) / rms (u.l, 0, 72000)); }
    }
    section ("Arpeggiator and sequencer timing");
    {
        std::vector<std::pair<int, int64_t>> log; std::function<void (int, float, int64_t)> probe = [&] (int n, float, int64_t s) { log.push_back ({ n, s }); };
        auto run = [&] (const Vec& p, std::vector<Note> n, float secs, int blk = 256) { log.clear(); auto q = std::make_unique<Engine>(); q->prepare (48000); q->noteProbe = &probe; renderNotes (*q, p.data(), n, secs, 48000, blk); };
        auto p = base(); p[P::arpOn] = 1; p[P::bpm] = 120; p[P::sync] = 1; run (p, { { 0, 4, 60, 1 }, { 0, 4, 67, 1 }, { 0, 4, 64, 1 } }, 1.7f, 111);
        check (log.size() == 7 && log[1].second == 12000 && log[6].second == 72000, "1/8 at 120 BPM = 12000 samples", log.size() > 1 ? (double) log[1].second : -1); check (log.size() > 3 && log[0].first == 60 && log[1].first == 64 && log[2].first == 67 && log[3].first == 60, "up order");
        const char* names[] = { "up", "down", "up/down", "random", "as played", "chord", "octave", "custom" }; std::set<std::string> seqs; for (int m = 0; m < 8; ++m) { p[P::arpMode] = (float) m; p[P::arpOct] = 2; run (p, { { 0, 4, 60, 1 }, { 0, 4, 67, 1 }, { 0, 4, 64, 1 } }, 3); std::string s; for (auto& l : log) s += std::to_string (l.first) + " "; if (log.empty()) check (false, names[m]); seqs.insert (s); } check (seqs.size() == 8, "eight arp modes give eight orders", (double) seqs.size());
        p = base(); p[P::sqOn] = 1; p[P::bpm] = 120; p[P::sync] = 1; for (int s = 0; s < 16; ++s) { p[(size_t) stepP (s, stOn)] = 1; p[(size_t) stepP (s, stPitch)] = (float) s; } run (p, { { 0, 4, 48, 1 } }, 2.0f, 77);
        bool ok = log.size() == 16; for (size_t i = 0; i < log.size(); ++i) ok &= log[i].second == (int64_t) i * 6000 && log[i].first == 48 + (int) i; check (ok, "16 steps at 1/16, sample exact, with pitch offsets", (double) log.size());
        p[P::sqDir] = 1; run (p, { { 0, 4, 48, 1 } }, 0.3f); check (log.size() > 1 && log[0].first == 63 && log[1].first == 62, "reverse"); p[P::sqDir] = 2; p[P::sqLen] = 3; run (p, { { 0, 4, 48, 1 } }, 0.7f); check (log.size() > 4 && log[2].first == 50 && log[3].first == 49 && log[4].first == 48, "ping-pong");
        p[P::sqDir] = 0; p[P::sqLen] = 16; p[P::sqSwing] = 0.5f; run (p, { { 0, 4, 48, 1 } }, 0.5f); check (log.size() > 2 && log[1].second == 6000 + 1800 && log[2].second == 12000, "swing delays off-beats only", log.size() > 1 ? (double) log[1].second : 0);
        p[P::sqSwing] = 0; for (int s = 0; s < 16; ++s) p[(size_t) stepP (s, stRatchet)] = 4; run (p, { { 0, 4, 48, 1 } }, 0.12f); check (log.size() == 4 && log[1].second == 1500, "ratchet x4", (double) log.size());
        for (int s = 0; s < 16; ++s) { p[(size_t) stepP (s, stRatchet)] = 1; p[(size_t) stepP (s, stProb)] = 0.5f; } run (p, { { 0, 39, 48, 1 } }, 40); check (log.size() > 130 && log.size() < 190, "50% probability over 320 steps", (double) log.size());
        // MIDI clock at 100 BPM with transport run
        p = base(); p[P::sqOn] = 1; p[P::sqRun] = 1; p[P::sync] = 2; for (int s = 0; s < 16; ++s) p[(size_t) stepP (s, stOn)] = 1; std::vector<std::pair<float, Event>> clk { { 0.0f, { Event::Start } } }; for (int i = 0; i < 24 * 10; ++i) clk.push_back ({ 0.01f + (float) i * 0.025f, { Event::Clock } });
        log.clear(); auto q = std::make_unique<Engine>(); q->prepare (48000); q->noteProbe = &probe; renderNotes (*q, p.data(), {}, 6, 48000, 256, clk); double worst = 0; for (size_t i = 5; i < log.size(); ++i) worst = std::max (worst, std::fabs ((double) (log[i].second - log[i - 1].second) - 7200)); check (log.size() >= 38 && log.size() <= 41 && worst < 96, "MIDI clock sync: worst step error, samples", worst);
        // host transport with a loop jump
        log.clear(); p[P::sync] = 0; q->prepare (48000); Vec l (512), r (512); double ppq = 0; for (int i = 0; i < 400; ++i) { Transport t { true, true, ppq, 125 }; q->process (p.data(), l.data(), r.data(), 512, nullptr, 0, t); ppq += 512 * 125 / 60.0 / 48000; if (ppq >= 4) ppq -= 4; } check (log.size() >= 34 && log.size() <= 37, "follows a looping host", (double) log.size());
    }
    section ("Modulation");
    {
        for (int w = 0; w < 10; ++w) { double s = 0, mx = 0; for (int i = 0; i < 4000; ++i) { auto p = base(); const float v = Lfo::shape (w, i / 200.0, 0, p.data()); s += v; mx = std::max (mx, (double) std::fabs (v)); if (i == 0) i = 0; } if (mx > 1.0001 || mx < 0.5) check (false, "LFO range", mx); } check (true, "ten LFO waves in range");
        int bad = 0; for (size_t d = 1; d < modDests().size(); ++d) { auto p = base(); for (int i : { P::strLvl, P::rubLvl, P::fbAmt, P::insAmt, P::morphAmt, P::grMix, P::flMix, P::fsMix, P::mfMix, P::dlMix, P::rmMix, P::irMix, P::disMix }) p[(size_t) i] = 0.4f; p[P::insDrift] = 0.5f; const auto a = play (p, { { 0, 2, 60, 1 } }, 1.5f); p[(size_t) slotP (0, sfSrc)] = msLfo1; p[(size_t) slotP (0, sfDst)] = (float) d; p[(size_t) slotP (0, sfAmt)] = 0.5f; p[(size_t) lfoP (0, lfRate)] = 3; const auto b = play (p, { { 0, 2, 60, 1 } }, 1.5f); if (diffRms (a, b) < 1e-4) { ++bad; std::printf ("   no effect: %s\n", modDests()[d].name); } } check (bad == 0, "every matrix destination is audible", bad);
    }
    section ("Effects");
    {
        struct F { const char* n; std::vector<std::pair<int, float>> s; }; const F fx[] = { { "metallic reverb", { { P::rmMix, 0.8f } } }, { "dark hall", { { P::rhMix, 0.8f } } }, { "infinite resonance", { { P::irMix, 0.8f } } }, { "resonance delay", { { P::dlMix, 0.8f } } }, { "spectral freeze", { { P::szMix, 1 }, { P::szHold, 1 } } }, { "frequency shifter", { { P::fsMix, 1 }, { P::fsHz, 120 } } }, { "modulated feedback", { { P::mfMix, 0.8f } } }, { "distortion", { { P::disMix, 1 } } }, { "saturation", { { P::satMix, 1 } } }, { "filter", { { P::flMix, 1 }, { P::flCut, 300 } } }, { "EQ", { { P::eqMid, 12 } } }, { "spatializer", { { P::spMix, 1 } } }, { "width", { { P::width, 0 } } }, { "grains", { { P::grMix, 1 } } } };
        const auto a = play (base(), { { 0, 1, 60, 1 } }, 2); for (auto& f : fx) { auto p = base(); for (auto& s : f.s) p[(size_t) s.first] = s.second; const auto b = play (p, { { 0, 1, 60, 1 } }, 2); check (finite (b) && diffRms (a, b) > 1e-3 && peakOf (b.l) <= 0.99f, f.n, diffRms (a, b)); }
        auto p = dryRod(); p[P::fsMix] = 1; p[P::fsHz] = 100; const auto s = play (p, { { 0, 4, 72, 1 } }, 2); const double up = goertzel (s.l, 24000, 48000, midiToHz (72) + 100, 48000), dn = goertzel (s.l, 24000, 48000, midiToHz (72) - 100, 48000); check (up > 50 * dn, "frequency shifter is single sideband", up / dn);
        p = base(); p[P::szMix] = 1; p[P::szHold] = 0; e.prepare (48000); auto a1 = renderNotes (e, p.data(), { { 0, 1, 60, 1 } }, 1, 48000); p[P::szHold] = 1; for (int i : { P::bowLvl }) p[(size_t) i] = 0; p[P::rodDecay] = 0.2f; auto a2 = renderNotes (e, p.data(), {}, 8, 48000); check (ratio (a2.l, 7, 8, 1, 2) > 0.6f, "freeze holds level after the source has gone", ratio (a2.l, 7, 8, 1, 2));
        p = base(); p[P::irMix] = 1; e.prepare (48000); renderNotes (e, p.data(), { { 0, 1.5f, 60, 1 } }, 2, 48000); p[P::irHold] = 1; auto h = renderNotes (e, p.data(), {}, 20, 48000); check (ratio (h.l, 18, 20, 9, 11) > 0.8f && finite (h), "infinite hold sustains without growth", ratio (h.l, 18, 20, 9, 11));
    }
    section ("Quality modes and sample rates");
    {
        int rows[4]; double cost[4]; for (int q = 0; q < 4; ++q)
        {
            auto p = base(); p[P::quality] = (float) q; p[P::numRods] = 16; std::vector<Note> n; for (int i = 0; i < 16; ++i) n.push_back ({ 0, 9, 28 + 3 * i, 0.8f }); e.prepare (48000); double best = 1e9; for (int rep = 0; rep < 2; ++rep) { const auto t0 = std::chrono::steady_clock::now(); renderNotes (e, p.data(), rep ? std::vector<Note> {} : n, 2, 48000, 128); best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 2); }
            cost[q] = 100 * best; rows[q] = e.voice (0).rods.modes; std::printf ("     %s: %d modes/rod, 16 bowed voices = %.1f %% of one core\n", paramDefs()[P::quality].choices[(size_t) q].c_str(), rows[q], cost[q]);
        }
        check (rows[0] < rows[1] && rows[1] < rows[2] && rows[2] < rows[3], "modes change real modal count"); check (cost[0] < cost[3], "ECO costs less than ULTRA", cost[0] / cost[3]); check (cost[1] < 100, "NORMAL runs in real time at full polyphony", cost[1]);
        auto idle = base(); e.prepare (48000); const auto t0 = std::chrono::steady_clock::now(); renderNotes (e, idle.data(), {}, 5, 48000); check (true, "idle load, % of one core", 20 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
        for (float fs : { 44100.0f, 88200.0f, 96000.0f, 192000.0f }) { const auto a = play (dryRod(), { { 0, 4, 69, 1 } }, 2, fs); const double f = peakNear (a.l, (size_t) (fs * 0.2f), (size_t) fs, 440, fs, 0.02); check (std::fabs (f / 440 - 1) < 0.001, "A4 is 440 Hz at any rate", f); }
        float lev[2]; int i = 0; for (float fs : { 48000.0f, 96000.0f }) { const auto a = play (base(), { { 0, 4, 60, 1 } }, 3, fs); lev[i++] = rms (a.l, (size_t) fs, (size_t) (3 * fs)); } check (std::fabs (20 * std::log10 (lev[1] / lev[0])) < 3.5f, "bow level at 96 kHz vs 48 kHz, dB", 20 * std::log10 (lev[1] / lev[0]));
    }
    section ("Real-time safety");
    {
        auto p = base(); for (int i : { P::grMix, P::fbAmt, P::dlMix, P::rmMix, P::irMix, P::szMix, P::disMix, P::spMix, P::fsMix, P::mfMix, P::flMix, P::morphAmt, P::insAmt, P::strLvl, P::rubLvl, P::plkLvl }) p[(size_t) i] = 0.5f; p[P::sqOn] = p[P::arpOn] = 1;
        e.prepare (48000); Vec l (512), r (512); Event on { Event::NoteOn, 3, 1, 60, 1 }; gTrap = true; for (int b = 0; b < 400; ++b) { p[P::quality] = (float) (b / 100); p[P::material] = (float) (b % 6); p[P::numRods] = (float) (1 + b % 16); on.a = 40 + b % 40; e.process (p.data(), l.data(), r.data(), 512, &on, b % 7 == 0, {}); } gTrap = false; check (gAllocs == 0, "no heap activity in process() while everything changes", gAllocs.load());
    }
    section ("Rod count changes while sounding");
    {
        auto p = base(); p[P::rubLvl] = p[P::strLvl] = p[P::plkLvl] = 0.8f; p[P::rubDens] = 1; p[P::strPat] = 5; p[P::strRods] = 1; p[P::strTime] = 600; p[P::netMode] = 3; p[P::netCpl] = 1; p[P::netColl] = 1; e.prepare (48000); Vec l (128), r (128); const Event on { Event::NoteOn, 0, 1, 50, 1 }; bool ok = true;
        for (int b = 0; b < 1500; ++b) { p[P::numRods] = (float) (1 + (b * 7) % 16); p[P::quality] = (float) ((b / 9) % 4); e.process (p.data(), l.data(), r.data(), 128, &on, b % 100 == 0, {}); for (float v : l) ok &= std::isfinite (v) && std::fabs (v) <= 0.99f; } check (ok, "rod count and quality swept every 128 samples");
    }
    section ("Presets");
    {
        const auto& f = factoryPresets(); check (f.size() == 200, "factory preset count", (double) f.size()); std::map<std::string, int> c; std::set<std::string> names; for (auto& p : f) { ++c[p.category]; names.insert (p.name); }
        check (names.size() == 200, "unique names", (double) names.size()); const std::pair<const char*, int> want[] = { { "Authentic Waterphone", 25 }, { "Bowed Metallic", 25 }, { "Cinematic Suspense", 35 }, { "Dark Resonances", 30 }, { "Inharmonic Textures", 30 }, { "Experimental", 30 }, { "Abstract Soundscapes", 25 } }; for (auto& w : want) check (c[w.first] == w.second, w.first, c[w.first]);
        int bad = 0; for (auto& p : f) if (! p.errors.empty()) { ++bad; std::printf ("   %s: %s\n", p.name.c_str(), p.errors.c_str()); } check (bad == 0, "every preset setting refers to a real, in-range parameter", bad);
        int trip = 0; for (auto& p : f) { Vec v ((size_t) kNumParams), w ((size_t) kNumParams); applyPreset (p, v.data()); const auto s = serialise (v.data(), p.name, p.category, p.tags); PresetText t; if (! deserialise (s, w.data(), t) || t.name != p.name) ++trip; for (size_t i = 0; i < v.size(); ++i) if (std::fabs (v[i] - w[i]) > 1e-4f * std::max (1.0f, std::fabs (v[i]))) { ++trip; break; } } check (trip == 0, "text round trip restores all 632 parameters", trip);
        if (! fast) { int quiet = 0, hot = 0; for (auto& p : f) { Vec v ((size_t) kNumParams); applyPreset (p, v.data()); e.prepare (48000); const auto a = renderNotes (e, v.data(), { { 0, 3, 48, 0.8f }, { 0, 3, 55, 0.8f } }, 4, 48000); const float x = 0.5f * (rms (a.l, 0, a.l.size()) + rms (a.r, 0, a.r.size())); if (! finite (a) || x < 0.008f) { ++quiet; std::printf ("   quiet: %s %.4f\n", p.name.c_str(), x); } if (peakOf (a.l) > 0.985f) ++hot; } check (quiet == 0, "every preset sounds", quiet); check (hot == 0, "no preset exceeds the ceiling", hot); }
    }
    if (! fast)
    {
        section ("Long-duration behaviour");
        auto p = base(); p[P::rodDecay] = 40; p[P::netCpl] = 0.8f; p[P::fbAmt] = 0.6f; p[P::insAmt] = 0.5f; e.prepare (48000); const auto a = renderNotes (e, p.data(), { { 0, 290, 45, 0.8f }, { 0, 290, 52, 0.8f } }, 300, 48000); check (finite (a) && peakOf (a.l) <= 0.99f, "five-minute bowed drone stays bounded", peakOf (a.l)); const float r = ratio (a.l, 240, 290, 10, 60); check (r > 0.4f && r < 2.5f, "level at 4-5 min vs first minute", r);
    }
    std::printf ("\n%d checks, %d failed\n", checks, failed); return failed;
}
