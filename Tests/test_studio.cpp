// Sequencer, loops, bounce, mixer and song, played through the whole instrument.
#include "../Source/PluginProcessor.h"
#include "../Source/PresetLibrary.h"
#include <cstdio>

namespace
{
int failures = 0;
#define EXPECT(condition, ...) do { if (! (condition)) { ++failures; std::printf ("ECHEC %s:%d  %s  ", __FILE__, __LINE__, #condition); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (false)

constexpr double rate = 48000.0;
using Buffer = juce::AudioBuffer<float>;

struct Rig
{
    SwarmProcessor synth;
    Rig (double sampleRate = rate) { synth.setRateAndBufferSizeDetails (sampleRate, 512); synth.prepareToPlay (sampleRate, 512); }
    Studio& studio() { return synth.studio; }
    anks::kinetakt::Project& project() { return synth.studio.sequence.modularProject(); }
    void publish() { synth.studio.sequence.modularPublish(); }
    Buffer run (double seconds, int block = 512, const std::function<void (double)>& each = {})
    {
        const int total = static_cast<int> (std::llround (seconds * rate));
        Buffer result (2, total), audio (2, block);
        for (int at = 0; at < total; at += block)
        {
            const int count = std::min (block, total - at);
            Buffer part (audio.getArrayOfWritePointers(), 2, count);
            juce::MidiBuffer midi;
            synth.processBlock (part, midi);
            for (int c = 0; c < 2; ++c)
                result.copyFrom (c, at, part, c, 0, count);
            synth.studio.service();
            if (each)
                each (at / rate);
        }
        return result;
    }
    void trig (int pattern, int track, int step, int length = 1)
    {
        auto& s = project().patterns[static_cast<size_t> (pattern)].tracks[static_cast<size_t> (track)].steps[static_cast<size_t> (step)];
        s.trig = true;
        s.length = static_cast<uint8_t> (length);
        publish();
    }
    void tempo (double bpm) { synth.motion.setTempo (static_cast<float> (bpm), false); }
    // A short dry sound, easy to find in time.
    void clickSound()
    {
        synth.loadFactoryPreset (0);
        const auto set = [this] (const char* id, float value) { auto* p = synth.parameters.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (value)); };
        set ("morphOn", 0.0f); set ("attack", 0.005f); set ("decay", 0.03f); set ("sustain", 0.0f); set ("release", 0.03f);
        set ("reverbMix", 0.0f); set ("delayMix", 0.0f); set ("chorusMix", 0.0f); set ("plateMix", 0.0f); set ("soundGain", 0.0f);
    }
};

double level (const Buffer& b, double from, double to, int channel = -1)
{
    const int a = std::max (0, static_cast<int> (from * rate)), e = std::min (b.getNumSamples(), static_cast<int> (to * rate));
    double sum = 0.0;
    int count = 0;
    for (int c = 0; c < 2; ++c)
        if (channel < 0 || c == channel)
            for (int i = a; i < e; ++i, ++count)
                sum += static_cast<double> (b.getSample (c, i)) * b.getSample (c, i);
    return count == 0 ? 0.0 : std::sqrt (sum / count);
}

double firstSound (const Buffer& b, double from, float threshold = 0.004f)
{
    for (int i = static_cast<int> (from * rate); i < b.getNumSamples(); ++i)
        if (std::abs (b.getSample (0, i)) > threshold)
            return i / rate;
    return -1.0;
}

double pitch (const Buffer& b, double from, double to)
{
    int crossings = 0;
    double first = 0.0, last = 0.0;
    for (int i = static_cast<int> (from * rate) + 1; i < static_cast<int> (to * rate); ++i)
        if (b.getSample (0, i - 1) <= 0.0f && b.getSample (0, i) > 0.0f)
        {
            last = i;
            if (crossings++ == 0)
                first = i;
        }
    return crossings < 2 ? 0.0 : (crossings - 1) * rate / (last - first);
}

// A tone with a louder accent at the start of each bar.
juce::File writeLoop (const juce::String& name, double seconds, double hertz, double accentEvery = 0.0, int bits = 24, double sampleRate = rate, bool dies = false)
{
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("swarm-studio-test");
    folder.createDirectory();
    const auto file = folder.getChildFile (name);
    file.deleteFile();
    const int frames = static_cast<int> (std::llround (seconds * sampleRate));
    Buffer audio (2, frames);
    for (int i = 0; i < frames; ++i)
    {
        const double t = i / sampleRate;
        double gain = 0.2;
        if (accentEvery > 0.0)
            gain = std::fmod (t, accentEvery) < 0.05 ? 0.6 : 0.05;
        if (dies)
            gain = std::exp (-t * 14.0);
        const auto x = static_cast<float> (gain * std::sin (juce::MathConstants<double>::twoPi * hertz * t));
        audio.setSample (0, i, x);
        audio.setSample (1, i, x);
    }
    std::unique_ptr<juce::AudioFormat> format;
    if (name.endsWith (".aif"))
        format = std::make_unique<juce::AiffAudioFormat>();
    else
        format = std::make_unique<juce::WavAudioFormat>();
    std::unique_ptr<juce::AudioFormatWriter> writer (format->createWriterFor (new juce::FileOutputStream (file), sampleRate, 2, bits, {}, 0));
    writer->writeFromAudioSampleBuffer (audio, 0, frames);
    return file;
}

void quietWhenUnused()
{
    // Mixer at rest: exactly the sound of the synth.
    Rig a, b;
    for (auto* rig : { &a, &b })
        rig->synth.loadFactoryPreset (4);
    b.studio().parameters.getParameter ("master_limit")->setValueNotifyingHost (0.0f);
    a.synth.auditionSound (40);
    b.synth.auditionSound (40);
    const auto x = a.run (1.5), y = b.run (1.5);
    float worst = 0.0f;
    for (int i = 0; i < x.getNumSamples(); ++i)
        worst = std::max (worst, std::abs (x.getSample (0, i) - y.getSample (0, i)));
    EXPECT (worst == 0.0f, "%g", static_cast<double> (worst));
    EXPECT (level (x, 0.0, 1.5) > 0.01, "%g", level (x, 0.0, 1.5));
}

void stepsArriveOnTime()
{
    Rig rig;
    rig.clickSound();
    rig.tempo (120.0);
    for (int step : { 0, 4, 10 })
        rig.trig (0, 15, step);
    rig.studio().play (true);
    const auto audio = rig.run (4.2, 333);
    for (double start : { 0.5, 1.25, 2.0, 2.5, 3.25 })
    {
        const double found = firstSound (audio, start - 0.06);
        EXPECT (found >= start - 0.0005 && found < start + 0.01, "attendu %.3f trouve %.4f", start, found);
    }
    EXPECT (rig.studio().isPlaying(), "arrete");
    rig.studio().play (false);
    rig.run (0.3);
    EXPECT (! rig.studio().isPlaying(), "joue encore");
    EXPECT (level (rig.run (0.5), 0.1, 0.5) < 0.0001, "reste du son");
}

void stepsMoveThePad()
{
    Rig rig;
    rig.synth.loadFactoryPreset (3);
    rig.tempo (120.0);
    rig.trig (0, 15, 0, 4);
    rig.trig (0, 15, 8, 4);
    auto& steps = rig.project().patterns[0].tracks[15].steps;
    const auto lock = [] (lab::TrigStep& step, int knob, int value) { step.locks[step.lockCount++] = { static_cast<uint8_t> (lab::TrigCcFirst + knob), static_cast<int16_t> (value) }; };
    lock (steps[0], 0, 0); lock (steps[0], 1, 0);
    lock (steps[8], 0, 1000); lock (steps[8], 1, 1000);
    rig.publish();
    rig.studio().play (true);
    float early = -1.0f, late = -1.0f;
    rig.run (1.9, 256, [&] (double t)
    {
        if (t > 0.4 && t < 0.45) early = rig.synth.getPlayedPad().x;
        if (t > 1.4 && t < 1.45) late = rig.synth.getPlayedPad().x;
    });
    EXPECT (early == 0.0f && late == 1.0f, "%g %g", static_cast<double> (early), static_cast<double> (late));
    rig.studio().play (false);
    rig.run (0.1);
    EXPECT (! rig.synth.isPadDriven(), "le pad reste pris");
}

void findsTheTempo()
{
    struct Case { const char* name; double tempo; bool certain; };
    for (const auto& c : { Case { "Kick_Loop_125bpm_Am", 125.0, true }, { "BPM 132 - Metal", 132.0, true }, { "drone 97,5 BPM", 97.5, true },
                           { "TL_128_Perc_03", 128.0, false }, { "Loop 01", 0.0, false }, { "808 Tom", 0.0, false }, { "Take174b", 0.0, false } })
    {
        bool certain = false;
        const double tempo = Studio::tempoInName (c.name, certain);
        EXPECT (std::abs (tempo - c.tempo) < 0.01 && certain == c.certain, "%s -> %g %d", c.name, tempo, certain);
    }
    const auto sound = [] (double seconds) { anks::Sample s; s.rate = rate; s.mono.assign (static_cast<size_t> (seconds * rate), 0.3f); return s; };
    auto fit = Studio::analyse ("Perc 100bpm", {}, sound (9.6), 140.0);
    EXPECT (fit.beats == 16.0 && ! fit.trimmed, "%g", fit.beats);
    fit = Studio::analyse ("Perc 120bpm tail", {}, sound (9.1), 140.0); // four bars and a reverb
    EXPECT (fit.beats == 16.0 && fit.trimmed, "%g %d", fit.beats, fit.trimmed);
    fit = Studio::analyse ("Texture", {}, sound (7.68), 130.0);
    EXPECT (fit.beats == 16.0 && std::abs (fit.tempo - 125.0) < 0.01, "%g %g", fit.beats, fit.tempo);
    fit = Studio::analyse ("Kick", {}, sound (0.4), 130.0);
    EXPECT (fit.oneShot, "pas un son court");
    juce::StringPairArray acid;
    acid.set ("acid one shot", "0"); acid.set ("acid beats", "8"); acid.set ("acid tempo", "90");
    fit = Studio::analyse ("Texture", acid, sound (60.0 * 8 / 90), 170.0);
    EXPECT (fit.beats == 8.0 && fit.source == "WAV", "%g", fit.beats);
}

void loopsFollowTheTempo()
{
    Rig rig;
    rig.tempo (125.0);
    // Two bars at 100: accents every 2.4 s; at 125 they must fall every 1.92 s, same pitch.
    const auto file = writeLoop ("boucle 100bpm.wav", 4.8, 440.0, 2.4);
    EXPECT (rig.studio().loadLoop (0, file).isEmpty(), "refus");
    EXPECT (rig.studio().getLoop (0)->fit.beats == 8.0, "%g", rig.studio().getLoop (0)->fit.beats);
    rig.studio().play (true);
    auto audio = rig.run (8.0);
    for (int bar = 1; bar < 4; ++bar)
    {
        const double at = bar * 1.92, loud = level (audio, at + 0.005, at + 0.035), soft = level (audio, at - 0.4, at - 0.1);
        EXPECT (loud > soft * 5.0, "mesure %d : %g contre %g", bar, loud, soft);
    }
    const double heard = pitch (audio, 0.3, 1.7);
    EXPECT (std::abs (heard - 440.0) < 3.0, "hauteur %g", heard);
    rig.tempo (80.0); // it keeps following
    audio = rig.run (9.0);
    EXPECT (std::abs (pitch (audio, 1.0, 1.9) - 440.0) < 3.0, "hauteur a 80 : %g", pitch (audio, 1.0, 1.9));

    // Correction by hand.
    rig.studio().setLoopBeats (0, 16.0, true);
    EXPECT (std::abs (rig.studio().getLoop (0)->fit.tempo - 200.0) < 0.01, "%g", rig.studio().getLoop (0)->fit.tempo);

    // AIFF, mono names, refusals.
    EXPECT (rig.studio().loadLoop (1, writeLoop ("nappe 120 bpm.aif", 8.0, 220.0, 0.0, 16)).isEmpty(), "aiff");
    EXPECT (rig.studio().loadLoop (2, writeLoop ("long.wav", 61.0, 220.0, 0.0, 16)).isNotEmpty(), "trop long accepte");
    const auto wrong = writeLoop ("faux.wav", 0.1, 220.0);
    wrong.replaceWithText ("ceci n'est pas un son");
    EXPECT (rig.studio().loadLoop (2, wrong).isNotEmpty(), "faux wav accepte");
    EXPECT (! rig.studio().hasLoop (2), "piste prise");
}

void loopsWaitForTheirTurn()
{
    Rig rig;
    rig.tempo (120.0); // one bar = 2 s
    rig.studio().play (true);
    rig.run (0.7);
    EXPECT (rig.studio().loadLoop (3, writeLoop ("tour 120bpm.wav", 2.0, 300.0)).isEmpty(), "refus");
    const auto audio = rig.run (3.0);
    EXPECT (level (audio, 0.0, 1.25) < 1e-5, "part trop tot %g", level (audio, 0.0, 1.25));
    EXPECT (level (audio, 1.35, 1.6) > 0.05, "ne part pas %g", level (audio, 1.35, 1.6));

    // A short sound stays silent until a step plays it.
    EXPECT (rig.studio().loadLoop (4, writeLoop ("clac.wav", 0.3, 900.0, 0.0, 24, rate, true)).isEmpty(), "refus");
    EXPECT (! rig.studio().isLoopFitted (4), "cale un son court");
    rig.studio().clearLoop (3);
    EXPECT (level (rig.run (2.5), 0.3, 2.5) < 1e-5, "le son court tourne seul");
    rig.trig (0, 4, 0);
    rig.studio().play (false);
    rig.run (0.1);
    rig.studio().play (true);
    EXPECT (level (rig.run (0.5), 0.01, 0.1) > 0.05, "le pas ne joue pas");
}

void previewsInTempo()
{
    Rig rig;
    rig.tempo (125.0);
    EXPECT (rig.studio().startPreview (writeLoop ("essai 100bpm.wav", 2.4, 330.0)).isEmpty(), "refus");
    auto audio = rig.run (3.0);
    EXPECT (level (audio, 0.1, 2.9) > 0.05, "pre-ecoute muette");
    EXPECT (std::abs (pitch (audio, 0.2, 1.5) - 330.0) < 3.0, "%g", pitch (audio, 0.2, 1.5));
    EXPECT (rig.studio().firstFreeTrack() == 0, "une piste est deja prise");
    EXPECT (rig.studio().placePreview (0).isEmpty(), "pose refusee");
    EXPECT (rig.studio().hasLoop (0) && ! rig.studio().isPreviewing(), "pas posee");
    EXPECT (level (rig.run (0.5), 0.1, 0.5) < 1e-5, "la pre-ecoute continue");
}

void bouncesInPlace()
{
    Rig rig;
    rig.clickSound();
    rig.tempo (120.0);
    for (int step : { 0, 6, 12 })
        rig.trig (0, 15, step);
    rig.studio().play (true);
    rig.run (0.9);
    EXPECT (rig.studio().startBounce (2, 0, false).isEmpty(), "refus");
    EXPECT (rig.studio().startBounce (2, 1, false).isNotEmpty(), "deux bounces a la fois");
    rig.run (5.6);
    EXPECT (rig.studio().hasLoop (0) && rig.studio().hasRecipe (0), "%s", rig.studio().getBounceMessage().toRawUTF8());
    if (! rig.studio().hasLoop (0))
        return;
    EXPECT (rig.studio().getLoop (0)->fit.beats == 8.0, "%g", rig.studio().getLoop (0)->fit.beats);
    EXPECT (rig.synth.studio.parameters.getRawParameterValue ("mix0_mute")->load() > 0.5f, "SWARM pas coupe");
    rig.studio().play (false);
    rig.run (0.2);
    rig.studio().play (true);
    const auto audio = rig.run (4.2);
    for (double start : { 0.75, 1.5, 2.0, 2.75, 3.5, 4.0 })
    {
        const double found = firstSound (audio, start - 0.06);
        EXPECT (found >= start - 0.001 && found < start + 0.012, "attendu %.3f trouve %.4f", start, found);
    }

    // Take the synth back, change it, leave: everything returns.
    rig.synth.loadFactoryPreset (7);
    const auto name = rig.synth.getSoundName();
    rig.project().patterns[0].tracks[15].steps[0].trig = false;
    rig.publish();
    EXPECT (rig.studio().recall (0).isEmpty(), "reprise refusee");
    EXPECT (rig.synth.getSoundName() != name && rig.project().patterns[0].tracks[15].steps[0].trig, "pas repris");
    rig.studio().leaveRecall();
    EXPECT (rig.synth.getSoundName() == name && ! rig.project().patterns[0].tracks[15].steps[0].trig, "pas revenu");

    // Bounce again in the same place.
    rig.studio().recall (0);
    const auto* before = rig.studio().getLoop (0)->sample();
    EXPECT (rig.studio().startBounce (2, 0, true).isEmpty(), "rebounce refuse");
    rig.run (9.0);
    EXPECT (rig.studio().getLoop (0)->sample() != before && rig.studio().getRecalledTrack() < 0, "%s", rig.studio().getBounceMessage().toRawUTF8());
    EXPECT (rig.synth.getSoundName() == name, "le son d'avant n'est pas revenu");

    // From a standstill, the pattern runs once before the capture.
    rig.studio().play (false);
    rig.run (0.2);
    rig.studio().parameters.getParameter ("mix0_mute")->setValueNotifyingHost (0.0f);
    EXPECT (rig.studio().startBounce (1, 5, false).isEmpty(), "refus a l'arret");
    rig.run (4.3);
    EXPECT (rig.studio().hasLoop (5), "%s", rig.studio().getBounceMessage().toRawUTF8());
}

void mixes()
{
    Rig rig;
    rig.tempo (120.0);
    rig.studio().loadLoop (0, writeLoop ("a 120bpm.wav", 2.0, 200.0));
    rig.studio().loadLoop (1, writeLoop ("b 120bpm.wav", 2.0, 300.0));
    const auto set = [&rig] (const char* id, float value) { auto* p = rig.studio().parameters.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (value)); };
    set ("mix2_mute", 1.0f);
    rig.studio().play (true);
    const double plain = level (rig.run (1.0), 0.3, 1.0);
    set ("mix1_level", -6.0f);
    const double lower = level (rig.run (1.0), 0.3, 1.0);
    EXPECT (std::abs (20.0 * std::log10 (lower / plain) + 6.0) < 0.1, "%g dB", 20.0 * std::log10 (lower / plain));
    set ("mix1_level", 0.0f);
    set ("mix1_pan", 1.0f);
    const auto panned = rig.run (1.0);
    EXPECT (level (panned, 0.3, 1.0, 0) < 1e-4 && level (panned, 0.3, 1.0, 1) > 0.05, "placement");
    set ("mix1_pan", 0.0f);
    set ("mix2_mute", 0.0f);
    set ("mix2_solo", 1.0f);
    EXPECT (std::abs (pitch (rig.run (1.0), 0.3, 1.0) - 300.0) < 2.0, "solo");
    set ("mix2_solo", 0.0f);
    set ("mix1_trim", 24.0f);
    set ("mix2_trim", 24.0f);
    set ("master_ceiling", -3.0f);
    EXPECT (rig.run (1.0).getMagnitude (0, 48000) <= 0.7080f, "le limiteur laisse passer");
}

void playsTheSong()
{
    Rig rig;
    rig.clickSound();
    rig.tempo (120.0);
    auto& studio = rig.studio();
    rig.trig (0, 15, 0);                 // A: one hit per bar
    for (int step : { 0, 8 })
        rig.trig (1, 15, step);          // B: two hits
    studio.loadLoop (0, writeLoop ("fond 120bpm.wav", 2.0, 250.0));
    EXPECT (studio.insertBlock (0, 0, 1) && studio.insertBlock (1, 1, 1) && studio.insertBlock (0, 2, 1), "blocs");
    studio.toggleCut (1, 0);             // no loop in the second block
    studio.setArranging (true);
    studio.play (true);
    auto audio = rig.run (7.0);
    EXPECT (level (audio, 1.0, 1.8) > 0.05, "bloc 1 muet");
    EXPECT (level (audio, 2.2, 2.9) < 0.001, "bloc 2 : la boucle n'est pas coupee %g", level (audio, 2.2, 2.9));
    EXPECT (std::abs (firstSound (audio, 2.5) - 3.0) < 0.012, "bloc 2, second coup : %g", firstSound (audio, 2.5));
    EXPECT (level (audio, 4.2, 5.8) > 0.05, "bloc 3 muet");
    EXPECT (level (audio, 6.5, 7.0) < 1e-4 && ! studio.isPlaying(), "la fin ne s'arrete pas");

    // A variation never touches the pattern it comes from.
    const int copy = studio.repeatBlock (0, true);
    EXPECT (copy == 1 && studio.song().count == 4, "%d %d", copy, studio.song().count);
    const int slot = studio.song().blocks[1].pattern;
    EXPECT (slot >= lab::MainSequences && studio.patternLabel (slot) == "A2", "%s", studio.patternLabel (slot).toRawUTF8());
    rig.trig (slot, 15, 4);
    EXPECT (! studio.patternUses (0, 1) && ! rig.project().patterns[0].tracks[15].steps[4].trig, "l'original a change");
    const int again = studio.repeatBlock (0, false);
    EXPECT (studio.song().blocks[static_cast<size_t> (again)].pattern == 0, "reutiliser copie");
    studio.undoSong();
    EXPECT (studio.song().count == 4, "annuler : %d", studio.song().count);

    // Start inside the song, and stay on one block.
    studio.seekSong (32.0);
    studio.setLoopBlock (2);
    studio.play (true);
    rig.run (5.0);
    EXPECT (studio.isPlaying() && studio.getPlayingBlock() == 2, "bloc %d", studio.getPlayingBlock());
    EXPECT (studio.getSongSteps() >= 32.0 && studio.getSongSteps() < 48.0, "%g", studio.getSongSteps());
    studio.setLoopBlock (-1);
    studio.play (false);
    rig.run (0.1);

    // Moving, resizing, splitting, removing.
    studio.setBlockBars (0, 8);
    EXPECT (studio.splitBlock (0, 3) && studio.song().blocks[0].bars == 3 && studio.song().blocks[1].bars == 5, "scinder");
    EXPECT (studio.moveBlock (0, 2) == 1 && studio.song().blocks[0].bars == 5, "deplacer");
    const int count = studio.song().count;
    studio.removeBlock (0);
    EXPECT (studio.song().count == count - 1, "supprimer");
}

void longCurves()
{
    Rig rig;
    rig.tempo (120.0);
    auto& studio = rig.studio();
    studio.loadLoop (0, writeLoop ("fond 120bpm.wav", 2.0, 250.0));
    studio.insertBlock (0, 0, 4);
    anks::kinetakt::LongCurve curve;
    curve.target = anks::kinetakt::targetLevel + 1;
    curve.count = 2;
    curve.points[0] = { 0.0f, 0.0f };
    curve.points[1] = { 64.0f, 0.7f };
    studio.setLongCurve (0, curve, true);
    curve.target = static_cast<int16_t> (anks::kinetakt::targetPadX);
    studio.setLongCurve (1, curve, true);
    studio.setArranging (true);
    studio.play (true);
    float middle = 0.0f;
    const auto audio = rig.run (7.9, 512, [&] (double t) { if (t > 4.0 && t < 4.02) middle = rig.synth.getPlayedPad().x; });
    EXPECT (level (audio, 1.0, 1.5) * 4.0 < level (audio, 6.0, 6.5), "%g %g", level (audio, 1.0, 1.5), level (audio, 6.0, 6.5));
    EXPECT (std::abs (middle - 0.35f) < 0.01f, "pad %g", static_cast<double> (middle));
}

void exportsTheSong()
{
    Rig rig;
    rig.clickSound();
    auto& studio = rig.studio();
    rig.tempo (125.0);
    for (int step : { 0, 4, 8, 12 })
        rig.trig (0, 15, step);
    studio.loadLoop (0, writeLoop ("nappe 125bpm.wav", 7.68, 180.0));
    for (int bars : { 25, 40, 35, 25 })          // 125 bars at 125 = 240 s
        EXPECT (studio.insertBlock (0, 99, bars), "bloc");
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("swarm-studio-test/morceau.wav");
    EXPECT (studio.startExport (file).isEmpty(), "refus");
    const auto started = juce::Time::getMillisecondCounterHiRes();
    while (studio.isExporting() && juce::Time::getMillisecondCounterHiRes() - started < 300000.0)
    {
        juce::Thread::sleep (20);
        studio.service();
    }
    std::printf ("export de 240 s en %.1f s : %s\n", (juce::Time::getMillisecondCounterHiRes() - started) / 1000.0, studio.takeExportMessage().toRawUTF8());
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (new juce::FileInputStream (file), true));
    EXPECT (reader != nullptr, "pas de fichier");
    if (reader == nullptr)
        return;
    const double seconds = static_cast<double> (reader->lengthInSamples) / reader->sampleRate;
    EXPECT (seconds >= 240.0 && seconds < 242.0 && reader->bitsPerSample == 24, "%g s", seconds);
    Buffer end (2, 48000 * 4);
    reader->read (&end, 0, end.getNumSamples(), 48000 * 238, true, true);
    EXPECT (level (end, 0.5, 1.9) > 0.05 && level (end, 2.6, 3.9) < 1e-3, "%g %g", level (end, 0.5, 1.9), level (end, 2.6, 3.9));
}

void remembersEverything()
{
    Rig a;
    a.clickSound();
    a.tempo (131.0);
    a.trig (3, 15, 7);
    a.studio().loadLoop (2, writeLoop ("m 120bpm.wav", 2.2, 200.0));
    a.studio().insertBlock (3, 0, 6);
    a.studio().repeatBlock (0, true);
    a.studio().renamePattern (3, juce::String::fromUTF8 ("Matière"));
    a.studio().setKnobTarget (4, 17);
    a.studio().setPlayMode (2, 2);
    auto* fader = a.studio().parameters.getParameter ("mix3_level");
    fader->setValueNotifyingHost (fader->convertTo0to1 (-9.0f));
    juce::MemoryBlock state;
    a.synth.getStateInformation (state);
    std::printf ("projet avec une boucle : %d Ko\n", static_cast<int> (state.getSize() / 1024));
    Rig b;
    b.synth.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    auto& s = b.studio();
    EXPECT (b.synth.motion.getTempo() == 131.0f, "tempo %g", static_cast<double> (b.synth.motion.getTempo()));
    EXPECT (b.project().patterns[3].tracks[15].steps[7].trig && s.song().count == 2 && s.song().blocks[0].bars == 6, "pas ou blocs perdus");
    EXPECT (s.patternTitle (3) == juce::String::fromUTF8 ("Matière"), "%s", s.patternTitle (3).toRawUTF8());
    EXPECT (s.hasLoop (2) && s.getTrackName (2) == "m 120bpm" && s.getLoop (2)->fit.beats == 4.0 && s.getLoop (2)->fit.trimmed, "boucle perdue");
    EXPECT (s.getPlayMode (2) == 2 && b.project().knobTargets[4] == 17, "reglages perdus");
    EXPECT (std::abs (s.parameters.getRawParameterValue ("mix3_level")->load() + 9.0f) < 0.01f, "fader perdu");
    if (s.hasLoop (2))
    {
        const auto &x = *a.studio().getLoop (2)->sample(), &y = *s.getLoop (2)->sample();
        float worst = x.mono.size() == y.mono.size() ? 0.0f : 1.0f;
        for (size_t i = 0; i < std::min (x.mono.size(), y.mono.size()); ++i)
            worst = std::max (worst, std::abs (x.mono[i] - y.mono[i]));
        EXPECT (worst < 1e-6f, "%g", static_cast<double> (worst));
    }

    // Changing the sound leaves the song, the mixer and the tempo alone.
    b.synth.loadFactoryPreset (9);
    b.synth.undoSound();
    EXPECT (b.synth.motion.getTempo() == 131.0f && s.song().count == 2 && s.hasLoop (2), "le preset a touche au projet");

    // A project of 0.14.0 opens with an empty studio.
    juce::MemoryBlock old;
    a.synth.getSoundState (old);
    b.synth.setStateInformation (old.getData(), static_cast<int> (old.getSize()));
    EXPECT (s.isEmpty() && b.synth.getSoundName() == a.synth.getSoundName(), "ancien projet");

    // Damaged data never crashes.
    for (size_t cut : { size_t { 9 }, size_t { 200 }, state.getSize() / 2, state.getSize() - 3 })
    {
        Rig c;
        c.synth.setStateInformation (state.getData(), static_cast<int> (cut));
        c.run (0.05);
    }
}

void holdsUnderPressure()
{
    // Fifteen stretched loops with dense steps, SWARM on top: no invalid value, reasonable load.
    Rig rig;
    rig.synth.loadFactoryPreset (3);
    rig.tempo (137.0);
    const auto file = writeLoop ("charge 100bpm.wav", 4.8, 440.0, 0.3);
    for (int t = 0; t < 15; ++t)
    {
        rig.studio().loadLoop (t, file);
        if (t % 2 == 1)
            for (int step = 0; step < 16; ++step)
                rig.trig (0, t, step);
    }
    for (int step = 0; step < 16; step += 2)
        rig.trig (0, 15, step, 4);
    rig.studio().play (true);
    const auto started = juce::Time::getMillisecondCounterHiRes();
    const auto audio = rig.run (10.0);
    const double load = (juce::Time::getMillisecondCounterHiRes() - started) / 100.0;
    bool valid = true;
    for (int i = 0; i < audio.getNumSamples(); ++i)
        valid = valid && std::isfinite (audio.getSample (0, i)) && std::abs (audio.getSample (0, i)) <= 1.0f;
    std::printf ("15 boucles + SWARM : %.1f %% d'un coeur\n", load);
    EXPECT (valid, "valeur invalide ou trop forte");
}

struct FakeHost final : juce::AudioPlayHead
{
    double beat = 0.0, bpm = 120.0;
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition (beat);
        info.setIsPlaying (playing);
        return info;
    }
};

void followsTheHost()
{
    Rig rig;
    rig.clickSound();
    FakeHost host;
    rig.synth.setPlayHead (&host);
    rig.synth.motion.setTempo (90.0f, true);
    for (int step : { 0, 8 })
        rig.trig (0, 15, step);
    const auto play = [&] (double seconds) { return rig.run (seconds, 480, [&] (double) { if (host.playing) host.beat += 480.0 / rate * host.bpm / 60.0; }); };
    EXPECT (level (play (0.5), 0.0, 0.5) < 1e-5, "joue sans l'hote");
    host.beat = 6.0; // in the middle of the second bar
    host.playing = true;
    auto audio = play (3.0); // next hits: beats 6 (now), 8, 10
    for (double at : { 1.0, 2.0 })
        EXPECT (std::abs (firstSound (audio, at - 0.06) - at) < 0.012, "attendu %.2f trouve %.4f", at, firstSound (audio, at - 0.06));
    host.beat = 17.0; // the host jumps: the next hit is on beat 18
    audio = play (1.0);
    EXPECT (std::abs (firstSound (audio, 0.3) - 0.5) < 0.012, "apres un saut : %.4f", firstSound (audio, 0.3));
    host.bpm = 60.0;
    host.beat = 20.0;
    audio = play (3.0);
    EXPECT (std::abs (firstSound (audio, 1.5) - 2.0) < 0.012, "nouveau tempo : %.4f", firstSound (audio, 1.5));
    host.playing = false;
    play (0.4);
    EXPECT (! rig.studio().isPlaying(), "continue sans l'hote");

    // Song under the host, from the middle.
    host.bpm = 120.0;
    rig.studio().insertBlock (0, 0, 2);
    rig.studio().insertBlock (1, 1, 2);
    rig.studio().setArranging (true);
    host.beat = 9.0;
    host.playing = true;
    play (0.5);
    EXPECT (rig.studio().getPlayingBlock() == 1, "bloc %d", rig.studio().getPlayingBlock());
    host.beat = 0.0;
    play (0.5);
    EXPECT (rig.studio().getPlayingBlock() == 0, "bloc %d", rig.studio().getPlayingBlock());
    host.beat = 40.0; // past the end
    play (0.5);
    host.beat = 0.0;
    play (0.5);
    EXPECT (rig.studio().getPlayingBlock() == 0, "ne reprend pas apres la fin : %d", rig.studio().getPlayingBlock());
    rig.synth.setPlayHead (nullptr);
}

juce::Component* find (juce::Component& parent, const juce::String& id)
{
    if (parent.getComponentID() == id)
        return &parent;
    for (auto* child : parent.getChildren())
        if (auto* found = find (*child, id))
            return found;
    return nullptr;
}

void worksWithTheMouse()
{
    Rig rig;
    rig.tempo (125.0);
    rig.studio().loadLoop (0, writeLoop ("fond 125bpm.wav", 7.68, 250.0));
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.synth.createEditor());
    const auto click = [&] (const char* id)
    {
        auto* button = dynamic_cast<juce::Button*> (find (*editor, id));
        EXPECT (button != nullptr && button->isEnabled(), "bouton %s", id);
        if (button != nullptr && button->onClick)
            button->onClick();
    };
    click ("place-song");
    auto* page = find (*editor, "song-page");
    EXPECT (page != nullptr && page->isVisible(), "page absente");
    if (page == nullptr)
        return;
    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto drag = [&] (juce::Point<float> from, juce::Point<float> to, int clicks = 1, bool right = false)
    {
        const juce::ModifierKeys keys (right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier);
        const auto event = [&] (juce::Point<float> at) { return juce::MouseEvent (source, at, keys, 0, 0, 0, 0, 0, page, page, {}, from, {}, clicks, at != from); };
        page->mouseDown (event (from));
        if (to != from)
        {
            page->mouseDrag (event ((from + to) * 0.5f));
            page->mouseDrag (event (to));
        }
        page->mouseUp (event (to));
        click ("place-song");
    };
    const auto& song = rig.studio().song();
    const auto key = [] (int i) { return juce::Point<float> (188.0f + i * 31.0f + 12.0f, 624.0f); };
    drag (key (0), key (0));                      // click: placed at the end
    EXPECT (song.count == 1 && song.blocks[0].pattern == 0 && song.blocks[0].bars == 4, "%d", song.count);
    drag (key (1), { 1000.0f, 80.0f });           // dragged after
    drag (key (2), { 190.0f, 80.0f });            // dragged before
    EXPECT (song.count == 3 && song.blocks[0].pattern == 2 && song.blocks[1].pattern == 0 && song.blocks[2].pattern == 1, "ordre");
    EXPECT (rig.studio().isArranging(), "MORCEAU pas allume");
    const auto x = [&] (double bar) { return static_cast<float> (188.0 + bar * 16.0 * 1080.0 / std::max (128.0, song.length() * 1.02 + 8.0)); };
    drag ({ x (12.0) - 1.0f, 80.0f }, { x (16.0), 80.0f }); // stretch the last block
    EXPECT (song.blocks[2].bars == 8, "%d", song.blocks[2].bars);
    drag ({ x (2.0), 80.0f }, { x (15.8), 80.0f }); // move the first one to the end
    EXPECT (song.blocks[2].pattern == 2, "deplacer a la souris");
    drag ({ x (1.0), 146.0f }, { x (1.0), 146.0f }, 1, true); // right click: cut the loop in the first block
    EXPECT ((song.blocks[0].cuts & 1) != 0, "couper a la souris");
    click ("undo-sound");
    EXPECT ((song.blocks[0].cuts & 1) == 0, "annuler");
    click ("vary-block");
    click ("place-song");
    EXPECT (song.count == 4 && song.blocks[1].pattern >= lab::MainSequences, "variation");
    EXPECT (rig.studio().patternLabel (song.blocks[1].pattern) == "A2", "%s", rig.studio().patternLabel (song.blocks[1].pattern).toRawUTF8());
    drag ({ x (5.0), 80.0f }, { x (5.0), 80.0f }, 2); // double click opens the steps of the block
    EXPECT (rig.project().sequence == song.blocks[1].pattern, "Kinetakt pas ouvert sur la variation");

    // A step laid with the mouse, then taken back.
    click ("place-sequencer");
    auto* steps = find (*editor, "sequencer-page");
    const auto wasOn = rig.project().patterns[static_cast<size_t> (rig.project().sequence)].tracks[15].steps[0].trig;
    const auto isOn = [&] { return rig.project().patterns[static_cast<size_t> (rig.project().sequence)].tracks[15].steps[0].trig; };
    const juce::Point<float> firstKey (308.0f, 530.0f);
    const juce::MouseEvent press (source, firstKey, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0, steps, steps, {}, firstKey, {}, 1, false);
    steps->mouseDown (press);
    steps->mouseUp (press);
    click ("place-sequencer");
    EXPECT (isOn() != wasOn, "le pas n'est pas pose");
    click ("undo-sound");
    EXPECT (isOn() == wasOn, "le pas n'est pas annule");

    // Every page opens, draws and closes without a sound playing.
    for (const char* place : { "place-synth", "place-sequencer", "place-mixer", "show-loops", "master-settings", "place-song", "place-synth" })
    {
        click (place);
        editor->createComponentSnapshot (editor->getLocalBounds());
    }
    // Nothing sticks out of its page.
    for (const char* id : { "mixer-page", "song-page", "loop-browser", "master-panel" })
        if (auto* parent = find (*editor, id))
            for (auto* child : parent->getChildren())
                EXPECT (parent->getLocalBounds().contains (child->getBounds()) || ! child->isVisible(), "%s deborde de %s", child->getName().toRawUTF8(), id);
}

void survivesEditingWhilePlaying()
{
    // A real audio thread plays while everything is changed at random.
    Rig rig;
    rig.synth.loadFactoryPreset (3);
    rig.tempo (150.0);
    const auto a = writeLoop ("un 100bpm.wav", 2.4, 200.0), b = writeLoop ("deux 140bpm.wav", 1.8, 300.0);
    struct Player final : juce::Thread
    {
        explicit Player (Rig& r) : juce::Thread ("audio"), rig (r) {}
        void run() override
        {
            Buffer audio (2, 256);
            juce::MidiBuffer midi;
            juce::Random random (5);
            while (! threadShouldExit())
            {
                midi.clear();
                if (random.nextInt (9) == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 40 + random.nextInt (20), 0.7f), random.nextInt (256));
                if (random.nextInt (9) == 0)
                    midi.addEvent (juce::MidiMessage::allNotesOff (1), 3);
                {
                    const juce::ScopedLock lock (rig.synth.getCallbackLock());
                    rig.synth.processBlock (audio, midi);
                }
                for (int i = 0; i < 256; ++i)
                    valid = valid && std::isfinite (audio.getSample (0, i)) && std::abs (audio.getSample (0, i)) <= 1.0f;
                ++blocks;
            }
        }
        Rig& rig;
        std::atomic<bool> valid { true };
        std::atomic<int> blocks { 0 };
    } player (rig);
    player.startThread();
    auto& s = rig.studio();
    juce::Random random (11);
    juce::MemoryBlock saved;
    for (int i = 0; i < 1500; ++i)
    {
        const int t = random.nextInt (15);
        switch (random.nextInt (19))
        {
            case 0: s.loadLoop (t, random.nextBool() ? a : b); break;
            case 1: s.clearLoop (t); break;
            case 2: s.play (random.nextInt (4) != 0); break;
            case 3: rig.trig (random.nextInt (4), random.nextInt (16), random.nextInt (16), 1 + random.nextInt (4)); break;
            case 4: s.insertBlock (random.nextInt (4), random.nextInt (6), 1 + random.nextInt (3)); break;
            case 5: s.removeBlock (random.nextInt (8)); break;
            case 6: s.moveBlock (random.nextInt (6), random.nextInt (6)); break;
            case 7: s.repeatBlock (random.nextInt (6), random.nextBool()); break;
            case 8: s.toggleCut (random.nextInt (6), random.nextInt (16)); break;
            case 9: s.setArranging (random.nextBool()); break;
            case 10: s.startBounce (1, s.firstFreeTrack(), false); break;
            case 11: s.recall (t); break;
            case 12: s.leaveRecall(); break;
            case 13: s.startPreview (random.nextBool() ? a : b); break;
            case 14: s.stopPreview(); break;
            case 15: s.setLoopBeats (t, 1 << random.nextInt (5), random.nextBool()); break;
            case 16: rig.synth.loadFactoryPreset (random.nextInt (41)); break;
            case 17: if (i % 40 == 0) rig.synth.getStateInformation (saved); else rig.tempo (80.0 + random.nextInt (90)); break;
            case 18: if (i % 60 == 0 && saved.getSize() > 0) rig.synth.setStateInformation (saved.getData(), static_cast<int> (saved.getSize())); else s.undoSong(); break;
            default: break;
        }
        s.service();
        if (i % 3 == 0)
            juce::Thread::sleep (1);
    }
    player.stopThread (4000);
    EXPECT (player.valid.load(), "valeur invalide");
    EXPECT (player.blocks.load() > 200, "%d blocs", player.blocks.load());
}
}

int main()
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const std::pair<const char*, void (*)()> tests[] {
        { "mixeur au repos", quietWhenUnused }, { "pas a l'heure", stepsArriveOnTime }, { "pas et pad", stepsMoveThePad },
        { "tempo trouve", findsTheTempo }, { "boucles calees", loopsFollowTheTempo }, { "boucles en attente", loopsWaitForTheirTurn },
        { "pre-ecoute", previewsInTempo }, { "bounce", bouncesInPlace }, { "mixage", mixes }, { "morceau", playsTheSong },
        { "courbes longues", longCurves }, { "export", exportsTheSong }, { "memoire", remembersEverything }, { "charge", holdsUnderPressure },
        { "tempo d'Ableton", followsTheHost }, { "souris", worksWithTheMouse }, { "tout a la fois", survivesEditingWhilePlaying } };
    for (const auto& [name, test] : tests)
    {
        const int before = failures;
        test();
        std::printf ("%-22s %s\n", name, failures == before ? "ok" : "ECHEC");
        std::fflush (stdout);
    }
    return failures == 0 ? 0 : 1;
}
