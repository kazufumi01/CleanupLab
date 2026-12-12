#pragma once
// Cleanup Lab — level meters for Clean / Dirty / Processed:
//   Peak (sample), RMS (300 ms, unweighted), VU (IEC 60268-17 ballistics, 0 VU = ref dBFS sine),
//   LUFS Momentary (400 ms) / Short-term (3 s) / Integrated (BS.1770 gating), band RMS < 40 Hz and > 14 kHz.
#include "MeterDSP.h"
#include "CleanDSP.h"
#include <atomic>

namespace cl
{
enum MeterKind { kMPeak = 0, kMRms, kMVu, kMLufsM, kMLufsS, kMLufsI, kMLow, kMHigh, kNumMeterKinds };

struct MeterProbe
{
    meter::KWeighting kw[2];
    meter::VU vu[2];
    meter::SlidingRMS rms[2], lowRms[2], highRms[2];
    PassFilter lowF, highF;          // band split for the edge-band meters
    double peak = 0.0;
    // loudness: 100 ms sub-blocks
    std::array<double, 30> sub {};   // 3 s ring
    int subPos = 0, subFilled = 0, subCount = 0, hop = 4800;
    double subAcc = 0.0;
    std::vector<double> blocks;      // 400 ms block energies (75 % overlap) for Integrated
    double integrated = -200.0;

    void prepare (double fs)
    {
        for (int c = 0; c < 2; ++c) { kw[c].prepare (fs); vu[c].prepare (fs); rms[c].prepare (fs); lowRms[c].prepare (fs); highRms[c].prepare (fs); }
        lowF.set (fs, 40.0, 2, false);
        highF.set (fs, 14000.0, 2, true);
        hop = std::max (1, (int) std::round (fs * 0.1));
        blocks.reserve (6000);
        reset();
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c) { kw[c].reset(); vu[c].reset(); rms[c].reset(); lowRms[c].reset(); highRms[c].reset(); }
        lowF.reset(); highF.reset();
        peak = 0.0; sub.fill (0.0); subPos = subFilled = subCount = 0; subAcc = 0.0;
        resetIntegrated();
    }
    void resetIntegrated() { blocks.clear(); integrated = -200.0; }

    inline void process (float l, float r)
    {
        const float in[2] { l, r };
        double e = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            const double x = in[c];
            peak = std::max (peak, std::abs (x));
            vu[c].process (x);
            rms[c].process (x);
            lowRms[c].process (lowF.process (c, (float) x));
            highRms[c].process (highF.process (c, (float) x));
            const double y = kw[c].process (x);
            e += y * y;
        }
        subAcc += e;
        if (++subCount >= hop)
        {
            sub[(size_t) subPos] = subAcc / subCount;
            subPos = (subPos + 1) % (int) sub.size();
            subFilled = std::min ((int) sub.size(), subFilled + 1);
            subAcc = 0.0; subCount = 0;
            if (subFilled >= 4) addIntegratedBlock (meanOfLast (4));
        }
    }

    double meanOfLast (int n) const
    {
        n = std::min (n, subFilled);
        if (n == 0) return 0.0;
        double s = 0.0;
        for (int i = 1; i <= n; ++i) s += sub[(size_t) ((subPos - i + (int) sub.size()) % (int) sub.size())];
        return s / n;
    }

    void addIntegratedBlock (double eBlock)
    {
        if (meter::ldb (eBlock) <= -70.0) return;          // absolute gate
        if (blocks.size() >= 6000) blocks.erase (blocks.begin(), blocks.begin() + 600); // keep ~10 min
        blocks.push_back (eBlock);
        if ((blocks.size() % 5) != 0) return;               // update every 0.5 s
        double s = 0.0; for (double b : blocks) s += b;
        const double rel = meter::ldb (s / (double) blocks.size()) - 10.0; // relative gate
        double s2 = 0.0; int n2 = 0;
        for (double b : blocks) if (meter::ldb (b) > rel) { s2 += b; ++n2; }
        integrated = n2 > 0 ? meter::ldb (s2 / n2) : -200.0;
    }

    static double msDb (const meter::SlidingRMS* m)
    {
        const double ms = std::max (m[0].meanSquare(), m[1].meanSquare());
        return ms > 1e-20 ? 10.0 * std::log10 (ms) : -200.0;
    }

    /** Fills the published values. Peak is returned as the block maximum and cleared. */
    void read (std::array<float, kNumMeterKinds>& out, double vuRefDb)
    {
        out[kMPeak]  = (float) meter::toDb (peak); peak = 0.0;
        out[kMRms]   = (float) msDb (rms);
        const double v = std::max (vu[0].value(), vu[1].value()) / std::pow (10.0, vuRefDb / 20.0);
        out[kMVu]    = (float) (v > 1e-6 ? 20.0 * std::log10 (v) : -200.0);
        out[kMLufsM] = (float) meter::ldb (meanOfLast (4));
        out[kMLufsS] = (float) meter::ldb (meanOfLast (30));
        out[kMLufsI] = (float) integrated;
        out[kMLow]   = (float) msDb (lowRms);
        out[kMHigh]  = (float) msDb (highRms);
    }
};

/** Three probes (Clean / Dirty / Processed) with lock-free publishing to the UI. */
class MeterBank
{
public:
    MeterBank() { for (auto& row : values) for (auto& v : row) v.store (-200.0f); }
    void prepare (double fs) { for (auto& p : probes) p.prepare (fs); }
    void requestIntegratedReset() { resetIntegrated = true; }

    /** Audio thread. Each buffer: up to 2 channels. */
    void process (const juce::AudioBuffer<float>* const bufs[3], int nCh, int n, double vuRefDb)
    {
        if (resetIntegrated.exchange (false)) for (auto& p : probes) p.resetIntegrated();
        for (int s = 0; s < 3; ++s)
        {
            const float* L = bufs[s]->getReadPointer (0);
            const float* R = bufs[s]->getReadPointer (nCh > 1 ? 1 : 0);
            for (int i = 0; i < n; ++i) probes[(size_t) s].process (L[i], R[i]);
            std::array<float, kNumMeterKinds> v {};
            probes[(size_t) s].read (v, vuRefDb);
            for (int k = 0; k < kNumMeterKinds; ++k)
            {
                auto& slot = values[(size_t) s][(size_t) k];
                if (k == kMPeak) { float cur = slot.load(); while (v[(size_t) k] > cur && ! slot.compare_exchange_weak (cur, v[(size_t) k])) {} }
                else slot.store (v[(size_t) k]);
            }
        }
    }

    /** Message thread. Peak is the maximum since the last call (then cleared). */
    float get (int sig, int kind)
    {
        auto& slot = values[(size_t) sig][(size_t) kind];
        return kind == kMPeak ? slot.exchange (-200.0f) : slot.load();
    }

private:
    std::array<MeterProbe, 3> probes;
    std::array<std::array<std::atomic<float>, kNumMeterKinds>, 3> values {};
    std::atomic<bool> resetIntegrated { false };
};
} // namespace cl
