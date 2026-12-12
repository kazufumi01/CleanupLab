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

#if CL_DYNAMIC
    // Dynamic edition
    // 1-1: dynamic EQ
    proc.setMission (idx ("1-1"));
    { const auto& it = proc.getChallenge().items[0];
      set (dynId (0, "Freq"), it.freq); set (dynId (0, "Q"), it.q); set (dynId (0, "Thr"), -29.0f); set (dynId (0, "Range"), it.gainDb + 1.0f); set (dynId (0, "Atk"), 2.0f); }
    runAudio (proc, 6.0); shot (proc, dir, "d11_dyn");
    // 2-1 gate
    proc.setMission (idx ("2-1"));
    set ("gThr", -28.0f); set ("gAtk", 0.5f); set ("gHold", 40.0f); set ("gRel", 100.0f);
    runAudio (proc, 6.0); shot (proc, dir, "d21_gate");
    // 3-1 suppressor: untouched, then set
    proc.setMission (idx ("3-1"));
    runAudio (proc, 4.0); shot (proc, dir, "d31_start");
    set ("rDepth", 80.0f); set ("rThr", 3.0f); set ("rRange", 12.0f); set ("rLo", 1000.0f); set ("rHi", 8000.0f);
    runAudio (proc, 6.0); shot (proc, dir, "d31_reso");
    std::printf ("reso: remain %.0f%% over %.2f dB, latency %d\n", proc.getResult().reso.remainPct, proc.getResult().reso.overcutDb, proc.getLatencySamples());
    proc.setJapanese (false); shot (proc, dir, "d31_reso_en"); proc.setJapanese (true);
    // 3-3 compare
    proc.setMission (idx ("3-3"));
    { const auto& it = proc.getChallenge().items[0];
      for (int k = 0; k < 3; ++k) { set (bandId (k, "Freq"), it.freq * std::pow (3.5f, (k + 0.5f) / 3.0f)); set (bandId (k, "Gain"), -6.0f); set (bandId (k, "Q"), 2.0f); }
      runAudio (proc, 5.0); proc.saveSlot();
      proc.chooseMethod (1);
      for (int k = 0; k < 2; ++k) { set (dynId (k, "Freq"), it.freq * std::pow (3.5f, (k + 0.5f) / 2.0f)); set (dynId (k, "Q"), 1.5f); set (dynId (k, "Thr"), -35.0f); set (dynId (k, "Range"), 9.0f); set (dynId (k, "Atk"), 2.0f); }
      runAudio (proc, 5.0); proc.saveSlot();
      proc.chooseMethod (2);
      set ("rDepth", 80.0f); set ("rThr", 3.0f); set ("rRange", 12.0f); set ("rLo", 1000.0f); set ("rHi", 8000.0f);
      runAudio (proc, 5.0); proc.saveSlot(); }
    runAudio (proc, 1.0); shot (proc, dir, "d33_compare");
    // free practice: tabs
    proc.setMission (idx ("9-2"));
    runAudio (proc, 3.0); shot (proc, dir, "d92_free");
#else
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
    // level match: a +6 dB bell makes Processed louder; the match gain should go negative
    proc.setMission (idx ("1-3"));
    set (bandId (0, "Freq"), 1000.0f); set (bandId (0, "Gain"), 6.0f); set (bandId (0, "Q"), 0.7f);
    set (pid::monitor, 2.0f); set (pid::matchLvl, 1.0f);
    runAudio (proc, 6.0);
    std::printf ("level match gain with +6 dB bell: %.2f dB\n", proc.levelMatchGainDb());
    shot (proc, dir, "m13_match");
    set (pid::matchLvl, 0.0f);

    // sample source: write a short WAV and load it
    {
        juce::File wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("cl_test_material.wav");
        wav.deleteFile();
        juce::AudioBuffer<float> b (2, 44100 * 3);
        juce::Random rr (7);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float v = 0.3f * std::sin (2.0f * 3.14159f * 220.0f * i / 44100.0f) + 0.05f * (rr.nextFloat() - 0.5f);
            b.setSample (0, i, v); b.setSample (1, i, v);
        }
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (new juce::FileOutputStream (wav), 44100.0, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        w.reset();
        const bool ok = proc.loadSample (wav);
        set (pid::source, 2.0f);
        runAudio (proc, 3.0);
        std::printf ("sample load ok=%d name=%s clean RMS=%.1f dBFS\n", (int) ok, proc.currentSampleName().toRawUTF8(), proc.getMeters().get (0, jpk::kMRms));
        set (pid::source, 1.0f);
    }

    // 2-6 restraint: answer "leave it"
    proc.setMission (idx ("2-6"));
    runAudio (proc, 2.0); shot (proc, dir, "m26_question");
    proc.chooseMethod (0);
    runAudio (proc, 4.0); shot (proc, dir, "m26_answered");
    // free practice: tabs
    proc.setMission (idx ("9-2"));
    runAudio (proc, 3.0); shot (proc, dir, "m42_free");
#endif
    return 0;
}
