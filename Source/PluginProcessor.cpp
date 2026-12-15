#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace mining;

static const int bendSteps[] = { 1, 2, 3, 5, 7, 12, 24 };

float MiningProcessor::mapKnob (const juce::String& id, float v)
{
    if (id == "attack" || id == "release") return std::pow (2.0f, v * 4.0f - 1.6f);
    if (id == "cutoff") return std::pow (2.0f, v * 4.0f - 2.0f);
    if (id == "reso")   return std::pow (2.0f, v * 3.0f - 1.5f);
    if (id == "motion") return v * 2.0f;
    if (id == "glide")  return v * v * 1.2f;
    if (id == "bend")   return (float) bendSteps[juce::jlimit (0, 6, (int) std::round (v * 6))];
    if (id == "delay")  return v * 2.0f;
    if (id == "chorus" || id == "space" || id == "volume" || id == "velo") return v;
    if (id == "gate")   return 0.05f + v * 0.95f;
    if (id == "swing")  return v * 0.6f;
    if (id == "bpm")    return std::round (60.0f + v * 140.0f);
    return v;
}

juce::String MiningProcessor::knobText (const juce::String& id, float v)
{
    const float m = mapKnob (id, v);
    if (id == "attack" || id == "release" || id == "reso") return "x" + juce::String (m, 2);
    if (id == "glide")  return v < 0.01f ? juce::String ("OFF") : juce::String (juce::roundToInt (m * 1000)) + " ms";
    if (id == "bend")   return juce::String::fromUTF8 ("\xc2\xb1") + juce::String ((int) m) + " st";
    if (id == "gate")   return juce::String (juce::roundToInt (m * 100)) + "%";
    if (id == "swing")  return juce::String (juce::roundToInt (m * 100)) + "%";
    if (id == "bpm")    return juce::String ((int) m);
    return juce::String (juce::roundToInt (v * 100)) + "%";
}

juce::AudioProcessorValueTreeState::ParameterLayout MiningProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        juce::String sid (id);
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { sid, 1 }, name, juce::NormalisableRange<float> (0.0f, 1.0f), def,
                   juce::AudioParameterFloatAttributes().withStringFromValueFunction ([sid] (float v, int) { return knobText (sid, v); })));
    };
    knob ("attack", "Attack", 0.4f);   knob ("release", "Release", 0.4f);
    knob ("cutoff", "Cutoff", 0.5f);   knob ("reso", "Reso", 0.5f);
    knob ("motion", "Motion", 0.5f);   knob ("glide", "Glide", 0.0f);
    knob ("bend", "Bend Range", 1.0f / 6.0f); knob ("velo", "Velocity", 0.7f);
    knob ("chorus", "Chorus", 0.45f);  knob ("delay", "Delay", 0.5f);
    knob ("space", "Space", 0.6f);     knob ("volume", "Volume", 0.75f);
    knob ("gate", "Arp Gate", 0.55f);  knob ("swing", "Arp Swing", 0.0f);
    knob ("bpm", "Arp BPM", (120.0f - 60.0f) / 140.0f);
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "arpOn", 1 }, "Arp On", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "arpLatch", 1 }, "Arp Latch", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "sync", 1 }, "Arp Host Sync", true));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "mono", 1 }, "Mono", false));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "arpMode", 1 }, "Arp Mode", juce::StringArray { "UP", "DOWN", "UP/DN", "RANDOM", "PLAYED", "CHORD" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "arpRate", 1 }, "Arp Rate", juce::StringArray { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 3));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "arpOct", 1 }, "Arp Octaves", juce::StringArray { "1", "2", "3", "4" }, 1));
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "preset", 1 }, "Preset", 0, (int) getBank().presets.size() - 1, 0));
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "octave", 1 }, "Keyboard Octave", -2, 3, 0));
    return l;
}

MiningProcessor::MiningProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MINING", createLayout())
{
    // default sound: Crystal Shimmer
    auto& b = getBank();
    for (int i = 0; i < (int) b.presets.size(); ++i)
        if (b.presets[(size_t) i].sound == "Crystal Shimmer") { setParam ("preset", (float) i); break; }
}

bool MiningProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void MiningProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, juce::jmax (16, samplesPerBlock));
    engine.setPreset (currentPreset());
    keyboardState.reset();
}

int MiningProcessor::currentPreset() const { return (int) apvts.getRawParameterValue ("preset")->load(); }

void MiningProcessor::setParam (const juce::String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
}

void MiningProcessor::selectPreset (int index)
{
    auto& b = getBank();
    index = (index % (int) b.presets.size() + (int) b.presets.size()) % (int) b.presets.size();
    setParam ("preset", (float) index);
    const auto& arp = b.presets[(size_t) index].recipe.arp;
    if (arp.present)
    {
        setParam ("arpMode", (float) arp.mode);
        setParam ("arpRate", (float) arp.rate);
        setParam ("arpOct", (float) (arp.octaves - 1));
        setParam ("gate", juce::jlimit (0.0f, 1.0f, (arp.gate - 0.05f) / 0.95f));
        setParam ("swing", juce::jlimit (0.0f, 1.0f, arp.swing / 0.6f));
        setParam ("arpOn", 1.0f);
        arpFromPreset = true;
    }
    else if (arpFromPreset)
    {
        setParam ("arpOn", 0.0f);
        arpFromPreset = false;
    }
}

void MiningProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    if (panicRequested.exchange (false)) engine.panic();
    const int p = currentPreset();
    if (p != engine.getPreset()) engine.setPreset (p);

    auto raw = [&] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    Controls c;
    c.attackMul = mapKnob ("attack", raw ("attack")); c.releaseMul = mapKnob ("release", raw ("release"));
    c.cutoffMul = mapKnob ("cutoff", raw ("cutoff")); c.resoMul = mapKnob ("reso", raw ("reso"));
    c.motion = mapKnob ("motion", raw ("motion")); c.glide = mapKnob ("glide", raw ("glide"));
    c.bendRange = mapKnob ("bend", raw ("bend")); c.velo = raw ("velo");
    c.chorus = raw ("chorus"); c.delay = mapKnob ("delay", raw ("delay")); c.space = raw ("space"); c.volume = raw ("volume");
    c.gate = mapKnob ("gate", raw ("gate")); c.swing = mapKnob ("swing", raw ("swing")); c.bpm = mapKnob ("bpm", raw ("bpm"));
    c.arpOn = raw ("arpOn") > 0.5f; c.arpLatch = raw ("arpLatch") > 0.5f; c.mono = raw ("mono") > 0.5f; c.syncHost = raw ("sync") > 0.5f;
    c.arpMode = (int) raw ("arpMode"); c.arpRate = (int) raw ("arpRate"); c.arpOct = (int) raw ("arpOct") + 1;

    HostInfo h;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) { h.hasBpm = true; h.bpm = *bpm; }
            h.playing = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) { h.hasPpq = true; h.ppq = *ppq; }
        }

    juce::AudioBuffer<float> stereo;
    if (buffer.getNumChannels() >= 2) engine.process (buffer, midi, c, h);
    else
    {
        stereo.setSize (2, n);
        engine.process (stereo, midi, c, h);
        buffer.copyFrom (0, 0, stereo, 0, 0, n);
        buffer.addFrom (0, 0, stereo, 1, 0, n);
        buffer.applyGain (0.5f);
    }
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
}

int MiningProcessor::getNumPrograms() { return (int) getBank().presets.size(); }
int MiningProcessor::getCurrentProgram() { return currentPreset(); }
void MiningProcessor::setCurrentProgram (int index) { selectPreset (index); }
const juce::String MiningProcessor::getProgramName (int index)
{
    auto& b = getBank();
    return juce::isPositiveAndBelow (index, (int) b.presets.size()) ? b.presets[(size_t) index].sound : juce::String();
}

void MiningProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("arpFromPreset", arpFromPreset, nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void MiningProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            arpFromPreset = (bool) vt.getProperty ("arpFromPreset", false);
            uiScale = (double) vt.getProperty ("uiScale", 0.0);
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* MiningProcessor::createEditor() { return new MiningEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MiningProcessor(); }
