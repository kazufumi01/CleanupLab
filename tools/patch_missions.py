p = 'Source/Missions.h'; s = open(p).read()
def rep(a, b):
    global s
    assert s.count(a) == 1, a[:70]
    s = s.replace(a, b, 1)

rep('''// Cleanup Lab — mission curriculum.
//  Group 1: one problem × one tool (tools are limited so there is only one way to do it)
//  Group 2: choose the method from how much must be removed (method question first, then execute)
//  Group 3: free practice (all tools)''', '''// Cleanup Lab — mission curriculum (two editions, see CL_DYNAMIC in CleanDSP.h).
//  Cleanup Lab:          0 meters / 1 one tool / 2 choose the method / 9 free practice  (static tools)
//  Dynamic Cleanup Lab:  1 dynamic EQ / 2 gate / 3 resonance suppressor / 9 free practice''')
rep('enum class Goal { MatchClean, ReduceNoise, DynMatch, GateMatch };', 'enum class Goal { MatchClean, ReduceNoise, DynMatch, GateMatch, ResoMatch };')
rep('MultiAnswerDyn, Restraint };', 'MultiAnswerDyn, Restraint, MultiAnswerReso };')
rep('ShapedPeak, Free0, Free1 };', 'ShapedPeak, Free0, Free1, MovingRes, MovingResWide, FreeDyn };')
rep('''    bool gate = false;  // gate / expander available
''', '''    bool gate = false;  // gate / expander available
    bool reso = false;  // resonance suppressor available
    // ResoMatch: targetDb = allowed residual (% of the resonance left), maxDamageDb = allowed over-cut (dB)
''')

a = s.index('inline const std::vector<Mission>& missions()')
b = s.index('inline bool isMulti')
block = s[a:b]
# split the existing table into the static and dynamic parts
i3 = block.index('        { "3-1"')
i9 = block.index('        { "9-1"')
head = block[:block.index('        { "0-1"')]
static_part = block[block.index('        { "0-1"'):i3]
dyn_part = block[i3:i9]
static_part = static_part.replace('DirtKind::Faint, MethodQ::Restraint, 0, -1, true },', 'DirtKind::Faint, MethodQ::Restraint },')
for old, new in [('"3-1"', '"1-1"'), ('"3-2"', '"1-2"'), ('"3-3"', '"1-3"'), ('"3-4"', '"1-4"'), ('"4-1"', '"2-1"'), ('"4-2"', '"2-2"')]:
    dyn_part = dyn_part.replace(old, new)

reso_part = '''
        { "3-1", "動く共鳴 × レゾナンスサプレッサー", "Moving resonances × resonance suppressor",
          "音程と一緒に動く 1.5〜5kHz の共鳴を、サプレッサーで追いかけて抑える。ほかの音は削らない",
          "Tame 1.5–5 kHz resonances that move with the notes, following them with the suppressor, without cutting the rest",
          "① On にして Depth を 0 から上げる ② Selectivity（選択性）を下げるほど多くの山に反応、上げると目立つ山だけ ③ Lo/Hi で効かせる帯域を 1〜8kHz に絞る。オレンジの線が今削っている量です。",
          "1) Switch On and raise Depth from 0  2) lower Selectivity to react to more peaks, raise it for only the prominent ones  3) limit Lo/Hi to about 1–8 kHz. The orange line shows what is being cut right now.",
          0, 0, Goal::ResoMatch, 35.0f, 0.6f, 0.0f, DirtKind::MovingRes, MethodQ::None, 0, -1, false, true },
        { "3-2", "広い帯域に散らばる共鳴", "Resonances all over the top",
          "1〜8kHz のあちこちで鳴る共鳴を、サプレッサーで抑える。削りすぎに注意", "Tame resonances scattered over 1–8 kHz without over-cutting",
          "数が多いので Depth を上げすぎると全体が暗くなります。Max GR（最大の削り量）を 6〜9dB に制限し、Release を短め（40〜80ms）に。",
          "There are many: too much Depth darkens everything. Limit Max GR to 6–9 dB and keep Release short (40–80 ms).",
          0, 0, Goal::ResoMatch, 40.0f, 0.8f, 0.0f, DirtKind::MovingResWide, MethodQ::None, 0, -1, false, true },
        { "3-3", "固定EQ・ダイナミックEQ・サプレッサーを比べる", "Static EQ vs dynamic EQ vs suppressor",
          "同じ動く共鳴を 案A ベル3つ／案B ダイナミックEQ 2つ／案C サプレッサー で処理し、保存して比べる",
          "Treat the same moving resonances with A: three static bells / B: two dynamic EQs / C: the suppressor, save each and compare",
          "動く山は、固定のベルでは追いかけられません。ダイナミックEQは動くけれど周波数は固定。どこまで差が出るか表で確かめて。",
          "Static bells can't follow a moving peak. A dynamic EQ moves in level but not in frequency. See how far apart they end up in the table.",
          0, 0, Goal::ResoMatch, 35.0f, 0.6f, 0.0f, DirtKind::MovingRes, MethodQ::MultiAnswerReso, 0, -1, false, false },
'''

static_free = '''
        { "9-1", "自由練習：低域・高域", "Free: lows & highs",
          "どの道具を使ってもよい", "Any tool allowed",
          "道具の選び方は 2章 を参考に。", "Use what you learned in chapter 2.",
          kToolHpf | kToolLpf, 6, Goal::MatchClean, 0.0f, 0.0f, 75.0f, DirtKind::Free0, MethodQ::None },
        { "9-2", "自由練習：EQ", "Free: EQ",
          "どの道具を使ってもよい", "Any tool allowed",
          "山は1〜2個、ハムが混じることもあります。", "One or two peaks, sometimes hum as well.",
          kToolHpf | kToolLpf, 6, Goal::MatchClean, 0.0f, 0.0f, 75.0f, DirtKind::Free1, MethodQ::None },
'''
dyn_free = '''
        { "9-1", "自由練習：強い時だけ出る汚れ", "Free: problems on loud moments",
          "どの道具を使ってもよい（刺さり・サ行・低音の膨らみのどれかが出ます）", "Any tool allowed (harshness, sibilance or boom)",
          "まず Dirty を聴いて、どの帯域が、どんな時に出るかを探して。", "Listen to Dirty first: which band, and when?",
          0, 2, Goal::DynMatch, 2.5f, 0.8f, 0.0f, DirtKind::FreeDyn, MethodQ::None, 2, -1, false, true },
        { "9-2", "自由練習：動く共鳴", "Free: moving resonances",
          "どの道具を使ってもよい", "Any tool allowed",
          "3章の比べっこを思い出して。", "Remember the comparison in chapter 3.",
          0, 3, Goal::ResoMatch, 40.0f, 0.8f, 0.0f, DirtKind::MovingRes, MethodQ::None, 2, -1, false, true },
'''
newblock = (head.replace('    static const std::vector<Mission> m {\n', '    static const std::vector<Mission> m {\n#if CL_DYNAMIC\n')
            + dyn_part + reso_part + dyn_free + '#else\n' + static_part + static_free + '#endif\n    };\n    return m;\n}\n\n')
s = s[:a] + newblock + s[b:]

rep('inline bool isMulti (MethodQ q) { return q == MethodQ::MultiAnswer || q == MethodQ::MultiAnswerDyn; }',
    'inline bool isMulti (MethodQ q) { return q == MethodQ::MultiAnswer || q == MethodQ::MultiAnswerDyn || q == MethodQ::MultiAnswerReso; }')
rep('''        case Goal::GateMatch:   { static const float t[3] { 0.6f, 0.8f, 1.0f }, d[3] { 2.0f, 1.5f, 1.0f }; l.target *= t[level]; l.maxDamage *= d[level]; l.passScore *= d[level]; break; }''',
'''        case Goal::GateMatch:   { static const float t[3] { 0.6f, 0.8f, 1.0f }, d[3] { 2.0f, 1.5f, 1.0f }; l.target *= t[level]; l.maxDamage *= d[level]; l.passScore *= d[level]; break; }
        case Goal::ResoMatch:   { static const float t[3] { 1.6f, 1.3f, 1.0f }, d[3] { 2.0f, 1.5f, 1.0f }; l.target = std::min (90.0f, l.target * t[level]); l.maxDamage *= d[level]; break; }''')

rep('''        case DirtKind::Free0: s = makeChallenge (0, seed); s.stage = missionIdx; break;''',
'''        case DirtKind::MovingRes:     it.type = DirtType::MovingRes; it.freq = 1500.0f; it.category = 3; it.q = logUni (6.0f, 10.0f); it.gainDb = 9.0f + r.nextFloat() * 3.0f; break;
        case DirtKind::MovingResWide: it.type = DirtType::MovingRes; it.freq = 1100.0f * std::pow (1.3f, r.nextFloat()); it.category = 4; it.q = logUni (5.0f, 9.0f); it.gainDb = 8.0f + r.nextFloat() * 3.0f; break;
        case DirtKind::FreeDyn:
        {
            const int pick = r.nextInt (3);
            it.type = DirtType::DynPeak; it.category = 3 + pick;
            static const float lo[3] { 2500.0f, 6000.0f, 90.0f }, hi[3] { 4500.0f, 9000.0f, 160.0f };
            it.freq = logUni (lo[pick], hi[pick]); it.gainDb = 8.0f + r.nextFloat() * 3.0f; it.q = logUni (2.0f, 3.5f);
            break;
        }
        case DirtKind::Free0: s = makeChallenge (0, seed); s.stage = missionIdx; break;''')

rep('''        case MethodQ::Restraint: return {{ { "処理しない（このままでよい）", "Leave it (no treatment)" },
                                           { "ハイカットで取る", "Remove it with a high cut" },
                                           { "ゲートで取る", "Remove it with a gate" } }};''',
'''        case MethodQ::Restraint: return {{ { "処理しない（このままでよい）", "Leave it (no treatment)" },
                                           { "ハイカットで取る", "Remove it with a high cut" },
                                           { "ベルで削る", "Cut it with a bell" } }};
        case MethodQ::MultiAnswerReso: return {{ { "案A ベル3つ（固定）", "A: Three static bells" },
                                                 { "案B ダイナミックEQ", "B: Dynamic EQ" },
                                                 { "案C サプレッサー", "C: Suppressor" } }};''')
rep('''取ろうとすると、ハイカットなら本体の空気感、ゲートなら余韻まで削ってしまいます。「聞こえない汚れは触らない」のも大事な判断です。",
                     "Noise 45 dB below the source and above 15 kHz is practically inaudible in the music. A high cut would dull the air, a gate would chop the tails.''',
'''取ろうとすると、ハイカットでもベルでも本体の空気感まで削ってしまいます。「聞こえない汚れは触らない」のも大事な判断です。",
                     "Noise 45 dB below the source and above 15 kHz is practically inaudible in the music. A high cut or a bell would dull the air as well.''')
rep('''        case MethodQ::MultiAnswer: case MethodQ::MultiAnswerDyn: case MethodQ::None: default: return { "", "" };''',
    '''        case MethodQ::MultiAnswer: case MethodQ::MultiAnswerDyn: case MethodQ::MultiAnswerReso: case MethodQ::None: default: return { "", "" };''')
rep('struct ToolSet { bool hpf = false, lpf = false, gate = false;', 'struct ToolSet { bool hpf = false, lpf = false, gate = false, reso = false;')
rep('    t.nDyn = m.nDyn; t.lockedDynType = m.dynType; t.gate = m.gate;', '    t.nDyn = m.nDyn; t.lockedDynType = m.dynType; t.gate = m.gate; t.reso = m.reso;')
rep('        case MethodQ::Restraint: t.lpf = choice == 1; t.gate = choice == 2; break;',
    '''        case MethodQ::Restraint: t.lpf = choice == 1; t.nBands = choice == 2 ? 1 : 0; break;
        case MethodQ::MultiAnswerReso: t.nBands = choice == 0 ? 3 : 0; t.nDyn = choice == 1 ? 2 : 0; t.lockedDynType = 0; t.reso = choice == 2; break;''')

# hints / explanations
rep('''        case DirtType::Peak: case DirtType::DynPeak:
        {
            const double lo = it.freq / 1.6''', '''        case DirtType::MovingRes:
            return J ("共鳴は 1〜8kHz のどこかで、音程が変わるたびに場所を変えます。Dirty（赤）のスペクトルで、細いトゲが出たり動いたりする所を見て。固定の位置はありません。",
                      "The resonances sit somewhere in 1–8 kHz and move whenever the note changes. Watch the thin spikes on Dirty (red) appear and move. There is no fixed spot.");
        case DirtType::Peak: case DirtType::DynPeak:
        {
            const double lo = it.freq / 1.6''')
rep('''        case DirtType::DynPeak:
            r = juce::String::fromUTF8 (ja ? "答えの目安：周波数 " ''', '''        case DirtType::MovingRes:
            r = juce::String::fromUTF8 (ja ? "答えの目安：Depth 60〜90%、Selectivity 2〜4dB、Max GR 9〜12dB、Lo 1kHz・Hi 8kHz、Attack 2〜5ms、Release 50〜100ms"
                                           : "Answer guide: Depth 60–90 %, Selectivity 2–4 dB, Max GR 9–12 dB, Lo 1 kHz / Hi 8 kHz, attack 2–5 ms, release 50–100 ms");
            break;
        case DirtType::DynPeak:
            r = juce::String::fromUTF8 (ja ? "答えの目安：周波数 " ''')
rep('''        case DirtType::DynPeak:
            if (dynType == 1)''', '''        case DirtType::MovingRes:
            return J ("解説：レゾナンスサプレッサーは、スペクトルを細かく分けて「周りより飛び出している所」だけを、その瞬間だけ削ります。共鳴が音程と一緒に動いても追いかけられるのが、固定EQ・ダイナミックEQとの違いです。かけすぎると楽器本来の倍音まで削って平板になるので、Depth と Max GR は控えめから。",
                      "Why: a resonance suppressor splits the spectrum finely and cuts only what sticks out above its surroundings, only at that moment. Unlike static or dynamic EQ it follows resonances that move with the notes. Too much removes the instrument's own harmonics and flattens it, so start with modest Depth and Max GR.");
        case DirtType::DynPeak:
            if (dynType == 1)''')
open(p, 'w').write(s)
print('ok')
