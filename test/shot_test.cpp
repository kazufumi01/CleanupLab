// Renders the editor for several missions with the internal demo source to PNG.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void runAudio (CleanupProcessor& proc, double seconds)
{
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
    for (int b = 0; b < (int) (seconds * 48000 / 512); ++b) { buf.clear(); proc.processBlock (buf, midi); if (b % 4 == 0) proc.pollAnalysis(); }
    proc.pollAnalysis();
}

static void shot (CleanupProcessor& proc, const juce::File& dir, const juce::String& name)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::Image img;
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
    for (int k = 0; k < 12; ++k)
    {
        for (int b = 0; b < 3; ++b) { buf.clear(); proc.processBlock (buf, midi); }
        if (auto* ce = dynamic_cast<CleanupEditor*> (ed.get())) ce->getView().tickForSnapshot();
        img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    }
    juce::File f = dir.getChildFile (name + ".png"); f.deleteFile();
    juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
    const auto& r = proc.getResult();
    std::printf ("%-22s mission %s valid=%d pass=%d score=%.1f red=%.1f dmg=%.2f loud=%.2f quiet=%.2f\n", name.toRawUTF8(), proc.mission().code, (int) r.valid, (int) r.pass, r.score, r.noise.reductionDb, r.noise.damageDb, r.dyn.loudRms, r.dyn.quietRms);
}

static int idx (const char* code) { const auto& m = cl::missions(); for (int i = 0; i < (int) m.size(); ++i) if (juce::String (m[(size_t) i].code) == code) return i; return 0; }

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

    // 1-1: rumble × low cut, partially solved
    proc.setMission (idx ("1-1"));
    set (pid::hpfFreq, proc.getChallenge().items[0].freq * 1.2f); set (pid::hpfSlope, 3.0f);
    runAudio (proc, 5.0); shot (proc, dir, "m11_ja");
    proc.setJapanese (false); shot (proc, dir, "m11_en"); proc.setJapanese (true);

    // 1-3: mud × one bell, close answer
    proc.setMission (idx ("1-3"));
    { const auto& it = proc.getChallenge().items[0]; set (bandId (0, "Freq"), it.freq * 1.05f); set (bandId (0, "Gain"), -it.gainDb + 1.0f); set (bandId (0, "Q"), it.q); }
    runAudio (proc, 5.0); shot (proc, dir, "m13_ja");

    // 1-5: hum × notches
    proc.setMission (idx ("1-5"));
    { const auto& it = proc.getChallenge().items[0]; for (int k = 0; k < (int) it.q; ++k) { set (bandId (k, "Freq"), it.freq * (k + 1)); set (bandId (k, "Gain"), -20.0f); set (bandId (k, "Q"), 90.0f); } }
    runAudio (proc, 5.0); shot (proc, dir, "m15_ja");

    // 2-1: method question (not answered yet), then answered
    proc.setMission (idx ("2-1"));
    runAudio (proc, 3.0); shot (proc, dir, "m21_question");
    proc.chooseMethod (1);
    set (pid::hpfFreq, proc.getChallenge().items[0].freq * 1.1f);
    runAudio (proc, 5.0); shot (proc, dir, "m21_answered");

    // 2-5: three answers
    proc.setMission (idx ("2-5"));
    set (pid::hpfFreq, proc.getChallenge().items[0].freq * 1.3f); set (pid::hpfSlope, 3.0f);
    runAudio (proc, 4.0); proc.saveSlot();
    proc.chooseMethod (1); set (bandId (0, "Freq"), 22.0f); set (bandId (0, "Gain"), -12.0f); set (bandId (0, "Q"), 0.7f);
    runAudio (proc, 4.0); proc.saveSlot();
    proc.chooseMethod (2);
    for (int k = 0; k < 3; ++k) { set (bandId (k, "Freq"), 20.0f + 7.0f * k); set (bandId (k, "Gain"), -15.0f); set (bandId (k, "Q"), 1.4f); }
    runAudio (proc, 4.0); proc.saveSlot();
    runAudio (proc, 1.0); shot (proc, dir, "m25_ja");

    // 0-1: meter quiz (question open, meters visible)
    proc.setMission (idx ("0-1"));
    set (pid::monitor, 1.0f);
    runAudio (proc, 4.0); shot (proc, dir, "m01_question");
    proc.chooseMethod (1);
    set (pid::hpfFreq, proc.getChallenge().items[0].freq * 1.3f); set (pid::hpfSlope, 3.0f);
    set (pid::monitor, 2.0f);
    runAudio (proc, 5.0); shot (proc, dir, "m01_answered");
    // 3-1: dynamic EQ
    proc.setMission (idx ("3-1"));
    { const auto& it = proc.getChallenge().items[0];
      set (dynId (0, "Freq"), it.freq); set (dynId (0, "Q"), it.q); set (dynId (0, "Thr"), -29.0f); set (dynId (0, "Range"), it.gainDb + 1.0f); set (dynId (0, "Atk"), 2.0f); }
    runAudio (proc, 6.0); shot (proc, dir, "m31_dyn");
    // 3-4: static vs dynamic
    proc.setMission (idx ("3-4"));
    { const auto& it = proc.getChallenge().items[0];
      set (bandId (0, "Freq"), it.freq); set (bandId (0, "Q"), it.q); set (bandId (0, "Gain"), -it.gainDb * 0.6f);
      runAudio (proc, 5.0); proc.saveSlot();
      proc.chooseMethod (1);
      set (dynId (0, "Freq"), it.freq); set (dynId (0, "Q"), it.q); set (dynId (0, "Thr"), -29.0f); set (dynId (0, "Range"), it.gainDb + 1.0f); set (dynId (0, "Atk"), 2.0f);
      runAudio (proc, 5.0); proc.saveSlot();
      proc.chooseMethod (2);
      set (bandId (0, "Freq"), it.freq); set (bandId (0, "Q"), it.q); set (bandId (0, "Gain"), -2.0f);
      set (dynId (0, "Freq"), it.freq); set (dynId (0, "Q"), it.q); set (dynId (0, "Thr"), -29.0f); set (dynId (0, "Range"), it.gainDb - 1.0f); set (dynId (0, "Atk"), 2.0f);
      runAudio (proc, 5.0); proc.saveSlot(); }
    runAudio (proc, 1.0); shot (proc, dir, "m34_compare");
    // free practice: tabs
    proc.setMission (idx ("4-2"));
    runAudio (proc, 3.0); shot (proc, dir, "m42_free");
    return 0;
}
