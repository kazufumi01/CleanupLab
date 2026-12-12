p = 'test/dsp_test.cpp'; s = open(p).read()
def rep(a, b, cnt=1):
    global s
    assert s.count(a) == cnt, (s.count(a), a[:70])
    s = s.replace(a, b)

rep('''static void gateCalib()
{''', '''#if CL_DYNAMIC
 #define CODES_DYN std::initializer_list<const char*> { "1-1", "1-2", "1-3" }
 #define CODES_GATE std::initializer_list<const char*> { "2-1", "2-2" }
#else
 #define CODES_DYN std::initializer_list<const char*> {}
 #define CODES_GATE std::initializer_list<const char*> {}
#endif

static ResoMeasure::Result runReso (const DirtSpec& spec, const ChainParams& p, int var, double seconds, float* grMax = nullptr)
{
    // same signal flow as the Dynamic edition: chain → suppressor (latency N), references delayed by N
    const double fs = 48000.0; const int blk = 512;
    static StemSynth demo; static bool ready = false;
    if (! ready) { demo.prepare (fs); ready = true; }
    demo.setVariation (var); demo.resetPosition();
    DirtEngine dirt; dirt.prepare (fs); dirt.apply (spec);
    CleanChain chain; chain.prepare (fs);
    jpk::ResonanceSuppressor rs; rs.prepare (fs);
    ResoMeasure rm; rm.prepare (fs); rm.setBand (800.0f, 8000.0f);
    FixedDelay dc, dd; dc.prepare (jpk::ResonanceSuppressor::latencySamples()); dd.prepare (jpk::ResonanceSuppressor::latencySamples());
    juce::AudioBuffer<float> buf (2, blk);
    std::vector<float> mc (blk), md (blk), mp (blk);
    float g = 0.0f;
    // demo at −18 dBFS like the plugin (mix gain measured once)
    static float mixGain = 0.0f; static int mixVar = -1;
    if (mixVar != var)
    {
        float L[4], R[4]; double sum = 0, be = 0; long long cnt = 0; const int bl = (int) (fs * 0.05);
        for (int i = 0; i < (int) (fs * 8.0); ++i)
        {
            demo.getSampleFrame (i, L, R);
            const float l = 0.7f * (L[0] + L[1] + L[2] + L[3]), r = 0.7f * (R[0] + R[1] + R[2] + R[3]);
            be += 0.5 * ((double) l * l + (double) r * r);
            if ((i + 1) % bl == 0) { const double ms = be / bl; if (ms > 1e-7) { sum += ms; ++cnt; } be = 0; }
        }
        mixGain = juce::Decibels::decibelsToGain ((float) (-18.0 - 10.0 * std::log10 (sum / std::max (1LL, cnt))));
        mixVar = var; demo.resetPosition();
    }
    for (int b = 0; b < (int) (seconds * fs / blk); ++b)
    {
        float L[4], R[4];
        for (int i = 0; i < blk; ++i) { demo.getSampleFrame (i, L, R); buf.setSample (0, i, mixGain * 0.7f * (L[0] + L[1] + L[2] + L[3])); buf.setSample (1, i, mixGain * 0.7f * (R[0] + R[1] + R[2] + R[3])); }
        demo.advance (blk);
        for (int i = 0; i < blk; ++i) mc[(size_t) i] = 0.5f * (buf.getSample (0, i) + buf.getSample (1, i));
        dirt.process (buf, nullptr, nullptr);
        for (int i = 0; i < blk; ++i) md[(size_t) i] = 0.5f * (buf.getSample (0, i) + buf.getSample (1, i));
        chain.process (buf, p);
        rs.process (buf, 2, blk, p.reso);
        g = std::max (g, rs.maxGr());
        for (int i = 0; i < blk; ++i) mp[(size_t) i] = 0.5f * (buf.getSample (0, i) + buf.getSample (1, i));
        dc.process (mc.data(), blk); dd.process (md.data(), blk);
        rm.process (mc.data(), md.data(), mp.data(), blk);
    }
    if (grMax) *grMax = g;
    return rm.read();
}

static void resoCalib()
{
    std::printf ("\\n== moving resonances: remain %% / over-cut dB ==\\n");
    for (const char* code : { "3-1", "3-2" })
    {
        int mi = 0; for (int i = 0; i < (int) missions().size(); ++i) if (juce::String (missions()[(size_t) i].code) == code) mi = i;
        for (uint32_t seed = 1; seed <= 2; ++seed)
            for (int var : { 0, 2 })
            {
                auto sp = makeMissionDirt (mi, seed);
                const auto& it = sp.items[0];
                ChainParams none;
                auto r0 = runReso (sp, none, var, 10.0);
                std::printf (" %s seed%u var%d  (%d res, %.0f Hz.. Q%.1f +%.1f dB)  untouched: remain %3.0f%% over %.2f  (dirty excess %.2f dB)\\n",
                             code, seed, var, it.category, it.freq, it.q, it.gainDb, r0.remainPct, r0.overcutDb, r0.excessDirtyDb);
                // static: one bell per resonance area, centre, Q 2, −6 dB
                {
                    ChainParams st; const int n = it.category;
                    for (int k = 0; k < std::min (n, 3); ++k)
                    {
                        st.bOn[(size_t) k] = true; st.bFreq[(size_t) k] = it.freq * std::pow (3.5f, (k + 0.5f) / n); st.bQ[(size_t) k] = 2.0f; st.bGain[(size_t) k] = -6.0f;
                    }
                    auto r = runReso (sp, st, var, 10.0);
                    std::printf ("     static bells x%d -6dB Q2          remain %3.0f%% over %.2f\\n", std::min (n, 3), r.remainPct, r.overcutDb);
                }
                // dynamic EQ: two bands in the area
                {
                    float best = 1e9f; ResoMeasure::Result br; float bt = 0;
                    for (float thr = -50.0f; thr <= -20.0f; thr += 5.0f)
                    {
                        ChainParams dy;
                        for (int k = 0; k < 2; ++k)
                        {
                            auto& d = dy.dyn[(size_t) k];
                            d.on = true; d.type = 0; d.freq = it.freq * std::pow (3.5f, (k + 0.5f) / 2.0f); d.q = 1.5f; d.thrDb = thr; d.ratio = 4.0f; d.rangeDb = 9.0f; d.atkMs = 2.0f; d.relMs = 80.0f;
                        }
                        auto r = runReso (sp, dy, var, 10.0);
                        const float cost = r.remainPct / 35.0f + r.overcutDb / 0.6f;
                        if (cost < best) { best = cost; br = r; bt = thr; }
                    }
                    std::printf ("     dynamic x2 best thr %5.1f          remain %3.0f%% over %.2f\\n", bt, br.remainPct, br.overcutDb);
                }
                // suppressor grid
                struct Best { float cost = 1e9f; ResoMeasure::Result r; char cfg[80] = ""; } best;
                for (float depth : { 40.0f, 60.0f, 80.0f, 100.0f })
                    for (float thr : { 1.0f, 2.0f, 3.0f, 4.0f, 6.0f })
                        for (float range : { 6.0f, 9.0f, 12.0f })
                        {
                            ChainParams rp; rp.reso.on = true; rp.reso.depth = depth; rp.reso.thrDb = thr; rp.reso.rangeDb = range;
                            rp.reso.loHz = 1000.0f; rp.reso.hiHz = 8000.0f; rp.reso.atkMs = 3.0f; rp.reso.relMs = 80.0f;
                            auto r = runReso (sp, rp, var, 8.0);
                            const float cost = r.remainPct / 35.0f + r.overcutDb / 0.6f;
                            if (depth == 60.0f && thr == 3.0f && range == 9.0f)
                                std::printf ("     suppressor default (60/3/9)      remain %3.0f%% over %.2f\\n", r.remainPct, r.overcutDb);
                            if (cost < best.cost) { best.cost = cost; best.r = r; std::snprintf (best.cfg, sizeof best.cfg, "depth %.0f thr %.0f range %.0f", depth, thr, range); }
                        }
                std::printf ("     suppressor best %-20s remain %3.0f%% over %.2f\\n", best.cfg, best.r.remainPct, best.r.overcutDb);
                {   // full band (no Lo/Hi limit) with the best-ish settings
                    ChainParams rp; rp.reso.on = true; rp.reso.depth = 80.0f; rp.reso.thrDb = 3.0f; rp.reso.rangeDb = 9.0f; rp.reso.loHz = 150.0f; rp.reso.hiHz = 18000.0f;
                    auto r = runReso (sp, rp, var, 8.0);
                    std::printf ("     suppressor 80/3/9 full band       remain %3.0f%% over %.2f\\n", r.remainPct, r.overcutDb);
                }
            }
    }
}

static void gateCalib()
{''')
rep('''    for (const char* code : { "4-1", "4-2" })''', '''    for (const char* code : CODES_GATE)''')
rep('''    for (const char* code : { "3-1", "3-2", "3-3" })''', '''    for (const char* code : CODES_DYN)''')
rep('''    if (std::getenv ("CL_DYN")) { dynCalib(); return 0; }''', '''    if (std::getenv ("CL_DYN")) { dynCalib(); return 0; }
    if (std::getenv ("CL_RESO")) { resoCalib(); return 0; }''')
rep('''    int fails = 0;
    auto expect = [&] (bool ok, const char* what) { if (! ok) { std::printf ("  FAIL: %s\\n", what); ++fails; } };
''', '''    int fails = 0;
    auto expect = [&] (bool ok, const char* what) { if (! ok) { std::printf ("  FAIL: %s\\n", what); ++fails; } };
    if (kDynamicEdition)
    {
        // Dynamic Cleanup Lab: the suppressor must beat static bells on moving resonances, and its default must not over-cut
        int mi = 0; for (int i = 0; i < (int) missions().size(); ++i) if (juce::String (missions()[(size_t) i].code) == "3-1") mi = i;
        auto sp = makeMissionDirt (mi, 1);
        ChainParams none;
        auto r0 = runReso (sp, none, 0, 8.0);
        ChainParams rp; rp.reso.on = true; rp.reso.depth = 80.0f; rp.reso.thrDb = 3.0f; rp.reso.rangeDb = 12.0f; rp.reso.loHz = 1000.0f; rp.reso.hiHz = 8000.0f;
        float gr = 0.0f;
        auto r1 = runReso (sp, rp, 0, 8.0, &gr);
        ChainParams off; off.reso.on = false;
        auto r2 = runReso (sp, off, 0, 8.0);
        std::printf ("reso 3-1: untouched remain %.0f%% | suppressor remain %.0f%% over %.2f (GR max %.1f) | off remain %.0f%%\\n", r0.remainPct, r1.remainPct, r1.overcutDb, gr, r2.remainPct);
        expect (r0.valid && r1.valid, "reso measure valid");
        expect (r0.remainPct > 95.0f, "untouched should leave ~100 %");
        expect (std::abs (r2.remainPct - r0.remainPct) < 3.0f, "suppressor off must be transparent (only delayed)");
        expect (r1.remainPct < 60.0f, "suppressor should remove a good part of the resonances");
        dynCalib();
        gateCalib();
        std::printf (fails == 0 ? "\\nALL PASS\\n" : "\\n%d FAIL\\n", fails);
        return fails;
    }
''')
open(p, 'w').write(s)

p = 'test/shot_test.cpp'; s = open(p).read()
a = s.index('    // 1-1: rumble × low cut, partially solved')
b = s.index('    return 0;\n}')
body = s[a:b]
# static body: drop the dynamic / gate sections
def cut(txt, start, end):
    i = txt.index(start); j = txt.index(end)
    return txt[:i] + txt[j:]
static_body = cut(body, '    // 3-1: dynamic EQ', '    // level match:')
static_body = cut(static_body, '    // 4-1 gate', '    // 2-6 restraint')
dyn_body = '''    // Dynamic edition
    // 1-1: dynamic EQ
    proc.setMission (idx ("1-1"));
    { const auto& it = proc.getChallenge().items[0];
      set (dynId (0, "Freq"), it.freq); set (dynId (0, "Q"), it.q); set (dynId (0, "Thr"), -29.0f); set (dynId (0, "Range"), it.gainDb + 1.0f); set (dynId (0, "Atk"), 2.0f); }
    runAudio (proc, 6.0); shot (proc, dir, "d11_dyn");
    // 2-1 gate
    proc.setMission (idx ("2-1"));
    set ("gThr", -28.0f); set ("gAtk", 0.5f); set ("gHold", 40.0f); set ("gRel", 100.0f);
    runAudio (proc, 6.0); shot (proc, dir, "d21_gate");
    // 3-1 suppressor: untouched, then set
    proc.setMission (idx ("3-1"));
    runAudio (proc, 4.0); shot (proc, dir, "d31_start");
    set ("rDepth", 80.0f); set ("rThr", 3.0f); set ("rRange", 12.0f); set ("rLo", 1000.0f); set ("rHi", 8000.0f);
    runAudio (proc, 6.0); shot (proc, dir, "d31_reso");
    std::printf ("reso: remain %.0f%% over %.2f dB, latency %d\\n", proc.getResult().reso.remainPct, proc.getResult().reso.overcutDb, proc.getLatencySamples());
    proc.setJapanese (false); shot (proc, dir, "d31_reso_en"); proc.setJapanese (true);
    // 3-3 compare
    proc.setMission (idx ("3-3"));
    { const auto& it = proc.getChallenge().items[0];
      for (int k = 0; k < 3; ++k) { set (bandId (k, "Freq"), it.freq * std::pow (3.5f, (k + 0.5f) / 3.0f)); set (bandId (k, "Gain"), -6.0f); set (bandId (k, "Q"), 2.0f); }
      runAudio (proc, 5.0); proc.saveSlot();
      proc.chooseMethod (1);
      for (int k = 0; k < 2; ++k) { set (dynId (k, "Freq"), it.freq * std::pow (3.5f, (k + 0.5f) / 2.0f)); set (dynId (k, "Q"), 1.5f); set (dynId (k, "Thr"), -35.0f); set (dynId (k, "Range"), 9.0f); set (dynId (k, "Atk"), 2.0f); }
      runAudio (proc, 5.0); proc.saveSlot();
      proc.chooseMethod (2);
      set ("rDepth", 80.0f); set ("rThr", 3.0f); set ("rRange", 12.0f); set ("rLo", 1000.0f); set ("rHi", 8000.0f);
      runAudio (proc, 5.0); proc.saveSlot(); }
    runAudio (proc, 1.0); shot (proc, dir, "d33_compare");
    // free practice: tabs
    proc.setMission (idx ("9-2"));
    runAudio (proc, 3.0); shot (proc, dir, "d92_free");
'''
s = s[:a] + '#if CL_DYNAMIC\n' + dyn_body + '#else\n' + static_body + '#endif\n' + s[b:]
open(p, 'w').write(s)
print('ok')
