// Renders the editor with the internal demo source to PNG (ja/en, normal/revealed).
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "shots"));
    dir.createDirectory();
    CleanupProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    auto set = [&] (const juce::String& id, float v) { auto* p = proc.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set (pid::source, 1.0f);
    set (pid::stage, 1.0f);
    proc.newChallenge();
    // a plausible partial attempt: band 2 cut near the first problem
    const auto& ch = proc.getChallenge();
    for (auto& it : ch.items)
        if (it.type == cl::DirtType::Peak) { set (bandId (1, "On"), 1.0f); set (bandId (1, "Freq"), it.freq * 1.08f); set (bandId (1, "Gain"), -it.gainDb + 1.0f); set (bandId (1, "Q"), it.q); break; }
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
    for (int b = 0; b < (int) (6.0 * 48000 / 512); ++b) { buf.clear(); proc.processBlock (buf, midi); if (b % 4 == 0) proc.pollAnalysis(); }
    proc.pollAnalysis();
    for (int pass = 0; pass < 4; ++pass)
    {
        proc.setJapanese (pass < 2);
        proc.setRevealed (pass % 2 == 1);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        for (int k = 0; k < 12; ++k) ed->getChildComponent (0)->repaint(); // settle spectrum reference
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        for (int k = 0; k < 10; ++k) img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f = dir.getChildFile ("ui_" + juce::String (pass < 2 ? "ja" : "en") + (pass % 2 ? "_reveal" : "") + ".png");
        f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
        std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
    }
    const auto& s = proc.getScore();
    std::printf ("score valid=%d before=%.1f score=%.1f res=%.1f over=%.1f\n", (int) s.valid, s.beforeScore, s.score, s.residualDb, s.overDb);
    return 0;
}
