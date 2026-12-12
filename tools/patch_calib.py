def patch(p, pairs):
    s = open(p).read()
    for a, b in pairs:
        assert s.count(a) == 1, (p, a[:70])
        s = s.replace(a, b, 1)
    open(p, 'w').write(s)

patch('Source/Missions.h', [
    ('0, 0, Goal::ResoMatch, 35.0f, 0.6f, 0.0f, DirtKind::MovingRes, MethodQ::None, 0, -1, false, true },',
     '0, 0, Goal::ResoMatch, 55.0f, 0.8f, 0.0f, DirtKind::MovingRes, MethodQ::None, 0, -1, false, true },'),
    ('0, 0, Goal::ResoMatch, 40.0f, 0.8f, 0.0f, DirtKind::MovingResWide, MethodQ::None, 0, -1, false, true },',
     '0, 0, Goal::ResoMatch, 60.0f, 0.8f, 0.0f, DirtKind::MovingResWide, MethodQ::None, 0, -1, false, true },'),
    ('0, 0, Goal::ResoMatch, 35.0f, 0.6f, 0.0f, DirtKind::MovingRes, MethodQ::MultiAnswerReso, 0, -1, false, false },',
     '0, 0, Goal::ResoMatch, 55.0f, 0.8f, 0.0f, DirtKind::MovingRes, MethodQ::MultiAnswerReso, 0, -1, false, false },'),
    ('0, 3, Goal::ResoMatch, 40.0f, 0.8f, 0.0f, DirtKind::MovingRes, MethodQ::None, 2, -1, false, true },',
     '0, 3, Goal::ResoMatch, 60.0f, 0.9f, 0.0f, DirtKind::MovingRes, MethodQ::None, 2, -1, false, true },'),
    ('case Goal::ResoMatch:   { static const float t[3] { 1.6f, 1.3f, 1.0f }, d[3] { 2.0f, 1.5f, 1.0f }; l.target = std::min (90.0f, l.target * t[level]);',
     'case Goal::ResoMatch:   { static const float t[3] { 1.4f, 1.2f, 1.0f }, d[3] { 2.0f, 1.5f, 1.0f }; l.target = std::min (85.0f, l.target * t[level]);'),
    ('③ Lo/Hi で効かせる帯域を 1〜8kHz に絞る。オレンジの線が今削っている量です。',
     '③ Lo/Hi で効かせる帯域を共鳴のある所（1.3〜6kHz）に絞る。オレンジの線が今削っている量です。'),
    ('3) limit Lo/Hi to about 1–8 kHz. The orange line shows what is being cut right now.',
     '3) limit Lo/Hi to where the resonances are (1.3–6 kHz). The orange line shows what is being cut right now.'),
    ('"答えの目安：Depth 60〜90%、Selectivity 2〜4dB、Max GR 9〜12dB、Lo 1kHz・Hi 8kHz、Attack 2〜5ms、Release 50〜100ms"',
     '"答えの目安：Depth 80〜100%、選択性 2dB、最大GR 9dB、Lo 1.3kHz・Hi 6kHz、アタック 1〜3ms、リリース 80ms"'),
    ('"Answer guide: Depth 60–90 %, Selectivity 2–4 dB, Max GR 9–12 dB, Lo 1 kHz / Hi 8 kHz, attack 2–5 ms, release 50–100 ms"',
     '"Answer guide: Depth 80–100 %, Selectivity 2 dB, Max GR 9 dB, Lo 1.3 kHz / Hi 6 kHz, attack 1–3 ms, release 80 ms"'),
])
patch('Source/PluginProcessor.cpp', [
    ('        r.score = 100.0f * std::exp (-std::max (0.0f, q.remainPct - 20.0f) / 40.0f) * std::exp (-std::max (0.0f, q.overcutDb - 0.3f) / 0.8f);',
     '''        // 100 = nothing left and nothing over-cut, ≈80 exactly at both limits, untouched ≈30
        const float a = q.remainPct / std::max (1.0f, lim.target), b = q.overcutDb / std::max (0.05f, lim.maxDamage);
        r.score = 100.0f * std::exp (-0.112f * (a * a * a * a + b * b * b * b));'''),
])
print('ok')
