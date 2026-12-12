def patch(p, pairs):
    s = open(p).read()
    for a, b in pairs:
        assert s.count(a) == 1, (p, a[:70])
        s = s.replace(a, b, 1)
    open(p, 'w').write(s)

patch('Source/PluginEditor.cpp', [
    ('h.removeFromLeft (cl::kDynamicEdition ? 330 : 262); // title', 'h.removeFromLeft (cl::kDynamicEdition ? 388 : 262); // title'),
    ('h.removeFromLeft (cl::kDynamicEdition ? 226 : 156), juce::Justification::centredLeft);', 'h.removeFromLeft (cl::kDynamicEdition ? 282 : 156), juce::Justification::centredLeft);'),
    ('''        juce::Path rp;
        const float y0 = yForEqDb (0.0);
        rp.startNewSubPath (0.0f, y0);
        for (int i = 0; i < jpk::ResonanceSuppressor::kDisp; ++i)
        {
            const float x = xForFreq (jpk::ResonanceSuppressor::displayFreq (i));
            rp.lineTo (x, juce::jlimit (y0, (float) getHeight(), yForEqDb (proc.resoDisplayGr (i))));
        }
        rp.lineTo ((float) W, y0); rp.closeSubPath();
        g.setColour (juce::Colours::orange.withAlpha (0.35f)); g.fillPath (rp);
        g.setColour (juce::Colours::orange); g.strokePath (rp, juce::PathStrokeType (1.2f));''',
     '''        juce::Path rp, line;
        const float y0 = yForEqDb (0.0);
        rp.startNewSubPath (0.0f, y0);
        bool started = false;
        for (int i = 0; i < jpk::ResonanceSuppressor::kDisp; ++i)
        {
            const float grDb = proc.resoDisplayGr (i);
            const float x = xForFreq (jpk::ResonanceSuppressor::displayFreq (i));
            const float y = juce::jlimit (y0, (float) getHeight(), yForEqDb (grDb));
            rp.lineTo (x, y);
            if (grDb < -0.05f) { if (! started) { line.startNewSubPath (x, y0); started = true; } line.lineTo (x, y); }
            else if (started) { line.lineTo (x, y0); started = false; }
        }
        rp.lineTo ((float) W, y0); rp.closeSubPath();
        g.setColour (juce::Colours::orange.withAlpha (0.35f)); g.fillPath (rp);
        g.setColour (juce::Colours::orange); g.strokePath (line, juce::PathStrokeType (1.2f));   // only where it cuts, so the EQ line stays visible'''),
])
patch('Source/Missions.h', [
    ('''        case MethodQ::MultiAnswerReso: return {{ { "案A ベル3つ（固定）", "A: Three static bells" },
                                                 { "案B ダイナミックEQ", "B: Dynamic EQ" },
                                                 { "案C サプレッサー", "C: Suppressor" } }};''',
     '''        case MethodQ::MultiAnswerReso: return {{ { "案A ベル3つ", "A: 3 bells" },
                                                 { "案B ダイナミック", "B: Dynamic EQ" },
                                                 { "案C サプレッサー", "C: Suppressor" } }};'''),
])
print('ok')
