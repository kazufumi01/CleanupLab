// Cleanup Lab — offline DSP/scoring test (no plugin wrapper).
#include <juce_dsp/juce_dsp.h>
#include "CleanDSP.h"
#include "Analyzer.h"
#include "StemSynth.h"
#include <cstdio>

using namespace cl;

static ScoreResult run (const DirtSpec& spec, const ChainParams& p, int var = 0, double seconds = 12.0)
{
    const double fs = 48000.0; const int blk = 512;
    StemSynth demo; demo.prepare (fs); demo.setVariation (var);
    DirtEngine dirt; dirt.prepare (fs); dirt.apply (spec);
    CleanChain chain; chain.prepare (fs);
    Analyzer an; an.setSampleRate (fs); an.reset();
    juce::AudioBuffer<float> buf (2, blk), clean (2, blk), dirty (2, blk);
    std::vector<float> mx (blk), md (blk), my (blk);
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
        dirt.process (buf);
        dirty.makeCopyOf (buf);
        chain.process (buf, p);
        for (int i = 0; i < blk; ++i)
        {
            mx[(size_t) i] = 0.5f * (clean.getSample (0, i) + clean.getSample (1, i));
            md[(size_t) i] = 0.5f * (dirty.getSample (0, i) + dirty.getSample (1, i));
            my[(size_t) i] = 0.5f * (buf.getSample (0, i) + buf.getSample (1, i));
        }
        an.push (mx.data(), md.data(), my.data(), blk);
        if (b % 8 == 0) an.pull();
    }
    an.pull();
    if (std::getenv ("CL_DBG"))
        for (double f : { 50.0, 75.0, 100.0, 150.0, 200.0, 1000.0 })
            std::printf ("   %6.0fHz  C=%6.1f D=%6.1f P=%6.1f\n", f, an.displayDb (kClean, f), an.displayDb (kDirty, f), an.displayDb (kProc, f));
    return an.computeScore (spec);
}

static void report (const char* name, const ScoreResult& r)
{
    std::printf ("%-34s valid=%d t=%.1fs before=%5.1f score=%5.1f residual=%4.1fdB over=%4.1fdB\n",
                 name, (int) r.valid, r.analysedSeconds, r.beforeScore, r.score, r.residualDb, r.overDb);
}

int main()
{
    int fails = 0;
    auto expect = [&] (bool ok, const char* what) { if (! ok) { std::printf ("  FAIL: %s\n", what); ++fails; } };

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
