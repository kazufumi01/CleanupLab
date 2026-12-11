#pragma once
// Cleanup Lab — DSP building blocks (biquads, pass filters, dirt engine, user cleanup chain)
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <complex>

namespace cl
{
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
enum class DirtType : int { None = 0, Rumble, Hiss, Peak, Hum };

struct DirtItem
{
    DirtType type = DirtType::None;
    float freq = 1000.0f;   // Rumble: upper edge / Hiss: lower edge / Peak: centre / Hum: fundamental (50 or 60)
    float gainDb = 0.0f;    // Peak: boost dB / noises & hum: level relative to programme RMS (dB)
    float q = 1.0f;         // Peak: Q / Hum: number of harmonics
    int category = 0;       // Peak category: 0 mud, 1 boxy, 2 nasal, 3 harsh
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
        env = 0.0;
        for (auto& p : peaks) p.reset();
        for (auto& f : noiseFilt) f.reset();
        humPhase = 0.0;
        apply (spec);
    }

    void apply (const DirtSpec& s)
    {
        spec = s;
        for (int i = 0; i < kMaxDirt; ++i)
        {
            const auto& it = spec.items[(size_t) i];
            if (it.type == DirtType::Peak) peaks[(size_t) i].k = rbjPeak (fs, it.freq, it.q, it.gainDb);
            else if (it.type == DirtType::Rumble) { noiseFilt[(size_t) i].set (fs, it.freq, 3, false); noiseNorm[(size_t) i] = 1.0f / (float) std::sqrt (2.0 * it.freq / fs); }
            else if (it.type == DirtType::Hiss)   { noiseFilt[(size_t) i].set (fs, it.freq, 1, true);  noiseNorm[(size_t) i] = 1.0f / (float) std::sqrt (std::max (0.05, 1.0 - 2.0 * it.freq / fs)); }
        }
    }

    const DirtSpec& current() const { return spec; }

    /** In-place: buf holds the clean signal on entry, the dirty signal on exit.
        If noiseOut is given, the additive part (noise + hum) alone is written there (for measuring its reduction). */
    void process (juce::AudioBuffer<float>& buf, juce::AudioBuffer<float>* noiseOut = nullptr)
    {
        const int nCh = std::min (2, buf.getNumChannels()), n = buf.getNumSamples();
        for (int i = 0; i < n; ++i)
        {
            // programme level follower (mono power)
            double p = 0.0;
            for (int c = 0; c < nCh; ++c) { const double v = buf.getSample (c, i); p += v * v; }
            p /= std::max (1, nCh);
            env = envCoef * env + (1.0 - envCoef) * p;
            const float progRms = (float) std::sqrt (env + 1.0e-12);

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

            for (int c = 0; c < nCh; ++c)
            {
                float v = buf.getSample (c, i);
                for (int d = 0; d < kMaxDirt; ++d)
                    if (spec.items[(size_t) d].type == DirtType::Peak) v = peaks[(size_t) d].process (c, v);
                buf.setSample (c, i, v + add[c]);
                if (noiseOut != nullptr) noiseOut->setSample (c, i, add[c]);
            }
        }
    }

private:
    double fs = 48000.0, envCoef = 0.999, env = 0.0, humPhase = 0.0;
    DirtSpec spec;
    std::array<Biquad, kMaxDirt> peaks;
    std::array<PassFilter, kMaxDirt> noiseFilt;
    std::array<float, kMaxDirt> noiseNorm { 1, 1, 1, 1 };
    juce::Random rng { 0x5eed };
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
};

/** The user's cleanup chain: HPF → 6 bells → LPF. Coefficients follow smoothed parameters every 32 samples. */
class CleanChain
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        cur = {}; first = true;
        hpf.reset(); lpf.reset(); for (auto& b : bells) b.reset();
    }

    void process (juce::AudioBuffer<float>& buf, const ChainParams& target)
    {
        const int nCh = std::min (2, buf.getNumChannels()), n = buf.getNumSamples();
        if (first) { cur = target; first = false; updateCoeffs(); }
        for (int start = 0; start < n; start += kSub)
        {
            smoothToward (target);
            updateCoeffs();
            const int len = std::min (kSub, n - start);
            for (int c = 0; c < nCh; ++c)
            {
                float* d = buf.getWritePointer (c, start);
                for (int i = 0; i < len; ++i)
                {
                    float v = d[i];
                    if (cur.hpfOn) v = hpf.process (c, v);
                    for (int b = 0; b < kNumBands; ++b) if (cur.bOn[(size_t) b]) v = bells[(size_t) b].process (c, v);
                    if (cur.lpfOn) v = lpf.process (c, v);
                    d[i] = v;
                }
            }
        }
    }

    /** Linear magnitude of a whole chain setting (for the UI curve). */
    static double magnitudeAt (const ChainParams& p, double fs, double f)
    {
        double m = 1.0;
        if (p.hpfOn) m *= PassFilter::magnitudeAt (fs, p.hpfFreq, p.hpfSlope, true, f);
        if (p.lpfOn) m *= PassFilter::magnitudeAt (fs, p.lpfFreq, p.lpfSlope, false, f);
        for (int b = 0; b < kNumBands; ++b)
            if (p.bOn[(size_t) b]) m *= magnitude (rbjPeak (fs, p.bFreq[(size_t) b], p.bQ[(size_t) b], p.bGain[(size_t) b]), fs, f);
        return m;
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
    }

    void updateCoeffs()
    {
        if (cur.hpfOn) hpf.set (fs, cur.hpfFreq, cur.hpfSlope, true);
        if (cur.lpfOn) lpf.set (fs, cur.lpfFreq, cur.lpfSlope, false);
        for (size_t b = 0; b < (size_t) kNumBands; ++b)
            if (cur.bOn[b]) bells[b].k = rbjPeak (fs, cur.bFreq[b], cur.bQ[b], cur.bGain[b]);
    }

    double fs = 48000.0;
    ChainParams cur;
    bool first = true;
    PassFilter hpf, lpf;
    std::array<Biquad, kNumBands> bells;
};
} // namespace cl
