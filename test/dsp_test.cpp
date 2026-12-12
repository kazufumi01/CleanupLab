// Cleanup Lab — offline DSP/scoring test (no plugin wrapper).
#include <juce_dsp/juce_dsp.h>
#include "CleanDSP.h"
#include "Analyzer.h"
#include "StemSynth.h"
#include "Missions.h"
#include "Meters.h"
#include "ResonanceSuppressor.h"
#include <cstdio>

using namespace cl;

static Analyzer::NoiseResult lastNoise;

static ScoreResult run (const DirtSpec& spec, const ChainParams& p, int var = 0, double seconds = 12.0)
{
    const double fs = 48000.0; const int blk = 512;
    StemSynth demo; demo.prepare (fs); demo.setVariation (var);
    DirtEngine dirt; dirt.prepare (fs); dirt.apply (spec);
    CleanChain chain, chainN, chainC; chain.prepare (fs); chainN.prepare (fs); chainC.prepare (fs);
    Analyzer an; an.setSampleRate (fs); an.reset();
    juce::AudioBuffer<float> buf (2, blk), clean (2, blk), dirty (2, blk), noise (2, blk), noiseOut (2, blk), cleanOut (2, blk);
    std::vector<std::vector<float>> mono (kNumSig, std::vector<float> ((size_t) blk));
    const int nBlocks = (int) (seconds * fs / blk);
    for (int b = 0; b < nBlocks; ++b)
    {
        float L[4], R[4];
        for (int i = 0; i < blk; ++i)
        {
            demo.getSampleFrame (i, L, R);
            buf.setSample (0, i, 0.7f * (L[0] + L[1] + L[2] + L[3]));
            buf.setSample (1, i, 0.7f * (R[0] + R[1] + R[2] + R[3]));
        }
        demo.advance (blk);
        clean.makeCopyOf (buf);
        dirt.process (buf, &noise);
        dirty.makeCopyOf (buf);
        chain.process (buf, p);
        noiseOut.makeCopyOf (noise); chainN.process (noiseOut, p);
        cleanOut.makeCopyOf (clean); chainC.process (cleanOut, p);
        const juce::AudioBuffer<float>* srcs[kNumSig] { &clean, &dirty, &buf, &noise, &noiseOut, &cleanOut };
        for (int s = 0; s < kNumSig; ++s)
            for (int i = 0; i < blk; ++i) mono[(size_t) s][(size_t) i] = 0.5f * (srcs[s]->getSample (0, i) + srcs[s]->getSample (1, i));
        const float* ptrs[kNumSig]; for (int s = 0; s < kNumSig; ++s) ptrs[s] = mono[(size_t) s].data();
        an.push (ptrs, blk);
        if (b % 8 == 0) an.pull();
    }
    an.pull();
    lastNoise = an.computeNoise();
    return an.computeScore (spec);
}

static DynMeasure::Result runDyn (const DirtSpec& spec, const ChainParams& p, int var, double seconds, float* grMax = nullptr)
{
    const double fs = 48000.0; const int blk = 512;
    StemSynth demo; demo.prepare (fs); demo.setVariation (var);
    DirtEngine dirt; dirt.prepare (fs); dirt.apply (spec);
    CleanChain chain; chain.prepare (fs);
    DynMeasure dm; dm.prepare (fs); dm.setBand (spec.items[0].freq, spec.items[0].q);
    juce::AudioBuffer<float> buf (2, blk), clean (2, blk);
    std::vector<float> act (blk), mc (blk), mp (blk);
    float g = 0.0f;
    for (int b = 0; b < (int) (seconds * fs / blk); ++b)
    {
        float L[4], R[4];
        for (int i = 0; i < blk; ++i) { demo.getSampleFrame (i, L, R); buf.setSample (0, i, 0.7f * (L[0] + L[1] + L[2] + L[3])); buf.setSample (1, i, 0.7f * (R[0] + R[1] + R[2] + R[3])); }
        demo.advance (blk);
        clean.makeCopyOf (buf);
        dirt.process (buf, nullptr, act.data());
        chain.process (buf, p);
        g = std::max (g, chain.gainReduction (0));
        for (int i = 0; i < blk; ++i) { mc[(size_t) i] = 0.5f * (clean.getSample (0, i) + clean.getSample (1, i)); mp[(size_t) i] = 0.5f * (buf.getSample (0, i) + buf.getSample (1, i)); }
        dm.process (mc.data(), mp.data(), act.data(), blk);
    }
    if (grMax) *grMax = g;
    return dm.read();
}

static void noiseReport (const char* name)
{
    std::printf ("  %-40s reduction=%5.1f dB  damage=%4.2f dB @%5.0fHz  boost=%4.2f\n", name, lastNoise.reductionDb, lastNoise.damageDb, lastNoise.damageFreq, lastNoise.boostDb);
}

static void report (const char* name, const ScoreResult& r)
{
    std::printf ("%-34s valid=%d t=%.1fs before=%5.1f score=%5.1f residual=%4.1fdB over=%4.1fdB\n",
                 name, (int) r.valid, r.analysedSeconds, r.beforeScore, r.score, r.residualDb, r.overDb);
}

static GateMeasure::Result runGate (const DirtSpec& spec, const ChainParams& p, int var, double seconds)
{
    const double fs = 48000.0; const int blk = 512;
    static StemSynth demo; static bool ready = false;
    if (! ready) { demo.prepare (fs); ready = true; }
    demo.setVariation (var); demo.resetPosition();
    DirtEngine dirt; dirt.prepare (fs); dirt.apply (spec);
    CleanChain chain; chain.prepare (fs);
    GateMeasure gm; gm.prepare (fs);
    juce::AudioBuffer<float> buf (2, blk), clean (2, blk), dirty (2, blk);
    std::vector<float> mc (blk), md (blk), mp (blk);
    const int st = spec.items[0].category;
    // same level calibration as the plugin: stem at −18 dBFS gated RMS
    float g = 1.0f;
    {
        float L[4], R[4]; double sum = 0, be = 0; long long cnt = 0; const int bl = (int) (fs * 0.05);
        for (int i = 0; i < (int) (fs * 8.0); ++i)
        {
            demo.getSampleFrame (i, L, R); be += 0.5 * ((double) L[st] * L[st] + (double) R[st] * R[st]);
            if ((i + 1) % bl == 0) { const double ms = be / bl; if (ms > 1e-7) { sum += ms; ++cnt; } be = 0; }
        }
        g = juce::Decibels::decibelsToGain ((float) (-18.0 - 10.0 * std::log10 (sum / std::max (1LL, cnt))));
    }
    for (int b = 0; b < (int) (seconds * fs / blk); ++b)
    {
        float L[4], R[4];
        for (int i = 0; i < blk; ++i) { demo.getSampleFrame (i, L, R); buf.setSample (0, i, g * L[st]); buf.setSample (1, i, g * R[st]); }
        demo.advance (blk);
        clean.makeCopyOf (buf); dirt.process (buf); dirty.makeCopyOf (buf);
        chain.process (buf, p);
        for (int i = 0; i < blk; ++i)
        {
            mc[(size_t) i] = 0.5f * (clean.getSample (0, i) + clean.getSample (1, i));
            md[(size_t) i] = 0.5f * (dirty.getSample (0, i) + dirty.getSample (1, i));
            mp[(size_t) i] = 0.5f * (buf.getSample (0, i) + buf.getSample (1, i));
        }
        gm.process (mc.data(), md.data(), mp.data(), blk);
    }
    return gm.read();
}

#if CL_DYNAMIC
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
    std::printf ("\n== moving resonances: remain %% / over-cut dB ==\n");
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
                std::printf (" %s seed%u var%d  (%d res, %.0f Hz.. Q%.1f +%.1f dB)  untouched: remain %3.0f%% over %.2f  (dirty excess %.2f dB)\n",
                             code, seed, var, it.category, it.freq, it.q, it.gainDb, r0.remainPct, r0.overcutDb, r0.excessDirtyDb);
                // static: one bell per resonance area, centre, Q 2, −6 dB
                {
                    ChainParams st; const int n = it.category;
                    for (int k = 0; k < std::min (n, 3); ++k)
                    {
                        st.bOn[(size_t) k] = true; st.bFreq[(size_t) k] = it.freq * std::pow (3.5f, (k + 0.5f) / n); st.bQ[(size_t) k] = 2.0f; st.bGain[(size_t) k] = -6.0f;
                    }
                    auto r = runReso (sp, st, var, 10.0);
                    std::printf ("     static bells x%d -6dB Q2          remain %3.0f%% over %.2f\n", std::min (n, 3), r.remainPct, r.overcutDb);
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
                    std::printf ("     dynamic x2 best thr %5.1f          remain %3.0f%% over %.2f\n", bt, br.remainPct, br.overcutDb);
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
                                std::printf ("     suppressor default (60/3/9)      remain %3.0f%% over %.2f\n", r.remainPct, r.overcutDb);
                            if (cost < best.cost) { best.cost = cost; best.r = r; std::snprintf (best.cfg, sizeof best.cfg, "depth %.0f thr %.0f range %.0f", depth, thr, range); }
                        }
                std::printf ("     suppressor best %-20s remain %3.0f%% over %.2f\n", best.cfg, best.r.remainPct, best.r.overcutDb);
                {   // full band (no Lo/Hi limit) with the best-ish settings
                    ChainParams rp; rp.reso.on = true; rp.reso.depth = 80.0f; rp.reso.thrDb = 3.0f; rp.reso.rangeDb = 9.0f; rp.reso.loHz = 150.0f; rp.reso.hiHz = 18000.0f;
                    auto r = runReso (sp, rp, var, 8.0);
                    std::printf ("     suppressor 80/3/9 full band       remain %3.0f%% over %.2f\n", r.remainPct, r.overcutDb);
                }
            }
    }
}

static void resoExplore()
{
    int mi = 0; for (int i = 0; i < (int) missions().size(); ++i) if (juce::String (missions()[(size_t) i].code) == "3-1") mi = i;
    struct Row { float cost; float rem, over; char cfg[120]; };
    for (auto [seed, var] : { std::pair<uint32_t, int> { 1, 0 }, { 2, 2 } })
    {
        auto sp = makeMissionDirt (mi, seed);
        std::vector<Row> rows;
        for (float depth : { 80.0f, 100.0f })
         for (float thr : { 2.0f, 4.0f, 6.0f })
          for (float range : { 9.0f, 12.0f, 18.0f })
           for (float atk : { 1.0f, 3.0f })
            for (float rel : { 40.0f, 80.0f })
             for (float sm : { 0.0f, 0.25f })
              for (int band = 0; band < 2; ++band)
              {
                  ChainParams rp; auto& q = rp.reso;
                  q.on = true; q.depth = depth; q.thrDb = thr; q.rangeDb = range; q.atkMs = atk; q.relMs = rel; q.smoothOct = sm;
                  q.loHz = band == 0 ? 1000.0f : 1300.0f; q.hiHz = band == 0 ? 8000.0f : 6000.0f;
                  auto r = runReso (sp, rp, var, 6.0);
                  Row row { r.remainPct / 35.0f + r.overcutDb / 0.6f, r.remainPct, r.overcutDb, "" };
                  std::snprintf (row.cfg, sizeof row.cfg, "d%.0f thr%.0f rng%.0f atk%.0f rel%.0f sm%.2f band%d", depth, thr, range, atk, rel, sm, band);
                  rows.push_back (row);
              }
        std::sort (rows.begin(), rows.end(), [] (const Row& a, const Row& b) { return a.cost < b.cost; });
        std::printf ("seed%u var%d top:\n", seed, var);
        for (int i = 0; i < 8; ++i) std::printf ("  %-50s remain %3.0f%% over %.2f\n", rows[(size_t) i].cfg, rows[(size_t) i].rem, rows[(size_t) i].over);
        float minRem = 999; for (auto& r : rows) if (r.over <= 0.6f) minRem = std::min (minRem, r.rem);
        std::printf ("  lowest remain with over <= 0.6: %.0f%%\n", minRem);
    }
}

static void gateCalib()
{
    std::printf ("\n== gate missions: best gap reduction within limits ==\n");
    for (const char* code : CODES_GATE)
    {
        int mi = 0; for (int i = 0; i < (int) missions().size(); ++i) if (juce::String (missions()[(size_t) i].code) == code) mi = i;
        const auto& m = missions()[(size_t) mi];
        for (uint32_t seed = 1; seed <= 2; ++seed)
            for (int var : { 0, 3 })
            {
                auto sp = makeMissionDirt (mi, seed);
                for (float ratio : { 20.0f, 3.0f })
                {
                    float best = -1; char bestCfg[96] = "none"; float bh = 0, bt = 0;
                    for (float thr = -50.0f; thr <= -26.0f; thr += 2.0f)
                        for (float rel : { 100.0f, 250.0f, 500.0f })
                            for (float hold : { 20.0f, 60.0f })
                            {
                                ChainParams g; g.gate.on = true; g.gate.thrDb = thr; g.gate.ratio = ratio; g.gate.rangeDb = ratio > 10.0f ? 40.0f : 18.0f;
                                g.gate.atkMs = 0.5f; g.gate.holdMs = hold; g.gate.relMs = rel;
                                auto r = runGate (sp, g, var, 8.0);
                                if (r.hitRms <= m.maxDamageDb && r.tailRms <= m.passScore && r.gapReductionDb > best)
                                { best = r.gapReductionDb; bh = r.hitRms; bt = r.tailRms; std::snprintf (bestCfg, sizeof bestCfg, "thr %.0f rel %.0f hold %.0f", thr, rel, hold); }
                            }
                    std::printf (" %s seed%u var%d ratio %4.0f: best gap %5.1f (hit %.2f tail %.2f) %s   [target %.0f]\n", code, seed, var, ratio, best, bh, bt, bestCfg, m.targetDb);
                }
            }
    }
}

static void dynCalib()
{
    // ===== Dynamic missions calibration =====
    std::printf ("\n== dynamic missions ==\n");
    for (const char* code : CODES_DYN)
    {
        int mi = 0; for (int i = 0; i < (int) missions().size(); ++i) if (juce::String (missions()[(size_t) i].code) == code) mi = i;
        for (uint32_t seed = 1; seed <= 2; ++seed)
        {
            auto sp = makeMissionDirt (mi, seed);
            const auto& it = sp.items[0];
            std::printf (" %s seed%u: %.0f Hz +%.1f dB Q%.1f\n", code, seed, it.freq, it.gainDb, it.q);
            for (int var : { 0, 2 })
            {
                ChainParams none;
                auto r0 = runDyn (sp, none, var, 10.0);
                std::printf ("   var%d untouched            loud rms %4.1f mean %+5.1f | quiet rms %4.1f mean %+5.1f  (n %d/%d)\n", var, r0.loudRms, r0.loudMean, r0.quietRms, r0.quietMean, r0.nLoud, r0.nQuiet);
                for (float frac : { 0.5f, 1.0f })
                {
                    ChainParams st; st.bOn[0] = true; st.bFreq[0] = it.freq; st.bQ[0] = it.q; st.bGain[0] = -it.gainDb * frac;
                    auto r1 = runDyn (sp, st, var, 10.0);
                    std::printf ("   var%d static bell %3.0f%%      loud rms %4.1f mean %+5.1f | quiet rms %4.1f mean %+5.1f\n", var, frac * 100, r1.loudRms, r1.loudMean, r1.quietRms, r1.quietMean);
                }
                float best = 1e9f, bestThr = 0;
                DynMeasure::Result bestR;
                for (float ratio : { 4.0f, 10.0f }) for (float thr = -50.0f; thr <= -5.0f; thr += 3.0f)
                {
                    ChainParams dy; auto& d = dy.dyn[0];
                    d.on = true; d.type = it.category == 4 ? 1 : 0; d.freq = it.category == 4 ? it.freq * 0.7f : it.freq; d.q = it.q; d.thrDb = thr; d.ratio = ratio; d.rangeDb = it.gainDb + 1.0f;
                    d.atkMs = it.category == 5 ? 15.0f : 2.0f; d.relMs = it.category == 5 ? 150.0f : 80.0f;
                    auto r2 = runDyn (sp, dy, var, 10.0);
                    const float cost = r2.loudRms + r2.quietRms * 2.0f;
                    if (cost < best) { best = cost; bestThr = thr; bestR = r2; }
                }
                std::printf ("   var%d dynamic best thr %5.1f  loud rms %4.1f mean %+5.1f | quiet rms %4.1f mean %+5.1f\n", var, bestThr, bestR.loudRms, bestR.loudMean, bestR.quietRms, bestR.quietMean);
            }
        }
    }

}

int main()
{
    if (std::getenv ("CL_DYN")) { dynCalib(); return 0; }
    if (std::getenv ("CL_RESO")) { resoCalib(); return 0; }
    if (std::getenv ("CL_RESO2")) { resoExplore(); return 0; }
    if (std::getenv ("CL_GATE")) { gateCalib(); return 0; }
    if (std::getenv ("CL_RSID"))
    {
        // identity: off → input delayed by N, gain 1
        jpk::ResonanceSuppressor rs; rs.prepare (48000.0);
        jpk::ResoParams p; p.on = false;
        const int n = 48000; juce::AudioBuffer<float> b (2, n), ref (2, n);
        juce::Random r (3);
        for (int i = 0; i < n; ++i) { const float v = r.nextFloat() - 0.5f; b.setSample (0, i, v); b.setSample (1, i, -v); }
        ref.makeCopyOf (b);
        for (int s = 0; s < n; s += 512) { juce::AudioBuffer<float> v (b.getArrayOfWritePointers(), 2, s, std::min (512, n - s)); rs.process (v, 2, v.getNumSamples(), p); }
        double err = 0, e = 0; const int L = jpk::ResonanceSuppressor::latencySamples();
        for (int i = L + 4096; i < n; ++i) { const double d = b.getSample (0, i) - ref.getSample (0, i - L); err += d * d; e += (double) ref.getSample (0, i - L) * ref.getSample (0, i - L); }
        std::printf ("RS identity: latency %d, error %.1f dB\n", L, 10.0 * std::log10 (err / e + 1e-30));
        return 0;
    }
    int fails = 0;
    auto expect = [&] (bool ok, const char* what) { if (! ok) { std::printf ("  FAIL: %s\n", what); ++fails; } };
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
        std::printf ("reso 3-1: untouched remain %.0f%% | suppressor remain %.0f%% over %.2f (GR max %.1f) | off remain %.0f%%\n", r0.remainPct, r1.remainPct, r1.overcutDb, gr, r2.remainPct);
        expect (r0.valid && r1.valid, "reso measure valid");
        expect (r0.remainPct > 95.0f, "untouched should leave ~100 %");
        expect (std::abs (r2.remainPct - r0.remainPct) < 3.0f, "suppressor off must be transparent (only delayed)");
        expect (r1.remainPct < 60.0f, "suppressor should remove a good part of the resonances");
        dynCalib();
        gateCalib();
        std::printf (fails == 0 ? "\nALL PASS\n" : "\n%d FAIL\n", fails);
        return fails;
    }

    // --- Stage 1: one peak at 300 Hz +7 dB Q 3
    DirtSpec s1; s1.stage = 1;
    s1.items[0].type = DirtType::Peak; s1.items[0].freq = 300.0f; s1.items[0].gainDb = 7.0f; s1.items[0].q = 3.0f;
    ChainParams none;
    auto r0 = run (s1, none);                         report ("S1 peak: untouched", r0);
    ChainParams exact; exact.bOn[1] = true; exact.bFreq[1] = 300.0f; exact.bGain[1] = -7.0f; exact.bQ[1] = 3.0f;
    auto r1 = run (s1, exact);                        report ("S1 peak: exact inverse", r1);
    ChainParams close = exact; close.bFreq[1] = 330.0f; close.bGain[1] = -6.0f;
    auto r2 = run (s1, close);                        report ("S1 peak: close (330Hz -6dB)", r2);
    ChainParams wrong = exact; wrong.bFreq[1] = 1200.0f;
    auto r3 = run (s1, wrong);                        report ("S1 peak: wrong freq (1.2k)", r3);
    ChainParams over; over.hpfOn = true; over.hpfFreq = 400.0f; over.bOn[1] = true; over.bFreq[1] = 300.0f; over.bGain[1] = -7.0f; over.bQ[1] = 3.0f;
    auto r4 = run (s1, over);                         report ("S1 peak: fixed + HPF 400Hz", r4);
    expect (r0.valid && r1.valid, "analysis valid");
    expect (r1.score > 95.0f, "exact inverse should score > 95");
    expect (r2.score > r0.score + 20.0f, "close fix should beat untouched by 20");
    expect (r3.score < r2.score, "wrong frequency should score below close fix");
    expect (r4.score < r1.score - 20.0f && r4.overDb > 2.0f, "over-cut must be penalised");

    // --- Stage 1: hum 50 Hz ×4
    DirtSpec h; h.stage = 1;
    h.items[0].type = DirtType::Hum; h.items[0].freq = 50.0f; h.items[0].q = 4.0f; h.items[0].gainDb = -13.0f;
    auto h0 = run (h, none);                          report ("Hum 50Hz: untouched", h0);
    ChainParams notch;
    for (int k = 0; k < 4; ++k) { notch.bOn[(size_t) k] = true; notch.bFreq[(size_t) k] = 50.0f * (k + 1); notch.bGain[(size_t) k] = -20.0f; notch.bQ[(size_t) k] = 100.0f; }
    auto h1 = run (h, notch);                         report ("Hum 50Hz: 4 notches", h1);
    for (int k = 0; k < 12; ++k) std::printf ("   band %6.0fHz err %+5.1f %s\n", scoreBandCentre (k), h1.bandErr[(size_t) k], h1.dirtBand[(size_t) k] ? "*" : "");
    for (int v = 1; v < 5; ++v) { auto a = run (h, none, v, 8.0), b = run (h, notch, v, 8.0); std::printf ("   var%d hum untouched %.1f -> notched %.1f (over %.1f)\n", v, a.score, b.score, b.overDb); }
    expect (h1.score > h0.score + 15.0f, "notches should fix hum");

    // --- Stage 0: rumble 40 Hz
    DirtSpec s0; s0.stage = 0;
    s0.items[0].type = DirtType::Rumble; s0.items[0].freq = 40.0f; s0.items[0].gainDb = -10.0f;
    auto g0 = run (s0, none);                         report ("Rumble: untouched", g0);
    ChainParams hp; hp.hpfOn = true; hp.hpfFreq = 35.0f; hp.hpfSlope = 3;
    auto g1 = run (s0, hp);                           report ("Rumble: HPF 35Hz 48dB", g1);
    for (float f : { 40.0f, 50.0f, 60.0f, 80.0f })
    {
        ChainParams h2; h2.hpfOn = true; h2.hpfFreq = f; h2.hpfSlope = 2;
        auto k = run (s0, h2, 0, 8.0); char nm[64]; std::snprintf (nm, sizeof nm, "Rumble: HPF %.0f 24dB", f); report (nm, k);
    }
    ChainParams hpHigh = hp; hpHigh.hpfFreq = 250.0f;
    auto g2 = run (s0, hpHigh);                       report ("Rumble: HPF 250Hz 48dB (too high)", g2);
    expect (g1.score > g0.score + 15.0f, "HPF should fix rumble");
    expect (g2.score < g1.score, "too-high HPF should score lower");

    // --- Stage 0: hiss 10 kHz
    DirtSpec hs; hs.stage = 0;
    hs.items[0].type = DirtType::Hiss; hs.items[0].freq = 15000.0f; hs.items[0].gainDb = -15.0f;
    auto k0 = run (hs, none);                         report ("Hiss: untouched", k0);
    float bestLp = 0;
    for (float f : { 11000.0f, 13000.0f, 14000.0f, 15000.0f, 17000.0f })
        for (int sl : { 1, 2 })
        {
            ChainParams lp; lp.lpfOn = true; lp.lpfFreq = f; lp.lpfSlope = sl;
            auto k = run (hs, lp, 0, 8.0);
            char nm[64]; std::snprintf (nm, sizeof nm, "Hiss: LPF %.0f slope%d", f, sl); report (nm, k);
            bestLp = std::max (bestLp, k.score);
        }
    expect (k0.score < 70.0f, "hiss should be measurable");
    expect (bestLp > k0.score + 10.0f, "some LPF should improve hiss");

    // ===== Mission calibration (ReduceNoise) =====
    std::printf ("\n== rumble missions (seeds 1..3, edge printed) ==\n");
    for (uint32_t seed = 1; seed <= 3; ++seed)
    {
        auto sp = makeMissionDirt (7, seed); // 2-1 rumble
        std::printf (" rumble edge %.1f Hz level %.1f dB\n", sp.items[0].freq, sp.items[0].gainDb);
        for (int sl : { 1, 2, 3 })
            for (float k : { 0.6f, 0.8f, 1.0f, 1.25f, 1.6f })
            {
                ChainParams h2; h2.hpfOn = true; h2.hpfSlope = sl; h2.hpfFreq = sp.items[0].freq * k;
                run (sp, h2, (int) seed % 5, 6.0);
                char nm[80]; std::snprintf (nm, sizeof nm, "HPF %d dB/oct @ %.0f Hz (x%.2f)", 6 << sl, h2.hpfFreq, k); noiseReport (nm);
            }
        for (float g : { -6.0f, -12.0f, -18.0f })
            for (float q : { 0.7f, 1.5f })
            {
                ChainParams bp; bp.bOn[0] = true; bp.bFreq[0] = sp.items[0].freq * 0.7f; bp.bGain[0] = g; bp.bQ[0] = q;
                run (sp, bp, (int) seed % 5, 6.0);
                char nm[80]; std::snprintf (nm, sizeof nm, "Bell %.0f Hz %.0f dB Q%.1f", bp.bFreq[0], g, q); noiseReport (nm);
            }
        {
            ChainParams b3; for (int k = 0; k < 3; ++k) { b3.bOn[(size_t) k] = true; b3.bQ[(size_t) k] = 1.4f; b3.bGain[(size_t) k] = -15.0f; }
            b3.bFreq[0] = 20.0f; b3.bFreq[1] = sp.items[0].freq * 0.55f; b3.bFreq[2] = sp.items[0].freq * 0.85f;
            run (sp, b3, (int) seed % 5, 6.0); noiseReport ("3 bells -15 dB Q1.4");
        }
    }
    std::printf ("\n== hum missions ==\n");
    for (uint32_t seed = 1; seed <= 2; ++seed)
    {
        auto sp = makeMissionDirt (9, seed); // 2-3 hum
        const int nh = (int) sp.items[0].q;
        std::printf (" hum %.0f Hz x%d level %.1f dB\n", sp.items[0].freq, nh, sp.items[0].gainDb);
        ChainParams all; for (int k = 0; k < nh; ++k) { all.bOn[(size_t) k] = true; all.bFreq[(size_t) k] = sp.items[0].freq * (k + 1); all.bGain[(size_t) k] = -20.0f; all.bQ[(size_t) k] = 90.0f; }
        run (sp, all, 0, 6.0); noiseReport ("notch per harmonic -20 dB Q90");
        ChainParams one; one.bOn[0] = true; one.bFreq[0] = sp.items[0].freq; one.bGain[0] = -24.0f; one.bQ[0] = 90.0f;
        run (sp, one, 0, 6.0); noiseReport ("one notch (fundamental) -24 Q90");
        for (float f : { 80.0f, 150.0f, 300.0f })
        { ChainParams h2; h2.hpfOn = true; h2.hpfSlope = 3; h2.hpfFreq = f; run (sp, h2, 0, 6.0); char nm[64]; std::snprintf (nm, sizeof nm, "low cut 48 @ %.0f", f); noiseReport (nm); }
    }
    std::printf ("\n== HF noise ==\n");
    {
        auto sp = makeMissionDirt (3, 3);
        std::printf (" hf edge %.0f level %.1f\n", sp.items[0].freq, sp.items[0].gainDb);
        for (int sl : { 1, 2, 3 }) for (float k : { 0.7f, 0.85f, 1.0f })
        { ChainParams l2; l2.lpfOn = true; l2.lpfSlope = sl; l2.lpfFreq = sp.items[0].freq * k; run (sp, l2, 0, 6.0); char nm[64]; std::snprintf (nm, sizeof nm, "LPF %d @ %.0f", 6 << sl, l2.lpfFreq); noiseReport (nm); }
    }

    dynCalib();

    // ===== Meter quiz verification: clean vs dirty deltas =====
    std::printf ("\n== meter deltas (Dirty - Clean) ==\n");
    for (int mi : { 0, 1 })
        for (uint32_t seed = 1; seed <= 3; ++seed)
            for (int var : { 0, 2 })
            {
                auto sp = makeMissionDirt (mi, seed);
                const double fs = 48000.0; const int blk = 512;
                StemSynth demo; demo.prepare (fs); demo.setVariation (var);
                DirtEngine dirt; dirt.prepare (fs); dirt.apply (sp);
                jpk::MeterBank mb; mb.prepare (fs);
                juce::AudioBuffer<float> buf (2, blk), clean (2, blk);
                std::array<double, jpk::kNumMeterKinds> sumC {}, sumD {}; int cnt = 0;
                for (int b = 0; b < (int) (10.0 * fs / blk); ++b)
                {
                    float L[4], R[4];
                    for (int i = 0; i < blk; ++i) { demo.getSampleFrame (i, L, R); buf.setSample (0, i, 0.7f * (L[0] + L[1] + L[2] + L[3])); buf.setSample (1, i, 0.7f * (R[0] + R[1] + R[2] + R[3])); }
                    demo.advance (blk);
                    clean.makeCopyOf (buf); dirt.process (buf);
                    const juce::AudioBuffer<float>* bufs[3] { &clean, &buf, &buf };
                    mb.process (bufs, 2, blk, -18.0);
                    if (b > 200)
                    {
                        for (int k = 0; k < jpk::kNumMeterKinds; ++k) { sumC[(size_t) k] += mb.get (0, k); sumD[(size_t) k] += mb.get (1, k); }
                        ++cnt;
                    }
                }
                std::printf (" %s seed%u var%d:", missionAt (mi).code, seed, var);
                const char* nm[jpk::kNumMeterKinds] { "Peak", "RMS", "VU", "LUFS-M", "LUFS-S", "LUFS-I", "<40", ">14k" };
                for (int k = 0; k < jpk::kNumMeterKinds; ++k) std::printf (" %s %+5.1f", nm[k], (sumD[(size_t) k] - sumC[(size_t) k]) / cnt);
                std::printf ("\n");
            }

    // --- random challenges, untouched: sanity of 'before' score range
    for (int i = 0; i < 4; ++i)
    {
        auto c = makeChallenge (i % 2, (uint32_t) (1234 + i));
        auto rc = run (c, none, i % 5, 8.0);
        std::printf ("random st%d seed%d items=%d  ", c.stage, 1234 + i, c.count()); report ("untouched", rc);
    }

    std::printf (fails == 0 ? "ALL PASS\n" : "%d FAIL(S)\n", fails);
    return fails == 0 ? 0 : 1;
}
