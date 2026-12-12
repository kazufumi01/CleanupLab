import re
p = 'Source/PluginEditor.cpp'; s = open(p).read()

def take(start_sig, end_marker):
    a = s.index(start_sig)
    b = s.index(end_marker, a)
    return a, b

helpers_old = s[s.index('juce::String fmtHz (double f)'):s.index('juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }\n') + len('juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }\n')]
s = s.replace(helpers_old, '')
s = s.replace('#include "PluginEditor.h"\n', '#include "PluginEditor.h"\n#include "CoachText.h"\n', 1)
s = s.replace('using namespace ui;\n', 'using namespace ui;\nusing namespace cltext;\n', 1)

bodies = {}
for name, end in [('criteriaText', '\njuce::String CleanupView::coachText'), ('coachText', '\n\nvoid CleanupView::paintToolHeaders'), ('revealText', '\nvoid CleanupView::paintResultPanel')]:
    sig = 'juce::String CleanupView::%s() const\n' % name
    a = s.index(sig); b = s.index(end, a)
    body = s[a + len(sig):b].rstrip() + '\n'
    bodies[name] = body
    s = s[:a] + 'juce::String CleanupView::%s() const { return cltext::%s (proc); }   // text lives in CoachText.cpp\n' % (name, name) + s[b:]
open(p, 'w').write(s)

prelude = '''    const bool isJa = proc.isJapanese();
    auto ja = [isJa] { return isJa; };
    auto tr = [isJa] (const char* a, const char* b) { return juce::String::fromUTF8 (isJa ? a : b); };
    juce::ignoreUnused (ja, tr);
'''
out = ['''// Cleanup Lab — the words: pass criteria, coaching advice and the "reveal" text.
// Content, not design: edited together with Missions.h. The UI only calls these (see UI_HANDOFF.md).
#include "CoachText.h"

namespace cltext
{
''']
for name in ['criteriaText', 'coachText', 'revealText']:
    body = bodies[name]
    assert body.startswith('{\n')
    body = body.replace('    const bool isJa = ja();\n', '')   # revealText had its own
    out.append('juce::String %s (const CleanupProcessor& proc)\n{\n' % name + prelude + body[2:] + '\n')
out.append('} // namespace cltext\n')
open('Source/CoachText.cpp', 'w').write(''.join(out))

open('Source/CoachText.h', 'w').write('''#pragma once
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
''')

for p, old, new in [('CMakeLists.txt', '    Source/PluginEditor.cpp)', '    Source/PluginEditor.cpp\n    Source/CoachText.cpp)'),
                    ('test/CMakeLists.txt', '${PLUG}/Source/PluginEditor.cpp)', '${PLUG}/Source/PluginEditor.cpp ${PLUG}/Source/CoachText.cpp)')]:
    t = open(p).read(); n = t.count(old); assert n >= 1; t = t.replace(old, new); open(p, 'w').write(t)
print('ok')
