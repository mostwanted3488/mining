// Renders the plugin editor offscreen to PNG files (visual check without a DAW).
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    MiningProcessor proc;
    proc.prepareToPlay (44100, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto shot = [&] (const juce::String& name)
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f ("/tmp/" + name + ".png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    };
    auto pump = [&] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    // play a chord through the engine so the scene reacts
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer mb;
    for (int n : { 60, 64, 67 }) mb.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
    proc.processBlock (buf, mb);
    pump (300);
    shot ("ed_main");
    if (argc > 1) { proc.selectPreset (juce::String (argv[1]).getIntValue()); pump (300); shot ("ed_preset"); }
    // open the browser
    for (auto* panelComp : ed->getChildren()) for (auto* c : panelComp->getChildren()) if (auto* d = dynamic_cast<PresetDisplay*> (c)) if (d->onClick) d->onClick();
    pump (300);
    shot ("ed_browser");
    ed.reset();
    return 0;
}
