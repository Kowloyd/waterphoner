#include "Pages.h"
namespace ui
{
using namespace wp;
const juce::StringArray pageNames { "MAIN", "ROD MODEL", "EXCITATION", "WATER MOTION", "INHARMONIC SPECTRUM", "RESONANCE NETWORK", "EXPERIMENTAL", "MODULATION", "SEQUENCER", "EFFECTS" };

struct Page : juce::Component          // children placed on a 1184 x 588 design grid
{
    struct Item { std::unique_ptr<juce::Component> c; juce::Rectangle<int> r; }; std::vector<Item> items;
    template <class T, class... A> T& put (juce::Rectangle<int> r, A&&... a) { auto u = std::make_unique<T> (std::forward<A> (a)...); auto& x = *u; addAndMakeVisible (x); x.setBounds (r); items.push_back ({ std::move (u), r }); return x; }
};
static std::unique_ptr<Page> mainPage (WaterphoneProcessor& p)
{
    auto g = std::make_unique<Page>();
    g->put<Panel> ({ 0, 0, 270, 196 }, p, "Excite", std::vector<int> { bowLvl, strLvl, rubLvl, plkLvl, bowPress, bowSpeed, strForce, bowPos }, 4, juce::StringArray { "Bow", "Strike", "Rub", "Pluck", "Pressure", "Speed", "Force", "Position" });
    g->put<Panel> ({ 0, 200, 270, 196 }, p, "Rods", std::vector<int> { material, rodLayout, numRods, rodDecay, rodPart, rodInt }, 3, juce::StringArray { "Material", "Layout", "Count", "Decay s", "Partials", "Intensity" });
    g->put<Panel> ({ 0, 400, 270, 188 }, p, "Envelope", std::vector<int> { aAtk, aDec, aSus, aRel, tailMode, tailLen }, 4, juce::StringArray { "Attack s", "Decay s", "Sustain", "Release s", "Tail", "Length" });
    g->put<WaterphoneView> ({ 274, 0, 636, 396 }, p); g->put<SpectrumView> ({ 274, 400, 636, 188 }, p);
    g->put<Panel> ({ 914, 0, 270, 196 }, p, "Water", std::vector<int> { watProf, watAmt, watMove, watSpeed, watDrift, watTurb }, 3, juce::StringArray { "Profile", "Amount", "Movement", "Speed Hz", "Drift", "Turbulence" });
    g->put<Panel> ({ 914, 200, 270, 196 }, p, "Character", std::vector<int> { inharm, specDens, netCpl, fbAmt, morph, morphAmt, insAmt, bodyMix }, 4, juce::StringArray { "Inharm.", "Density", "Coupling", "Feedback", "Morph", "Morph Amt", "Instability", "Body" });
    g->put<Panel> ({ 914, 400, 270, 188 }, p, "Space", std::vector<int> { rhMix, rmMix, irMix, dlMix, satMix, grMix, width, master }, 4, juce::StringArray { "Dark Hall", "Metallic", "Infinite", "Delay", "Saturate", "Grains", "Width", "Master dB" });
    return g;
}
static std::unique_ptr<Page> rodPage (WaterphoneProcessor& p)
{
    auto g = std::make_unique<Page>(); g->put<Panel> ({ 0, 0, 780, 210 }, p, "Metal rods", std::vector<int> { material, rodLayout, numRods, rodSeed, rodSpread, rodLength, rodThick, rodDensity, rodStiff, rodTune, rodLock, rodDecay, rodDamp, rodInt, rodStab, rodPart, rodStereo }, 9, juce::StringArray { "Material", "Layout", "Count", "Seed", "Spread", "Length m", "Thickness mm", "Density", "Stiffness", "Tune st", "Keep Pitch", "Decay s", "HF Damping", "Intensity", "Stability", "Partials", "Stereo" });
    g->put<Panel> ({ 784, 0, 400, 210 }, p, "Resonator body", std::vector<int> { bodySize, bodyThick, bodyCav, bodyRes, bodyDamp, bodyHF, bodyCpl, bodyCol, bodyNL, bodyMix }, 5, juce::StringArray { "Size m", "Metal mm", "Cavity", "Resonance", "Damping", "HF Damping", "Coupling", "Colour", "Nonlinear", "Level" });
    std::vector<LaneGrid::Lane> l; const char* n[] = { "Length", "Thickness", "Damping", "Intensity", "Position" }; for (int f = 0; f < kRodFields; ++f) l.push_back ({ n[f], [f] (int c) { return rodP (c, f); } });
    g->put<LaneGrid> ({ 0, 214, 780, 374 }, p, l, kMaxRods, std::function<int()> {}, [&p] { return (int) p.param (numRods).real(); }); g->put<WaterphoneView> ({ 784, 214, 400, 374 }, p); return g;
}
static std::unique_ptr<Page> excitePage (WaterphoneProcessor& p)
{
    auto g = std::make_unique<Page>(); g->put<Panel> ({ 0, 0, 590, 292 }, p, "Bow", std::vector<int> { bowLvl, bowPress, bowSpeed, bowFric, bowPos, bowNoise, bowCont, bowStab, bowDyn }, 5, juce::StringArray { "Level", "Pressure", "Speed", "Friction", "Position", "Noise", "Contact", "Stability", "Dynamics" });
    g->put<Panel> ({ 594, 0, 590, 292 }, p, "Strike", std::vector<int> { strLvl, strForce, strPos, strHard, strDur, strRes, strChar, strPat, strRods, strTime }, 5, juce::StringArray { "Level", "Force", "Position", "Hardness", "Duration ms", "Resonance", "Attack", "Pattern", "Rods Struck", "Time ms" });
    g->put<Panel> ({ 0, 296, 590, 292 }, p, "Rub", std::vector<int> { rubLvl, rubFric, rubSpeed, rubPress, rubNoise, rubIrreg, rubDens }, 4, juce::StringArray { "Level", "Friction", "Speed", "Pressure", "Noise", "Irregularity", "Density" });
    g->put<Panel> ({ 594, 296, 590, 292 }, p, "Pluck", std::vector<int> { plkLvl, plkPos, plkStr, plkTens, plkDisp, plkRel }, 3, juce::StringArray { "Level", "Position", "Strength", "Tension", "Displacement", "Release" }); return g;
}
static std::unique_ptr<Page> waterPage (WaterphoneProcessor& p)
{
    auto g = std::make_unique<Page>(); g->put<Panel> ({ 0, 0, 640, 588 }, p, "Water motion", std::vector<int> { watProf, watAmt, watMove, watSpeed, watTurb, watInst, watDrift, watCpl, watDamp, watDir, watRes, watRand, watSmooth }, 4, juce::StringArray { "Profile", "Amount", "Movement", "Speed Hz", "Turbulence", "Resonance Instability", "Frequency Drift", "Fluid Coupling", "Damping Variation", "Direction", "Resonance Modulation", "Random Motion", "Smoothing" }); g->put<WaterView> ({ 644, 0, 540, 588 }, p); return g;
}
static std::unique_ptr<Page> spectrumPage (WaterphoneProcessor& p)
{
    auto g = std::make_unique<Page>(); g->put<SpectrumView> ({ 0, 0, 1184, 320 }, p); g->put<Panel> ({ 0, 324, 1184, 264 }, p, "Inharmonic spectrum", std::vector<int> { inharm, specDist, specClus, specDet, specStr, specCmp, specShift, specRot, specDens, specDisp, specNL, specNoise }, 6, juce::StringArray { "Inharmonicity", "Modal Distribution", "Clustering", "Detuning", "Stretch", "Compression", "Shift Hz", "Rotation", "Density", "Dispersion", "Partial Interaction", "Metallic Noise" }); return g;
}
static std::unique_ptr<Page> networkPage (WaterphoneProcessor& p)
{
    auto g = std::make_unique<Page>(); g->put<Panel> ({ 0, 0, 640, 588 }, p, "Resonance interaction", std::vector<int> { netMode, netCpl, netCross, netColl, netModal, netFb, netSync, netInst, netXfer, netFreq, bodyCpl }, 4, juce::StringArray { "Network", "Coupling", "Cross-Excitation", "Collision", "Modal Interaction", "Nonlinear Feedback", "Partial Sync", "Instability", "Energy Transfer", "Frequency Interaction", "Body Coupling" }); g->put<NetworkView> ({ 644, 0, 540, 588 }, p); return g;
}
static std::unique_ptr<Page> experimentalPage (WaterphoneProcessor& p)
{
    auto g = std::make_unique<Page>(); g->put<Panel> ({ 0, 0, 590, 292 }, p, "Metallic granular resonance", std::vector<int> { grMix, grSize, grDens, grPos, grPitch, grRand, grSpread, grFb }, 4, juce::StringArray { "Mix", "Size ms", "Density Hz", "Position", "Pitch st", "Random", "Spread", "Feedback" });
    g->put<Panel> ({ 594, 0, 590, 292 }, p, "Spectral morph:  Authentic > Bowed > Inharmonic > Clouds > Abstract", std::vector<int> { morph, morphAmt }, 2, juce::StringArray { "Morph", "Amount" });
    g->put<Panel> ({ 0, 296, 590, 292 }, p, "Resonance feedback", std::vector<int> { fbAmt, fbFilt, fbDamp, fbMod, fbStab, fbTgt }, 3, juce::StringArray { "Amount", "Filter Hz", "Damping", "Modulation", "Stability", "Target" });
    g->put<Panel> ({ 594, 296, 590, 292 }, p, "Controlled instability", std::vector<int> { insAmt, insDev, insDrift, insRes, insCplx, insMot }, 3, juce::StringArray { "Amount", "Deviation", "Drift", "Resonance", "Complexity", "Motion" }); return g;
}
struct MatrixView : juce::Component
{
    struct Row { std::unique_ptr<juce::ComboBox> s, d; std::unique_ptr<juce::Slider> a; std::unique_ptr<juce::ComboBoxParameterAttachment> sa, da; std::unique_ptr<juce::SliderParameterAttachment> aa; }; std::vector<Row> rows;
    explicit MatrixView (WaterphoneProcessor& p)
    {
        for (int i = 0; i < kNumSlots; ++i)
        {
            Row r; for (int k = 0; k < 2; ++k) { auto& b = k ? r.d : r.s; b = std::make_unique<juce::ComboBox>(); auto& q = p.param (slotP (i, k ? sfDst : sfSrc)); int n = 1; for (auto& c : q.def.choices) b->addItem (c, n++); (k ? r.da : r.sa) = std::make_unique<juce::ComboBoxParameterAttachment> (q, *b); b->setTitle (juce::String (q.def.name)); addAndMakeVisible (*b); }
            r.a = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox); auto& q = p.param (slotP (i, sfAmt)); r.aa = std::make_unique<juce::SliderParameterAttachment> (q, *r.a); r.a->setDoubleClickReturnValue (true, 0); r.a->setPopupDisplayEnabled (true, true, nullptr); r.a->setTitle (juce::String (q.def.name)); addAndMakeVisible (*r.a); rows.push_back (std::move (r));
        }
    }
    void paint (juce::Graphics& g) override { g.setColour (col::panel); g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1), 5); g.setColour (col::line); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 5, 1); drawText (g, "MODULATION MATRIX", getLocalBounds().reduced (12, 0).removeFromTop (25), 12.5f, col::copperHi, juce::Justification::centredLeft, true); }
    void resized() override { auto r = getLocalBounds().reduced (8); r.removeFromTop (18); const int c = r.getWidth() / 2, h = r.getHeight() / 6; for (int i = 0; i < kNumSlots; ++i) { juce::Rectangle<int> q (r.getX() + (i / 6) * c, r.getY() + (i % 6) * h, c - 8, h - 5); auto& w = rows[(size_t) i]; w.s->setBounds (q.removeFromLeft (100)); q.removeFromLeft (4); w.d->setBounds (q.removeFromLeft (145)); q.removeFromLeft (4); w.a->setBounds (q); } }
};
static std::unique_ptr<Page> modulationPage (WaterphoneProcessor& p)
{
    auto g = std::make_unique<Page>();
    for (int l = 0; l < kNumLfos; ++l) { const int x = l * 297; std::vector<int> q; for (int f = 0; f < kLfoFields; ++f) q.push_back (lfoP (l, f)); g->put<Panel> ({ x, 0, 293, 226 }, p, "LFO " + juce::String (l + 1), q, 5, juce::StringArray { "Wave", "Sync", "Rate Hz", "Division", "Phase", "Depth", "Fade s", "Delay s", "Retrig", "Stereo" }); g->put<LfoView> ({ x + 78, 4, 206, 22 }, p, l); }
    g->put<MatrixView> ({ 0, 230, 788, 206 }, p); std::vector<LaneGrid::Lane> s; for (int l = 0; l < kNumLfos; ++l) s.push_back ({ "LFO " + juce::String (l + 1) + " shape", [l] (int c) { return shapeP (l, c); } }); g->put<LaneGrid> ({ 792, 230, 392, 206 }, p, s, kLfoShape);
    g->put<Panel> ({ 0, 440, 340, 148 }, p, "Mod envelope + random generator", std::vector<int> { mAtk, mDec, mSus, mRel, rgRate, rgSlew }, 6, juce::StringArray { "Attack", "Decay", "Sustain", "Release", "Rnd Hz", "Slew" });
    g->put<Panel> ({ 344, 440, 444, 148 }, p, "Voice", std::vector<int> { voMode, voPoly, voAlloc, voUni, voDet, glMode, glTime }, 7, juce::StringArray { "Mode", "Polyphony", "Stealing", "Unison", "Detune", "Glide", "Time s" });
    g->put<Panel> ({ 792, 440, 392, 148 }, p, "Performance", std::vector<int> { velCurve, velSens, bendRng, mpe, chHold, wheelTo, pressTo, slideTo, mpeRng, voSpr }, 5, juce::StringArray { "Vel Curve", "Vel Sens", "Bend st", "MPE", "Chord Hold", "Wheel To", "Touch To", "Slide To", "MPE Bend", "Uni Spread" }); return g;
}
struct PatternBar : juce::Component
{
    WaterphoneProcessor& p; juce::TextButton rnd { "Randomize Pattern" }, clear { "Clear" }, save { "Save Pattern" }, load { "Load Pattern" }; std::unique_ptr<juce::FileChooser> fc;
    explicit PatternBar (WaterphoneProcessor& o) : p (o)
    {
        for (auto* b : { &rnd, &clear, &save, &load }) addAndMakeVisible (b);
        rnd.onClick = [this] { p.presets->pushUndo(); auto v = p.snapshot(); randomisePattern (v.data(), (uint32_t) juce::Random::getSystemRandom().nextInt()); p.restore (v.data()); };
        clear.onClick = [this] { p.presets->pushUndo(); auto v = p.snapshot(); for (int i = kStepBase; i < kNumParams; ++i) v[(size_t) i] = paramDefs()[(size_t) i].def; for (int s = 0; s < kSteps; ++s) v[(size_t) stepP (s, stOn)] = 0; p.restore (v.data()); };
        save.onClick = [this] { PresetManager::patternDir().createDirectory(); fc = std::make_unique<juce::FileChooser> ("Save pattern", PresetManager::patternDir().getChildFile ("Pattern.wpattern"), "*.wpattern"); fc->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) p.presets->savePattern (c.getResult().withFileExtension ("wpattern")); }); };
        load.onClick = [this] { fc = std::make_unique<juce::FileChooser> ("Load pattern", PresetManager::patternDir(), "*.wpattern"); fc->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) { if (c.getResult().existsAsFile()) p.presets->loadPattern (c.getResult()); }); };
    }
    void resized() override { auto r = getLocalBounds(); const int h = r.getHeight() / 4; for (auto* b : { &rnd, &clear, &save, &load }) b->setBounds (r.removeFromTop (h).reduced (2, 4)); }
};
static std::unique_ptr<Page> sequencerPage (WaterphoneProcessor& p)
{
    auto g = std::make_unique<Page>(); g->put<Panel> ({ 0, 0, 500, 180 }, p, "Arpeggiator", std::vector<int> { arpOn, arpMode, arpRate, arpDir, arpHold, arpRetrig, arpSync, arpHz, arpGate, arpSwing, arpOct, arpVel }, 6, juce::StringArray { "On", "Mode", "Rate", "Direction", "Hold", "Retrigger", "Sync", "Free Hz", "Gate", "Swing", "Octaves", "Velocity" });
    g->put<LaneGrid> ({ 504, 0, 196, 180 }, p, std::vector<LaneGrid::Lane> { { "Custom order", [] (int c) { return kArpBase + c; } } }, 8);
    g->put<Panel> ({ 704, 0, 340, 180 }, p, "Sequencer", std::vector<int> { sqOn, sqRun, sqDir, sqRate, sqSwing, sqLen, sqRoot, bpm }, 4, juce::StringArray { "On", "Run", "Direction", "Rate", "Swing", "Length", "Root", "Tempo" }); g->put<PatternBar> ({ 1048, 44, 136, 136 }, p); g->put<Control> ({ 1048, 0, 136, 42 }, p, (int) wp::P::sync, "Clock Source");
    const char* n[] = { "Step On", "Velocity", "Gate", "Accent", "Probability", "Pitch st", "Ratchet", "Bow Pressure", "Strike", "Water Motion", "Inharmonicity", "Density", "Morph", "Instability" }; std::vector<LaneGrid::Lane> l; for (int f = 0; f < kStepFields; ++f) l.push_back ({ n[f], [f] (int c) { return stepP (c, f); } });
    g->put<LaneGrid> ({ 0, 184, 1184, 404 }, p, l, kSteps, [&p] { return p.engine.telemetry.step.load(); }, [&p] { return (int) p.param (sqLen).real(); }); return g;
}
static std::unique_ptr<Page> effectsPage (WaterphoneProcessor& p)
{
    auto g = std::make_unique<Page>(); using V = std::vector<int>; using S = juce::StringArray;
    g->put<Panel> ({ 0, 0, 390, 192 }, p, "Saturation + distortion", V { satMix, satDrv, disMix, disDrv, disTone }, 5, S { "Sat Mix", "Sat Drive", "Dist Mix", "Dist Drive", "Tone" }); g->put<Panel> ({ 394, 0, 520, 192 }, p, "Filter + EQ", V { flType, flMix, flCut, flRes, eqLow, eqMid, eqFreq, eqHigh }, 4, S { "Type", "Filter Mix", "Cutoff Hz", "Resonance", "Low dB", "Mid dB", "Mid Hz", "High dB" }); g->put<Panel> ({ 918, 0, 266, 192 }, p, "Routing + stereo", V { fxRoute, width, spMix, spRate, spDepth }, 3, S { "Order", "Width", "Spatial Mix", "Spatial Hz", "Depth" });
    g->put<Panel> ({ 0, 196, 390, 194 }, p, "Frequency shifter + modulated feedback", V { fsMix, fsHz, mfMix, mfRate, mfDepth, mfFb }, 6, S { "Shift Mix", "Shift Hz", "Mod Mix", "Rate Hz", "Depth", "Regen" }); g->put<Panel> ({ 394, 196, 520, 194 }, p, "Resonance delay", V { dlMix, dlDiv, dlFb, dlFreq, dlRes }, 5, S { "Mix", "Time", "Feedback", "Tuned Hz", "Resonance" }); g->put<Panel> ({ 918, 196, 266, 194 }, p, "Spectral freeze", V { szMix, szHold, szBlur }, 3, S { "Mix", "Hold", "Blur" });
    g->put<Panel> ({ 0, 394, 390, 194 }, p, "Metallic reverb", V { rmMix, rmSize, rmDec }, 3, S { "Mix", "Size", "Decay" }); g->put<Panel> ({ 394, 394, 390, 194 }, p, "Dark hall", V { rhMix, rhSize, rhDec, rhDark }, 4, S { "Mix", "Size", "Decay", "Damping" }); g->put<Panel> ({ 788, 394, 396, 194 }, p, "Infinite resonance", V { irMix, irTone, irFeed, irHold }, 4, S { "Mix", "Tone", "Feed", "Hold" }); return g;
}
std::unique_ptr<juce::Component> createPage (WaterphoneProcessor& p, int i)
{
    switch (i) { case 1: return rodPage (p); case 2: return excitePage (p); case 3: return waterPage (p); case 4: return spectrumPage (p); case 5: return networkPage (p); case 6: return experimentalPage (p); case 7: return modulationPage (p); case 8: return sequencerPage (p); case 9: return effectsPage (p); default: return mainPage (p); }
}
// ------------------------------------------------------------------------------------------------ overlays
static void card (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& t) { g.fillAll (juce::Colours::black.withAlpha (0.55f)); g.setColour (col::panel); g.fillRoundedRectangle (r.toFloat(), 6); g.setColour (col::copper); g.drawRoundedRectangle (r.toFloat(), 6, 1.2f); drawText (g, t, r.reduced (16, 10).removeFromTop (24), 16, col::steelHi, juce::Justification::centredLeft, true); }

struct Browser : Overlay, juce::ListBoxModel, juce::ChangeListener
{
    WaterphoneProcessor& p; PresetManager& m; juce::ListBox cats, list; juce::TextEditor search, rename; juce::TextButton ok { "Load" }, ren { "Rename" }, del { "Delete" }, shut { "Close" }; std::vector<int> shown; juce::StringArray cat { "All Presets", "Favorites", "User" }; bool armed = false;
    struct CatModel : juce::ListBoxModel { Browser& b; explicit CatModel (Browser& o) : b (o) {} int getNumRows() override { return b.cat.size(); } void paintListBoxItem (int r, juce::Graphics& g, int w, int h, bool s) override { if (s) { g.setColour (col::red); g.fillRect (0, 0, w, h); } drawText (g, b.cat[r], { 10, 0, w - 14, h }, 13.5f, col::steelHi, juce::Justification::centredLeft, s); } void selectedRowsChanged (int) override { b.filter(); } } cm { *this };
    explicit Browser (WaterphoneProcessor& o) : p (o), m (*o.presets)
    {
        for (auto& f : m.all()) if (f.factory) cat.addIfNotAlreadyThere (f.category);
        cats.setModel (&cm); list.setModel (this); cats.setRowHeight (28); list.setRowHeight (27); for (auto* c : std::initializer_list<juce::Component*> { &cats, &list, &search, &rename, &ok, &ren, &del, &shut }) addAndMakeVisible (c);
        for (auto* t : { &search, &rename }) { t->setJustification (juce::Justification::centredLeft); t->setIndents (8, 0); } search.setTextToShowWhenEmpty ("Search name, category or tag", col::dim); rename.setTextToShowWhenEmpty ("New name", col::dim); search.onTextChange = [this] { filter(); }; search.onEscapeKey = [this] { close(); };
        ok.onClick = [this] { if (const int r = list.getSelectedRow(); r >= 0) m.load (shown[(size_t) r]); }; shut.onClick = [this] { close(); };
        ren.onClick = [this] { if (const int r = list.getSelectedRow(); r >= 0) m.rename (shown[(size_t) r], rename.getText()); };
        del.onClick = [this] { if (! armed) { armed = true; del.setButtonText ("Confirm Delete"); return; } if (const int r = list.getSelectedRow(); r >= 0) m.remove (shown[(size_t) r]); disarm(); };
        m.addChangeListener (this); cats.selectRow (0); filter();
    }
    ~Browser() override { m.removeChangeListener (this); }
    void disarm() { armed = false; del.setButtonText ("Delete"); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { filter(); }
    void filter()
    {
        const auto q = search.getText().toLowerCase().trim(); const int c = juce::jmax (0, cats.getSelectedRow()); shown.clear(); int i = 0, sel = -1;
        for (auto& e : m.all()) { const bool in = c == 0 || (c == 1 && m.favourite (e)) || (c == 2 && ! e.factory) || (c > 2 && e.category == cat[c]); if (in && (q.isEmpty() || (e.name + " " + e.category + " " + e.tags).toLowerCase().contains (q))) { if (i == m.current()) sel = (int) shown.size(); shown.push_back (i); } ++i; }
        list.updateContent(); if (sel >= 0) list.selectRow (sel, false, true); else list.deselectAllRows(); selectedRowsChanged (sel); list.repaint();
    }
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int r, juce::Graphics& g, int w, int h, bool s) override
    {
        if (r >= (int) shown.size()) return; const auto& e = m.all()[(size_t) shown[(size_t) r]]; if (s) { g.setColour (col::red.withAlpha (0.75f)); g.fillRect (0, 0, w, h); } else if (r & 1) { g.setColour (juce::Colours::white.withAlpha (0.025f)); g.fillRect (0, 0, w, h); }
        juce::Path st; st.addStar ({ 15.0f, (float) h / 2 }, 5, 3.2f, 7); g.setColour (m.favourite (e) ? col::copperHi : col::line); if (m.favourite (e)) g.fillPath (st); else g.strokePath (st, juce::PathStrokeType (1)); drawText (g, e.name, { 30, 0, 245, h }, 14, col::steelHi, juce::Justification::centredLeft); drawText (g, e.category, { 280, 0, 160, h }, 12, col::steel, juce::Justification::centredLeft); drawText (g, e.tags.replace (",", "  "), { 445, 0, w - 455, h }, 12, col::dim.brighter (0.2f), juce::Justification::centredLeft);
    }
    void listBoxItemClicked (int r, const juce::MouseEvent& e) override { if (e.x < 28) m.toggleFavourite (m.all()[(size_t) shown[(size_t) r]]); }
    void listBoxItemDoubleClicked (int r, const juce::MouseEvent&) override { m.load (shown[(size_t) r]); } void returnKeyPressed (int r) override { m.load (shown[(size_t) r]); }
    void selectedRowsChanged (int r) override { disarm(); const bool u = r >= 0 && r < (int) shown.size() && ! m.all()[(size_t) shown[(size_t) r]].factory; ren.setEnabled (u); del.setEnabled (u); rename.setEnabled (u); }
    juce::Rectangle<int> box() const { return getLocalBounds().withSizeKeepingCentre (980, 620); }
    void paint (juce::Graphics& g) override { card (g, box(), "PRESETS   " + juce::String (shown.size()) + " of " + juce::String (m.all().size())); } void mouseDown (const juce::MouseEvent& e) override { if (! box().contains (e.getPosition())) close(); }
    void resized() override { auto r = box().reduced (16); auto t = r.removeFromTop (30); shut.setBounds (t.removeFromRight (80)); t.removeFromRight (10); search.setBounds (t.removeFromRight (330)); r.removeFromTop (8); auto b = r.removeFromBottom (30); r.removeFromBottom (8); cats.setBounds (r.removeFromLeft (200)); r.removeFromLeft (8); list.setBounds (r); ok.setBounds (b.removeFromRight (110)); b.removeFromLeft (208); rename.setBounds (b.removeFromLeft (220)); b.removeFromLeft (6); ren.setBounds (b.removeFromLeft (90)); b.removeFromLeft (6); del.setBounds (b.removeFromLeft (120)); }
};
struct SaveDialog : Overlay
{
    PresetManager& m; juce::TextEditor name, tags; juce::ComboBox cat; juce::TextButton ok { "Save" }, no { "Cancel" }; juce::String msg;
    explicit SaveDialog (WaterphoneProcessor& p) : m (*p.presets) { for (auto* c : std::initializer_list<juce::Component*> { &name, &tags, &cat, &ok, &no }) addAndMakeVisible (c); for (auto* t : { &name, &tags }) { t->setJustification (juce::Justification::centredLeft); t->setIndents (8, 0); } name.setText (m.currentName()); tags.setTextToShowWhenEmpty ("Tags, separated by commas", col::dim); cat.setEditableText (true); juce::StringArray c { "User" }; for (auto& e : m.all()) c.addIfNotAlreadyThere (e.category); cat.addItemList (c, 1); cat.setText ("User"); no.onClick = [this] { close(); }; ok.onClick = [this] { if (m.save (name.getText(), cat.getText(), tags.getText())) close(); else { msg = "Could not save: check the name and that the presets folder is writable."; repaint(); } }; name.onReturnKey = ok.onClick; }
    juce::Rectangle<int> box() const { return getLocalBounds().withSizeKeepingCentre (420, 230); } void paint (juce::Graphics& g) override { card (g, box(), "SAVE PRESET"); drawText (g, msg, box().reduced (16).removeFromBottom (50).removeFromTop (18), 12, col::redHi, juce::Justification::centredLeft); }
    void resized() override { auto r = box().reduced (16); r.removeFromTop (30); for (auto* c : std::initializer_list<juce::Component*> { &name, &cat, &tags }) { c->setBounds (r.removeFromTop (28)); r.removeFromTop (6); } auto b = r.removeFromBottom (30); ok.setBounds (b.removeFromRight (100)); b.removeFromRight (8); no.setBounds (b.removeFromRight (90)); }
};
struct Randomiser : Overlay
{
    WaterphoneProcessor& p; std::vector<std::unique_ptr<juce::TextButton>> cats; juce::Slider amt { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox }; juce::TextButton all { "Randomize All" }, some { "Randomize Selected" }, unlock { "Clear Locks" }, save { "Save Result" }, shut { "Close" }; std::function<void()> onSave;
    explicit Randomiser (WaterphoneProcessor& o) : p (o)
    {
        for (int i = 1; i < (int) Cat::Count; ++i) { auto b = std::make_unique<juce::TextButton> (kCatNames[i]); b->setClickingTogglesState (true); b->setToggleState (i == 1 || i == 3, juce::dontSendNotification); addAndMakeVisible (*b); cats.push_back (std::move (b)); }
        amt.setRange (0.05, 1); amt.setValue (0.6); amt.setTitle ("Randomize amount"); amt.onValueChange = [this] { repaint(); }; for (auto* c : std::initializer_list<juce::Component*> { &amt, &all, &some, &unlock, &save, &shut }) addAndMakeVisible (c);
        all.onClick = [this] { p.presets->randomise (0xFFFFFFFF, (float) amt.getValue()); }; some.onClick = [this] { uint32_t m = 0; for (size_t i = 0; i < cats.size(); ++i) if (cats[i]->getToggleState()) m |= 1u << (i + 1); if (m) p.presets->randomise (m, (float) amt.getValue()); };
        unlock.onClick = [this] { for (auto& l : p.locks) l = false; repaint(); if (auto* t = getParentComponent()) t->repaint(); }; save.onClick = [this] { if (onSave) onSave(); }; shut.onClick = [this] { close(); };
    }
    juce::Rectangle<int> box() const { return getLocalBounds().withSizeKeepingCentre (620, 330); }
    void paint (juce::Graphics& g) override { card (g, box(), "RANDOMIZE"); int n = 0; for (bool l : p.locks) n += l; auto r = box().reduced (16); drawText (g, "Amount " + juce::String (juce::roundToInt (amt.getValue() * 100)) + "%", { r.getX(), r.getY() + 176, 100, 28 }, 13, col::steelHi, juce::Justification::centredLeft); drawText (g, juce::String (n) + " locked. Right-click any control to lock it. Every result is test-rendered and level-matched before you hear it.", { r.getX(), r.getY() + 212, r.getWidth(), 20 }, 12, col::steel, juce::Justification::centredLeft); }
    void mouseDown (const juce::MouseEvent& e) override { if (! box().contains (e.getPosition())) close(); }
    void resized() override { auto r = box().reduced (16); auto t = r.removeFromTop (34); shut.setBounds (t.removeFromRight (80).withHeight (28)); for (int i = 0; i < 9; ++i) cats[(size_t) i]->setBounds (r.getX() + (i % 3) * (r.getWidth() / 3), r.getY() + 8 + (i / 3) * 42, r.getWidth() / 3 - 6, 34); amt.setBounds (r.getX() + 104, r.getY() + 142, r.getWidth() - 104, 28); auto b = r.removeFromBottom (34); all.setBounds (b.removeFromLeft (150)); b.removeFromLeft (6); some.setBounds (b.removeFromLeft (170)); b.removeFromLeft (6); unlock.setBounds (b.removeFromLeft (110)); save.setBounds (b.removeFromRight (120)); }
};
std::unique_ptr<Overlay> createBrowser (WaterphoneProcessor& p) { return std::make_unique<Browser> (p); }
std::unique_ptr<Overlay> createSaveDialog (WaterphoneProcessor& p) { return std::make_unique<SaveDialog> (p); }
std::unique_ptr<Overlay> createRandomiser (WaterphoneProcessor& p, std::function<void()> onSave) { auto r = std::make_unique<Randomiser> (p); r->onSave = std::move (onSave); return r; }
}
