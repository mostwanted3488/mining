#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "SynthEngine.h"

class MiningProcessor : public juce::AudioProcessor
{
public:
    MiningProcessor();
    ~MiningProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MINING"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // UI helpers (message thread)
    void selectPreset (int index);          // also loads the arp settings of Arp blocks
    int  currentPreset() const;
    void requestPanic() { panicRequested = true; keyboardState.allNotesOff (0); }
    void setParam (const juce::String& id, float realValue);
    float getParamValue (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

    juce::AudioProcessorValueTreeState apvts;
    double uiScale = 0.0;   // 0 = choose from the screen size
    juce::MidiKeyboardState keyboardState;
    mining::Engine engine;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static float mapKnob (const juce::String& id, float v);
    static juce::String knobText (const juce::String& id, float v);

private:
    std::atomic<bool> panicRequested { false };
    bool arpFromPreset = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MiningProcessor)
};
