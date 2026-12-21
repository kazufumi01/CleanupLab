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

static void shot (CleanupProcessor& proc, const juce::File& dir, const juce::String& name, bool judged = true, bool stale = false)
{
    // Judge mode (default): show the result as if Judge had been pressed now
    if (judged) { proc.judged = proc.getResult(); proc.hasJudged = proc.getResult().valid; proc.judgedStale = false; proc.judgePendingAt = 0.0; }
    else proc.clearJudgement();
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    if (stale) proc.judgedStale = true;   // "settings changed" note above the last judgement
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
    proc.setMode (jpk::lab::Mode::Lessons);   // the lesson checks below run in Lessons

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
    runAudio (proc, 6.0); shot (proc, dir, "d31_reso"); shot (proc, dir, "d31_stale", true, true);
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
    runAudio (proc, 5.0); shot (proc, dir, "m11_unjudged", false);
    shot (proc, dir, "m11_ja");
    proc.setJapanese (false); shot (proc, dir, "m11_en"); proc.setJapanese (true);

    // 1-3: mud × one bell, close answer
    proc.setMission (idx ("1-3"));
    { const auto& it = proc.getChallenge().items[0]; set (bandId (0, "Freq"), it.freq * 1.05f); set (bandId (0, "Gain"), -it.gainDb + 1.0f); set (bandId (0, "Q"), it.q); }
    runAudio (proc, 5.0); shot (proc, dir, "m13_ja"); shot (proc, dir, "m13_stale", true, true);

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

    // ---------------- My Mix ----------------
    {
        int fails = 0;
        auto check = [&] (bool ok, const char* what) { std::printf ("  my mix: %-58s %s\n", what, ok ? "OK" : "NG"); if (! ok) ++fails; };
        auto mk = [] (CleanupProcessor& p) { p.setPlayConfigDetails (2, 2, 48000.0, 512); p.prepareToPlay (48000.0, 512); };
        // noise at about -20 dBFS RMS, fed block by block; returns the last block in/out
        juce::Random rnd (11);
        auto feed = [&] (CleanupProcessor& p, double seconds, juce::AudioBuffer<float>& lastIn, juce::AudioBuffer<float>& lastOut)
        {
            juce::MidiBuffer midi; juce::AudioBuffer<float> b (2, 512); lastIn.setSize (2, 512); lastOut.setSize (2, 512);
            for (int k = 0; k < (int) (seconds * 48000 / 512); ++k)
            {
                for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) b.setSample (c, i, 0.1f * (rnd.nextFloat() * 2.0f - 1.0f));
                lastIn.makeCopyOf (b);
                p.processBlock (b, midi);
                lastOut.makeCopyOf (b);
                if (k % 4 == 0) p.pollAnalysis();
            }
            p.pollAnalysis();
        };
        auto same = [] (const juce::AudioBuffer<float>& x, const juce::AudioBuffer<float>& y)
        { for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) if (x.getSample (c, i) != y.getSample (c, i)) return false; return true; };
        auto rmsDb = [] (const juce::AudioBuffer<float>& x) { double e = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) e += x.getSample (c, i) * x.getSample (c, i); return 10.0 * std::log10 (e / 1024.0 + 1.0e-20); };
        auto setp = [] (CleanupProcessor& p, const juce::String& id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };

        CleanupProcessor p2; mk (p2);
        juce::AudioBuffer<float> in, out;
        check (p2.isMyMix(), "new instance starts in My Mix (DAW)");
       #if CL_DYNAMIC
        check (p2.getLatencySamples() == jpk::ResonanceSuppressor::latencySamples() && p2.apvts.getRawParameterValue ("rOn")->load() > 0.5f, "Dynamic: a new My Mix instance has the suppressor on");
        p2.setUseSuppressor (false);
       #endif
        feed (p2, 1.0, in, out);
        check (same (in, out), "nothing switched on = bit-exact passthrough");
        check (p2.getLatencySamples() == 0, "latency 0 in My Mix");
        setp (p2, pid::hpfOn, 1.0f); setp (p2, pid::hpfFreq, 400.0f);
        feed (p2, 1.0, in, out);
        check (! same (in, out), "low cut acts on the input");
        p2.compareHeld = true; feed (p2, 1.0, in, out);
        check (same (in, out) || std::abs (rmsDb (in) - rmsDb (out)) < 1.5, "hold-to-compare plays the input, level matched");
        p2.compareHeld = false; feed (p2, 1.0, in, out);
        check (! same (in, out), "released: processed again");
        // Lessons borrows the tools, then My Mix gives them back
        p2.setMode (jpk::lab::Mode::Lessons);
        check (! p2.isMyMix() && p2.apvts.getRawParameterValue (pid::hpfFreq)->load() < 100.0f, "Lessons resets the tool values");
        p2.setMode (jpk::lab::Mode::MyMix);
        check (std::abs (p2.apvts.getRawParameterValue (pid::hpfFreq)->load() - 400.0f) < 1.0f && p2.apvts.getRawParameterValue (pid::hpfOn)->load() > 0.5f, "back to My Mix restores your values");
        // a session saved in Lessons reopens in My Mix with your values
        p2.setMode (jpk::lab::Mode::Lessons);
        juce::MemoryBlock mb; p2.getStateInformation (mb);
        CleanupProcessor p3; mk (p3); p3.setStateInformation (mb.getData(), (int) mb.getSize());
        check (p3.isMyMix() && std::abs (p3.apvts.getRawParameterValue (pid::hpfFreq)->load() - 400.0f) < 1.0f, "saved in Lessons -> reopens in My Mix with your values");
        // guide lamps
        CleanupProcessor p4; mk (p4);
        p4.setRole ((int) jpk::lab::Role::Vocal);
        setp (p4, pid::hpfOn, 1.0f); setp (p4, pid::hpfFreq, 600.0f);
        setp (p4, bandId (2, "On"), 1.0f); setp (p4, bandId (2, "Freq"), 1000.0f); setp (p4, bandId (2, "Gain"), -12.0f); setp (p4, bandId (2, "Q"), 0.7f);
        feed (p4, 6.0, in, out);
        auto g = p4.guideItems();
        auto find = [&] (const char* nm) -> const jpk::lab::GuideItem* { for (auto& it : g) if (juce::String::fromUTF8 (it.name.ja) == nm) return &it; return nullptr; };
        const auto* lc = find ("ローカット"); const auto* oc = find ("削りすぎ");
        check (lc != nullptr && lc->lamp == jpk::lab::Lamp::Yellow, "vocal low cut at 600 Hz -> yellow");
        check (oc != nullptr && (oc->lamp == jpk::lab::Lamp::Yellow || oc->lamp == jpk::lab::Lamp::Red), "-12 dB bell on a flat spectrum -> over-cut lamp");
        { CleanupProcessor p5; mk (p5); setp (p5, pid::hpfOn, 1.0f); setp (p5, pid::hpfFreq, 600.0f); bool none = true; for (auto& it : p5.guideItems()) if (juce::String::fromUTF8 (it.name.ja) == "ローカット") none = false;
          check (none, "no role -> no low-cut lamp"); }
       #if CL_DYNAMIC
        check (p2.getLatencySamples() == jpk::ResonanceSuppressor::latencySamples(), "Dynamic: Lessons always has the suppressor latency");
        p2.setMode (jpk::lab::Mode::MyMix);
        check (p2.getLatencySamples() == 0, "Dynamic: back in My Mix, suppressor off = latency 0");
        p2.setUseSuppressor (true);
        check (p2.getLatencySamples() == jpk::ResonanceSuppressor::latencySamples(), "Dynamic: suppressor on = latency of the suppressor");
        p2.setUseSuppressor (false);
        check (p2.getLatencySamples() == 0, "Dynamic: off again = latency 0");
        setp (p2, "rOn", 1.0f); p2.syncSuppressor();
        check (p2.getLatencySamples() == jpk::ResonanceSuppressor::latencySamples(), "Dynamic: the ON button alone adds the latency");
        setp (p2, "rOn", 0.0f); p2.syncSuppressor();
        check (p2.getLatencySamples() == 0, "Dynamic: ON off = latency 0");
       #endif
        // screenshot in My Mix
        {
            CleanupProcessor p6; mk (p6); p6.setRole ((int) jpk::lab::Role::Vocal);
            setp (p6, pid::hpfOn, 1.0f); setp (p6, pid::hpfFreq, 90.0f);
            setp (p6, bandId (2, "On"), 1.0f); setp (p6, bandId (2, "Freq"), 1000.0f); setp (p6, bandId (2, "Gain"), -8.0f);
            feed (p6, 6.0, in, out);
            shot (p6, dir, "mymix", false);
        }
        std::printf ("my mix checks: fails=%d\n", fails);
    }
    return 0;
}
