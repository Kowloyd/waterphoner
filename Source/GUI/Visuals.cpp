#include "Visuals.h"
namespace ui
{
static void frame (juce::Graphics& g, juce::Component& c, const juce::String& title)
{
    const auto r = c.getLocalBounds().toFloat().reduced (1); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff101214), 0, 0, juce::Colour (0xff1a1d21), 0, r.getHeight(), false)); g.fillRoundedRectangle (r, 5); g.setColour (col::line); g.drawRoundedRectangle (r, 5, 1);
    if (title.isNotEmpty()) drawText (g, title, c.getLocalBounds().reduced (12, 0).removeFromTop (25), 12.5f, col::copperHi, juce::Justification::centredLeft, true);
}
void WaterphoneView::tick()
{
    auto& t = p.engine.telemetry; phase += 0.05f; for (int i = 0; i < wp::kMaxRods; ++i) e[i] += 0.35f * (juce::jmin (1.0f, t.rod[i].load (std::memory_order_relaxed) * 1.6f) - e[i]); wx += 0.4f * (t.waterX.load (std::memory_order_relaxed) - wx); wy += 0.4f * (t.waterY.load (std::memory_order_relaxed) - wy);
}
void WaterphoneView::paint (juce::Graphics& g)
{
    frame (g, *this, "RESONATOR"); const float W = (float) getWidth(), H = (float) getHeight(), cx = W / 2, by = H * 0.70f, bw = juce::jmin (W * 0.34f, 190.0f) * std::pow (p.param (wp::P::bodySize).real() / 0.22f, 0.22f), bh = bw * 0.27f, depth = bw * 0.62f;
    const int n = (int) p.param (wp::P::numRods).real(); const float spread = p.param (wp::P::rodSpread).real(), thick = p.param (wp::P::rodThick).real(); const int layout = (int) p.param (wp::P::rodLayout).real(); const auto seed = (uint32_t) p.param (wp::P::rodSeed).real(); const float maxH = H * 0.50f;
    struct Rod { float ang, x, y, h; int i; }; std::vector<Rod> rods; for (int i = 0; i < n; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / (float) n - 1.2f, len = std::exp2 (-spread * wp::RodBank::layoutOffset (layout, i, n, seed) + 0.5f * p.param (wp::rodP (i, wp::rfLen)).real()); rods.push_back ({ a, cx + std::cos (a) * bw * 0.93f, by + std::sin (a) * bh * 0.93f, maxH * juce::jlimit (0.15f, 1.15f, len), i }); }
    std::sort (rods.begin(), rods.end(), [] (auto& a, auto& b) { return a.y < b.y; });
    auto drawRod = [&] (const Rod& r)
    {
        const float en = e[r.i], sway = en * 5 * std::sin (phase * 9 + (float) r.i * 1.7f), lean = std::cos (r.ang) * 0.10f, w = juce::jlimit (1.6f, 6.0f, 0.9f + thick * 0.8f), x1 = r.x + lean * r.h + sway, y1 = r.y - r.h;
        juce::Path q; q.startNewSubPath (r.x, r.y); q.quadraticTo (r.x + lean * r.h * 0.5f, r.y - r.h * 0.5f, x1, y1);
        if (en > 0.02f) { g.setColour (col::copper.withAlpha (0.16f * en + 0.04f)); g.strokePath (q, juce::PathStrokeType (w + 12 * en, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
        const auto base = juce::Colour (0xff7d858d).interpolatedWith (col::copperHi, juce::jmin (1.0f, en * 1.4f)); g.setColour (base.darker (0.55f)); g.strokePath (q, juce::PathStrokeType (w + 1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); g.setColour (base); g.strokePath (q, juce::PathStrokeType (w * 0.62f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (-w * 0.12f, 0)); g.setColour (col::ink); g.fillEllipse (r.x - w, r.y - w * 0.4f, w * 2, w * 0.9f);
    };
    // bowl
    juce::Path bowl; bowl.startNewSubPath (cx - bw, by); bowl.cubicTo (cx - bw * 0.98f, by + depth * 0.72f, cx - bw * 0.5f, by + depth, cx, by + depth); bowl.cubicTo (cx + bw * 0.5f, by + depth, cx + bw * 0.98f, by + depth * 0.72f, cx + bw, by); bowl.closeSubPath();
    juce::ColourGradient steel (juce::Colour (0xff4b5158), cx - bw, by, juce::Colour (0xff22262a), cx + bw, by, false); steel.addColour (0.28, juce::Colour (0xffa9b1b8)); steel.addColour (0.42, juce::Colour (0xff5d646b)); steel.addColour (0.72, juce::Colour (0xff7b838a)); g.setGradientFill (steel); g.fillPath (bowl);
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, cx, by, juce::Colours::black.withAlpha (0.65f), cx, by + depth, false)); g.fillPath (bowl);
    g.setColour (juce::Colour (0xff0c0e10)); g.fillEllipse (cx - bw, by - bh, bw * 2, bh * 2);
    {   // water surface: an ellipse tilted by the real sloshing state
        const float amt = p.param (wp::P::watAmt).real(), lvl = by + bh * (0.55f - 0.6f * amt), sc = 0.55f + 0.38f * amt; juce::Path w, clip; clip.addEllipse (cx - bw * 0.97f, by - bh * 0.96f, bw * 1.94f, bh * 1.92f);
        for (int i = 0; i <= 60; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / 60, h = (wx * std::cos (a) + wy * std::sin (a)) * bh * 0.45f * amt + std::sin (a * 5 + phase * 2) * 0.7f; const juce::Point<float> q (cx + std::cos (a) * bw * sc, lvl + std::sin (a) * bh * sc - h); if (i == 0) w.startNewSubPath (q); else w.lineTo (q); } w.closeSubPath();
        juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (clip); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c4450), cx - bw + wx * 40, lvl - bh, juce::Colour (0xff15242c), cx + bw, lvl + bh, false)); g.fillPath (w); g.setColour (juce::Colour (0xff8fb3c2).withAlpha (0.55f)); g.strokePath (w, juce::PathStrokeType (1.3f));
    }
    g.setColour (juce::Colour (0xffc3cad0)); g.drawEllipse (cx - bw, by - bh, bw * 2, bh * 2, 2.2f); g.setColour (col::copper.withAlpha (0.8f)); juce::Path band; band.addCentredArc (cx, by + depth * 0.16f, bw * 0.985f, bh, 0, juce::MathConstants<float>::halfPi, juce::MathConstants<float>::pi * 1.5f, true); g.strokePath (band, juce::PathStrokeType (1.6f));
    for (auto& r : rods) drawRod (r);
}
void SpectrumView::tick()
{
    auto& t = p.engine.telemetry; const int pos = t.scopePos.load(); std::fill (buf.begin(), buf.end(), 0.0f); for (int i = 0; i < 4096; ++i) buf[(size_t) i] = t.scope[(pos + i) & 4095].load (std::memory_order_relaxed) * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / 4096)); fft.performFrequencyOnlyForwardTransform (buf.data());
    const float sr = (float) juce::jmax (8000.0, p.getSampleRate()); for (int k = 0; k < 200; ++k) { const float f0 = 40 * std::pow (400.0f, (float) k / 200), f1 = 40 * std::pow (400.0f, (float) (k + 1) / 200); int a = (int) (f0 / sr * 4096), b = juce::jmax (a + 1, (int) (f1 / sr * 4096)); float m = 0; for (int i = a; i < b && i < 2048; ++i) m = juce::jmax (m, buf[(size_t) i]); const float n = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (m / 1024, -90.0f) + 84) / 78); mag[k] += (n > mag[k] ? 0.6f : 0.14f) * (n - mag[k]); }
}
void SpectrumView::paint (juce::Graphics& g)
{
    frame (g, *this, "RESONANCE SPECTRUM"); auto r = getLocalBounds().toFloat().reduced (10); r.removeFromTop (18); const auto ax = r.removeFromBottom (15);
    for (float f : { 100.0f, 1000.0f, 10000.0f }) { const float x = r.getX() + r.getWidth() * std::log (f / 40) / std::log (400.0f); g.setColour (col::line.withAlpha (0.6f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom()); drawText (g, f < 1000 ? "100 Hz" : f < 9999 ? "1 kHz" : "10 kHz", { (int) x - 25, (int) ax.getY(), 50, 15 }, 11, col::dim, juce::Justification::centred); }
    juce::Path q; q.startNewSubPath (r.getX(), r.getBottom()); for (int k = 0; k < 200; ++k) q.lineTo (r.getX() + r.getWidth() * (float) k / 199, r.getBottom() - mag[k] * r.getHeight()); auto line = q; q.lineTo (r.getRight(), r.getBottom()); q.closeSubPath();
    g.setGradientFill (juce::ColourGradient (col::copper.withAlpha (0.65f), 0, r.getY(), col::red.withAlpha (0.15f), 0, r.getBottom(), false)); g.fillPath (q); g.setColour (col::copperHi); g.strokePath (line, juce::PathStrokeType (1.2f));
}
void WaterView::tick() { auto& t = p.engine.telemetry; x += 0.5f * (t.waterX.load() - x); y += 0.5f * (t.waterY.load() - y); trail[(size_t) head] = { x, y }; head = (head + 1) % (int) trail.size(); }
void WaterView::paint (juce::Graphics& g)
{
    frame (g, *this, "WATER SURFACE (TOP VIEW)"); auto r = getLocalBounds().toFloat().reduced (16); r.removeFromTop (14); const float R = juce::jmin (r.getWidth(), r.getHeight()) / 2; const auto c = r.getCentre(); const float amt = p.param (wp::P::watAmt).real();
    const float m = juce::jmin (1.0f, std::hypot (x, y)); const juce::Point<float> d (m > 0 ? x / juce::jmax (0.001f, std::hypot (x, y)) : 1, m > 0 ? y / juce::jmax (0.001f, std::hypot (x, y)) : 0);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c4450).interpolatedWith (juce::Colour (0xff9cc6d6), m * amt), c + d * R, juce::Colour (0xff2c4450).interpolatedWith (juce::Colour (0xff0b1216), m * amt), c - d * R, false)); g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
    for (int k = 1; k < 4; ++k) { g.setColour (juce::Colours::white.withAlpha (0.07f)); const float q = R * (float) k / 4; g.drawEllipse (c.x - q, c.y - q, 2 * q, 2 * q, 1); }
    juce::Path t; for (size_t i = 0; i < trail.size(); ++i) { const auto q = trail[((size_t) head + i) % trail.size()]; const juce::Point<float> s (c.x + juce::jlimit (-1.0f, 1.0f, q.x) * R * 0.9f, c.y + juce::jlimit (-1.0f, 1.0f, q.y) * R * 0.9f); if (i == 0) t.startNewSubPath (s); else t.lineTo (s); } g.setColour (col::copperHi.withAlpha (0.55f)); g.strokePath (t, juce::PathStrokeType (1.4f)); g.setColour (col::copperHi); const auto h = t.getCurrentPosition(); g.fillEllipse (h.x - 4, h.y - 4, 8, 8);
    const int n = (int) p.param (wp::P::numRods).real(); for (int i = 0; i < n; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / (float) n, hh = x * std::cos (a) + y * std::sin (a); g.setColour (col::steel.interpolatedWith (juce::Colour (0xff9cc6d6), juce::jlimit (0.0f, 1.0f, 0.5f + hh))); const float s = 4 + 3 * juce::jlimit (-1.0f, 1.0f, hh); g.fillEllipse (c.x + std::cos (a) * R - s, c.y + std::sin (a) * R - s, 2 * s, 2 * s); }
}
void NetworkView::tick() { for (int i = 0; i < wp::kMaxRods; ++i) e[i] += 0.3f * (juce::jmin (1.0f, p.engine.telemetry.rod[i].load() * 1.6f) - e[i]); }
void NetworkView::paint (juce::Graphics& g)
{
    frame (g, *this, "RESONANCE NETWORK"); auto r = getLocalBounds().toFloat().reduced (22); r.removeFromTop (12); const float R = juce::jmin (r.getWidth(), r.getHeight()) / 2; const auto c = r.getCentre(); const int n = (int) p.param (wp::P::numRods).real(), mode = (int) p.param (wp::P::netMode).real(); const float k = p.param (wp::P::netCpl).real(), body = p.param (wp::P::bodyCpl).real();
    auto at = [&] (int i) { const float a = juce::MathConstants<float>::twoPi * (float) i / (float) n - 1.5708f; return juce::Point<float> (c.x + std::cos (a) * R, c.y + std::sin (a) * R); };
    auto link = [&] (int a, int b, float s) { g.setColour (col::dim.interpolatedWith (col::copperHi, juce::jmin (1.0f, (e[a] + e[b]))).withAlpha (juce::jlimit (0.05f, 0.9f, 0.12f + s))); g.drawLine ({ at (a), at (b) }, 1 + 1.5f * k); };
    if (mode == 1) for (int i = 0; i + 1 < n; ++i) link (i, i + 1, k); if (mode == 2) for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) link (i, j, k * 0.25f);
    if (mode == 3) { wp::ResonanceNetwork q; q.seed ((uint32_t) p.param (wp::P::rodSeed).real() + 1, n); for (int i = 0; i < n; ++i) if (q.partner[i] > i) link (i, q.partner[i], k); }
    for (int i = 0; i < n; ++i) { g.setColour (juce::Colour (0xff8fb3c2).withAlpha (0.08f + 0.35f * body)); g.drawLine ({ at (i), c }, 1); }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff868e95), c.x - 14, c.y - 16, juce::Colour (0xff2b2f34), c.x + 14, c.y + 16, false)); g.fillEllipse (c.x - 20, c.y - 20, 40, 40); drawText (g, "BODY", juce::Rectangle<float> (40, 40).withCentre (c).toNearestInt(), 11, col::ink, juce::Justification::centred, true);
    for (int i = 0; i < n; ++i) { const auto q = at (i); const float s = 8 + 5 * e[i]; g.setColour (juce::Colour (0xff3a3f45).interpolatedWith (col::copper, e[i])); g.fillEllipse (q.x - s, q.y - s, 2 * s, 2 * s); g.setColour (col::steel); g.drawEllipse (q.x - s, q.y - s, 2 * s, 2 * s, 1); drawText (g, juce::String (i + 1), juce::Rectangle<float> (22, 16).withCentre (q).toNearestInt(), 11, col::steelHi, juce::Justification::centred); }
}
void VoiceMeter::tick() { for (int i = 0; i < wp::kMaxVoices; ++i) v[i] += 0.4f * (p.engine.telemetry.voice[i].load() - v[i]); pk = juce::jmax (p.engine.telemetry.peak.exchange (0), pk * 0.86f); }
void VoiceMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat(); drawText (g, "VOICES " + juce::String (p.engine.telemetry.activeVoices.load()), r.removeFromTop (15).toNearestInt(), 11.5f, col::steel, juce::Justification::centredLeft); auto m = r.removeFromBottom (8); const float w = r.getWidth() / 16;
    for (int i = 0; i < 16; ++i) { juce::Rectangle<float> q (r.getX() + w * (float) i, r.getY() + 1, w - 2, r.getHeight() - 5); g.setColour (col::ink); g.fillRect (q); if (v[i] > 0.005f) { g.setColour (col::copper.interpolatedWith (col::copperHi, juce::jmin (1.0f, v[i]))); g.fillRect (q.removeFromBottom (q.getHeight() * juce::jlimit (0.15f, 1.0f, v[i]))); } }
    g.setColour (col::ink); g.fillRect (m); const float l = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (pk, -48.0f) + 48) / 48); g.setColour (pk > 0.9f ? col::redHi : col::steel); g.fillRect (m.withWidth (m.getWidth() * l));
}
void LfoView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2); g.setColour (col::ink); g.fillRoundedRectangle (r, 3); std::vector<float> all = p.snapshot(); const int w = (int) all[(size_t) wp::lfoP (lfo, wp::lfWave)]; const float d = all[(size_t) wp::lfoP (lfo, wp::lfDepth)], ph = all[(size_t) wp::lfoP (lfo, wp::lfPhase)]; const double cycles = w == 0 || (w > 0 && w < 6) || w == 9 ? 2 : 6;
    juce::Path q; for (int i = 0; i <= 160; ++i) { const float y = r.getCentreY() - wp::Lfo::shape (w, (double) i / 160 * cycles + ph, lfo, all.data()) * d * r.getHeight() * 0.42f, x = r.getX() + r.getWidth() * (float) i / 160; if (i == 0) q.startNewSubPath (x, y); else q.lineTo (x, y); } g.setColour (col::copper); g.strokePath (q, juce::PathStrokeType (1.6f));
}
}
