#include "Studio.h"
#include "PluginProcessor.h"
#include <limits>

namespace
{
using namespace anks::kinetakt;
constexpr int liveOrigin = 1000000100;
constexpr double silence = -60.0;

juce::String text (const char* value) { return juce::String::fromUTF8 (value); }
double gainOf (double decibels) noexcept { return decibels <= silence + 0.05 ? 0.0 : std::pow (10.0, decibels / 20.0); }

juce::NormalisableRange<float> levelRange()
{
    juce::NormalisableRange<float> range (static_cast<float> (silence), 12.0f);
    range.setSkewForCentre (-12.0f);
    return range;
}
}

// Renders the song with a second, silent instrument, so that nothing heard is disturbed.
class Studio::Export final : public juce::Thread
{
public:
    Export (const juce::MemoryBlock& state, const juce::File& destination, double sampleRate)
        : juce::Thread ("SWARM export"), file (destination), rate (sampleRate), copy (std::make_unique<SwarmProcessor>())
    {
        copy->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        copy->motion.setTempo (copy->motion.getTempo(), false);
        copy->setNonRealtime (true);
        copy->setRateAndBufferSizeDetails (rate, blockSize);
        copy->prepareToPlay (rate, blockSize);
        steps = copy->studio.song().length();
        copy->studio.setLoopBlock (-1);
        copy->studio.setArranging (true);
        copy->studio.seekSong (0.0);
        copy->studio.play (true);
    }
    ~Export() override { stopThread (10000); }

    std::atomic<float> progress { 0.0f };
    std::atomic<bool> done { false };
    juce::String result; // read once done is true

    void run() override
    {
        result = render();
        if (result.isNotEmpty())
            file.deleteFile();
        done.store (true, std::memory_order_release);
    }

private:
    juce::String render()
    {
        file.deleteFile();
        auto stream = file.createOutputStream();
        if (stream == nullptr)
            return text ("Écriture impossible à cet endroit.");
        juce::WavAudioFormat format;
        std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.get(), rate, 2, 24, {}, 0));
        if (writer == nullptr)
            return text ("Écriture impossible à cet endroit.");
        stream.release();
        juce::AudioBuffer<float> audio (2, blockSize);
        juce::MidiBuffer midi;
        const auto expected = static_cast<juce::int64> (std::llround (steps * 15.0 * rate / copy->motion.getTempo()));
        const auto longest = expected + static_cast<juce::int64> (rate * 12.0);
        int quiet = 0;
        for (juce::int64 at = 0; at < longest; at += blockSize)
        {
            if (threadShouldExit())
                return text ("Export annulé.");
            copy->processBlock (audio, midi);
            if (! writer->writeFromAudioSampleBuffer (audio, 0, blockSize))
                return text ("Plus de place sur le disque.");
            progress.store (static_cast<float> (std::min (1.0, static_cast<double> (at) / static_cast<double> (std::max<juce::int64> (1, expected)))));
            // After the last block the tails ring out, then the file ends.
            quiet = at > expected && audio.getMagnitude (0, blockSize) < 0.0001f ? quiet + blockSize : 0;
            if (quiet > rate * 0.25)
                break;
        }
        return {};
    }
    static constexpr int blockSize = 512;
    juce::File file;
    double rate, steps = 0.0;
    std::unique_ptr<SwarmProcessor> copy;
};

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout Studio::makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto add = [&layout] (const juce::String& id, const juce::String& name, juce::NormalisableRange<float> range, float initial)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, initial));
    };
    const auto flag = [&layout] (const juce::String& id, const juce::String& name, bool initial)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, initial));
    };
    for (int i = 0; i < stripCount; ++i)
    {
        const auto name = "Mix " + (i == 0 ? juce::String ("SWARM") : i == masterStrip ? juce::String ("Master") : juce::String (i)) + " / ";
        add (stripId (i, "level"), name + "Volume", levelRange(), 0.0f);
        add (stripId (i, "trim"), name + text ("Entrée"), { -24.0f, 24.0f }, 0.0f);
        add (stripId (i, "bass"), name + "Grave", { -12.0f, 12.0f }, 0.0f);
        add (stripId (i, "mid"), name + text ("Médium"), { -12.0f, 12.0f }, 0.0f);
        add (stripId (i, "high"), name + "Aigu", { -12.0f, 12.0f }, 0.0f);
        if (i == masterStrip)
            continue;
        add (stripId (i, "pan"), name + "Place", { -1.0f, 1.0f }, 0.0f);
        flag (stripId (i, "mute"), name + "Muet", false);
        flag (stripId (i, "solo"), name + "Solo", false);
        if (i > 0)
            flag (stripId (i, "run"), name + "Lecture", true);
    }
    const auto skewed = [] (float low, float high, float centre)
    {
        juce::NormalisableRange<float> range (low, high);
        range.setSkewForCentre (centre);
        return range;
    };
    flag ("master_comp", "Master / Compresseur", false);
    add ("master_threshold", "Master / Seuil", { -60.0f, 0.0f }, -18.0f);
    add ("master_ratio", "Master / Rapport", skewed (1.0f, 20.0f, 4.0f), 3.0f);
    add ("master_attack", "Master / Attaque", skewed (0.1f, 100.0f, 10.0f), 10.0f);
    add ("master_release", "Master / Retour", skewed (10.0f, 1000.0f, 150.0f), 150.0f);
    add ("master_makeup", "Master / Rattrapage", { -12.0f, 24.0f }, 0.0f);
    add ("master_mix", "Master / Dosage", { 0.0f, 1.0f }, 1.0f);
    add ("master_sidechain", text ("Master / Grave ignoré"), { 0.0f, 300.0f }, 20.0f);
    flag ("master_limit", "Master / Limiteur", true);
    add ("master_push", "Master / Pousser", { -12.0f, 12.0f }, 0.0f);
    add ("master_ceiling", "Master / Plafond", { -12.0f, -0.1f }, -0.3f);
    add ("master_recovery", "Master / Retour limiteur", skewed (5.0f, 1000.0f, 100.0f), 100.0f);
    return layout;
}

Studio::Studio (SwarmProcessor& processor)
    : parameters (processor, nullptr, "Mix", makeLayout()), owner (processor)
{
    for (int i = 0; i < stripCount; ++i)
    {
        const auto read = [this, i] (const char* field) { return parameters.getRawParameterValue (stripId (i, field)); };
        strips[static_cast<size_t> (i)] = { read ("level"), read ("pan"), read ("mute"), read ("solo"), read ("trim"), read ("bass"), read ("mid"), read ("high"), read ("run") };
    }
    const auto read = [this] (const char* id) { return parameters.getRawParameterValue (id); };
    masterValues = { read ("master_comp"), read ("master_limit"), read ("master_threshold"), read ("master_ratio"), read ("master_attack"), read ("master_release"),
                     read ("master_makeup"), read ("master_mix"), read ("master_sidechain"), read ("master_push"), read ("master_ceiling"), read ("master_recovery") };
    for (auto& head : heads)
        head.store (-1);
    clearKnobs();
    live = &exchange.read();

    sequence.changed = [this] { exchange.publish (project()); };
    sequence.command = [this] (int action, int track, double amount) { command (action, track, amount); };
    sequence.feedback = [this] (lab::Snapshot& snapshot) { feedback (snapshot); };
    sequence.file = [this] (int track, const std::string& path, std::string& error)
    {
        const juce::File file (juce::String::fromUTF8 (path.c_str()));
        if (track == -1)
            return owner.saveProject (file);
        if (track == -2)
            return owner.loadProject (file);
        error = (track == -3 ? startPreview (file)
                             : track < trackCount ? loadLoop (track, file) : text ("La piste 16 joue SWARM.")).toStdString();
        return error.empty();
    };
    sequence.patternLabel = [this] (int pattern) { return patternLabel (pattern).toStdString(); };
    sequence.macroLabel = [this] (int knob) { return targetName (project().knobTargets[static_cast<size_t> (knob)]).toStdString(); };
    for (size_t i = 0; i < fieldNames.size(); ++i)
        fieldNames[i] = SwarmProcessor::patchParameterIds[i];
    clear();
    startTimerHz (20);
}

Studio::~Studio()
{
    stopTimer();
    exporting.reset();
}

void Studio::clear()
{
    leaveRecall();
    cancelBounce();
    play (false);
    stopPreview();
    for (int i = 0; i < trackCount; ++i)
        clearLoop (i);
    auto& p = edit();
    const auto selection = p.selection, seek = p.seek;
    p = *std::make_unique<Project>(); // too large for the stack
    p.enabled = true;
    p.selection = selection + 1;
    p.seek = seek + 1;
    // The first knobs already move something: a step can hit or rub the morph pad.
    const auto field = [] (const char* id) { return static_cast<int16_t> (SwarmProcessor::fieldIndex (id)); };
    p.knobTargets = { static_cast<int16_t> (targetPadX), static_cast<int16_t> (targetPadY), field ("cutoff"), field ("resonance"),
                      field ("drive"), field ("metalMix"), field ("plateMix"), field ("reverbMix") };
    for (auto* parameter : owner.getParameters())
        if (auto* named = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter))
            if ((named->paramID.startsWith ("mix") && named->paramID.containsChar ('_')) || named->paramID.startsWith ("master_"))
                parameter->setValueNotifyingHost (parameter->getDefaultValue());
    songHistory.clear();
    muteAfterBounce.store (true);
    songEdited();
}

bool Studio::isEmpty() const
{
    for (const auto& loop : loops)
        if (loop != nullptr)
            return false;
    if (song().count > 0)
        return false;
    for (int i = 0; i < lab::Sequences; ++i)
        for (int t = 0; t < 16; ++t)
            if (patternUses (i, t))
                return false;
    return true;
}

void Studio::setParameter (const juce::String& id, float amount)
{
    if (auto* parameter = parameters.getParameter (id))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (amount));
        parameter->endChangeGesture();
    }
}

//============================================================================== transport
void Studio::play (bool shouldPlay)
{
    if (shouldPlay)
    {
        finished.store (false);
        if (project().arranging)
        {
            ++edit().seek;
            publish();
        }
    }
    else if (capture.busy() && wantsPlay.load())
        cancelBounce();
    wantsPlay.store (shouldPlay, std::memory_order_relaxed);
}

void Studio::setArranging (bool shouldArrange)
{
    auto& p = edit();
    if (p.arranging == shouldArrange)
        return;
    p.arranging = shouldArrange;
    ++p.selection;
    ++p.seek;
    publish();
}

void Studio::seekSong (double steps)
{
    auto& p = edit();
    p.startAt = juce::jlimit (0.0, std::max (0.0, song().length() - 1.0), steps);
    ++p.seek;
    if (! wantsPlay.load())
        shownSteps.store (p.startAt);
    publish();
}

void Studio::command (int action, int track, double amount)
{
    switch (action)
    {
        case 0: play (amount > 0.5); break;
        case 1: owner.motion.setTempo (static_cast<float> (amount), owner.motion.followsHost()); break;
        case 2:
        case 3:
        {
            Event note;
            note.track = juce::jlimit (0, 15, track);
            note.note = static_cast<int> (amount) / 128;
            note.velocity = static_cast<int> (amount) % 128;
            if (note.note == 128)
                note.note = track == synthTrack ? project().patterns[static_cast<size_t> (project().sequence)].tracks[synthTrack].defaultNote : 60;
            note.origin = liveOrigin + note.track * 128 + note.note;
            note.kind = action == 2 ? Kind::On : Kind::Off;
            liveNotes.put (note);
            break;
        }
        case 4: stopPreview(); break;
        case 6: setParameter (stripId (track == synthTrack ? 0 : track + 1, "mute"), amount > 0.5 ? 1.0f : 0.0f); break;
        case 7: setParameter (stripId (track == synthTrack ? 0 : track + 1, "solo"), amount > 0.5 ? 1.0f : 0.0f); break;
        default: break; // 5: a knob of track 16 was turned; the published pattern already carries it.
    }
}

void Studio::feedback (lab::Snapshot& s)
{
    auto& p = edit();
    s.playing = isPlaying() || wantsPlay.load();
    s.tempo = getTempo();
    s.hostSync = owner.motion.followsHost();
    s.songPlaying = p.arranging;
    if (s.playing && ! p.arranging && p.selection == seenSelection.load())
    {
        const int now = shownPattern.load();
        const bool changed = p.sequence != now || p.queued == now;
        s.sequence = p.sequence = now;
        if (p.queued == now)
            p.queued = s.queuedSequence = -1;
        if (changed)
            publish();
    }
    const bool visible = isPlaying() && shownPattern.load() == p.sequence;
    for (int t = 0; t < 16; ++t)
    {
        const auto index = static_cast<size_t> (t);
        s.trigPlayStep[index] = visible ? heads[index].load() : -1;
        const int strip = t == synthTrack ? 0 : t + 1;
        const bool mute = value (stripId (strip, "mute")) > 0.5f, solo = value (stripId (strip, "solo")) > 0.5f;
        s.sequences[static_cast<size_t> (p.sequence)].tracks[index].mute = mute;
        s.sequences[static_cast<size_t> (p.sequence)].tracks[index].solo = solo;
        if (t == synthTrack)
        {
            s.names[index] = "SWARM";
            continue;
        }
        const auto* loop = getLoop (t);
        const auto* sample = loop == nullptr ? nullptr : loop->sample();
        s.names[index] = getTrackName (t).toStdString();
        s.paths[index] = sample == nullptr ? std::string() : s.names[index];
        s.durations[index] = sample == nullptr ? 0.0 : static_cast<double> (sample->mono.size()) / sample->rate;
        if (drawnWaves[index] == sample)
            continue;
        drawnWaves[index] = sample;
        s.waveforms[index].clear();
        if (sample == nullptr || sample->mono.empty())
            continue;
        s.waveforms[index].resize (512);
        const size_t count = sample->mono.size();
        for (size_t point = 0; point < 512; ++point)
        {
            const size_t first = point * count / 512, last = std::min (count, std::max (first + 1, (point + 1) * count / 512));
            float peak = 0.0f;
            for (size_t frame = first; frame < last; ++frame)
                peak = std::max (peak, std::abs (sample->mono[frame]));
            s.waveforms[index][point] = peak;
        }
    }
    if (usedRevision != p.revision)
    {
        usedRevision = p.revision;
        for (int i = 0; i < lab::Sequences; ++i)
        {
            bool used = false;
            for (int t = 0; t < 16 && ! used; ++t)
                used = patternUses (i, t);
            usedPatterns[static_cast<size_t> (i)] = used;
        }
    }
    s.patternUsed = usedPatterns;
}

//============================================================================== loops
double Studio::tempoInName (const juce::String& name, bool& certain)
{
    // "125bpm", "125 BPM", "bpm_125", then a lone number that could be a tempo.
    certain = false;
    const auto lower = name.toLowerCase();
    double alone = 0.0;
    for (int i = 0; i < lower.length();)
    {
        if (! juce::CharacterFunctions::isDigit (lower[i]))
        {
            ++i;
            continue;
        }
        int end = i;
        while (end < lower.length() && juce::CharacterFunctions::isDigit (lower[end]))
            ++end;
        int whole = end;
        if (end + 1 < lower.length() && (lower[end] == '.' || lower[end] == ',') && juce::CharacterFunctions::isDigit (lower[end + 1]))
        {
            ++end;
            while (end < lower.length() && juce::CharacterFunctions::isDigit (lower[end]))
                ++end;
        }
        const double number = lower.substring (i, end).replaceCharacter (',', '.').getDoubleValue();
        const auto after = lower.substring (end).trimCharactersAtStart (" _-");
        const auto before = lower.substring (0, i).trimCharactersAtEnd (" _-=");
        if (number >= 40.0 && number <= 300.0)
        {
            if (after.startsWith ("bpm") || before.endsWith ("bpm"))
            {
                certain = true;
                return number;
            }
            const bool freeLeft = i == 0 || ! juce::CharacterFunctions::isLetterOrDigit (lower[i - 1]);
            const bool freeRight = end == lower.length() || ! juce::CharacterFunctions::isLetterOrDigit (lower[end]);
            if (alone == 0.0 && freeLeft && freeRight && whole - i <= 3 && number >= 70.0 && number <= 200.0)
                alone = number;
        }
        i = end;
    }
    return alone;
}

Studio::Fit Studio::analyse (const juce::String& name, const juce::StringPairArray& metadata, const anks::Sample& sample, double projectTempo)
{
    Fit fit;
    const double seconds = static_cast<double> (sample.mono.size()) / sample.rate;
    const auto accept = [&fit, seconds] (double tempo, const juce::String& source)
    {
        const double beats = seconds * tempo / 60.0;
        fit.tempo = tempo;
        fit.source = source;
        const double bars = std::round (beats / 4.0) * 4.0, whole = std::round (beats);
        if (bars >= 4.0 && std::abs (beats - bars) < bars * 0.02)
            fit.beats = bars;
        else if (whole >= 1.0 && std::abs (beats - whole) < 0.04)
            fit.beats = whole;
        else if (beats >= 1.0)
        {
            // The file is longer than its last whole bar: what follows is a tail.
            fit.beats = beats >= 4.0 ? std::floor (beats / 4.0) * 4.0 : std::floor (beats);
            fit.trimmed = true;
        }
        else
            fit.oneShot = true;
    };
    bool certain = false;
    const double named = tempoInName (name, certain);
    if (certain)
    {
        accept (named, text ("nom du fichier"));
        return fit;
    }
    if (metadata["acid one shot"].getIntValue() != 0)
    {
        fit.oneShot = true;
        fit.source = "WAV";
        return fit;
    }
    const double acidTempo = metadata["acid tempo"].getDoubleValue(), acidBeats = metadata["acid beats"].getDoubleValue();
    if (acidTempo >= 40.0 && acidTempo <= 300.0 && acidBeats >= 1.0)
    {
        accept (acidTempo, "WAV");
        return fit;
    }
    if (named > 0.0)
    {
        const double beats = seconds * named / 60.0, bars = std::round (beats / 4.0) * 4.0;
        if (bars >= 4.0 && std::abs (beats - bars) < bars * 0.015)
        {
            accept (named, text ("nom du fichier"));
            return fit;
        }
    }
    // A short sound, or one that dies away, is a hit rather than a loop.
    float peak = 0.0f, tail = 0.0f;
    const size_t count = sample.mono.size(), end = count - std::min (count, static_cast<size_t> (sample.rate * 0.05));
    for (size_t i = 0; i < count; ++i)
    {
        peak = std::max (peak, std::abs (sample.mono[i]));
        if (i >= end)
            tail = std::max (tail, std::abs (sample.mono[i]));
    }
    if (seconds < 0.9 || (seconds < 4.0 && tail < peak * 0.004f))
    {
        fit.oneShot = true;
        fit.source = "son court";
        return fit;
    }
    fit.beats = anks::performance::inferLoopBeats (sample, projectTempo);
    fit.tempo = fit.beats * 60.0 / seconds;
    fit.source = text ("deviné");
    return fit;
}

std::unique_ptr<anks::Sample> Studio::decode (juce::AudioFormatReader& reader)
{
    const auto frames = static_cast<int> (reader.lengthInSamples);
    const int channels = std::min (2, static_cast<int> (reader.numChannels));
    juce::AudioBuffer<float> audio (channels, frames);
    if (! reader.read (&audio, 0, frames, 0, true, channels > 1))
        return nullptr;
    auto sample = std::make_unique<anks::Sample>();
    sample->rate = reader.sampleRate;
    const auto* left = audio.getReadPointer (0);
    const auto* right = audio.getReadPointer (channels - 1);
    sample->mono.resize (static_cast<size_t> (frames));
    const auto clean = [] (float x) { return std::isfinite (x) ? juce::jlimit (-8.0f, 8.0f, x) : 0.0f; };
    if (channels > 1)
    {
        sample->left.resize (static_cast<size_t> (frames));
        sample->right.resize (static_cast<size_t> (frames));
    }
    for (int i = 0; i < frames; ++i)
    {
        const auto index = static_cast<size_t> (i);
        const float a = clean (left[i]), b = clean (right[i]);
        sample->mono[index] = (a + b) * 0.5f;
        if (channels > 1)
        {
            sample->left[index] = a;
            sample->right[index] = b;
        }
    }
    return sample;
}

void Studio::encode (Loop& loop, bool sixteenBits)
{
    const auto& s = *loop.full;
    const bool stereo = s.left.size() == s.mono.size();
    const int frames = static_cast<int> (s.mono.size());
    float peak = 0.0f;
    for (size_t i = 0; i < s.mono.size(); ++i)
        peak = std::max ({ peak, std::abs (s.mono[i]), stereo ? std::abs (s.left[i]) : 0.0f, stereo ? std::abs (s.right[i]) : 0.0f });
    const float* channels[2] { stereo ? s.left.data() : s.mono.data(), stereo ? s.right.data() : nullptr };
    // FLAC keeps every detail in half the space. A bounce above full scale stays in floating point.
    const bool flac = peak <= 0.9999f && s.rate == std::floor (s.rate) && s.rate >= 8000.0 && s.rate <= 192000.0;
    loop.encoded.reset();
    auto stream = std::make_unique<juce::MemoryOutputStream> (loop.encoded, false);
    std::unique_ptr<juce::AudioFormat> format;
    if (flac)
        format = std::make_unique<juce::FlacAudioFormat>();
    else
        format = std::make_unique<juce::WavAudioFormat>();
    std::unique_ptr<juce::AudioFormatWriter> writer (format->createWriterFor (stream.get(), s.rate, stereo ? 2 : 1, flac ? (sixteenBits ? 16 : 24) : 32, {}, 5));
    if (writer == nullptr)
        return;
    stream.release();
    writer->writeFromFloatArrays (channels, stereo ? 2 : 1, frames);
}

void Studio::trim (Loop& loop)
{
    loop.cut.reset();
    if (! loop.fit.trimmed || loop.fit.tempo <= 0.0)
        return;
    const auto& s = *loop.full;
    const auto frames = static_cast<size_t> (std::llround (loop.fit.beats * 60.0 / loop.fit.tempo * s.rate));
    if (frames < 64 || frames >= s.mono.size())
        return;
    const auto shorten = [frames] (const std::vector<float>& v) { return v.size() < frames ? std::vector<float>() : std::vector<float> (v.begin(), v.begin() + static_cast<std::ptrdiff_t> (frames)); };
    loop.cut = std::make_unique<anks::Sample>();
    loop.cut->rate = s.rate;
    loop.cut->mono = shorten (s.mono);
    loop.cut->left = shorten (s.left);
    loop.cut->right = shorten (s.right);
}

std::unique_ptr<Studio::Loop> Studio::readLoop (const juce::File& file, double projectTempo, juce::String& problem)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->sampleRate < 4000.0 || reader->numChannels < 1 || reader->lengthInSamples < 2)
    {
        problem = text ("Ce fichier n'est pas un son lisible. Utilise un WAV ou un AIFF.");
        return nullptr;
    }
    if (static_cast<double> (reader->lengthInSamples) > reader->sampleRate * maximumSeconds)
    {
        problem = "Ce son dure plus de 60 secondes. Coupe-le avant de le charger.";
        return nullptr;
    }
    auto loop = std::make_unique<Loop>();
    loop->full = decode (*reader);
    if (loop->full == nullptr)
    {
        problem = text ("Lecture impossible : le fichier est abîmé.");
        return nullptr;
    }
    loop->name = file.getFileNameWithoutExtension().substring (0, 60);
    loop->fit = analyse (loop->name, reader->metadataValues, *loop->full, projectTempo);
    encode (*loop, reader->bitsPerSample <= 16);
    trim (*loop);
    return loop;
}

juce::String Studio::loadLoop (int track, const juce::File& file)
{
    juce::String problem;
    auto loop = readLoop (file, getTempo(), problem);
    return loop == nullptr ? problem : placeLoop (track, std::move (loop));
}

juce::String Studio::placeLoop (int track, std::unique_ptr<Loop> loop)
{
    if (! juce::isPositiveAndBelow (track, trackCount))
        return "Choisis une piste entre 1 et 15.";
    if (track == recalled)
        return text ("Cette piste est en cours de reprise. Rebounce ou quitte la reprise d'abord.");
    if (capture.busy() && track == captureTrack)
        return "Un bounce va vers cette piste.";
    auto& p = edit();
    auto& settings = p.edits[static_cast<size_t> (track)];
    settings = lab::PadEdit();
    settings.loopSync = ! loop->fit.oneShot;
    settings.samplePlay = lab::SamplePlayType::OneShot;
    settings.sourceBpm = loop->fit.tempo > 0.0 ? loop->fit.tempo : 120.0;
    p.playModes[static_cast<size_t> (track)] = 0;
    auto& place = loops[static_cast<size_t> (track)];
    std::swap (place, loop); // the old sound is freed after the audio thread let go of it
    share (track);
    publish();
    return {};
}

void Studio::share (int track)
{
    const auto* loop = getLoop (track);
    const juce::ScopedLock lock (owner.getCallbackLock());
    lanes[static_cast<size_t> (track)] = loop == nullptr ? Lane() : Lane { loop->sample(), loop->fit.beats, loop->offset, loop->fit.oneShot };
    loopPlayer.set (track, nullptr, false, false);
    ++loopRevision;
}

void Studio::clearLoop (int track)
{
    if (! hasLoop (track) || track == recalled)
        return;
    std::unique_ptr<Loop> old;
    std::swap (old, loops[static_cast<size_t> (track)]);
    share (track);
}

int Studio::firstFreeTrack() const
{
    for (int i = 0; i < trackCount; ++i)
        if (! hasLoop (i))
            return i;
    return -1;
}

juce::String Studio::getTrackName (int track) const
{
    return hasLoop (track) ? loops[static_cast<size_t> (track)]->name : juce::String ("vide");
}

void Studio::setLoopBeats (int track, double beats, bool wholeFile)
{
    if (! hasLoop (track))
        return;
    auto& loop = *loops[static_cast<size_t> (track)];
    beats = juce::jlimit (0.25, 512.0, beats);
    std::unique_ptr<anks::Sample> old;
    if (wholeFile)
    {
        std::swap (old, loop.cut);
        loop.fit.trimmed = false;
    }
    loop.fit.beats = beats;
    const auto* sample = loop.sample();
    loop.fit.tempo = beats * 60.0 * sample->rate / static_cast<double> (sample->mono.size());
    loop.fit.source = "choisi";
    loop.fit.oneShot = false;
    loop.offset = std::fmod (loop.offset, beats);
    share (track);
}

void Studio::setLoopFitted (int track, bool fitted)
{
    edit().edits[static_cast<size_t> (track)].loopSync = fitted;
    publish();
}

void Studio::setPlayMode (int track, int mode)
{
    edit().playModes[static_cast<size_t> (track)] = static_cast<uint8_t> (juce::jlimit (0, 3, mode));
    publish();
}

juce::String Studio::startPreview (const juce::File& file)
{
    juce::String problem;
    auto loop = readLoop (file, getTempo(), problem);
    if (loop == nullptr)
        return problem;
    std::swap (preview, loop);
    const juce::ScopedLock lock (owner.getCallbackLock());
    loopPlayer.set (previewLane, nullptr, false, false);
    lanes[previewLane] = { preview->sample(), preview->fit.beats, 0.0, preview->fit.oneShot };
    previewRequested = true;
    return {};
}

void Studio::setPreviewBeats (double beats)
{
    if (preview == nullptr)
        return;
    std::unique_ptr<anks::Sample> old;
    std::swap (old, preview->cut);
    preview->fit = { juce::jlimit (0.25, 512.0, beats), 0.0, false, false, "choisi" };
    preview->fit.tempo = preview->fit.beats * 60.0 * preview->full->rate / static_cast<double> (preview->full->mono.size());
    const juce::ScopedLock lock (owner.getCallbackLock());
    loopPlayer.set (previewLane, nullptr, false, false);
    lanes[previewLane] = { preview->sample(), preview->fit.beats, 0.0, preview->fit.oneShot };
    previewRequested = true;
}

void Studio::stopPreview()
{
    std::unique_ptr<Loop> old;
    std::swap (old, preview);
    const juce::ScopedLock lock (owner.getCallbackLock());
    lanes[previewLane] = {};
    previewRequested = false;
    loopPlayer.set (previewLane, nullptr, false, false);
}

juce::String Studio::placePreview (int track)
{
    if (preview == nullptr)
        return text ("Écoute d'abord une boucle.");
    {
        const juce::ScopedLock lock (owner.getCallbackLock());
        lanes[previewLane] = {};
        previewRequested = false;
        loopPlayer.set (previewLane, nullptr, false, false);
    }
    return placeLoop (track, std::move (preview));
}

//============================================================================== bounce
juce::String Studio::startBounce (int bars, int destination, bool replace)
{
    service();
    if (capture.busy())
        return text ("Un bounce est déjà en cours.");
    if (value (stripId (0, "mute")) > 0.5f)
        return text ("SWARM est coupé : rallume son M avant le bounce.");
    if (! juce::isPositiveAndBelow (destination, trackCount))
        return text ("Les 15 pistes sont prises. Libère une piste avant le bounce.");
    if (hasLoop (destination) && ! replace)
        return "La piste " + juce::String (destination + 1) + text (" est déjà prise.");
    if (project().arranging && ! wantsPlay.load())
        setArranging (false);
    const double tempo = getTempo();
    double sampleRate;
    {
        const juce::ScopedLock lock (owner.getCallbackLock());
        sampleRate = rate;
    }
    const auto frames = anks::performance::BounceCapture::frameCount (sampleRate, tempo, bars);
    if (frames == 0)
        return "Bounce trop long : 60 secondes au plus. Prends moins de mesures.";
    std::vector<float> prepared (frames * 2);

    auto& p = edit();
    captureRecipe = juce::ValueTree ("Recipe");
    juce::MemoryBlock sound;
    owner.getSoundState (sound);
    const int pattern = isPlaying() ? shownPattern.load() : p.sequence;
    const auto steps = encodeTrack (p.patterns[static_cast<size_t> (pattern)].tracks[synthTrack]);
    captureRecipe.setProperty ("sound", sound, nullptr);
    captureRecipe.setProperty ("steps", juce::MemoryBlock (steps.data(), steps.size()), nullptr);
    captureRecipe.setProperty ("pattern", pattern, nullptr);
    captureRecipe.setProperty ("bars", bars, nullptr);
    juce::StringArray knobs;
    for (const auto target : p.knobTargets)
        knobs.add (juce::String (target));
    captureRecipe.setProperty ("knobs", knobs.joinIntoString (","), nullptr);
    captureTrack = destination;
    captureBars = bars;
    captureReplaces = replace;
    bounceMessage.clear();
    {
        const juce::ScopedLock lock (owner.getCallbackLock());
        capture.arm (std::move (prepared), sampleRate, tempo, bars, playing ? player.beat() : 0.0, playing);
    }
    if (! wantsPlay.load() && ! owner.motion.followsHost())
        play (true);
    return {};
}

void Studio::cancelBounce()
{
    const juce::ScopedLock lock (owner.getCallbackLock());
    capture.abort();
}

juce::String Studio::getBounceMessage() const
{
    using Capture = anks::performance::BounceCapture;
    const auto piste = "piste " + juce::String (captureTrack + 1);
    switch (capture.state())
    {
        case Capture::Armed: return (isPlaying() ? text ("Bounce prêt, départ à la prochaine mesure vers ") : juce::String ("Bounce en attente de LECTURE vers ")) + piste;
        case Capture::Recording: return "Capture de SWARM vers " + piste + "...";
        default: return bounceMessage;
    }
}

juce::String Studio::finishBounce()
{
    using Capture = anks::performance::BounceCapture;
    Capture::State state;
    std::vector<float> audio;
    double beats, start, sampleRate;
    {
        const juce::ScopedLock lock (owner.getCallbackLock());
        state = capture.state();
        beats = capture.lengthBeats();
        start = capture.startBeat();
        sampleRate = capture.rate();
        audio = capture.take();
    }
    switch (state)
    {
        case Capture::Stopped: return text ("Bounce annulé : la lecture s'est arrêtée.");
        case Capture::TempoChanged: return text ("Bounce annulé : le tempo a changé.");
        case Capture::Muted: return text ("Bounce annulé : SWARM a été coupé.");
        case Capture::Interrupted: return text ("Bounce annulé : la lecture a sauté ailleurs.");
        case Capture::Ready: break;
        default: return text ("Bounce annulé.");
    }
    auto loop = std::make_unique<Loop>();
    loop->full = std::make_unique<anks::Sample>();
    auto& s = *loop->full;
    s.rate = sampleRate;
    const size_t frames = audio.size() / 2;
    s.mono.resize (frames);
    s.left.resize (frames);
    s.right.resize (frames);
    for (size_t i = 0; i < frames; ++i)
    {
        s.left[i] = audio[i * 2];
        s.right[i] = audio[i * 2 + 1];
        s.mono[i] = (s.left[i] + s.right[i]) * 0.5f;
    }
    loop->name = owner.getSoundName();
    loop->fit = { beats, beats * 60.0 * sampleRate / static_cast<double> (frames), false, false, "bounce" };
    loop->offset = std::fmod (start, beats);
    loop->recipe = captureRecipe;
    captureRecipe = {};
    encode (*loop, false);
    const int track = captureTrack;
    const bool replace = captureReplaces;
    if (hasLoop (track) && ! replace)
        return text ("Bounce abandonné : la piste vient d'être prise.");
    if (replace && recalled == track)
        recalled = -1; // the place is free again, the rest of the recall ends below
    const auto problem = placeLoop (track, std::move (loop));
    if (problem.isNotEmpty())
        return problem;
    if (replace)
    {
        recalled = track;
        leaveRecall();
        return text ("Piste ") + juce::String (track + 1) + text (" refaite. Ton son d'avant est revenu.");
    }
    // The bounce leaves the synth before its strip: the track takes over the same settings.
    for (const char* field : { "trim", "bass", "mid", "high", "level", "pan" })
        setParameter (stripId (track + 1, field), value (stripId (0, field)));
    setParameter (stripId (track + 1, "mute"), 0.0f);
    setParameter (stripId (track + 1, "run"), 1.0f);
    if (muteAfterBounce.load())
    {
        setParameter (stripId (0, "mute"), 1.0f);
        return "Bounce fini sur la piste " + juce::String (track + 1) + text (". SWARM est coupé : rallume son M pour jouer un autre son.");
    }
    return "Bounce fini sur la piste " + juce::String (track + 1) + ".";
}

juce::String Studio::recall (int track)
{
    if (! hasRecipe (track))
        return text ("Cette piste ne vient pas d'un bounce de SWARM.");
    if (capture.busy())
        return text ("Attends la fin du bounce.");
    if (recalled >= 0)
        leaveRecall();
    const auto recipe = getLoop (track)->recipe;
    const auto* sound = recipe["sound"].getBinaryData();
    const auto* steps = recipe["steps"].getBinaryData();
    const int pattern = recipe["pattern"];
    auto fetched = std::make_unique<lab::TrigTrack>();
    if (sound == nullptr || steps == nullptr || ! juce::isPositiveAndBelow (pattern, lab::Sequences)
        || ! decodeTrack (steps->getData(), steps->getSize(), *fetched))
        return text ("La recette de ce bounce est illisible.");
    auto& p = edit();
    stash.sound.reset();
    owner.getSoundState (stash.sound);
    auto& place = p.patterns[static_cast<size_t> (pattern)].tracks[synthTrack];
    stash.track = std::make_unique<lab::TrigTrack> (place);
    stash.pattern = pattern;
    stash.knobs = p.knobTargets;
    stash.synthMuted = value (stripId (0, "mute")) > 0.5f;
    stash.trackMuted = value (stripId (track + 1, "mute")) > 0.5f;
    place = *fetched;
    const auto knobs = juce::StringArray::fromTokens (recipe["knobs"].toString(), ",", {});
    for (int i = 0; i < std::min (knobs.size(), synthKnobs); ++i)
        p.knobTargets[static_cast<size_t> (i)] = static_cast<int16_t> (knobs[i].getIntValue());
    recalled = track;
    owner.restoreSound (*sound);
    setParameter (stripId (0, "mute"), 0.0f);
    setParameter (stripId (track + 1, "mute"), 1.0f);
    if (! p.arranging && p.sequence != pattern)
        sequence.selectSequence (pattern);
    else
        publish();
    return {};
}

void Studio::leaveRecall()
{
    if (recalled < 0 || stash.track == nullptr)
        return;
    const int track = recalled;
    recalled = -1;
    auto& p = edit();
    p.patterns[static_cast<size_t> (stash.pattern)].tracks[synthTrack] = *stash.track;
    p.knobTargets = stash.knobs;
    stash.track.reset();
    owner.restoreSound (stash.sound);
    setParameter (stripId (0, "mute"), stash.synthMuted ? 1.0f : 0.0f);
    setParameter (stripId (track + 1, "mute"), stash.trackMuted ? 1.0f : 0.0f);
    publish();
}

void Studio::service()
{
    using Capture = anks::performance::BounceCapture;
    const auto state = capture.state();
    if (state != Capture::Idle && state != Capture::Armed && state != Capture::Recording)
        bounceMessage = finishBounce();

    Hit hit;
    bool changed = false;
    while (hits.take (hit))
    {
        auto& step = edit().patterns[static_cast<size_t> (hit.pattern)].tracks[static_cast<size_t> (hit.track)].steps[static_cast<size_t> (hit.step)];
        step.trig = true;
        step.note = static_cast<int8_t> (hit.note);
        step.velocity = static_cast<uint8_t> (hit.velocity);
        changed = true;
    }
    if (changed)
    {
        publish();
        recorded.store (true);
    }
    if (exporting != nullptr && exporting->done.load (std::memory_order_acquire))
    {
        exportMessage = exporting->result.isEmpty() ? text ("Morceau enregistré.") : exporting->result;
        exporting.reset();
    }
}

//============================================================================== song
juce::String Studio::patternLabel (int pattern) const
{
    if (pattern < lab::MainSequences)
        return juce::String::charToString (static_cast<juce::juce_wchar> ('A' + std::max (0, pattern)));
    const auto& names = project().names;
    const int parent = names[static_cast<size_t> (pattern)].parent;
    if (parent < 0)
        return "?";
    int number = 2;
    for (int i = lab::MainSequences; i < pattern; ++i)
        if (names[static_cast<size_t> (i)].parent == parent)
            ++number;
    return patternLabel (parent) + juce::String (number);
}

juce::String Studio::patternTitle (int pattern) const
{
    // A variation keeps the name of its original until it gets its own.
    const auto& name = project().names[static_cast<size_t> (pattern)];
    return name.text[0] == 0 && name.parent >= 0 ? patternTitle (name.parent) : juce::String::fromUTF8 (name.text.data());
}

void Studio::renamePattern (int pattern, const juce::String& title)
{
    auto& name = edit().names[static_cast<size_t> (pattern)].text;
    name.fill (0);
    auto shortened = title.trim();
    while (shortened.getNumBytesAsUTF8() >= name.size())
        shortened = shortened.dropLastCharacters (1);
    shortened.copyToUTF8 (name.data(), name.size());
    songEdited();
}

bool Studio::patternUses (int pattern, int track) const
{
    for (const auto& step : project().patterns[static_cast<size_t> (pattern)].tracks[static_cast<size_t> (track)].steps)
        if (! step.empty())
            return true;
    return false;
}

int Studio::naturalBars (int pattern) const
{
    const auto& source = project().patterns[static_cast<size_t> (pattern)];
    double longest = source.masterLength;
    if (longest <= 0.0)
        for (int t = 0; t < 16; ++t)
            if (patternUses (pattern, t))
            {
                const auto& track = source.tracks[static_cast<size_t> (t)];
                longest = std::max (longest, track.length / lab::trigSpeedFactor (track.speed));
            }
    return juce::jlimit (1, 64, static_cast<int> (std::ceil (longest / barSteps - 1e-6)));
}

void Studio::songEdited()
{
    auto& p = edit();
    if (p.loopBlock >= p.arrangement.count)
        p.loopBlock = -1;
    ++songRevision;
    publish();
}

void Studio::rememberSong()
{
    if (songHistory.size() == 40)
        songHistory.erase (songHistory.begin());
    songHistory.push_back (song());
}

void Studio::undoSong()
{
    if (songHistory.empty())
        return;
    edit().arrangement = songHistory.back();
    songHistory.pop_back();
    songEdited();
}

bool Studio::insertBlock (int pattern, int at, int bars)
{
    auto& a = edit().arrangement;
    if (a.count >= maxBlocks || ! juce::isPositiveAndBelow (pattern, lab::Sequences))
        return false;
    rememberSong();
    at = juce::jlimit (0, a.count, at);
    for (int i = a.count; i > at; --i)
        a.blocks[static_cast<size_t> (i)] = a.blocks[static_cast<size_t> (i - 1)];
    a.blocks[static_cast<size_t> (at)] = { static_cast<int16_t> (pattern), static_cast<uint16_t> (juce::jlimit (1, 256, bars)), 0 };
    ++a.count;
    if (edit().loopBlock >= at)
        ++edit().loopBlock;
    songEdited();
    return true;
}

void Studio::removeBlock (int index)
{
    auto& a = edit().arrangement;
    if (! juce::isPositiveAndBelow (index, a.count))
        return;
    rememberSong();
    for (int i = index + 1; i < a.count; ++i)
        a.blocks[static_cast<size_t> (i - 1)] = a.blocks[static_cast<size_t> (i)];
    a.blocks[static_cast<size_t> (--a.count)] = {};
    auto& loop = edit().loopBlock;
    loop = loop == index ? -1 : loop > index ? loop - 1 : loop;
    songEdited();
}

int Studio::moveBlock (int from, int before)
{
    auto& a = edit().arrangement;
    if (! juce::isPositiveAndBelow (from, a.count) || before == from || before == from + 1)
        return from;
    rememberSong();
    const auto first = a.blocks.begin();
    const int to = juce::jlimit (0, a.count, before);
    if (to > from)
        std::rotate (first + from, first + from + 1, first + to);
    else
        std::rotate (first + to, first + from, first + from + 1);
    edit().loopBlock = -1;
    songEdited();
    return to > from ? to - 1 : to;
}

void Studio::setBlockBars (int index, int bars)
{
    auto& block = edit().arrangement.blocks[static_cast<size_t> (index)];
    bars = juce::jlimit (1, 256, bars);
    if (block.bars == bars)
        return;
    block.bars = static_cast<uint16_t> (bars);
    songEdited();
}

int Studio::newVariation (int pattern)
{
    auto& p = edit();
    int slot = -1;
    for (int i = lab::MainSequences; i < lab::Sequences && slot < 0; ++i)
        if (p.names[static_cast<size_t> (i)].parent < 0)
            slot = i;
    for (int i = lab::MainSequences; i < lab::Sequences && slot < 0; ++i) // all taken: reuse one that no block plays
    {
        bool played = i == p.sequence;
        for (int b = 0; b < p.arrangement.count; ++b)
            played |= p.arrangement.blocks[static_cast<size_t> (b)].pattern == i;
        if (! played)
            slot = i;
    }
    if (slot < 0)
        return -1;
    p.patterns[static_cast<size_t> (slot)] = p.patterns[static_cast<size_t> (pattern)];
    p.names[static_cast<size_t> (slot)] = p.names[static_cast<size_t> (pattern)];
    p.names[static_cast<size_t> (slot)].parent = static_cast<int8_t> (pattern < lab::MainSequences ? pattern : p.names[static_cast<size_t> (pattern)].parent);
    return slot;
}

int Studio::repeatBlock (int index, bool asVariation)
{
    auto& a = edit().arrangement;
    if (! juce::isPositiveAndBelow (index, a.count) || a.count >= maxBlocks)
        return -1;
    auto block = a.blocks[static_cast<size_t> (index)];
    if (asVariation)
    {
        const int copy = newVariation (block.pattern);
        if (copy < 0)
            return -1;
        block.pattern = static_cast<int16_t> (copy);
    }
    if (! insertBlock (block.pattern, index + 1, block.bars))
        return -1;
    a.blocks[static_cast<size_t> (index + 1)].cuts = block.cuts;
    songEdited();
    return index + 1;
}

int Studio::makeIndependent (int index)
{
    auto& block = edit().arrangement.blocks[static_cast<size_t> (index)];
    rememberSong();
    const int copy = newVariation (block.pattern);
    if (copy >= 0)
        block.pattern = static_cast<int16_t> (copy);
    songEdited();
    return copy;
}

void Studio::toggleCut (int index, int track)
{
    if (! juce::isPositiveAndBelow (index, song().count) || ! juce::isPositiveAndBelow (track, 16))
        return;
    rememberSong();
    edit().arrangement.blocks[static_cast<size_t> (index)].cuts ^= static_cast<uint16_t> (1u << track);
    songEdited();
}

bool Studio::splitBlock (int index, int barsInFirst)
{
    auto& a = edit().arrangement;
    if (! juce::isPositiveAndBelow (index, a.count) || barsInFirst < 1 || barsInFirst >= a.blocks[static_cast<size_t> (index)].bars || a.count >= maxBlocks)
        return false;
    auto block = a.blocks[static_cast<size_t> (index)];
    insertBlock (block.pattern, index + 1, block.bars - barsInFirst);
    a.blocks[static_cast<size_t> (index + 1)].cuts = block.cuts;
    a.blocks[static_cast<size_t> (index)].bars = static_cast<uint16_t> (barsInFirst);
    songEdited();
    return true;
}

void Studio::setLoopBlock (int index)
{
    edit().loopBlock = index;
    songEdited();
}

void Studio::setLongCurve (int curve, const LongCurve& shape, bool remember)
{
    if (remember)
        rememberSong();
    edit().arrangement.curves[static_cast<size_t> (curve)] = shape;
    songEdited();
}

void Studio::setKnobTarget (int knob, int target)
{
    edit().knobTargets[static_cast<size_t> (knob)] = static_cast<int16_t> (target);
    publish();
}

juce::String Studio::targetName (int target) const
{
    if (target == targetPadX)
        return "PAD X";
    if (target == targetPadY)
        return "PAD Y";
    if (target == targetMaster)
        return "VOLUME MASTER";
    if (target == targetLevel)
        return "VOLUME SWARM";
    if (target > targetLevel && target < targetMaster)
        return "VOLUME PISTE " + juce::String (target - targetLevel);
    return juce::isPositiveAndBelow (target, static_cast<int> (fieldNames.size())) ? fieldNames[static_cast<size_t> (target)] : text ("LIBRE");
}

juce::String Studio::startExport (const juce::File& file)
{
    if (exporting != nullptr)
        return text ("Un export est déjà en cours.");
    if (song().count == 0)
        return text ("Pose d'abord des blocs dans l'arrangement.");
    juce::MemoryBlock state;
    owner.getStateInformation (state);
    exportMessage.clear();
    exporting = std::make_unique<Export> (state, file.withFileExtension (".wav"), rate);
    exporting->startThread();
    return {};
}

bool Studio::isExporting() const { return exporting != nullptr; }
float Studio::getExportProgress() const { return exporting == nullptr ? 0.0f : exporting->progress.load(); }
void Studio::cancelExport()
{
    if (exporting != nullptr)
        exporting->signalThreadShouldExit();
}
juce::String Studio::takeExportMessage() { return std::exchange (exportMessage, juce::String()); }

//============================================================================== state
juce::ValueTree Studio::save()
{
    juce::ValueTree tree ("Studio");
    tree.setProperty ("version", 1, nullptr);
    const auto bytes = anks::kinetakt::encode (edit());
    juce::MemoryBlock packed;
    {
        juce::MemoryOutputStream destination (packed, false);
        juce::GZIPCompressorOutputStream zip (destination, 6);
        zip.write (bytes.data(), bytes.size());
    }
    tree.setProperty ("sequence", packed, nullptr);
    tree.setProperty ("muteAfterBounce", muteAfterBounce.load(), nullptr);
    tree.addChild (parameters.copyState(), -1, nullptr);
    for (int i = 0; i < trackCount; ++i)
        if (const auto* loop = getLoop (i))
        {
            juce::ValueTree item ("Loop");
            item.setProperty ("track", i, nullptr);
            item.setProperty ("name", loop->name, nullptr);
            item.setProperty ("beats", loop->fit.beats, nullptr);
            item.setProperty ("tempo", loop->fit.tempo, nullptr);
            item.setProperty ("oneShot", loop->fit.oneShot, nullptr);
            item.setProperty ("trimmed", loop->fit.trimmed, nullptr);
            item.setProperty ("source", loop->fit.source, nullptr);
            item.setProperty ("offset", loop->offset, nullptr);
            item.setProperty ("audio", loop->encoded, nullptr);
            if (loop->recipe.isValid())
                item.addChild (loop->recipe.createCopy(), -1, nullptr);
            tree.addChild (item, -1, nullptr);
        }
    return tree;
}

bool Studio::restore (const juce::ValueTree& tree)
{
    clear();
    if (! tree.hasType ("Studio"))
        return false;
    bool complete = true;
    if (const auto* packed = tree["sequence"].getBinaryData())
    {
        juce::MemoryInputStream source (*packed, false);
        juce::GZIPDecompressorInputStream zip (source);
        juce::MemoryBlock bytes;
        zip.readIntoMemoryBlock (bytes, 4000000);
        auto& p = edit();
        const auto selection = p.selection, seek = p.seek;
        complete = anks::kinetakt::decode (bytes.getData(), bytes.getSize(), p);
        p.selection = selection + 1;
        p.seek = seek + 1;
        shownSteps.store (p.startAt);
    }
    muteAfterBounce.store (tree.getProperty ("muteAfterBounce", true));
    if (const auto mixer = tree.getChildWithName (parameters.state.getType()); mixer.isValid())
        parameters.replaceState (mixer.createCopy());
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    for (const auto& item : tree)
    {
        const int track = item.getProperty ("track", -1);
        const auto* audio = item["audio"].getBinaryData();
        if (! item.hasType ("Loop") || ! juce::isPositiveAndBelow (track, trackCount) || audio == nullptr)
            continue;
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (std::make_unique<juce::MemoryInputStream> (*audio, false)));
        auto loop = std::make_unique<Loop>();
        if (reader != nullptr && reader->lengthInSamples > 1 && static_cast<double> (reader->lengthInSamples) <= reader->sampleRate * (maximumSeconds + 1.0))
            loop->full = decode (*reader);
        if (loop->full == nullptr)
        {
            complete = false;
            continue;
        }
        loop->encoded = *audio;
        loop->name = item["name"].toString().substring (0, 60);
        loop->fit = { juce::jlimit (0.25, 512.0, static_cast<double> (item.getProperty ("beats", 4.0))), item["tempo"], item["oneShot"], item["trimmed"], item["source"].toString() };
        loop->offset = item["offset"];
        if (! std::isfinite (loop->offset))
            loop->offset = 0.0;
        loop->recipe = item.getChildWithName ("Recipe").createCopy();
        trim (*loop);
        loops[static_cast<size_t> (track)] = std::move (loop);
        share (track);
    }
    songEdited();
    return complete;
}

//============================================================================== audio thread
void Studio::prepare (double sampleRate)
{
    rate = sampleRate;
    slew = -std::expm1 (-1.0 / (sampleRate * 0.01));
    loopPlayer.prepare (sampleRate);
    synthTone.prepare (sampleRate);
    masterTone.prepare (sampleRate);
    master.fader (gainOf (strips[masterStrip].level->load()));
    master.prepare (sampleRate, masterSettings());
    capture.abort (anks::performance::BounceCapture::Interrupted);
    player.reset();
    clearKnobs();
    noteOwner.fill (0);
    playing = songRunning = driving = false;
    synthGain = synthTarget = 1.0;
    synthPan = synthPanTarget = 0.0;
    eventCount = eventRead = 0;
    live = &exchange.read();
    if (! owner.motion.followsHost())
        shownTempo.store (owner.motion.getTempo());
}

anks::performance::MasterSettings Studio::masterSettings() const noexcept
{
    const auto& m = masterValues;
    anks::performance::MasterSettings settings;
    settings.compressor = m.comp->load() > 0.5f;
    settings.limiter = m.limit->load() > 0.5f;
    settings.thresholdDb = m.threshold->load();
    settings.ratio = m.ratio->load();
    settings.attackMs = m.attack->load();
    settings.releaseMs = m.release->load();
    settings.makeupDb = m.makeup->load();
    settings.compressorMix = m.mix->load();
    settings.sidechainHz = m.sidechain->load();
    settings.limiterInputDb = m.push->load();
    settings.ceilingDb = m.ceiling->load();
    settings.releaseLimitMs = m.recovery->load();
    return settings;
}

void Studio::clearKnobs() noexcept { knobValues.fill (std::numeric_limits<double>::quiet_NaN()); }

void Studio::push (const Event& event) noexcept
{
    if (eventCount < static_cast<int> (events.size()))
        events[static_cast<size_t> (eventCount++)] = event;
}

double Studio::curveLevel (int strip, double fallback) const noexcept
{
    if (songRunning)
        for (const auto& curve : live->arrangement.curves)
            if (curve.active && curve.count > 0 && curve.target == targetLevel + strip)
            {
                // Same travel as the fader: 0 dB is where the fader shows it.
                const double centre = std::log (0.5) / std::log ((-12.0 - silence) / (12.0 - silence));
                const double where = juce::jlimit (0.0, 1.0, curve.at (loopPlayer.position() * 4.0));
                return where <= 0.0 ? silence : silence + (12.0 - silence) * std::pow (where, 1.0 / centre);
            }
    return fallback;
}

void Studio::configureTrack (int track, int pattern, bool sharedOnly) noexcept
{
    const auto index = static_cast<size_t> (track);
    const auto& lane = lanes[index];
    const auto& strip = strips[index + 1];
    const auto& settings = live->edits[index];
    if (! sharedOnly)
    {
        bool steps = false;
        for (const auto& step : live->patterns[static_cast<size_t> (pattern)].tracks[index].steps)
            steps |= ! step.empty();
        const int mode = live->playModes[index];
        // Without steps a fitted loop simply runs; a short sound waits for its steps.
        const bool managed = mode == 1 ? false : mode >= 2 ? true : steps || ! settings.loopSync;
        const bool held = mode == 3 || (mode == 0 && settings.samplePlay != lab::SamplePlayType::OneShot);
        loopPlayer.sequence (track, managed, settings.loopSync, held, managed);
    }
    bool anySolo = strips[0].solo->load() > 0.5f;
    for (int i = 0; i < trackCount; ++i)
        anySolo |= lanes[static_cast<size_t> (i)].sample != nullptr && strips[static_cast<size_t> (i) + 1].solo->load() > 0.5f;
    const bool mute = strip.mute->load() > 0.5f || (anySolo && strip.solo->load() < 0.5f) || (activeCuts >> track & 1u) != 0;
    loopPlayer.set (track, lane.sample, mute, false, lane.beats, lane.offset, strip.run->load() > 0.5f,
                    gainOf (curveLevel (track + 1, strip.level->load())), strip.pan->load());
    loopPlayer.tone (track, strip.trim->load(), strip.bass->load(), strip.mid->load(), strip.high->load());
}

void Studio::configureTracks (int pattern) noexcept
{
    for (int t = 0; t < trackCount; ++t)
        configureTrack (t, pattern);
}

Studio::Clock Studio::beginBlock (int samples, anks::SwarmEngine& synth)
{
    juce::ignoreUnused (synth);
    live = &exchange.read();
    eventCount = eventRead = 0;
    double tempo = owner.motion.getTempo(), hostSteps = 0.0;
    const double* host = nullptr;
    bool wanted = wantsPlay.load (std::memory_order_relaxed);
    if (owner.motion.followsHost())
        if (auto* head = owner.getPlayHead())
            if (const auto position = head->getPosition())
                if (const auto beats = position->getPpqPosition(); beats && std::isfinite (*beats))
                    if (const auto bpm = position->getBpm(); bpm && std::isfinite (*bpm) && *bpm > 0.0)
                    {
                        tempo = *bpm;
                        hostSteps = *beats * 4.0;
                        host = &hostSteps;
                        wanted = position->getIsPlaying() && *beats >= 0.0;
                    }
    tempo = juce::jlimit (20.0, 400.0, tempo);
    blockTempo = tempo;
    Event note;
    while (liveNotes.take (note))
        push (note);
    const bool over = player.songFinished && host == nullptr;
    player.process (*live, samples, rate, tempo, wanted, -1, [this] (const Event& event) { push (event); }, host);
    playing = wanted && ! over;
    if (player.songFinished && playing && host == nullptr)
    {
        wantsPlay.store (false, std::memory_order_relaxed);
        finished.store (true, std::memory_order_relaxed);
    }
    bool starts = false;
    for (int i = 0; i < eventCount; ++i)
        starts |= events[static_cast<size_t> (i)].kind == Kind::Parameter && events[static_cast<size_t> (i)].parameter < 0;
    if (! starts)
        activeCuts = player.currentCuts (*live);
    songRunning = playing && player.isArranging();
    const double span = samples * tempo / (60.0 * rate);
    blockBeat = std::max (0.0, player.beat() - span);
    loopPlayer.clock (tempo, std::numeric_limits<double>::quiet_NaN());
    if (host != nullptr && playing && ! starts && std::abs (loopPlayer.position() - blockBeat) > 0.005)
        loopPlayer.locate (blockBeat);
    configureTracks (activePattern);

    const auto& heard = lanes[previewLane];
    loopPlayer.sequence (previewLane, true, ! heard.oneShot, false, false);
    loopPlayer.set (previewLane, heard.sample, false, false, heard.beats, 0.0, true, 0.85, 0.0);
    if (previewRequested && heard.sample != nullptr)
    {
        previewRequested = false;
        loopPlayer.preview (previewLane, liveOrigin - 1, playing);
    }

    const auto& strip = strips[0];
    bool otherSolo = false;
    for (int i = 0; i < trackCount; ++i)
        otherSolo |= lanes[static_cast<size_t> (i)].sample != nullptr && strips[static_cast<size_t> (i) + 1].solo->load() > 0.5f;
    synthSilent = strip.mute->load() > 0.5f || (otherSolo && strip.solo->load() < 0.5f);
    synthTarget = synthSilent ? 0.0 : gainOf (curveLevel (0, strip.level->load()));
    synthPanTarget = strip.pan->load();
    synthTone.beginBlock (strip.trim->load(), strip.bass->load(), strip.mid->load(), strip.high->load());
    synthPeak = masterPeak = {};

    const auto& last = strips[masterStrip];
    masterTone.beginBlock (last.trim->load(), last.bass->load(), last.mid->load(), last.high->load());
    master.fader (gainOf (curveLevel (masterStrip, last.level->load())));
    master.beginBlock (masterSettings());
    capture.block (playing, tempo, blockBeat, rate, strip.mute->load() > 0.5f);

    driving = songRunning;
    for (const double knob : knobValues)
        driving |= std::isfinite (knob);
    Clock clock { tempo, std::nullopt, playing };
    if (playing)
        clock.beat = blockBeat;
    return clock;
}

bool Studio::applyEvent (anks::SwarmEngine& synth)
{
    const auto event = events[static_cast<size_t> (eventRead++)];
    if (event.kind == Kind::Stop)
    {
        synth.allNotesOff (16);
        noteOwner.fill (0);
        loopPlayer.stopSequence (previewLane);
        clearKnobs();
        const bool running = wantsPlay.load (std::memory_order_relaxed) || owner.motion.followsHost();
        if (player.songFinished || ! running || ! playing)
            playing = songRunning = false;
        driving = songRunning;
        return true;
    }
    if (event.kind == Kind::Parameter)
    {
        if (event.parameter < 0)
        {
            activePattern = event.note;
            activeCuts = static_cast<unsigned> (event.velocity);
            clearKnobs();
            if (std::abs (loopPlayer.position() - event.beat) > 0.0005)
                loopPlayer.locate (event.beat);
            configureTracks (activePattern);
            driving = songRunning;
            return true;
        }
        if (event.track != synthTrack)
        {
            loopPlayer.sequenceParameter (event.track, event.parameter, event.value);
            return false;
        }
        const int knob = event.parameter - lab::TrigCcFirst;
        if (! juce::isPositiveAndBelow (knob, synthKnobs))
            return false;
        knobValues[static_cast<size_t> (knob)] = event.value;
        driving = true;
        return true;
    }
    const bool byHand = event.origin >= liveOrigin;
    if (event.track == synthTrack)
    {
        const auto key = static_cast<size_t> (juce::jlimit (0, 127, event.note));
        if (event.kind == Kind::On)
        {
            if (! byHand && synthSilent)
                return false;
            synth.noteOn (event.note, static_cast<float> (event.velocity) / 127.0f, 16);
            noteOwner[key] = event.origin;
        }
        else if (noteOwner[key] == event.origin)
        {
            synth.noteOff (event.note, 16);
            noteOwner[key] = 0;
        }
        return false;
    }
    if (event.kind == Kind::On)
    {
        const auto& settings = live->edits[static_cast<size_t> (event.track)];
        const bool held = live->playModes[static_cast<size_t> (event.track)] == 3 || settings.samplePlay != lab::SamplePlayType::OneShot;
        loopPlayer.sequence (event.track, true, settings.loopSync, held, true);
        loopPlayer.trigger (event.track, event.velocity, event.origin, event.note, byHand);
    }
    else if (byHand)
        loopPlayer.letGo (event.track, event.origin);
    else
        loopPlayer.release (event.track, event.origin);
    return false;
}

Studio::Pad Studio::readPad() const noexcept
{
    Pad pad;
    const auto put = [&pad] (int target, double amount)
    {
        if (target == targetPadX)
            pad.x = static_cast<float> (juce::jlimit (0.0, 1.0, amount));
        else if (target == targetPadY)
            pad.y = static_cast<float> (juce::jlimit (0.0, 1.0, amount));
    };
    if (songRunning)
        for (const auto& curve : live->arrangement.curves)
            if (curve.active && curve.count > 0)
                put (curve.target, curve.at (loopPlayer.position() * 4.0));
    for (size_t i = 0; i < knobValues.size(); ++i)
        if (std::isfinite (knobValues[i]))
            put (live->knobTargets[i], knobValues[i]);
    return pad;
}

void Studio::mix (float& left, float& right) noexcept
{
    if (capture.busy())
        capture.push (left, right, playing);
    auto synth = synthTone.next ({ left, right });
    synthGain += slew * (synthTarget - synthGain);
    synthPan += slew * (synthPanTarget - synthPan);
    synth.left *= synthGain * (synthPan > 0.0 ? 1.0 - synthPan : 1.0);
    synth.right *= synthGain * (synthPan < 0.0 ? 1.0 + synthPan : 1.0);
    synthPeak.left = std::max (synthPeak.left, std::abs (synth.left));
    synthPeak.right = std::max (synthPeak.right, std::abs (synth.right));
    auto sum = loopPlayer.next (playing);
    sum.left += synth.left;
    sum.right += synth.right;
    sum = master.next (masterTone.next (sum));
    masterPeak.left = std::max (masterPeak.left, std::abs (sum.left));
    masterPeak.right = std::max (masterPeak.right, std::abs (sum.right));
    left = static_cast<float> (sum.left);
    right = static_cast<float> (sum.right);
}

void Studio::endBlock (int) noexcept
{
    const auto raise = [] (std::atomic<float>& meter, double amount)
    {
        if (amount > meter.load (std::memory_order_relaxed))
            meter.store (static_cast<float> (amount), std::memory_order_relaxed);
    };
    raise (peaks[0][0], synthPeak.left);
    raise (peaks[0][1], synthPeak.right);
    for (int t = 0; t < trackCount; ++t)
    {
        const auto level = loopPlayer.peaks (t);
        raise (peaks[static_cast<size_t> (t) + 1][0], level.left);
        raise (peaks[static_cast<size_t> (t) + 1][1], level.right);
    }
    raise (peaks[masterStrip][0], masterPeak.left);
    raise (peaks[masterStrip][1], masterPeak.right);
    raise (compression, master.compressorReduction());
    raise (limiting, master.limiterReduction());
    for (int t = 0; t < 16; ++t)
        heads[static_cast<size_t> (t)].store (playing ? player.playhead (*live, t) : -1, std::memory_order_relaxed);
    shownPattern.store (player.currentSequence(), std::memory_order_relaxed);
    seenSelection.store (live->selection, std::memory_order_relaxed);
    shownBlock.store (songRunning ? player.currentBlock() : -1, std::memory_order_relaxed);
    shownSteps.store (songRunning ? player.songSteps() : playing ? player.beat() * 4.0 : live->startAt, std::memory_order_relaxed);
    shownTempo.store (blockTempo, std::memory_order_relaxed);
    sounding.store (playing, std::memory_order_relaxed);
}

bool Studio::playKeyboard (const juce::MidiMessage& message) noexcept
{
    if (message.isController())
    {
        if (takesControllers.load (std::memory_order_relaxed))
            controllers.put (static_cast<unsigned> (0xb0 | (message.getChannel() - 1)) | static_cast<unsigned> (message.getControllerNumber()) << 8
                         | static_cast<unsigned> (message.getControllerValue()) << 16);
        return false;
    }
    if (! message.isNoteOnOrOff())
        return false;
    const bool pads = padMode.load() && message.getNoteNumber() >= 36 && message.getNoteNumber() < 52;
    const int track = pads ? message.getNoteNumber() - 36 : keyboardTrack.load();
    if (! juce::isPositiveAndBelow (track, trackCount))
        return false;
    const int key = pads ? 60 : message.getNoteNumber(), origin = liveOrigin + track * 128 + key;
    if (message.isNoteOn())
    {
        const auto& settings = live->edits[static_cast<size_t> (track)];
        loopPlayer.sequence (track, true, settings.loopSync, false, true);
        loopPlayer.trigger (track, message.getVelocity(), origin, key, true);
    }
    else
        loopPlayer.letGo (track, origin);
    return true;
}

void Studio::recordKeyboard (const juce::MidiMessage& message, int sample) noexcept
{
    if (! liveRecord.load() || ! playing || ! message.isNoteOn() || songRunning)
        return;
    const bool pads = padMode.load() && message.getNoteNumber() >= 36 && message.getNoteNumber() < 52;
    Hit hit;
    hit.pattern = player.currentSequence();
    hit.track = pads ? message.getNoteNumber() - 36 : juce::jlimit (0, 15, keyboardTrack.load());
    hit.note = pads ? -1 : message.getNoteNumber();
    hit.velocity = message.getVelocity();
    hit.step = player.recordStep (*live, hit.track, blockBeat + sample * blockTempo / (60.0 * rate));
    hits.put (hit);
}

bool Studio::nextController (unsigned& packed) noexcept { return controllers.take (packed); }
