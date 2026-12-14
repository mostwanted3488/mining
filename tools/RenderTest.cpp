// Offline render of every preset (same test as the web preview): chord C3 G3 C4 E4, vel 0.8, held 2.5 s, 6 s total.
#include <juce_core/juce_core.h>
#include "../Source/SynthEngine.h"

int main (int argc, char** argv)
{
    juce::ignoreUnused (argc, argv);
    const double sr = 44100; const int block = 256;
    auto& bank = mining::getBank();
    const juce::File outDir ("/tmp/cpp_rend"); outDir.createDirectory();
    juce::String mode = argc > 1 ? juce::String (argv[1]) : "chord";
    for (int p = 0; p < (int) bank.presets.size(); ++p)
    {
        mining::Engine eng; eng.prepare (sr, block); eng.setPreset (p);
        mining::Controls c; mining::HostInfo h;
        if (mode == "dry") { c.space = 0; c.delay = 0; c.chorus = 0; }
        if (mode == "bus") eng.debugBypassFx = true;
        if (argc > 2 && p != juce::String (argv[2]).getIntValue()) continue;
        if (mode == "arp") { c.arpOn = true; c.arpMode = bank.presets[(size_t) p].recipe.arp.mode; }
        const int total = (int) (sr * 6), holdS = (int) (sr * 2.5);
        std::vector<float> mono ((size_t) total);
        juce::AudioBuffer<float> buf (2, block);
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = juce::jmin (block, total - pos);
            buf.setSize (2, n, false, false, true);
            juce::MidiBuffer mb;
            for (int note : { 48, 55, 60, 64 })
            {
                if (pos == 0) mb.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 102), 0);
                if (holdS >= pos && holdS < pos + n) mb.addEvent (juce::MidiMessage::noteOff (1, note), holdS - pos);
            }
            eng.process (buf, mb, c, h);
            for (int i = 0; i < n; ++i) mono[(size_t) (pos + i)] = 0.5f * (buf.getSample (0, i) + buf.getSample (1, i));
        }
        juce::File f = outDir.getChildFile (juce::String (p) + "_" + mode + ".f32");
        f.replaceWithData (mono.data(), mono.size() * sizeof (float));
    }
    std::cout << "rendered " << bank.presets.size() << std::endl;
    return 0;
}
