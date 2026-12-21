#pragma once
// Cleanup Lab — spectrum analysis & scoring.
// Audio thread pushes mono Clean (x) / Dirty (d) / Processed (y) into a lock-free FIFO.
// Message thread pulls, runs FFTs, keeps long-term averages and computes the score.
#include <juce_dsp/juce_dsp.h>
#include "CleanDSP.h"
#include "SpectrumDisplay.h"

namespace cl
{
enum Sig { kClean = 0, kDirty = 1, kProc = 2, kNoiseIn = 3, kNoiseOut = 4, kCleanProc = 5, kNumSig = 6 };

static constexpr int kNumScoreBands = 29;           // 1/3 oct, 25 Hz … 16 kHz
inline double scoreBandCentre (int k) { return 1000.0 * std::pow (2.0, (k - 16) / 3.0); }

struct ScoreResult
{
    bool valid = false;
    float score = 0.0f;           // processed vs clean (0..100)
    float beforeScore = 0.0f;     // dirty vs clean (reference)
    float residualDb = 0.0f;      // weighted RMS of problems left
    float overDb = 0.0f;          // RMS of over-cut
    std::array<float, kNumScoreBands> bandErr {};   // P − C in dB
    std::array<bool,  kNumScoreBands> dirtBand {};
    float analysedSeconds = 0.0f;
};

class Analyzer
{
public:
    static constexpr int kOrder = 14, kN = 1 << kOrder, kHop = kN / 2, kBins = kN / 2 + 1;

    Analyzer() : fft (kOrder), window ((size_t) kN, juce::dsp::WindowingFunction<float>::hann, false)
    {
        for (auto& r : ring) r.assign ((size_t) kFifo, 0.0f);
        for (int s = 0; s < kNumSig; ++s)
        {
            frame[(size_t) s].assign ((size_t) kN, 0.0f);
            slow[(size_t) s].assign ((size_t) kBins, 0.0);
        }
        for (auto& d : shown) d.prepare (fs, 13);
        work.assign ((size_t) kN * 2, 0.0f);
    }

    // ---- audio thread ----
    /** src: kNumSig mono signals (see Sig). */
    void push (const float* const* src, int n) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (n, s1, n1, s2, n2);
        for (int s = 0; s < kNumSig; ++s)
        {
            if (n1 > 0) std::copy (src[s], src[s] + n1, ring[(size_t) s].data() + s1);
            if (n2 > 0) std::copy (src[s] + n1, src[s] + n1 + n2, ring[(size_t) s].data() + s2);
        }
        fifo.finishedWrite (n1 + n2);
    }

    // ---- message thread ----
    void setSampleRate (double sr) { fs = sr; for (auto& d : shown) d.prepare (sr, 13); frames = 0; }
    double sampleRate() const { return fs; }

    void reset()
    {
        for (int s = 0; s < kNumSig; ++s)
        {
            std::fill (slow[(size_t) s].begin(), slow[(size_t) s].end(), 0.0);
        }
        for (auto& d : shown) d.reset();
        gatedSeconds = 0.0; framesSeen = 0;
        int s1, n1, s2, n2; const int ready = fifo.getNumReady();
        fifo.prepareToRead (ready, s1, n1, s2, n2); fifo.finishedRead (n1 + n2);
        fill = 0;
    }

    /** Returns true if at least one new frame was analysed. */
    bool pull()
    {
        bool any = false;
        for (;;)
        {
            // take what has arrived (not only whole analysis hops), so the display moves at the GUI rate
            const int need = std::min (kHop - fill, fifo.getNumReady());
            if (need <= 0) break;
            int s1, n1, s2, n2;
            fifo.prepareToRead (need, s1, n1, s2, n2);
            for (int s = 0; s < kNumSig; ++s)
            {
                auto& fr = frame[(size_t) s];
                // frame holds kN samples: first half = previous hop, second half filled now
                float* dst = fr.data() + kHop + fill;
                if (n1 > 0) std::copy (ring[(size_t) s].data() + s1, ring[(size_t) s].data() + s1 + n1, dst);
                if (n2 > 0) std::copy (ring[(size_t) s].data() + s2, ring[(size_t) s].data() + s2 + n2, dst + n1);
            }
            for (int s = 0; s < kNumShown; ++s) shown[(size_t) s].push (frame[(size_t) s].data() + kHop + fill, n1 + n2);
            frames += n1 + n2;
            fifo.finishedRead (n1 + n2);
            fill += n1 + n2;
            if (fill >= kHop) { analyseFrame(); fill = 0; any = true; }
        }
        return any;
    }

    /** Display spectrum (drawing only) of Clean / Dirty / Processed, smoothed over ±1/12 oct. */
    float displayDb (int sig, double f) const { return (float) shown[(size_t) sig].meanDb (f, std::pow (2.0, 1.0 / 12.0)); }
    /** Samples shown so far: stands still when the host stops calling the plug-in. */
    long long displayedSamples() const { return frames; }

    ScoreResult computeScore (const DirtSpec& spec) const
    {
        ScoreResult r;
        r.analysedSeconds = (float) gatedSeconds;
        // hum harmonics are judged by the narrow terms below; exclude their bins from the broadband bands
        std::vector<double> humF;
        for (const auto& it : spec.items)
            if (it.type == DirtType::Hum) for (int h = 1; h <= (int) it.q; ++h) humF.push_back (it.freq * h);
        std::array<double, kNumScoreBands> C {}, D {}, P {};
        for (int k = 0; k < kNumScoreBands; ++k)
        {
            C[(size_t) k] = bandPower (kClean, k, humF);
            D[(size_t) k] = bandPower (kDirty, k, humF);
            P[(size_t) k] = bandPower (kProc, k, humF);
        }
        const double cMax = *std::max_element (C.begin(), C.end());
        if (cMax <= 0.0) return r;
        const double floorP = cMax * 1.0e-5; // −50 dB below the loudest band

        for (int k = 0; k < kNumScoreBands; ++k) r.dirtBand[(size_t) k] = isDirtBand (spec, k);

        // Hum: narrow-band terms around each harmonic (tonal problems vanish inside 1/3-oct bands)
        std::vector<std::array<double, 3>> narrow; // C, D, P
        for (const auto& it : spec.items)
            if (it.type == DirtType::Hum)
                for (int h = 1; h <= (int) it.q; ++h)
                    narrow.push_back ({ narrowPower (kClean, it.freq * h), narrowPower (kDirty, it.freq * h), narrowPower (kProc, it.freq * h) });

        auto evalAgainst = [&] (const std::array<double, kNumScoreBands>& X, int sigIdx, float& res, float& over, std::array<float, kNumScoreBands>* errOut)
        {
            double sRes = 0.0, sOver = 0.0; int nD = 0;
            for (int k = 0; k < kNumScoreBands; ++k)
            {
                const double e = juce::jlimit (-20.0, 20.0, 10.0 * std::log10 ((X[(size_t) k] + floorP) / (C[(size_t) k] + floorP)));
                if (errOut) (*errOut)[(size_t) k] = (float) e;
                const double w = r.dirtBand[(size_t) k] ? 1.0 : 0.5;
                if (r.dirtBand[(size_t) k]) ++nD;
                const double rr = std::max (0.0, e - 0.5), oo = std::max (0.0, -e - 1.0);
                sRes += w * rr * rr; sOver += oo * oo;
            }
            for (const auto& t : narrow)
            {
                const double nf = floorP * 1.0e-3;
                const double e = juce::jlimit (-20.0, 20.0, 10.0 * std::log10 ((t[(size_t) sigIdx] + nf) / (t[0] + nf)));
                const double rr = std::max (0.0, e - 1.0);
                sRes += rr * rr; ++nD;
            }
            const double nd = std::max (1, nD);
            res = (float) std::sqrt (sRes / nd);
            over = (float) std::sqrt (sOver / nd);
            const double err = std::sqrt ((sRes + 0.7 * sOver) / nd);
            return (float) (100.0 * std::exp (-err / 4.0));
        };

        float dRes, dOver;
        r.beforeScore = evalAgainst (D, kDirty, dRes, dOver, nullptr);
        r.score = evalAgainst (P, kProc, r.residualDb, r.overDb, &r.bandErr);
        r.valid = gatedSeconds >= 2.0;
        return r;
    }

    /** Additive problems (noise, hum): how much the chain reduced them, and how much it changed the programme. */
    struct NoiseResult
    {
        bool valid = false;
        float reductionDb = 0.0f;   // noise power before / after the chain
        float damageDb = 0.0f;      // largest programme drop in any significant 1/3-oct band (positive = dB lost)
        float damageFreq = 0.0f;
        float boostDb = 0.0f;       // largest programme rise (bells boosted by mistake)
    };

    NoiseResult computeNoise() const
    {
        NoiseResult r;
        const double binHz = fs / kN;
        double ni = 0.0, no = 0.0;
        for (int b = 1; b < kBins; ++b)
        {
            const double f = b * binHz;
            if (f < 20.0 || f > 20000.0) continue;
            ni += slow[kNoiseIn][(size_t) b]; no += slow[kNoiseOut][(size_t) b];
        }
        if (ni <= 0.0) return r;
        r.reductionDb = (float) (10.0 * std::log10 ((ni + 1.0e-20) / (no + ni * 1.0e-6)));
        fillProgramme (r, 0.0, 1.0e9);
        return r;
    }

    /** My Mix: only the programme change (damage / boost), no noise signals needed. Bands beyond your own HPF/LPF are not counted. */
    NoiseResult computeProgramme (double ignoreBelowHz = 0.0, double ignoreAboveHz = 1.0e9) const { NoiseResult r; fillProgramme (r, ignoreBelowHz, ignoreAboveHz); return r; }

    void fillProgramme (NoiseResult& r, double ignoreBelowHz, double ignoreAboveHz) const
    {
        const std::vector<double> none;
        double cMax = 0.0; std::array<double, kNumScoreBands> C {}, Q {};
        for (int k = 0; k < kNumScoreBands; ++k) { C[(size_t) k] = bandPower (kClean, k, none); Q[(size_t) k] = bandPower (kCleanProc, k, none); cMax = std::max (cMax, C[(size_t) k]); }
        for (int k = 0; k < kNumScoreBands; ++k)
        {
            const double fc = scoreBandCentre (k);
            if (fc < 39.0 || fc > 13000.0) continue;     // musically relevant range: 40 Hz … 12.5 kHz
            if (fc <= ignoreBelowHz || fc >= ignoreAboveHz) continue;
            if (C[(size_t) k] < cMax * 1.0e-3) continue; // only bands within 30 dB of the loudest
            const double e = 10.0 * std::log10 ((Q[(size_t) k] + 1.0e-20) / (C[(size_t) k] + 1.0e-20));
            if (-e > r.damageDb) { r.damageDb = (float) -e; r.damageFreq = (float) scoreBandCentre (k); }
            r.boostDb = std::max (r.boostDb, (float) e);
        }
        r.valid = gatedSeconds >= 2.0;
    }

    static bool isDirtBand (const DirtSpec& spec, int k)
    {
        const double fc = scoreBandCentre (k), lo = fc * std::pow (2.0, -1.0 / 6.0), hi = fc * std::pow (2.0, 1.0 / 6.0);
        for (const auto& it : spec.items)
        {
            switch (it.type)
            {
                case DirtType::Peak:   if (std::abs (std::log2 (fc / it.freq)) <= 1.0 / 3.0 + 1.0e-6) return true; break;
                case DirtType::Rumble: if (fc <= it.freq * 1.26) return true; break;
                case DirtType::Hiss:   if (fc >= it.freq / 1.26) return true; break;
                case DirtType::Hum:
                    for (int h = 1; h <= (int) it.q; ++h) { const double fh = it.freq * h; if (fh >= lo && fh < hi) return true; }
                    break;
                case DirtType::None: default: break;
            }
        }
        return false;
    }

    double gatedTime() const { return gatedSeconds; }

private:
    static constexpr int kFifo = 1 << 16;

    double bandPower (int sig, int k, const std::vector<double>& exclude) const
    {
        const double fc = scoreBandCentre (k);
        const double lo = fc * std::pow (2.0, -1.0 / 6.0), hi = fc * std::pow (2.0, 1.0 / 6.0);
        const double binHz = fs / kN;
        double p = 0.0;
        for (int b = 1; b < kBins; ++b)
        {
            const double f = b * binHz;
            if (f < lo) continue;
            if (f >= hi) break;
            bool skip = false;
            for (double ex : exclude) if (std::abs (f - ex) <= 2.5 * binHz) { skip = true; break; }
            if (! skip) p += slow[(size_t) sig][(size_t) b];
        }
        if (p == 0.0) // band narrower than a bin: interpolate nearest
            p = slow[(size_t) sig][(size_t) juce::jlimit (1, kBins - 1, (int) std::round (fc / binHz))];
        return p;
    }

    double narrowPower (int sig, double f) const
    {
        const double binHz = fs / kN;
        const int c = (int) std::round (f / binHz);
        double p = 0.0;
        for (int b = std::max (1, c - 1); b <= std::min (kBins - 1, c + 1); ++b) p += slow[(size_t) sig][(size_t) b];
        return p;
    }

    void analyseFrame()
    {
        ++framesSeen;
        // gate on the clean signal
        double e = 0.0;
        for (float v : frame[kClean]) e += (double) v * v;
        const double rms = std::sqrt (e / kN);
        const bool gated = rms > 0.001; // −60 dBFS
        const double aSlow = 1.0 - std::exp (-(double) kHop / (fs * 2.0));

        for (int s = 0; s < kNumSig; ++s)
        {
            std::copy (frame[(size_t) s].begin(), frame[(size_t) s].end(), work.begin());
            std::fill (work.begin() + kN, work.end(), 0.0f);
            window.multiplyWithWindowingTable (work.data(), (size_t) kN);
            fft.performFrequencyOnlyForwardTransform (work.data(), true);
            const double norm = 4.0 / ((double) kN * kN * 0.375); // Hann power normalisation (relative use only)
            for (int b = 0; b < kBins; ++b)
            {
                const double p = (double) work[(size_t) b] * work[(size_t) b] * norm;
                if (gated)
                {
                    // first gated frames converge quickly (running mean), then exponential
                    const double a = std::max (aSlow, 1.0 / (gatedSeconds * fs / kHop + 1.0));
                    slow[(size_t) s][(size_t) b] += a * (p - slow[(size_t) s][(size_t) b]);
                }
            }
            // slide: keep second half as the first half of the next frame
            std::copy (frame[(size_t) s].begin() + kHop, frame[(size_t) s].end(), frame[(size_t) s].begin());
        }
        if (gated) gatedSeconds += (double) kHop / fs;
    }

    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    juce::AbstractFifo fifo { kFifo };
    std::array<std::vector<float>, kNumSig> ring, frame;
    std::array<std::vector<double>, kNumSig> slow;
    static constexpr int kNumShown = 3;                  // kClean, kDirty, kProc (the first three of Sig)
    std::array<jpk::DisplaySpectrum, kNumShown> shown;
    long long frames = 0;
    std::vector<float> work;
    int fill = 0;
    double fs = 48000.0, gatedSeconds = 0.0;
    long framesSeen = 0;
};
} // namespace cl
