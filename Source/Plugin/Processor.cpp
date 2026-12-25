#include "Processor.h"
#include "PresetManager.h"
#include "../GUI/Editor.h"

WpParam::WpParam (int i, const wp::ParamDef& d)
    : RangedAudioParameter (juce::ParameterID { juce::String (d.id), 1 }, juce::String (d.name)), def (d), index (i), v (d.def),
      range (d.min, d.max, [&d] (float, float, float n) { return d.fromNorm (n); }, [&d] (float, float, float x) { return d.toNorm (x); }, [&d] (float, float, float x) { return d.discrete() ? std::round (x) : x; }) {}
juce::String WpParam::getText (float n, int) const
{
    const float x = def.fromNorm (n); if (! def.choices.empty()) return def.choices[(size_t) juce::jlimit (0, (int) def.choices.size() - 1, (int) x)];
    if (def.kind == wp::Kind::I) return juce::String ((int) x);
    const float a = std::abs (x); return juce::String (x, a >= 100 ? 0 : a >= 10 ? 1 : 2);
}
float WpParam::getValueForText (const juce::String& t) const { for (size_t i = 0; i < def.choices.size(); ++i) if (t.trim().equalsIgnoreCase (juce::String (def.choices[i]))) return def.toNorm ((float) i); return def.toNorm (t.getFloatValue()); }

WaterphoneProcessor::WaterphoneProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    int i = 0; for (auto& d : wp::paramDefs()) { auto* q = new WpParam (i++, d); params.push_back (q); addParameter (q); }
    for (auto& c : ccMap) c = -1; for (auto& c : ccDirty) c = false;
    events.reserve (4096); values.resize ((size_t) wp::kNumParams); scratch.resize (4096);
    std::vector<float> v ((size_t) wp::kNumParams); wp::applyPreset (wp::factoryPresets()[0], v.data()); for (int k = 0; k < wp::kNumParams; ++k) params[(size_t) k]->setRealFromAudioThread (v[(size_t) k]);
    presets = std::make_unique<PresetManager> (*this); startTimerHz (30);
}
WaterphoneProcessor::~WaterphoneProcessor() { stopTimer(); }
void WaterphoneProcessor::prepareToPlay (double sr, int) { engine.prepare (juce::jlimit (8000.0, 384000.0, sr)); keyboard.reset(); }
bool WaterphoneProcessor::isBusesLayoutSupported (const BusesLayout& l) const { const auto o = l.getMainOutputChannelSet(); return l.getMainInputChannelSet().isDisabled() && (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()); }

void WaterphoneProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals nd; if (resetPending.exchange (false)) engine.reset();
    const int n = buf.getNumSamples(); keyboard.processNextMidiBuffer (midi, 0, n, true);
    events.clear(); using E = wp::Event;
    for (const auto meta : midi)
    {
        if (events.size() == events.capacity()) break;      // never grow on the audio thread
        const auto* d = meta.data; const int len = meta.numBytes; if (len < 1) continue; E e; e.offset = meta.samplePosition;
        if (d[0] >= 0xF8) { if (d[0] == 0xF8) e.type = E::Clock; else if (d[0] == 0xFA) e.type = E::Start; else if (d[0] == 0xFB) e.type = E::Continue; else if (d[0] == 0xFC) e.type = E::Stop; else continue; events.push_back (e); continue; }
        if (len < 2) continue; e.ch = (d[0] & 15) + 1; e.a = d[1] & 127; const int b = len > 2 ? d[2] & 127 : 0;
        switch (d[0] & 0xF0)
        {
            case 0x90: e.type = b ? E::NoteOn : E::NoteOff; e.v = (float) b / 127.0f; break;
            case 0x80: e.type = E::NoteOff; break;
            case 0xA0: e.type = E::PolyPressure; e.v = (float) b / 127.0f; break;
            case 0xD0: e.type = E::ChanPressure; e.v = (float) (d[1] & 127) / 127.0f; break;
            case 0xE0: e.type = E::Bend; e.v = juce::jlimit (-1.0f, 1.0f, (float) (((b << 7) | (d[1] & 127)) - 8192) / 8191.0f); break;
            case 0xB0:
            {
                e.type = E::Control; e.v = (float) b / 127.0f; const int t = learnTarget.load();
                if (t >= 0 && e.a < 120 && e.a != 64) { for (auto& c : ccMap) if (c.load() == t) c = -1; ccMap[(size_t) e.a] = t; learnTarget = -1; }
                if (const int m = ccMap[(size_t) e.a].load(); m >= 0) { params[(size_t) m]->setRealFromAudioThread (params[(size_t) m]->def.fromNorm (e.v)); ccDirty[(size_t) m] = true; }
                break;
            }
            default: continue;
        }
        events.push_back (e);
    }
    midi.clear();
    for (int i = 0; i < wp::kNumParams; ++i) values[(size_t) i] = params[(size_t) i]->real();
    wp::Transport t; if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition()) { t.valid = pos->getBpm().hasValue(); t.playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue(); t.ppq = pos->getPpqPosition().orFallback (0.0); t.bpm = pos->getBpm().orFallback (0.0); }
    const bool mono = buf.getNumChannels() < 2; auto* L = buf.getWritePointer (0); auto* R = mono ? nullptr : buf.getWritePointer (1);
    size_t k = 0; const int maxChunk = (int) scratch.size();
    for (int done = 0; done < n;)
    {
        const int c = juce::jmin (n - done, maxChunk); size_t a = k; while (k < events.size() && events[k].offset < done + c) { events[k].offset -= done; ++k; }
        float* r = mono ? scratch.data() : R + done; engine.process (values.data(), L + done, r, c, events.data() + a, (int) (k - a), t); if (mono) for (int i = 0; i < c; ++i) L[done + i] = 0.5f * (L[done + i] + r[i]);
        if (t.playing) t.ppq += c * t.bpm / 60.0 / getSampleRate(); done += c;
    }
    for (int ch = 2; ch < buf.getNumChannels(); ++ch) buf.clear (ch, 0, n);
}
void WaterphoneProcessor::timerCallback() { for (int i = 0; i < wp::kNumParams; ++i) if (ccDirty[(size_t) i].exchange (false)) params[(size_t) i]->sendValueChangedMessageToListeners (params[(size_t) i]->getValue()); }
int WaterphoneProcessor::ccFor (int q) const { for (int i = 0; i < 128; ++i) if (ccMap[(size_t) i].load() == q) return i; return -1; }
std::vector<float> WaterphoneProcessor::snapshot() const { std::vector<float> v; v.reserve (params.size()); for (auto* q : params) v.push_back (q->real()); return v; }
void WaterphoneProcessor::restore (const float* v) { for (int i = 0; i < wp::kNumParams; ++i) if (auto& q = *params[(size_t) i]; q.real() != v[i]) { q.setValueNotifyingHost (q.def.toNorm (v[i])); q.setRealFromAudioThread (v[i]); } }   // store the exact value: the 0..1 round trip is lossy
void WaterphoneProcessor::set (int i, float x) { auto& q = *params[(size_t) i]; q.beginChangeGesture(); q.setValueNotifyingHost (q.def.toNorm (x)); q.endChangeGesture(); }

void WaterphoneProcessor::getStateInformation (juce::MemoryBlock& m)
{
    juce::String s = juce::String::fromUTF8 (wp::serialise (snapshot().data(), presets->currentName().toStdString(), "", "").c_str());
    for (int i = 0; i < 128; ++i) if (const int q = ccMap[(size_t) i].load(); q >= 0) s << "cc" << i << "=" << juce::String (wp::paramDefs()[(size_t) q].id) << "\n";
    for (int i = 0; i < wp::kNumParams; ++i) if (locks[i]) s << "lock=" << juce::String (wp::paramDefs()[(size_t) i].id) << "\n";
    s << "scale=" << uiScale << "\n"; m.append (s.toRawUTF8(), s.getNumBytesAsUTF8());
}
void WaterphoneProcessor::setStateInformation (const void* data, int size)
{
    const auto s = juce::String::fromUTF8 (static_cast<const char*> (data), size); std::vector<float> v ((size_t) wp::kNumParams); wp::PresetText t; if (! wp::deserialise (s.toStdString(), v.data(), t)) return;
    for (int i = 0; i < wp::kNumParams; ++i) { params[(size_t) i]->setRealFromAudioThread (v[(size_t) i]); ccDirty[(size_t) i] = true; }
    for (auto& c : ccMap) c = -1; for (auto& l : locks) l = false;
    juce::StringArray l; l.addLines (s); for (auto& x : l) { const auto k = x.upToFirstOccurrenceOf ("=", false, false), r = x.fromFirstOccurrenceOf ("=", false, false); if (k == "lock") { if (const int q = wp::findParam (r.toStdString()); q >= 0) locks[q] = true; } else if (k == "scale") uiScale = juce::jlimit (0.5, 1.5, r.getDoubleValue()); else if (k.startsWith ("cc")) { const int c = k.substring (2).getIntValue(); if (c >= 0 && c < 128) ccMap[(size_t) c] = wp::findParam (r.toStdString()); } }
    presets->setName (juce::String::fromUTF8 (t.name.c_str()));
}
juce::AudioProcessorEditor* WaterphoneProcessor::createEditor() { return new WaterphoneEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WaterphoneProcessor(); }
