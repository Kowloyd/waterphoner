// Loads the built VST3 like a DAW would: scan, instantiate, automate, save / restore state, render at several rates and layouts.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
static int failed = 0; static void check (bool ok, const juce::String& w) { if (! ok) ++failed; std::cout << (ok ? "  [ok] " : "  [FAIL] ") << w << std::endl; }
static float render (juce::AudioPluginInstance& p, double fs, int block, int ch, float secs, bool note)
{
    p.releaseResources(); juce::AudioProcessor::BusesLayout l; l.outputBuses.add (juce::AudioChannelSet::canonicalChannelSet (ch)); if (! p.setBusesLayout (l)) return -1; p.setRateAndBufferSizeDetails (fs, block); p.prepareToPlay (fs, block); juce::AudioBuffer<float> b (ch, block); float pk = 0; bool first = true;
    for (int i = 0; i < (int) (secs * fs) / block; ++i) { juce::MidiBuffer m; if (first && note) { m.addEvent (juce::MidiMessage::noteOn (1, 48, 0.8f), 3); first = false; } b.clear(); p.processBlock (b, m); for (int c = 0; c < ch; ++c) for (int s = 0; s < block; ++s) if (! std::isfinite (b.getSample (c, s))) return -2; pk = juce::jmax (pk, b.getMagnitude (0, block)); } return pk;
}
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; juce::AudioPluginFormatManager fm; fm.addDefaultFormats(); juce::OwnedArray<juce::PluginDescription> found; for (auto* f : fm.getFormats()) f->findAllTypesForFile (found, argc > 1 ? argv[1] : ""); check (found.size() == 1, "plugin scans"); if (found.isEmpty()) return 1;
    check (found[0]->isInstrument, "reports itself as an instrument"); juce::String err; auto p = fm.createPluginInstance (*found[0], 48000, 512, err); check (p != nullptr, "instantiates " + err); if (! p) return 1;
    std::cout << "  parameters visible to the host: " << p->getParameters().size() << std::endl; check (p->getParameters().size() >= 632, "all parameters exposed");
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int blk : { 32, 512 }) { const float k = render (*p, fs, blk, 2, 1.0f, true); check (k > 0.01f && k <= 1.0f, "stereo at " + juce::String (fs) + " / " + juce::String (blk) + ", peak " + juce::String (k, 3)); }
    check (render (*p, 48000, 512, 1, 1.0f, true) > 0.01f, "mono output"); check (render (*p, 48000, 512, 2, 1.0f, false) < 1.0e-4f, "silent without notes");
    juce::Random r (3); auto& ps = p->getParameters(); auto fuzz = [&] { for (auto* q : ps) { const float v = r.nextFloat(); const int n = q->getNumSteps(); q->setValue (n < 1000 && n > 1 ? std::round (v * (float) (n - 1)) / (float) (n - 1) : v); } }; fuzz(); p->setRateAndBufferSizeDetails (48000, 512); p->prepareToPlay (48000, 512); juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; for (int i = 0; i < 20; ++i) p->processBlock (b, m);
    juce::MemoryBlock state; p->getStateInformation (state); std::vector<float> before; for (auto* q : ps) before.push_back (q->getValue());
    auto p2 = fm.createPluginInstance (*found[0], 48000, 512, err); p2->setStateInformation (state.getData(), (int) state.getSize()); p2->prepareToPlay (48000, 512); juce::MessageManager::getInstance()->runDispatchLoopUntil (300); int bad = 0; for (int i = 0; i < 632; ++i) if (std::abs (p2->getParameters()[i]->getValue() - before[(size_t) i]) > 0.002f) { ++bad; std::cout << "   " << p2->getParameters()[i]->getName (64) << " " << before[(size_t) i] << " -> " << p2->getParameters()[i]->getValue() << std::endl; } check (bad == 0, "a new instance restores every parameter from the saved session");
    for (int t = 0; t < 40; ++t) { fuzz(); const float k = render (*p, 48000, 256, 2, 0.4f, true); if (k < 0 || k > 1.0f) check (false, "fuzz pass " + juce::String (t) + " peak " + juce::String (k)); } check (true, "40 fully random parameter sets stay finite and below 0 dBFS");
    p = nullptr; p2 = nullptr; std::cout << failed << " failed" << std::endl; return failed;
}
