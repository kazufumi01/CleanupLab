#include "PluginProcessor.h"
#include "PluginEditor.h"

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
}

CleanupProcessor::CleanupProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    challenge = cl::makeChallenge (1, (uint32_t) juce::Random::getSystemRandom().nextInt());
    pendingDirt = challenge;
    dirtPending = true;
    startTimerHz (30);
}

CleanupProcessor::~CleanupProcessor() { stopTimer(); }

juce::AudioProcessorValueTreeState::ParameterLayout CleanupProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const StringArray slopes { "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct" };
    auto hz = AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
        { return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " k" : String (v, v < 100.0f ? 1 : 0); });
    auto db = AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1); });
    auto qa = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, v < 10.0f ? 2 : 1); });

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::stage, 1 },   "Stage",   StringArray { "Stage 0: HPF/LPF", "Stage 1: EQ" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::monitor, 1 }, "Monitor", StringArray { "Clean", "Dirty", "Processed", "Delta" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::source, 1 },  "Source",  StringArray { "Input", "Demo" }, 0));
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
    chain.prepare (sr);
    demo.prepare (sr);
    analyzer.setSampleRate (sr);
    cleanBuf.setSize (2, samplesPerBlock, false, true, true);
    dirtyBuf.setSize (2, samplesPerBlock, false, true, true);
    monoX.assign ((size_t) samplesPerBlock, 0.0f);
    monoD = monoX; monoY = monoX;
    outSmooth.reset (sr, 0.03);
    outSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::outGain)->load()));
    dirtPending = true;
    analyzerResetPending = true;
}

cl::ChainParams CleanupProcessor::readChainParams() const
{
    cl::ChainParams p;
    auto v = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    p.hpfOn = v (pid::hpfOn) > 0.5f; p.hpfFreq = v (pid::hpfFreq); p.hpfSlope = (int) v (pid::hpfSlope);
    p.lpfOn = v (pid::lpfOn) > 0.5f; p.lpfFreq = v (pid::lpfFreq); p.lpfSlope = (int) v (pid::lpfSlope);
    for (int b = 0; b < cl::kNumBands; ++b)
    {
        p.bOn[(size_t) b]   = v (bandId (b, "On")) > 0.5f;
        p.bFreq[(size_t) b] = v (bandId (b, "Freq"));
        p.bGain[(size_t) b] = v (bandId (b, "Gain"));
        p.bQ[(size_t) b]    = v (bandId (b, "Q"));
    }
    return p;
}

void CleanupProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nCh = std::min (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n > cleanBuf.getNumSamples() || n > (int) monoX.size()) return; // host broke the contract; pass through

    if (dirtPending.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (dirtLock);
        if (lock.isLocked()) { dirt.apply (pendingDirt); dirtPending = false; analyzerResetPending = true; }
    }

    // 1) Source → clean x
    const bool useDemo = apvts.getRawParameterValue (pid::source)->load() > 0.5f;
    const int dv = (int) apvts.getRawParameterValue (pid::demoVar)->load();
    if (useDemo)
    {
        if (dv != lastDemoVar) { demo.setVariation (dv); demo.resetPosition(); lastDemoVar = dv; analyzerResetPending = true; }
        float L[4], R[4];
        for (int i = 0; i < n; ++i)
        {
            demo.getSampleFrame (i, L, R);
            const float l = 0.7f * (L[0] + L[1] + L[2] + L[3]), r = 0.7f * (R[0] + R[1] + R[2] + R[3]);
            if (nCh == 1) buffer.setSample (0, i, 0.5f * (l + r));
            else { buffer.setSample (0, i, l); buffer.setSample (1, i, r); }
        }
        demo.advance (n);
    }
    else if (lastDemoVar != -1) { lastDemoVar = -1; analyzerResetPending = true; }

    for (int c = 0; c < nCh; ++c) cleanBuf.copyFrom (c, 0, buffer, c, 0, n);

    // 2) Dirt → d
    dirt.process (buffer);
    for (int c = 0; c < nCh; ++c) dirtyBuf.copyFrom (c, 0, buffer, c, 0, n);

    // 3) User chain → y
    chain.process (buffer, readChainParams());

    // 4) Analysis (pre output gain)
    for (int i = 0; i < n; ++i)
    {
        float x = 0, d = 0, y = 0;
        for (int c = 0; c < nCh; ++c) { x += cleanBuf.getSample (c, i); d += dirtyBuf.getSample (c, i); y += buffer.getSample (c, i); }
        const float k = 1.0f / (float) nCh;
        monoX[(size_t) i] = x * k; monoD[(size_t) i] = d * k; monoY[(size_t) i] = y * k;
    }
    analyzer.push (monoX.data(), monoD.data(), monoY.data(), n);

    // 5) Monitor
    const int mon = (int) apvts.getRawParameterValue (pid::monitor)->load();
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
    if (mon >= 2) outSmooth.applyGain (buffer, n); // Clean/Dirty are references: no output gain
    else outSmooth.skip (n);
}

//==============================================================================
void CleanupProcessor::timerCallback() { pollAnalysis(); }

void CleanupProcessor::pollAnalysis()
{
    if (analyzerResetPending.exchange (false)) analyzer.reset();
    analyzer.pull();
    score = analyzer.computeScore (challenge);
}

void CleanupProcessor::setChallenge (const cl::DirtSpec& s)
{
    challenge = s;
    {
        const juce::SpinLock::ScopedLockType lock (dirtLock);
        pendingDirt = s;
    }
    dirtPending = true;
    revealed = false;
    analyzer.reset();
}

void CleanupProcessor::setParam (const juce::String& id, float plain)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
}

void CleanupProcessor::resetUserChain()
{
    setParam (pid::hpfOn, 0.0f); setParam (pid::hpfFreq, 30.0f); setParam (pid::hpfSlope, 2.0f);
    setParam (pid::lpfOn, 0.0f); setParam (pid::lpfFreq, 18000.0f); setParam (pid::lpfSlope, 2.0f);
    for (int b = 0; b < cl::kNumBands; ++b)
    {
        setParam (bandId (b, "On"), 0.0f);
        setParam (bandId (b, "Freq"), kDefaultBandFreq[b]);
        setParam (bandId (b, "Gain"), 0.0f);
        setParam (bandId (b, "Q"), 1.0f);
    }
}

void CleanupProcessor::newChallenge()
{
    resetUserChain();
    setChallenge (cl::makeChallenge (getStage(), (uint32_t) juce::Random::getSystemRandom().nextInt()));
}

//==============================================================================
void CleanupProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    juce::ValueTree root ("CleanupLab");
    root.appendChild (state, nullptr);
    root.appendChild (uiState.createCopy(), nullptr);
    juce::ValueTree ch ("Challenge");
    ch.setProperty ("stage", challenge.stage, nullptr);
    ch.setProperty ("seed", (juce::int64) challenge.seed, nullptr);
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
    auto ch = root.getChildWithName ("Challenge");
    if (ch.isValid())   // challenges are deterministic from (stage, seed)
        setChallenge (cl::makeChallenge ((int) ch.getProperty ("stage", 1), (uint32_t) (juce::int64) ch.getProperty ("seed", 0)));
}

juce::AudioProcessorEditor* CleanupProcessor::createEditor() { return new CleanupEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CleanupProcessor(); }
