#include "PresetManager.h"
juce::File PresetManager::root()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Application Support/Waterphone");
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Waterphone");
   #endif
}
juce::File PresetManager::presetDir()  { return root().getChildFile ("Presets"); }
juce::File PresetManager::patternDir() { return root().getChildFile ("Patterns"); }

PresetManager::PresetManager (WaterphoneProcessor& o) : p (o) { favs.addLines (root().getChildFile ("favourites.txt").loadFileAsString()); favs.removeEmptyStrings(); scan(); loaded = p.snapshot(); slot = now(); }
void PresetManager::scan()
{
    list.clear(); int i = 0; for (auto& f : wp::factoryPresets()) list.push_back ({ f.name, f.category, f.tags, true, i++, {} });
    auto files = presetDir().findChildFiles (juce::File::findFiles, true, "*.wpreset"); files.sort();
    std::vector<float> tmp ((size_t) wp::kNumParams);
    for (auto& f : files) { wp::PresetText t; if (wp::deserialise (f.loadFileAsString().toStdString(), tmp.data(), t)) list.push_back ({ juce::String::fromUTF8 (t.name.c_str()), juce::String::fromUTF8 (t.category.c_str()), juce::String::fromUTF8 (t.tags.c_str()), false, 0, f }); }
}
void PresetManager::apply (const State& s) { p.restore (s.v.data()); name = s.name; cur = s.cur; loaded = s.v; sendChangeMessage(); }
void PresetManager::load (int i)
{
    if (i < 0 || i >= (int) list.size()) return; pushUndo(); auto v = p.snapshot(); const float q = v[wp::P::quality], m = v[wp::P::master]; const auto& e = list[(size_t) i];
    if (e.factory) wp::applyPreset (wp::factoryPresets()[(size_t) e.index], v.data()); else { wp::PresetText t; if (! wp::deserialise (e.file.loadFileAsString().toStdString(), v.data(), t)) return; }
    v[wp::P::quality] = q; v[wp::P::master] = m;       // machine settings stay with the user, not the preset
    for (int k = 0; k < wp::kNumParams; ++k) if (p.locks[k]) v[(size_t) k] = p.param (k).real();
    apply ({ v, e.name, i });
}
void PresetManager::step (int d) { const int n = (int) list.size(); if (n) load (((cur + d) % n + n) % n); }
bool PresetManager::modified() const { for (int i = 0; i < wp::kNumParams; ++i) if (i != wp::P::quality && i != wp::P::master && std::abs (loaded[(size_t) i] - p.param (i).real()) > 1.0e-4f * juce::jmax (1.0f, std::abs (loaded[(size_t) i]))) return true; return false; }
bool PresetManager::save (const juce::String& n, const juce::String& c, const juce::String& t)
{
    const auto clean = n.trim().removeCharacters ("\r\n"); if (clean.isEmpty()) return false; presetDir().createDirectory();
    const auto f = presetDir().getChildFile (juce::File::createLegalFileName (clean) + ".wpreset"); const auto v = p.snapshot();
    if (! f.replaceWithText (juce::String::fromUTF8 (wp::serialise (v.data(), clean.toStdString(), c.removeCharacters ("\r\n").toStdString(), t.removeCharacters ("\r\n").toStdString()).c_str()))) return false;
    scan(); for (int i = 0; i < (int) list.size(); ++i) if (list[(size_t) i].file == f) cur = i;
    name = clean; loaded = v; sendChangeMessage(); return true;
}
bool PresetManager::rename (int i, const juce::String& n)
{
    if (i < 0 || i >= (int) list.size() || list[(size_t) i].factory || n.trim().isEmpty()) return false; const auto e = list[(size_t) i]; std::vector<float> v ((size_t) wp::kNumParams); wp::PresetText t;
    if (! wp::deserialise (e.file.loadFileAsString().toStdString(), v.data(), t)) return false;
    const auto f = presetDir().getChildFile (juce::File::createLegalFileName (n.trim()) + ".wpreset"); if (f.exists() && f != e.file) return false;
    if (! f.replaceWithText (juce::String::fromUTF8 (wp::serialise (v.data(), n.trim().toStdString(), t.category, t.tags).c_str()))) return false; if (f != e.file) e.file.deleteFile();
    if (favourite (e)) { favs.removeString (key (e)); auto x = e; x.name = n.trim(); favs.add (key (x)); saveFavourites(); }
    if (cur == i) name = n.trim(); scan(); sendChangeMessage(); return true;
}
bool PresetManager::remove (int i) { if (i < 0 || i >= (int) list.size() || list[(size_t) i].factory) return false; if (! list[(size_t) i].file.moveToTrash() && ! list[(size_t) i].file.deleteFile()) return false; scan(); cur = juce::jlimit (0, (int) list.size() - 1, cur); sendChangeMessage(); return true; }
bool PresetManager::favourite (const PresetEntry& e) const { return favs.contains (key (e)); }
void PresetManager::toggleFavourite (const PresetEntry& e) { if (favourite (e)) favs.removeString (key (e)); else favs.add (key (e)); saveFavourites(); sendChangeMessage(); }
void PresetManager::saveFavourites() { root().createDirectory(); root().getChildFile ("favourites.txt").replaceWithText (favs.joinIntoString ("\n")); }
void PresetManager::pushUndo() { auto s = now(); if (! undoStack.empty() && undoStack.back().v == s.v) return; undoStack.push_back (std::move (s)); if (undoStack.size() > 64) undoStack.erase (undoStack.begin()); redoStack.clear(); }
void PresetManager::undo() { while (! undoStack.empty() && undoStack.back().v == p.snapshot()) undoStack.pop_back(); if (undoStack.empty()) return; redoStack.push_back (now()); auto s = undoStack.back(); undoStack.pop_back(); apply (s); }
void PresetManager::redo() { if (redoStack.empty()) return; undoStack.push_back (now()); auto s = redoStack.back(); redoStack.pop_back(); apply (s); }
void PresetManager::flipAB() { auto s = now(); apply (slot); slot = std::move (s); b = ! b; sendChangeMessage(); }
void PresetManager::copyAB() { slot = now(); }
void PresetManager::randomise (uint32_t cats, float amt) { pushUndo(); auto v = p.snapshot(); wp::randomiseMusically (v.data(), cats, amt, p.locks, (uint32_t) juce::Random::getSystemRandom().nextInt()); apply ({ v, "Randomized", cur }); }
void PresetManager::initPatch() { pushUndo(); auto v = p.snapshot(); const float q = v[wp::P::quality]; wp::fillDefaults (v.data()); v[wp::P::quality] = q; apply ({ v, "Init", cur }); }
bool PresetManager::savePattern (const juce::File& f)
{
    juce::String s ("WATERPHONE-PATTERN 1\n"); for (int i = 0; i < wp::kNumParams; ++i) { const auto& d = wp::paramDefs()[(size_t) i]; if (d.group == wp::Group::SeqStep || i == wp::P::sqLen || i == wp::P::sqDir || i == wp::P::sqSwing || i == wp::P::sqRate) s << juce::String (d.id) << "=" << juce::String (p.param (i).real(), 6) << "\n"; }
    f.getParentDirectory().createDirectory(); return f.replaceWithText (s);
}
bool PresetManager::loadPattern (const juce::File& f)
{
    juce::StringArray l; l.addLines (f.loadFileAsString()); if (l.isEmpty() || ! l[0].startsWith ("WATERPHONE-PATTERN")) return false; pushUndo(); auto v = p.snapshot();
    for (auto& x : l) { const int i = wp::findParam (x.upToFirstOccurrenceOf ("=", false, false).toStdString()); if (i >= 0) { const auto& d = wp::paramDefs()[(size_t) i]; v[(size_t) i] = juce::jlimit (d.min, d.max, x.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); } } p.restore (v.data()); return true;
}
