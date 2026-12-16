#include "PluginEditor.h"
#include "CoachText.h"

using namespace ui;
using namespace cltext;

#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "0.2.10"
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

void drawPanelSurface (juce::Graphics& g, juce::Rectangle<float> r,
                       juce::Colour fill = ui::kPanel, juce::Colour accent = ui::kAccent, bool leftRail = true)
{
    if (r.isEmpty()) return;
    juce::ColourGradient grad (fill.brighter (0.06f), r.getX(), r.getY(),
                               fill.darker (0.10f),   r.getX(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (ui::kLine.brighter (0.16f));
    g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);
    if (leftRail)
    {
        g.setColour (accent.withAlpha (0.88f));
        g.fillRoundedRectangle (juce::Rectangle<float> (r.getX() + 1.0f, r.getY() + 10.0f, 3.0f, r.getHeight() - 20.0f), 1.5f);
    }
}

void drawHardwareChassis (juce::Graphics& g, juce::Rectangle<float> r)
{
    if (r.isEmpty()) return;
    juce::ColourGradient face (ui::kRackTop, r.getX(), r.getY(), ui::kRackBot, r.getX(), r.getBottom(), false);
    g.setGradientFill (face);
    g.fillRoundedRectangle (r, 10.0f);

    // Subtle brushed-aluminum horizontal hairline texture
    g.setColour (juce::Colours::white.withAlpha (0.014f));
    for (float y = r.getY() + 4.0f; y < r.getBottom() - 4.0f; y += 3.0f)
        g.drawHorizontalLine ((int) y, r.getX() + 4.0f, r.getRight() - 4.0f);

    // Top bevel highlight & outer machined frame
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 10.0f, r.getRight() - 10.0f);
    g.setColour (ui::kLine.brighter (0.35f));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.2f);

    // Corner hex rack screws
    const float inset = 10.5f;
    const juce::Point<float> screws[4] {
        { r.getX() + inset,     r.getY() + inset },
        { r.getRight() - inset, r.getY() + inset },
        { r.getX() + inset,     r.getBottom() - inset },
        { r.getRight() - inset, r.getBottom() - inset }
    };
    for (auto sc : screws)
    {
        g.setColour (juce::Colour (0xff12151b));
        g.fillEllipse (sc.x - 4.0f, sc.y - 4.0f, 8.0f, 8.0f);
        g.setColour (ui::kLine.brighter (0.35f));
        g.drawEllipse (sc.x - 4.0f, sc.y - 4.0f, 8.0f, 8.0f, 0.9f);
        g.setColour (juce::Colour (0xff0a0c10));
        g.drawLine (sc.x - 2.0f, sc.y - 1.2f, sc.x + 2.0f, sc.y + 1.2f, 1.1f);
    }
}

void drawHardwareModuleBay (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, juce::Colour accent)
{
    if (r.isEmpty()) return;
    auto rf = r.toFloat().reduced (1.0f);
    juce::ColourGradient bay (juce::Colour (0xff181c23), rf.getX(), rf.getY(),
                              juce::Colour (0xff13171d), rf.getX(), rf.getBottom(), false);
    g.setGradientFill (bay);
    g.fillRoundedRectangle (rf, 7.0f);

    // Top silkscreen header strip
    auto hdrStrip = rf.withHeight (25.0f);
    g.setColour (juce::Colours::white.withAlpha (0.03f));
    g.fillRoundedRectangle (hdrStrip, 7.0f);
    g.setColour (ui::kLine.brighter (0.18f));
    g.drawHorizontalLine ((int) (rf.getY() + 25.0f), rf.getX() + 2.0f, rf.getRight() - 2.0f);

    g.setColour (ui::kLine.brighter (0.24f));
    g.drawRoundedRectangle (rf, 7.0f, 1.0f);

    // Silkscreen accent pip + engraved section title
    g.setColour (accent);
    g.fillRoundedRectangle (rf.getX() + 9.0f, rf.getY() + 7.5f, 3.0f, 10.0f, 1.5f);
    g.setColour (ui::kText.withAlpha (0.92f));
    g.setFont (ui::uiFont (10.5f, true));
    g.drawText (title, (int) rf.getX() + 17, (int) rf.getY() + 2, (int) rf.getWidth() - 24, 21, juce::Justification::centredLeft);
}

void drawLedVerticalGrMeter (juce::Graphics& g, juce::Rectangle<int> area, float grDb, float maxDb, float rangeMarkerDb)
{
    if (area.isEmpty()) return;
    auto ga = area;
    g.setColour (ui::kMuted);
    g.setFont (ui::uiFont (9.5f, true));
    g.drawText ("GR", ga.removeFromTop (14), juce::Justification::centred);

    auto readout = ga.removeFromBottom (16);
    auto well = ga.reduced (3, 2).toFloat();
    g.setColour (ui::kWell);
    g.fillRoundedRectangle (well, 3.5f);
    g.setColour (ui::kLine.brighter (0.2f));
    g.drawRoundedRectangle (well, 3.5f, 0.9f);

    const int nSeg = 16;
    const float pad = 2.5f;
    const float innerH = well.getHeight() - pad * 2.0f;
    const float segStep = innerH / (float) nSeg;
    const float frac = juce::jlimit (0.0f, 1.0f, grDb / std::max (1.0f, maxDb));

    // Grows top-to-bottom like classic hardware compressor/dynamic-EQ GR LEDs
    for (int i = 0; i < nSeg; ++i)
    {
        const float thresh = ((float) i + 0.35f) / (float) nSeg;
        const bool lit = grDb > 0.08f && frac >= thresh;
        const float sy = well.getY() + pad + (float) i * segStep;
        juce::Rectangle<float> seg (well.getX() + 3.0f, sy, well.getWidth() - 6.0f, std::max (2.0f, segStep - 1.6f));
        const juce::Colour litCol = (i >= nSeg - 3) ? ui::kDirty : ui::kAmber;
        g.setColour (lit ? litCol : juce::Colour (0xff20252e));
        g.fillRoundedRectangle (seg, 1.2f);
    }

    if (rangeMarkerDb > 0.0f)
    {
        const float ry = well.getY() + pad + innerH * juce::jlimit (0.0f, 1.0f, rangeMarkerDb / std::max (1.0f, maxDb));
        g.setColour (ui::kGold);
        g.fillRect (well.getX() + 1.0f, ry - 1.0f, well.getWidth() - 2.0f, 2.0f);
    }

    g.setColour (grDb > 0.1f ? ui::kAmber : ui::kMuted);
    g.setFont (ui::uiFont (9.5f, true));
    g.drawText (grDb > 0.05f ? "-" + juce::String (grDb, maxDb > 30.0f ? 0 : 1) : "0.0", readout, juce::Justification::centred);
}

void drawPill (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text,
               juce::Colour colour, const juce::Font& font)
{
    if (r.isEmpty()) return;
    g.setColour (colour.withAlpha (0.15f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (colour.withAlpha (0.78f));
    g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
    g.setColour (colour);
    g.setFont (font);
    g.drawFittedText (text, r.toNearestInt().reduced (7, 1), juce::Justification::centred, 1);
}

void drawEyebrow (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text)
{
    g.setColour (ui::kMuted);
    g.setFont (ui::uiFont (9.8f, true));
    g.drawText (text.toUpperCase(), r, juce::Justification::centredLeft);
}
}

//==============================================================================
// Hardware-inspired rotary knobs & illuminated switches
void LabLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                       float pos, float start, float end, juce::Slider& slider)
{
    const bool enabled = slider.isEnabled();
    const auto& props = slider.getProperties();
    const juce::Colour accent = propColour (props, "accent", ui::kAccent).withMultipliedAlpha (enabled ? 1.0f : 0.35f);
    const bool bipolar = (bool) props.getWithDefault ("bipolar", false);

    const float pad = 16.0f;
    const float side = (float) juce::jmin (width, height) - pad;
    const float radius = juce::jmax (11.0f, side * 0.5f);
    const float cx = (float) x + (float) width * 0.5f;
    const float cy = (float) y + (float) height * 0.5f + 1.0f;
    const float angle = start + pos * (end - start);

    float zeroPos = 0.5f;
    if (bipolar && slider.getMaximum() > slider.getMinimum())
        zeroPos = (float) slider.valueToProportionOfLength (0.0);
    const float zeroAngle = start + juce::jlimit (0.0f, 1.0f, zeroPos) * (end - start);

    // 1. Silkscreen scale tick dots around the skirt
    const int nTicks = 11;
    const float tickRad = radius + 5.8f;
    for (int i = 0; i < nTicks; ++i)
    {
        const float t = (float) i / (float) (nTicks - 1);
        const float ta = start + t * (end - start);
        const float tx = cx + std::sin (ta) * tickRad;
        const float ty = cy - std::cos (ta) * tickRad;
        const bool isEnd = (i == 0 || i == nTicks - 1);
        const bool activeTick = bipolar ? ((ta >= std::min (zeroAngle, angle) - 0.02f) && (ta <= std::max (zeroAngle, angle) + 0.02f))
                                        : (t <= pos + 0.01f);
        const float dotR = isEnd ? 1.6f : 1.15f;
        g.setColour (activeTick && enabled ? accent.withAlpha (0.85f) : ui::kMuted.withAlpha (isEnd ? 0.65f : 0.38f));
        g.fillEllipse (tx - dotR, ty - dotR, dotR * 2.0f, dotR * 2.0f);
    }

    // Bipolar 0 dB centre detent pip
    if (bipolar)
    {
        const float zx = cx + std::sin (zeroAngle) * (radius + 6.2f);
        const float zy = cy - std::cos (zeroAngle) * (radius + 6.2f);
        g.setColour (ui::kGold.withAlpha (enabled ? 0.95f : 0.4f));
        g.fillEllipse (zx - 2.1f, zy - 2.1f, 4.2f, 4.2f);
    }

    // 2. Recessed outer shadow well & LED value arc
    g.setColour (juce::Colour (0xff0b0d12));
    g.fillEllipse (cx - radius - 2.2f, cy - radius - 2.2f, (radius + 2.2f) * 2.0f, (radius + 2.2f) * 2.0f);

    const float arcR = radius + 0.8f;
    juce::Path track;
    track.addCentredArc (cx, cy, arcR, arcR, 0.0f, start, end, true);
    g.setColour (juce::Colour (0xff262c37));
    g.strokePath (track, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (enabled)
    {
        const float aFrom = bipolar ? zeroAngle : start;
        if (std::abs (angle - aFrom) > 0.015f)
        {
            juce::Path valArc;
            valArc.addCentredArc (cx, cy, arcR, arcR, 0.0f, std::min (aFrom, angle), std::max (aFrom, angle), true);
            g.setColour (accent);
            g.strokePath (valArc, juce::PathStrokeType (2.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // 3. Knurled anodized aluminum outer skirt
    const float skirtR = radius - 2.4f;
    juce::ColourGradient skirtGrad (juce::Colour (0xff3a4250), cx, cy - skirtR,
                                    juce::Colour (0xff1c2028), cx, cy + skirtR, false);
    g.setGradientFill (skirtGrad);
    g.fillEllipse (cx - skirtR, cy - skirtR, skirtR * 2.0f, skirtR * 2.0f);
    g.setColour (juce::Colour (0xff4d5769).withAlpha (enabled ? 0.85f : 0.35f));
    g.drawEllipse (cx - skirtR, cy - skirtR, skirtR * 2.0f, skirtR * 2.0f, 1.0f);

    // 4. Machined inner cap with subtle colour collar
    const float capR = skirtR * 0.74f;
    juce::ColourGradient capGrad (juce::Colour (0xff2b313d), cx - capR * 0.3f, cy - capR,
                                  juce::Colour (0xff171b22), cx + capR * 0.3f, cy + capR, false);
    g.setGradientFill (capGrad);
    g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);
    g.setColour (accent.withAlpha (enabled ? 0.55f : 0.2f));
    g.drawEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 1.15f);

    // 5. High-contrast hardware pointer line
    const float pIn = 3.0f;
    const float pOut = skirtR - 1.5f;
    juce::Path pointer;
    pointer.startNewSubPath (cx + std::sin (angle) * pIn, cy - std::cos (angle) * pIn);
    pointer.lineTo (cx + std::sin (angle) * pOut, cy - std::cos (angle) * pOut);
    g.setColour (enabled ? ui::kCurve : ui::kMuted.withAlpha (0.45f));
    g.strokePath (pointer, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (juce::Colour (0xff12151b));
    g.fillEllipse (cx - 2.4f, cy - 2.4f, 4.8f, 4.8f);
}

void LabLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                           const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool active = b.getToggleState();
    const auto& props = b.getProperties();
    const juce::Colour accent = propColour (props, "ledColour", ui::kAccent);

    juce::Colour topCol = active ? accent.withAlpha (0.25f).interpolatedWith (ui::kRackTop, 0.55f)
                                 : (down ? ui::kLine.brighter (0.3f) : ui::kPanel.brighter (over ? 0.18f : 0.06f));
    juce::Colour botCol = active ? accent.withAlpha (0.14f).interpolatedWith (ui::kRackBot, 0.7f)
                                 : ui::kPanel.darker (0.12f);
    juce::ColourGradient grad (topCol, r.getX(), r.getY(), botCol, r.getX(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 5.5f);

    g.setColour (active ? accent.withAlpha (0.9f) : ui::kLine.brighter (over ? 0.45f : 0.28f));
    g.drawRoundedRectangle (r, 5.5f, active ? 1.35f : 0.9f);

    // Optional left-side jewel LED (monitor strip buttons)
    if ((bool) props.getWithDefault ("hasLed", false))
    {
        const float lx = r.getX() + 9.5f, ly = r.getCentreY();
        if (active)
        {
            g.setColour (accent.withAlpha (0.32f));
            g.fillEllipse (lx - 5.2f, ly - 5.2f, 10.4f, 10.4f);
        }
        g.setColour (active ? accent : juce::Colour (0xff343b47));
        g.fillEllipse (lx - 3.0f, ly - 3.0f, 6.0f, 6.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawEllipse (lx - 3.0f, ly - 3.0f, 6.0f, 6.0f, 0.7f);
    }

    // Optional top corner status LED pip (band bank buttons 1..6 and module routing tabs)
    if (props.contains ("moduleOn"))
    {
        const bool modOn = (bool) props["moduleOn"];
        const float px = r.getRight() - 6.5f, py = r.getY() + 5.5f;
        if (modOn)
        {
            g.setColour (accent.withAlpha (0.35f));
            g.fillEllipse (px - 3.8f, py - 3.8f, 7.6f, 7.6f);
        }
        g.setColour (modOn ? accent : juce::Colour (0xff363d4a));
        g.fillEllipse (px - 2.1f, py - 2.1f, 4.2f, 4.2f);
    }
}

void LabLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool active = b.getToggleState();
    const auto& props = b.getProperties();
    const juce::Colour accent = propColour (props, "ledColour", ui::kAccent);
    const bool hasLed = (bool) props.getWithDefault ("hasLed", false);

    g.setFont (ui::uiFont (10.5f, active || hasLed));
    g.setColour (! b.isEnabled() ? ui::kMuted.withAlpha (0.45f)
                                 : (active ? accent.brighter (0.25f) : ui::kText));
    auto bounds = b.getLocalBounds().reduced (hasLed ? 4 : 5, 2);
    if (hasLed) bounds.removeFromLeft (13);
    g.drawFittedText (b.getButtonText(), bounds, juce::Justification::centred, 1);
}

void LabLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool down,
                                   int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.5f, 0.5f, (float) width - 1.0f, (float) height - 1.0f);
    g.setColour (ui::kWell.brighter (0.06f));
    g.fillRoundedRectangle (r, 5.5f);
    g.setColour (down ? ui::kAccent : ui::kLine.brighter (box.isEnabled() ? 0.35f : 0.1f));
    g.drawRoundedRectangle (r, 5.5f, 1.0f);
    juce::Path arrow;
    const float cx = (float) width - 13.0f, cy = (float) height * 0.5f;
    arrow.startNewSubPath (cx - 3.8f, cy - 1.8f);
    arrow.lineTo (cx, cy + 2.4f);
    arrow.lineTo (cx + 3.8f, cy - 1.8f);
    g.setColour (box.isEnabled() ? ui::kMuted : ui::kMuted.withAlpha (0.35f));
    g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void LabLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b,
                                       bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f, 1.5f);
    const bool on = b.getToggleState();
    const juce::Colour accent = propColour (b.getProperties(), "ledColour", ui::kAccent);

    // Hardware illuminated "IN" push-button bezel
    g.setColour (on ? accent.withAlpha (0.18f) : juce::Colour (0xff151920).brighter (over ? 0.08f : 0.0f));
    g.fillRoundedRectangle (r, 4.5f);
    g.setColour (on ? accent.withAlpha (0.85f) : ui::kLine.brighter (over ? 0.4f : 0.22f));
    g.drawRoundedRectangle (r, 4.5f, on ? 1.2f : 0.9f);

    const float lx = r.getX() + 9.0f, ly = r.getCentreY();
    if (on)
    {
        g.setColour (accent.withAlpha (0.35f));
        g.fillEllipse (lx - 5.0f, ly - 5.0f, 10.0f, 10.0f);
    }
    g.setColour (on ? accent : juce::Colour (0xff373e4c));
    g.fillEllipse (lx - 2.9f, ly - 2.9f, 5.8f, 5.8f);

    g.setColour (on ? accent.brighter (0.25f) : ui::kMuted.brighter (over ? 0.25f : 0.0f));
    g.setFont (ui::uiFont (9.8f, true));
    auto trArea = b.getLocalBounds();
    trArea.removeFromLeft (17);
    g.drawFittedText (b.getButtonText(), trArea.reduced (2, 1), juce::Justification::centred, 1);
}

void LabLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    const bool isSliderReadout = dynamic_cast<juce::Slider*> (label.getParentComponent()) != nullptr;
    if (isSliderReadout && ! label.isBeingEdited())
    {
        auto r = label.getLocalBounds().toFloat().reduced (1.5f, 0.5f);
        g.setColour (ui::kWell);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (ui::kLine.brighter (0.18f));
        g.drawRoundedRectangle (r, 4.0f, 0.9f);
        const float alpha = label.isEnabled() ? 1.0f : 0.42f;
        g.setColour (ui::kText.withMultipliedAlpha (alpha));
        g.setFont (ui::uiFont (10.0f, true));
        g.drawFittedText (label.getText(), label.getLocalBounds().reduced (4, 1), juce::Justification::centred, 1);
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

void SpectrumView::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const int W = getWidth(), H = getHeight();
    const bool isJa = proc.isJapanese();

    // Deep obsidian analyzer glass background
    juce::ColourGradient glass (juce::Colour (0xff0b0e14), 0.0f, kRulerH,
                                juce::Colour (0xff121722), 0.0f, (float) H, false);
    g.setGradientFill (glass);
    g.fillRoundedRectangle (r, 10.0f);

    // Top acoustic band ruler (Pro-Q / Mastering EQ style)
    {
        auto ruler = juce::Rectangle<float> (1.0f, 1.0f, (float) W - 2.0f, kRulerH);
        g.setColour (juce::Colour (0xff161c26));
        g.fillRoundedRectangle (ruler, 9.0f);
        g.setColour (juce::Colour (0xff273040));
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
        g.setFont (uiFont (8.8f, true));
        for (int i = 0; i < 6; ++i)
        {
            const float x0 = xForFreq (zones[i].f0);
            const float x1 = xForFreq (zones[i].f1);
            if (i < 5)
            {
                g.setColour (juce::Colour (0xff273040));
                g.drawVerticalLine ((int) x1, 2.0f, kRulerH);
            }
            g.setColour (kMuted.withAlpha (0.82f));
            g.drawFittedText (juce::String::fromUTF8 (isJa ? zones[i].ja : zones[i].en),
                              juce::Rectangle<int> ((int) x0 + 3, 2, std::max (10, (int) (x1 - x0) - 6), (int) kRulerH - 3),
                              juce::Justification::centred, 1);
        }
    }

    // Sub-logarithmic minor frequency grid + major frequency lines
    for (double f : { 30.0, 40.0, 60.0, 70.0, 80.0, 90.0, 300.0, 400.0, 600.0, 700.0, 800.0, 900.0, 3000.0, 4000.0, 6000.0, 8000.0, 15000.0 })
    {
        g.setColour (juce::Colour (0xff171d27));
        g.drawVerticalLine ((int) xForFreq (f), kRulerH + 1.0f, (float) H - 18.0f);
    }

    g.setFont (uiFont (9.8f));
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = xForFreq (f);
        g.setColour (juce::Colour (0xff222a38));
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
        g.setColour (db == 0.0 ? juce::Colour (0xff3c475c) : juce::Colour (0xff1d2430));
        g.drawHorizontalLine ((int) y, 1.0f, (float) W - 1.0f);
        g.setColour (db == 0.0 ? kText.withAlpha (0.7f) : kMuted.withAlpha (0.75f));
        g.drawText (db == 0.0 ? "0 dB" : ((db > 0 ? "+" : "") + juce::String ((int) db)),
                    W - 42, (int) y - 13, 36, 12, juce::Justification::right);
    }

    // Real-time 3-way spectra (Clean / Dirty / Processed)
    const auto& an = proc.getAnalyzer();
    const int mon = (int) proc.apvts.getRawParameterValue (pid::monitor)->load();
    float peak = -200.0f;
    for (int x = 0; x < W; x += 4) peak = std::max (peak, an.displayDb (cl::kClean, freqForX ((float) x)));
    specRef += 0.15f * (peak - specRef);

    auto specY = [&] (int sig, int x) -> float
    {
        const float db = an.displayDb (sig, freqForX ((float) x)) - specRef;
        return juce::jlimit (kRulerH + 2.0f, (float) H - 18.0f, (float) (kRulerH + (H - kRulerH) * (0.06 - db / kSpecRange)));
    };

    auto drawSpec = [&] (int sig, juce::Colour c, int fillMode, float thickness)
    {
        juce::Path path;
        for (int x = 0; x <= W; x += 2)
        {
            const float y = specY (sig, x);
            if (x == 0) path.startNewSubPath ((float) x, y); else path.lineTo ((float) x, y);
        }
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
        g.setFont (uiFont (10.5f, true));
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
            g.setColour (juce::Colour (0xd8161a22));
            g.fillRoundedRectangle (tagRect, 4.0f);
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
    g.setFont (uiFont (10.5f, true));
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
        g.setColour (on ? kAccent : juce::Colour (0xff232a36));
        g.fillEllipse (pos.x - rad, pos.y - rad, rad * 2.0f, rad * 2.0f);
        g.setColour (sel ? kCurve : (on ? kAccent.brighter (0.4f) : kMuted.withAlpha (0.65f)));
        g.drawEllipse (pos.x - rad, pos.y - rad, rad * 2.0f, rad * 2.0f, sel ? 1.6f : 1.2f);
        g.setColour (on ? juce::Colour (0xff0b1015) : kMuted);
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (pos.x - rad, pos.y - rad, rad * 2.0f, rad * 2.0f), juce::Justification::centred);
    }
    for (int k = 0; k < t.nDyn; ++k)
    {
        const auto& d = p.dyn[(size_t) k];
        const auto pos = nodePos (kDynNode0 + k, p);
        g.setColour (kGold.withAlpha (0.18f));
        g.fillRoundedRectangle (pos.x - 3.0f, pos.y, 6.0f, std::max (0.0f, yForEqDb (-d.rangeDb) - pos.y), 2.0f);
        g.setColour (kAmber);
        g.fillRoundedRectangle (pos.x - 3.0f, pos.y, 6.0f, std::max (0.0f, yForEqDb (-gr[k]) - pos.y), 2.0f);

        juce::Path dia;
        const bool sel = (editor.selectedDyn() == k || hoverNode == kDynNode0 + k || dragNode == kDynNode0 + k);
        const float s2 = sel ? 11.5f : 10.0f;
        dia.addQuadrilateral (pos.x, pos.y - s2, pos.x + s2, pos.y, pos.x, pos.y + s2, pos.x - s2, pos.y);
        g.setColour (d.on ? kGold : juce::Colour (0xff2c3340));
        g.fillPath (dia);
        if (sel) { g.setColour (kCurve); g.strokePath (dia, juce::PathStrokeType (1.4f)); }
        g.setColour (d.on ? juce::Colour (0xff101318) : kMuted);
        g.setFont (uiFont (9.8f, true));
        g.drawText ("D" + juce::String (k + 1), juce::Rectangle<float> (pos.x - 11, pos.y - 7, 22, 14), juce::Justification::centred);
    }
    for (int node : { (int) kHpfNode, (int) kLpfNode })
    {
        if (node == kHpfNode ? ! t.hpf : ! t.lpf) continue;
        const bool on = node == kHpfNode ? p.hpfOn : p.lpfOn;
        const auto pos = nodePos (node, p);
        const float s = (hoverNode == node || dragNode == node) ? 9.5f : 8.5f;
        auto box = juce::Rectangle<float> (pos.x - s, pos.y - s, s * 2.0f, s * 2.0f);
        g.setColour (on ? kCurve : juce::Colour (0xff2b3240));
        g.fillRoundedRectangle (box, 3.0f);
        g.setColour (on ? kAccent : kMuted.withAlpha (0.6f));
        g.drawRoundedRectangle (box, 3.0f, 1.1f);
        g.setColour (on ? juce::Colour (0xff0d1117) : kMuted);
        g.setFont (uiFont (10.0f, true));
        g.drawText (node == kHpfNode ? "H" : "L", box, juce::Justification::centred);
    }

    // Outer glass frame
    g.setColour (kLine.brighter (0.28f));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.1f);

    if (editor.needsMethodChoice())
    {
        g.setColour (juce::Colours::black.withAlpha (0.60f));
        g.fillRoundedRectangle (r, 10.0f);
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
            g.setColour (juce::Colour (0xe611161f));
            g.fillRoundedRectangle (pr, 5.5f);
            g.setColour (pillAccent.withAlpha (0.8f));
            g.drawRoundedRectangle (pr, 5.5f, 1.0f);
            g.setColour (kText);
            g.setFont (uiFont (9.8f, true));
            g.drawFittedText (info, pr.toNearestInt().reduced (7, 1), juce::Justification::centred, 1);
        }
    }

    // Compact signal legend (top-right below acoustic band ruler) + subtle gesture hint (bottom-right)
    g.setFont (uiFont (9.8f, true));
    int lx = W - 328;
    const int ly = (int) kRulerH + 7;
    for (auto [c, txt] : { std::pair<juce::Colour, juce::String> { kClean, "Clean" },
                           { kDirty, "Dirty" }, { kAccent, "Processed" }, { kCurve, "EQ" } })
    {
        g.setColour (c);
        g.fillRoundedRectangle ((float) lx, (float) ly + 5.0f, 11.0f, 3.0f, 1.5f);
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
        g.setFont (uiFont (9.5f));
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
    sourceBox.addItemList ({ "Input", "Demo", "Sample" }, 1); addAndMakeVisible (sourceBox);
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
    playBtn.getProperties().set ("ledColour", (juce::int64) kAccent.getARGB());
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
    hintBtn.onClick = [this] { hintLevel = (hintLevel + 1) % 3; refreshTexts(); };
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
    resoUseBtn.setWantsKeyboardFocus (false);
    resoUseBtn.onClick = [this] { proc.setUseSuppressor (resoUseBtn.getToggleState()); };
    addChildComponent (resoUseBtn);

    auto setupKnob = [this] (juce::Slider& s, juce::Colour accentCol, bool bipolar = false, int tbW = 74)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, tbW, 18);
        s.getProperties().set ("accent", (juce::int64) accentCol.getARGB());
        s.getProperties().set ("bipolar", bipolar);
        addChildComponent (s);
    };
    setupKnob (hpfFreq, juce::Colour (0xffc6d4e8), false, 70);
    setupKnob (lpfFreq, juce::Colour (0xffc6d4e8), false, 70);
    setupKnob (bFreq,   kAccent,                   false, 78);
    setupKnob (bGain,   juce::Colour (0xff6cc4ff), true,  78);
    setupKnob (bQ,      kGold,                     false, 78);
    setupKnob (outGain, juce::Colour (0xffd8e0ec), true,  68);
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
        setupKnob (dynKnobs[(size_t) i], col, false, 64);
    }
    for (auto& l : dynLabels)
    {
        l.setColour (juce::Label::textColourId, kMuted); l.setFont (uiFont (10.0f, true));
        l.setJustificationType (juce::Justification::centred);
        addChildComponent (l);
    }
    for (int g = 0; g < 5; ++g)
    {
        tabBtns[(size_t) g].setWantsKeyboardFocus (false);
        tabBtns[(size_t) g].onClick = [this, g] { toolTab = g; resized(); repaint(); };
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
            setupKnob (gateKnobs[(size_t) i], i < 3 ? kAmber : juce::Colour (0xffc6d4e8), false, 66);
            gateAtts[(size_t) i] = std::make_unique<SA> (proc.apvts, ids[i], gateKnobs[(size_t) i]);
            auto& l = gateLabels[(size_t) i];
            l.setColour (juce::Label::textColourId, kMuted); l.setFont (uiFont (10.0f, true));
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
            setupKnob (resoKnobs[(size_t) i], col, false, 64);
            resoAtts[(size_t) i] = std::make_unique<SA> (proc.apvts, ids[i], resoKnobs[(size_t) i]);
            auto& l = resoLabels[(size_t) i];
            l.setColour (juce::Label::textColourId, kMuted); l.setFont (uiFont (10.0f, true));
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
        l->setFont (uiFont (10.2f, true));
        l->setJustificationType (juce::Justification::centred);
        addChildComponent (*l);
    }
    lOut.setVisible (true);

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
    modeMyBtn.setButtonText (u8 (jpk::lab::modeName (jpk::lab::Mode::MyMix, ja())));
    modeLessonBtn.setButtonText (u8 (jpk::lab::modeName (jpk::lab::Mode::Lessons, ja())));
    modeMyBtn.setToggleState (proc.isMyMix(), juce::dontSendNotification);
    modeLessonBtn.setToggleState (! proc.isMyMix(), juce::dontSendNotification);
    modeMyBtn.setTooltip (tr ("自分の曲：DAW の入力にそのままかかります。判定・点数はありません", "My Mix: runs on the DAW input as a real processor. No judging, no score"));
    modeLessonBtn.setTooltip (tr ("練習：ミッションと判定。自分の曲の設定は退避され、戻ると復元されます", "Lessons: missions and judging. Your settings are kept and restored when you return"));
    compareBtn.setButtonText (tr ("押して処理前を聴く", "Hold: hear input"));
    compareBtn.setTooltip (tr ("押している間だけ処理前の音を出します（音量は処理後にそろえます）", "While held you hear the input (level matched to the processed sound)"));
    resoUseBtn.setButtonText (tr ("サプレッサーを使う（レイテンシー 2048 サンプル）", "Use suppressor (latency 2048 samples)"));
    resoUseBtn.setToggleState (proc.useSuppressor(), juce::dontSendNotification);
    roleBox.clear (juce::dontSendNotification);
    for (int i = 0; i < jpk::lab::kNumRoles; ++i) roleBox.addItem (u8 (jpk::lab::roleName (i, ja())), i + 1);
    roleBox.setSelectedId (proc.getRole() + 1, juce::dontSendNotification);
    roleBox.setTooltip (tr ("このトラックの役割。ローカットの目安に使います", "Role of this track, used for the low-cut guide"));
    guide = proc.guideItems();
    prevBtn.setButtonText (tr ("◀ 戻る", "◀ Prev"));
    retryBtn.setButtonText (tr ("やり直し", "Retry"));
    levelBox.clear (juce::dontSendNotification);
    for (int l = 0; l < 3; ++l) levelBox.addItem (u8 (cl::levelName (l, ja())), l + 1);
    levelBox.setSelectedItemIndex (proc.getLevel(), juce::dontSendNotification);
    hintBtn.setButtonText (hintLevel == 0 ? tr ("ヒントを見る（1/2）", "Show hint (1/2)")
                                          : hintLevel == 1 ? tr ("もっとヒント（2/2）", "More hint (2/2)") : tr ("ヒントを閉じる", "Hide hints"));
    nextBtn.setButtonText (tr ("次へ ▶", "Next ▶"));
    prevBtn.setEnabled (proc.getMissionIndex() > 0);
    nextBtn.setEnabled (proc.getMissionIndex() + 1 < (int) cl::missions().size());
    revealBtn.setButtonText (tr ("答え合わせ", "Reveal"));
    langBtn.setButtonText (ja() ? "EN" : "JA");
    saveSlotBtn.setButtonText (tr ("この案を保存", "Save this answer"));
    liveBtn.setButtonText (tr ("点数を常に表示", "Always show score"));
    liveBtn.setToggleState (proc.isLiveScore(), juce::dontSendNotification);
    judgeBtn.setButtonText (tr ("判定する", "Judge"));
    judgeBtn.setVisible (! proc.isLiveScore() && ! proc.isMyMix());
    hpfOn.setButtonText ("IN");
    lpfOn.setButtonText ("IN");
    bandOn.setButtonText ("IN");
    dynOn.setButtonText ("IN");
    lFreq.setText (tr ("FREQ 周波数", "FREQUENCY"), juce::dontSendNotification);
    lGain.setText (tr ("GAIN 量", "GAIN"), juce::dontSendNotification);
    lQ.setText (tr ("Q 幅", "Q / WIDTH"), juce::dontSendNotification);
    lOut.setText ("TRIM", juce::dontSendNotification);
    lHpfF.setText (tr ("LOW CUT", "LOW CUT"), juce::dontSendNotification);
    lLpfF.setText (tr ("HIGH CUT", "HIGH CUT"), juce::dontSendNotification);
    {
        static const char* dj[7] { "周波数", "Q", "しきい値", "レンジ", "レシオ", "アタック", "リリース" };
        static const char* de[7] { "Freq", "Q", "Threshold", "Range", "Ratio", "Attack", "Release" };
        for (int i = 0; i < 7; ++i) dynLabels[(size_t) i].setText (tr (dj[i], de[i]), juce::dontSendNotification);
        static const char* gj[6] { "しきい値", "レンジ", "レシオ", "アタック", "ホールド", "リリース" };
        static const char* ge[6] { "Threshold", "Range", "Ratio", "Attack", "Hold", "Release" };
        for (int i = 0; i < 6; ++i) gateLabels[(size_t) i].setText (tr (gj[i], ge[i]), juce::dontSendNotification);
        gateOn.setButtonText ("IN");
        static const char* rj[7] { "Depth", "選択性", "最大GR", "Lo", "Hi", "アタック", "リリース" };
        static const char* re[7] { "Depth", "Selectivity", "Max GR", "Lo", "Hi", "Attack", "Release" };
        for (int i = 0; i < 7; ++i) resoLabels[(size_t) i].setText (tr (rj[i], re[i]), juce::dontSendNotification);
        resoOn.setButtonText ("IN");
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
        if (resoUseBtn.getToggleState() != proc.useSuppressor()) resoUseBtn.setToggleState (proc.useSuppressor(), juce::dontSendNotification);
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
    playBtn.setVisible (src != 0 && ! mmNow);
    playBtn.setToggleState (proc.isPlaying(), juce::dontSendNotification);
    playBtn.setButtonText (proc.isPlaying() ? juce::String::fromUTF8 ("■") : juce::String::fromUTF8 ("▶"));
    playBtn.setTooltip (tr ("素材の再生／停止", "Play / stop the material"));
    calibBtn.setVisible (src == 0 && ! mmNow);
    {
        const float trim = proc.apvts.getRawParameterValue (pid::inTrim)->load();
        calibBtn.setButtonText (proc.isCalibrating() ? tr ("測定中…（再生して）", "Measuring… (play)")
                                                     : tr ("入力を −18dB に ", "Input to −18 dB ") + "(" + (trim >= 0 ? "+" : "") + juce::String (trim, 1) + "dB)");
    }
    if (src == 2 && (++sampleListTick % 60) == 1) refreshSampleList();
    const bool match = proc.apvts.getRawParameterValue (pid::matchLvl)->load() > 0.5f;
    matchBtn.setToggleState (match, juce::dontSendNotification);
    {
        const float gdb = proc.levelMatchGainDb();
        matchBtn.setButtonText (tr ("音量そろえ", "Level match") + (match ? " " + juce::String (gdb >= 0 ? "+" : "") + juce::String (gdb, 1) + "dB" : juce::String()));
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
    const bool mm = proc.isMyMix();
    for (auto* c : std::initializer_list<juce::Component*> { &prevBtn, &nextBtn, &retryBtn, &levelBox, &missionBox, &hintBtn, &revealBtn, &liveBtn, &sourceBox, &matchBtn, &monBtns[0], &monBtns[1] })
        c->setVisible (! mm);
    judgeBtn.setVisible (! mm && ! proc.isLiveScore());
    compareBtn.setVisible (mm); roleBox.setVisible (mm); resoUseBtn.setVisible (mm && cl::kDynamicEdition);
    auto r = getLocalBounds().reduced (10);
    headerArea = r.removeFromTop (46);
    {
        auto h = headerArea.reduced (10, 3);
        h.removeFromLeft (28 + 6 + kBrandW + 4); // fixed brand lockup (mark + title / byline + version)
        modeMyBtn.setBounds (h.removeFromLeft (70).reduced (2, 4)); modeLessonBtn.setBounds (h.removeFromLeft (70).reduced (2, 4)); h.removeFromLeft (8);   // My Mix | Lessons
        prevBtn.setBounds (h.removeFromLeft (78).reduced (2, 4));
        langBtn.setBounds (h.removeFromRight (44).reduced (2, 4));
        zoom.setBounds (h.removeFromRight (64).reduced (2, 4));
        h.removeFromRight (8);
        if (mm) compareBtn.setBounds (h.removeFromRight (170).reduced (2, 4));
        else
        {
            nextBtn.setBounds (h.removeFromRight (80).reduced (2, 4));
            retryBtn.setBounds (h.removeFromRight (84).reduced (2, 4));
            levelBox.setBounds (h.removeFromRight (96).reduced (2, 4));
        }
        missionBox.setBounds (h.reduced (2, 4));
    }

    r.removeFromTop (8);

    // Left Column (340 px): Mission Brief (full height, like Pan & Width Lab's mission card)
    cardArea = r.removeFromLeft (340);
    hintBtn.setBounds (cardArea.getX() + 14, cardArea.getBottom() - 38, cardArea.getWidth() - 28, 28);
    roleBox.setBounds (cardArea.getX() + 14, cardArea.getY() + 12 + 16 + 26 + 70 + 16, cardArea.getWidth() - 28, 28);

    r.removeFromLeft (10);

    // Right Console Workspace (1030 px): Source/Monitor Strip + Wide Modern Analyzer (+ optional Meter Dock) + Hardware EQ Rack
    monitorBarArea = r.removeFromTop (38);
    {
        auto mb = monitorBarArea.reduced (10, 5);
        mb.removeFromLeft (52); // "SOURCE" silkscreen label
        if (mm) resoUseBtn.setBounds (mb.removeFromLeft (330).reduced (1));
        sourceBox.setBounds (mb.removeFromLeft (84).reduced (1));
        mb.removeFromLeft (4);
        const int src = mm ? 0 : (int) proc.apvts.getRawParameterValue (pid::source)->load();
        if (src != 0)
        {
            playBtn.setBounds (mb.removeFromLeft (30).reduced (1));
            mb.removeFromLeft (4);
        }
        auto matArea = mb.removeFromLeft (src == 0 ? 208 : 174).reduced (1);
        demoBox.setBounds (matArea);
        sampleBox.setBounds (matArea);
        calibBtn.setBounds (matArea);

        matchBtn.setBounds (mb.removeFromRight (146).reduced (1));
        mb.removeFromRight (8);

        // 4 illuminated hardware monitor buttons
        const int monTotalW = 340;
        auto monGroup = mb.removeFromRight (std::min (monTotalW, mb.getWidth()));
        const int mw = monGroup.getWidth() / 4;
        if (mm)
        {
            auto g2 = monGroup.removeFromRight (std::min (190, monGroup.getWidth()));
            monBtns[2].setBounds (g2.removeFromLeft (g2.getWidth() / 2).reduced (2, 1));
            monBtns[3].setBounds (g2.reduced (2, 1));
        }
        else
        {
            for (int i = 0; i < 3; ++i)
                monBtns[(size_t) i].setBounds (monGroup.removeFromLeft (mw).reduced (2, 1));
            monBtns[3].setBounds (monGroup.reduced (2, 1));
        }
    }

    r.removeFromTop (8);
    toolsArea = r.removeFromBottom (218);
    r.removeFromBottom (8);

    // Result window on the right of the analyzer: same width, fonts and Judge button place as Pan & Width Lab
    resultArea = r.removeFromRight (330);
    r.removeFromRight (10);
    {
        auto rr = resultArea.reduced (14, 10);
        auto head = rr.removeFromTop (24);
        liveBtn.setBounds (head.removeFromRight (150));
        auto row = rr.removeFromTop (40).reduced (0, 4);   // [判定する] [答え合わせ] side by side
        judgeBtn.setBounds (row.removeFromLeft ((row.getWidth() - 8) / 2));
        row.removeFromLeft (8);
        revealBtn.setBounds (row);
    }

    spectrum.setBounds (r);

    // Method question overlay / answer slot tabs on the spectrum surface
    const auto& m = proc.mission();
    const bool ask = needsMethodChoice();
    const bool multi = cl::isMulti (m.method);
    for (auto& b : methodBtns) { b.setVisible (ask || multi); b.setClickingTogglesState (false); }
    saveSlotBtn.setVisible (multi);
    methodPanel.setVisible (ask);
    if (ask)
    {
        methodArea = spectrum.getBounds().withSizeKeepingCentre (std::min (560, spectrum.getWidth() - 32), 236);
        methodPanel.setBounds (methodArea);
        methodPanel.title = tr ("STEP 1　方法を選ぶ", "STEP 1   Choose the method");
        methodPanel.body = tr (m.hintJa, m.hintEn);
        methodPanel.repaint();
        auto a = methodArea.reduced (20, 12);
        a.removeFromTop (72);
        for (auto& b : methodBtns) b.setBounds (a.removeFromTop (44).reduced (0, 3));
    }
    else if (multi)
    {
        methodArea = spectrum.getBounds().withTrimmedTop ((int) kRulerH + 6).reduced (10, 0).removeFromTop (32).removeFromLeft (480);
        auto a = methodArea;
        for (int i = 0; i < 3; ++i)
        {
            methodBtns[(size_t) i].setBounds (a.removeFromLeft (116).reduced (2, 1));
            methodBtns[(size_t) i].setToggleState (proc.getMethodChoice() == i, juce::dontSendNotification);
        }
        a.removeFromLeft (6);
        saveSlotBtn.setBounds (a.reduced (2, 1));
    }
    else methodArea = {};

    layoutTools (toolsArea);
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

    auto a = area.reduced (12, 10);

    // Rightmost Master Output & LED Level Meter module (always present on the hardware strip)
    outArea = a.removeFromRight (142);
    a.removeFromRight (8);
    {
        auto oc = outArea.reduced (8, 6);
        oc.removeFromTop (24); // module header strip
        outMeterArea = oc.removeFromRight (38);
        oc.removeFromRight (4);
        lOut.setBounds (oc.removeFromTop (16));
        outGain.setBounds (oc.removeFromTop (std::min (128, oc.getHeight())));
    }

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
        static const char* tj[5] { "FILTERS フィルター", "BELL EQ ベル", "DYNAMIC ダイナミック", "GATE ゲート", "SUPPRESSOR 共鳴抑制" };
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
        lf.setBounds (c.removeFromTop (15));
        lf.setVisible (true);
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
        auto labels = c.removeFromTop (16);
        lFreq.setBounds (labels.removeFromLeft (w));
        lGain.setBounds (labels.removeFromLeft (w));
        lQ.setBounds (labels);
        lFreq.setVisible (true); lGain.setVisible (true); lQ.setVisible (true);
        lQ.setText (showQ ? tr ("Q 幅", "Q / WIDTH") : tr ("Q（固定）", "Q (FIXED)"), juce::dontSendNotification);
        const int kh = std::min (134, c.getHeight());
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
        auto labels = c.removeFromTop (16);
        const int kh = std::min (132, c.getHeight());
        for (int i = 0; i < 6; ++i)
        {
            gateLabels[(size_t) i].setBounds (labels.removeFromLeft (w)); gateLabels[(size_t) i].setVisible (true);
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
        auto labels = c.removeFromTop (16);
        const int kh = std::min (132, c.getHeight());
        for (int i = 0; i < 7; ++i)
        {
            resoLabels[(size_t) i].setBounds (labels.removeFromLeft (w)); resoLabels[(size_t) i].setVisible (true);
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
        auto labels = c.removeFromTop (16);
        const int kh = std::min (132, c.getHeight());
        for (int i = 0; i < n; ++i)
        {
            if (shelf && i == 1) continue; // no Q for the shelf
            dynLabels[(size_t) i].setBounds (labels.removeFromLeft (w)); dynLabels[(size_t) i].setVisible (true);
            dynKnobs[(size_t) i].setBounds (c.removeFromLeft (w).withHeight (kh)); dynKnobs[(size_t) i].setVisible (true);
        }
    }
}

//==============================================================================
void CleanupView::paint (juce::Graphics& g)
{
    juce::ColourGradient bg (juce::Colour (0xff171b22), 0.0f, 0.0f, kBg, 0.0f, (float) getHeight(), false);
    g.setGradientFill (bg);
    g.fillAll();

    // Header bar
    drawPanelSurface (g, headerArea.toFloat(), kPanel, kAccent);
    auto h = headerArea.reduced (10, 3);
    auto mark = h.removeFromLeft (28).reduced (2, 6).toFloat();
    g.setColour (kAccent.withAlpha (0.16f));
    g.fillRoundedRectangle (mark, 5.0f);
    g.setColour (kAccent.withAlpha (0.75f));
    g.drawRoundedRectangle (mark, 5.0f, 1.0f);
    g.setColour (kAccent);
    for (int i = 0; i < 3; ++i)
    {
        const float lx = mark.getX() + 6.5f + (float) i * 5.2f;
        const float hh = (i == 1 ? 13.0f : 7.5f);
        g.drawLine (lx, mark.getCentreY() - hh * 0.5f, lx, mark.getCentreY() + hh * 0.5f, 2.0f);
    }
    h.removeFromLeft (6);
    auto brand = h.removeFromLeft (kBrandW);
    g.setColour (kText);
    g.setFont (uiFont (14.0f, true));
    g.drawFittedText (cl::kDynamicEdition ? "Mix Study Note 025 Dynamic Cleanup" : "Mix Study Note 020 Cleanup",
                      brand.removeFromTop (21), juce::Justification::centredLeft, 1, 0.85f);
    g.setColour (kMuted);
    g.setFont (uiFont (9.5f));
    g.drawText (juce::String ("by Johan Plus Kei   /   v") + JucePlugin_VersionString, brand, juce::Justification::centredLeft);

    paintMonitorBar (g, monitorBarArea);
    if (proc.isMyMix()) paintMyMixCard (g, cardArea); else paintMissionCard (g, cardArea);
    paintToolHeaders (g);
    if (proc.isMyMix()) paintGuide (g, resultArea); else paintResultPanel (g, resultArea);
}

void CleanupView::paintMonitorBar (juce::Graphics& g, juce::Rectangle<int> area)
{
    drawPanelSurface (g, area.toFloat(), juce::Colour (0xff191d25), kAccent, false);
    auto mb = area.reduced (10, 4);
    g.setColour (kMuted);
    g.setFont (uiFont (9.5f, true));
    g.drawText (proc.isMyMix() ? "INPUT" : "SOURCE", mb.removeFromLeft (56), juce::Justification::centredLeft);

    // Subtle divider & MONITOR label before the 4 illuminated switches
    const int monLeft = monBtns[0].getX() - 66;
    if (monLeft > demoBox.getRight() + 8)
    {
        g.setColour (kLine.brighter (0.2f));
        g.drawVerticalLine (monLeft - 12, (float) area.getY() + 7.0f, (float) area.getBottom() - 7.0f);
        g.setColour (kMuted);
        g.drawText ("MONITOR", monLeft, area.getY(), 64, area.getHeight(), juce::Justification::centredLeft);
    }
}

void CleanupView::paintMyMixCard (juce::Graphics& g, juce::Rectangle<int> area)
{
    drawPanelSurface (g, area.toFloat(), kPanel, kAccent);
    const bool j = ja();
    auto r = area.reduced (14, 12);
    drawEyebrow (g, r.removeFromTop (16), "MY MIX");
    auto titleRow = r.removeFromTop (26);
    drawPill (g, titleRow.removeFromLeft (56).reduced (0, 2).toFloat(), cl::kDynamicEdition ? "MSN025" : "MSN020", kAccent, uiFont (10.5f, true));
    g.setColour (kText); g.setFont (uiFont (14.0f, true));
    g.drawText (tr ("自分の曲のクリーンアップ", "Cleanup of your track"),
                titleRow.withTrimmedLeft (6), juce::Justification::centredLeft);
    g.setColour (kText.withAlpha (0.88f)); g.setFont (uiFont (10.5f));
    g.drawFittedText (tr ("DAW の入力にそのままかかります。点数や判定はありません。スペクトラムを見ながら削り、ランプで削りすぎを確認します。",
                          "Runs on the DAW input as a real processor. No score, no judging. Cut while watching the spectrum, and check the lamps for over-cutting."),
                      r.removeFromTop (70), juce::Justification::topLeft, 5);
    drawEyebrow (g, r.removeFromTop (16), "TRACK ROLE");
    r.removeFromTop (28 + 8);   // roleBox
    drawEyebrow (g, r.removeFromTop (16), "CHECKPOINTS");
    for (const auto& it : guide)
    {
        auto row = r.removeFromTop (30);
        auto dot = row.removeFromLeft (22).withSizeKeepingCentre (12, 12).toFloat();
        g.setColour (jpk::lab::lampColour (it.lamp)); g.fillEllipse (dot);
        g.setColour (kText); g.setFont (uiFont (10.5f));
        auto vr = row.removeFromRight (120);
        g.drawText (it.name.get (j), row, juce::Justification::centredLeft);
        g.setColour (kMuted); g.drawText (it.value.isEmpty() ? u8 ("—") : it.value, vr, juce::Justification::centredRight);
    }
    g.setColour (kMuted); g.setFont (uiFont (9.5f));
    g.drawFittedText (tr ("入力は DAW のトラックに固定です。上の［押して処理前を聴く］で処理前と比べられます（音量は処理後にそろえます）。Delta は削った音だけを聴けます。",
                          "The input is the DAW track. Hold \"Hold: hear input\" to compare with the unprocessed sound (level matched). Delta lets you hear only what you removed."),
                      juce::Rectangle<int> (area.getX() + 14, area.getBottom() - 100, area.getWidth() - 28, 90), juce::Justification::topLeft, 6);
}

void CleanupView::paintGuide (juce::Graphics& g, juce::Rectangle<int> area)
{
    drawPanelSurface (g, area.toFloat(), kPanel, kGold);
    auto r = area.reduced (14, 10);
    g.setColour (kGold); g.setFont (uiFont (12.0f, true));
    g.drawText (tr ("ガイド", "GUIDE"), r.removeFromTop (24), juce::Justification::centredLeft);
    g.setColour (kMuted); g.setFont (uiFont (9.5f));
    g.drawFittedText (tr ("目安です。点数ではありません。", "A rule of thumb, not a score."), r.removeFromTop (18), juce::Justification::topLeft, 1);
    r.removeFromTop (6);
    bool any = false;
    const bool haveSignal = proc.getAnalyzer().gatedTime() >= 2.0;
    for (const auto& it : guide)
    {
        if (it.lamp != jpk::lab::Lamp::Yellow && it.lamp != jpk::lab::Lamp::Red) continue;
        any = true;
        auto row = r.removeFromTop (58);
        auto dot = row.removeFromLeft (22).removeFromTop (22).withSizeKeepingCentre (12, 12).toFloat();
        g.setColour (jpk::lab::lampColour (it.lamp)); g.fillEllipse (dot);
        g.setColour (kText); g.setFont (uiFont (10.5f, true));
        g.drawText (it.name.get (ja()) + "  " + it.value, row.removeFromTop (20), juce::Justification::centredLeft);
        g.setColour (kText.withAlpha (0.88f)); g.setFont (uiFont (10.0f));
        g.drawFittedText (it.reason.get (ja()), row, juce::Justification::topLeft, 2);
    }
    if (! any)
    {
        g.setColour (haveSignal ? kPass : kMuted); g.setFont (uiFont (11.0f));
        g.drawFittedText (haveSignal ? tr ("気になる点はありません。", "Nothing stands out.") : tr ("再生すると表示されます（約3秒で安定）。", "Play to see the guide (settles in ~3 s)."), r, juce::Justification::topLeft, 3);
    }
}

void CleanupView::paintMissionCard (juce::Graphics& g, juce::Rectangle<int> area)
{
    drawPanelSurface (g, area.toFloat(), kPanel, kGold);
    const auto& m = proc.mission();
    const auto& res = proc.getResult();

    auto r = area.reduced (14, 10);

    // Top row: Eyebrow + Course Progress readout
    const int total = (int) cl::missions().size();
    int passed = 0;
    for (int i = 0; i < total; ++i) if (proc.isPassed (i)) ++passed;
    {
        auto topMeta = r.removeFromTop (16);
        auto progTxt = topMeta.removeFromRight (98);
        drawEyebrow (g, topMeta, "MISSION BRIEF");
        g.setColour (kPass);
        g.setFont (uiFont (9.5f, true));
        g.drawText (juce::String (passed) + " / " + juce::String (total) + tr (" 合格", " passed"), progTxt, juce::Justification::centredRight);
    }
    // Thin course progress bar right below the eyebrow
    {
        auto bar = r.removeFromTop (6).withTrimmedTop (2).toFloat();
        g.setColour (kLine);
        g.fillRoundedRectangle (bar, 2.0f);
        if (total > 0 && passed > 0)
        {
            g.setColour (kPass);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) passed / (float) total), 2.0f);
        }
    }
    r.removeFromTop (6);

    auto titleRow = r.removeFromTop (24);
    drawPill (g, titleRow.removeFromLeft (48).reduced (0, 1).toFloat(), u8 (m.code), kGold, uiFont (10.5f, true));
    titleRow.removeFromLeft (6);
    if (res.valid)
    {
        auto status = titleRow.removeFromRight (74);
        drawPill (g, status.reduced (1, 2).toFloat(), res.pass ? tr ("合格 ✓", "PASS ✓") : tr ("進行中", "ACTIVE"),
                  res.pass ? kPass : kAccent, uiFont (9.5f, true));
    }

    g.setColour (kText);
    g.setFont (uiFont (14.2f, true));
    g.drawFittedText (tr (m.titleJa, m.titleEn), r.removeFromTop (38), juce::Justification::topLeft, 2);

    r.removeFromBottom (34); // reserved for hintBtn at bottom of cardArea
    const bool hasHint = hintLevel > 0;

    drawEyebrow (g, r.removeFromTop (15), tr ("OBJECTIVE / 目標", "OBJECTIVE"));
    auto goal = r.removeFromTop (hasHint ? 48 : 58).reduced (0, 2);
    g.setColour (kAccent.withAlpha (0.10f));
    g.fillRoundedRectangle (goal.toFloat(), 6.0f);
    g.setColour (kAccent);
    g.fillRoundedRectangle (juce::Rectangle<float> ((float) goal.getX(), (float) goal.getY() + 4.0f, 3.0f, (float) goal.getHeight() - 8.0f), 1.5f);
    g.setColour (kText);
    g.setFont (uiFont (11.0f, true));
    g.drawFittedText (tr (m.goalJa, m.goalEn), goal.reduced (9, 4), juce::Justification::topLeft, 3);

    drawEyebrow (g, r.removeFromTop (15), tr ("PASS CRITERIA / 基準", "PASS CRITERIA"));
    auto criteria = r.removeFromTop (hasHint ? 40 : 48).reduced (0, 2);
    g.setColour (kGold.withAlpha (0.10f));
    g.fillRoundedRectangle (criteria.toFloat(), 6.0f);
    g.setColour (kGold);
    g.setFont (uiFont (10.8f, true));
    g.drawFittedText (criteriaText(), criteria.reduced (9, 4), juce::Justification::topLeft, 3);

    drawEyebrow (g, r.removeFromTop (15), tr ("HOW TO / やり方", "FIRST MOVE"));
    auto how = r.removeFromTop (hasHint ? 56 : r.getHeight()).reduced (0, 1);
    g.setColour (kText.withAlpha (0.90f));
    g.setFont (uiFont (10.6f));
    g.drawFittedText (tr (m.hintJa, m.hintEn), how, juce::Justification::topLeft, hasHint ? 3 : 5);

    if (hasHint && r.getHeight() > 20)
    {
        auto hint = r.reduced (0, 2);
        juce::String h = tr ("ヒント① ", "HINT 1: ") + cl::hintWhere (m, proc.getChallenge(), ja());
        if (hintLevel > 1) h << "\n" << tr ("ヒント② ", "HINT 2: ") << cl::hintValues (m, proc.getChallenge(), ja());
        g.setColour (juce::Colour (0xff9fd8ff).withAlpha (0.11f));
        g.fillRoundedRectangle (hint.toFloat(), 5.0f);
        g.setColour (juce::Colour (0xff9fd8ff).withAlpha (0.55f));
        g.drawRoundedRectangle (hint.toFloat(), 5.0f, 0.8f);
        g.setColour (juce::Colour (0xffb8e3ff));
        g.setFont (uiFont (10.2f));
        g.drawFittedText (h, hint.reduced (8, 3), juce::Justification::topLeft, 3);
    }
}

juce::String CleanupView::criteriaText() const { return cltext::criteriaText (proc); }
juce::String CleanupView::coachText() const { return cltext::coachText (proc); }

void CleanupView::paintOutputMeter (juce::Graphics& g, juce::Rectangle<int> area)
{
    if (area.isEmpty()) return;
    auto a = area;
    g.setColour (kMuted);
    g.setFont (uiFont (9.2f, true));
    g.drawText ("LEVEL", a.removeFromTop (15), juce::Justification::centred);

    auto readout = a.removeFromBottom (16);
    auto well = a.reduced (4, 2).toFloat();
    g.setColour (kWell);
    g.fillRoundedRectangle (well, 3.5f);
    g.setColour (kLine.brighter (0.2f));
    g.drawRoundedRectangle (well, 3.5f, 0.9f);

    const int nSeg = 18;
    const float pad = 2.5f;
    const float innerH = well.getHeight() - pad * 2.0f;
    const float segStep = innerH / (float) nSeg;
    auto dbToNorm = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f); };
    const float rmsN  = dbToNorm (outRmsDb);
    const float holdN = dbToNorm (outHoldDb);

    // Grows bottom-to-top like classic SSL / API channel output LEDs (-48 .. 0 dBFS)
    for (int i = 0; i < nSeg; ++i)
    {
        const float segNorm = ((float) i + 0.5f) / (float) nSeg;
        const bool lit = outPeakDb > -90.0f && (rmsN >= segNorm || std::abs (holdN - segNorm) < (0.65f / nSeg));
        const float sy = well.getBottom() - pad - (float) (i + 1) * segStep;
        juce::Rectangle<float> seg (well.getX() + 3.0f, sy, well.getWidth() - 6.0f, std::max (2.0f, segStep - 1.5f));
        const juce::Colour col = (i >= nSeg - 2) ? kDirty : ((i >= nSeg - 5) ? kGold : kPass);
        g.setColour (lit ? col : juce::Colour (0xff20252e));
        g.fillRoundedRectangle (seg, 1.2f);
    }

    g.setColour (outHoldDb > -0.5f ? kDirty : kMuted.brighter (0.15f));
    g.setFont (uiFont (9.0f, true));
    g.drawText (outHoldDb <= -90.0f ? "-inf" : juce::String (outHoldDb, 1), readout, juce::Justification::centred);
}

void CleanupView::paintToolHeaders (juce::Graphics& g)
{
    drawHardwareChassis (g, toolsArea.toFloat());

    const auto t = proc.getTools();
    drawHardwareModuleBay (g, hpfArea, tr ("HPF ローカット", "HIGH-PASS") + (t.lockedSlope >= 0 ? tr (" [固定]", " [LOCK]") : juce::String()), juce::Colour (0xffc6d4e8));
    drawHardwareModuleBay (g, lpfArea, tr ("LPF ハイカット", "LOW-PASS"), juce::Colour (0xffc6d4e8));
    drawHardwareModuleBay (g, bandArea, t.nBands > 1 ? tr ("PARAMETRIC EQ / NOTCH   BAND ", "PARAMETRIC EQ / NOTCH   BAND ") + juce::String (selBand + 1)
                                                     : tr ("PARAMETRIC BELL EQ", "PARAMETRIC BELL EQ"), kAccent);

    const bool deEss = t.lockedDynType == 1;
    drawHardwareModuleBay (g, dynArea, deEss ? tr ("DE-ESSER ディエッサー（シェルフ）", "DE-ESSER (HIGH SHELF)")
                                             : tr ("DYNAMIC EQ   BAND D", "DYNAMIC EQ   BAND D") + juce::String (selDyn + 1), kAmber);
    if (! grArea.isEmpty())
        drawLedVerticalGrMeter (g, grArea, proc.getGainReduction (selDyn), 24.0f,
                                proc.apvts.getRawParameterValue (dynId (selDyn, "Range"))->load());

    drawHardwareModuleBay (g, gateArea, tr ("GATE / EXPANDER ゲート", "GATE / EXPANDER"), kAmber);
    if (! gateGrArea.isEmpty())
        drawLedVerticalGrMeter (g, gateGrArea, proc.getGateReduction(), 60.0f, 0.0f);

    drawHardwareModuleBay (g, resoArea, tr ("RESONANCE SUPPRESSOR 共鳴サプレッサー", "RESONANCE SUPPRESSOR"), kAmber);
    if (! resoGrArea.isEmpty())
        drawLedVerticalGrMeter (g, resoGrArea, proc.resoMaxGr(), 24.0f,
                                proc.apvts.getRawParameterValue ("rRange")->load());

    drawHardwareModuleBay (g, outArea, "OUTPUT", juce::Colour (0xffd8e0ec));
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
    drawPanelSurface (g, area.toFloat(), kPanel, (shown && res.pass) ? kPass : kGold);
    auto r = area.reduced (14, 10);

    auto head = r.removeFromTop (24);
    g.setColour (kGold); g.setFont (uiFont (12.0f, true));
    g.drawText (tr ("判定", "RESULT"), head, juce::Justification::centredLeft);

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
        g.setColour (kGold); g.setFont (uiFont (10.5f, true));
        g.drawFittedText (tr ("設定を変えました。もう一度［判定する］を押してください（下は前回の判定）。", "Settings changed. Press Judge again (below: the last judgement)."), r.removeFromTop (34), juce::Justification::topLeft, 2);
    }
    g.setColour (res.pass ? kPass : kAccent); g.setFont (uiFont (13.0f, true));
    g.drawText ((res.pass ? tr ("合格 ✓  ", "PASS ✓  ") : (live ? tr ("まだ  ", "Not yet  ") : tr ("不合格  ", "Fail  "))) + juce::String ((int) std::round (res.score)) + tr (" 点", " pts"),
                head.withTrimmedRight (158), juce::Justification::centredRight);

    r.removeFromTop (4);

    auto meter = [&] (juce::Rectangle<int> row, const juce::String& label, float value, float maxV, float mark, bool higherIsBetter, const juce::String& txt)
    {
        g.setColour (kText); g.setFont (uiFont (10.0f));
        g.drawText (label, row.removeFromTop (15), juce::Justification::centredLeft);
        auto bar = row.removeFromTop (12).toFloat();
        g.setColour (kWell); g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (kLine); g.drawRoundedRectangle (bar, 3.0f, 0.8f);
        const bool ok = higherIsBetter ? value >= mark : value <= mark;
        g.setColour (ok ? kPass : (higherIsBetter ? kAmber : kWarn));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, value / maxV)), 3.0f);
        const float mx = bar.getX() + bar.getWidth() * juce::jlimit (0.0f, 1.0f, mark / maxV);
        g.setColour (kGold); g.fillRect (mx - 1.0f, bar.getY() - 2.5f, 2.2f, bar.getHeight() + 5.0f);
        g.setColour (kMuted); g.setFont (uiFont (9.5f));
        g.drawText (txt, row.removeFromTop (15), juce::Justification::centredLeft);
    };

    const int col1W = 136, col2W = 92;

    if (m.method == cl::MethodQ::MultiAnswerReso)
    {
        const auto& slots = proc.getSlots();
        const auto opts = cl::methodOptions (m.method);
        const auto lim = proc.limits();
        g.setFont (uiFont (10.0f, true)); g.setColour (kMuted);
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
            g.setColour (cur ? kAccent : kText); g.setFont (uiFont (10.0f, cur));
            g.drawFittedText (tr (opts[(size_t) i].ja, opts[(size_t) i].en), row.removeFromLeft (col1W).reduced (0, 1), juce::Justification::centredLeft, 1);
            const bool show = sl.saved || cur;
            g.setColour (! show ? kMuted : (q.remainPct <= lim.target ? kPass : kAmber));
            g.drawText (show ? juce::String ((int) std::round (q.remainPct)) + " %" + (sl.saved ? "" : " *") : juce::String::fromUTF8 ("—"), row.removeFromLeft (col2W), juce::Justification::centredLeft);
            g.setColour (! show ? kMuted : (q.overcutDb <= lim.maxDamage ? kPass : kAmber));
            g.drawText (show ? juce::String (q.overcutDb, 2) + " dB" : juce::String::fromUTF8 ("—"), row, juce::Justification::centredLeft);
        }
        g.setColour (kMuted); g.setFont (uiFont (9.5f));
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
            g.setColour (kGold); g.setFont (uiFont (10.5f, true));
            g.drawFittedText (tr ("基準にいちばん近い案：", "Closest to both limits: ") + tr (opts[(size_t) best].ja, opts[(size_t) best].en), r.removeFromTop (18), juce::Justification::centredLeft, 1);
            g.setColour (kMuted.brighter (0.1f)); g.setFont (uiFont (10.0f));
            g.drawFittedText (tr ("固定のベルは山が動くと外れ、深くすると本体を削ります。ダイナミックEQは音量には反応しても周波数は動きません。サプレッサーは、その瞬間に飛び出している所を探して削るので、動く共鳴を追いかけられます。",
                                  "Static bells miss a moving peak, and deep ones cut the music. A dynamic EQ reacts to level but its frequency is fixed. The suppressor looks for whatever sticks out at that moment, so it follows moving resonances."), r, juce::Justification::topLeft, 5);
        }
        return;
    }

    if (m.method == cl::MethodQ::MultiAnswerDyn)
    {
        const auto& slots = proc.getSlots();
        const auto opts = cl::methodOptions (m.method);
        g.setFont (uiFont (10.0f, true)); g.setColour (kMuted);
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
            g.setColour (cur ? kAccent : kText); g.setFont (uiFont (10.0f, cur));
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
        g.setColour (kMuted); g.setFont (uiFont (9.5f));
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
            g.setColour (kGold); g.setFont (uiFont (10.5f, true));
            g.drawFittedText (tr ("基準にいちばん近い案：", "Closest to both limits: ") + tr (opts[(size_t) best].ja, opts[(size_t) best].en), r.removeFromTop (18), juce::Justification::centredLeft, 1);
            g.setColour (kMuted.brighter (0.1f)); g.setFont (uiFont (10.0f));
            g.drawFittedText (tr ("固定EQは「強い所」と「静かな所」を同時に満たせません。ダイナミックEQは、汚れが出た瞬間だけ下げるので両方を満たせます。",
                                  "A static EQ can't satisfy both columns at once. A dynamic EQ cuts only while the problem is there, so it can."), r, juce::Justification::topLeft, 4);
        }
        return;
    }

    if (m.method == cl::MethodQ::MultiAnswer)
    {
        const auto& slots = proc.getSlots();
        const auto opts = cl::methodOptions (m.method);
        g.setFont (uiFont (10.0f, true)); g.setColour (kMuted);
        auto hdr = r.removeFromTop (18);
        g.drawText (tr ("案", "Answer"), hdr.removeFromLeft (col1W), juce::Justification::centredLeft);
        g.drawText (tr ("ノイズ低減", "Reduction"), hdr.removeFromLeft (col2W), juce::Justification::centredLeft);
        g.drawText (tr ("本体の変化", "Change"), hdr, juce::Justification::centredLeft);
        for (int i = 0; i < 3; ++i)
        {
            auto row = r.removeFromTop (20);
            const auto& s = slots[(size_t) i];
            const bool cur = proc.getMethodChoice() == i;
            g.setColour (cur ? kAccent : kText); g.setFont (uiFont (10.0f, cur));
            g.drawFittedText (tr (opts[(size_t) i].ja, opts[(size_t) i].en), row.removeFromLeft (col1W).reduced (0, 1), juce::Justification::centredLeft, 1);
            const auto& n = s.saved ? s.noise : res.noise;
            g.setColour (s.saved ? kText : kMuted);
            g.drawText ((s.saved || cur) ? "-" + juce::String (n.reductionDb, 1) + " dB" + (s.saved ? "" : " *") : juce::String::fromUTF8 ("—"), row.removeFromLeft (col2W), juce::Justification::centredLeft);
            g.drawText ((s.saved || cur) ? juce::String (n.damageDb, 2) + " dB" : juce::String::fromUTF8 ("—"), row, juce::Justification::centredLeft);
        }
        g.setColour (kMuted); g.setFont (uiFont (9.5f));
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
            g.setColour (kGold); g.setFont (uiFont (10.5f, true));
            g.drawFittedText (tr ("軽く（-6dB・変化1.0以内）：", "Gentle (-6 dB, ≤1.0): ") + name (light), r.removeFromTop (17), juce::Justification::centredLeft, 1);
            g.drawFittedText (tr ("深く（-20dB・変化1.5以内）：", "Deep (-20 dB, ≤1.5): ") + name (deep), r.removeFromTop (17), juce::Justification::centredLeft, 1);
            g.setColour (kMuted.brighter (0.1f)); g.setFont (uiFont (10.0f));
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
        g.setFont (uiFont (10.0f));
        g.setColour (kText);  g.drawText (tr ("処理前 ", "Before ") + juce::String ((int) std::round (s.beforeScore)) + tr ("　合格 ", "   pass ") + juce::String ((int) passScore), top.removeFromTop (14), juce::Justification::left);
        g.setColour (kDirty); g.drawText (tr ("残り汚れ ", "Residual ") + juce::String (s.residualDb, 1) + " dB", top.removeFromTop (13), juce::Justification::left);
        g.setColour (kWarn);  g.drawText (tr ("削りすぎ ", "Over-cut ") + juce::String (s.overDb, 1) + " dB", top.removeFromTop (13), juce::Justification::left);

        auto bars = r.removeFromTop (38);
        g.setColour (kWell);
        g.fillRoundedRectangle (bars.toFloat(), 4.0f);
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
        g.setColour (kMuted); g.setFont (uiFont (9.5f));
        g.drawText (tr ("帯域別誤差：上＝汚れ残り　下＝削りすぎ", "per band: up = problem left, down = over-cut"), r.removeFromTop (14), juce::Justification::centredLeft);
    }

    r.removeFromTop (5);
    auto coachBox = r.toFloat();
    g.setColour (kWell.withAlpha (0.55f));
    g.fillRoundedRectangle (coachBox, 6.0f);
    auto cr = r.reduced (8, 6);

    if (m.method != cl::MethodQ::None && proc.getMethodChoice() >= 0)
    {
        const bool right = proc.getMethodChoice() == proc.correctMethod();
        const auto opts = cl::methodOptions (m.method);
        const auto ex = cl::methodExplanation (m, proc.getChallenge());
        g.setColour (right ? kPass : kAmber); g.setFont (uiFont (10.5f, true));
        g.drawFittedText (tr ("方法：", "Method: ") + tr (opts[(size_t) proc.getMethodChoice()].ja, opts[(size_t) proc.getMethodChoice()].en)
                          + (right ? tr ("　正解 ✓", "  correct ✓")
                                   : tr (" → 正解：", " -> ") + tr (opts[(size_t) proc.correctMethod()].ja, opts[(size_t) proc.correctMethod()].en)),
                          cr.removeFromTop (18), juce::Justification::centredLeft, 1);
        cr.removeFromTop (2);
        g.setColour (kText.withAlpha (0.85f)); g.setFont (uiFont (10.0f));
        g.drawFittedText (tr (ex.ja, ex.en), cr, juce::Justification::topLeft, 7);
    }
    else if (proc.isRevealed())
    {
        g.setColour (kGold); g.setFont (uiFont (10.5f));
        g.drawFittedText (revealText(), cr, juce::Justification::topLeft, 5);
    }
    else
    {
        const auto c = coachText();
        g.setColour (res.pass ? kPass : juce::Colour (0xff9fd8ff)); g.setFont (uiFont (10.5f, ! res.pass));
        g.drawFittedText (c.isNotEmpty() ? (res.pass ? c : tr ("アドバイス：", "Tip: ") + c)
                                         : tr ("「答え合わせ」で仕込まれた汚れを表示。「やり直し」で別の問題に挑戦できます。",
                                              "Reveal shows the hidden problem. Retry gives a new problem for the same mission."),
                          cr, juce::Justification::topLeft, 6);
    }
}
