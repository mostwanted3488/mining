#pragma once
#include <juce_core/juce_core.h>
#include <vector>
#include <array>

namespace mining
{
enum Wave { Sine = 0, Saw, Square, Triangle };

struct OscDef   { int wave = Saw; int unison = 1; float spread = 0, gain = 0.5f, detune = 0; int octave = 0; };
struct Partial  { float ratio = 1, gain = 1, decayMul = 1; };
struct ArpDef   { bool present = false; int mode = 0; int rate = 3; int octaves = 2; float gate = 0.5f, swing = 0; };

struct Recipe
{
    std::vector<OscDef> osc;
    bool  hasFm = false;    float fmRatio = 1, fmIndex = 1, fmDecay = 1, fmGain = 0.5f;
    bool  hasAdd = false;   std::vector<Partial> partials; float addDecay = 1, addB = 0, addDet = 0;
    bool  hasHammer = false; float hamFreq = 0, hamGain = 0;
    bool  hasNoise = false; float noiseFreq = 1000, noiseGain = 0;
    std::vector<std::array<float, 2>> formants;
    bool  hasLfo = false;   float lfoRate = 0, lfoDepth = 0;
    bool  hasVib = false;   float vibRate = 5.5f, vibDepth = 0;
    bool  hasTrem = false;  float tremRate = 0, tremDepth = 0;
    bool  hasPd = false;    float pdSemis = 0, pdTime = 0.05f;
    float cut = 1000, q = 1, env = 0, fa = 0.1f, fd = 1.2f, a = 0.01f, dc = 1, s = 1, r = 1, rev = 0.5f, dly = 0.2f, vol = 0.5f;
    ArpDef arp;
};

struct Preset
{
    juce::String category, sound, block;
    int hardness = 8;
    juce::uint32 glow = 0xffffffff;               // ARGB
    std::vector<juce::uint32> particleColours;   // ARGB
    std::array<juce::uint32, 256> texture {};   // ARGB
    Recipe recipe;
    float norm = 1.0f;
};

struct Bank
{
    std::vector<Preset> presets;
    juce::StringArray categoryKeys, categoryNames;
    std::vector<std::array<int, 2>> crack;
    std::array<juce::uint32, 256> pickaxe {};
    juce::String categoryName (const juce::String& key) const
    {
        auto i = categoryKeys.indexOf (key);
        return i >= 0 ? categoryNames[i] : key;
    }
};

const Bank& getBank();

static const char* const arpModeNames[] = { "UP", "DOWN", "UP/DN", "RANDOM", "PLAYED", "CHORD" };
static const char* const arpRateNames[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
static const double arpRateBeats[]      = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
} // namespace mining
