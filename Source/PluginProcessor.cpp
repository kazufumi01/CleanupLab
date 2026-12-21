#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ScalingEditor.h"

namespace
{
juce::NormalisableRange<float> logRange (float lo, float hi)
{
    return { lo, hi,
             [] (float s, float e, float t) { return s * std::pow (e / s, t); },
             [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
             [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
}
const float kDefaultBandFreq[cl::kNumBands] = { 80.0f, 250.0f, 700.0f, 1500.0f, 3500.0f, 8000.0f };
// where the bands start when a mission switches them on (neutral at 0 dB, not giving the answer away)
const float kStartFreq[cl::kNumBands]   = { 1000.0f, 120.0f, 450.0f, 2500.0f, 6000.0f, 60.0f };
const float kHumStartFreq[cl::kNumBands] = { 40.0f, 85.0f, 140.0f, 230.0f, 330.0f, 450.0f };
}

CleanupProcessor::CleanupProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    modeA = (int) jpk::lab::ModePrefs::startMode (wrapperType == wrapperType_Standalone);
    updateLatency();
    applyMission (0, (uint32_t) juce::Random::getSystemRandom().nextInt(), -1);
    if (isMyMix()) { resetMyMixTools(); syncSuppressor(); } else prepareTools();
    startTimerHz (30);
}

CleanupProcessor::~CleanupProcessor() { stopTimer(); }

juce::AudioProcessorValueTreeState::ParameterLayout CleanupProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const StringArray slopes { "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct" };
    auto hz = AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
        { return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " k" : (v < 100.0f ? String (v, 1) : String (roundToInt (v))); });
    auto db = AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1); });
    auto qa = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, v < 10.0f ? 2 : 1); });

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::stage, 1 },   "Stage",   StringArray { "Stage 0: HPF/LPF", "Stage 1: EQ" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::monitor, 1 }, "Monitor", StringArray { "Clean", "Dirty", "Processed", "Delta" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::source, 1 },  "Source",  StringArray { "Input", "Demo", "Sample" }, 0));
    l.add (std::make_unique<AudioParameterInt>    (ParameterID { pid::demoVar, 1 }, "Demo Pattern", 0, StemSynth::kNumVariations - 1, 0));

    l.add (std::make_unique<AudioParameterBool>   (ParameterID { pid::hpfOn, 1 },    "HPF On", false));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { pid::hpfFreq, 1 },  "HPF Freq", logRange (20.0f, 1000.0f), 30.0f, hz));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::hpfSlope, 1 }, "HPF Slope", slopes, 2));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { pid::lpfOn, 1 },    "LPF On", false));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { pid::lpfFreq, 1 },  "LPF Freq", logRange (1000.0f, 20000.0f), 18000.0f, hz));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::lpfSlope, 1 }, "LPF Slope", slopes, 2));

    for (int b = 0; b < cl::kNumBands; ++b)
    {
        const String n = "Band " + String (b + 1) + " ";
        l.add (std::make_unique<AudioParameterBool>  (ParameterID { bandId (b, "On"), 1 },   n + "On", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "Freq"), 1 }, n + "Freq", logRange (20.0f, 20000.0f), kDefaultBandFreq[b], hz));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "Gain"), 1 }, n + "Gain", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, db));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "Q"), 1 },    n + "Q", logRange (0.3f, 100.0f), 1.0f, qa));
    }
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::outGain, 1 }, "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, db));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::vuRef, 1 }, "VU Reference", StringArray { "0VU = -18 dBFS", "0VU = -14 dBFS", "0VU = -20 dBFS" }, 0));
    auto ms = AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return (v < 10.0f ? String (v, 1) : String (roundToInt (v))); });
    auto ra = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + ":1"; });
    for (int k = 0; k < (cl::kDynamicEdition ? cl::kNumDyn : 0); ++k)
    {
        const String n = "Dyn " + String (k + 1) + " ";
        l.add (std::make_unique<AudioParameterBool>   (ParameterID { dynId (k, "On"), 1 },    n + "On", false));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { dynId (k, "Type"), 1 },  n + "Type", StringArray { "Bell", "High Shelf" }, 0));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { dynId (k, "Freq"), 1 },  n + "Freq", logRange (20.0f, 20000.0f), k == 0 ? 3000.0f : 7000.0f, hz));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { dynId (k, "Q"), 1 },     n + "Q", logRange (0.3f, 20.0f), 2.0f, qa));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { dynId (k, "Thr"), 1 },   n + "Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -20.0f, db));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { dynId (k, "Ratio"), 1 }, n + "Ratio", logRange (1.0f, 20.0f), 4.0f, ra));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { dynId (k, "Range"), 1 }, n + "Range", NormalisableRange<float> (0.0f, 24.0f, 0.1f), 12.0f, db));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { dynId (k, "Atk"), 1 },   n + "Attack", logRange (0.1f, 100.0f), 5.0f, ms));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { dynId (k, "Rel"), 1 },   n + "Release", logRange (5.0f, 1000.0f), 80.0f, ms));
    }
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::matchLvl, 1 }, "Level Match", false));
    if (cl::kDynamicEdition)
    {
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "gOn", 1 },    "Gate On", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gThr", 1 },   "Gate Threshold", NormalisableRange<float> (-80.0f, 0.0f, 0.1f), -60.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gRange", 1 }, "Gate Range", NormalisableRange<float> (0.0f, 80.0f, 0.1f), 40.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gRatio", 1 }, "Gate Ratio", logRange (1.0f, 20.0f), 20.0f, ra));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gAtk", 1 },   "Gate Attack", logRange (0.05f, 50.0f), 1.0f, ms));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gHold", 1 },  "Gate Hold", NormalisableRange<float> (0.0f, 200.0f, 0.1f), 20.0f, ms));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gRel", 1 },   "Gate Release", logRange (5.0f, 1000.0f), 100.0f, ms));
    }
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::inTrim, 1 }, "Input Trim", NormalisableRange<float> (-30.0f, 30.0f, 0.1f), 0.0f, db));
    if (cl::kDynamicEdition)
    {
        // resonance suppressor: same parameters and ranges as the web reso-lab
        auto pc = AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String ((int) std::round (v)); });
        l.add (std::make_unique<AudioParameterBool>  (ParameterID { "rOn", 1 },    "Suppressor On", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "rDepth", 1 }, "Suppressor Depth", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 60.0f, pc));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "rThr", 1 },   "Suppressor Selectivity", NormalisableRange<float> (0.0f, 12.0f, 0.1f), 3.0f, db));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "rRange", 1 }, "Suppressor Max GR", NormalisableRange<float> (1.0f, 24.0f, 0.1f), 9.0f, db));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "rLo", 1 },    "Suppressor Low", logRange (40.0f, 16000.0f), 150.0f, hz));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "rHi", 1 },    "Suppressor High", logRange (200.0f, 20000.0f), 18000.0f, hz));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "rAtk", 1 },   "Suppressor Attack", logRange (0.5f, 50.0f), 3.0f, ms));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "rRel", 1 },   "Suppressor Release", logRange (10.0f, 500.0f), 80.0f, ms));
    }
    return l;
}

bool CleanupProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void CleanupProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    dirt.prepare (sr);
    chain.prepare (sr); chainNoise.prepare (sr); chainClean.prepare (sr);
    demo.prepare (sr);
    calibrateDemoLevels();
    analyzer.setSampleRate (sr);
    meters.prepare (sr);
    dynMeasure.prepare (sr);
    gateMeasure.prepare (sr);
    levelMatch.prepare (sr);
    reso.prepare (sr);
    resoMeasure.prepare (sr);
    resoMeasure.setBand (800.0f, 8000.0f);
    for (auto& d : refDelay) d.prepare (cl::kDynamicEdition ? jpk::ResonanceSuppressor::latencySamples() : 0);
    updateLatency();
    if (uiState.hasProperty ("sampleFile")) loadSampleLater = true;
    activity.assign ((size_t) samplesPerBlock, 0.0f);
    for (auto* b : { &cleanBuf, &dirtyBuf, &noiseBuf, &noiseOutBuf, &cleanOutBuf })
        b->setSize (2, samplesPerBlock, false, true, true);
    for (auto& m : mono) m.assign ((size_t) samplesPerBlock, 0.0f);
    outSmooth.reset (sr, 0.03);
    outSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::outGain)->load()));
    dirtPending = true;
    analyzerResetPending = true;
}

cl::ChainParams CleanupProcessor::readChainParams() const
{
    cl::ChainParams p;
    auto v = [this] (const juce::String& id) { auto* a = apvts.getRawParameterValue (id); return a != nullptr ? a->load() : 0.0f; };   // static edition: no dyn/gate/suppressor parameters
    p.hpfOn = v (pid::hpfOn) > 0.5f && allowHpf.load(); p.hpfFreq = v (pid::hpfFreq); p.hpfSlope = (int) v (pid::hpfSlope);
    p.lpfOn = v (pid::lpfOn) > 0.5f && allowLpf.load(); p.lpfFreq = v (pid::lpfFreq); p.lpfSlope = (int) v (pid::lpfSlope);
    if (lockSlope.load() >= 0) p.hpfSlope = lockSlope.load();
    const int nb = allowBands.load();
    const float lq = lockQ.load();
    for (int b = 0; b < cl::kNumBands; ++b)
    {
        p.bOn[(size_t) b]   = v (bandId (b, "On")) > 0.5f && b < nb;
        p.bFreq[(size_t) b] = v (bandId (b, "Freq"));
        p.bGain[(size_t) b] = v (bandId (b, "Gain"));
        p.bQ[(size_t) b]    = lq > 0.0f ? lq : v (bandId (b, "Q"));
    }
    const int nd = allowDyn.load(), lt = lockDynType.load();
    for (int k = 0; k < cl::kNumDyn; ++k)
    {
        auto& d = p.dyn[(size_t) k];
        d.on = v (dynId (k, "On")) > 0.5f && k < nd;
        d.type = lt >= 0 ? lt : (int) v (dynId (k, "Type"));
        d.freq = v (dynId (k, "Freq")); d.q = v (dynId (k, "Q")); d.thrDb = v (dynId (k, "Thr"));
        d.ratio = v (dynId (k, "Ratio")); d.rangeDb = v (dynId (k, "Range")); d.atkMs = v (dynId (k, "Atk")); d.relMs = v (dynId (k, "Rel"));
    }
    auto& g = p.gate;
    g.on = v ("gOn") > 0.5f && allowGate.load();
    g.thrDb = v ("gThr"); g.rangeDb = v ("gRange"); g.ratio = v ("gRatio"); g.atkMs = v ("gAtk"); g.holdMs = v ("gHold"); g.relMs = v ("gRel");
    auto& rs = p.reso;
    rs.on = v ("rOn") > 0.5f && allowReso.load();
    rs.depth = v ("rDepth"); rs.thrDb = v ("rThr"); rs.rangeDb = v ("rRange"); rs.loHz = v ("rLo"); rs.hiHz = v ("rHi"); rs.atkMs = v ("rAtk"); rs.relMs = v ("rRel");
    return p;
}

void CleanupProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nCh = std::min (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n > cleanBuf.getNumSamples() || n > (int) mono[0].size() || n > (int) activity.size()) return; // host broke the contract; pass through

    if (dirtPending.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (dirtLock);
        if (lock.isLocked()) { dirt.apply (pendingDirt); dirtPending = false; analyzerResetPending = true; }
    }

    {   // host transport (AUTO): the rising edge asks the message thread to switch to TRACK
        bool hp = false;
        if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) hp = pos->getIsPlaying();
        hostPlaying = hp;
        if (hp && ! hostWasPlaying.load() && autoSrc.load()) autoSwitchPending = true;
        hostWasPlaying = hp;
    }

    const bool mm = isMyMix();
    const bool resoActive = cl::kDynamicEdition && (! mm || resoOnA.load());

    // 1) Source → clean x   (My Mix: always the DAW input)
    const int src = mm ? 0 : (int) apvts.getRawParameterValue (pid::source)->load();
    const bool useDemo = src == 1;
    const bool play = playing.load();
    if (restartSource.exchange (false)) { demo.resetPosition(); samples.restart(); }
    if (src == 2) { if (play) samples.render (buffer, nCh, n); else buffer.clear(); if (lastDemoVar != -2) { lastDemoVar = -2; analyzerResetPending = true; } }
    if (src == 0 && ! mm)
    {
        // input level: optional calibration (≈3 s of gated RMS, before the trim), then the trim
        if (calibRequested.exchange (false)) { calibRunning = true; calibSum = 0.0; calibBlocks = 0; calibSamples = 0; calibBlockPos = 0; calibBlockE = 0.0; }
        if (calibRunning.load())
        {
            const int blk = (int) (sr * 0.05);
            for (int i = 0; i < n; ++i)
            {
                double e = 0.0;
                for (int c = 0; c < nCh; ++c) { const double v = buffer.getSample (c, i); e += v * v; }
                calibBlockE += e / nCh;
                if (++calibBlockPos >= blk)
                {
                    const double ms = calibBlockE / blk;
                    if (ms > 1.0e-7) { calibSum += ms; ++calibBlocks; }
                    calibBlockPos = 0; calibBlockE = 0.0;
                }
            }
            calibSamples += n;
            if (calibSamples > (int) (sr * 3.0))
            {
                calibRunning = false;
                calibResultDb = calibBlocks > 0 ? (float) (10.0 * std::log10 (calibSum / (double) calibBlocks)) : -200.0f;
                calibDone = true;
            }
        }
        buffer.applyGain (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::inTrim)->load()));
    }
    const int dv = (int) apvts.getRawParameterValue (pid::demoVar)->load();
    if (useDemo)
    {
        if (dv != lastDemoVar) { demo.setVariation (dv); demo.resetPosition(); lastDemoVar = dv; analyzerResetPending = true; }
        float L[4], R[4];
        const int st = demoStem.load();
        const float dg = play ? demoGain[(size_t) juce::jlimit (0, StemSynth::kNumVariations - 1, dv)][(size_t) (st + 1)] : 0.0f;
        for (int i = 0; i < n; ++i)
        {
            demo.getSampleFrame (i, L, R);
            const float l = dg * (st >= 0 ? L[st] : 0.7f * (L[0] + L[1] + L[2] + L[3]));
            const float r = dg * (st >= 0 ? R[st] : 0.7f * (R[0] + R[1] + R[2] + R[3]));
            if (nCh == 1) buffer.setSample (0, i, 0.5f * (l + r));
            else { buffer.setSample (0, i, l); buffer.setSample (1, i, r); }
        }
        if (play) demo.advance (n);
    }
    else if (src == 0 && lastDemoVar != -1) { lastDemoVar = -1; analyzerResetPending = true; }

    for (int c = 0; c < nCh; ++c) cleanBuf.copyFrom (c, 0, buffer, c, 0, n);

    // 2) Dirt → d (noise/hum part also kept separately)
    noiseBuf.clear();
    if (mm) std::fill (activity.begin(), activity.begin() + n, 0.0f);   // My Mix: no hidden problem
    else    dirt.process (buffer, &noiseBuf, activity.data());
    for (int c = 0; c < nCh; ++c) dirtyBuf.copyFrom (c, 0, buffer, c, 0, n);

    // 3) User chain → y, plus the same chain on the noise alone and on the clean programme alone (measurement)
    const auto params = readChainParams();
    chain.process (buffer, params);
    for (int c = 0; c < nCh; ++c) { noiseOutBuf.copyFrom (c, 0, noiseBuf, c, 0, n); cleanOutBuf.copyFrom (c, 0, cleanBuf, c, 0, n); }
    if (! mm)
    {
        juce::AudioBuffer<float> nv (noiseOutBuf.getArrayOfWritePointers(), nCh, n), cv (cleanOutBuf.getArrayOfWritePointers(), nCh, n);
        chainNoise.process (nv, params);
        chainClean.process (cv, params);
    }

    // 3b) Dynamic edition: resonance suppressor (constant latency N, also when off) and the reference signals delayed to match
    if (resoActive)
    {
        reso.process (buffer, nCh, n, params.reso);
        juce::AudioBuffer<float>* refs[5] { &cleanBuf, &dirtyBuf, &noiseBuf, &noiseOutBuf, &cleanOutBuf };
        for (int s = 0; s < (mm ? 4 : 5); ++s)
            for (int c = 0; c < 2; ++c)
            {
                if (c >= nCh) { refs[s]->clear (c, 0, n); continue; }
                refDelay[(size_t) (s * 2 + c)].process (refs[s]->getWritePointer (c), n);
            }
        refDelay[10].process (activity.data(), n);
    }
    if (mm)
    {
        // nothing switched on (and no latency): the output is the input, bit for bit
        const auto& pp = params;
        bool neutral = ! resoActive && ! pp.hpfOn && ! pp.lpfOn && ! pp.gate.on && ! pp.reso.on
                       && apvts.getRawParameterValue (pid::outGain)->load() == 0.0f;
        for (int b = 0; b < cl::kNumBands; ++b) neutral = neutral && ! pp.bOn[(size_t) b];
        for (int k = 0; k < cl::kNumDyn; ++k) neutral = neutral && ! pp.dyn[(size_t) k].on;
        if (neutral) for (int c = 0; c < nCh; ++c) buffer.copyFrom (c, 0, cleanBuf, c, 0, n);
        for (int c = 0; c < nCh; ++c) cleanOutBuf.copyFrom (c, 0, buffer, c, 0, n);   // programme through the chain = the output
        noiseOutBuf.clear();
    }

    // 4) Analysis (pre output gain)
    const juce::AudioBuffer<float>* srcs[cl::kNumSig] { &cleanBuf, &dirtyBuf, &buffer, &noiseBuf, &noiseOutBuf, &cleanOutBuf };
    const float k = 1.0f / (float) nCh;
    for (int s = 0; s < cl::kNumSig; ++s)
        for (int i = 0; i < n; ++i)
        {
            float acc = 0.0f;
            for (int c = 0; c < nCh; ++c) acc += srcs[s]->getSample (c, i);
            mono[(size_t) s][(size_t) i] = acc * k;
        }
    const float* ptrs[cl::kNumSig];
    for (int s = 0; s < cl::kNumSig; ++s) ptrs[s] = mono[(size_t) s].data();
    analyzer.push (ptrs, n);
    dynMeasure.process (mono[cl::kClean].data(), mono[cl::kProc].data(), activity.data(), n);
    gateMeasure.process (mono[cl::kClean].data(), mono[cl::kDirty].data(), mono[cl::kProc].data(), n);
    if (cl::kDynamicEdition) resoMeasure.process (mono[cl::kClean].data(), mono[cl::kDirty].data(), mono[cl::kProc].data(), n);
    {
        const juce::AudioBuffer<float>* mb[3] { &cleanBuf, &dirtyBuf, &buffer };
        meters.process (mb, nCh, n, vuRefDb());
    }

    // 5) Monitor (level-matched A/B: Processed is brought to the loudness of Dirty)
    int mon = (int) apvts.getRawParameterValue (pid::monitor)->load();
    if (mm)
    {
        // My Mix: the output is never level-matched; "hold to hear the input" brings the input to the processed loudness
        mon = mon == 3 ? 3 : 2;
        levelMatch.measure (buffer, dirtyBuf, nCh, n);
        levelMatch.apply (dirtyBuf, nCh, n, compareHeld.load());
        if (compareHeld.load()) mon = 1;
    }
    else
    {
        levelMatch.measure (dirtyBuf, buffer, nCh, n);
        levelMatch.apply (buffer, nCh, n, mon == 2 && apvts.getRawParameterValue (pid::matchLvl)->load() > 0.5f);
    }
    if (mon == 0)      for (int c = 0; c < nCh; ++c) buffer.copyFrom (c, 0, cleanBuf, c, 0, n);
    else if (mon == 1) for (int c = 0; c < nCh; ++c) buffer.copyFrom (c, 0, dirtyBuf, c, 0, n);
    else if (mon == 3)
        for (int c = 0; c < nCh; ++c)
        {
            float* o = buffer.getWritePointer (c);
            const float* d = dirtyBuf.getReadPointer (c);
            for (int i = 0; i < n; ++i) o[i] = d[i] - o[i];
        }

    outSmooth.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::outGain)->load()));
    if (mm || mon >= 2) outSmooth.applyGain (buffer, n); // Clean/Dirty are references: no output gain
    else outSmooth.skip (n);
}

//==============================================================================
void CleanupProcessor::calibrateDemoLevels()
{
    // measure every variation (mix and each stem) once and store the gain that puts it at −18 dBFS RMS (≈ 0 VU)
    const int blk = (int) (sr * 0.05), len = (int) (sr * 8.0);
    float L[4], R[4];
    for (int v = 0; v < StemSynth::kNumVariations; ++v)
    {
        demo.setVariation (v); demo.resetPosition();
        std::array<double, 5> sum {}; std::array<long long, 5> cnt {}; std::array<double, 5> be {};
        for (int i = 0; i < len; ++i)
        {
            demo.getSampleFrame (i, L, R);
            const float mixL = 0.7f * (L[0] + L[1] + L[2] + L[3]), mixR = 0.7f * (R[0] + R[1] + R[2] + R[3]);
            be[0] += 0.5 * ((double) mixL * mixL + (double) mixR * mixR);
            for (int s = 0; s < 4; ++s) be[(size_t) s + 1] += 0.5 * ((double) L[s] * L[s] + (double) R[s] * R[s]);
            if ((i + 1) % blk == 0)
                for (size_t k = 0; k < 5; ++k)
                {
                    const double ms = be[k] / blk;
                    if (ms > 1.0e-7) { sum[k] += ms; ++cnt[k]; }
                    be[k] = 0.0;
                }
        }
        for (size_t k = 0; k < 5; ++k)
        {
            const double rmsDb = cnt[k] > 0 ? 10.0 * std::log10 (sum[k] / (double) cnt[k]) : kRefRmsDb;
            demoGain[(size_t) v][k] = juce::Decibels::decibelsToGain ((float) juce::jlimit (-30.0, 30.0, kRefRmsDb - rmsDb + (double) kDemoTrimDb[k]));
        }
    }
    demo.setVariation (juce::jmax (0, lastDemoVar)); demo.resetPosition();
}

void CleanupProcessor::timerCallback()
{
    syncSuppressor();
    if (autoSwitchPending.exchange (false) && ! isMyMix())
    {
        playing = false;
        if (auto* p = apvts.getParameter (pid::source)) p->setValueNotifyingHost (0.0f);   // TRACK = the DAW input
    }
    if (calibDone.exchange (false))
    {
        const float measured = calibResultDb.load();
        if (measured > -100.0f)
        {
            const float cur = apvts.getRawParameterValue (pid::inTrim)->load();
            juce::ignoreUnused (cur);   // measured before the trim → the new trim is absolute
            setParam (pid::inTrim, juce::jlimit (-30.0f, 30.0f, kRefRmsDb - measured));
            analyzerResetPending = true;
        }
    }
    if (loadSampleLater.exchange (false))
    {
        const juce::File f (uiState.getProperty ("sampleFile").toString());
        if (f.existsAsFile()) samples.load (f, sr, nullptr, kRefRmsDb);
    }
    pollAnalysis();
}

static juce::String passedKey() { return cl::kDynamicEdition ? "DynamicCleanupLab.passed" : "CleanupLab.passed"; }

bool CleanupProcessor::isPassed (int idx) const
{
    const juce::String code (cl::missionAt (idx).code);
    const auto local = juce::StringArray::fromTokens (uiState.getProperty ("passed").toString(), ",", "");
    if (local.contains (code)) return true;
    return juce::StringArray::fromTokens (ZoomPrefs::file().getValue (passedKey()), ",", "").contains (code);
}

void CleanupProcessor::markPassed (int idx)
{
    const juce::String code (cl::missionAt (idx).code);
    auto local = juce::StringArray::fromTokens (uiState.getProperty ("passed").toString(), ",", "");
    local.addIfNotAlreadyThere (code);
    uiState.setProperty ("passed", local.joinIntoString (","), nullptr);
    auto global = juce::StringArray::fromTokens (ZoomPrefs::file().getValue (passedKey()), ",", "");
    global.addIfNotAlreadyThere (code);
    ZoomPrefs::file().setValue (passedKey(), global.joinIntoString (","));
    ZoomPrefs::file().saveIfNeeded();
}

bool CleanupProcessor::loadSample (const juce::File& f)
{
    if (! samples.load (f, sr, nullptr, kRefRmsDb)) return false;
    uiState.setProperty ("sampleFile", f.getFullPathName(), nullptr);
    analyzerResetPending = true;
    return true;
}

void CleanupProcessor::pollAnalysis()
{
    if (analyzerResetPending.exchange (false)) { analyzer.reset(); meters.requestIntegratedReset(); dynMeasure.requestReset(); gateMeasure.requestReset(); resoMeasure.requestReset(); }
    analyzer.pull();
    const auto& m = mission();
    const auto lim = limits();
    for (int k = 0; k < cl::kNumDyn; ++k) grRecent[(size_t) k] = std::max (chain.gainReduction (k), grRecent[(size_t) k] * 0.97f);
    {
        const float g = chain.gateReduction();
        gateRecentMax = std::max (g, gateRecentMax * 0.97f);
        gateRecentMin = std::min (g, gateRecentMin + 0.5f);   // rises back slowly when the gate never fully opens
    }
    resoRecent = std::max (reso.maxGr(), resoRecent * 0.97f);
    MissionResult r;
    r.match = analyzer.computeScore (challenge);
    r.noise = isMyMix() ? analyzer.computeProgramme() : analyzer.computeNoise();
    r.analysedSeconds = (float) analyzer.gatedTime();
    r.dyn = dynMeasure.read();
    r.gate = gateMeasure.read();
    r.reso = resoMeasure.read();
    if (m.goal == cl::Goal::ResoMatch)
    {
        const auto& q = r.reso;
        r.valid = q.valid;
        // same shape as ReduceNoise: untouched = 0, the limit reached = 100, over-cut beyond its limit costs points
        r.score = 100.0f * juce::jlimit (0.0f, 1.0f, (100.0f - q.remainPct) / std::max (1.0f, 100.0f - lim.target))
                  * std::exp (-std::max (0.0f, q.overcutDb - lim.maxDamage) / 0.6f);
        r.pass = r.valid && q.remainPct <= lim.target && q.overcutDb <= lim.maxDamage;
    }
    else if (m.goal == cl::Goal::GateMatch)
    {
        const auto& g = r.gate;
        r.valid = g.valid;
        r.score = 100.0f * std::min (1.0f, std::max (0.0f, g.gapReductionDb) / lim.target)
                  * std::exp (-std::max (0.0f, g.hitRms - lim.maxDamage) / 2.0f)
                  * std::exp (-std::max (0.0f, g.tailRms - lim.passScore) / 3.0f);
        r.pass = r.valid && g.gapReductionDb >= lim.target && g.hitRms <= lim.maxDamage && g.tailRms <= lim.passScore;
    }
    else if (m.goal == cl::Goal::DynMatch)
    {
        r.valid = r.dyn.valid && r.match.valid;
        r.score = 100.0f * std::exp (-std::max (0.0f, r.dyn.loudRms - 1.0f) / 3.0f) * std::exp (-std::max (0.0f, r.dyn.quietRms - 0.5f) / 1.5f);
        r.pass = r.valid && r.dyn.loudRms <= lim.target && r.dyn.quietRms <= lim.maxDamage;
    }
    else if (m.goal == cl::Goal::ReduceNoise)
    {
        r.valid = r.noise.valid;
        const float red = std::max (0.0f, r.noise.reductionDb);
        r.score = 100.0f * (lim.target > 0.0f ? std::min (1.0f, red / lim.target) : 1.0f)
                  * std::exp (-std::max (0.0f, r.noise.damageDb - lim.maxDamage) / 2.0f)
                  * std::exp (-std::max (0.0f, r.noise.boostDb - 1.0f) / 3.0f);
        r.pass = r.valid && red >= lim.target && r.noise.damageDb <= lim.maxDamage && r.noise.boostDb <= 1.0f;
    }
    else
    {
        r.valid = r.match.valid;
        r.score = r.match.score;
        r.pass = r.valid && r.score >= lim.passScore;
    }
    if (cl::isMulti (m.method))
        r.pass = slots[0].saved && slots[1].saved && slots[2].saved;
    if (m.method == cl::MethodQ::Restraint)   // the decision is part of the answer
        r.pass = r.pass && methodChoice == correctMethod();
    if (r.valid && ! r.pass) r.score = std::min (r.score, 89.0f);   // never show a full score next to "not yet"
    if (r.pass && ! isMyMix() && isLiveScore() && ! isPassed (missionIdx)) markPassed (missionIdx);   // Judge mode: marked when judged (editor)
    result = r;
}

//==============================================================================
void CleanupProcessor::setParam (const juce::String& id, float plain)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
}

void CleanupProcessor::publishTools()
{
    const auto t = getTools();
    allowHpf = t.hpf; allowLpf = t.lpf; allowBands = t.nBands; allowDyn = t.nDyn; lockDynType = t.lockedDynType; allowGate = t.gate; allowReso = t.reso;
    const auto& it = challenge.items[0];
    demoStem = (! isMyMix() && it.type == cl::DirtType::Bleed) ? it.category : -1;
    allowReso = t.reso && (! isMyMix() || resoOnA.load());
    lockSlope = t.lockedSlope; lockQ = t.lockedQ;
}

void CleanupProcessor::applyMission (int idx, uint32_t seed, int choice)
{
    missionIdx = juce::jlimit (0, (int) cl::missions().size() - 1, idx);
    methodChoice = choice;
    challenge = cl::makeMissionDirt (missionIdx, seed);
    {
        const juce::SpinLock::ScopedLockType lock (dirtLock);
        pendingDirt = challenge;
    }
    dirtPending = true;
    revealed = false;
    clearJudgement();
    for (auto& s : slots) s = {};
    analyzer.reset();
    meters.requestIntegratedReset();
    for (const auto& it : challenge.items) if (it.type == cl::DirtType::DynPeak) dynMeasure.setBand (it.freq, it.q);
    dynMeasure.requestReset();
    gateMeasure.requestReset();
    resoMeasure.requestReset();
    publishTools();
}

void CleanupProcessor::prepareTools()
{
    const auto t = getTools();
    const bool hum = challenge.items[0].type == cl::DirtType::Hum;
    setParam (pid::hpfOn, t.hpf ? 1.0f : 0.0f); setParam (pid::hpfFreq, 20.0f);
    setParam (pid::hpfSlope, (float) (t.lockedSlope >= 0 ? t.lockedSlope : 2));
    setParam (pid::lpfOn, t.lpf ? 1.0f : 0.0f); setParam (pid::lpfFreq, 20000.0f); setParam (pid::lpfSlope, 2.0f);
    for (int b = 0; b < cl::kNumBands; ++b)
    {
        const bool on = b < t.nBands;
        setParam (bandId (b, "On"), on ? 1.0f : 0.0f);
        setParam (bandId (b, "Freq"), on ? (hum ? kHumStartFreq[b] : kStartFreq[b]) : kDefaultBandFreq[b]);
        setParam (bandId (b, "Gain"), 0.0f);
        setParam (bandId (b, "Q"), t.lockedQ > 0.0f ? t.lockedQ : (hum ? 10.0f : 1.0f));
    }
    for (int k = 0; k < cl::kNumDyn; ++k)
    {
        const bool on = k < t.nDyn;
        const int type = t.lockedDynType >= 0 ? t.lockedDynType : 0;
        setParam (dynId (k, "On"), on ? 1.0f : 0.0f);
        setParam (dynId (k, "Type"), (float) type);
        setParam (dynId (k, "Freq"), type == 1 ? 4000.0f : 1000.0f);
        setParam (dynId (k, "Q"), 2.0f);
        setParam (dynId (k, "Thr"), 0.0f);     // start with no reduction: the user lowers the threshold
        setParam (dynId (k, "Ratio"), 4.0f);
        setParam (dynId (k, "Range"), 12.0f);
        setParam (dynId (k, "Atk"), 5.0f);
        setParam (dynId (k, "Rel"), 80.0f);
    }
    // gate starts open (threshold at the bottom) so the user closes it from there
    setParam ("gOn", t.gate ? 1.0f : 0.0f); setParam ("gThr", -80.0f); setParam ("gRange", 40.0f); setParam ("gRatio", 20.0f);
    setParam ("gAtk", 1.0f); setParam ("gHold", 20.0f); setParam ("gRel", 100.0f);
    // suppressor starts switched on with Depth 0 (nothing cut): the user raises it
    setParam ("rOn", t.reso ? 1.0f : 0.0f); setParam ("rDepth", 0.0f); setParam ("rThr", 3.0f); setParam ("rRange", 9.0f);
    setParam ("rLo", 150.0f); setParam ("rHi", 18000.0f); setParam ("rAtk", 3.0f); setParam ("rRel", 80.0f);
    resoMeasure.requestReset();
    dynMeasure.requestReset();
    gateMeasure.requestReset();
    analyzer.reset();
}

void CleanupProcessor::setMission (int idx)
{
    applyMission (idx, (uint32_t) juce::Random::getSystemRandom().nextInt(), -1);
    // MultiAnswer missions start on answer A straight away
    if (cl::isMulti (mission().method)) { methodChoice = 0; publishTools(); }
    prepareTools();
}

void CleanupProcessor::chooseMethod (int choice)
{
    methodChoice = juce::jlimit (0, 2, choice);
    publishTools();
    if (cl::isMulti (mission().method) && slots[(size_t) methodChoice].saved)
    {
        // recall the saved answer so it can be listened to again
        const auto& p = slots[(size_t) methodChoice].params;
        setParam (pid::hpfOn, p.hpfOn ? 1.0f : 0.0f); setParam (pid::hpfFreq, p.hpfFreq); setParam (pid::hpfSlope, (float) p.hpfSlope);
        for (int b = 0; b < cl::kNumBands; ++b)
        {
            setParam (bandId (b, "On"), p.bOn[(size_t) b] ? 1.0f : 0.0f); setParam (bandId (b, "Freq"), p.bFreq[(size_t) b]);
            setParam (bandId (b, "Gain"), p.bGain[(size_t) b]);          setParam (bandId (b, "Q"), p.bQ[(size_t) b]);
        }
        for (int k = 0; k < cl::kNumDyn; ++k)
        {
            const auto& d = p.dyn[(size_t) k];
            setParam (dynId (k, "On"), d.on ? 1.0f : 0.0f); setParam (dynId (k, "Type"), (float) d.type);
            setParam (dynId (k, "Freq"), d.freq); setParam (dynId (k, "Q"), d.q); setParam (dynId (k, "Thr"), d.thrDb);
            setParam (dynId (k, "Ratio"), d.ratio); setParam (dynId (k, "Range"), d.rangeDb); setParam (dynId (k, "Atk"), d.atkMs); setParam (dynId (k, "Rel"), d.relMs);
        }
        const auto& q = p.reso;
        setParam ("rOn", q.on ? 1.0f : 0.0f); setParam ("rDepth", q.depth); setParam ("rThr", q.thrDb); setParam ("rRange", q.rangeDb);
        setParam ("rLo", q.loHz); setParam ("rHi", q.hiHz); setParam ("rAtk", q.atkMs); setParam ("rRel", q.relMs);
        resoMeasure.requestReset();
        dynMeasure.requestReset();
        analyzer.reset();
        return;
    }
    prepareTools();
}

void CleanupProcessor::saveSlot()
{
    if (! cl::isMulti (mission().method) || methodChoice < 0) return;
    auto& s = slots[(size_t) methodChoice];
    s.saved = true;
    s.params = readChainParams();
    s.noise = result.noise;
    s.dyn = result.dyn;
    s.reso = result.reso;
}

//==============================================================================
void CleanupProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    juce::ValueTree root ("CleanupLab");
    root.appendChild (state, nullptr);
    uiState.setProperty ("mode", modeA.load(), nullptr);
    if (cl::kDynamicEdition && isMyMix()) uiState.setProperty ("useReso", apvts.getRawParameterValue ("rOn")->load() > 0.5f, nullptr);
    root.appendChild (uiState.createCopy(), nullptr);
    juce::ValueTree ch ("Challenge");
    ch.setProperty ("mission", missionIdx, nullptr);
    ch.setProperty ("seed", (juce::int64) challenge.seed, nullptr);
    ch.setProperty ("choice", methodChoice, nullptr);
    root.appendChild (ch, nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary (*xml, dest);
}

void CleanupProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType ("CleanupLab")) return;
    auto params = root.getChildWithName (apvts.state.getType());
    if (params.isValid()) apvts.replaceState (params);
    auto ui = root.getChildWithName ("UI");
    if (ui.isValid()) uiState.copyPropertiesFrom (ui, nullptr);
    if (uiState.hasProperty ("sampleFile")) loadSampleLater = true;
    autoSrc = (bool) uiState.getProperty ("autoSrc", true);
    auto ch = root.getChildWithName ("Challenge");
    if (ch.isValid() && ch.hasProperty ("mission"))   // problems are deterministic from (mission, seed)
        applyMission ((int) ch.getProperty ("mission", 0), (uint32_t) (juce::int64) ch.getProperty ("seed", 0), (int) ch.getProperty ("choice", -1));

    // My Mix is the start mode in a DAW (also for a reopened session); Standalone starts in Lessons
    const auto savedMode = (jpk::lab::Mode) (int) uiState.getProperty ("mode", 0);
    const auto start = jpk::lab::ModePrefs::startMode (wrapperType == wrapperType_Standalone);
    const bool usedReso = (bool) uiState.getProperty ("useReso", false);
    modeA = (int) start;
    if (start == jpk::lab::Mode::MyMix)
    {
        if (savedMode == jpk::lab::Mode::Lessons && ! jpk::lab::MyMixSnapshot::restore (apvts, uiState)) resetMyMixTools();
        // sessions saved before 0.2.16 had a separate "use suppressor" switch: ON alone did nothing, so keep it silent
        if (! usedReso) setParam ("rOn", 0.0f);
        setParam (pid::monitor, 2.0f);
    }
    else if (savedMode == jpk::lab::Mode::MyMix)
    {
        jpk::lab::MyMixSnapshot::save (apvts, uiState, myMixIds());   // your mix is kept while the lessons borrow the tools
        prepareTools();
    }
    uiState.setProperty ("mode", (int) start, nullptr);
    resoOnA = start == jpk::lab::Mode::MyMix && cl::kDynamicEdition ? apvts.getRawParameterValue ("rOn")->load() > 0.5f : usedReso;   // static: no "rOn"
    publishTools();
    updateLatency();
}

juce::StringArray CleanupProcessor::myMixIds()
{
    juce::StringArray a { pid::hpfOn, pid::hpfFreq, pid::hpfSlope, pid::lpfOn, pid::lpfFreq, pid::lpfSlope, pid::outGain,
                          "gOn", "gThr", "gRange", "gRatio", "gAtk", "gHold", "gRel",
                          "rOn", "rDepth", "rThr", "rRange", "rLo", "rHi", "rAtk", "rRel" };
    for (int b = 0; b < cl::kNumBands; ++b) for (auto* w : { "On", "Freq", "Gain", "Q" }) a.add (bandId (b, w));
    for (int k = 0; k < cl::kNumDyn; ++k) for (auto* w : { "On", "Type", "Freq", "Q", "Thr", "Ratio", "Range", "Atk", "Rel" }) a.add (dynId (k, w));
    return a;
}

void CleanupProcessor::updateLatency()
{
    if (cl::kDynamicEdition) setLatencySamples ((isMyMix() && ! resoOnA.load()) ? 0 : jpk::ResonanceSuppressor::latencySamples());
}

void CleanupProcessor::setUseSuppressor (bool b)
{
    setParam ("rOn", b ? 1.0f : 0.0f);
    syncSuppressor();
}

void CleanupProcessor::syncSuppressor()
{
    if (! cl::kDynamicEdition || ! isMyMix()) return;
    const bool b = apvts.getRawParameterValue ("rOn")->load() > 0.5f;
    if (b == resoOnA.load()) return;
    resoOnA = b;
    uiState.setProperty ("useReso", b, nullptr);
    publishTools(); updateLatency();
    analyzerResetPending = true;
}

/** My Mix start: every tool off and neutral, except (Dynamic edition) the suppressor, which starts working at a moderate setting. */
void CleanupProcessor::resetMyMixTools()
{
    prepareTools();
    for (auto id : { pid::hpfOn, pid::lpfOn, "gOn" }) setParam (id, 0.0f);
    setParam ("rOn", 1.0f); setParam ("rDepth", 35.0f); setParam ("rThr", 3.0f); setParam ("rRange", 6.0f);   // user request; starting point only
    for (int b = 0; b < cl::kNumBands; ++b) setParam (bandId (b, "On"), 0.0f);
    for (int k = 0; k < cl::kNumDyn; ++k) setParam (dynId (k, "On"), 0.0f);
    setParam (pid::outGain, 0.0f);
}

void CleanupProcessor::setMode (jpk::lab::Mode m)
{
    if (m == getMode()) return;
    if (m == jpk::lab::Mode::Lessons)
    {
        jpk::lab::MyMixSnapshot::save (apvts, uiState, myMixIds());
        modeA = (int) m;
        compareHeld = false;
        setParam (pid::monitor, 2.0f);
        updateLatency();
        setMission (missionIdx);
    }
    else
    {
        modeA = (int) m;
        if (! jpk::lab::MyMixSnapshot::restore (apvts, uiState)) resetMyMixTools();
        setParam (pid::monitor, 2.0f);
        syncSuppressor();
        publishTools(); updateLatency();
        analyzer.reset(); analyzerResetPending = true;
    }
    uiState.setProperty ("mode", (int) m, nullptr);
}

std::vector<jpk::lab::GuideItem> CleanupProcessor::guideItems() const
{
    using jpk::lab::GuideItem; using jpk::lab::Lamp; using T = jpk::lab::Text;
    std::vector<GuideItem> g;
    const auto cp = readChainParams();
    const int role = getRole();
    auto hz = [] (float f) { return f >= 1000.0f ? juce::String (f / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; };
    {   // low cut vs. the role's usual range
        static const float lo[jpk::lab::kNumRoles] { 0, 25, 60, 200, 25, 80, 60, 20, 20 }, hi[jpk::lab::kNumRoles] { 0, 40, 100, 400, 40, 120, 120, 30, 30 };
        if (role > 0)
        {
            GuideItem it { T { "ローカット", "Low cut" }, cp.hpfOn ? hz (cp.hpfFreq) : juce::String(), Lamp::Off, {} };
            if (cp.hpfOn)
            {
                if (cp.hpfFreq > hi[role] * 1.25f)      { it.lamp = Lamp::Yellow; it.reason = T { "このパートの目安より高めです。低域の厚みが減るかも", "Higher than usual for this part: the low end may thin out" }; }
                else if (cp.hpfFreq < lo[role] * 0.8f)  { it.lamp = Lamp::Yellow; it.reason = T { "目安より低く、ほとんど効いていません", "Lower than usual: it barely does anything" }; }
                else it.lamp = Lamp::Green;
            }
            else { it.reason = T { "未使用", "Not used" }; }
            g.push_back (it);
        }
    }
    {   // programme change: cut too much / boosted
        const auto n = analyzer.computeProgramme (cp.hpfOn ? cp.hpfFreq * 1.26 : 0.0, cp.lpfOn ? cp.lpfFreq / 1.26 : 1.0e9);   // your own HPF/LPF are meant to cut
        const bool ok = n.valid;
        GuideItem cut { T { "削りすぎ", "Over-cut" }, ok ? "-" + juce::String (n.damageDb, 1) + " dB @ " + hz (n.damageFreq) : juce::String(), Lamp::Off, {} };
        if (ok)
        {
            if (n.damageDb >= 3.0f)      { cut.lamp = Lamp::Red;    cut.reason = T { "曲の主要な帯域を3 dB以上削っています", "A main band of the music is cut by 3 dB or more" }; }
            else if (n.damageDb >= 1.5f) { cut.lamp = Lamp::Yellow; cut.reason = T { "曲の主要な帯域を1.5 dB以上削っています", "A main band of the music is cut by 1.5 dB or more" }; }
            else cut.lamp = Lamp::Green;
        }
        g.push_back (cut);
        GuideItem up { T { "持ち上げ", "Boost" }, ok ? "+" + juce::String (n.boostDb, 1) + " dB" : juce::String(), Lamp::Off, {} };
        if (ok)
        {
            if (n.boostDb > 6.0f) { up.lamp = Lamp::Yellow; up.reason = T { "ある帯域を6 dB超持ち上げています。本当に必要か確認", "A band is boosted by over 6 dB: is it really needed?" }; }
            else up.lamp = Lamp::Green;
        }
        g.push_back (up);
    }
    if (cl::kDynamicEdition)
    {
        float gr = 0.0f; for (int k = 0; k < cl::kNumDyn; ++k) gr = std::max (gr, grRecent[(size_t) k]);
        GuideItem d { T { "ダイナミックEQ GR", "Dynamic EQ GR" }, cp.dyn[0].on || cp.dyn[1].on ? juce::String (gr, 1) + " dB" : juce::String(), Lamp::Off, {} };
        if (cp.dyn[0].on || cp.dyn[1].on)
        {
            if (gr > 6.0f) { d.lamp = Lamp::Yellow; d.reason = T { "最大で6 dB超削っています。しきい値かレンジを見直す", "Peaks over 6 dB of reduction: revisit threshold or range" }; }
            else d.lamp = Lamp::Green;
        }
        g.push_back (d);
        GuideItem gt { T { "ゲート", "Gate" }, cp.gate.on ? juce::String (gateRecentMax, 1) + " dB" : juce::String(), Lamp::Off, {} };
        if (cp.gate.on)
        {
            if (gateRecentMax > 20.0f) { gt.lamp = Lamp::Yellow; gt.reason = T { "20 dB超閉じています。余韻や小さい音が切れていないか聴いて", "Closes by over 20 dB: check that tails and quiet notes are not chopped" }; }
            else gt.lamp = Lamp::Green;
        }
        g.push_back (gt);
        GuideItem rs { T { "サプレッサー", "Suppressor" }, resoOnA.load() && cp.reso.on ? juce::String (resoRecent, 1) + " dB" : juce::String(), Lamp::Off, {} };
        if (resoOnA.load() && cp.reso.on)
        {
            if (resoRecent > 6.0f) { rs.lamp = Lamp::Yellow; rs.reason = T { "最大で6 dB超削っています。Depthを下げて自然さを確認", "Peaks over 6 dB of reduction: lower Depth and check it still sounds natural" }; }
            else rs.lamp = Lamp::Green;
        }
        g.push_back (rs);
    }
    return g;
}

juce::AudioProcessorEditor* CleanupProcessor::createEditor() { return new CleanupEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CleanupProcessor(); }
