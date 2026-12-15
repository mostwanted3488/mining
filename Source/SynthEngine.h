#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <random>
#include "Presets.h"

namespace mining
{
// All values are already mapped exactly like the knobs of the web preview.
struct Controls
{
    float attackMul = 1, releaseMul = 1, cutoffMul = 1, resoMul = 1, motion = 1, glide = 0, bendRange = 2, velo = 0.7f;
    float chorus = 0.45f, delay = 1, space = 0.6f, volume = 0.75f, gate = 0.55f, swing = 0, bpm = 120;
    bool arpOn = false, arpLatch = false, mono = false, syncHost = true;
    int arpMode = 0, arpRate = 3, arpOct = 2;
};

struct HostInfo { bool hasBpm = false; double bpm = 120; bool playing = false; bool hasPpq = false; double ppq = 0; };

struct SVF
{
    double ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0, k = 1;
    void set (double fc, double Q, double sr)
    {
        fc = juce::jlimit (10.0, sr * 0.49, fc);
        const double g = std::tan (juce::MathConstants<double>::pi * fc / sr);
        k = 1.0 / juce::jmax (0.05, Q);
        a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    inline void tick (double v0, double& lp, double& bp)
    {
        const double v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; lp = v2; bp = v1;
    }
    inline double bandpass (double v0) { double lp, bp; tick (v0, lp, bp); return bp * k; } // 0 dB peak (RBJ style)
    void reset() { ic1 = ic2 = 0; }
};

class Voice
{
public:
    bool active = false, released = false, isArp = false, isMono = false, sustained = false;
    int note = -1;
    juce::uint64 order = 0;

    void start (const Preset& p, int note, float vel, double sampleRate, const Controls& c, double fromFreq, int delaySamples, juce::uint64 order);
    void glideTo (int note, float glideSeconds);
    void release (double fastSeconds, double inSamples = 0);   // fastSeconds <= 0 -> preset release
    void render (float* L, float* R, int n, double bendCents, float mod, float motion);
    double releaseEndSeconds() const { return relStart / sr + R * 1.5 + 0.05; }

private:
    struct Unit { int wave; double ratio; double det; float gL, gR; double phase; };
    struct PUnit { double ratio, det, amp, tau, phase; };
    const Recipe* rc = nullptr;
    double sr = 44100, t = 0;              // t in samples since note start (negative = waiting)
    double f = 440, fcur = 440, ftarget = 440, glideCoef = 0;
    float vel = 0.8f;
    std::vector<Unit> units; std::vector<PUnit> parts;
    double pkg = 0.5, aS = 1, tauD = 1, sus = 1, R = 1;
    double relStart = -1, relLevel = 0, relTauS = 1, endS = 0;
    double cut = 1000, pk = 1000, faS = 1, fdS = 1; bool hasEnv = false; double qLin = 1;
    double fmPhaseC = 0, fmPhaseM = 0, devStart = 0, devEnd = 0, devTauS = 1;
    double lfoPh = 0, vibPh = 0, tremPh = 0;
    SVF filtL, filtR, noiseBp, hamBp; std::vector<SVF> formL, formR;
    juce::Random rng;
    int coefCounter = 0;
    double ampAt (double ts) const;
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void setPreset (int index);
    int  getPreset() const { return presetIndex; }
    void process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const Controls& c, const HostInfo& host);   // any block size
    void panic();
    void releaseArpLatchedIfOff (const Controls& c);

    std::atomic<int> strikeCount { 0 };
    std::atomic<float> outputLevel { 0 };
    bool debugBypassFx = false;

private:
    static constexpr int maxVoices = 48;
    std::array<Voice, maxVoices> voices;
    juce::uint64 orderCounter = 0;
    double sr = 44100;
    int presetIndex = 0;
    const Preset* preset = nullptr;
    Controls ctl;

    // input / playing state
    std::vector<int> held, monoStack, arpNotes, arpPhys;
    bool sustain = false; float mod = 0, bendNorm = 0; double bendCents = 0, bendTarget = 0; double lastF = 0;
    float arpVel = 0.8f; long arpStep = 0; double samplesToStep = 0; bool lastArpOn = false, lastMono = false;
    std::mt19937 rnd { 1234 };

    void processChunk (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const Controls& c, const HostInfo& host);
    int preparedBlock = 512; juce::MidiBuffer chunkMidi;
    void inOn (int n, float v); void inOff (int n);
    void noteOn (int n, float v); void noteOff (int n);
    void setSustain (bool on);
    Voice* allocVoice();
    Voice* findKeyed (int n);
    void arpTick (int offsetInBlock, double stepSamples);
    void handleMidi (const juce::MidiMessage& m);
    void releaseVoice (Voice& v, double fast = 0) { v.release (fast); }
    static void removeVal (std::vector<int>& v, int x) { v.erase (std::remove (v.begin(), v.end(), x), v.end()); }
    static bool has (const std::vector<int>& v, int x) { return std::find (v.begin(), v.end(), x) != v.end(); }

    // FX
    juce::AudioBuffer<float> bus, revBuf;
    std::vector<float> chL, chR; int chPos = 0; double chPhaseA = 0, chPhaseB = 0;
    std::vector<float> dlL, dlR; int dlPos = 0; double dlTime = 0.375;
    juce::dsp::IIR::Filter<float> dlpL, dlpR, rhpL, rhpR, rlpL, rlpR;
    juce::dsp::Convolution conv { juce::dsp::Convolution::NonUniform { 1024 } };   // zero latency, cost bounded at small host buffers
    std::vector<float> dOutL, dOutR, fxL, fxR;
    int revD = 1, decCount = 0, upCount = 0, fifoW = 0, fifoR = 0; float decL = 0, decR = 0, holdL = 0, holdR = 0;
    juce::AudioBuffer<float> revSmall; std::vector<float> revFifoL, revFifoR;
    juce::dsp::IIR::Filter<float> preL, preR, postL, postR;
    double compEnvDb = 0, compLvl = 0, limEnv = 0; double fxRev = 0.65, fxDly = 0.2;
    juce::SmoothedValue<float> sChorus, sDelay, sSpace, sVol;
};
} // namespace mining
