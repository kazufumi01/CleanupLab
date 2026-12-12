import re
p = 'Source/PluginProcessor.h'; s = open(p).read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a[:70]
    s = s.replace(a, b, 1)
rep('''// dynamic bands: d1On''', '''// resonance suppressor (Dynamic Cleanup Lab only, after inTrim): rOn, rDepth, rThr, rRange, rLo, rHi, rAtk, rRel
// Cleanup Lab (static edition) has no dynamic, gate or suppressor parameters.
// dynamic bands: d1On''')
rep('''    cl::GateMeasure::Result gate;
};''', '''    cl::GateMeasure::Result gate;
    cl::ResoMeasure::Result reso;
};''')
rep('''    cl::DynMeasure::Result dyn;
};''', '''    cl::DynMeasure::Result dyn;
    cl::ResoMeasure::Result reso;
};''')
rep('const juce::String getName() const override { return "Cleanup Lab"; }',
    'const juce::String getName() const override { return cl::kDynamicEdition ? "Dynamic Cleanup Lab" : "Cleanup Lab"; }')
rep('''    float getGateReduction() const { return chain.gateReduction(); }''', '''    float getGateReduction() const { return chain.gateReduction(); }
    float resoDisplayGr (int i) const { return reso.displayGr (i); }   // suppressor gain (dB ≤ 0) on a log axis, see jpk::ResonanceSuppressor
    float resoMaxGr() const { return reso.maxGr(); }
    float recentResoGrMax() const { return resoRecent; }''')
rep('''    cl::GateMeasure gateMeasure;
    MissionResult result;''', '''    cl::GateMeasure gateMeasure;
    cl::ResoMeasure resoMeasure;
    jpk::ResonanceSuppressor reso;
    std::array<cl::FixedDelay, 11> refDelay;   // Dynamic edition: clean, dirty, noise, noiseOut, cleanOut (L/R) + activity, by the suppressor latency
    float resoRecent = 0.0f;
    MissionResult result;''')
rep('std::atomic<bool> allowHpf { true }, allowLpf { true }, allowGate { true };',
    'std::atomic<bool> allowHpf { true }, allowLpf { true }, allowGate { true }, allowReso { true };')
open(p, 'w').write(s)

p = 'Source/PluginProcessor.cpp'; s = open(p).read()
rep('''    applyMission (0, (uint32_t) juce::Random::getSystemRandom().nextInt(), -1);
    prepareTools();''', '''    if (cl::kDynamicEdition) setLatencySamples (jpk::ResonanceSuppressor::latencySamples());
    applyMission (0, (uint32_t) juce::Random::getSystemRandom().nextInt(), -1);
    prepareTools();''')
# dyn + gate params only in the dynamic edition
rep('''    for (int k = 0; k < cl::kNumDyn; ++k)
    {
        const String n = "Dyn "''', '''    for (int k = 0; k < (cl::kDynamicEdition ? cl::kNumDyn : 0); ++k)
    {
        const String n = "Dyn "''')
rep('''    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "gOn", 1 },    "Gate On", false));''',
'''    if (cl::kDynamicEdition)
    {
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "gOn", 1 },    "Gate On", false));''')
rep('''    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gRel", 1 },   "Gate Release", logRange (5.0f, 1000.0f), 100.0f, ms));''',
'''    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gRel", 1 },   "Gate Release", logRange (5.0f, 1000.0f), 100.0f, ms));
    }''')
rep('''    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::inTrim, 1 }, "Input Trim", NormalisableRange<float> (-30.0f, 30.0f, 0.1f), 0.0f, db));
    return l;''', '''    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::inTrim, 1 }, "Input Trim", NormalisableRange<float> (-30.0f, 30.0f, 0.1f), 0.0f, db));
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
    return l;''')
rep('''    levelMatch.prepare (sr);
    if (uiState''', '''    levelMatch.prepare (sr);
    reso.prepare (sr);
    resoMeasure.prepare (sr);
    resoMeasure.setBand (800.0f, 8000.0f);
    for (auto& d : refDelay) d.prepare (cl::kDynamicEdition ? jpk::ResonanceSuppressor::latencySamples() : 0);
    if (cl::kDynamicEdition) setLatencySamples (jpk::ResonanceSuppressor::latencySamples());
    if (uiState''')
rep('''    auto v = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };''',
    '''    auto v = [this] (const juce::String& id) { auto* a = apvts.getRawParameterValue (id); return a != nullptr ? a->load() : 0.0f; };   // static edition: no dyn/gate/suppressor parameters''')
rep('''    g.thrDb = v ("gThr"); g.rangeDb = v ("gRange"); g.ratio = v ("gRatio"); g.atkMs = v ("gAtk"); g.holdMs = v ("gHold"); g.relMs = v ("gRel");
    return p;''', '''    g.thrDb = v ("gThr"); g.rangeDb = v ("gRange"); g.ratio = v ("gRatio"); g.atkMs = v ("gAtk"); g.holdMs = v ("gHold"); g.relMs = v ("gRel");
    auto& rs = p.reso;
    rs.on = v ("rOn") > 0.5f && allowReso.load();
    rs.depth = v ("rDepth"); rs.thrDb = v ("rThr"); rs.rangeDb = v ("rRange"); rs.loHz = v ("rLo"); rs.hiHz = v ("rHi"); rs.atkMs = v ("rAtk"); rs.relMs = v ("rRel");
    return p;''')
rep('''    // 4) Analysis (pre output gain)''', '''    // 3b) Dynamic edition: resonance suppressor (constant latency N, also when off) and the reference signals delayed to match
    if (cl::kDynamicEdition)
    {
        reso.process (buffer, nCh, n, params.reso);
        juce::AudioBuffer<float>* refs[5] { &cleanBuf, &dirtyBuf, &noiseBuf, &noiseOutBuf, &cleanOutBuf };
        for (int s = 0; s < 5; ++s)
            for (int c = 0; c < 2; ++c)
            {
                if (c >= nCh) { refs[s]->clear (c, 0, n); continue; }
                refDelay[(size_t) (s * 2 + c)].process (refs[s]->getWritePointer (c), n);
            }
        refDelay[10].process (activity.data(), n);
    }

    // 4) Analysis (pre output gain)''')
rep('''    gateMeasure.process (mono[cl::kClean].data(), mono[cl::kDirty].data(), mono[cl::kProc].data(), n);''',
'''    gateMeasure.process (mono[cl::kClean].data(), mono[cl::kDirty].data(), mono[cl::kProc].data(), n);
    if (cl::kDynamicEdition) resoMeasure.process (mono[cl::kClean].data(), mono[cl::kDirty].data(), mono[cl::kProc].data(), n);''')
rep('static juce::String passedKey() { return "CleanupLab.passed"; }',
    'static juce::String passedKey() { return cl::kDynamicEdition ? "DynamicCleanupLab.passed" : "CleanupLab.passed"; }')
rep('''    if (analyzerResetPending.exchange (false)) { analyzer.reset(); meters.requestIntegratedReset(); dynMeasure.requestReset(); gateMeasure.requestReset(); }''',
    '''    if (analyzerResetPending.exchange (false)) { analyzer.reset(); meters.requestIntegratedReset(); dynMeasure.requestReset(); gateMeasure.requestReset(); resoMeasure.requestReset(); }''')
rep('''        gateRecentMin = std::min (g, gateRecentMin + 0.5f);   // rises back slowly when the gate never fully opens
    }''', '''        gateRecentMin = std::min (g, gateRecentMin + 0.5f);   // rises back slowly when the gate never fully opens
    }
    resoRecent = std::max (reso.maxGr(), resoRecent * 0.97f);''')
rep('''    r.gate = gateMeasure.read();
    if (m.goal == cl::Goal::GateMatch)''', '''    r.gate = gateMeasure.read();
    r.reso = resoMeasure.read();
    if (m.goal == cl::Goal::ResoMatch)
    {
        const auto& q = r.reso;
        r.valid = q.valid;
        r.score = 100.0f * std::exp (-std::max (0.0f, q.remainPct - 20.0f) / 40.0f) * std::exp (-std::max (0.0f, q.overcutDb - 0.3f) / 0.8f);
        r.pass = r.valid && q.remainPct <= lim.target && q.overcutDb <= lim.maxDamage;
    }
    else if (m.goal == cl::Goal::GateMatch)''')
rep('''    allowHpf = t.hpf; allowLpf = t.lpf; allowBands = t.nBands; allowDyn = t.nDyn; lockDynType = t.lockedDynType; allowGate = t.gate;''',
    '''    allowHpf = t.hpf; allowLpf = t.lpf; allowBands = t.nBands; allowDyn = t.nDyn; lockDynType = t.lockedDynType; allowGate = t.gate; allowReso = t.reso;''')
rep('''    dynMeasure.requestReset();
    gateMeasure.requestReset();
    publishTools();''', '''    dynMeasure.requestReset();
    gateMeasure.requestReset();
    resoMeasure.requestReset();
    publishTools();''')
rep('''    setParam ("gAtk", 1.0f); setParam ("gHold", 20.0f); setParam ("gRel", 100.0f);
    dynMeasure.requestReset();''', '''    setParam ("gAtk", 1.0f); setParam ("gHold", 20.0f); setParam ("gRel", 100.0f);
    // suppressor starts switched on with Depth 0 (nothing cut): the user raises it
    setParam ("rOn", t.reso ? 1.0f : 0.0f); setParam ("rDepth", 0.0f); setParam ("rThr", 3.0f); setParam ("rRange", 9.0f);
    setParam ("rLo", 150.0f); setParam ("rHi", 18000.0f); setParam ("rAtk", 3.0f); setParam ("rRel", 80.0f);
    resoMeasure.requestReset();
    dynMeasure.requestReset();''')
rep('''            setParam (dynId (k, "Ratio"), d.ratio); setParam (dynId (k, "Range"), d.rangeDb); setParam (dynId (k, "Atk"), d.atkMs); setParam (dynId (k, "Rel"), d.relMs);
        }
        dynMeasure.requestReset();''', '''            setParam (dynId (k, "Ratio"), d.ratio); setParam (dynId (k, "Range"), d.rangeDb); setParam (dynId (k, "Atk"), d.atkMs); setParam (dynId (k, "Rel"), d.relMs);
        }
        const auto& q = p.reso;
        setParam ("rOn", q.on ? 1.0f : 0.0f); setParam ("rDepth", q.depth); setParam ("rThr", q.thrDb); setParam ("rRange", q.rangeDb);
        setParam ("rLo", q.loHz); setParam ("rHi", q.hiHz); setParam ("rAtk", q.atkMs); setParam ("rRel", q.relMs);
        resoMeasure.requestReset();
        dynMeasure.requestReset();''')
rep('''    s.dyn = result.dyn;
}''', '''    s.dyn = result.dyn;
    s.reso = result.reso;
}''')
open(p, 'w').write(s)
print('ok')
