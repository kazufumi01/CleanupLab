#pragma once
// Cleanup Lab — DSP building blocks (biquads, pass filters, dirt engine, user cleanup chain)
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <complex>
#include <atomic>
#include "ResonanceSuppressor.h"

// Two plugins are built from this source: Cleanup Lab (static tools, CL_DYNAMIC=0)
// and Dynamic Cleanup Lab (dynamic EQ, gate, resonance suppressor, CL_DYNAMIC=1).
#ifndef CL_DYNAMIC
 #define CL_DYNAMIC 0
#endif

namespace cl
{
static constexpr bool kDynamicEdition = CL_DYNAMIC != 0;
static constexpr double kPi = 3.14159265358979323846;

//==============================================================================
struct Coeffs { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

inline Coeffs rbjPeak (double fs, double f, double q, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * kPi * juce::jlimit (5.0, fs * 0.49, f) / fs;
    const double al = std::sin (w) / (2.0 * q);
    const double c = std::cos (w);
    const double a0 = 1.0 + al / A;
    Coeffs k;
    k.b0 = (1.0 + al * A) / a0; k.b1 = (-2.0 * c) / a0; k.b2 = (1.0 - al * A) / a0;
    k.a1 = (-2.0 * c) / a0;     k.a2 = (1.0 - al / A) / a0;
    return k;
}

inline Coeffs rbjPass (double fs, double f, double q, bool highPass)
{
    const double w = 2.0 * kPi * juce::jlimit (5.0, fs * 0.49, f) / fs;
    const double al = std::sin (w) / (2.0 * q);
    const double c = std::cos (w);
    const double a0 = 1.0 + al;
    Coeffs k;
    if (highPass) { k.b0 = (1.0 + c) / 2.0 / a0; k.b1 = -(1.0 + c) / a0; k.b2 = k.b0; }
    else          { k.b0 = (1.0 - c) / 2.0 / a0; k.b1 =  (1.0 - c) / a0; k.b2 = k.b0; }
    k.a1 = (-2.0 * c) / a0; k.a2 = (1.0 - al) / a0;
    return k;
}

inline Coeffs firstOrderPass (double fs, double f, bool highPass)
{
    const double K = std::tan (kPi * juce::jlimit (5.0, fs * 0.49, f) / fs);
    const double a0 = K + 1.0;
    Coeffs k;
    if (highPass) { k.b0 = 1.0 / a0; k.b1 = -1.0 / a0; }
    else          { k.b0 = K / a0;   k.b1 = K / a0; }
    k.b2 = 0.0; k.a1 = (K - 1.0) / a0; k.a2 = 0.0;
    return k;
}

inline Coeffs rbjBandPass (double fs, double f, double q)   // constant 0 dB peak gain
{
    const double w = 2.0 * kPi * juce::jlimit (5.0, fs * 0.49, f) / fs;
    const double al = std::sin (w) / (2.0 * q), c = std::cos (w), a0 = 1.0 + al;
    Coeffs k; k.b0 = al / a0; k.b1 = 0.0; k.b2 = -al / a0; k.a1 = (-2.0 * c) / a0; k.a2 = (1.0 - al) / a0;
    return k;
}

inline Coeffs rbjHighShelf (double fs, double f, double gainDb)   // S = 1
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * kPi * juce::jlimit (5.0, fs * 0.49, f) / fs;
    const double c = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), sq = 2.0 * std::sqrt (A) * al;
    const double a0 = (A + 1) - (A - 1) * c + sq;
    Coeffs k;
    k.b0 = A * ((A + 1) + (A - 1) * c + sq) / a0;
    k.b1 = -2.0 * A * ((A - 1) + (A + 1) * c) / a0;
    k.b2 = A * ((A + 1) + (A - 1) * c - sq) / a0;
    k.a1 = 2.0 * ((A - 1) - (A + 1) * c) / a0;
    k.a2 = ((A + 1) - (A - 1) * c - sq) / a0;
    return k;
}

/** Magnitude (linear) of a biquad at frequency f. */
inline double magnitude (const Coeffs& k, double fs, double f)
{
    const double w = 2.0 * kPi * f / fs;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
    const auto num = k.b0 + k.b1 * z1 + k.b2 * z2;
    const auto den = 1.0 + k.a1 * z1 + k.a2 * z2;
    return std::abs (num / den);
}

//==============================================================================
/** Stereo TDF-II biquad. */
struct Biquad
{
    Coeffs k;
    double s1[2] { 0, 0 }, s2[2] { 0, 0 };
    void reset() { s1[0] = s1[1] = s2[0] = s2[1] = 0.0; }
    inline float process (int ch, float xf) noexcept
    {
        const double x = xf;
        const double y = k.b0 * x + s1[ch];
        s1[ch] = k.b1 * x - k.a1 * y + s2[ch];
        s2[ch] = k.b2 * x - k.a2 * y;
        return (float) y;
    }
};

//==============================================================================
/** Butterworth HPF/LPF with 6/12/24/48 dB/oct slopes (slopeIdx 0..3). */
struct PassFilter
{
    std::array<Biquad, 4> st;
    int numStages = 0;

    static int stagesFor (int slopeIdx) { static const int n[4] = { 1, 1, 2, 4 }; return n[juce::jlimit (0, 3, slopeIdx)]; }

    static Coeffs stageCoeffs (double fs, double f, int slopeIdx, int i, bool hp)
    {
        static const double q4[2] = { 0.54119610, 1.30656296 };
        static const double q8[4] = { 0.50979558, 0.60134489, 0.89997622, 2.56291545 };
        switch (juce::jlimit (0, 3, slopeIdx))
        {
            case 0:  return firstOrderPass (fs, f, hp);
            case 1:  return rbjPass (fs, f, 0.70710678, hp);
            case 2:  return rbjPass (fs, f, q4[i], hp);
            default: return rbjPass (fs, f, q8[i], hp);
        }
    }

    void set (double fs, double f, int slopeIdx, bool hp)
    {
        const int n = stagesFor (slopeIdx);
        if (n != numStages) { for (auto& b : st) b.reset(); numStages = n; }
        for (int i = 0; i < n; ++i) st[(size_t) i].k = stageCoeffs (fs, f, slopeIdx, i, hp);
    }

    static double magnitudeAt (double fs, double fc, int slopeIdx, bool hp, double f)
    {
        double m = 1.0;
        for (int i = 0; i < stagesFor (slopeIdx); ++i) m *= magnitude (stageCoeffs (fs, fc, slopeIdx, i, hp), fs, f);
        return m;
    }

    inline float process (int ch, float x) noexcept
    {
        for (int i = 0; i < numStages; ++i) x = st[(size_t) i].process (ch, x);
        return x;
    }
    void reset() { for (auto& b : st) b.reset(); }
};

//==============================================================================
// Dirt (the problems injected into the clean signal)
enum class DirtType : int { None = 0, Rumble, Hiss, Peak, Hum, DynPeak, Bleed, MovingRes };

struct DirtItem
{
    DirtType type = DirtType::None;
    float freq = 1000.0f;   // Rumble: upper edge / Hiss: lower edge / Peak: centre / Hum: fundamental (50 or 60)
    float gainDb = 0.0f;    // Peak/DynPeak: (max) boost dB / noises & hum: level relative to programme RMS (dB)
    float q = 1.0f;         // Peak: Q / Hum: number of harmonics
    int category = 0;       // Peak category: 0 mud, 1 boxy, 2 nasal, 3 harsh / MovingRes: number of resonances
    // MovingRes: freq = lower edge of the area (the resonances wander over freq … freq × 3.5), q = Q, gainDb = boost
};

static constexpr int kMaxDirt = 4;
struct DirtSpec
{
    std::array<DirtItem, kMaxDirt> items {};
    int stage = 1;
    uint32_t seed = 0;
    int count() const { int n = 0; for (auto& i : items) if (i.type != DirtType::None) ++n; return n; }
};

/** Applies a DirtSpec to the clean signal. Additive noises/hum follow the programme level slowly
    (≈2 s) so the problem stays audible on any material. */
class DirtEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        envCoef = std::exp (-1.0 / (2.0 * fs));
        slowCoef = std::exp (-1.0 / (10.0 * fs));
        env = 0.0; slowEnv = 0.0;
        for (auto& p : peaks) p.reset();
        for (auto& f : noiseFilt) f.reset();
        for (auto& b : dynSc) b.reset();
        dynEnv.fill (0.0); dynSlowDb.fill (-60.0); dynAct.fill (0.0f);
        humPhase = 0.0;
        for (auto& m : mov) { m.f = m.target = 2000.0; m.timer = 0; m.pk.reset(); }
        apply (spec);
    }

    void apply (const DirtSpec& s)
    {
        spec = s;
        for (int i = 0; i < kMaxDirt; ++i)
        {
            const auto& it = spec.items[(size_t) i];
            if (it.type == DirtType::Peak) peaks[(size_t) i].k = rbjPeak (fs, it.freq, it.q, it.gainDb);
            else if (it.type == DirtType::DynPeak) { peaks[(size_t) i].k = rbjPeak (fs, it.freq, it.q, 0.0); dynSc[(size_t) i].k = rbjBandPass (fs, it.freq, std::max (1.0f, it.q)); }
            else if (it.type == DirtType::Rumble) { noiseFilt[(size_t) i].set (fs, it.freq, 3, false); noiseNorm[(size_t) i] = 1.0f / (float) std::sqrt (2.0 * it.freq / fs); }
            else if (it.type == DirtType::Hiss)   { noiseFilt[(size_t) i].set (fs, it.freq, 1, true);  noiseNorm[(size_t) i] = 1.0f / (float) std::sqrt (std::max (0.05, 1.0 - 2.0 * it.freq / fs)); }
            else if (it.type == DirtType::Bleed)  { noiseFilt[(size_t) i].set (fs, it.freq, 1, true);  noiseNorm[(size_t) i] = 1.0f / (float) std::sqrt (std::max (0.05, 1.0 - 2.0 * it.freq / fs)); }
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
    }

    const DirtSpec& current() const { return spec; }

    /** In-place: buf holds the clean signal on entry, the dirty signal on exit.
        If noiseOut is given, the additive part (noise + hum) alone is written there (for measuring its reduction). */
    void process (juce::AudioBuffer<float>& buf, juce::AudioBuffer<float>* noiseOut = nullptr, float* activityOut = nullptr)
    {
        const int nCh = std::min (2, buf.getNumChannels()), n = buf.getNumSamples();
        const double atk = 1.0 - std::exp (-1.0 / (0.003 * fs)), rel = 1.0 - std::exp (-1.0 / (0.08 * fs));
        const double slow = 1.0 - std::exp (-1.0 / (2.0 * fs));
        for (int i = 0; i < n; ++i)
        {
            // dynamic problems: a boost that only appears when its band gets louder than usual
            float actMax = 0.0f;
            {
                double m = 0.0;
                for (int c = 0; c < nCh; ++c) m += buf.getSample (c, i);
                m /= std::max (1, nCh);
                for (int d = 0; d < kMaxDirt; ++d)
                {
                    const auto& it = spec.items[(size_t) d];
                    if (it.type != DirtType::DynPeak) continue;
                    const double a = std::abs ((double) dynSc[(size_t) d].process (0, (float) m));
                    auto& e = dynEnv[(size_t) d];
                    e += (a > e ? atk : rel) * (a - e);
                    const double eDb = 20.0 * std::log10 (e + 1.0e-9);
                    if (eDb > -70.0) dynSlowDb[(size_t) d] += slow * (eDb - dynSlowDb[(size_t) d]);
                    const float act = (float) juce::jlimit (0.0, 1.0, (eDb - dynSlowDb[(size_t) d] - 3.0) / 6.0);
                    dynAct[(size_t) d] = act;
                    actMax = std::max (actMax, act);
                    if ((dynCount & 15) == 0) peaks[(size_t) d].k = rbjPeak (fs, it.freq, it.q, it.gainDb * act);
                }
                ++dynCount;
                if (activityOut != nullptr) activityOut[i] = actMax;
            }

            // programme level follower (mono power)
            double p = 0.0;
            for (int c = 0; c < nCh; ++c) { const double v = buf.getSample (c, i); p += v * v; }
            p /= std::max (1, nCh);
            env = envCoef * env + (1.0 - envCoef) * p;
            slowEnv = slowCoef * slowEnv + (1.0 - slowCoef) * p;
            const float progRms = (float) std::sqrt (env + 1.0e-12);
            const float slowRms = (float) std::sqrt (slowEnv + 1.0e-12);

            float add[2] { 0.0f, 0.0f };
            for (int d = 0; d < kMaxDirt; ++d)
            {
                const auto& it = spec.items[(size_t) d];
                const float lvl = progRms * juce::Decibels::decibelsToGain (it.gainDb);
                if (it.type == DirtType::Rumble)
                {
                    const float w = noiseFilt[(size_t) d].process (0, rng.nextFloat() * 2.0f - 1.0f) * noiseNorm[(size_t) d] * 1.732f;
                    add[0] += w * lvl; add[1] += w * lvl;
                }
                else if (it.type == DirtType::Hiss)
                {
                    for (int c = 0; c < 2; ++c)
                        add[c] += noiseFilt[(size_t) d].process (c, rng.nextFloat() * 2.0f - 1.0f) * noiseNorm[(size_t) d] * 1.732f * lvl;
                }
                else if (it.type == DirtType::Bleed)
                {
                    // steady floor (follows the programme only over ~10 s, so it stays put in the gaps)
                    const float lb = slowRms * juce::Decibels::decibelsToGain (it.gainDb);
                    for (int c = 0; c < 2; ++c)
                        add[c] += noiseFilt[(size_t) d].process (c, rng.nextFloat() * 2.0f - 1.0f) * noiseNorm[(size_t) d] * 1.732f * lb;
                }
                else if (it.type == DirtType::Hum)
                {
                    const int nh = juce::jlimit (1, 8, (int) it.q);
                    double s = 0.0, norm = 0.0;
                    for (int h = 1; h <= nh; ++h) { const double a = 1.0 / std::pow ((double) h, 0.3); s += a * std::sin (humPhase * h); norm += a * a; }
                    const float v = (float) (s / std::sqrt (norm * 0.5)) * lvl;
                    add[0] += v; add[1] += v;
                }
            }
            if (spec.items[0].type == DirtType::Hum || spec.items[1].type == DirtType::Hum
                || spec.items[2].type == DirtType::Hum || spec.items[3].type == DirtType::Hum)
            {
                double f0 = 50.0;
                for (auto& it : spec.items) if (it.type == DirtType::Hum) f0 = it.freq;
                humPhase += 2.0 * kPi * f0 / fs;
                if (humPhase > 2.0 * kPi * 1000.0) humPhase = std::fmod (humPhase, 2.0 * kPi);
            }

            // moving resonances: narrow boosts that jump to a new pitch every 0.3–0.9 s and glide there (≈30 ms)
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
                    if (spec.items[(size_t) d].type == DirtType::Peak || spec.items[(size_t) d].type == DirtType::DynPeak) v = peaks[(size_t) d].process (c, v);
                buf.setSample (c, i, v + add[c]);
                if (noiseOut != nullptr) noiseOut->setSample (c, i, add[c]);
            }
        }
    }

private:
    double fs = 48000.0, envCoef = 0.999, env = 0.0, humPhase = 0.0, slowCoef = 0.9999, slowEnv = 0.0;
    DirtSpec spec;
    std::array<Biquad, kMaxDirt> peaks;
    std::array<PassFilter, kMaxDirt> noiseFilt;
    std::array<float, kMaxDirt> noiseNorm { 1, 1, 1, 1 };
    std::array<Biquad, kMaxDirt> dynSc;
    std::array<double, kMaxDirt> dynEnv {}, dynSlowDb {};
    std::array<float, kMaxDirt> dynAct {};
    uint32_t dynCount = 0, movCount = 0;
    juce::Random rng { 0x5eed };
    static constexpr int kMaxMov = 4;
    struct Mov { double f = 2000.0, target = 2000.0; int timer = 0; Biquad pk; };
    std::array<Mov, kMaxMov> mov;
    juce::Random movRng { 1 };
};

//==============================================================================
/** Builds a random challenge for a stage (message thread). */
inline DirtSpec makeChallenge (int stage, uint32_t seed)
{
    juce::Random r ((juce::int64) seed);
    auto logUni = [&] (float lo, float hi) { return lo * std::pow (hi / lo, r.nextFloat()); };
    DirtSpec s; s.stage = stage; s.seed = seed;
    int n = 0;
    if (stage == 0)
    {
        const int pick = r.nextInt (3); // 0 rumble, 1 hiss, 2 both
        if (pick != 1) { auto& it = s.items[(size_t) n++]; it.type = DirtType::Rumble; it.freq = logUni (30.0f, 55.0f); it.gainDb = -14.0f + r.nextFloat() * 6.0f; }
        if (pick != 0) { auto& it = s.items[(size_t) n++]; it.type = DirtType::Hiss;   it.freq = logUni (14000.0f, 17000.0f); it.gainDb = -18.0f + r.nextFloat() * 6.0f; }
        return s;
    }
    // Stage 1: 1–2 resonant peaks (≥1 oct apart), 30 % chance of hum
    static const float lo[4] = { 200.0f, 500.0f,  900.0f, 2000.0f };
    static const float hi[4] = { 400.0f, 800.0f, 1500.0f, 5000.0f };
    const int nPeaks = 1 + (r.nextFloat() < 0.5f ? 1 : 0);
    int usedCat = -1;
    for (int p = 0; p < nPeaks; ++p)
    {
        int cat = r.nextInt (4);
        if (cat == usedCat || (usedCat >= 0 && std::abs (cat - usedCat) < 2)) cat = (usedCat + 2) % 4;
        usedCat = cat;
        auto& it = s.items[(size_t) n++];
        it.type = DirtType::Peak; it.category = cat;
        it.freq = logUni (lo[cat], hi[cat]);
        it.gainDb = 4.0f + r.nextFloat() * 5.0f;
        it.q = logUni (1.5f, 6.0f);
    }
    if (r.nextFloat() < 0.3f)
    {
        auto& it = s.items[(size_t) n++];
        it.type = DirtType::Hum; it.freq = r.nextBool() ? 50.0f : 60.0f;
        it.q = (float) (3 + r.nextInt (3)); it.gainDb = -16.0f + r.nextFloat() * 6.0f;
    }
    return s;
}

//==============================================================================
static constexpr int kNumBands = 6;

struct ChainParams
{
    bool hpfOn = false; float hpfFreq = 30.0f; int hpfSlope = 2;
    bool lpfOn = false; float lpfFreq = 18000.0f; int lpfSlope = 2;
    std::array<bool, kNumBands> bOn {};
    std::array<float, kNumBands> bFreq { 80.0f, 250.0f, 700.0f, 1500.0f, 3500.0f, 8000.0f };
    std::array<float, kNumBands> bGain {};
    std::array<float, kNumBands> bQ { 1, 1, 1, 1, 1, 1 };
    struct Dyn { bool on = false; int type = 0; float freq = 3000.0f, q = 2.0f, thrDb = -30.0f, ratio = 4.0f, rangeDb = 12.0f, atkMs = 5.0f, relMs = 80.0f; };
    std::array<Dyn, 2> dyn {};   // type 0: bell, 1: high shelf (de-esser)
    struct Gate { bool on = false; float thrDb = -40.0f, rangeDb = 40.0f, ratio = 20.0f, atkMs = 1.0f, holdMs = 20.0f, relMs = 100.0f; };
    Gate gate {};                // ratio ≥ 20 behaves as a gate, lower ratios as a downward expander
    jpk::ResoParams reso {};     // resonance suppressor (Dynamic Cleanup Lab), after the chain
};
static constexpr int kNumDyn = 2;

/** The user's cleanup chain: HPF → 6 bells → LPF. Coefficients follow smoothed parameters every 32 samples. */
class CleanChain
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        cur = {}; first = true;
        hpf.reset(); lpf.reset(); for (auto& b : bells) b.reset();
        for (auto& b : dynEq) b.reset();
        for (auto& b : dynSc) b.reset();
        dynEnv.fill (0.0); dynGr.fill (0.0f);
        for (auto& g : grOut) g.store (0.0f);
        gateEnv = 0.0; gateGainDb = 0.0; gateHold = 0; gateGrOut.store (0.0f);
    }

    float gateReduction() const { return gateGrOut.load(); }

    /** HPF → 6 bells → 2 dynamic bands → LPF. */
    void process (juce::AudioBuffer<float>& buf, const ChainParams& target)
    {
        const int nCh = std::min (2, buf.getNumChannels()), n = buf.getNumSamples();
        if (first) { cur = target; first = false; updateCoeffs(); }
        std::array<float, kNumDyn> grBlockMax {};
        float gateGrMax = 0.0f;
        const auto& gt = target.gate;
        const double gEnvRel = std::exp (-1.0 / (0.005 * fs));
        const double gAtk = 1.0 - std::exp (-1.0 / (std::max (0.05f, gt.atkMs) * 0.001 * fs));
        const double gRel = 1.0 - std::exp (-1.0 / (std::max (1.0f, gt.relMs) * 0.001 * fs));
        const int holdSamples = (int) (std::max (0.0f, gt.holdMs) * 0.001 * fs);
        for (int start = 0; start < n; start += kSub)
        {
            smoothToward (target);
            updateCoeffs();
            const int len = std::min (kSub, n - start);
            for (int i = 0; i < len; ++i)
            {
                float v[2] { 0.0f, 0.0f };
                float gateGain = 1.0f;
                if (gt.on)
                {
                    double pk = 0.0;
                    for (int c = 0; c < nCh; ++c) pk = std::max (pk, (double) std::abs (buf.getSample (c, start + i)));
                    gateEnv = pk > gateEnv ? pk : gateEnv * gEnvRel;
                    const double lvl = 20.0 * std::log10 (gateEnv + 1.0e-9);
                    double tgt = 0.0;
                    if (lvl >= gt.thrDb) gateHold = holdSamples;
                    else if (gateHold > 0) --gateHold;
                    else tgt = -std::min ((double) gt.rangeDb, (gt.thrDb - lvl) * (std::max (1.0f, gt.ratio) - 1.0));
                    gateGainDb += (tgt > gateGainDb ? gAtk : gRel) * (tgt - gateGainDb);
                    gateGain = (float) std::pow (10.0, gateGainDb / 20.0);
                    gateGrMax = std::max (gateGrMax, (float) -gateGainDb);
                }
                for (int c = 0; c < nCh; ++c)
                {
                    float x = buf.getSample (c, start + i) * gateGain;
                    if (cur.hpfOn) x = hpf.process (c, x);
                    for (int b = 0; b < kNumBands; ++b) if (cur.bOn[(size_t) b]) x = bells[(size_t) b].process (c, x);
                    v[c] = x;
                }
                for (int k = 0; k < kNumDyn; ++k)
                {
                    const auto& d = cur.dyn[(size_t) k];
                    if (! d.on) continue;
                    double sc = 0.0;
                    for (int c = 0; c < nCh; ++c) sc = std::max (sc, (double) std::abs (dynSc[(size_t) k].process (c, v[c])));
                    auto& e = dynEnv[(size_t) k];
                    const double coef = sc > e ? atkCoef[(size_t) k] : relCoef[(size_t) k];
                    e += coef * (sc - e);
                    const double lvl = 20.0 * std::log10 (e + 1.0e-9);
                    const double over = lvl - d.thrDb;
                    dynGr[(size_t) k] = over > 0.0 ? (float) std::min ((double) d.rangeDb, over * (1.0 - 1.0 / std::max (1.0f, d.ratio))) : 0.0f;
                    grBlockMax[(size_t) k] = std::max (grBlockMax[(size_t) k], dynGr[(size_t) k]);
                    for (int c = 0; c < nCh; ++c) v[c] = dynEq[(size_t) k].process (c, v[c]);
                }
                for (int c = 0; c < nCh; ++c)
                {
                    float x = v[c];
                    if (cur.lpfOn) x = lpf.process (c, x);
                    buf.setSample (c, start + i, x);
                }
            }
        }
        for (int k = 0; k < kNumDyn; ++k) grOut[(size_t) k].store (cur.dyn[(size_t) k].on ? grBlockMax[(size_t) k] : 0.0f);
        gateGrOut.store (gt.on ? gateGrMax : 0.0f);
        if (! gt.on) { gateGainDb = 0.0; gateEnv = 0.0; gateHold = 0; }
    }

    /** Current gain reduction of each dynamic band (dB, positive = cut). */
    float gainReduction (int k) const { return grOut[(size_t) juce::jlimit (0, kNumDyn - 1, k)].load(); }

    /** Linear magnitude of a whole chain setting (for the UI curve). gr: current dynamic cuts (dB). */
    static double magnitudeAt (const ChainParams& p, double fs, double f, const float* gr = nullptr)
    {
        double m = 1.0;
        if (p.hpfOn) m *= PassFilter::magnitudeAt (fs, p.hpfFreq, p.hpfSlope, true, f);
        if (p.lpfOn) m *= PassFilter::magnitudeAt (fs, p.lpfFreq, p.lpfSlope, false, f);
        for (int b = 0; b < kNumBands; ++b)
            if (p.bOn[(size_t) b]) m *= magnitude (rbjPeak (fs, p.bFreq[(size_t) b], p.bQ[(size_t) b], p.bGain[(size_t) b]), fs, f);
        if (gr != nullptr)
            for (int k = 0; k < kNumDyn; ++k)
                if (p.dyn[(size_t) k].on && gr[k] > 0.01f) m *= magnitude (dynCoeffs (p.dyn[(size_t) k], fs, -gr[k]), fs, f);
        return m;
    }

    static Coeffs dynCoeffs (const ChainParams::Dyn& d, double fs, double gainDb)
    {
        return d.type == 1 ? rbjHighShelf (fs, d.freq, gainDb) : rbjPeak (fs, d.freq, d.q, gainDb);
    }

private:
    static constexpr int kSub = 32;
    static void approachLog (float& v, float t, float a) { v = std::exp (std::log (v) + (std::log (t) - std::log (v)) * a); }
    static void approachLin (float& v, float t, float a) { v += (t - v) * a; }

    void smoothToward (const ChainParams& t)
    {
        const float a = 1.0f - (float) std::exp (-(double) kSub / (0.02 * fs)); // ≈20 ms
        if (t.hpfOn && ! cur.hpfOn) { hpf.reset(); cur.hpfFreq = t.hpfFreq; }
        if (t.lpfOn && ! cur.lpfOn) { lpf.reset(); cur.lpfFreq = t.lpfFreq; }
        cur.hpfOn = t.hpfOn; cur.lpfOn = t.lpfOn; cur.hpfSlope = t.hpfSlope; cur.lpfSlope = t.lpfSlope;
        approachLog (cur.hpfFreq, t.hpfFreq, a); approachLog (cur.lpfFreq, t.lpfFreq, a);
        for (size_t b = 0; b < (size_t) kNumBands; ++b)
        {
            if (t.bOn[b] && ! cur.bOn[b]) { cur.bFreq[b] = t.bFreq[b]; cur.bQ[b] = t.bQ[b]; cur.bGain[b] = 0.0f; bells[b].reset(); }
            cur.bOn[b] = t.bOn[b];
            approachLog (cur.bFreq[b], t.bFreq[b], a);
            approachLog (cur.bQ[b], t.bQ[b], a);
            approachLin (cur.bGain[b], t.bGain[b], a);
        }
        for (size_t k = 0; k < (size_t) kNumDyn; ++k)
        {
            if (t.dyn[k].on && ! cur.dyn[k].on) { dynEq[k].reset(); dynSc[k].reset(); dynEnv[k] = 0.0; }
            const float f = cur.dyn[k].freq;
            cur.dyn[k] = t.dyn[k];
            cur.dyn[k].freq = f > 0.0f ? f : t.dyn[k].freq;
            approachLog (cur.dyn[k].freq, t.dyn[k].freq, a);
        }
    }

    void updateCoeffs()
    {
        if (cur.hpfOn) hpf.set (fs, cur.hpfFreq, cur.hpfSlope, true);
        if (cur.lpfOn) lpf.set (fs, cur.lpfFreq, cur.lpfSlope, false);
        for (size_t b = 0; b < (size_t) kNumBands; ++b)
            if (cur.bOn[b]) bells[b].k = rbjPeak (fs, cur.bFreq[b], cur.bQ[b], cur.bGain[b]);
        for (size_t k = 0; k < (size_t) kNumDyn; ++k)
        {
            const auto& d = cur.dyn[k];
            if (! d.on) continue;
            dynSc[k].k = d.type == 1 ? rbjPass (fs, d.freq, 0.70710678, true) : rbjBandPass (fs, d.freq, d.q);
            dynEq[k].k = dynCoeffs (d, fs, -dynGr[k]);
            atkCoef[k] = 1.0 - std::exp (-1.0 / (std::max (0.1f, d.atkMs) * 0.001 * fs));
            relCoef[k] = 1.0 - std::exp (-1.0 / (std::max (1.0f, d.relMs) * 0.001 * fs));
        }
    }

    double fs = 48000.0;
    ChainParams cur;
    bool first = true;
    PassFilter hpf, lpf;
    std::array<Biquad, kNumBands> bells;
    std::array<Biquad, kNumDyn> dynEq, dynSc;
    std::array<double, kNumDyn> dynEnv {}, atkCoef { 0.1, 0.1 }, relCoef { 0.01, 0.01 };
    std::array<float, kNumDyn> dynGr {};
    std::array<std::atomic<float>, kNumDyn> grOut {};
    double gateEnv = 0.0, gateGainDb = 0.0;
    int gateHold = 0;
    std::atomic<float> gateGrOut { 0.0f };
};

//==============================================================================
/** Measures gating in 10 ms blocks of the clean signal: gaps (silent in the clean signal), hits (loud) and tails (in between).
    Gap: how much the noise floor dropped (Dirty vs Processed). Hits / tails: how much the programme changed (Processed vs Clean). */
class GateMeasure
{
public:
    void prepare (double sampleRate) { fs = sampleRate; blockLen = std::max (32, (int) std::round (fs * 0.01)); decay = std::exp (-0.01 / 3.0); requestReset(); }
    void requestReset() { resetFlag = true; }

    void process (const float* clean, const float* dirty, const float* proc, int n)
    {
        if (resetFlag.exchange (false))
        {
            for (auto* a : { &gapD, &gapP, &hitN, &hitSq, &tailN, &tailSq, &tailSum }) a->store (0.0);
            eC = eD = eP = 0.0; cnt = 0; maxC = 0.0;
        }
        for (int i = 0; i < n; ++i)
        {
            eC += (double) clean[i] * clean[i]; eD += (double) dirty[i] * dirty[i]; eP += (double) proc[i] * proc[i];
            if (++cnt >= blockLen)
            {
                const double c = eC / cnt, d = eD / cnt, p = eP / cnt;
                for (auto* a : { &gapD, &gapP, &hitN, &hitSq, &tailN, &tailSq, &tailSum }) a->store (a->load() * decay);   // only the last ≈ 3 s count
                maxC = std::max (maxC * 0.99995, c);                       // slowly decaying loudest block
                if (maxC > 1.0e-10)
                {
                    const double rel = 10.0 * std::log10 ((c + 1.0e-20) / maxC);
                    if (rel < -50.0) { gapD.store (gapD.load() + d); gapP.store (gapP.load() + p); }
                    else
                    {
                        const double e = 10.0 * std::log10 ((p + 1.0e-20) / (c + 1.0e-20));
                        if (rel > -20.0) { hitN.store (hitN.load() + 1.0); hitSq.store (hitSq.load() + e * e); }
                        else             { tailN.store (tailN.load() + 1.0); tailSq.store (tailSq.load() + e * e); tailSum.store (tailSum.load() + e); }
                    }
                }
                eC = eD = eP = 0.0; cnt = 0;
            }
        }
    }

    struct Result { bool valid = false; float gapReductionDb = 0, hitRms = 0, tailRms = 0, tailMean = 0; };
    Result read() const
    {
        Result r;
        const double gd = gapD.load(), gp = gapP.load(), hn = hitN.load(), tn = tailN.load();
        if (gd > 0.0) r.gapReductionDb = (float) (10.0 * std::log10 ((gd + 1.0e-20) / (gp + gd * 1.0e-6)));
        if (hn > 0.0) r.hitRms = (float) std::sqrt (hitSq.load() / hn);
        if (tn > 0.0) { r.tailRms = (float) std::sqrt (tailSq.load() / tn); r.tailMean = (float) (tailSum.load() / tn); }
        r.valid = gd > 0.0 && hn >= 10.0;
        return r;
    }

private:
    double fs = 48000.0, eC = 0, eD = 0, eP = 0, maxC = 0, decay = 0.9967;
    int blockLen = 480, cnt = 0;
    std::atomic<bool> resetFlag { true };
    std::atomic<double> gapD { 0 }, gapP { 0 }, hitN { 0 }, hitSq { 0 }, tailN { 0 }, tailSq { 0 }, tailSum { 0 };
};

//==============================================================================
/** Measures dynamic problems in their band, separately where the problem is active and where it is not.
    Audio thread writes; message thread reads (atomics). */
class DynMeasure
{
public:
    void prepare (double sampleRate) { fs = sampleRate; blockLen = std::max (64, (int) std::round (fs * 0.02)); decay = std::exp (-0.02 / 3.0); requestReset(); }
    void setBand (float freq, float q) { bandF = freq; bandQ = std::max (1.0f, q); bandChanged = true; }
    void requestReset() { resetFlag = true; }

    void process (const float* clean, const float* proc, const float* activity, int n)
    {
        if (resetFlag.exchange (false)) { for (auto* a : { &actN, &actSq, &actSum, &quietN, &quietSq, &quietSum }) a->store (0.0); bc.reset(); bp.reset(); eC = eP = aSum = 0.0; cnt = 0; }
        if (bandChanged.exchange (false)) { bc.k = bp.k = rbjBandPass (fs, bandF, bandQ); }
        for (int i = 0; i < n; ++i)
        {
            const double c = bc.process (0, clean[i]), p = bp.process (0, proc[i]);
            eC += c * c; eP += p * p; aSum += activity[i];
            if (++cnt >= blockLen)
            {
                const double act = aSum / cnt;
                decayAll();
                if (eC / cnt > 1.0e-9)
                {
                    const double e = 10.0 * std::log10 ((eP + 1.0e-12) / (eC + 1.0e-12));
                    if (act > 0.5)       { add (actN, 1.0); add (actSq, e * e); add (actSum, e); }
                    else if (act < 0.05) { add (quietN, 1.0); add (quietSq, e * e); add (quietSum, e); }
                }
                eC = eP = aSum = 0.0; cnt = 0;
            }
        }
    }

    struct Result { bool valid = false; float loudRms = 0, loudMean = 0, quietRms = 0, quietMean = 0; int nLoud = 0, nQuiet = 0; };
    Result read() const
    {
        Result r;
        r.nLoud = (int) actN.load(); r.nQuiet = (int) quietN.load();
        if (r.nLoud > 0)  { r.loudRms = (float) std::sqrt (actSq.load() / r.nLoud); r.loudMean = (float) (actSum.load() / r.nLoud); }
        if (r.nQuiet > 0) { r.quietRms = (float) std::sqrt (quietSq.load() / r.nQuiet); r.quietMean = (float) (quietSum.load() / r.nQuiet); }
        r.valid = r.nLoud >= 15 && r.nQuiet >= 15;   // enough recent blocks of each
        return r;
    }

private:
    static void add (std::atomic<double>& a, double v) { a.store (a.load() + v); } // single writer
    void decayAll() { for (auto* a : { &actN, &actSq, &actSum, &quietN, &quietSq, &quietSum }) a->store (a->load() * decay); }
    double decay = 0.993;   // per 20 ms block → the last ≈ 3 s count
    double fs = 48000.0;
    int blockLen = 960, cnt = 0;
    float bandF = 1000.0f, bandQ = 2.0f;
    Biquad bc, bp;
    double eC = 0, eP = 0, aSum = 0;
    std::atomic<bool> resetFlag { true }, bandChanged { true };
    std::atomic<double> actN { 0 }, actSq { 0 }, actSum { 0 }, quietN { 0 }, quietSq { 0 }, quietSum { 0 };
};
} // namespace cl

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
