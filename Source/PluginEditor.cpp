#include "PluginEditor.h"
#include "CoachText.h"

using namespace ui;
using namespace cltext;

#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "0.2.12"
#endif

namespace
{
constexpr double kFMin = 20.0, kFMax = 20000.0;
constexpr double kEqRange = 24.0;
constexpr double kSpecRange = 72.0;
constexpr float  kRulerH = 22.0f;

juce::Colour propColour (const juce::NamedValueSet& props, const juce::Identifier& key, juce::Colour fallback)
{
    if (const auto* v = props.getVarPointer (key))
        return juce::Colour ((juce::uint32) (juce::int64) *v);
    return fallback;
}

namespace fl = jpk::flat;
using jpk::flat::ArcKnob;
void drawPanelSurface (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill = ui::kPanel, juce::Colour = ui::kAccent, bool = true)
{
    if (r.isEmpty()) return;
    g.setColour (fill); g.fillRect (r);
}

void drawHardwareChassis (juce::Graphics& g, juce::Rectangle<float> r)
{
    if (r.isEmpty()) return;
    g.setColour (ui::kPanel); g.fillRect (r);
}

// A tool group: a raised-free tonal block with a caps title and a small colour tick before it.
void drawHardwareModuleBay (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, juce::Colour accent)
{
    if (r.isEmpty()) return;
    g.setColour (ui::kRackTop.darker (0.35f)); g.fillRect (r);
    g.setColour (accent); g.fillRect (r.getX() + 10, r.getY() + 10, 3, 12);
    g.setColour (fl::col::sub); g.setFont (fl::caps (11.0f, 0.1f));
    g.drawText (title.toUpperCase(), r.getX() + 20, r.getY() + 4, r.getWidth() - 28, 24, juce::Justification::centredLeft, false);
}

// Vertical GR meter in the flat language: ring track, red fill from the top, white value above.
void drawLedVerticalGrMeter (juce::Graphics& g, juce::Rectangle<int> area, float grDb, float maxDb, float rangeMarkerDb)
{
    if (area.isEmpty()) return;
    auto ga = area;
    g.setColour (grDb > 0.1f ? fl::col::text : fl::col::sub); g.setFont (fl::mono (11.0f));
    g.drawText (grDb > 0.05f ? "-" + juce::String (grDb, maxDb > 30.0f ? 0 : 1) : "0.0", ga.removeFromTop (16), juce::Justification::centred, false);
    g.setColour (fl::col::sub); g.setFont (fl::caps (11.0f, 0.08f));
    g.drawText ("GR", ga.removeFromBottom (14), juce::Justification::centred, false);
    auto well = ga.withSizeKeepingCentre (fl::dim::meterBarW, ga.getHeight()).toFloat();
    g.setColour (fl::col::ring); g.fillRect (well);
    const float frac = juce::jlimit (0.0f, 1.0f, grDb / std::max (1.0f, maxDb));
    g.setColour (fl::col::gr); g.fillRect (well.withHeight (well.getHeight() * frac));
    if (rangeMarkerDb > 0.0f)
    {
        const float ry = well.getY() + well.getHeight() * juce::jlimit (0.0f, 1.0f, rangeMarkerDb / std::max (1.0f, maxDb));
        g.setColour (fl::col::target); g.fillRect (well.getX() - 3.0f, ry - 1.0f, well.getWidth() + 6.0f, 2.0f);
    }
}

void drawPill (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Colour colour, const juce::Font&)
{
    if (r.isEmpty()) return;
    g.setColour (fl::col::raised); g.fillRect (r);
    g.setColour (colour); g.setFont (fl::caps (11.0f, 0.08f));
    g.drawFittedText (text.toUpperCase(), r.toNearestInt().reduced (4, 1), juce::Justification::centred, 1);
}

void drawEyebrow (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text)
{
    g.setColour (fl::col::sub); g.setFont (fl::caps (11.0f, 0.12f));
    g.drawText (text.toUpperCase(), r, juce::Justification::centredLeft, false);
}
}

//==============================================================================
// Flat Instrument look for the stock JUCE widgets (square, tonal, no borders)
void LabLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                       float pos, float start, float end, juce::Slider& slider)
{
    const bool en = slider.isEnabled();
    const bool bipolar = (bool) slider.getProperties().getWithDefault ("bipolar", false);
    const int ds = (int) slider.getProperties().getWithDefault ("dsize", 1);
    const float D = juce::jmin ((float) juce::jmin (width, height) - 6.0f, ds == 0 ? 84.0f : (ds == 1 ? 68.0f : 52.0f));
    const float k = juce::jlimit (0.5f, 1.0f, D / 84.0f);
    const float w = D >= 76.0f ? 7.0f : (D >= 60.0f ? 6.0f : 5.0f);
    const float rr = D * 0.5f - w * 0.5f;
    const float cx = (float) x + (float) width * 0.5f, cy = (float) y + (float) height * 0.5f;
    const float ang = start + pos * (end - start);
    juce::Path track; track.addCentredArc (cx, cy, rr, rr, 0.0f, start, end, true);
    g.setColour (fl::col::ring); g.strokePath (track, juce::PathStrokeType (w));
    const float from = bipolar ? start + (float) slider.valueToProportionOfLength (0.0) * (end - start) : start;
    if (std::abs (ang - from) > 0.002f)
    {
        juce::Path val; val.addCentredArc (cx, cy, rr, rr, 0.0f, juce::jmin (from, ang), juce::jmax (from, ang), true);
        g.setColour (en ? juce::Colours::white : fl::col::sub.withAlpha (0.85f)); g.strokePath (val, juce::PathStrokeType (w));
    }
    g.setColour (en ? fl::col::text : fl::col::sub);
    g.drawLine (cx + std::sin (ang) * 13.0f * k, cy - std::cos (ang) * 13.0f * k, cx + std::sin (ang) * 34.0f * k, cy - std::cos (ang) * 34.0f * k, 2.0f);
}

void LabLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    const auto& props = b.getProperties();
    const bool bar = (bool) props.getWithDefault ("bar", false), hot = (bool) props.getWithDefault ("hot", false);
    juce::Colour bg = bar ? (on ? fl::col::barSel : fl::col::barBtn) : (on ? fl::col::selected : fl::col::raised);
    if (hot) bg = fl::col::hotBg;
    if (b.isEnabled() && over) bg = bg.brighter (0.08f);
    if (b.isEnabled() && down) bg = hot ? bg.darker (0.12f) : (bar ? fl::col::barSel : fl::col::selected);
    g.setColour (bg); g.fillRect (r);
    if (props.contains ("moduleOn") && (bool) props["moduleOn"])
        fl::drawDot (g, r.getRight() - 7.0f, r.getY() + 7.0f, 5.0f, fl::col::text);
}

void LabLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool on = b.getToggleState();
    const bool dot = (bool) b.getProperties().getWithDefault ("hasLed", false);
    const bool hot = (bool) b.getProperties().getWithDefault ("hot", false);
    const bool tight = (bool) b.getProperties().getWithDefault ("tight", false);
    const auto font = tight ? fl::caps (11.0f, 0.02f) : fl::caps (11.0f, 0.06f);
    const bool keep = (bool) b.getProperties().getWithDefault ("keepCase", false);
    const auto txt = keep ? b.getButtonText() : b.getButtonText().toUpperCase();
    const float a = b.isEnabled() ? 1.0f : 0.4f;
    auto r = b.getLocalBounds().toFloat();
    const float tw = fl::textWidth (font, txt), dd = tight ? 6.0f : 7.0f, gap = tight ? 4.0f : 7.0f;
    const bool showDot = dot && on;
    float x = juce::jmax (6.0f, r.getCentreX() - (tw + (showDot ? dd + gap : 0.0f)) * 0.5f);
    if (showDot) { fl::drawDot (g, x + dd * 0.5f, r.getCentreY(), dd, fl::col::text.withMultipliedAlpha (a)); x += dd + gap; }
    g.setColour ((hot ? fl::col::hotFg : fl::col::text).withMultipliedAlpha (a)); g.setFont (font);
    if (hot) { g.drawText (txt, b.getLocalBounds(), juce::Justification::centred, false); return; }
    if (keep) { g.setFont (fl::sans (12.5f, on)); g.drawText (txt, b.getLocalBounds().reduced (10, 0), juce::Justification::centred, false); return; }
    g.drawText (txt, juce::Rectangle<float> (x, r.getY(), juce::jmax (0.0f, r.getRight() - 3.0f - x), r.getHeight()).toNearestInt(), juce::Justification::centredLeft, false);
}

void LabLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool down, int, int, int, int, juce::ComboBox& box)
{
    g.setColour (down ? fl::col::selected : fl::col::raised); g.fillRect (0, 0, width, height);
    juce::Path tri; const float cx = (float) width - 12.0f, cy = (float) height * 0.5f;
    tri.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (box.isEnabled() ? fl::col::sub : fl::col::sub.withAlpha (0.35f)); g.fillPath (tri);
}

void LabLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    juce::Colour bg = on ? fl::col::selected : fl::col::raised;
    if (b.isEnabled() && over) bg = bg.brighter (0.08f);
    g.setColour (bg); g.fillRect (r);
    const auto font = fl::caps (11.0f, 0.06f);
    const auto txt = b.getButtonText().toUpperCase();
    const float tw = fl::textWidth (font, txt), dd = 7.0f, gap = 7.0f;
    float x = juce::jmax (6.0f, r.getCentreX() - (tw + (on ? dd + gap : 0.0f)) * 0.5f);
    if (on) { fl::drawDot (g, x + dd * 0.5f, r.getCentreY(), dd, fl::col::text); x += dd + gap; }
    g.setColour (fl::col::text.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f)); g.setFont (font);
    g.drawText (txt, juce::Rectangle<float> (x, r.getY(), juce::jmax (0.0f, r.getRight() - 3.0f - x), r.getHeight()).toNearestInt(), juce::Justification::centredLeft, false);
}

void LabLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    const bool isSliderReadout = dynamic_cast<juce::Slider*> (label.getParentComponent()) != nullptr;
    if (isSliderReadout && ! label.isBeingEdited())
    {
        g.setColour (label.isEnabled() ? fl::col::text : fl::col::sub); g.setFont (fl::mono (13.0f));
        g.drawFittedText (label.getText().replace ("-", juce::String::fromUTF8 ("\xe2\x88\x92")), label.getLocalBounds(), juce::Justification::centred, 1);
        return;
    }
    LookAndFeel_V4::drawLabel (g, label);
}

//==============================================================================
// SpectrumView — Modern EQ Analyzer Canvas
float SpectrumView::xForFreq (double f) const  { return (float) (std::log (f / kFMin) / std::log (kFMax / kFMin)) * (float) getWidth(); }
double SpectrumView::freqForX (float x) const  { return kFMin * std::pow (kFMax / kFMin, juce::jlimit (0.0, 1.0, (double) x / std::max (1, getWidth()))); }
float SpectrumView::yForEqDb (double db) const { return (float) (getHeight() * (0.52 - db / (2.0 * kEqRange))); }
double SpectrumView::eqDbForY (float y) const  { return (0.52 - (double) y / std::max (1, getHeight())) * 2.0 * kEqRange; }

juce::Point<float> SpectrumView::nodePos (int node, const cl::ChainParams& p) const
{
    if (node == kHpfNode) return { xForFreq (p.hpfFreq), yForEqDb (0.0) };
    if (node == kLpfNode) return { xForFreq (p.lpfFreq), yForEqDb (0.0) };
    if (node >= kDynNode0) return { xForFreq (p.dyn[(size_t) (node - kDynNode0)].freq), yForEqDb (0.0) };
    return { xForFreq (p.bFreq[(size_t) node]), yForEqDb (p.bGain[(size_t) node]) };
}

int SpectrumView::hitNode (juce::Point<float> pos) const
{
    const auto p = proc.readChainParams();
    const auto t = proc.getTools();
    int best = -1; float bestD = 17.0f;
    auto test = [&] (int node) { const float d = nodePos (node, p).getDistanceFrom (pos); if (d < bestD) { bestD = d; best = node; } };
    for (int b = 0; b < t.nBands; ++b) test (b);
    for (int k = 0; k < t.nDyn; ++k) test (kDynNode0 + k);
    if (t.hpf) test (kHpfNode);
    if (t.lpf) test (kLpfNode);
    return best;
}

void SpectrumView::tick()
{
    const auto& an = proc.getAnalyzer();
    if (an.displayedSamples() != lastSamples) { lastSamples = an.displayedSamples(); staleTicks = 0; } else ++staleTicks;
    const bool stopped = staleTicks > 8;   // the host no longer calls us: let the curves fall

    float raw[3][kSpecPts];
    float peak = -200.0f;
    for (int s = 0; s < 3; ++s)
        for (int i = 0; i < kSpecPts; ++i)
        {
            raw[s][i] = stopped ? -200.0f : an.displayDb (s, std::min (kFMax, 20.0 * std::pow (2.0, i / 12.0)));
            if (s == cl::kClean) peak = std::max (peak, raw[s][i]);
        }
    // The level reference follows the programme only while there is one: up quickly, down at 3 dB/s, held in silence
    // (following silence moved every curve to the top of the graph).
    if (peak > -85.0f)
    {
        if (! refSet) { specRef = peak; refSet = true; }
        else if (peak > specRef) specRef += 0.15f * (peak - specRef);
        else specRef = std::max (peak, specRef - 0.1f);
    }
    const float floorDb = specRef - (float) kSpecRange - 3.0f;
    for (int s = 0; s < 3; ++s) bal[s].step (raw[s], kSpecPts, floorDb);
}

void SpectrumView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const int W = getWidth(), H = getHeight();
    const bool isJa = proc.isJapanese();

    // Deep obsidian analyzer glass background
    juce::ColourGradient glass (juce::Colour (0xff151a21), 0.0f, kRulerH,
                                juce::Colour (0xff151a21), 0.0f, (float) H, false);
    g.setGradientFill (glass);
    g.fillRect (r);

    // Top acoustic band ruler (Pro-Q / Mastering EQ style)
    {
        auto ruler = juce::Rectangle<float> (1.0f, 1.0f, (float) W - 2.0f, kRulerH);
        g.setColour (juce::Colour (0xff1c242e));
        g.fillRect (ruler);
        g.setColour (juce::Colour (0xff2b3542));
        g.drawHorizontalLine ((int) kRulerH, 1.0f, (float) W - 1.0f);

        struct BandZone { double f0, f1; const char* ja; const char* en; };
        static const BandZone zones[] {
            { 20.0,   60.0,    "超低域 SUB",       "SUB" },
            { 60.0,   250.0,   "低域 LOW",         "LOW / BASS" },
            { 250.0,  500.0,   "中低域 LOW-MID",   "LOW-MID" },
            { 500.0,  2000.0,  "中域 MID",         "MID" },
            { 2000.0, 6000.0,  "中高域 PRESENCE",  "PRESENCE" },
            { 6000.0, 20000.0, "高域 AIR",         "AIR / HIGH" }
        };
        g.setFont (uiFont (11.0f, true));
        for (int i = 0; i < 6; ++i)
        {
            const float x0 = xForFreq (zones[i].f0);
            const float x1 = xForFreq (zones[i].f1);
            if (i < 5)
            {
                g.setColour (juce::Colour (0xff2b3542));
                g.drawVerticalLine ((int) x1, 2.0f, kRulerH);
            }
            g.setColour (kMuted.withAlpha (0.85f));
            g.drawFittedText (juce::String::fromUTF8 (isJa ? zones[i].ja : zones[i].en),
                              juce::Rectangle<int> ((int) x0 + 3, 2, std::max (10, (int) (x1 - x0) - 6), (int) kRulerH - 3),
                              juce::Justification::centred, 1);
        }
    }

    // Sub-logarithmic minor frequency grid + major frequency lines
    for (double f : { 30.0, 40.0, 60.0, 70.0, 80.0, 90.0, 300.0, 400.0, 600.0, 700.0, 800.0, 900.0, 3000.0, 4000.0, 6000.0, 8000.0, 15000.0 })
    {
        g.setColour (juce::Colour (0xff1c242e));
        g.drawVerticalLine ((int) xForFreq (f), kRulerH + 1.0f, (float) H - 18.0f);
    }

    g.setFont (uiFont (11.0f));
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = xForFreq (f);
        g.setColour (juce::Colour (0xff1c242e));
        g.drawVerticalLine ((int) x, kRulerH + 1.0f, (float) H - 17.0f);
        g.setColour (kMuted.withAlpha (0.85f));
        const juce::String lbl = f >= 1000.0 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f);
        const int lx = (f >= 19000.0) ? W - 38 : (int) x + 3;
        g.drawText (lbl, lx, H - 17, 34, 14, f >= 19000.0 ? juce::Justification::right : juce::Justification::left);
    }

    for (double db : { -18.0, -12.0, -6.0, 0.0, 6.0, 12.0 })
    {
        const float y = yForEqDb (db);
        if (y < kRulerH + 4.0f || y > (float) H - 20.0f) continue;
        g.setColour (db == 0.0 ? juce::Colour (0xff3b485a) : juce::Colour (0xff1c242e));
        g.drawHorizontalLine ((int) y, 1.0f, (float) W - 1.0f);
        g.setColour (db == 0.0 ? kText.withAlpha (0.7f) : kMuted.withAlpha (0.8f));
        g.drawText (db == 0.0 ? "0 dB" : ((db > 0 ? "+" : "") + juce::String ((int) db)),
                    W - 42, (int) y - 13, 36, 12, juce::Justification::right);
    }

    // Real-time 3-way spectra (Clean / Dirty / Processed)
    const int mon = (int) proc.apvts.getRawParameterValue (pid::monitor)->load();
    float xs[kSpecPts], ys[kSpecPts];

    auto drawSpec = [&] (int sig, juce::Colour c, int fillMode, float thickness)
    {
        if (bal[sig].size() != kSpecPts) return;
        for (int i = 0; i < kSpecPts; ++i)
        {
            xs[i] = xForFreq (std::min (kFMax, 20.0 * std::pow (2.0, i / 12.0)));
            const float db = bal[sig][i] - specRef;
            ys[i] = juce::jlimit (kRulerH + 2.0f, (float) H - 18.0f, (float) (kRulerH + (H - kRulerH) * (0.06 - db / kSpecRange)));
        }
        juce::Path path;
        path.startNewSubPath (xs[0], ys[0]);
        jpk::smoothCurveTo (path, xs, ys, kSpecPts);
        if (fillMode > 0)
        {
            juce::Path f (path);
            f.lineTo ((float) W, (float) H - 18.0f);
            f.lineTo (0.0f, (float) H - 18.0f);
            f.closeSubPath();
            juce::ColourGradient sg (c.withAlpha (fillMode == 2 ? 0.22f : 0.08f), 0.0f, kRulerH + 20.0f,
                                     c.withAlpha (0.01f), 0.0f, (float) H - 18.0f, false);
            g.setGradientFill (sg);
            g.fillPath (f);
        }
        g.setColour (c);
        g.strokePath (path, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    drawSpec (cl::kDirty, kDirty.withAlpha (mon == 1 ? 0.95f : 0.78f), mon == 1 ? 1 : 0, mon == 1 ? 1.8f : 1.35f);
    drawSpec (cl::kClean, kClean.withAlpha (mon == 0 ? 0.95f : 0.72f), 0, mon == 0 ? 1.8f : 1.3f);
    drawSpec (cl::kProc,  kAccent.withAlpha (mon >= 2 ? 0.98f : 0.85f), 2, mon >= 2 ? 1.9f : 1.5f);

    // Reveal answer markers
    if (proc.isRevealed())
    {
        g.setFont (uiFont (11.0f, true));
        for (const auto& it : proc.getChallenge().items)
        {
            if (it.type == cl::DirtType::None) continue;
            juce::String label; juce::Array<double> fs;
            if (it.type == cl::DirtType::Peak)   { fs.add (it.freq); label = u8 (peakName (it.category, isJa)) + " +" + juce::String (it.gainDb, 1) + "dB Q" + juce::String (it.q, 1); }
            if (it.type == cl::DirtType::Hum)    { for (int h = 1; h <= (int) it.q; ++h) fs.add (it.freq * h); label = u8 (isJa ? "ハム " : "Hum ") + juce::String ((int) it.freq) + "Hz"; }
            if (it.type == cl::DirtType::Rumble) { fs.add (it.freq); label = u8 (isJa ? "ランブル ≤" : "Rumble ≤") + fmtHz (it.freq); }
            if (it.type == cl::DirtType::Hiss)   { fs.add (it.freq); label = u8 (isJa ? "高域ノイズ ≥" : "HF noise ≥") + fmtHz (it.freq); }
            if (it.type == cl::DirtType::MovingRes) { fs.add (it.freq); fs.add (it.freq * 3.5); label = u8 (isJa ? "動く共鳴 " : "Moving resonances ") + juce::String (it.category) + u8 (isJa ? "つ  " : "  ") + fmtHz (it.freq) + "–" + fmtHz (it.freq * 3.5) + " +" + juce::String (it.gainDb, 1) + "dB"; }
            if (it.type == cl::DirtType::DynPeak) { fs.add (it.freq); label = u8 (isJa ? "強い時だけの山 " : "Dynamic peak ") + fmtHz (it.freq) + " +" + juce::String (it.gainDb, 1) + "dB"; }
            g.setColour (kGold.withAlpha (0.85f));
            for (double f : fs) { const float x = xForFreq (f); g.drawLine (x, kRulerH + 4.0f, x, (float) H - 20.0f, 1.1f); }
            const float x0 = xForFreq (fs[0]);
            auto tagRect = juce::Rectangle<float> (juce::jlimit (6.0f, (float) W - 236.0f, x0 + 4.0f), kRulerH + 5.0f, 230.0f, 18.0f);
            g.setColour (juce::Colour (0xe0151a21));
            g.fillRect (tagRect);
            g.setColour (kGold);
            g.drawText (label, tagRect.toNearestInt().reduced (5, 0), juce::Justification::centredLeft);
        }
    }

    const auto p = proc.readChainParams();
    const auto t = proc.getTools();
    const double sr = proc.getSampleRateSafe();
    float gr[cl::kNumDyn];
    for (int k = 0; k < cl::kNumDyn; ++k) gr[k] = proc.getGainReduction (k);
    const float y0 = yForEqDb (0.0);

    // Individual band shaded responses (Pro-Q / Kirchhoff-EQ style)
    if (! editor.needsMethodChoice())
    {
        for (int b = 0; b < t.nBands; ++b)
        {
            if (! p.bOn[(size_t) b] || std::abs (p.bGain[(size_t) b]) < 0.08f) continue;
            const bool highlight = (editor.selectedBand() == b || hoverNode == b || dragNode == b);
            const auto coeffs = cl::rbjPeak (sr, p.bFreq[(size_t) b], p.bQ[(size_t) b], p.bGain[(size_t) b]);
            juce::Path fillPath, strokePath;
            fillPath.startNewSubPath (0.0f, y0);
            for (int x = 0; x <= W; x += 3)
            {
                const double db = juce::Decibels::gainToDecibels (cl::magnitude (coeffs, sr, freqForX ((float) x)), -60.0);
                const float y = juce::jlimit (kRulerH, (float) H - 18.0f, yForEqDb (db));
                fillPath.lineTo ((float) x, y);
                if (x == 0) strokePath.startNewSubPath ((float) x, y); else strokePath.lineTo ((float) x, y);
            }
            fillPath.lineTo ((float) W, y0);
            fillPath.closeSubPath();
            const juce::Colour bandCol = (p.bGain[(size_t) b] < 0.0f) ? kAccent : kGold;
            g.setColour (bandCol.withAlpha (highlight ? 0.20f : 0.08f));
            g.fillPath (fillPath);
            if (highlight && t.nBands > 1)
            {
                g.setColour (bandCol.withAlpha (0.55f));
                g.strokePath (strokePath, juce::PathStrokeType (1.1f));
            }
        }

        // Dynamic EQ range preview (dashed) + live dynamic cut shading
        for (int k = 0; k < t.nDyn; ++k)
        {
            const auto& d = p.dyn[(size_t) k];
            if (! d.on) continue;
            if (d.rangeDb > 0.2f)
            {
                const auto rngCoeffs = cl::CleanChain::dynCoeffs (d, sr, -d.rangeDb);
                juce::Path rngPath;
                for (int x = 0; x <= W; x += 4)
                {
                    const double db = juce::Decibels::gainToDecibels (cl::magnitude (rngCoeffs, sr, freqForX ((float) x)), -60.0);
                    const float y = juce::jlimit (kRulerH, (float) H - 18.0f, yForEqDb (db));
                    if (x == 0) rngPath.startNewSubPath ((float) x, y); else rngPath.lineTo ((float) x, y);
                }
                juce::Path dashed;
                const float dashLengths[2] { 4.0f, 4.0f };
                juce::PathStrokeType (1.0f).createDashedStroke (dashed, rngPath, dashLengths, 2);
                g.setColour (kAmber.withAlpha (0.38f));
                g.fillPath (dashed);
            }
            if (gr[k] > 0.05f)
            {
                const auto dynC = cl::CleanChain::dynCoeffs (d, sr, -gr[k]);
                juce::Path dynFill;
                dynFill.startNewSubPath (0.0f, y0);
                for (int x = 0; x <= W; x += 3)
                {
                    const double db = juce::Decibels::gainToDecibels (cl::magnitude (dynC, sr, freqForX ((float) x)), -60.0);
                    dynFill.lineTo ((float) x, juce::jlimit (kRulerH, (float) H - 18.0f, yForEqDb (db)));
                }
                dynFill.lineTo ((float) W, y0);
                dynFill.closeSubPath();
                g.setColour (kAmber.withAlpha (0.24f));
                g.fillPath (dynFill);
            }
        }
    }

    // Resonance suppressor: inactive band curtains + Soothe-style live delta reduction curve
    if (t.reso)
    {
        if (p.reso.on)
        {
            const float xLo = xForFreq (p.reso.loHz), xHi = xForFreq (p.reso.hiHz);
            g.setColour (juce::Colours::black.withAlpha (0.28f));
            if (xLo > 1.0f) g.fillRect (1.0f, kRulerH + 1.0f, xLo - 1.0f, (float) H - kRulerH - 19.0f);
            if (xHi < (float) W - 1.0f) g.fillRect (xHi, kRulerH + 1.0f, (float) W - 1.0f - xHi, (float) H - kRulerH - 19.0f);

            const float dl[2] { 4.0f, 4.0f };
            g.setColour (kAmber.withAlpha (0.75f));
            g.drawDashedLine (juce::Line<float> (xLo, kRulerH + 2.0f, xLo, (float) H - 20.0f), dl, 2, 1.2f);
            g.drawDashedLine (juce::Line<float> (xHi, kRulerH + 2.0f, xHi, (float) H - 20.0f), dl, 2, 1.2f);
        }

        juce::Path rp, line;
        rp.startNewSubPath (0.0f, y0);
        bool started = false;
        for (int i = 0; i < jpk::ResonanceSuppressor::kDisp; ++i)
        {
            const float grDb = proc.resoDisplayGr (i);
            const float x = xForFreq (jpk::ResonanceSuppressor::displayFreq (i));
            const float y = juce::jlimit (y0, (float) H - 18.0f, yForEqDb (grDb));
            rp.lineTo (x, y);
            if (grDb < -0.05f) { if (! started) { line.startNewSubPath (x, y0); started = true; } line.lineTo (x, y); }
            else if (started) { line.lineTo (x, y0); started = false; }
        }
        rp.lineTo ((float) W, y0);
        rp.closeSubPath();
        juce::ColourGradient rg (kAmber.withAlpha (0.14f), 0.0f, y0, kAmber.withAlpha (0.44f), 0.0f, (float) H * 0.85f, false);
        g.setGradientFill (rg);
        g.fillPath (rp);
        g.setColour (kAmber);
        g.strokePath (line, juce::PathStrokeType (1.5f));
    }

    // Composite EQ curve with subtle studio glow
    juce::Path curve;
    for (int x = 0; x <= W; x += 2)
    {
        const double db = juce::Decibels::gainToDecibels (cl::CleanChain::magnitudeAt (p, sr, freqForX ((float) x), gr), -60.0);
        const float y = juce::jlimit (kRulerH, (float) H - 2.0f, yForEqDb (db));
        if (x == 0) curve.startNewSubPath ((float) x, y); else curve.lineTo ((float) x, y);
    }
    g.setColour (kCurve.withAlpha (0.14f));
    g.strokePath (curve, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (kCurve);
    g.strokePath (curve, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Draggable band handles (only tools allowed by the mission)
    g.setFont (uiFont (11.0f, true));
    for (int b = 0; b < t.nBands; ++b)
    {
        const auto pos = nodePos (b, p);
        const bool on = p.bOn[(size_t) b], sel = editor.selectedBand() == b, hov = (hoverNode == b || dragNode == b);
        const float rad = (sel || hov) ? 10.5f : 8.8f;
        if (sel || hov)
        {
            g.setColour (kAccent.withAlpha (0.28f));
            g.fillEllipse (pos.x - rad - 3.5f, pos.y - rad - 3.5f, (rad + 3.5f) * 2.0f, (rad + 3.5f) * 2.0f);
        }
        g.setColour (on ? kAccent : juce::Colour (0xff222a35));
        g.fillEllipse (pos.x - rad, pos.y - rad, rad * 2.0f, rad * 2.0f);
        g.setColour (sel ? kCurve : (on ? kAccent.brighter (0.4f) : kMuted.withAlpha (0.8f)));
        g.drawEllipse (pos.x - rad, pos.y - rad, rad * 2.0f, rad * 2.0f, sel ? 1.6f : 1.2f);
        g.setColour (on ? juce::Colour (0xff0b1015) : kMuted);
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (pos.x - rad, pos.y - rad, rad * 2.0f, rad * 2.0f), juce::Justification::centred);
    }
    for (int k = 0; k < t.nDyn; ++k)
    {
        const auto& d = p.dyn[(size_t) k];
        const auto pos = nodePos (kDynNode0 + k, p);
        g.setColour (kGold.withAlpha (0.18f));
        g.fillRect (pos.x - 3.0f, pos.y, 6.0f, std::max (0.0f, yForEqDb (-d.rangeDb) - pos.y));
        g.setColour (kAmber);
        g.fillRect (pos.x - 3.0f, pos.y, 6.0f, std::max (0.0f, yForEqDb (-gr[k]) - pos.y));

        juce::Path dia;
        const bool sel = (editor.selectedDyn() == k || hoverNode == kDynNode0 + k || dragNode == kDynNode0 + k);
        const float s2 = sel ? 11.5f : 10.0f;
        dia.addQuadrilateral (pos.x, pos.y - s2, pos.x + s2, pos.y, pos.x, pos.y + s2, pos.x - s2, pos.y);
        g.setColour (d.on ? kGold : juce::Colour (0xff2b3542));
        g.fillPath (dia);
        if (sel) { g.setColour (kCurve); g.strokePath (dia, juce::PathStrokeType (1.4f)); }
        g.setColour (d.on ? juce::Colour (0xff101318) : kMuted);
        g.setFont (uiFont (11.0f, true));
        g.drawText ("D" + juce::String (k + 1), juce::Rectangle<float> (pos.x - 11, pos.y - 7, 22, 14), juce::Justification::centred);
    }
    for (int node : { (int) kHpfNode, (int) kLpfNode })
    {
        if (node == kHpfNode ? ! t.hpf : ! t.lpf) continue;
        const bool on = node == kHpfNode ? p.hpfOn : p.lpfOn;
        const auto pos = nodePos (node, p);
        const float s = (hoverNode == node || dragNode == node) ? 9.5f : 8.5f;
        auto box = juce::Rectangle<float> (pos.x - s, pos.y - s, s * 2.0f, s * 2.0f);
        g.setColour (on ? kCurve : juce::Colour (0xff2b3542));
        g.fillRect (box);
        g.setColour (on ? kAccent : kMuted.withAlpha (0.8f));
        ;
        g.setColour (on ? juce::Colour (0xff0d1117) : kMuted);
        g.setFont (uiFont (11.0f, true));
        g.drawText (node == kHpfNode ? "H" : "L", box, juce::Justification::centred);
    }

    // Outer glass frame
    g.setColour (kLine.brighter (0.28f));
    ;

    if (editor.needsMethodChoice())
    {
        g.setColour (juce::Colours::black.withAlpha (0.60f));
        g.fillRect (r);
        return;
    }

    // Pro-Q style floating inline readout pill for hovered/dragged (or active selected) node
    int pillNode = dragNode >= 0 ? dragNode : hoverNode;
    if (pillNode < 0)
    {
        if (t.nBands > 0 && p.bOn[(size_t) editor.selectedBand()] && std::abs (p.bGain[(size_t) editor.selectedBand()]) > 0.15f)
            pillNode = editor.selectedBand();
        else if (t.nDyn > 0 && p.dyn[(size_t) editor.selectedDyn()].on)
            pillNode = kDynNode0 + editor.selectedDyn();
        else if (t.hpf && t.nBands == 0 && p.hpfOn && p.hpfFreq > 21.0f)
            pillNode = kHpfNode;
        else if (t.lpf && t.nBands == 0 && p.lpfOn && p.lpfFreq < 19800.0f)
            pillNode = kLpfNode;
    }
    if (pillNode >= 0)
    {
        juce::String info;
        juce::Colour pillAccent = kAccent;
        const auto pos = nodePos (pillNode, p);
        static const char* slopes[4] { "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct" };
        if (pillNode == kHpfNode)
        {
            info = "HPF   " + fmtHz (p.hpfFreq) + "  |  " + slopes[juce::jlimit (0, 3, p.hpfSlope)];
            pillAccent = kCurve;
        }
        else if (pillNode == kLpfNode)
        {
            info = "LPF   " + fmtHz (p.lpfFreq) + "  |  " + slopes[juce::jlimit (0, 3, p.lpfSlope)];
            pillAccent = kCurve;
        }
        else if (pillNode >= kDynNode0)
        {
            const int dk = pillNode - kDynNode0;
            const auto& d = p.dyn[(size_t) dk];
            info = "D" + juce::String (dk + 1) + "   " + fmtHz (d.freq)
                   + "  |  Thr " + juce::String (d.thrDb, 1) + " dB  |  GR -" + juce::String (gr[dk], 1) + " dB";
            pillAccent = kGold;
        }
        else if (pillNode < t.nBands)
        {
            const float gDb = p.bGain[(size_t) pillNode];
            info = "B" + juce::String (pillNode + 1) + "   " + fmtHz (p.bFreq[(size_t) pillNode])
                   + "  |  " + (gDb >= 0.0f ? "+" : "") + juce::String (gDb, 1) + " dB"
                   + "  |  Q " + juce::String (p.bQ[(size_t) pillNode], 2);
            pillAccent = kAccent;
        }
        if (info.isNotEmpty())
        {
            const float pw = (pillNode >= kDynNode0) ? 236.0f : 206.0f, ph = 23.0f;
            const float px = juce::jlimit (8.0f, (float) W - pw - 8.0f, pos.x - pw * 0.5f);
            const float py = (pos.y + 38.0f < (float) H - 36.0f) ? (pos.y + 15.0f) : (pos.y - ph - 15.0f);
            juce::Rectangle<float> pr (px, juce::jmax (kRulerH + 24.0f, py), pw, ph);
            g.setColour (juce::Colour (0xf0222a35));
            g.fillRect (pr);
            g.setColour (pillAccent.withAlpha (0.8f));
            ;
            g.setColour (kText);
            g.setFont (uiFont (11.0f, true));
            g.drawFittedText (info, pr.toNearestInt().reduced (7, 1), juce::Justification::centred, 1);
        }
    }

    // Compact signal legend (top-right below acoustic band ruler) + subtle gesture hint (bottom-right)
    g.setFont (uiFont (11.0f, true));
    int lx = W - 328;
    const int ly = (int) kRulerH + 7;
    for (auto [c, txt] : { std::pair<juce::Colour, juce::String> { kClean, "Clean" },
                           { kDirty, "Dirty" }, { kAccent, "Processed" }, { kCurve, "EQ" } })
    {
        g.setColour (c);
        g.fillRect ((float) lx, (float) ly + 5.0f, 11.0f, 3.0f);
        g.setColour (kMuted.brighter (0.15f));
        g.drawText (txt, lx + 15, ly, 66, 14, juce::Justification::left);
        lx += 80;
    }

    if (t.nBands > 0 || t.hpf || t.lpf || t.nDyn > 0 || t.reso)
    {
        juce::String how;
        if (t.nBands > 0) how << tr2 (isJa, "○ドラッグ＝周波数・量  ", "Drag ○ = freq & gain  ")
                              << (t.lockedQ > 0.0f ? juce::String() : tr2 (isJa, "ホイール＝Q  ", "Wheel = Q  "))
                              << tr2 (isJa, "Option+クリック＝0dB  ", "Alt-click = 0 dB  ");
        if (t.nDyn > 0) how << tr2 (isJa, "◇ドラッグ＝周波数  ", "Drag ◇ = dynamic freq  ");
        if (t.hpf || t.lpf) how << tr2 (isJa, "□ドラッグ＝カット周波数  ", "Drag □ = cutoff  ");
        if (t.reso) how << tr2 (isJa, "オレンジ波形＝リアルタイム共鳴削減量", "Orange curve = live resonance suppression");
        g.setFont (uiFont (11.0f));
        g.setColour (kMuted.withAlpha (0.78f));
        g.drawText (how, 12, H - 34, W - 56, 14, juce::Justification::right);
    }
}

juce::String SpectrumView::tr2 (bool isJa, const char* jaText, const char* enText) { return juce::String::fromUTF8 (isJa ? jaText : enText); }

void SpectrumView::beginGestures (int node)
{
    auto beg = [this] (const juce::String& id) { if (auto* pr = proc.apvts.getParameter (id)) pr->beginChangeGesture(); };
    if (node == kHpfNode) beg (pid::hpfFreq);
    else if (node == kLpfNode) beg (pid::lpfFreq);
    else if (node >= kDynNode0) beg (dynId (node - kDynNode0, "Freq"));
    else { beg (bandId (node, "Freq")); beg (bandId (node, "Gain")); }
}
void SpectrumView::endGestures (int node)
{
    auto end = [this] (const juce::String& id) { if (auto* pr = proc.apvts.getParameter (id)) pr->endChangeGesture(); };
    if (node == kHpfNode) end (pid::hpfFreq);
    else if (node == kLpfNode) end (pid::lpfFreq);
    else if (node >= kDynNode0) end (dynId (node - kDynNode0, "Freq"));
    else { end (bandId (node, "Freq")); end (bandId (node, "Gain")); }
}

void SpectrumView::resetNodeToDefault (int node)
{
    auto setPlain = [this] (const juce::String& id, float v)
    {
        if (auto* pr = proc.apvts.getParameter (id))
        {
            pr->beginChangeGesture();
            pr->setValueNotifyingHost (pr->convertTo0to1 (v));
            pr->endChangeGesture();
        }
    };
    if (node == kHpfNode) setPlain (pid::hpfFreq, 20.0f);
    else if (node == kLpfNode) setPlain (pid::lpfFreq, 20000.0f);
    else if (node >= 0 && node < cl::kNumBands) setPlain (bandId (node, "Gain"), 0.0f);
}

void SpectrumView::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitNode (e.position);
    if (h != hoverNode) { hoverNode = h; setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); repaint(); }
}

void SpectrumView::mouseExit (const juce::MouseEvent&)
{
    if (hoverNode != -1) { hoverNode = -1; repaint(); }
}

void SpectrumView::mouseDown (const juce::MouseEvent& e)
{
    const int hit = hitNode (e.position);
    if (hit >= 0 && hit < cl::kNumBands) editor.selectBand (hit);
    if (hit >= kDynNode0) editor.selectDyn (hit - kDynNode0);
    if (hit >= 0 && e.mods.isAltDown())
    {
        resetNodeToDefault (hit);
        dragNode = -1;
        return;
    }
    dragNode = hit;
    if (dragNode >= 0) beginGestures (dragNode);
}

void SpectrumView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNode < 0) return;
    auto set = [this] (const juce::String& id, float v) { if (auto* pr = proc.apvts.getParameter (id)) pr->setValueNotifyingHost (pr->convertTo0to1 (v)); };
    const double f = freqForX (e.position.x);
    if (dragNode == kHpfNode) { set (pid::hpfFreq, (float) f); set (pid::hpfOn, 1.0f); return; }
    if (dragNode == kLpfNode) { set (pid::lpfFreq, (float) f); set (pid::lpfOn, 1.0f); return; }
    if (dragNode >= kDynNode0) { set (dynId (dragNode - kDynNode0, "Freq"), (float) f); set (dynId (dragNode - kDynNode0, "On"), 1.0f); return; }
    set (bandId (dragNode, "Freq"), (float) f);
    if (! e.mods.isShiftDown()) set (bandId (dragNode, "Gain"), (float) juce::jlimit (-24.0, 12.0, eqDbForY (e.position.y)));
    set (bandId (dragNode, "On"), 1.0f);
}

void SpectrumView::mouseUp (const juce::MouseEvent&)
{
    if (dragNode >= 0) endGestures (dragNode);
    dragNode = -1;
}

void SpectrumView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int n = hitNode (e.position);
    auto toggle = [this] (const juce::String& id) { if (auto* pr = proc.apvts.getParameter (id)) pr->setValueNotifyingHost (pr->getValue() > 0.5f ? 0.0f : 1.0f); };
    if (n == kHpfNode) toggle (pid::hpfOn);
    else if (n == kLpfNode) toggle (pid::lpfOn);
    else if (n >= kDynNode0) toggle (dynId (n - kDynNode0, "On"));
    else if (n >= 0) toggle (bandId (n, "On"));
}

void SpectrumView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const auto t = proc.getTools();
    const int hit = hitNode (e.position);
    if (hit >= kDynNode0)
    {
        if (auto* pr = proc.apvts.getParameter (dynId (hit - kDynNode0, "Q")))
        {
            const float q = pr->convertFrom0to1 (pr->getValue()) * std::pow (1.15f, w.deltaY * 6.0f);
            pr->beginChangeGesture(); pr->setValueNotifyingHost (pr->convertTo0to1 (juce::jlimit (0.3f, 20.0f, q))); pr->endChangeGesture();
        }
        return;
    }
    if (t.nBands == 0 || t.lockedQ > 0.0f) return;
    int b = hit;
    if (b < 0 || b >= t.nBands) b = juce::jlimit (0, t.nBands - 1, editor.selectedBand());
    if (auto* pr = proc.apvts.getParameter (bandId (b, "Q")))
    {
        const float q = pr->convertFrom0to1 (pr->getValue()) * std::pow (1.15f, w.deltaY * 6.0f);
        pr->beginChangeGesture(); pr->setValueNotifyingHost (pr->convertTo0to1 (juce::jlimit (0.3f, 100.0f, q))); pr->endChangeGesture();
    }
}

//==============================================================================
// Editor
CleanupView::CleanupView (CleanupProcessor& p)
    : proc (p), spectrum (p, *this)
{
    setLookAndFeel (&labLookAndFeel);
    auto& lf = getLookAndFeel();
    lf.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    lf.setColour (juce::Slider::thumbColourId, kAccent);
    lf.setColour (juce::TextButton::buttonColourId, kPanel);
    lf.setColour (juce::TextButton::buttonOnColourId, kAccent.darker (0.3f));
    lf.setColour (juce::ComboBox::backgroundColourId, kPanel);
    lf.setColour (juce::PopupMenu::backgroundColourId, kPanel);
    lf.setColour (juce::TextButton::textColourOffId, kText);
    lf.setColour (juce::TextButton::textColourOnId, kAccent);
    lf.setColour (juce::ComboBox::textColourId, kText);
    lf.setColour (juce::ComboBox::arrowColourId, kMuted);
    lf.setColour (juce::Slider::textBoxTextColourId, kText);
    lf.setColour (juce::Slider::textBoxBackgroundColourId, kWell);
    lf.setColour (juce::Slider::textBoxOutlineColourId, kLine);

    addAndMakeVisible (spectrum);
    for (auto* b : { &modeMyBtn, &modeLessonBtn, &prevBtn, &nextBtn, &retryBtn, &langBtn, &helpBtn }) b->getProperties().set ("bar", true);
    helpBtn.setButtonText ("HELP"); helpBtn.setToggleState (true, juce::dontSendNotification); helpBtn.getProperties().set ("hasLed", true);
    helpBtn.onClick = [this] { helpOn = ! helpOn; helpBtn.setToggleState (helpOn, juce::dontSendNotification); if (! helpOn) help.hide(); };
    addAndMakeVisible (helpBtn);
    {
        static const char* sn[3] { "DEMO", "TRACK", "SAMPLE" };
        static const int sv[3] { 1, 0, 2 };
        for (int i = 0; i < 3; ++i)
        {
            auto& b = srcBtns[(size_t) i];
            b.setButtonText (sn[i]); b.setWantsKeyboardFocus (false); b.getProperties().set ("hasLed", true); b.getProperties().set ("tight", true);
            b.onClick = [this, i] { if (auto* pr = proc.apvts.getParameter (pid::source)) pr->setValueNotifyingHost (pr->convertTo0to1 ((float) sv[i])); if (i != 1) proc.setPlaying (true); };
            addAndMakeVisible (b);
        }
        autoBtn.setButtonText ("AUTO"); autoBtn.setWantsKeyboardFocus (false);
        autoBtn.setToggleState (proc.isAutoSource(), juce::dontSendNotification);
        autoBtn.onClick = [this] { proc.setAutoSource (autoBtn.getToggleState()); };
        addAndMakeVisible (autoBtn);
        addAndMakeVisible (credit);
    }

    addAndMakeVisible (missionBox);
    missionBox.onChange = [this]
    {
        const int idx = missionBox.getSelectedId() - 1;
        if (idx >= 0 && idx != proc.getMissionIndex())
        {
            proc.setMission (idx);
            lastMission = proc.getMissionIndex();
            lastSeed = proc.getChallenge().seed;
            hintLevel = 0;
            selectBand (0);
            selectDyn (0);
            refreshTexts();
        }
    };
    sourceBox.addItemList ({ "Input", "Demo", "Sample" }, 1); addChildComponent (sourceBox);
    addChildComponent (sampleBox);
    sampleBox.onChange = [this]
    {
        const int id = sampleBox.getSelectedId();
        if (id == 9999)
        {
            auto folder = jpk::SampleSource::defaultFolder();
            folder.createDirectory();
            folder.startAsProcess();
            refreshSampleList();
            return;
        }
        if (id > 0 && id <= sampleFiles.size()) proc.loadSample (sampleFiles[id - 1]);
    };
    addChildComponent (playBtn);
    playBtn.getProperties().set ("hot", true);
    playBtn.onClick = [this] { proc.setPlaying (! proc.isPlaying()); };
    addChildComponent (calibBtn);
    calibBtn.onClick = [this] { proc.startInputCalibration(); };
    addAndMakeVisible (matchBtn);
    matchBtn.setClickingTogglesState (true);
    matchBtn.getProperties().set ("hasLed", true);
    matchBtn.getProperties().set ("ledColour", (juce::int64) kPass.getARGB());
    matchBtn.onClick = [this] { if (auto* pr = proc.apvts.getParameter (pid::matchLvl)) pr->setValueNotifyingHost (matchBtn.getToggleState() ? 1.0f : 0.0f); };
    sourceAtt = std::make_unique<CA> (proc.apvts, pid::source, sourceBox);
    juce::StringArray pats; for (int i = 0; i < StemSynth::kNumVariations; ++i) pats.add (u8 (StemSynth::variationName (i, false)));
    demoBox.addItemList (pats, 1); addAndMakeVisible (demoBox);
    demoBox.setSelectedItemIndex ((int) proc.apvts.getRawParameterValue (pid::demoVar)->load(), juce::dontSendNotification);
    demoBox.onChange = [this] { if (auto* pr = proc.apvts.getParameter (pid::demoVar)) pr->setValueNotifyingHost (pr->convertTo0to1 ((float) demoBox.getSelectedItemIndex())); };

    for (auto* b : { &prevBtn, &retryBtn, &nextBtn, &revealBtn, &langBtn, &saveSlotBtn, &hintBtn })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (*b);
    }
    revealBtn.getProperties().set ("ledColour", (juce::int64) kGold.getARGB());
    // Judge (same as Pan & Width Lab): the result appears after Judge unless "Always show score" is on
    judgeBtn.setWantsKeyboardFocus (false);
    judgeBtn.onClick = [this] { judge(); };
    addAndMakeVisible (judgeBtn);
    liveBtn.setWantsKeyboardFocus (false);
    liveBtn.setToggleState (proc.isLiveScore(), juce::dontSendNotification);
    liveBtn.onClick = [this] { proc.setLiveScore (liveBtn.getToggleState()); refreshTexts(); repaint(); };
    addAndMakeVisible (liveBtn);
    lastHash = toolsHash();
    addAndMakeVisible (zoom);
    addAndMakeVisible (levelBox);
    levelBox.onChange = [this] { proc.setLevel (levelBox.getSelectedItemIndex()); repaint(); };
    hintBtn.onClick = [this] { hintLevel = (hintLevel + 1) % 3; refreshTexts(); resized(); };
    prevBtn.onClick = [this]
    {
        const int cur = proc.getMissionIndex();
        if (cur <= 0) return;
        proc.setMission (cur - 1);
        lastMission = proc.getMissionIndex();
        lastSeed = proc.getChallenge().seed;
        hintLevel = 0;
        refreshMissionBox();
        selectBand (0);
        selectDyn (0);
        refreshTexts();
    };
    retryBtn.onClick = [this] { proc.retryMission(); selectBand (0); resized(); repaint(); };
    nextBtn.onClick  = [this]
    {
        proc.setMission (proc.getMissionIndex() + 1);
        lastMission = proc.getMissionIndex();
        lastSeed = proc.getChallenge().seed;
        hintLevel = 0;
        refreshMissionBox();
        selectBand (0);
        selectDyn (0);
        refreshTexts();
    };
    revealBtn.setClickingTogglesState (true);
    revealBtn.onClick = [this] { proc.setRevealed (revealBtn.getToggleState()); };
    langBtn.onClick = [this] { proc.setJapanese (! proc.isJapanese()); refreshTexts(); };
    saveSlotBtn.onClick = [this] { proc.saveSlot(); repaint(); };

    addChildComponent (methodPanel);
    for (int i = 0; i < 3; ++i)
    {
        auto& b = methodBtns[(size_t) i];
        b.setWantsKeyboardFocus (false);
        b.getProperties().set ("keepCase", true);
        b.onClick = [this, i] { proc.chooseMethod (i); selectBand (0); selectDyn (0); resized(); repaint(); };
        addChildComponent (b);
    }

    const char* monNames[4] = { "Clean", "Dirty", "Processed", "Delta" };
    const juce::Colour monCols[4] { kClean, kDirty, kAccent, kGold };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = monBtns[(size_t) i];
        b.setButtonText (monNames[i]);
        b.setWantsKeyboardFocus (false);
        b.getProperties().set ("hasLed", true);
        b.getProperties().set ("ledColour", (juce::int64) monCols[i].getARGB());
        b.onClick = [this, i] { if (auto* pr = proc.apvts.getParameter (pid::monitor)) pr->setValueNotifyingHost (pr->convertTo0to1 ((float) i)); };
        addAndMakeVisible (b);
    }

    for (auto* b : { &modeMyBtn, &modeLessonBtn }) { b->setWantsKeyboardFocus (false); b->setClickingTogglesState (false); addAndMakeVisible (b); }
    modeMyBtn.onClick = [this] { proc.setMode (jpk::lab::Mode::MyMix); refreshTexts(); };
    modeLessonBtn.onClick = [this] { proc.setMode (jpk::lab::Mode::Lessons); refreshTexts(); };
    compareBtn.setWantsKeyboardFocus (false);
    compareBtn.onStateChange = [this] { proc.compareHeld = compareBtn.isDown(); };
    addAndMakeVisible (compareBtn);
    roleBox.setWantsKeyboardFocus (false);
    roleBox.onChange = [this] { proc.setRole (roleBox.getSelectedId() - 1); guide = proc.guideItems(); };
    addAndMakeVisible (roleBox);

    using KS = ArcKnob::Size;
    auto setupKnob = [this] (ArcKnob& s, KS size, bool bipolar = false)
    {
        s.setDialSize (size);
        s.setBipolar (bipolar);
        addChildComponent (s);
    };
    setupKnob (hpfFreq, KS::Medium);
    setupKnob (lpfFreq, KS::Medium);
    setupKnob (bFreq,   KS::Medium);
    setupKnob (bGain,   KS::Large, true);
    setupKnob (bQ,      KS::Small);
    setupKnob (outGain, KS::Small, true);
    outGain.setVisible (true);

    for (auto* t : { &hpfOn, &lpfOn, &bandOn })
    {
        t->setWantsKeyboardFocus (false);
        addChildComponent (*t);
    }
    for (auto* c : { &hpfSlope, &lpfSlope }) { c->addItemList ({ "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 1); addChildComponent (*c); }
    hpfOnAtt    = std::make_unique<BA> (proc.apvts, pid::hpfOn, hpfOn);
    lpfOnAtt    = std::make_unique<BA> (proc.apvts, pid::lpfOn, lpfOn);
    hpfFreqAtt  = std::make_unique<SA> (proc.apvts, pid::hpfFreq, hpfFreq);
    lpfFreqAtt  = std::make_unique<SA> (proc.apvts, pid::lpfFreq, lpfFreq);
    hpfSlopeAtt = std::make_unique<CA> (proc.apvts, pid::hpfSlope, hpfSlope);
    lpfSlopeAtt = std::make_unique<CA> (proc.apvts, pid::lpfSlope, lpfSlope);
    outAtt      = std::make_unique<SA> (proc.apvts, pid::outGain, outGain);

    dynOn.getProperties().set ("ledColour", (juce::int64) kAmber.getARGB());
    addChildComponent (dynOn);
    dynType.addItemList ({ "Bell", "High Shelf" }, 1); addChildComponent (dynType);
    for (int k = 0; k < cl::kNumDyn; ++k)
    {
        auto& bt = dynBtns[(size_t) k];
        bt.setButtonText ("D" + juce::String (k + 1));
        bt.setRadioGroupId (78); bt.setClickingTogglesState (true);
        bt.getProperties().set ("ledColour", (juce::int64) kGold.getARGB());
        bt.onClick = [this, k] { selectDyn (k); };
        addChildComponent (bt);
    }
    for (int i = 0; i < 7; ++i)
    {
        const juce::Colour col = (i == 0) ? kAccent : (i == 1 ? kGold : kAmber);
        static const KS dsz[7] { KS::Medium, KS::Small, KS::Large, KS::Medium, KS::Small, KS::Small, KS::Small };
        juce::ignoreUnused (col);
        setupKnob (dynKnobs[(size_t) i], dsz[i]);
    }
    for (auto& l : dynLabels)
    {
        l.setColour (juce::Label::textColourId, kMuted); l.setFont (uiFont (11.0f, true));
        l.setJustificationType (juce::Justification::centred);
        addChildComponent (l);
    }
    for (int g = 0; g < 5; ++g)
    {
        tabBtns[(size_t) g].setWantsKeyboardFocus (false);
        tabBtns[(size_t) g].onClick = [this, g]
        {
            // opening the suppressor switches it on (one click instead of two); the ON button switches it off again
            if (g == 4 && toolTab != 4)
                if (auto* q = proc.apvts.getParameter ("rOn"))
                    if (q->getValue() < 0.5f) { q->beginChangeGesture(); q->setValueNotifyingHost (1.0f); q->endChangeGesture(); }
            toolTab = g; resized(); repaint();
        };
        addChildComponent (tabBtns[(size_t) g]);
    }

    gateOn.getProperties().set ("ledColour", (juce::int64) kAmber.getARGB());
    addChildComponent (gateOn);
    if (cl::kDynamicEdition)
    {
        gateOnAtt = std::make_unique<BA> (proc.apvts, "gOn", gateOn);
        static const char* ids[6] { "gThr", "gRange", "gRatio", "gAtk", "gHold", "gRel" };
        for (int i = 0; i < 6; ++i)
        {
            static const KS gsz[6] { KS::Large, KS::Medium, KS::Small, KS::Small, KS::Small, KS::Small };
            setupKnob (gateKnobs[(size_t) i], gsz[i]);
            gateAtts[(size_t) i] = std::make_unique<SA> (proc.apvts, ids[i], gateKnobs[(size_t) i]);
            auto& l = gateLabels[(size_t) i];
            l.setColour (juce::Label::textColourId, kMuted); l.setFont (uiFont (11.0f, true));
            l.setJustificationType (juce::Justification::centred);
            addChildComponent (l);
        }
    }

    resoOn.getProperties().set ("ledColour", (juce::int64) kAmber.getARGB());
    addChildComponent (resoOn);
    if (cl::kDynamicEdition)
    {
        resoOnAtt = std::make_unique<BA> (proc.apvts, "rOn", resoOn);
        static const char* ids[7] { "rDepth", "rThr", "rRange", "rLo", "rHi", "rAtk", "rRel" };
        for (int i = 0; i < 7; ++i)
        {
            const juce::Colour col = (i <= 2) ? kAmber : ((i == 3 || i == 4) ? kAccent : juce::Colour (0xffc6d4e8));
            static const KS rsz[7] { KS::Large, KS::Medium, KS::Medium, KS::Small, KS::Small, KS::Small, KS::Small };
            juce::ignoreUnused (col);
            setupKnob (resoKnobs[(size_t) i], rsz[i]);
            resoAtts[(size_t) i] = std::make_unique<SA> (proc.apvts, ids[i], resoKnobs[(size_t) i]);
            auto& l = resoLabels[(size_t) i];
            l.setColour (juce::Label::textColourId, kMuted); l.setFont (uiFont (11.0f, true));
            l.setJustificationType (juce::Justification::centred);
            addChildComponent (l);
        }
    }

    for (int b = 0; b < cl::kNumBands; ++b)
    {
        auto& bt = bandBtns[(size_t) b];
        bt.setButtonText (juce::String (b + 1));
        bt.setRadioGroupId (77);
        bt.setClickingTogglesState (true);
        bt.setWantsKeyboardFocus (false);
        bt.onClick = [this, b] { selectBand (b); };
        addChildComponent (bt);
    }
    for (auto* l : { &lFreq, &lGain, &lQ, &lOut, &lHpfF, &lLpfF })
    {
        l->setColour (juce::Label::textColourId, kMuted.brighter (0.12f));
        l->setFont (uiFont (11.0f, true));
        l->setJustificationType (juce::Justification::centred);
        addChildComponent (*l);
    }
    lOut.setVisible (false);

    addAndMakeVisible (help);
    setupHelp();
    lastMission = proc.getMissionIndex();
    lastSeed = proc.getChallenge().seed;

    refreshMissionBox();
    selectBand (0);
    selectDyn (0);
    refreshTexts();
    startTimerHz (30);
}

CleanupView::~CleanupView()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

// Tool settings (and the method / saved answers) as one number: a change makes the last judgement stale.
float CleanupView::toolsHash() const
{
    static const juce::StringArray notTools { pid::stage, pid::monitor, pid::source, pid::demoVar, pid::vuRef, pid::matchLvl, pid::inTrim };
    float h = 0.0f, k = 1.0f;
    for (auto* p : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! notTools.contains (rp->getParameterID()))
            {
                h += k * rp->getValue();
                k = k * 1.37f; if (k > 1.0e4f) k = 1.0f + k * 1.0e-4f;
            }
    h += 101.0f * (float) proc.getMethodChoice();
    for (int i = 0; i < 3; ++i) h += 307.0f * (float) (i + 1) * (proc.getSlots()[(size_t) i].saved ? 1.0f : 0.0f);
    return h;
}

// Judge: the result is taken once the measuring window has settled after your last change (same as Pan & Width Lab).
void CleanupView::judge()
{
    if (needsMethodChoice()) return;
    const double now = juce::Time::getMillisecondCounterHiRes(), ready = proc.lastToolChange + 3200.0;
    if (now < ready) { proc.judgePendingAt = ready; repaint(); return; }
    proc.judgePendingAt = 0.0;
    const auto& res = proc.getResult();
    if (! res.valid) { proc.hasJudged = false; repaint(); return; }
    proc.judged = res; proc.hasJudged = true; proc.judgedStale = false;
    if (res.pass && ! proc.isPassed (proc.getMissionIndex())) proc.markPassed (proc.getMissionIndex());
    repaint();
}

bool CleanupView::needsMethodChoice() const
{
    const auto& m = proc.mission();
    return m.method != cl::MethodQ::None && ! cl::isMulti (m.method) && proc.getMethodChoice() < 0;
}

juce::String CleanupView::toolSignature() const
{
    const auto t = proc.getTools();
    return juce::String (proc.getMissionIndex()) + "/" + juce::String (proc.getMethodChoice()) + "/" + juce::String ((int) t.hpf) + juce::String ((int) t.lpf)
           + "/" + juce::String (t.nBands) + "/" + juce::String (t.nDyn) + "/" + juce::String ((int) t.reso) + "/" + juce::String ((int) t.gate)
           + "/" + juce::String (t.lockedSlope) + "/" + juce::String (t.lockedQ) + (ja() ? "ja" : "en");
}

void CleanupView::refreshMissionBox()
{
    missionBox.clear (juce::dontSendNotification);
    const auto& ms = cl::missions();
    char lastGroup = 0;
    for (int i = 0; i < (int) ms.size(); ++i)
    {
        const char grp = ms[(size_t) i].code[0];
        if (grp != lastGroup)
        {
           #if CL_DYNAMIC
            static const char* hj[10] = { "", "1. 強い時だけ出る汚れ（ダイナミックEQ）", "2. 隙間のノイズ（ゲート）", "3. 動く共鳴（レゾナンスサプレッサー）", "", "", "", "", "", "9. 自由練習" };
            static const char* he[10] = { "", "1. Problems on loud moments (dynamic EQ)", "2. Noise in the gaps (gate)", "3. Moving resonances (suppressor)", "", "", "", "", "", "9. Free practice" };
           #else
            static const char* hj[10] = { "", "1. 道具を1つに限定", "2. 量で方法を選ぶ", "", "", "", "", "", "", "9. 自由練習" };
            static const char* he[10] = { "", "1. One tool only", "2. Choose the method", "", "", "", "", "", "", "9. Free practice" };
           #endif
            const int gi = juce::jlimit (0, 9, grp - '0');
            missionBox.addSectionHeading (tr (hj[gi], he[gi]));
            lastGroup = grp;
        }
        missionBox.addItem ((proc.isPassed (i) ? u8 ("✓ ") : juce::String ("    ")) + u8 (ms[(size_t) i].code) + "  " + tr (ms[(size_t) i].titleJa, ms[(size_t) i].titleEn), i + 1);
    }
    missionBox.setSelectedId (proc.getMissionIndex() + 1, juce::dontSendNotification);
}

void CleanupView::refreshSampleList()
{
    sampleFiles = jpk::SampleSource::listFiles();
    sampleBox.clear (juce::dontSendNotification);
    int sel = 0;
    for (int i = 0; i < sampleFiles.size(); ++i)
    {
        sampleBox.addItem (sampleFiles[i].getFileNameWithoutExtension(), i + 1);
        if (sampleFiles[i].getFileNameWithoutExtension() == proc.currentSampleName()) sel = i + 1;
    }
    if (sampleFiles.isEmpty()) sampleBox.addItem (tr ("（素材がありません）", "(no material)"), 9998), sampleBox.setItemEnabled (9998, false);
    sampleBox.addSeparator();
    sampleBox.addItem (tr ("素材フォルダを開く…", "Open material folder…"), 9999);
    if (sel > 0) sampleBox.setSelectedId (sel, juce::dontSendNotification);
    else sampleBox.setText (tr ("素材を選ぶ", "Choose material"), juce::dontSendNotification);
}

void CleanupView::selectBand (int b)
{
    const int nb = std::max (1, proc.getTools().nBands);
    selBand = juce::jlimit (0, nb - 1, b);
    bandBtns[(size_t) selBand].setToggleState (true, juce::dontSendNotification);
    rebindBandControls();
    spectrum.repaint();
}

void CleanupView::selectDyn (int k)
{
    const int nd = std::max (1, proc.getTools().nDyn);
    selDyn = juce::jlimit (0, nd - 1, k);
    dynBtns[(size_t) selDyn].setToggleState (true, juce::dontSendNotification);
    rebindDynControls();
    resized();
    spectrum.repaint();
}

void CleanupView::rebindDynControls()
{
    if (! cl::kDynamicEdition) return;   // the static edition has no dynamic bands
    dynOnAtt.reset(); dynTypeAtt.reset();
    for (auto& a : dynAtts) a.reset();
    dynOnAtt = std::make_unique<BA> (proc.apvts, dynId (selDyn, "On"), dynOn);
    dynTypeAtt = std::make_unique<CA> (proc.apvts, dynId (selDyn, "Type"), dynType);
    dynType.onChange = [this] { resized(); };
    static const char* ids[7] { "Freq", "Q", "Thr", "Range", "Ratio", "Atk", "Rel" };
    for (int i = 0; i < 7; ++i) dynAtts[(size_t) i] = std::make_unique<SA> (proc.apvts, dynId (selDyn, ids[i]), dynKnobs[(size_t) i]);
}

void CleanupView::rebindBandControls()
{
    bandOnAtt.reset(); bFreqAtt.reset(); bGainAtt.reset(); bQAtt.reset();
    bandOnAtt = std::make_unique<BA> (proc.apvts, bandId (selBand, "On"), bandOn);
    bFreqAtt  = std::make_unique<SA> (proc.apvts, bandId (selBand, "Freq"), bFreq);
    bGainAtt  = std::make_unique<SA> (proc.apvts, bandId (selBand, "Gain"), bGain);
    bQAtt     = std::make_unique<SA> (proc.apvts, bandId (selBand, "Q"), bQ);
    for (auto* k : { &bFreq, &bGain, &bQ }) k->updateText();
}

void CleanupView::refreshTexts()
{
    modeMyBtn.setButtonText ("MY MIX");
    modeLessonBtn.setButtonText ("LESSON");
    modeMyBtn.setToggleState (proc.isMyMix(), juce::dontSendNotification);
    modeLessonBtn.setToggleState (! proc.isMyMix(), juce::dontSendNotification);
    modeMyBtn.setTooltip (tr ("自分の曲：DAW の入力にそのままかかります。判定・点数はありません", "My Mix: runs on the DAW input as a real processor. No judging, no score"));
    modeLessonBtn.setTooltip (tr ("練習：ミッションと判定。自分の曲の設定は退避され、戻ると復元されます", "Lessons: missions and judging. Your settings are kept and restored when you return"));
    compareBtn.setButtonText ("HOLD: INPUT");
    compareBtn.setTooltip (tr ("押している間だけ処理前の音を出します（音量は処理後にそろえます）", "While held you hear the input (level matched to the processed sound)"));
    roleBox.clear (juce::dontSendNotification);
    for (int i = 0; i < jpk::lab::kNumRoles; ++i) roleBox.addItem (u8 (jpk::lab::roleName (i, ja())), i + 1);
    roleBox.setSelectedId (proc.getRole() + 1, juce::dontSendNotification);
    roleBox.setTooltip (tr ("このトラックの役割。ローカットの目安に使います", "Role of this track, used for the low-cut guide"));
    guide = proc.guideItems();
    prevBtn.setButtonText (juce::String::fromUTF8 ("\xe2\x97\x80"));
    retryBtn.setButtonText ("RETRY");
    levelBox.clear (juce::dontSendNotification);
    for (int l = 0; l < 3; ++l) levelBox.addItem (u8 (cl::levelName (l, false)), l + 1);
    levelBox.setSelectedItemIndex (proc.getLevel(), juce::dontSendNotification);
    hintBtn.setButtonText (hintLevel == 0 ? "HINT" : hintLevel == 1 ? "HINT 2" : "HIDE HINT");
    nextBtn.setButtonText (juce::String::fromUTF8 ("\xe2\x96\xb6"));
    prevBtn.setEnabled (proc.getMissionIndex() > 0);
    nextBtn.setEnabled (proc.getMissionIndex() + 1 < (int) cl::missions().size());
    revealBtn.setButtonText ("ANSWER");
    langBtn.setButtonText (ja() ? "EN" : "JA");
    saveSlotBtn.setButtonText ("SAVE ANSWER");
    liveBtn.setButtonText ("LIVE SCORE");
    liveBtn.setToggleState (proc.isLiveScore(), juce::dontSendNotification);
    judgeBtn.setButtonText ("JUDGE");
    judgeBtn.setVisible (! proc.isLiveScore() && ! proc.isMyMix());
    hpfOn.setButtonText ("ON");
    lpfOn.setButtonText ("ON");
    bandOn.setButtonText ("ON");
    dynOn.setButtonText ("ON");
    {   // HOW TO: up to 4 numbered steps, control names in bold
        const auto& m = proc.mission();
        const juce::StringArray terms { "Depth", "Selectivity", "Max GR", "Threshold", "Range", "Ratio", "Attack", "Release", "Hold", "Dirty", "Clean", "JUDGE",
                                        "Lo/Hi", "Q", "Freq", "Gain", "Bypass", juce::String::fromUTF8 ("しきい値"), juce::String::fromUTF8 ("ノード1"), juce::String::fromUTF8 ("Hの四角"), juce::String::fromUTF8 ("Lの四角") };
        std::vector<juce::String> v;
        for (auto& s : jpk::flat::splitSteps (tr (m.hintJa, m.hintEn), 3)) v.push_back (jpk::flat::boldTerms (s, terms));
        const bool multi = m.method == cl::MethodQ::MultiAnswer || m.method == cl::MethodQ::MultiAnswerDyn || m.method == cl::MethodQ::MultiAnswerReso;
        if (v.size() < 4 && ! multi && proc.getMode() == jpk::lab::Mode::Lessons) v.push_back (tr ("**JUDGE** を押す", "Press **JUDGE**"));
        stepList.setSteps (v);
    }
    hpfFreq.setCaption ("FREQ", "Hz"); lpfFreq.setCaption ("FREQ", "Hz");
    bFreq.setCaption ("FREQ", "Hz"); bGain.setCaption ("GAIN", "dB"); outGain.setCaption ("TRIM", "dB");
    {
        static const char* dn[7] { "FREQ", "Q", "THRESHOLD", "RANGE", "RATIO", "ATTACK", "RELEASE" };
        static const char* du[7] { "Hz", "", "dB", "dB", ":1", "ms", "ms" };
        for (int i = 0; i < 7; ++i) dynKnobs[(size_t) i].setCaption (dn[i], du[i]);
        static const char* gn[6] { "THRESHOLD", "RANGE", "RATIO", "ATTACK", "HOLD", "RELEASE" };
        static const char* gu[6] { "dB", "dB", ":1", "ms", "ms", "ms" };
        for (int i = 0; i < 6; ++i) gateKnobs[(size_t) i].setCaption (gn[i], gu[i]);
        static const char* rn[7] { "DEPTH", "SELECTIVITY", "MAX GR", "LO", "HI", "ATTACK", "RELEASE" };
        static const char* ru[7] { "", "", "dB", "Hz", "Hz", "ms", "ms" };
        for (int i = 0; i < 7; ++i) resoKnobs[(size_t) i].setCaption (rn[i], ru[i]);
    }
    lFreq.setText ("FREQ", juce::dontSendNotification);
    lGain.setText ("GAIN", juce::dontSendNotification);
    lQ.setText ("Q", juce::dontSendNotification);
    lOut.setText ("TRIM", juce::dontSendNotification); lOut.setVisible (false);
    lHpfF.setText ("FREQ", juce::dontSendNotification);
    lLpfF.setText ("FREQ", juce::dontSendNotification);
    {
        static const char* dj[7] { "FREQ", "Q", "THRESHOLD", "RANGE", "RATIO", "ATTACK", "RELEASE" };
        static const char* de[7] { "FREQ", "Q", "THRESHOLD", "RANGE", "RATIO", "ATTACK", "RELEASE" };
        for (int i = 0; i < 7; ++i) dynLabels[(size_t) i].setText (tr (dj[i], de[i]), juce::dontSendNotification);
        static const char* gj[6] { "THRESHOLD", "RANGE", "RATIO", "ATTACK", "HOLD", "RELEASE" };
        static const char* ge[6] { "THRESHOLD", "RANGE", "RATIO", "ATTACK", "HOLD", "RELEASE" };
        for (int i = 0; i < 6; ++i) gateLabels[(size_t) i].setText (tr (gj[i], ge[i]), juce::dontSendNotification);
        gateOn.setButtonText ("ON");
        static const char* rj[7] { "DEPTH", "SELECTIVITY", "MAX GR", "LO", "HI", "ATTACK", "RELEASE" };
        static const char* re[7] { "DEPTH", "SELECTIVITY", "MAX GR", "LO", "HI", "ATTACK", "RELEASE" };
        for (int i = 0; i < 7; ++i) resoLabels[(size_t) i].setText (tr (rj[i], re[i]), juce::dontSendNotification);
        resoOn.setButtonText ("ON");
    }
    const auto opts = cl::methodOptions (proc.mission().method);
    for (int i = 0; i < 3; ++i) methodBtns[(size_t) i].setButtonText (tr (opts[(size_t) i].ja, opts[(size_t) i].en));
    refreshMissionBox();
    resized();
    repaint();
}

void CleanupView::updateOutputMeter()
{
    auto& mb = proc.getMeters();
    const int mon = (int) proc.apvts.getRawParameterValue (pid::monitor)->load();
    const int sig = juce::jlimit (0, 2, mon);
    const bool match = proc.apvts.getRawParameterValue (pid::matchLvl)->load() > 0.5f;
    const float outTrim = proc.apvts.getRawParameterValue (pid::outGain)->load();
    const float offset = outTrim + ((match && mon == 2) ? proc.levelMatchGainDb() : 0.0f);

    const float pk = mb.get (sig, jpk::kMPeak) + offset;
    const float rms = mb.get (sig, jpk::kMRms) + offset;

    outPeakDb = pk;
    if (outRmsDb <= -110.0f || rms <= -110.0f) outRmsDb = rms;
    else outRmsDb += 0.25f * (rms - outRmsDb);

    if (pk >= outHoldDb) { outHoldDb = pk; outHoldTicks = 36; }
    else if (outHoldTicks > 0) --outHoldTicks;
    else outHoldDb = std::max (pk, outHoldDb - 10.0f / 30.0f);
}

void CleanupView::timerCallback()
{
    {
        const int md = proc.isMyMix() ? 0 : 1;
        if (md != lastMode) { lastMode = md; hintLevel = 0; refreshTexts(); }
        if (md == 0 && (++guideTick % 5) == 0) guide = proc.guideItems();
    }
    if (proc.getMissionIndex() != lastMission || proc.getChallenge().seed != lastSeed)
    {
        lastMission = proc.getMissionIndex();
        lastSeed = proc.getChallenge().seed;
        hintLevel = 0;
        refreshTexts();
    }

    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const float h = toolsHash();
        if (h != lastHash) { lastHash = h; proc.lastToolChange = now; if (proc.hasJudged) proc.judgedStale = true; }
        if (proc.judgePendingAt > 0.0 && now >= proc.judgePendingAt) judge();
        judgeBtn.setEnabled (proc.judgePendingAt <= 0.0 && ! needsMethodChoice());
    }

    const int mon = (int) proc.apvts.getRawParameterValue (pid::monitor)->load();
    for (int i = 0; i < 4; ++i) monBtns[(size_t) i].setToggleState (i == mon, juce::dontSendNotification);
    const int dv = (int) proc.apvts.getRawParameterValue (pid::demoVar)->load();
    if (demoBox.getSelectedItemIndex() != dv) demoBox.setSelectedItemIndex (dv, juce::dontSendNotification);
    const int src = (int) proc.apvts.getRawParameterValue (pid::source)->load();
    const bool mmNow = proc.isMyMix();
    demoBox.setVisible (src == 1 && ! mmNow);
    sampleBox.setVisible (src == 2 && ! mmNow);
    playBtn.setVisible (! mmNow);
    playBtn.setEnabled (src != 0);
    playBtn.setButtonText (proc.isPlaying() ? "STOP" : "PLAY");
    for (int i = 0; i < 3; ++i) srcBtns[(size_t) i].setToggleState ((i == 0 && src == 1) || (i == 1 && src == 0) || (i == 2 && src == 2), juce::dontSendNotification);
    if (autoBtn.getToggleState() != proc.isAutoSource()) autoBtn.setToggleState (proc.isAutoSource(), juce::dontSendNotification);
    calibBtn.setVisible (src == 0 && ! mmNow);
    {
        const float trim = proc.apvts.getRawParameterValue (pid::inTrim)->load();
        calibBtn.setButtonText (proc.isCalibrating() ? juce::String ("MEASURING…")
                                                     : juce::String ("INPUT TO -18 dB ") + "(" + (trim >= 0 ? "+" : "") + juce::String (trim, 1) + "dB)");
    }
    if (src == 2 && (++sampleListTick % 60) == 1) refreshSampleList();
    const bool match = proc.apvts.getRawParameterValue (pid::matchLvl)->load() > 0.5f;
    matchBtn.setToggleState (match, juce::dontSendNotification);
    {
        const float gdb = proc.levelMatchGainDb();
        matchBtn.setButtonText (juce::String ("LEVEL MATCH") + (match ? " " + juce::String (gdb >= 0 ? "+" : "") + juce::String (gdb, 1) + "dB" : juce::String()));
    }
    if (revealBtn.getToggleState() != proc.isRevealed()) revealBtn.setToggleState (proc.isRevealed(), juce::dontSendNotification);
    if (missionBox.getSelectedId() != proc.getMissionIndex() + 1) missionBox.setSelectedId (proc.getMissionIndex() + 1, juce::dontSendNotification);

    // Sync hardware bank LED indicators on band buttons & routing tabs
    {
        const auto cp = proc.readChainParams();
        const auto t = proc.getTools();
        for (int b = 0; b < t.nBands; ++b)
        {
            const bool on = cp.bOn[(size_t) b];
            if ((bool) bandBtns[(size_t) b].getProperties().getWithDefault ("moduleOn", false) != on)
            {
                bandBtns[(size_t) b].getProperties().set ("moduleOn", on);
                bandBtns[(size_t) b].repaint();
            }
        }
        bool anyBell = false; for (int b = 0; b < t.nBands; ++b) anyBell = anyBell || cp.bOn[(size_t) b];
        bool anyDyn = false;  for (int k = 0; k < t.nDyn; ++k)   anyDyn  = anyDyn  || cp.dyn[(size_t) k].on;
        const bool tabActive[5] { (t.hpf && cp.hpfOn) || (t.lpf && cp.lpfOn), anyBell, anyDyn, cp.gate.on, cp.reso.on };
        for (int g = 0; g < 5; ++g)
        {
            if ((bool) tabBtns[(size_t) g].getProperties().getWithDefault ("moduleOn", false) != tabActive[g])
            {
                tabBtns[(size_t) g].getProperties().set ("moduleOn", tabActive[g]);
                tabBtns[(size_t) g].repaint();
            }
        }
    }

    const auto sig = toolSignature();
    if (sig != lastToolSig) { lastToolSig = sig; refreshTexts(); }

    spectrum.tick();
    spectrum.repaint();
    updateOutputMeter();
    if (! outMeterArea.isEmpty()) repaint (outMeterArea);
    repaint (resultArea);
    if (! grArea.isEmpty()) repaint (grArea);
    if (! gateGrArea.isEmpty()) repaint (gateGrArea);
    if (! resoGrArea.isEmpty()) repaint (resoGrArea);
    {
        int passed = 0;
        for (int i = 0; i < (int) cl::missions().size(); ++i) if (proc.isPassed (i)) ++passed;
        if (passed != lastPassedCount) { lastPassedCount = passed; refreshMissionBox(); }
    }
    repaint (cardArea);
}

//==============================================================================
void CleanupView::resized()
{
    using namespace jpk::flat;
    const int W = getWidth(), H = getHeight();
    const bool mm = proc.isMyMix();
    for (auto* c : std::initializer_list<juce::Component*> { &prevBtn, &nextBtn, &retryBtn, &levelBox, &missionBox, &hintBtn, &revealBtn, &liveBtn, &matchBtn, &monBtns[0], &monBtns[1] })
        c->setVisible (! mm);
    sourceBox.setVisible (false);
    for (auto& b : srcBtns) b.setVisible (! mm);
    autoBtn.setVisible (! mm);
    judgeBtn.setVisible (! mm && ! proc.isLiveScore());
    compareBtn.setVisible (mm); roleBox.setVisible (mm);

    headerArea = { dim::outerX, dim::outerTop, W - 2 * dim::outerX, dim::barH };
    const int top = headerArea.getBottom() + dim::panelGap, bottom = H - 24;
    for (auto& s : sepX) s = 0;
    {
        auto h = headerArea.reduced (12, 6);
        h.removeFromLeft (224); sepX[0] = h.getX(); h.removeFromLeft (13);
        modeLessonBtn.setBounds (h.removeFromLeft (84)); h.removeFromLeft (dim::btnGap); modeMyBtn.setBounds (h.removeFromLeft (84));
        langBtn.setBounds (h.removeFromRight (44)); h.removeFromRight (dim::btnGap);
        zoom.setBounds (h.removeFromRight (62)); h.removeFromRight (dim::btnGap);
        helpBtn.setBounds (h.removeFromRight (70)); h.removeFromRight (dim::groupGap);
        if (! mm) { retryBtn.setBounds (h.removeFromRight (96)); h.removeFromRight (dim::groupGap); }
        sepX[3] = h.getRight() + 6;
        if (! mm)
        {
            h.removeFromLeft (dim::groupGap); sepX[1] = h.getX(); h.removeFromLeft (13);
            prevBtn.setBounds (h.removeFromLeft (32)); h.removeFromLeft (dim::btnGap);
            missionBox.setBounds (h.removeFromLeft (380)); h.removeFromLeft (dim::btnGap);
            nextBtn.setBounds (h.removeFromLeft (32));
            h.removeFromLeft (dim::groupGap); sepX[2] = h.getX(); h.removeFromLeft (13);
            levelBox.setBounds (h.removeFromLeft (104));
        }
    }

    cardArea = { dim::outerX, top, dim::leftW, bottom - top };
    const int rx = W - dim::outerX - dim::rightW;
    outArea = { rx, top, dim::rightW, 214 };
    resultArea = { rx, outArea.getBottom() + dim::panelGap, dim::rightW, bottom - (outArea.getBottom() + dim::panelGap) };
    const int cx = cardArea.getRight() + dim::panelGap, cw = rx - dim::panelGap - cx;
    monitorBarArea = { cx, top, cw, dim::barH };
    toolsArea = { cx, bottom - 232, cw, 232 };
    spectrum.setBounds (cx, monitorBarArea.getBottom() + dim::panelGap, cw, toolsArea.getY() - dim::panelGap - (monitorBarArea.getBottom() + dim::panelGap));
    credit.setBounds (W - dim::outerX - 240, H - 22, 240, 16);

    // ---- monitor bar
    {
        auto mb = monitorBarArea.reduced (16, 6);
        if (! mm) { mb.removeFromLeft (84); matchBtn.setBounds (mb.removeFromRight (190)); mb.removeFromRight (dim::groupGap); }
        const int n = mm ? 2 : 4, bw = mm ? 120 : 108;
        auto grp = mb.removeFromRight (n * bw + (n - 1) * dim::btnGap);
        for (int i = mm ? 2 : 0; i < 4; ++i) { monBtns[(size_t) i].setBounds (grp.removeFromLeft (bw)); grp.removeFromLeft (dim::btnGap); }
    }

    // ---- output panel (right column, top): bars on the left, TRIM dial on the right
    {
        auto oc = outArea.reduced (dim::panelPad);
        oc.removeFromTop (22);
        outMeterArea = oc.removeFromLeft (96).withTrimmedTop (22).withTrimmedBottom (0);
        oc.removeFromLeft (8);
        outGain.setBounds (oc.withHeight (juce::jmin (ArcKnob::kHeight, oc.getHeight())));
        outGain.setVisible (true);
    }

    // ---- result panel buttons
    {
        auto rr = resultArea.reduced (dim::panelPad);
        auto head = rr.removeFromTop (24);
        liveBtn.setBounds (head.removeFromRight (120));
        auto row = rr.removeFromTop (40).reduced (0, 4);
        judgeBtn.setBounds (row.removeFromLeft ((row.getWidth() - dim::btnGap) / 2));
        row.removeFromLeft (dim::btnGap);
        revealBtn.setBounds (row);
    }

    // ---- left card
    for (auto* rr : { &lCode, &lTitle, &lGoalLbl, &lGoal, &lCritLbl, &lCrit, &lHowLbl, &lHow, &lSrcLbl, &lSongR, &lAutoR, &lHintBox, &lProgR, &lRoleLbl, &lDesc, &lCheck, &lNote }) *rr = {};
    playBtn.setBounds ({});
    {
        auto r = cardArea.reduced (dim::panelPad);
        if (mm)
        {
            compareBtn.setBounds (r.removeFromBottom (dim::btnH)); r.removeFromBottom (10);
            lCode = r.removeFromTop (18); r.removeFromTop (4); lTitle = r.removeFromTop (52); r.removeFromTop (8);
            lDesc = r.removeFromTop (112); r.removeFromTop (10);
            lRoleLbl = r.removeFromTop (14); r.removeFromTop (6); roleBox.setBounds (r.removeFromTop (dim::btnH)); r.removeFromTop (16);
            lNote = r.removeFromBottom (120);
            lCheck = r;
        }
        else
        {
            lProgR = r.removeFromBottom (30); r.removeFromBottom (8);
            hintBtn.setBounds (r.removeFromBottom (dim::btnH)); r.removeFromBottom (6);
            lHintBox = r.removeFromBottom (hintLevel > 0 ? 86 : 0); if (hintLevel > 0) r.removeFromBottom (8);
            lCode = r.removeFromTop (18); r.removeFromTop (2); lTitle = r.removeFromTop (54); r.removeFromTop (8);
            lGoalLbl = r.removeFromTop (14); r.removeFromTop (4); lGoal = r.removeFromTop (60); r.removeFromTop (8);
            lCritLbl = r.removeFromTop (14); r.removeFromTop (4); lCrit = r.removeFromTop (54); r.removeFromTop (8);
            lHowLbl = r.removeFromTop (14); r.removeFromTop (4); lHow = r.removeFromTop (stepList.height (r.getWidth())); r.removeFromTop (12);
            lSrcLbl = r.removeFromTop (14); r.removeFromTop (6);
            {
                auto src = r.removeFromTop (dim::hotBox);
                playBtn.setBounds (src.removeFromLeft (dim::hotBox)); src.removeFromLeft (6);
                auto seg = src.removeFromTop (28);
                srcBtns[0].setBounds (seg.removeFromLeft (58)); seg.removeFromLeft (dim::btnGap);
                srcBtns[1].setBounds (seg.removeFromLeft (58)); seg.removeFromLeft (dim::btnGap);
                srcBtns[2].setBounds (seg);
                src.removeFromTop (dim::btnGap);
                lSongR = src.removeFromTop (22);
            }
            {
                const auto mat = lSongR;
                demoBox.setBounds (mat); sampleBox.setBounds (mat); calibBtn.setBounds (mat);
            }
            r.removeFromTop (6); lAutoR = r.removeFromTop (22);
            autoBtn.setBounds (lAutoR.removeFromLeft (84));
        }
    }
    help.setBounds (getLocalBounds()); help.toFront (false);

    // Method question overlay / answer slot tabs on the spectrum surface
    const auto& m = proc.mission();
    const bool ask = needsMethodChoice();
    const bool multi = cl::isMulti (m.method);
    for (auto& b : methodBtns) { b.setVisible (ask || multi); b.setClickingTogglesState (false); }
    saveSlotBtn.setVisible (multi);
    methodPanel.setVisible (ask);
    if (ask)
    {
        methodArea = spectrum.getBounds().withSizeKeepingCentre (std::min (560, spectrum.getWidth() - 32), 250);
        methodPanel.setBounds (methodArea);
        methodPanel.title = tr ("STEP 1　方法を選ぶ", "STEP 1   Choose the method");
        methodPanel.body = tr (m.hintJa, m.hintEn);
        methodPanel.repaint();
        auto a = methodArea.reduced (20, 12);
        a.removeFromTop (92);
        for (auto& b : methodBtns) { b.setBounds (a.removeFromTop (36)); a.removeFromTop (dim::btnGap); }
    }
    else if (multi)
    {
        methodArea = spectrum.getBounds().withTrimmedTop ((int) kRulerH + 6).reduced (10, 0).removeFromTop (32).removeFromLeft (560);
        auto a = methodArea;
        for (int i = 0; i < 3; ++i)
        {
            methodBtns[(size_t) i].setBounds (a.removeFromLeft (130)); a.removeFromLeft (dim::btnGap);
            methodBtns[(size_t) i].setToggleState (proc.getMethodChoice() == i, juce::dontSendNotification);
        }
        a.removeFromLeft (8);
        saveSlotBtn.setBounds (a);
    }
    else methodArea = {};

    layoutTools (toolsArea);
    help.toFront (false);
}

void CleanupView::layoutTools (juce::Rectangle<int> area)
{
    const auto t = proc.getTools();
    const std::initializer_list<juce::Component*> all { &hpfOn, &hpfFreq, &hpfSlope, &lHpfF, &lpfOn, &lpfFreq, &lpfSlope, &lLpfF,
                                                        &bandOn, &bFreq, &bGain, &bQ, &lFreq, &lGain, &lQ, &dynOn, &dynType };
    for (auto* c : all) c->setVisible (false);
    for (auto& b : bandBtns) b.setVisible (false);
    for (auto& b : dynBtns) b.setVisible (false);
    for (auto& k : dynKnobs) k.setVisible (false);
    for (auto& l : dynLabels) l.setVisible (false);
    for (auto& b : tabBtns) b.setVisible (false);
    for (auto& k : gateKnobs) k.setVisible (false);
    for (auto& l : gateLabels) l.setVisible (false);
    gateOn.setVisible (false);
    resoOn.setVisible (false);
    for (auto& k : resoKnobs) k.setVisible (false);
    for (auto& l : resoLabels) l.setVisible (false);
    hpfArea = lpfArea = bandArea = dynArea = grArea = gateArea = gateGrArea = resoArea = resoGrArea = {};

    auto a = area.reduced (12, 8);

    // Required widths: wide enough that Static Free Practice (HPF + LPF + 6-band Parametric EQ = 172+172+496 = 840 <= 856)
    // fits on ONE full hardware channel strip without tab switching!
    const int singleFilterW = (t.nBands == 0 && t.nDyn == 0 && ! t.gate && ! t.reso) ? 240 : 172;
    const int wFilters = (t.hpf ? singleFilterW : 0) + (t.lpf ? singleFilterW : 0) + (t.hpf && t.lpf ? 8 : 0);
    const int wBells   = t.nBands > 0 ? 496 : 0;
    const int wDyn     = t.nDyn > 0   ? 680 : 0;
    const int wGate    = t.gate       ? 640 : 0;
    const int wReso    = t.reso       ? 720 : 0;

    std::array<bool, 5> show { wFilters > 0, wBells > 0, wDyn > 0, wGate > 0, wReso > 0 };
    int totalNeeded = 0, nGroups = 0;
    const int groupW[5] { wFilters, wBells, wDyn, wGate, wReso };
    for (int g = 0; g < 5; ++g) if (show[(size_t) g]) { totalNeeded += groupW[g]; ++nGroups; }
    if (nGroups > 1) totalNeeded += (nGroups - 1) * 8;

    if (totalNeeded > a.getWidth())
    {
        auto tabs = a.removeFromTop (26);
        static const char* tj[5] { "FILTERS", "BELL EQ", "DYNAMIC", "GATE", "SUPPRESSOR" };
        static const char* te[5] { "FILTERS", "PARAMETRIC EQ", "DYNAMIC EQ", "GATE / EXPANDER", "SUPPRESSOR" };
        const juce::Colour tCols[5] { kCurve, kAccent, kAmber, kAmber, kAmber };
        int firstAvail = -1;
        for (int g = 0; g < 5; ++g) if (show[(size_t) g] && firstAvail < 0) firstAvail = g;
        if (! show[(size_t) juce::jlimit (0, 4, toolTab)]) toolTab = firstAvail;
        for (int g = 0; g < 5; ++g)
        {
            if (! show[(size_t) g]) continue;
            auto& b = tabBtns[(size_t) g];
            b.setButtonText (tr (tj[g], te[g]));
            b.getProperties().set ("ledColour", (juce::int64) tCols[g].getARGB());
            b.setBounds (tabs.removeFromLeft (158).reduced (2, 1));
            b.setToggleState (toolTab == g, juce::dontSendNotification);
            b.setVisible (true);
        }
        for (int g = 0; g < 5; ++g) show[(size_t) g] = show[(size_t) g] && g == toolTab;
        a.removeFromTop (5);
    }

    int activeGroups = 0;
    for (bool s : show) if (s) ++activeGroups;

    auto filterPanel = [&] (juce::Rectangle<int>& dst, juce::ToggleButton& on, juce::Slider& f, juce::ComboBox& slope, juce::Label& lf, bool slopeLocked)
    {
        const int fw = (activeGroups == 1 && ! (t.hpf && t.lpf)) ? std::min (a.getWidth(), 300) : singleFilterW;
        dst = a.removeFromLeft (fw);
        a.removeFromLeft (8);
        auto c = dst.reduced (8, 5);
        auto hdr = c.removeFromTop (24);
        on.setBounds (hdr.removeFromRight (50).reduced (0, 1));
        on.setVisible (true);
        c.removeFromTop (3);
        auto slopeRow = c.removeFromBottom (24);
        slope.setBounds (slopeRow.withSizeKeepingCentre (std::min (116, slopeRow.getWidth()), 23));
        slope.setVisible (true);
        slope.setEnabled (! slopeLocked);
        c.removeFromBottom (3);
        f.setBounds (c);
        f.setVisible (true);
    };
    if (show[0] && t.hpf) filterPanel (hpfArea, hpfOn, hpfFreq, hpfSlope, lHpfF, t.lockedSlope >= 0);
    if (show[0] && t.lpf) filterPanel (lpfArea, lpfOn, lpfFreq, lpfSlope, lLpfF, false);

    if (show[1])
    {
        bandArea = a.removeFromLeft (activeGroups == 1 ? a.getWidth() : std::min (a.getWidth(), 508));
        a.removeFromLeft (8);
        auto c = bandArea.reduced (10, 5);
        auto hdr = c.removeFromTop (24);
        bandOn.setBounds (hdr.removeFromRight (54).reduced (0, 1));
        bandOn.setVisible (true);
        if (t.nBands > 1)
        {
            hdr.removeFromRight (8);
            auto bank = hdr.removeFromRight (t.nBands * 31);
            for (int b = 0; b < t.nBands; ++b)
            {
                bandBtns[(size_t) b].setBounds (bank.removeFromLeft (31).reduced (1, 1));
                bandBtns[(size_t) b].setVisible (true);
            }
        }
        c.removeFromTop (5);
        const bool showQ = t.lockedQ <= 0.0f;
        const int w = c.getWidth() / 3;
        bQ.setCaption (showQ ? "Q" : "Q (FIXED)");
        const int kh = std::min (ArcKnob::kHeight, c.getHeight());
        bFreq.setBounds (c.removeFromLeft (w).withHeight (kh)); bFreq.setVisible (true);
        bGain.setBounds (c.removeFromLeft (w).withHeight (kh)); bGain.setVisible (true);
        bQ.setBounds (c.withHeight (kh)); bQ.setVisible (true); bQ.setEnabled (showQ);
    }

    if (show[3])
    {
        gateArea = a;
        auto c = gateArea.reduced (10, 5);
        auto hdr = c.removeFromTop (24);
        gateOn.setBounds (hdr.removeFromRight (54).reduced (0, 1));
        gateOn.setVisible (true);
        c.removeFromTop (4);
        gateGrArea = c.removeFromRight (38);
        c.removeFromRight (8);
        const int w = c.getWidth() / 6;
        const int kh = std::min (ArcKnob::kHeight, c.getHeight());
        for (int i = 0; i < 6; ++i)
        {
            gateKnobs[(size_t) i].setBounds (c.removeFromLeft (w).withHeight (kh)); gateKnobs[(size_t) i].setVisible (true);
        }
    }

    if (show[4])
    {
        resoArea = a;
        auto c = resoArea.reduced (10, 5);
        auto hdr = c.removeFromTop (24);
        resoOn.setBounds (hdr.removeFromRight (54).reduced (0, 1));
        resoOn.setVisible (true);
        c.removeFromTop (4);
        resoGrArea = c.removeFromRight (38);
        c.removeFromRight (8);
        const int w = c.getWidth() / 7;
        const int kh = std::min (ArcKnob::kHeight, c.getHeight());
        for (int i = 0; i < 7; ++i)
        {
            resoKnobs[(size_t) i].setBounds (c.removeFromLeft (w).withHeight (kh)); resoKnobs[(size_t) i].setVisible (true);
        }
    }

    if (show[2])
    {
        dynArea = a;
        auto c = dynArea.reduced (10, 5);
        auto hdr = c.removeFromTop (24);
        dynOn.setBounds (hdr.removeFromRight (54).reduced (0, 1));
        dynOn.setVisible (true);
        if (t.lockedDynType < 0)
        {
            hdr.removeFromRight (6);
            dynType.setBounds (hdr.removeFromRight (114).reduced (0, 1));
            dynType.setVisible (true);
        }
        if (t.nDyn > 1)
        {
            hdr.removeFromRight (6);
            auto bank = hdr.removeFromRight (t.nDyn * 38);
            for (int k = 0; k < t.nDyn; ++k)
            {
                dynBtns[(size_t) k].setBounds (bank.removeFromLeft (38).reduced (1, 1));
                dynBtns[(size_t) k].setVisible (true);
            }
        }
        c.removeFromTop (4);
        grArea = c.removeFromRight (38);
        c.removeFromRight (8);
        const bool shelf = (t.lockedDynType >= 0 ? t.lockedDynType : (int) proc.apvts.getRawParameterValue (dynId (selDyn, "Type"))->load()) == 1;
        const int n = 7;
        const int w = c.getWidth() / (shelf ? n - 1 : n);
        const int kh = std::min (ArcKnob::kHeight, c.getHeight());
        for (int i = 0; i < n; ++i)
        {
            if (shelf && i == 1) continue; // no Q for the shelf
            dynKnobs[(size_t) i].setBounds (c.removeFromLeft (w).withHeight (kh)); dynKnobs[(size_t) i].setVisible (true);
        }
    }
    for (auto* l : { &lFreq, &lGain, &lQ, &lHpfF, &lLpfF }) l->setVisible (false);
    for (auto& l : dynLabels) l.setVisible (false);
    for (auto& l : gateLabels) l.setVisible (false);
    for (auto& l : resoLabels) l.setVisible (false);
}

//==============================================================================
void CleanupView::paint (juce::Graphics& g)
{
    using namespace jpk::flat;
    g.fillAll (col::bg);
    drawTopBar (g, headerArea);
    {
        auto h = headerArea.reduced (16, 0);
        g.setColour (col::text); g.setFont (caps (13.0f, 0.1f));
        g.drawText (cl::kDynamicEdition ? "MSN025 DYN CLEANUP" : "MSN020 CLEANUP", h.removeFromLeft (200), juce::Justification::centredLeft, false);
        g.setColour (col::sub); g.setFont (mono (11.0f));
        g.drawText (juce::String ("v") + JucePlugin_VersionString, headerArea.getX() + 16, headerArea.getBottom() - 16, 120, 12, juce::Justification::centredLeft, false);
        for (int s : sepX) if (s > 0) drawBarSeparator (g, s, headerArea);
    }
    drawPanel (g, cardArea);
    drawPanel (g, outArea);
    drawPanel (g, resultArea);
    drawPanel (g, monitorBarArea);
    drawPanel (g, toolsArea);
    paintMonitorBar (g, monitorBarArea);
    if (proc.isMyMix()) paintMyMixCard (g, cardArea); else paintMissionCard (g, cardArea);
    paintToolHeaders (g);
    if (proc.isMyMix()) paintGuide (g, resultArea); else paintResultPanel (g, resultArea);
}

void CleanupView::paintMonitorBar (juce::Graphics& g, juce::Rectangle<int> area)
{
    using namespace jpk::flat;
    if (! proc.isMyMix()) drawCaps (g, "MONITOR", area.withTrimmedLeft (16).withWidth (80), col::sub, juce::Justification::centredLeft, 11.0f);
}

void CleanupView::paintMyMixCard (juce::Graphics& g, juce::Rectangle<int> area)
{
    using namespace jpk::flat;
    juce::ignoreUnused (area);
    const bool j = ja();
    g.setColour (col::text); g.setFont (mono (13.0f, true));
    g.drawText (cl::kDynamicEdition ? "MSN025  MY MIX" : "MSN020  MY MIX", lCode, juce::Justification::centredLeft, false);
    drawLines (g, tr ("自分の曲のクリーンアップ", "Cleanup of your track"), lTitle, sans (16.0f, true), col::text, 2);
    drawLines (g, tr ("DAW の入力にそのままかかります。点数や判定はありません。スペクトラムを見ながら削り、ランプで削りすぎを確認します。",
                      "Runs on the DAW input as a real processor. No score, no judging. Cut while watching the spectrum, and check the lamps for over-cutting."),
               lDesc, sans (12.0f), col::sub, 7);
    drawCaps (g, "TRACK ROLE", lRoleLbl);
    auto r = lCheck;
    drawCaps (g, "CHECKPOINTS", r.removeFromTop (16)); r.removeFromTop (4);
    for (const auto& it : guide)
    {
        auto row = r.removeFromTop (28);
        auto dot = row.removeFromLeft (20).withSizeKeepingCentre (9, 9).toFloat();
        drawDot (g, dot.getCentreX(), dot.getCentreY(), 9.0f, it.lamp == jpk::lab::Lamp::Red ? col::gr : (it.lamp == jpk::lab::Lamp::Yellow ? col::target : col::sub));
        auto vr = row.removeFromRight (96);
        g.setColour (col::text); g.setFont (sans (12.0f));
        g.drawFittedText (it.name.get (j), row, juce::Justification::centredLeft, 1);
        g.setColour (col::sub); g.setFont (mono (11.0f)); g.drawText (it.value.isEmpty() ? u8 ("—") : it.value, vr, juce::Justification::centredRight, false);
    }
    drawLines (g, tr ("入力は DAW のトラックに固定です。［HOLD: INPUT］を押している間は処理前の音（音量は処理後にそろえます）。Delta は削った音だけを聴けます。",
                      "The input is the DAW track. Hold HOLD: INPUT to hear the unprocessed sound (level matched). Delta lets you hear only what you removed."),
               lNote, sans (11.0f), col::sub, 7);
}

void CleanupView::paintGuide (juce::Graphics& g, juce::Rectangle<int> area)
{
    using namespace jpk::flat;
    auto r = area.reduced (dim::panelPad);
    drawCaps (g, "GUIDE", r.removeFromTop (24), col::text, juce::Justification::centredLeft, 12.0f);
    drawLines (g, tr ("目安です。点数ではありません。", "A rule of thumb, not a score."), r.removeFromTop (20), sans (11.5f), col::sub, 1);
    r.removeFromTop (8);
    bool any = false;
    const bool haveSignal = proc.getAnalyzer().gatedTime() >= 2.0;
    for (const auto& it : guide)
    {
        if (it.lamp != jpk::lab::Lamp::Yellow && it.lamp != jpk::lab::Lamp::Red) continue;
        any = true;
        auto row = r.removeFromTop (74);
        auto dot = row.removeFromLeft (20);
        drawDot (g, (float) dot.getCentreX(), (float) dot.getY() + 9.0f, 9.0f, it.lamp == jpk::lab::Lamp::Red ? col::gr : col::target);
        g.setColour (col::text); g.setFont (sans (12.5f, true));
        g.drawText (it.name.get (ja()) + "  " + it.value, row.removeFromTop (20), juce::Justification::centredLeft, false);
        drawLines (g, it.reason.get (ja()), row, sans (11.5f), col::sub, 3);
    }
    if (! any)
        drawLines (g, haveSignal ? tr ("気になる点はありません。", "Nothing stands out.") : tr ("再生すると表示されます（約3秒で安定）。", "Play to see the guide (settles in ~3 s)."),
                   r, sans (12.0f), haveSignal ? col::text : col::sub, 4);
}

void CleanupView::paintMissionCard (juce::Graphics& g, juce::Rectangle<int> area)
{
    using namespace jpk::flat;
    juce::ignoreUnused (area);
    const auto& m = proc.mission();
    const auto& res = proc.getResult();
    const int total = (int) cl::missions().size();
    int passed = 0;
    for (int i = 0; i < total; ++i) if (proc.isPassed (i)) ++passed;
    const juce::String dotSep = juce::String::fromUTF8 ("  \xc2\xb7  ");

    auto codeRow = lCode;
    g.setColour (col::sub); g.setFont (mono (11.0f));
    g.drawText (juce::String (passed) + " / " + juce::String (total) + " PASSED", codeRow.removeFromRight (110), juce::Justification::centredRight, false);
    g.setColour (col::text); g.setFont (mono (13.0f, true));
    g.drawText (u8 (m.code) + dotSep + u8 (cl::levelName (proc.getLevel(), false)).toUpperCase(), codeRow, juce::Justification::centredLeft, false);

    drawLines (g, tr (m.titleJa, m.titleEn), lTitle, sans (16.0f, true), col::text, 2);

    drawCaps (g, "OBJECTIVE", lGoalLbl);
    drawLines (g, tr (m.goalJa, m.goalEn), lGoal, sans (13.0f), col::text, 3);
    drawCaps (g, "PASS CRITERIA", lCritLbl, col::sub);
    drawLines (g, criteriaText(), lCrit, sans (12.0f), col::target, 3);
    drawCaps (g, "HOW TO", lHowLbl);
    stepList.paint (g, lHow);
    drawCaps (g, "SOURCE", lSrcLbl);

    if (hintLevel > 0 && ! lHintBox.isEmpty())
    {
        g.setColour (col::raised); g.fillRect (lHintBox);
        juce::String h = tr ("ヒント① ", "HINT 1: ") + cl::hintWhere (m, proc.getChallenge(), ja());
        if (hintLevel > 1) h << "\n" << tr ("ヒント② ", "HINT 2: ") << cl::hintValues (m, proc.getChallenge(), ja());
        drawLines (g, h, lHintBox.reduced (10, 6), sans (11.5f), col::text, 5);
    }
    // course progress bar
    if (! lProgR.isEmpty())
    {
        auto pr = lProgR;
        drawCaps (g, "COURSE", pr.removeFromTop (14), col::sub, juce::Justification::centredLeft, 11.0f);
        pr.removeFromTop (6);
        g.setColour (col::ring); g.fillRect (pr.removeFromTop (3));
        if (total > 0 && passed > 0) { g.setColour (col::text); g.fillRect (pr.getX(), pr.getY() - 3, pr.getWidth() * passed / total, 3); }
    }
}

juce::String CleanupView::criteriaText() const { return cltext::criteriaText (proc); }
juce::String CleanupView::coachText() const { return cltext::coachText (proc); }

void CleanupView::paintOutputMeter (juce::Graphics& g, juce::Rectangle<int> area)
{
    using namespace jpk::flat;
    if (area.isEmpty()) return;
    auto dbToFrac = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f); };
    auto txt = [] (float db) { return db <= -90.0f ? juce::String ("-inf") : juce::String (db, 1); };
    const float top = (float) area.getY() + 24.0f, bottom = (float) area.getBottom() - 38.0f;
    std::vector<VBar> bars;
    bars.push_back ({ txt (outRmsDb), "RMS", "dBFS", dbToFrac (outRmsDb), false, col::text });
    bars.push_back ({ txt (outHoldDb), "PEAK", "dBFS", dbToFrac (outHoldDb), false, outHoldDb > -0.5f ? col::gr : col::text });
    drawVBars (g, (float) area.getX() + 4.0f, top, bottom, bars);
}

void CleanupView::paintToolHeaders (juce::Graphics& g)
{
    const auto t = proc.getTools();
    drawHardwareModuleBay (g, hpfArea, juce::String ("LOW CUT / HPF") + (t.lockedSlope >= 0 ? " [LOCK]" : ""), kText);
    drawHardwareModuleBay (g, lpfArea, "HIGH CUT / LPF", kText);
    drawHardwareModuleBay (g, bandArea, t.nBands > 1 ? juce::String ("PARAMETRIC EQ")
                                                     : juce::String ("PARAMETRIC BELL EQ"), kAccent);

    const bool deEss = t.lockedDynType == 1;
    drawHardwareModuleBay (g, dynArea, deEss ? juce::String ("DE-ESSER (HIGH SHELF)")
                                             : juce::String ("DYNAMIC EQ   BAND D") + juce::String (selDyn + 1), kAmber);
    if (! grArea.isEmpty())
        drawLedVerticalGrMeter (g, grArea, proc.getGainReduction (selDyn), 24.0f,
                                proc.apvts.getRawParameterValue (dynId (selDyn, "Range"))->load());

    drawHardwareModuleBay (g, gateArea, juce::String ("GATE / EXPANDER"), kAmber);
    if (! gateGrArea.isEmpty())
        drawLedVerticalGrMeter (g, gateGrArea, proc.getGateReduction(), 60.0f, 0.0f);

    drawHardwareModuleBay (g, resoArea, juce::String ("RESONANCE SUPPRESSOR"), kAmber);
    if (! resoGrArea.isEmpty())
        drawLedVerticalGrMeter (g, resoGrArea, proc.resoMaxGr(), 24.0f,
                                proc.apvts.getRawParameterValue ("rRange")->load());

    jpk::flat::drawCaps (g, "OUTPUT", outArea.reduced (jpk::flat::dim::panelPad).removeFromTop (18), jpk::flat::col::text, juce::Justification::centredLeft, 12.0f);
    paintOutputMeter (g, outMeterArea);

    if (t.nBands == 0 && ! t.hpf && ! t.lpf && t.nDyn == 0 && ! t.gate && ! t.reso)
    {
        auto waitArea = toolsArea.withTrimmedRight (154).reduced (24);
        g.setColour (needsMethodChoice() ? kMuted.brighter (0.1f) : kPass.withAlpha (0.9f));
        g.setFont (uiFont (11.8f, true));
        g.drawFittedText (needsMethodChoice()
                              ? tr ("上のアナライザー画面で方法（STEP 1）を選ぶと、使用するハードウェアEQモジュールが起動します。",
                                    "Choose a method (STEP 1) on the analyzer above to engage the hardware EQ module.")
                              : tr ("HARDWARE BYPASS / 処理なし — EQ・フィルターを通さず原音をそのまま出力中",
                                    "HARDWARE BYPASS — Passing audio untouched with no EQ or filter engaged."),
                          waitArea, juce::Justification::centred, 2);
    }
}

//==============================================================================
juce::String CleanupView::revealText() const { return cltext::revealText (proc); }

void CleanupView::paintResultPanel (juce::Graphics& g, juce::Rectangle<int> area)
{
    // Same window as Pan & Width Lab: RESULT header, Judge button, then the judged (or live) result.
    const auto& m = proc.mission();
    const bool live = proc.isLiveScore();
    const auto& liveRes = proc.getResult();
    const auto& res = live ? liveRes : proc.judged;
    const bool shown = live ? liveRes.valid : (proc.hasJudged && ! needsMethodChoice());
    auto r = area.reduced (jpk::flat::dim::panelPad);

    auto head = r.removeFromTop (24);
    jpk::flat::drawCaps (g, "JUDGE", head, kText, juce::Justification::centredLeft, 12.0f);

    if (needsMethodChoice())
    {
        r.removeFromTop (44);   // the Judge / Reveal buttons
        g.setColour (kMuted); g.setFont (uiFont (11.0f));
        g.drawFittedText (tr ("まず左のアナライザー画面で方法（STEP 1）を選んでください。", "First choose the method (STEP 1) on the analyzer."), r, juce::Justification::topLeft, 3);
        return;
    }
    r.removeFromTop (44);   // the Judge / Reveal buttons
    if (! live && proc.judgePendingAt > 0.0)
    {
        g.setColour (kGold); g.setFont (uiFont (11.0f, true));
        g.drawFittedText (tr ("判定中…（音が落ち着くまで数秒お待ちください）", "Judging… (a few seconds while the sound settles)"), r.removeFromTop (40), juce::Justification::topLeft, 2);
        return;
    }
    if (! liveRes.valid && ! (shown && ! live))
    {
        g.setColour (kMuted); g.setFont (uiFont (11.0f));
        g.drawFittedText (tr ("解析中… 音声を再生してください（", "Analysing… play audio (") + juce::String (liveRes.analysedSeconds, 1) + " / 2.0 s)\n"
                          + tr ("DAW の素材がない時は、上部の SOURCE を Demo に切り替えると内蔵ループ素材で練習できます。",
                               "No track audio? Switch SOURCE to Demo in the top bar to practise with the built-in loop."),
                          r, juce::Justification::topLeft, 5);
        return;
    }
    if (! live && ! proc.hasJudged)
    {
        g.setColour (kText.withAlpha (0.9f)); g.setFont (uiFont (11.0f));
        g.drawFittedText (tr ("耳で聴いて設定できたら［判定する］を押してください。合格かどうかと点数は、判定のあとに表示されます。\n\n（いつも点数を見ながら練習したいときは「点数を常に表示」をオンに）",
                              "When you have set it by ear, press Judge. Pass or fail and the score appear after judging.\n\n(To practise with the score always visible, switch on \"Always show score\".)"),
                          r, juce::Justification::topLeft, 8);
        return;
    }
    if (! live && proc.judgedStale)
    {
        g.setColour (kGold); g.setFont (uiFont (11.0f, true));
        g.drawFittedText (tr ("設定を変えました。もう一度［判定する］を押してください（下は前回の判定）。", "Settings changed. Press Judge again (below: the last judgement)."), r.removeFromTop (34), juce::Justification::topLeft, 2);
    }
    g.setColour (res.pass ? kText : kGold); g.setFont (uiFont (13.0f, true));
    g.drawText ((res.pass ? tr ("合格 ✓  ", "PASS ✓  ") : (live ? tr ("まだ  ", "Not yet  ") : tr ("不合格  ", "Fail  "))) + juce::String ((int) std::round (res.score)) + tr (" 点", " pts"),
                r.removeFromTop (24), juce::Justification::centredLeft);

    r.removeFromTop (8);

    auto meter = [&] (juce::Rectangle<int> row, const juce::String& label, float value, float maxV, float mark, bool higherIsBetter, const juce::String& txt)
    {
        g.setColour (kText); g.setFont (uiFont (11.0f));
        g.drawText (label, row.removeFromTop (15), juce::Justification::centredLeft);
        auto bar = row.removeFromTop (12).toFloat();
        g.setColour (kWell); g.fillRect (bar);
        
        const bool ok = higherIsBetter ? value >= mark : value <= mark;
        g.setColour (ok ? kPass : (higherIsBetter ? kAmber : kWarn));
        g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, value / maxV)));
        const float mx = bar.getX() + bar.getWidth() * juce::jlimit (0.0f, 1.0f, mark / maxV);
        g.setColour (kGold); g.fillRect (mx - 1.0f, bar.getY() - 2.5f, 2.2f, bar.getHeight() + 5.0f);
        g.setColour (kMuted); g.setFont (uiFont (11.0f));
        g.drawText (txt, row.removeFromTop (15), juce::Justification::centredLeft);
    };

    const int col1W = 96, col2W = 70;

    if (m.method == cl::MethodQ::MultiAnswerReso)
    {
        const auto& slots = proc.getSlots();
        const auto opts = cl::methodOptions (m.method);
        const auto lim = proc.limits();
        g.setFont (uiFont (11.0f, true)); g.setColour (kMuted);
        auto hdr = r.removeFromTop (18);
        g.drawText (tr ("案", "Answer"), hdr.removeFromLeft (col1W), juce::Justification::centredLeft);
        g.drawText (tr ("共鳴の残り", "Res. left"), hdr.removeFromLeft (col2W), juce::Justification::centredLeft);
        g.drawText (tr ("削りすぎ", "Over-cut"), hdr, juce::Justification::centredLeft);
        for (int i = 0; i < 3; ++i)
        {
            auto row = r.removeFromTop (20);
            const auto& sl = slots[(size_t) i];
            const bool cur = proc.getMethodChoice() == i;
            const auto& q = sl.saved ? sl.reso : res.reso;
            g.setColour (cur ? kAccent : kText); g.setFont (uiFont (11.0f, cur));
            g.drawFittedText (tr (opts[(size_t) i].ja, opts[(size_t) i].en), row.removeFromLeft (col1W).reduced (0, 1), juce::Justification::centredLeft, 1);
            const bool show = sl.saved || cur;
            g.setColour (! show ? kMuted : (q.remainPct <= lim.target ? kPass : kAmber));
            g.drawText (show ? juce::String ((int) std::round (q.remainPct)) + " %" + (sl.saved ? "" : " *") : juce::String::fromUTF8 ("—"), row.removeFromLeft (col2W), juce::Justification::centredLeft);
            g.setColour (! show ? kMuted : (q.overcutDb <= lim.maxDamage ? kPass : kAmber));
            g.drawText (show ? juce::String (q.overcutDb, 2) + " dB" : juce::String::fromUTF8 ("—"), row, juce::Justification::centredLeft);
        }
        g.setColour (kMuted); g.setFont (uiFont (11.0f));
        g.drawText (tr ("* は保存前の現在値。緑＝基準内", "* = current, not saved yet. Green = within limit"), r.removeFromTop (16), juce::Justification::centredLeft);
        if (slots[0].saved && slots[1].saved && slots[2].saved)
        {
            int best = 0; float bestCost = 1.0e9f;
            for (int i = 0; i < 3; ++i)
            {
                const auto& q = slots[(size_t) i].reso;
                const float cost = q.remainPct / lim.target + q.overcutDb / lim.maxDamage;
                if (cost < bestCost) { bestCost = cost; best = i; }
            }
            g.setColour (kGold); g.setFont (uiFont (11.0f, true));
            g.drawFittedText (tr ("基準にいちばん近い案：", "Closest to both limits: ") + tr (opts[(size_t) best].ja, opts[(size_t) best].en), r.removeFromTop (18), juce::Justification::centredLeft, 1);
            g.setColour (kMuted.brighter (0.1f)); g.setFont (uiFont (11.0f));
            g.drawFittedText (tr ("固定のベルは山が動くと外れ、深くすると本体を削ります。ダイナミックEQは音量には反応しても周波数は動きません。サプレッサーは、その瞬間に飛び出している所を探して削るので、動く共鳴を追いかけられます。",
                                  "Static bells miss a moving peak, and deep ones cut the music. A dynamic EQ reacts to level but its frequency is fixed. The suppressor looks for whatever sticks out at that moment, so it follows moving resonances."), r, juce::Justification::topLeft, 5);
        }
        return;
    }

    if (m.method == cl::MethodQ::MultiAnswerDyn)
    {
        const auto& slots = proc.getSlots();
        const auto opts = cl::methodOptions (m.method);
        g.setFont (uiFont (11.0f, true)); g.setColour (kMuted);
        auto hdr = r.removeFromTop (18);
        g.drawText (tr ("案", "Answer"), hdr.removeFromLeft (col1W), juce::Justification::centredLeft);
        g.drawText (tr ("強い所の残り", "Loud left"), hdr.removeFromLeft (col2W), juce::Justification::centredLeft);
        g.drawText (tr ("静かな所", "Quiet chg"), hdr, juce::Justification::centredLeft);
        for (int i = 0; i < 3; ++i)
        {
            auto row = r.removeFromTop (20);
            const auto& s = slots[(size_t) i];
            const bool cur = proc.getMethodChoice() == i;
            const auto& d = s.saved ? s.dyn : res.dyn;
            g.setColour (cur ? kAccent : kText); g.setFont (uiFont (11.0f, cur));
            g.drawFittedText (tr (opts[(size_t) i].ja, opts[(size_t) i].en), row.removeFromLeft (col1W).reduced (0, 1), juce::Justification::centredLeft, 1);
            const bool show = s.saved || cur;
            auto cell = [&] (float v, float lim, juce::Rectangle<int> rc)
            {
                g.setColour (! show ? kMuted : (v <= lim ? kPass : kAmber));
                g.drawText (show ? juce::String (v, 1) + " dB" + (s.saved ? "" : " *") : juce::String::fromUTF8 ("—"), rc, juce::Justification::centredLeft);
            };
            cell (d.loudRms, proc.limits().target, row.removeFromLeft (col2W));
            cell (d.quietRms, proc.limits().maxDamage, row);
        }
        g.setColour (kMuted); g.setFont (uiFont (11.0f));
        g.drawText (tr ("* は保存前の現在値。緑＝基準内", "* = current, not saved yet. Green = within limit"), r.removeFromTop (16), juce::Justification::centredLeft);
        if (slots[0].saved && slots[1].saved && slots[2].saved)
        {
            int best = -1; float bestCost = 1.0e9f;
            for (int i = 0; i < 3; ++i)
            {
                const auto& d = slots[(size_t) i].dyn;
                const float cost = d.loudRms / proc.limits().target + d.quietRms / proc.limits().maxDamage;
                if (cost < bestCost) { bestCost = cost; best = i; }
            }
            g.setColour (kGold); g.setFont (uiFont (11.0f, true));
            g.drawFittedText (tr ("基準にいちばん近い案：", "Closest to both limits: ") + tr (opts[(size_t) best].ja, opts[(size_t) best].en), r.removeFromTop (18), juce::Justification::centredLeft, 1);
            g.setColour (kMuted.brighter (0.1f)); g.setFont (uiFont (11.0f));
            g.drawFittedText (tr ("固定EQは「強い所」と「静かな所」を同時に満たせません。ダイナミックEQは、汚れが出た瞬間だけ下げるので両方を満たせます。",
                                  "A static EQ can't satisfy both columns at once. A dynamic EQ cuts only while the problem is there, so it can."), r, juce::Justification::topLeft, 4);
        }
        return;
    }

    if (m.method == cl::MethodQ::MultiAnswer)
    {
        const auto& slots = proc.getSlots();
        const auto opts = cl::methodOptions (m.method);
        g.setFont (uiFont (11.0f, true)); g.setColour (kMuted);
        auto hdr = r.removeFromTop (18);
        g.drawText (tr ("案", "Answer"), hdr.removeFromLeft (col1W), juce::Justification::centredLeft);
        g.drawText (tr ("ノイズ低減", "Reduction"), hdr.removeFromLeft (col2W), juce::Justification::centredLeft);
        g.drawText (tr ("本体の変化", "Change"), hdr, juce::Justification::centredLeft);
        for (int i = 0; i < 3; ++i)
        {
            auto row = r.removeFromTop (20);
            const auto& s = slots[(size_t) i];
            const bool cur = proc.getMethodChoice() == i;
            g.setColour (cur ? kAccent : kText); g.setFont (uiFont (11.0f, cur));
            g.drawFittedText (tr (opts[(size_t) i].ja, opts[(size_t) i].en), row.removeFromLeft (col1W).reduced (0, 1), juce::Justification::centredLeft, 1);
            const auto& n = s.saved ? s.noise : res.noise;
            g.setColour (s.saved ? kText : kMuted);
            g.drawText ((s.saved || cur) ? "-" + juce::String (n.reductionDb, 1) + " dB" + (s.saved ? "" : " *") : juce::String::fromUTF8 ("—"), row.removeFromLeft (col2W), juce::Justification::centredLeft);
            g.drawText ((s.saved || cur) ? juce::String (n.damageDb, 2) + " dB" : juce::String::fromUTF8 ("—"), row, juce::Justification::centredLeft);
        }
        g.setColour (kMuted); g.setFont (uiFont (11.0f));
        g.drawText (tr ("* は保存前の現在値", "* = current, not saved yet"), r.removeFromTop (16), juce::Justification::centredLeft);
        if (slots[0].saved && slots[1].saved && slots[2].saved)
        {
            auto bestFor = [&] (float target, float maxDmg) -> int
            {
                int best = -1; float bestDmg = 1.0e9f;
                for (int i = 0; i < 3; ++i)
                {
                    const auto& n = slots[(size_t) i].noise;
                    if (n.reductionDb >= target && n.damageDb <= maxDmg && n.damageDb < bestDmg) { bestDmg = n.damageDb; best = i; }
                }
                return best;
            };
            const int light = bestFor (6.0f, 1.0f), deep = bestFor (20.0f, 1.5f);
            auto name = [&] (int i) { return i < 0 ? tr ("条件内で届いた案なし", "none within limit") : tr (opts[(size_t) i].ja, opts[(size_t) i].en); };
            g.setColour (kGold); g.setFont (uiFont (11.0f, true));
            g.drawFittedText (tr ("軽く（-6dB・変化1.0以内）：", "Gentle (-6 dB, ≤1.0): ") + name (light), r.removeFromTop (17), juce::Justification::centredLeft, 1);
            g.drawFittedText (tr ("深く（-20dB・変化1.5以内）：", "Deep (-20 dB, ≤1.5): ") + name (deep), r.removeFromTop (17), juce::Justification::centredLeft, 1);
            g.setColour (kMuted.brighter (0.1f)); g.setFont (uiFont (11.0f));
            g.drawFittedText (tr ("同じ低減量なら、本体の変化が小さい案が良い案です。", "For the same reduction, the answer that changes the source least wins."), r, juce::Justification::topLeft, 2);
        }
        return;
    }

    if (m.goal == cl::Goal::ResoMatch)
    {
        const auto& q = res.reso;
        const auto lim = proc.limits();
        meter (r.removeFromTop (44), tr ("共鳴の残り（処理前＝100%）", "Resonance left (before = 100 %)"), q.remainPct, 100.0f, lim.target, false,
               juce::String ((int) std::round (q.remainPct)) + " %   (" + tr ("処理前 +", "before +") + juce::String (q.excessDirtyDb, 2) + " dB)   " + tr ("基準 ", "limit ") + juce::String ((int) lim.target) + " %");
        r.removeFromTop (3);
        meter (r.removeFromTop (44), tr ("削りすぎ（Clean より下がった量の平均）", "Over-cut (mean drop below Clean)"), q.overcutDb, 3.0f, lim.maxDamage, false,
               juce::String (q.overcutDb, 2) + " dB   " + tr ("基準 ", "limit ") + juce::String (lim.maxDamage, 1) + " dB");
    }
    else if (m.goal == cl::Goal::GateMatch)
    {
        const auto& gm = res.gate;
        const auto lim = proc.limits();
        meter (r.removeFromTop (41), tr ("隙間のノイズ低減", "Noise drop in the gaps"), std::max (0.0f, gm.gapReductionDb), 40.0f, lim.target, true,
               "-" + juce::String (std::max (0.0f, gm.gapReductionDb), 1) + " dB   " + tr ("目標 -", "target -") + juce::String (lim.target, 0) + " dB");
        meter (r.removeFromTop (41), tr ("音の頭・本体の変化", "Change on the hits"), gm.hitRms, 6.0f, lim.maxDamage, false,
               juce::String (gm.hitRms, 2) + " dB   " + tr ("基準 ", "limit ") + juce::String (lim.maxDamage, 1) + " dB");
        meter (r.removeFromTop (41), tr ("余韻の変化", "Change on the tails"), gm.tailRms, 12.0f, lim.passScore, false,
               juce::String (gm.tailRms, 1) + " dB   " + tr ("基準 ", "limit ") + juce::String (lim.passScore, 1) + " dB");
    }
    else if (m.goal == cl::Goal::DynMatch)
    {
        const auto& d = res.dyn;
        const auto lim = proc.limits();
        meter (r.removeFromTop (44), tr ("強い瞬間の残り（汚れが出た所）", "Loud moments: problem left"), d.loudRms, 8.0f, lim.target, false,
               juce::String (d.loudRms, 1) + " dB  (" + tr ("平均 ", "mean ") + (d.loudMean >= 0 ? "+" : "") + juce::String (d.loudMean, 1) + ")   " + tr ("基準 ", "limit ") + juce::String (lim.target, 1) + " dB");
        r.removeFromTop (3);
        meter (r.removeFromTop (44), tr ("静かな所の変化（汚れがない所）", "Quiet moments: change"), d.quietRms, 4.0f, lim.maxDamage, false,
               juce::String (d.quietRms, 1) + " dB  (" + tr ("平均 ", "mean ") + (d.quietMean >= 0 ? "+" : "") + juce::String (d.quietMean, 1) + ")   " + tr ("基準 ", "limit ") + juce::String (lim.maxDamage, 1) + " dB");
    }
    else if (m.goal == cl::Goal::ReduceNoise)
    {
        const auto& n = res.noise;
        const auto lim = proc.limits();
        meter (r.removeFromTop (44), tr ("ノイズ低減", "Noise reduction"), std::max (0.0f, n.reductionDb), 30.0f, lim.target, true,
               "-" + juce::String (std::max (0.0f, n.reductionDb), 1) + " dB   " + tr ("目標 -", "target -") + juce::String (lim.target, 1) + " dB");
        r.removeFromTop (3);
        meter (r.removeFromTop (44), tr ("本体の変化（40Hz〜12.5kHz の最大）", "Change to the source (max, 40 Hz–12.5 kHz)"), n.damageDb, 6.0f, lim.maxDamage, false,
               juce::String (n.damageDb, 2) + " dB @ " + fmtHz (n.damageFreq) + "   " + tr ("許容 ", "allowed ") + juce::String (lim.maxDamage, 1) + " dB"
               + (n.boostDb > 1.0f ? tr ("   ブースト +", "   boost +") + juce::String (n.boostDb, 1) + " dB" : juce::String()));
    }
    else
    {
        const auto& s = res.match;
        auto top = r.removeFromTop (42);
        const float passScore = proc.limits().passScore;
        const juce::Colour sc = s.score >= passScore ? kPass : (s.score >= 60 ? kAmber : kDirty);
        g.setColour (sc); g.setFont (uiFont (32.0f, true));
        g.drawText (juce::String ((int) std::round (s.score)), top.removeFromLeft (72), juce::Justification::centredLeft);
        g.setFont (uiFont (11.0f));
        g.setColour (kText);  g.drawText (tr ("処理前 ", "Before ") + juce::String ((int) std::round (s.beforeScore)) + tr ("　合格 ", "   pass ") + juce::String ((int) passScore), top.removeFromTop (14), juce::Justification::left);
        g.setColour (kDirty); g.drawText (tr ("残り汚れ ", "Residual ") + juce::String (s.residualDb, 1) + " dB", top.removeFromTop (13), juce::Justification::left);
        g.setColour (kWarn);  g.drawText (tr ("削りすぎ ", "Over-cut ") + juce::String (s.overDb, 1) + " dB", top.removeFromTop (13), juce::Justification::left);

        auto bars = r.removeFromTop (38);
        g.setColour (kWell);
        g.fillRect (bars.toFloat());
        const float mid = (float) bars.getCentreY();
        const float bw = (float) bars.getWidth() / cl::kNumScoreBands;
        g.setColour (kLine.brighter (0.2f));
        g.drawHorizontalLine ((int) mid, (float) bars.getX() + 2.0f, (float) bars.getRight() - 2.0f);
        for (int k = 0; k < cl::kNumScoreBands; ++k)
        {
            const float e = juce::jlimit (-12.0f, 12.0f, s.bandErr[(size_t) k]);
            const float hgt = std::abs (e) / 12.0f * (bars.getHeight() * 0.46f);
            const float bx = bars.getX() + (float) k * bw;
            if (s.dirtBand[(size_t) k] && proc.isRevealed()) { g.setColour (kGold.withAlpha (0.16f)); g.fillRect (bx, (float) bars.getY(), bw, (float) bars.getHeight()); }
            g.setColour (e > 0.5f ? kDirty : (e < -1.0f ? kWarn : kMuted));
            if (e >= 0) g.fillRect (bx + 1.0f, mid - hgt, std::max (1.5f, bw - 2.0f), hgt);
            else        g.fillRect (bx + 1.0f, mid,       std::max (1.5f, bw - 2.0f), hgt);
        }
        g.setColour (kMuted); g.setFont (uiFont (11.0f));
        g.drawText (tr ("帯域別誤差：上＝汚れ残り　下＝削りすぎ", "per band: up = problem left, down = over-cut"), r.removeFromTop (14), juce::Justification::centredLeft);
    }

    r.removeFromTop (5);
    auto coachBox = r.toFloat();
    g.setColour (kWell.withAlpha (0.55f));
    g.fillRect (coachBox);
    auto cr = r.reduced (8, 6);

    if (m.method != cl::MethodQ::None && proc.getMethodChoice() >= 0)
    {
        const bool right = proc.getMethodChoice() == proc.correctMethod();
        const auto opts = cl::methodOptions (m.method);
        const auto ex = cl::methodExplanation (m, proc.getChallenge());
        g.setColour (right ? kPass : kAmber); g.setFont (uiFont (11.0f, true));
        g.drawFittedText (tr ("方法：", "Method: ") + tr (opts[(size_t) proc.getMethodChoice()].ja, opts[(size_t) proc.getMethodChoice()].en)
                          + (right ? tr ("　正解 ✓", "  correct ✓")
                                   : tr (" → 正解：", " -> ") + tr (opts[(size_t) proc.correctMethod()].ja, opts[(size_t) proc.correctMethod()].en)),
                          cr.removeFromTop (18), juce::Justification::centredLeft, 1);
        cr.removeFromTop (2);
        jpk::flat::drawLines (g, tr (ex.ja, ex.en), cr, jpk::flat::sans (11.5f), kMuted, 12);
    }
    else if (proc.isRevealed())
    {
        jpk::flat::drawLines (g, revealText(), cr, jpk::flat::sans (11.5f), kGold, 12);
    }
    else
    {
        const auto c = coachText();
        jpk::flat::drawLines (g, c.isNotEmpty() ? (res.pass ? c : tr ("アドバイス：", "Tip: ") + c)
                                         : tr ("「ANSWER」で仕込まれた汚れを表示。「RETRY」で別の問題に挑戦できます。",
                                              "ANSWER shows the hidden problem. RETRY gives a new problem for the same mission."),
                              cr, jpk::flat::sans (11.5f), kText, 12);
    }
}

//==============================================================================
// Hover help for buttons, switches and dials (the HELP switch in the top bar turns it off)
void CleanupView::setupHelp()
{
    namespace fl2 = jpk::flat;
    help.isOn = [this] { return helpOn; };
    help.isJa = [this] { return ja(); };
    fl2::CommonControls c;
    c.help = &helpBtn; c.live = &liveBtn; c.stop = &playBtn; c.demo = &srcBtns[0]; c.track = &srcBtns[1]; c.match = &matchBtn;
    c.judge = &judgeBtn; c.answer = &revealBtn; c.retry = &retryBtn; c.lang = &langBtn; c.lesson = &modeLessonBtn; c.myMix = &modeMyBtn;
    c.prev = &prevBtn; c.next = &nextBtn; c.picker = &missionBox; c.hint = &hintBtn; c.compare = &compareBtn; c.role = &roleBox; c.zoom = &zoom;
    c.stopTitle = [this] { return juce::String (proc.isPlaying() ? "STOP" : "PLAY"); };
    c.hintTitle = [this] { return juce::String (hintLevel == 0 ? "HINT" : hintLevel == 1 ? "HINT 2" : "HIDE HINT"); };
    fl2::attachCommonHelp (help, c);
    help.attach (levelBox, "LEVEL", u8 ("難しさ：BEG（初級）／ INT（中級）／ ADV（上級）。合格の許容範囲が変わります。"), u8 ("Difficulty: beginner / intermediate / advanced. Changes the pass tolerance."));
    help.attach (srcBtns[2], "SAMPLE", u8 ("自分の音声ファイル（素材フォルダ）を入力にします。"), u8 ("Use your own audio file from the sample folder as the input."));
    help.attach (autoBtn, "AUTO", u8 ("オンにすると、DAW が再生を始めたとき内蔵素材を自動で止めて TRACK に切り替えます。"), u8 ("On: when the DAW starts playing, the built-in material stops and the input switches to TRACK."));
    help.attach (calibBtn, "INPUT TO -18 dB", u8 ("約3秒の再生で入力の大きさを測り、−18 dB に合うようトリムを入れます。"), u8 ("Measures about 3 s of the input and sets the trim so it sits at -18 dB."));
    help.attach (saveSlotBtn, "SAVE ANSWER", u8 ("今の設定をこの案として保存します。3案をそろえると比べられます。"), u8 ("Save the current setting as this answer. Save all three to compare them."));
    const char* mn[4] { "CLEAN", "DIRTY", "PROCESSED", "DELTA" };
    const char* mj[4] { "汚れる前のお手本の音を聴きます。", "汚れの入った元の音を聴きます。", "ツールを通した後の音を聴きます。", "削った音（処理前との差）だけを聴きます。" };
    const char* me[4] { "Hear the clean reference.", "Hear the original, with the problem.", "Hear the sound after your tools.", "Hear only what you removed (the difference)." };
    for (int i = 0; i < 4; ++i) help.attach (monBtns[(size_t) i], mn[i], u8 (mj[i]), u8 (me[i]));
    help.attach (hpfOn, "LOW CUT ON", u8 ("ローカット（HPF）のオン／オフ。"), u8 ("Switch the high-pass filter on or off."));
    help.attach (lpfOn, "HIGH CUT ON", u8 ("ハイカット（LPF）のオン／オフ。"), u8 ("Switch the low-pass filter on or off."));
    help.attach (bandOn, "BELL ON", u8 ("このベルバンドのオン／オフ。"), u8 ("Switch this bell band on or off."));
    help.attach (dynOn, "DYNAMIC ON", u8 ("このダイナミックバンドのオン／オフ。"), u8 ("Switch this dynamic band on or off."));
    help.attach (gateOn, "GATE ON", u8 ("ゲート／エキスパンダーのオン／オフ。"), u8 ("Switch the gate / expander on or off."));
    help.attach (resoOn, "SUPPRESSOR ON", u8 ("共鳴サプレッサーのオン／オフ。オンの間は2048サンプルのレイテンシーが出ます。"), u8 ("Switch the resonance suppressor on or off. It adds 2048 samples of latency while on."));
    help.attach (hpfFreq, "LOW CUT FREQ", u8 ("これより低い音を削ります。ダブルクリックで初期値。"), u8 ("Removes sound below this frequency. Double-click to reset."));
    help.attach (lpfFreq, "HIGH CUT FREQ", u8 ("これより高い音を削ります。ダブルクリックで初期値。"), u8 ("Removes sound above this frequency. Double-click to reset."));
    help.attach (hpfSlope, "SLOPE", u8 ("カットの傾き（dB/oct）。大きいほど急です。"), u8 ("Steepness of the cut (dB per octave). Higher = steeper."));
    help.attach (lpfSlope, "SLOPE", u8 ("カットの傾き（dB/oct）。大きいほど急です。"), u8 ("Steepness of the cut (dB per octave). Higher = steeper."));
    help.attach (bFreq, "FREQ", u8 ("このバンドが効く中心の周波数。"), u8 ("The centre frequency of this band."));
    help.attach (bGain, "GAIN", u8 ("このバンドで上げる／下げる量（dB）。"), u8 ("How much this band boosts or cuts (dB)."));
    help.attach (bQ, "Q", u8 ("効く幅。大きいほど狭く、小さいほど広くなります。"), u8 ("Width of the band. Higher = narrower, lower = wider."));
    help.attach (outGain, "TRIM", u8 ("最後の音量調整（dB）。"), u8 ("Final level trim (dB)."));
    static const char* dn[7] { "FREQ", "Q", "THRESHOLD", "RANGE", "RATIO", "ATTACK", "RELEASE" };
    static const char* dj[7] { "効く中心の周波数。", "効く幅。", "これを超えた音にだけ効きます。", "下げる量の上限（dB）。", "超えた分をどれだけ抑えるか。", "効き始めの速さ。", "戻る速さ。" };
    static const char* de[7] { "Centre frequency.", "Width.", "Acts only on sound above this level.", "Maximum cut (dB).", "How strongly the excess is reduced.", "How fast it starts to act.", "How fast it lets go." };
    for (int i = 0; i < 7; ++i) help.attach (dynKnobs[(size_t) i], juce::String ("DYNAMIC ") + dn[i], u8 (dj[i]), u8 (de[i]));
    static const char* gn[6] { "THRESHOLD", "RANGE", "RATIO", "ATTACK", "HOLD", "RELEASE" };
    static const char* gj[6] { "この音量より小さい所を下げます。", "下げる量の上限（dB）。", "どれだけ強く下げるか。", "開く速さ。", "開いたまま保つ時間。", "閉じる速さ。" };
    static const char* ge[6] { "Sound below this level is reduced.", "Maximum reduction (dB).", "How strongly it reduces.", "How fast it opens.", "How long it stays open.", "How fast it closes." };
    for (int i = 0; i < 6; ++i) help.attach (gateKnobs[(size_t) i], juce::String ("GATE ") + gn[i], u8 (gj[i]), u8 (ge[i]));
    static const char* rn[7] { "DEPTH", "SELECTIVITY", "MAX GR", "LO", "HI", "ATTACK", "RELEASE" };
    static const char* rj[7] { "共鳴をどれだけ抑えるか。", "どれだけ尖った所だけを狙うか。", "下げる量の上限（dB）。", "探す範囲の下端。", "探す範囲の上端。", "効き始めの速さ。", "戻る速さ。" };
    static const char* re[7] { "How much resonance is reduced.", "How narrow a peak it targets.", "Maximum reduction (dB).", "Lower edge of the search range.", "Upper edge of the search range.", "How fast it starts to act.", "How fast it lets go." };
    for (int i = 0; i < 7; ++i) help.attach (resoKnobs[(size_t) i], juce::String ("SUPPRESSOR ") + rn[i], u8 (rj[i]), u8 (re[i]));
}
