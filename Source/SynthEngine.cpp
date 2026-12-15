#include "SynthEngine.h"

namespace mining
{
static constexpr double twoPi = juce::MathConstants<double>::twoPi;

static inline double polyBlep (double t, double dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}

// sin(2*pi*x) for x in cycles, polynomial (error < 4e-6), much cheaper than std::sin in the voice loops
static inline double fastSin (double x)
{
    x -= std::floor (x + 0.5);
    if (x > 0.25) x = 0.5 - x; else if (x < -0.25) x = -0.5 - x;
    const double y = x * twoPi, y2 = y * y;
    return y * (1.0 + y2 * (-1.0 / 6 + y2 * (1.0 / 120 + y2 * (-1.0 / 5040 + y2 * (1.0 / 362880)))));
}

static inline double wave (int w, double ph, double dt)
{
    switch (w)
    {
        case Saw:      return 2.0 * ph - 1.0 - polyBlep (ph, dt);
        case Square:   { double v = ph < 0.5 ? 1.0 : -1.0; v += polyBlep (ph, dt); v -= polyBlep (std::fmod (ph + 0.5, 1.0), dt); return v; }
        case Triangle: return 4.0 * std::abs (ph - 0.5) - 1.0;
        default:       return fastSin (ph);
    }
}

//==============================================================================
void Voice::start (const Preset& p, int n, float velIn, double sampleRate, const Controls& c, double fromFreq, int delaySamples, juce::uint64 ord)
{
    rc = &p.recipe; const Recipe& P = *rc;
    sr = sampleRate; note = n; order = ord;
    active = true; released = false; isArp = false; isMono = false; sustained = false;
    t = -(double) delaySamples; relStart = -1;
    vel = 1.0f - c.velo + c.velo * velIn;
    f = 440.0 * std::pow (2.0, (n - 69) / 12.0);
    if (fromFreq > 0 && c.glide > 0.0005f) { fcur = fromFreq; ftarget = f; glideCoef = std::exp (-1.0 / ((c.glide / 3.0) * sr)); }
    else { fcur = ftarget = f; glideCoef = 0; }

    units.clear(); parts.clear();
    for (auto& o : P.osc)
    {
        const int u = o.unison;
        for (int i = 0; i < u; ++i)
        {
            const double d = (u > 1 ? ((double) i / (u - 1) - 0.5) * 2.0 * o.spread : 0.0) + o.detune;
            double pan = u > 1 ? ((double) i / (u - 1) - 0.5) * 1.5 : 0.0;
            pan = juce::jlimit (-1.0, 1.0, pan);
            const double x = (pan + 1.0) * 0.5, g = o.gain / std::sqrt ((double) u);
            double ratio = std::pow (2.0, (double) o.octave);
            while (ratio < 1.0 && f * ratio < 24.0) ratio *= 2.0;   // octave-down layers never drop below hearing range
            units.push_back ({ o.wave, ratio, std::pow (2.0, d / 1200.0),
                               (float) (std::cos (x * juce::MathConstants<double>::halfPi) * g),
                               (float) (std::sin (x * juce::MathConstants<double>::halfPi) * g), 0.0 });
        }
    }
    if (P.hasFm)
    {
        devStart = f * P.fmIndex * (0.5 + vel); devEnd = f * P.fmIndex * 0.12; devTauS = juce::jmax (1.0, P.fmDecay / 3.0 * sr);
        fmPhaseC = fmPhaseM = 0;
    }
    if (P.hasAdd)
    {
        const double kt = std::pow (262.0 / f, 0.35);
        for (auto& pt : P.partials)
        {
            const double rr = pt.ratio * std::sqrt (1.0 + P.addB * pt.ratio * pt.ratio);
            if (f * rr > sr * 0.45) continue;
            for (int j = 0; j < (P.addDet != 0 ? 2 : 1); ++j)
            {
                const double amp = pt.gain * (j ? 0.6 : 1.0) * (0.55 + vel * 0.45);
                const double tau = juce::jmax (0.03, P.addDecay * pt.decayMul * kt) / 3.0 * sr;
                parts.push_back ({ rr, j ? std::pow (2.0, P.addDet / 1200.0) : 1.0, amp, std::exp (-1.0 / tau), 0.0 });
            }
        }
    }
    const double cm = c.cutoffMul;
    const double keyTrack = std::pow (2.0, (n - 56) / 12.0 * 0.5);   // half key tracking: high notes stay bright, low notes stay round
    cut = juce::jmin (16000.0, P.cut * cm * (0.6 + vel * 0.6) * keyTrack);
    pk  = juce::jmin (18000.0, cut + P.env * cm * vel * keyTrack);
    hasEnv = P.env != 0; faS = juce::jmax (1.0, P.fa * sr); fdS = juce::jmax (1.0, P.fd * sr);
    qLin = std::pow (10.0, juce::jmin (30.0, (double) P.q * c.resoMul) / 20.0);
    filtL.reset(); filtR.reset(); filtL.set (cut, qLin, sr); filtR.set (cut, qLin, sr);
    formL.assign (P.formants.size(), {}); formR.assign (P.formants.size(), {});
    for (size_t k = 0; k < P.formants.size(); ++k)
    {
        const double fScale = juce::jmax (1.0, f * 1.25 / P.formants[0][0]);   // formants follow very high notes
        const double ff = P.formants[k][0] * (n > 66 ? 1.08 : 1.0) * fScale;
        formL[k].set (ff, 4.5, sr); formR[k].set (ff, 4.5, sr);
    }
    noiseBp.reset(); if (P.hasNoise) noiseBp.set (P.noiseFreq, 0.8, sr);
    hamBp.reset();   if (P.hasHammer) hamBp.set (P.hamFreq, 1.0, sr);
    const double a = juce::jmax (0.004, (double) P.a * c.attackMul);
    aS = a * sr; pkg = P.vol * p.norm * (0.35 + vel * 0.65); sus = P.s; tauD = juce::jmax (1.0, P.dc / 3.0 * sr);
    R = juce::jmax (0.05, (double) P.r * c.releaseMul);
    lfoPh = vibPh = tremPh = 0; coefCounter = 0;
    rng.setSeed ((juce::int64) ord * 7919 + n);
}

double Voice::ampAt (double ts) const
{
    if (ts < 0) return 0;
    if (ts < aS) return pkg * ts / aS;
    return pkg * sus + (pkg - pkg * sus) * std::exp (-(ts - aS) / tauD);
}

void Voice::glideTo (int n, float glideSeconds)
{
    note = n; f = 440.0 * std::pow (2.0, (n - 69) / 12.0); ftarget = f;
    glideCoef = std::exp (-1.0 / (juce::jmax (0.008, glideSeconds / 3.0) * sr));
}

void Voice::release (double fast, double inSamples)
{
    const double Rr = fast > 0 ? fast : R;
    double rs = juce::jmax (t, 0.0) + inSamples;
    if (inSamples > 0) rs = juce::jmax (rs, aS + 0.002 * sr);
    const double newTau = juce::jmax (1.0, Rr / 6.0 * sr);
    if (released)
    {
        if (fast > 0 && newTau < relTauS)          // speed up an ongoing / scheduled release
        {
            const double now = juce::jmax (t, 0.0);
            relLevel = (relStart >= 0 && now >= relStart) ? relLevel * std::exp (-(now - relStart) / relTauS) : ampAt (now);
            relStart = now; relTauS = newTau; endS = now + (Rr * 1.5 + 0.05) * sr;
        }
        return;
    }
    released = true;
    relLevel = ampAt (rs); relStart = rs; relTauS = newTau; endS = rs + (Rr * 1.5 + 0.05) * sr;
}

void Voice::render (float* L, float* Rt, int n, double bendCents, float mod, float motion)
{
    const Recipe& P = *rc;
    const bool vibOn = P.hasVib || mod > 0.001f;
    const double vibDepth = (P.hasVib ? P.vibDepth * motion : 0.0) + mod * 25.0;
    const double vibInc = twoPi * (P.hasVib ? P.vibRate : 5.5) / sr;
    const bool lfoOn = P.hasLfo && motion > 0;
    const double lfoInc = lfoOn ? twoPi * P.lfoRate * (0.5 + motion * 0.5) * (1 + mod * 3) / sr : 0;
    const double lfoDepth = lfoOn ? P.lfoDepth * motion * (1 + mod * 2) : 0;
    const bool tremOn = P.hasTrem && motion > 0;
    const double tdp = tremOn ? juce::jmin (1.0, (double) P.tremDepth * motion) : 0, tremInc = twoPi * P.tremRate / sr;
    const double inv = 1.0 / sr;
    const double hamEnd = 0.2 * sr, ham1 = 0.001 * sr, hamTau = 0.012 * sr, p2ms = 0.002 * sr;
    const double devCoef = P.hasFm ? std::exp (-1.0 / devTauS) : 0;

    for (int i = 0; i < n; ++i)
    {
        if (t < 0) { t += 1; continue; }
        if (released && t >= endS) { active = false; return; }
        const double amp = (relStart >= 0 && t >= relStart) ? relLevel * std::exp (-(t - relStart) / relTauS) : ampAt (t);
        if (glideCoef > 0) fcur = ftarget + (fcur - ftarget) * glideCoef;
        double pd = 1.0;
        if (P.hasPd) { const double pT = P.pdTime * sr; if (t < pT) pd = std::pow (2.0, P.pdSemis / 12.0 * (1.0 - t / pT)); }
        double cents = bendCents;
        if (vibOn) { cents += vibDepth * std::sin (vibPh); vibPh += vibInc; }
        const double mul = std::exp2 (cents / 1200.0), base = fcur * pd * mul;

        double sL = 0, sR = 0, mono = 0;
        for (auto& u : units)
        {
            const double dt = juce::jmin (0.49, base * u.ratio * u.det * inv);
            const double v = wave (u.wave, u.phase, dt);
            u.phase += dt; if (u.phase >= 1.0) u.phase -= 1.0;
            sL += v * u.gL; sR += v * u.gR;
        }
        if (! formL.empty())
        {
            double fl = 0, fr = 0;
            for (size_t k = 0; k < formL.size(); ++k)
            {
                const double g = P.formants[k][1] * 3.0;
                fl += formL[k].bandpass (sL) * g; fr += formR[k].bandpass (sR) * g;
            }
            sL = fl; sR = fr;
        }
        if (P.hasFm)
        {
            const double dev = devEnd + (devStart - devEnd) * std::exp (-t / devTauS);
            juce::ignoreUnused (devCoef);
            const double m = fastSin (fmPhaseM);
            fmPhaseM += fcur * pd * P.fmRatio * mul * inv; fmPhaseM -= std::floor (fmPhaseM);
            const double cf = (fcur * pd + dev * m) * mul;
            const double cv = fastSin (fmPhaseC);
            fmPhaseC += cf * inv; fmPhaseC -= std::floor (fmPhaseC);
            sL += cv * P.fmGain * 0.70710678; sR += cv * P.fmGain * 0.70710678;
        }
        for (auto& pt : parts)
        {
            double e;
            if (t < p2ms) e = pt.amp * t / p2ms;
            else { e = pt.amp; pt.amp *= pt.tau; if (t < p2ms + 1) {} }
            if (e < 1e-6) continue;
            mono += fastSin (pt.phase) * e;
            pt.phase += base * pt.ratio * pt.det * inv; pt.phase -= std::floor (pt.phase);
        }
        if (P.hasHammer && t < hamEnd)
        {
            const double g = P.hamGain * vel * (t < ham1 ? t / ham1 : std::exp (-(t - ham1) / hamTau));
            mono += hamBp.bandpass (rng.nextFloat() * 2.0f - 1.0f) * g;
        }
        if (P.hasNoise) mono += noiseBp.bandpass (rng.nextFloat() * 2.0f - 1.0f) * P.noiseGain;
        sL += mono; sR += mono;

        if (--coefCounter <= 0)
        {
            coefCounter = 16;
            double fc = cut;
            if (hasEnv) fc = t < faS ? cut + (pk - cut) * t / faS : cut * 1.2 + (pk - cut * 1.2) * std::exp (-(t - faS) / fdS);
            if (lfoOn) fc += lfoDepth * std::sin (lfoPh);
            filtL.set (fc, qLin, sr); filtR.set (fc, qLin, sr);
        }
        if (lfoOn) lfoPh += lfoInc;
        double lp, bp, yL, yR;
        filtL.tick (sL, lp, bp); yL = lp;
        filtR.tick (sR, lp, bp); yR = lp;
        double g = amp;
        if (tremOn) { g *= 1.0 - tdp * 0.5 + tdp * 0.5 * std::sin (tremPh); tremPh += tremInc; }
        L[i] += (float) (yL * g); Rt[i] += (float) (yR * g);
        t += 1;
    }
}

//==============================================================================
void Engine::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate; preparedBlock = juce::jmax (16, maxBlock); chunkMidi.ensureSize (4096);
    bus.setSize (2, maxBlock); revBuf.setSize (2, maxBlock);
    dOutL.assign ((size_t) maxBlock, 0); dOutR = dOutL; fxL = dOutL; fxR = dOutL;
    chL.assign ((size_t) (0.1 * sr) + 4, 0); chR = chL; chPos = 0;
    dlL.assign ((size_t) (2.0 * sr) + 4, 0); dlR = dlL; dlPos = 0;
    auto lp = [&] (double fc) { return juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, fc, std::pow (10.0, 1.0 / 20.0)); };
    auto hp = [&] (double fc) { return juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, fc, std::pow (10.0, 1.0 / 20.0)); };
    dlpL.coefficients = lp (2800); dlpR.coefficients = lp (2800);
    rlpL.coefficients = lp (6000); rlpR.coefficients = lp (6000);
    rhpL.coefficients = hp (180);  rhpR.coefficients = hp (180);
    for (auto* fl : { &dlpL, &dlpR, &rlpL, &rlpR, &rhpL, &rhpR }) fl->reset();

    // The reverb is band-limited to 180 Hz - 6 kHz, so above 48 kHz it runs decimated (same sound, a fraction of the CPU).
    revD = juce::jmax (1, (int) std::round (sr / 48000.0));
    const double rsr = sr / revD;
    juce::dsp::ProcessSpec spec { rsr, (juce::uint32) (maxBlock / revD + 2), 2 };
    revSmall.setSize (2, maxBlock / revD + 2); revFifoL.assign (4096, 0); revFifoR = revFifoL; fifoW = fifoR = 0; decCount = 0; decL = decR = 0; holdL = holdR = 0;
    preL.coefficients = lp (6000); preR.coefficients = lp (6000); postL.coefficients = lp (6000); postR.coefficients = lp (6000);
    for (auto* fl : { &preL, &preR, &postL, &postR }) fl->reset();
    // Reverb impulse identical to the web version, normalised like a Web Audio ConvolverNode.
    const int len = (int) (rsr * 5.5), pre = (int) (rsr * 0.025);
    juce::AudioBuffer<float> ir (2, len);
    juce::Random r (99);
    double power = 0;
    for (int ch = 0; ch < 2; ++ch)
    {
        auto* d = ir.getWritePointer (ch); double y = 0;
        for (int i = 0; i < len; ++i)
        {
            y = y * 0.55 + (r.nextDouble() * 2 - 1) * 0.45;
            d[i] = i < pre ? 0.0f : (float) (y * std::pow (1.0 - (double) (i - pre) / (len - pre), 2.6));
            power += (double) d[i] * d[i];
        }
    }
    power = std::sqrt (power / (2.0 * len));
    if (! std::isfinite (power) || power < 0.000125) power = 0.000125;
    ir.applyGain ((float) ((1.0 / power) * 0.00125 * (44100.0 / rsr)));
    conv.reset();
    conv.prepare (spec);
    conv.loadImpulseResponse (std::move (ir), rsr, juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::no,
                              juce::dsp::Convolution::Normalise::no);
    for (auto* s : { &sChorus, &sDelay, &sSpace, &sVol }) s->reset (sr, 0.05);
    for (auto& v : voices) v.active = false;
    compEnvDb = 0;
}

void Engine::setPreset (int index)
{
    auto& bank = getBank();
    presetIndex = juce::jlimit (0, (int) bank.presets.size() - 1, index);
    preset = &bank.presets[(size_t) presetIndex];
}

void Engine::panic()
{
    for (auto& v : voices) if (v.active) v.release (0.05);
    held.clear(); monoStack.clear(); arpNotes.clear(); arpPhys.clear();
}

Voice* Engine::allocVoice()
{
    Voice* best = nullptr;
    for (auto& v : voices) if (! v.active) return &v;
    for (auto& v : voices) if (best == nullptr || v.order < best->order) best = &v;   // steal oldest
    return best;
}

Voice* Engine::findKeyed (int n)
{
    for (auto& v : voices) if (v.active && ! v.released && ! v.isArp && ! v.isMono && v.note == n) return &v;
    return nullptr;
}

void Engine::noteOn (int n, float vel)
{
    if (auto* v = findKeyed (n)) v->release (0.06);
    int count = 0; Voice* oldest = nullptr;
    for (auto& v : voices) if (v.active && ! v.released && ! v.isArp && ! v.isMono) { ++count; if (! oldest || v.order < oldest->order) oldest = &v; }
    if (count >= 16 && oldest) oldest->release (0.06);
    auto* v = allocVoice();
    v->start (*preset, n, vel, sr, ctl, 0, 0, ++orderCounter);
    strikeCount++;
}

void Engine::noteOff (int n)
{
    if (sustain) return;
    if (auto* v = findKeyed (n)) v->release (0);
}

void Engine::setSustain (bool on)
{
    sustain = on;
    if (on) return;
    for (auto& v : voices)
    {
        if (! v.active || v.released || v.isArp) continue;
        if (v.isMono) { if (monoStack.empty()) v.release (0); }
        else if (! has (held, v.note)) v.release (0);
    }
}

void Engine::inOn (int n, float vel)
{
    removeVal (held, n); held.push_back (n);
    if (ctl.arpOn)
    {
        if (ctl.arpLatch && arpPhys.empty()) arpNotes.clear();
        removeVal (arpPhys, n); arpPhys.push_back (n);
        if (! has (arpNotes, n)) arpNotes.push_back (n);
        arpVel = vel; return;
    }
    if (ctl.mono)
    {
        removeVal (monoStack, n); monoStack.push_back (n);
        Voice* mv = nullptr;
        for (auto& v : voices) if (v.active && v.isMono && ! v.released) mv = &v;
        if (mv) mv->glideTo (n, ctl.glide);
        else
        {
            mv = allocVoice();
            mv->start (*preset, n, vel, sr, ctl, lastF, 0, ++orderCounter);
            mv->isMono = true;
        }
        lastF = 440.0 * std::pow (2.0, (n - 69) / 12.0);
        strikeCount++;
        return;
    }
    noteOn (n, vel);
}

void Engine::inOff (int n)
{
    removeVal (held, n);
    if (ctl.arpOn)
    {
        removeVal (arpPhys, n);
        if (! ctl.arpLatch) removeVal (arpNotes, n);
        return;
    }
    if (ctl.mono)
    {
        removeVal (monoStack, n);
        Voice* mv = nullptr;
        for (auto& v : voices) if (v.active && v.isMono && ! v.released) mv = &v;
        if (! mv) return;
        if (! monoStack.empty())
        {
            const int top = monoStack.back();
            if (mv->note != top) { mv->glideTo (top, ctl.glide); lastF = 440.0 * std::pow (2.0, (top - 69) / 12.0); }
        }
        else if (! sustain) mv->release (0);
        return;
    }
    noteOff (n);
}

void Engine::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) inOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) inOff (m.getNoteNumber());
    else if (m.isSustainPedalOn()) setSustain (true);
    else if (m.isSustainPedalOff()) setSustain (false);
    else if (m.isControllerOfType (1)) mod = m.getControllerValue() / 127.0f;
    else if (m.isAllNotesOff() || m.isAllSoundOff()) panic();
    else if (m.isPitchWheel()) bendNorm = (m.getPitchWheelValue() - 8192) / 8192.0f;
}

void Engine::arpTick (int offset, double stepSamples)
{
    const long st = arpStep;
    const double acc = st % 4 == 0 ? 1.0 : 0.82;
    std::vector<int> ns;
    if (ctl.arpMode == 5)
    {
        const int c = (int) (st % juce::jmax (1, ctl.arpOct));
        for (int n : arpNotes) ns.push_back (n + 12 * c);
    }
    else
    {
        std::vector<int> base = arpNotes;
        if (ctl.arpMode != 4) std::sort (base.begin(), base.end());
        std::vector<int> ex;
        for (int o = 0; o < ctl.arpOct; ++o) for (int n : base) ex.push_back (n + 12 * o);
        if (ctl.arpMode == 1) std::reverse (ex.begin(), ex.end());
        if (ctl.arpMode == 2 && ex.size() > 2) { auto mid = std::vector<int> (ex.begin() + 1, ex.end() - 1); std::reverse (mid.begin(), mid.end()); ex.insert (ex.end(), mid.begin(), mid.end()); }
        if (ex.empty()) return;
        if (ctl.arpMode == 3) ns.push_back (ex[(size_t) std::uniform_int_distribution<int> (0, (int) ex.size() - 1) (rnd)]);
        else ns.push_back (ex[(size_t) (st % (long) ex.size())]);
    }
    const int swingOff = (st % 2) ? (int) (ctl.swing * stepSamples * 0.5) : 0;
    const double gateS = juce::jmax (0.02 * sr, stepSamples * ctl.gate);
    for (int n : ns)
    {
        if (n < 0 || n > 127) continue;
        auto* v = allocVoice();
        v->start (*preset, n, (float) (arpVel * acc), sr, ctl, 0, offset + swingOff, ++orderCounter);
        v->isArp = true;
        v->release (0, gateS);   // scheduled release, counted from the (swung) note start
    }
    int arpCount = 0;
    for (auto& v : voices) if (v.active && v.isArp && ! (v.released && false)) ++arpCount;
    while (arpCount > 14)
    {
        Voice* oldest = nullptr;
        for (auto& v : voices) if (v.active && v.isArp && (! oldest || v.order < oldest->order)) oldest = &v;
        if (! oldest) break;
        oldest->active = false; --arpCount;   // hard steal (its tail is already decaying)
    }
    strikeCount++;
    arpStep++;
}

static double compCurve (double x)   // Web-Audio-like compressor: threshold -18, ratio 3, knee 30 (starting at threshold)
{
    const double T = -18, Rr = 3, W = 30;
    if (x <= T) return x;
    if (x < T + W) return x + (1.0 / Rr - 1.0) * (x - T) * (x - T) / (2 * W);
    return T + W * (1 + 1.0 / Rr) / 2 + (x - T - W) / Rr;
}

void Engine::process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const Controls& c, const HostInfo& host)
{
    const int total = out.getNumSamples();
    if (total <= preparedBlock) { processChunk (out, midi, c, host); return; }
    for (int start = 0; start < total; start += preparedBlock)
    {
        const int len = juce::jmin (preparedBlock, total - start);
        juce::AudioBuffer<float> sub (out.getArrayOfWritePointers(), out.getNumChannels(), start, len);
        chunkMidi.clear();
        for (const auto meta : midi)
            if (meta.samplePosition >= start && meta.samplePosition < start + len)
                chunkMidi.addEvent (meta.getMessage(), meta.samplePosition - start);
        HostInfo h = host;
        if (h.hasPpq && h.hasBpm) h.ppq += start / sr * h.bpm / 60.0;
        processChunk (sub, chunkMidi, c, h);
    }
}

void Engine::processChunk (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const Controls& c, const HostInfo& host)
{
    const int n = out.getNumSamples();
    if (preset == nullptr) setPreset (presetIndex);

    // mode transitions
    if (c.arpOn != lastArpOn)
    {
        if (c.arpOn) { for (auto& v : voices) if (v.active && ! v.isArp) v.release (0.05); arpNotes = held; arpPhys = held; monoStack.clear(); arpStep = 0; samplesToStep = 0; }
        else { arpNotes.clear(); arpPhys.clear(); for (auto& v : voices) if (v.active && v.isArp) v.release (0.05); }
        lastArpOn = c.arpOn;
    }
    if (c.mono != lastMono) { for (auto& v : voices) if (v.active && ! v.isArp) v.release (0.05); monoStack.clear(); lastMono = c.mono; }
    if (! c.arpLatch && ctl.arpLatch) { std::vector<int> keep; for (int x : arpNotes) if (has (arpPhys, x)) keep.push_back (x); arpNotes = keep; }
    ctl = c;

    const double bpm = (c.syncHost && host.hasBpm && host.bpm > 1) ? host.bpm : (double) c.bpm;
    const double stepSamples = 60.0 / bpm * arpRateBeats[juce::jlimit (0, 5, c.arpRate)] * sr;
    const bool gridSync = c.syncHost && host.playing && host.hasPpq;
    if (gridSync)
    {
        const double pos = host.ppq / arpRateBeats[juce::jlimit (0, 5, c.arpRate)];
        const double frac = pos - std::floor (pos);
        samplesToStep = frac < 1e-9 ? 0 : (1.0 - frac) * stepSamples;
    }

    bendTarget = bendNorm * c.bendRange * 100.0;
    bendCents += (bendTarget - bendCents) * (1.0 - std::exp (-n / (0.01 * sr)));

    bus.setSize (2, n, false, false, true); bus.clear();
    auto* L = bus.getWritePointer (0); auto* R = bus.getWritePointer (1);

    auto renderTo = [&] (int from, int to)
    {
        if (to <= from) return;
        for (auto& v : voices) if (v.active) v.render (L + from, R + from, to - from, bendCents, mod, c.motion);
    };

    auto it = midi.cbegin();
    int pos = 0;
    while (pos < n)
    {
        const int nextMidi = it != midi.cend() ? juce::jlimit (pos, n, (*it).samplePosition) : n;
        const bool arpRunning = c.arpOn && ! arpNotes.empty();
        if (! arpRunning) { arpStep = 0; if (! gridSync) samplesToStep = 0; }
        const bool clockOn = arpRunning || gridSync;
        const int nextArp = clockOn ? juce::jlimit (pos, n, pos + (int) std::ceil (juce::jmax (0.0, samplesToStep) - 1e-6)) : n;
        const int segEnd = juce::jmin (nextMidi, nextArp);
        renderTo (pos, segEnd);
        if (clockOn) samplesToStep -= (segEnd - pos);
        pos = segEnd;
        if (pos >= n) break;
        if (clockOn && pos == nextArp && samplesToStep <= 0.5)
        {
            if (arpRunning) arpTick (0, stepSamples);
            samplesToStep += stepSamples;
            continue;
        }
        while (it != midi.cend() && (*it).samplePosition <= pos) { handleMidi ((*it).getMessage()); ++it; }
    }
    // voices started at 'pos' inside the loop render from that position: handled because render() is called per segment.

    if (debugBypassFx) { out.clear(); out.copyFrom (0, 0, bus, 0, 0, n); if (out.getNumChannels() > 1) out.copyFrom (1, 0, bus, 1, 0, n); return; }
    // ---------------- FX (same graph as the web preview) ----------------
    sChorus.setTargetValue (c.chorus * 0.9f);
    sDelay.setTargetValue ((float) (preset->recipe.dly * c.delay));
    sSpace.setTargetValue ((float) (c.space * preset->recipe.rev * 1.6));
    sVol.setTargetValue (c.volume * 0.9f);
    const double dlTarget = juce::jmin (1.9, 60.0 / bpm * 0.75);
    const double dlCoef = std::exp (-1.0 / (0.05 * sr));
    revBuf.setSize (2, n, false, false, true);
    auto* rvL = revBuf.getWritePointer (0); auto* rvR = revBuf.getWritePointer (1);
    const int chN = (int) chL.size(), dlN = (int) dlL.size();
    if ((int) fxL.size() < n) { dOutL.resize ((size_t) n); dOutR.resize ((size_t) n); fxL.resize ((size_t) n); fxR.resize ((size_t) n); }
    auto readFrac = [] (const std::vector<float>& buf, int writePos, double delaySamples)
    {
        const int N = (int) buf.size();
        double rp = writePos - delaySamples; while (rp < 0) rp += N;
        const int i0 = (int) rp; const double fr = rp - i0;
        return (float) (buf[(size_t) (i0 % N)] * (1 - fr) + buf[(size_t) ((i0 + 1) % N)] * fr);
    };
    for (int i = 0; i < n; ++i)
    {
        const float in = L[i] + R[i];
        chL[(size_t) chPos] = in; chR[(size_t) chPos] = in;
        const double dA = (0.012 + 0.004 * std::sin (chPhaseA)) * sr, dB = (0.018 + 0.004 * std::sin (chPhaseB)) * sr;
        chPhaseA += twoPi * 0.31 / sr; chPhaseB += twoPi * 0.43 / sr;
        const float cw = sChorus.getNextValue();
        const float cl = readFrac (chL, chPos, dA) * cw, cr = readFrac (chR, chPos, dB) * cw;
        chPos = (chPos + 1) % chN;
        fxL[(size_t) i] = L[i] + cl; fxR[(size_t) i] = R[i] + cr;

        dlTime = dlTarget + (dlTime - dlTarget) * dlCoef;
        const float ds = sDelay.getNextValue();
        const float rdL = readFrac (dlL, dlPos, dlTime * sr), rdR = readFrac (dlR, dlPos, dlTime * sr);
        const float fl = dlpL.processSample (rdL), fr = dlpR.processSample (rdR);
        dlL[(size_t) dlPos] = fxL[(size_t) i] * ds + fl * 0.4f; dlR[(size_t) dlPos] = fxR[(size_t) i] * ds + fr * 0.4f;
        dlPos = (dlPos + 1) % dlN;
        const double x = 0.35 * juce::MathConstants<double>::halfPi;
        dOutL[(size_t) i] = (float) (fl * std::cos (x)); dOutR[(size_t) i] = (float) (fr + fl * std::sin (x));
        const float sp = sSpace.getNextValue();
        rvL[i] = rhpL.processSample ((fxL[(size_t) i] + fl) * sp);
        rvR[i] = rhpR.processSample ((fxR[(size_t) i] + fr) * sp);
    }
    if (revD == 1)
    {
        juce::dsp::AudioBlock<float> blk (revBuf);
        juce::dsp::ProcessContextReplacing<float> ctx (blk);
        conv.process (ctx);
    }
    else
    {
        int m = 0;
        auto* sL = revSmall.getWritePointer (0); auto* sR = revSmall.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            decL += preL.processSample (rvL[i]); decR += preR.processSample (rvR[i]);
            if (++decCount == revD) { sL[m] = decL / (float) revD; sR[m] = decR / (float) revD; ++m; decCount = 0; decL = decR = 0; }
        }
        if (m > 0)
        {
            juce::dsp::AudioBlock<float> blk (revSmall); auto sub = blk.getSubBlock (0, (size_t) m);
            juce::dsp::ProcessContextReplacing<float> ctx (sub);
            conv.process (ctx);
            const int N = (int) revFifoL.size();
            for (int k = 0; k < m; ++k) { revFifoL[(size_t) fifoW] = sL[k]; revFifoR[(size_t) fifoW] = sR[k]; fifoW = (fifoW + 1) % N; }
        }
        const int N = (int) revFifoL.size();
        for (int i = 0; i < n; ++i)
        {
            if (++upCount >= revD) { upCount = 0; if (fifoR != fifoW) { holdL = revFifoL[(size_t) fifoR]; holdR = revFifoR[(size_t) fifoR]; fifoR = (fifoR + 1) % N; } }
            rvL[i] = postL.processSample (holdL); rvR[i] = postR.processSample (holdR);
        }
    }
    const double atk = std::exp (-1.0 / (0.02 * sr)), rel = std::exp (-1.0 / (0.3 * sr)), lvlCoef = std::exp (-1.0 / (0.03 * sr));
    const double makeup = std::pow (10.0, -0.6 * compCurve (0.0) / 20.0), limRel = std::exp (-1.0 / (0.08 * sr)), limThr = std::pow (10.0, -0.8 / 20.0);
    out.clear();
    auto* oL = out.getWritePointer (0); auto* oR = out.getNumChannels() > 1 ? out.getWritePointer (1) : nullptr;
    double sumSq = 0;
    for (int i = 0; i < n; ++i)
    {
        const float rl = rlpL.processSample (rvL[i]), rr = rlpR.processSample (rvR[i]);
        const float g = sVol.getNextValue();
        double l = (fxL[(size_t) i] + dOutL[(size_t) i] + rl) * g, r = (fxR[(size_t) i] + dOutR[(size_t) i] + rr) * g;
        compLvl = compLvl * lvlCoef + 0.5 * (l * l + r * r) * (1.0 - lvlCoef);   // smoothed RMS detector (no audio-rate ripple)
        const double xdb = 10.0 * std::log10 (compLvl + 1e-12) + 3.0, gr = compCurve (xdb) - xdb;
        compEnvDb = gr < compEnvDb ? gr + (compEnvDb - gr) * atk : gr + (compEnvDb - gr) * rel;
        const double gain = std::pow (10.0, compEnvDb / 20.0) * makeup;
        l *= gain; r *= gain;
        // transparent peak limiter (-0.8 dBFS): instant attack, 80 ms release, only acts on overs
        const double pk = juce::jmax (std::abs (l), std::abs (r));
        limEnv = juce::jmax (pk, limEnv * limRel);
        const double lg = limEnv > limThr ? limThr / limEnv : 1.0;
        l = juce::jlimit (-1.0, 1.0, l * lg); r = juce::jlimit (-1.0, 1.0, r * lg);
        oL[i] = (float) l; if (oR) oR[i] = (float) r;
        sumSq += l * l + r * r;
    }
    outputLevel.store ((float) std::sqrt (sumSq / juce::jmax (1, 2 * n)));
}
} // namespace mining
