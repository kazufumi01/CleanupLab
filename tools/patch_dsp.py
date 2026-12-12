p = 'Source/CleanDSP.h'; s = open(p).read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a[:70]
    s = s.replace(a, b, 1)

rep('''#include <atomic>

namespace cl
{
static constexpr double kPi = 3.14159265358979323846;''', '''#include <atomic>
#include "ResonanceSuppressor.h"

// Two plugins are built from this source: Cleanup Lab (static tools, CL_DYNAMIC=0)
// and Dynamic Cleanup Lab (dynamic EQ, gate, resonance suppressor, CL_DYNAMIC=1).
#ifndef CL_DYNAMIC
 #define CL_DYNAMIC 0
#endif

namespace cl
{
static constexpr bool kDynamicEdition = CL_DYNAMIC != 0;
static constexpr double kPi = 3.14159265358979323846;''')

rep('enum class DirtType : int { None = 0, Rumble, Hiss, Peak, Hum, DynPeak, Bleed };',
    'enum class DirtType : int { None = 0, Rumble, Hiss, Peak, Hum, DynPeak, Bleed, MovingRes };')
rep('''    int category = 0;       // Peak category: 0 mud, 1 boxy, 2 nasal, 3 harsh
};''', '''    int category = 0;       // Peak category: 0 mud, 1 boxy, 2 nasal, 3 harsh / MovingRes: number of resonances
    // MovingRes: freq = lower edge of the area (the resonances wander over freq … freq × 3.5), q = Q, gainDb = boost
};''')

rep('''        humPhase = 0.0;
        apply (spec);
    }''', '''        humPhase = 0.0;
        for (auto& m : mov) { m.f = m.target = 2000.0; m.timer = 0; m.pk.reset(); }
        apply (spec);
    }''')
rep('''            else if (it.type == DirtType::Bleed)  { noiseFilt[(size_t) i].set (fs, it.freq, 1, true);  noiseNorm[(size_t) i] = 1.0f / (float) std::sqrt (std::max (0.05, 1.0 - 2.0 * it.freq / fs)); }
        }
    }''', '''            else if (it.type == DirtType::Bleed)  { noiseFilt[(size_t) i].set (fs, it.freq, 1, true);  noiseNorm[(size_t) i] = 1.0f / (float) std::sqrt (std::max (0.05, 1.0 - 2.0 * it.freq / fs)); }
            else if (it.type == DirtType::MovingRes)
            {
                movRng.setSeed ((juce::int64) spec.seed * 7919 + 17);
                for (int k = 0; k < kMaxMov; ++k)
                {
                    auto& m = mov[(size_t) k];
                    m.f = m.target = it.freq * std::pow (3.5, (k + 0.5) / std::max (1, it.category));
                    m.timer = 0; m.pk.reset();
                }
            }
        }
    }''')
rep('''            for (int c = 0; c < nCh; ++c)
            {
                float v = buf.getSample (c, i);
                for (int d = 0; d < kMaxDirt; ++d)
                    if (spec.items[(size_t) d].type == DirtType::Peak || spec.items[(size_t) d].type == DirtType::DynPeak) v = peaks[(size_t) d].process (c, v);''',
'''            // moving resonances: narrow boosts that jump to a new pitch every 0.3–0.9 s and glide there (≈30 ms)
            int nMov = 0;
            for (const auto& it : spec.items)
                if (it.type == DirtType::MovingRes)
                {
                    nMov = juce::jlimit (1, kMaxMov, it.category);
                    if ((movCount & 31) == 0)
                        for (int k = 0; k < nMov; ++k)
                        {
                            auto& m = mov[(size_t) k];
                            if ((m.timer -= 32) <= 0)
                            {
                                // each resonance keeps to its own part of the area, so they never sit on top of each other
                                const double lo = it.freq * std::pow (3.5, (double) k / nMov), hi = it.freq * std::pow (3.5, (double) (k + 1) / nMov);
                                m.target = lo * std::pow (hi / lo, movRng.nextDouble());
                                m.timer = (int) (fs * (0.3 + 0.6 * movRng.nextDouble()));
                            }
                            m.f *= std::pow (m.target / m.f, 1.0 - std::exp (-32.0 / (0.03 * fs)));
                            m.pk.k = rbjPeak (fs, m.f, it.q, it.gainDb);
                        }
                    break;
                }
            ++movCount;

            for (int c = 0; c < nCh; ++c)
            {
                float v = buf.getSample (c, i);
                for (int k = 0; k < nMov; ++k) v = mov[(size_t) k].pk.process (c, v);
                for (int d = 0; d < kMaxDirt; ++d)
                    if (spec.items[(size_t) d].type == DirtType::Peak || spec.items[(size_t) d].type == DirtType::DynPeak) v = peaks[(size_t) d].process (c, v);''')
rep('''    uint32_t dynCount = 0;
    juce::Random rng { 0x5eed };
};''', '''    uint32_t dynCount = 0, movCount = 0;
    juce::Random rng { 0x5eed };
    static constexpr int kMaxMov = 4;
    struct Mov { double f = 2000.0, target = 2000.0; int timer = 0; Biquad pk; };
    std::array<Mov, kMaxMov> mov;
    juce::Random movRng { 1 };
};''')

rep('''    Gate gate {};                // ratio ≥ 20 behaves as a gate, lower ratios as a downward expander
};''', '''    Gate gate {};                // ratio ≥ 20 behaves as a gate, lower ratios as a downward expander
    jpk::ResoParams reso {};     // resonance suppressor (Dynamic Cleanup Lab), after the chain
};''')

s += '''
namespace cl
{
//==============================================================================
/** Moving resonances: compares Processed with Clean frame by frame (STFT 2048, hop 1024, 1/6 oct bands).
    excess  = how far Processed still sits above Clean (the resonance that is left)
    deficit = how far Processed sits below Clean (over-cut: music that was removed)
    Accumulated over a decaying ≈3 s window. Audio thread writes, message thread reads. */
class ResoMeasure
{
public:
    static constexpr int kOrder = 11, kN = 1 << kOrder, kHop = kN / 2, kMaxBands = 40;
    ResoMeasure() : fft (kOrder)
    {
        win.resize (kN);
        for (int i = 0; i < kN; ++i) win[(size_t) i] = 0.5f - 0.5f * (float) std::cos (2.0 * kPi * i / kN);
        for (auto& b : ring) b.assign (kN, 0.0f);
        work.assign (kN * 2, 0.0f);
    }
    void prepare (double sampleRate) { fs = sampleRate; decay = std::exp (-(double) kHop / fs / 3.0); setBand (bandLo, bandHi); requestReset(); }
    void setBand (float lo, float hi)
    {
        bandLo = lo; bandHi = hi;
        nb = 0;
        const double df = fs / kN, step = std::pow (2.0, 1.0 / 6.0);
        for (double f = lo; f < hi && nb < kMaxBands; f *= step)
        {
            const double f2 = std::min ((double) hi, f * step);
            edges[(size_t) nb] = { std::max (1, (int) std::ceil (f / df)), std::max (1, (int) std::floor (f2 / df)) };
            if (edges[(size_t) nb].second >= edges[(size_t) nb].first) ++nb;
        }
    }
    void requestReset() { resetFlag = true; }

    void process (const float* clean, const float* dirty, const float* proc, int n)
    {
        if (resetFlag.exchange (false)) { for (auto* a : { &aN, &aExD, &aExP, &aDef }) a->store (0.0); pos = 0; fill = 0; for (auto& b : ring) std::fill (b.begin(), b.end(), 0.0f); }
        for (int i = 0; i < n; ++i)
        {
            ring[0][(size_t) pos] = clean[i]; ring[1][(size_t) pos] = dirty[i]; ring[2][(size_t) pos] = proc[i];
            pos = (pos + 1) % kN;
            if (++fill >= kHop) { fill = 0; frame(); }
        }
    }

    struct Result { bool valid = false; float remainPct = 100.0f, excessDirtyDb = 0, excessDb = 0, overcutDb = 0; };
    Result read() const
    {
        Result r;
        const double nn = aN.load();
        if (nn > 1.0)
        {
            r.excessDirtyDb = (float) (aExD.load() / nn);
            r.excessDb = (float) (aExP.load() / nn);
            r.overcutDb = (float) (aDef.load() / nn);
            r.remainPct = r.excessDirtyDb > 0.05f ? 100.0f * r.excessDb / r.excessDirtyDb : 0.0f;
        }
        r.valid = nb > 0 && nn >= 40.0 * nb && r.excessDirtyDb > 0.05f;   // ≈ 40 frames (≈ 0.9 s) of material
        return r;
    }

private:
    void frame()
    {
        std::array<std::array<double, kMaxBands>, 3> lv {};
        double tot = 0.0;
        for (int s = 0; s < 3; ++s)
        {
            for (int i = 0; i < kN; ++i) work[(size_t) i] = ring[(size_t) s][(size_t) ((pos + i) % kN)] * win[(size_t) i];
            std::fill (work.begin() + kN, work.end(), 0.0f);
            fft.performFrequencyOnlyForwardTransform (work.data(), true);
            for (int b = 0; b < nb; ++b)
            {
                double e = 0.0;
                for (int k = edges[(size_t) b].first; k <= edges[(size_t) b].second; ++k) e += (double) work[(size_t) k] * work[(size_t) k];
                lv[(size_t) s][(size_t) b] = 10.0 * std::log10 (e / ((double) kN * kN) + 1.0e-14);
                if (s == 0) tot += e;
            }
        }
        for (auto* a : { &aN, &aExD, &aExP, &aDef }) a->store (a->load() * decay);
        if (10.0 * std::log10 (tot / ((double) kN * kN) + 1.0e-14) < -75.0) return;   // silence: nothing to judge
        double exD = 0, exP = 0, def = 0;
        for (int b = 0; b < nb; ++b)
        {
            const double c = lv[0][(size_t) b], d = lv[1][(size_t) b], p = lv[2][(size_t) b];
            exD += std::max (0.0, d - c); exP += std::max (0.0, p - c); def += std::max (0.0, c - p);
        }
        aN.store (aN.load() + nb); aExD.store (aExD.load() + exD); aExP.store (aExP.load() + exP); aDef.store (aDef.load() + def);
    }

    juce::dsp::FFT fft;
    double fs = 48000.0, decay = 0.99;
    float bandLo = 1000.0f, bandHi = 8000.0f;
    int nb = 0, pos = 0, fill = 0;
    std::array<std::pair<int, int>, kMaxBands> edges {};
    std::vector<float> win, work;
    std::array<std::vector<float>, 3> ring;
    std::atomic<bool> resetFlag { true };
    std::atomic<double> aN { 0 }, aExD { 0 }, aExP { 0 }, aDef { 0 };
};

/** Fixed delay (Dynamic Cleanup Lab: aligns the reference signals with the suppressor's latency). */
struct FixedDelay
{
    void prepare (int len) { buf.assign ((size_t) std::max (1, len), 0.0f); pos = 0; }
    void process (float* x, int n)
    {
        if (buf.size() <= 1) return;
        for (int i = 0; i < n; ++i) { const float v = buf[(size_t) pos]; buf[(size_t) pos] = x[i]; x[i] = v; if (++pos == (int) buf.size()) pos = 0; }
    }
    std::vector<float> buf; int pos = 0;
};
} // namespace cl
'''
open(p, 'w').write(s)
print('ok')
