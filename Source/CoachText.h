#pragma once
// Cleanup Lab — text helpers and the words shown in the UI (content side; see UI_HANDOFF.md).
#include "PluginProcessor.h"

namespace cltext
{
inline juce::String fmtHz (double f) { return f >= 1000.0 ? juce::String (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz" : juce::String ((int) std::round (f)) + " Hz"; }

inline const char* peakName (int cat, bool ja)
{
    static const char* jn[6] = { "こもり", "箱鳴り", "鼻詰まり", "刺さり", "歯擦音", "膨らみ" };
    static const char* en[6] = { "Mud", "Boxiness", "Nasal", "Harshness", "Sibilance", "Boom" };
    return (ja ? jn : en)[juce::jlimit (0, 5, cat)];
}
inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

juce::String criteriaText (const CleanupProcessor&);   // "合格の基準（初級）：…"
juce::String coachText (const CleanupProcessor&);      // advice under the result (empty = nothing to say)
juce::String revealText (const CleanupProcessor&);     // hidden problem vs the user's settings ("答え合わせ")
} // namespace cltext
