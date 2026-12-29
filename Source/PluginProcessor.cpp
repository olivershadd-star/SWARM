#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PresetLibrary.h"
#include <string_view>

namespace
{
using Patch = anks::Patch;
constexpr size_t originalPatchFieldCount = 13;
constexpr auto& patchIds = SwarmProcessor::patchParameterIds;
constexpr auto& patchFields = anks::patchFields;

std::array<Patch, 4> factoryScenes()
{
    std::array<Patch, 4> p {};
    p[0].detuneA = 10.0f; p[0].detuneB = 21.0f;
    p[0].widthA = 0.38f; p[0].widthB = 0.64f; p[0].motionA = 0.10f; p[0].motionB = 0.12f;
    p[0].cutoff = 11500.0f; p[0].drive = 0.04f;

    p[1].detuneA = 40.0f; p[1].detuneB = 32.0f;
    p[1].widthA = 0.96f; p[1].widthB = 0.83f; p[1].motionA = 0.30f; p[1].motionB = 0.42f;
    p[1].cutoff = 13500.0f; p[1].drive = 0.08f;

    p[2].detuneA = 18.0f; p[2].detuneB = 57.0f;
    p[2].widthA = 0.57f; p[2].widthB = 0.92f; p[2].motionA = 0.68f; p[2].motionB = 0.76f;
    p[2].cutoff = 2700.0f; p[2].resonance = 0.28f; p[2].drive = 0.33f;

    p[3].detuneA = 55.0f; p[3].detuneB = 52.0f;
    p[3].widthA = 0.99f; p[3].widthB = 0.99f; p[3].motionA = 0.92f; p[3].motionB = 0.94f;
    p[3].cutoff = 4200.0f; p[3].resonance = 0.38f; p[3].drive = 0.51f;
    p[0].mix = 0.24f;
    p[1].mix = 0.55f;
    p[2].mix = 0.72f; p[2].attack = 0.35f; p[2].release = 1.5f;
    p[3].mix = 0.63f; p[3].resonance = 0.48f;

    p[0].densityA = 3.0f; p[0].densityB = 1.0f;
    p[0].tuneB = -12.0f; p[0].shapeB = 0.24f;
    p[1].tuneB = 12.0f; p[1].delayMix = 0.21f;
    p[2].shapeA = 0.56f; p[2].shapeB = 0.73f;
    p[2].lfoDepth = 0.52f; p[2].lfoRate = 0.33f; p[2].delayMix = 0.30f;
    p[2].delayTime = 0.44f; p[2].delayFeedback = 0.53f;
    p[3].shapeA = 0.9f; p[3].shapeB = 0.36f; p[3].densityB = 4.0f;
    p[3].lfoRate = 4.2f; p[3].lfoDepth = 0.64f; p[3].delayMix = 0.36f;
    p[1].velocityShape = 0.25f; p[1].wheelCutoff = 0.30f;
    p[2].lfoMix = 0.30f; p[2].lfoShape = 0.22f; p[2].lfoWave = 1.0f; p[2].lfoPoly = 0.9f;
    p[3].lfoDetune = 0.53f; p[3].lfoShape = -0.46f; p[3].lfoMix = -0.32f;
    p[3].lfoPoly = 0.42f; p[3].wheelCutoff = -0.48f;
    p[0].centerA = 0.78f; p[0].centerB = 0.82f;
    p[1].centerA = 0.20f; p[1].centerB = 0.32f; p[1].shapeB = 0.38f; p[1].pulseB = 0.66f;
    p[2].centerA = 0.35f; p[2].pulseA = 0.27f; p[2].pulseB = 0.58f;
    p[3].centerB = 0.18f; p[3].pulseA = 0.18f; p[3].pulseB = 0.74f;
    return p;
}
}

void SwarmProcessor::AtomicScene::store (const anks::Patch& p) noexcept
{
    ++generation;
    for (size_t i = 0; i < data.size(); ++i)
        data[i].store (p.*patchFields[i]);
    ++generation;
}

anks::Patch SwarmProcessor::AtomicScene::load() const noexcept
{
    anks::Patch p;
    for (size_t i = 0; i < data.size(); ++i)
        p.*patchFields[i] = data[i].load();
    return p;
}

bool SwarmProcessor::AtomicScene::tryLoad (Patch& destination, unsigned* knownGeneration) const noexcept
{
    const auto before = generation.load();
    if ((before & 1u) != 0 || (knownGeneration != nullptr && before == *knownGeneration))
        return false;
    const auto candidate = load();
    if (before != generation.load())
        return false;
    destination = candidate;
    if (knownGeneration != nullptr)
        *knownGeneration = before;
    return true;
}

juce::AudioProcessorValueTreeState::ParameterLayout SwarmProcessor::makeParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto add = [&layout] (const char* id, const char* label, float low, float high, float initial, float centre = 0.0f)
    {
        juce::NormalisableRange<float> range { low, high };
        if (centre > low && centre < high) range.setSkewForCentre (centre);
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID {id, 1}, label, range, initial));
    };
    add ("detuneA",  "A / Detune",   0.0f, 60.0f, 15.0f);
    add ("widthA",   "A / Width",    0.0f, 1.0f,  0.65f);
    add ("motionA",  "A / Motion",   0.0f, 1.0f,  0.17f);
    add ("detuneB",  "B / Detune",   0.0f, 60.0f, 29.0f);
    add ("widthB",   "B / Width",    0.0f, 1.0f,  0.83f);
    add ("motionB",  "B / Motion",   0.0f, 1.0f,  0.30f);
    add ("mix",      "Swarm Mix",    0.0f, 1.0f,  0.42f);
    add ("cutoff",   "Cutoff",     100.0f, 18000.0f, 9500.0f, 1700.0f);
    add ("resonance","Resonance",   0.0f, 1.0f,  0.12f);
    add ("drive",    "Drive",       0.0f, 1.0f,  0.10f);
    add ("attack",   "Attack",    0.005f, 3.0f,  0.015f, 0.15f);
    add ("release",  "Release",    0.03f, 8.0f,  0.70f, 0.65f);
    add ("output",   "Output",      0.0f, 1.0f,  0.78f);
    add ("morphX",   "Morph X",     0.0f, 1.0f,  0.5f);
    add ("morphY",   "Morph Y",     0.0f, 1.0f,  0.5f);
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID {"morphOn", 1}, "Morph Enable", false));
    add ("tuneA", "A / Tune", -12.0f, 12.0f, 0.0f);
    add ("densityA", "A / Density", 1.0f, 7.0f, 7.0f);
    add ("shapeA", "A / Shape", 0.0f, 1.0f, 0.20f);
    add ("tuneB", "B / Tune", -12.0f, 12.0f, 0.0f);
    add ("densityB", "B / Density", 1.0f, 7.0f, 7.0f);
    add ("shapeB", "B / Shape", 0.0f, 1.0f, 0.40f);
    add ("lfoRate", "Filter LFO Rate", 0.05f, 12.0f, 0.4f);
    add ("lfoDepth", "Filter LFO Depth", 0.0f, 1.0f, 0.0f);
    add ("delayMix", "Delay Mix", 0.0f, 0.75f, 0.0f);
    add ("delayTime", "Delay Time", 0.04f, 0.8f, 0.28f);
    add ("delayFeedback", "Delay Feedback", 0.0f, 0.78f, 0.32f);
    add ("lfoMix", "LFO to Swarm Mix", -1.0f, 1.0f, 0.0f);
    add ("lfoShape", "LFO to Wave Shape", -1.0f, 1.0f, 0.0f);
    add ("lfoDetune", "LFO to Detune", -1.0f, 1.0f, 0.0f);
    add ("lfoWave", "LFO Triangle to Sine", 0.0f, 1.0f, 0.0f);
    add ("lfoPoly", "LFO Global to Per Voice", 0.0f, 1.0f, 0.0f);
    add ("velocityShape", "Velocity to Wave Shape", -1.0f, 1.0f, 0.0f);
    add ("wheelCutoff", "Mod Wheel to Filter", -1.0f, 1.0f, 0.0f);
    const auto globalSetting = juce::AudioParameterChoiceAttributes{}.withAutomatable (false);
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID {"voiceBudget", 1}, "Voice Budget", voiceBudgetChoices(), 3, globalSetting));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID {"oscQuality", 1}, "DSP Quality", juce::StringArray {"Eco", "Precise"}, 1, globalSetting));
    add ("centerA", "A / Center", 0.0f, 1.0f, 0.5f);
    add ("pulseA", "A / Pulse Width", 0.08f, 0.92f, 0.5f);
    add ("centerB", "B / Center", 0.0f, 1.0f, 0.5f);
    add ("pulseB", "B / Pulse Width", 0.08f, 0.92f, 0.5f);
    add ("decay", "Amp Decay", 0.008f, 4.0f, 0.30f);
    add ("sustain", "Amp Sustain", 0.0f, 1.0f, 1.0f);
    add ("voiceFilter", "Voice Filter Mix", 0.0f, 1.0f, 0.0f);
    add ("filterDecay", "Tone Decay", 0.008f, 4.0f, 0.24f);
    add ("filterEnv", "Tone Envelope Depth", -1.0f, 1.0f, 0.0f);
    add ("filterMode", "Voice Filter Mode", 0.0f, 1.0f, 0.0f);
    add ("keyTrack", "Voice Filter Key Tracking", 0.0f, 1.0f, 0.0f);
    add ("spreadA", "A / Detune Curve", -1.0f, 1.0f, 0.0f);
    add ("panMotionA", "A / Pan Motion Trim", -1.0f, 1.0f, 0.0f);
    add ("ampMotionA", "A / Amp Motion Trim", -1.0f, 1.0f, 0.0f);
    add ("spreadB", "B / Detune Curve", -1.0f, 1.0f, 0.0f);
    add ("panMotionB", "B / Pan Motion Trim", -1.0f, 1.0f, 0.0f);
    add ("ampMotionB", "B / Amp Motion Trim", -1.0f, 1.0f, 0.0f);
    add ("routeDepth1", "Voice Modulation 1 Depth", -1.0f, 1.0f, 0.0f);
    add ("routeDepth2", "Voice Modulation 2 Depth", -1.0f, 1.0f, 0.0f);
    add ("chorusMix", "Chorus Mix", 0.0f, 0.75f, 0.0f);
    add ("chorusRate", "Chorus Rate", 0.05f, 4.0f, 0.62f);
    add ("chorusDepth", "Chorus Depth", 0.0f, 1.0f, 0.48f);
    add ("reverbMix", "Reverb Mix", 0.0f, 0.8f, 0.0f);
    add ("reverbDecay", "Reverb Decay", 0.25f, 8.0f, 1.7f);
    add ("reverbDamping", "Reverb Damping", 0.0f, 1.0f, 0.54f);
    const auto addNamed = [&layout] (const char* id, const char* label, float low, float high, float initial, float centre = 0.0f)
    {
        juce::NormalisableRange<float> range { low, high };
        if (centre > low && centre < high) range.setSkewForCentre (centre);
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID {id, 1}, juce::String::fromUTF8 (label), range, initial));
    };
    addNamed ("lifeA", "A / Vie", 0.0f, 1.0f, 0.0f);
    addNamed ("lifeB", "B / Vie", 0.0f, 1.0f, 0.5f);
    addNamed ("filterCharacter", "Filtre / Caractère", 0.0f, 1.0f, 0.5f);
    addNamed ("filterPush", "Filtre / Pousser", 0.0f, 1.0f, 0.0f);
    addNamed ("bassSplit", "Grave / Frontière", 20.0f, 400.0f, 90.0f, 110.0f);
    addNamed ("bassLevel", "Grave / Niveau", -12.0f, 12.0f, 0.0f);
    addNamed ("driveShape", "Saleté / Forme", 0.0f, 1.0f, 0.0f);
    addNamed ("driveBite", "Saleté / Mordant", 0.0f, 1.0f, 0.0f);
    addNamed ("driveMix", "Saleté / Sale-net", 0.0f, 1.0f, 1.0f);
    addNamed ("driveTone", "Saleté / Lissage", 500.0f, 18000.0f, 18000.0f, 3500.0f);
    addNamed ("metalMix", "Métal / Dosage", 0.0f, 1.0f, 0.0f);
    addNamed ("metalMode", "Métal / Anneau-FM", 0.0f, 1.0f, 0.0f);
    addNamed ("metalRatio", "Métal / Rapport", 0.25f, 8.0f, 1.41f, 1.41f);
    addNamed ("metalDecay", "Métal / Déclin", 0.02f, 8.0f, 8.0f, 0.6f);
    addNamed ("plateMix", "Tôle / Dosage", 0.0f, 1.0f, 0.0f);
    addNamed ("plateSize", "Tôle / Taille", 0.0f, 1.0f, 0.5f);
    addNamed ("plateDecay", "Tôle / Résonance", 0.1f, 8.0f, 1.2f, 1.2f);
    addNamed ("glide", "Glissé", 0.0f, 2.0f, 0.0f, 0.2f);
    addNamed ("unison", "Unisson", 1.0f, 4.0f, 1.0f);
    addNamed ("unisonDetune", "Unisson / Écart", 0.0f, 50.0f, 9.0f, 14.0f);
    addNamed ("unisonWidth", "Unisson / Largeur", 0.0f, 1.0f, 0.6f);
    addNamed ("bendRange", "Molette de hauteur", 0.0f, 24.0f, 2.0f);
    addNamed ("velocityLevel", "Vélocité / Volume", 0.0f, 1.0f, 0.72f);
    addNamed ("soundGain", "Niveau du son", -18.0f, 24.0f, 0.0f);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID {"voiceMode", 1}, "Jeu",
                juce::StringArray { "Poly", "Mono", juce::String::fromUTF8 ("Lié") }, 0));
    const juce::StringArray sources { "Enveloppe timbre", "Velocite", "LFO par note", "Molette CC1", "Variation par note" };
    const juce::StringArray destinations { "Filtre par note", "Onde A", "Onde B", "Mix A/B", "Detune A/B", "Pulse A/B" };
    for (int i = 1; i <= 2; ++i)
    {
        const auto n = juce::String (i);
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "voiceSource" + n, 1 },
                    "Voice Modulation " + n + " Source", sources, i - 1));
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "voiceTarget" + n, 1 },
                    "Voice Modulation " + n + " Target", destinations, i == 1 ? 0 : 2));
    }
    return layout;
}

juce::StringArray SwarmProcessor::voiceBudgetChoices()
{
    juce::StringArray choices;
    for (const int count : anks::voiceBudgets)
        choices.add (juce::String (count));
    return choices;
}

int SwarmProcessor::getVoiceBudget() const noexcept
{
    const int choice = juce::roundToInt (voiceBudget->load (std::memory_order_relaxed));
    return anks::voiceBudgets[static_cast<size_t> (juce::jlimit (0, static_cast<int> (anks::voiceBudgets.size()) - 1, choice))];
}

SwarmProcessor::SwarmProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "ANKSParameters", makeParameterLayout())
{
    clearMorphTrims();
    for (size_t i = 0; i < patchIds.size(); ++i)
    {
        const auto* id = patchIds[i];
        liveValues[i] = parameters.getRawParameterValue (id);
        const auto range = parameters.getParameter (id)->getNormalisableRange();
        const std::string_view key (id);
        const bool logarithmic = key == "cutoff" || key == "lfoRate" || key == "delayTime"
                                 || key == "attack" || key == "release" || key == "decay" || key == "filterDecay" || key == "chorusRate" || key == "reverbDecay"
                                 || key == "bassSplit" || key == "driveTone" || key == "metalRatio" || key == "metalDecay" || key == "plateDecay";
        knobRanges[i] = juce::NormalisableRange<double> {
            range.start, range.end,
            [range, logarithmic] (double low, double high, double value)
            {
                return logarithmic ? low * std::pow (high / low, value)
                                   : static_cast<double> (range.convertFrom0to1 (static_cast<float> (value)));
            },
            [range, logarithmic] (double low, double high, double value)
            {
                return logarithmic ? std::log (std::clamp (value, low, high) / low) / std::log (high / low)
                                   : static_cast<double> (range.convertTo0to1 (static_cast<float> (value)));
            },
            [range] (double, double, double value) { return range.snapToLegalValue (static_cast<float> (value)); }
        };
    }
    morphEnabled = parameters.getRawParameterValue ("morphOn");
    morphX = parameters.getRawParameterValue ("morphX");
    morphY = parameters.getRawParameterValue ("morphY");
    voiceBudget = parameters.getRawParameterValue ("voiceBudget");
    oscillatorQuality = parameters.getRawParameterValue ("oscQuality");
    voiceMode = parameters.getRawParameterValue ("voiceMode");
    for (size_t i = 0; i < routeSources.size(); ++i)
    {
        const auto n = juce::String (static_cast<int> (i) + 1);
        routeSources[i] = parameters.getRawParameterValue ("voiceSource" + n);
        routeDestinations[i] = parameters.getRawParameterValue ("voiceTarget" + n);
    }
    const auto defaults = factoryScenes();
    audioScenes = defaults;
    for (size_t i = 0; i < scenes.size(); ++i) scenes[i].store (defaults[i]);
    auditionKeyboard.addListener (this);
}

SwarmProcessor::~SwarmProcessor()
{
    auditionKeyboard.removeListener (this);
}

void SwarmProcessor::handleNoteOn (juce::MidiKeyboardState*, int, int note, float velocity)
{
    if (note >= firstKey && note <= lastKey)
        keyboardVelocity[static_cast<size_t> (note - firstKey)].store (velocity, std::memory_order_relaxed);
}

void SwarmProcessor::handleNoteOff (juce::MidiKeyboardState* state, int channel, int note, float)
{
    handleNoteOn (state, channel, note, 0.0f);
}

void SwarmProcessor::prepareToPlay (double sampleRate, int)
{
    auditionKeyboard.reset();
    for (auto& velocity : keyboardVelocity)
        velocity.store (0.0f, std::memory_order_relaxed);
    keyboardPlaying.fill (false);
    auditionChord.store (false, std::memory_order_relaxed);
    chordPlaying = false;
    soundingPreview = -1;
    previewNote.store (-1, std::memory_order_relaxed);
    outputPeak.store (0.0f, std::memory_order_relaxed);
    engine.setPatch (getEffectivePatch());
    engine.setQuality (oscillatorQuality->load (std::memory_order_relaxed) >= 0.5f ? anks::Quality::precise : anks::Quality::eco);
    engine.setOscillatorLayout (getOscillatorLayout());
    engine.prepare (sampleRate);
    motion.prepare (sampleRate);
    samplesPerMeterDecaySecond = std::max (1.0, sampleRate);
    engine.setVoiceLimit (getVoiceBudget());
    studio.prepare (sampleRate);
    activeVoiceCount.store (0, std::memory_order_relaxed);
}

void SwarmProcessor::releaseResources()
{
    engine.allNotesOff();
    activeVoiceCount.store (0, std::memory_order_relaxed);
}

bool SwarmProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet().isDisabled()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

anks::Patch SwarmProcessor::readLivePatch() const noexcept
{
    anks::Patch p;
    for (size_t i = 0; i < patchIds.size(); ++i)
        p.*patchFields[i] = liveValues[i]->load (std::memory_order_relaxed);
    return p;
}

void SwarmProcessor::captureScene (int sceneIndex)
{
    if (! juce::isPositiveAndBelow (sceneIndex, static_cast<int> (scenes.size())))
        return;
    const std::lock_guard<std::mutex> guard (sceneWriteMutex);
    scenes[static_cast<size_t> (sceneIndex)].store (readLivePatch());
}

anks::Patch SwarmProcessor::getScene (int sceneIndex) const
{
    const std::lock_guard<std::mutex> guard (sceneWriteMutex);
    if (juce::isPositiveAndBelow (sceneIndex, static_cast<int> (scenes.size())))
        return scenes[static_cast<size_t> (sceneIndex)].load();
    return {};
}

void SwarmProcessor::setSceneParameter (int sceneIndex, const juce::String& id, float value)
{
    if (! juce::isPositiveAndBelow (sceneIndex, static_cast<int> (scenes.size())) || ! std::isfinite (value))
        return;
    for (size_t i = 0; i < patchIds.size(); ++i)
    {
        if (id != patchIds[i])
            continue;
        const auto& range = parameters.getParameter (id)->getNormalisableRange();
        const std::lock_guard<std::mutex> guard (sceneWriteMutex);
        auto& scene = scenes[static_cast<size_t> (sceneIndex)];
        auto patch = scene.load();
        patch.*patchFields[i] = range.snapToLegalValue (value);
        scene.store (patch);
        return;
    }
}

void SwarmProcessor::recallScene (int sceneIndex)
{
    applyLivePatch (getScene (sceneIndex));
}

void SwarmProcessor::applyLivePatch (const Patch& patch, bool leaveMorph)
{
    const auto set = [this] (const char* id, float value)
    {
        auto* parameter = parameters.getParameter (id);
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        parameter->endChangeGesture();
    };
    if (leaveMorph)
        set ("morphOn", 0.0f);
    for (size_t i = 0; i < patchIds.size(); ++i)
        set (patchIds[i], patch.*patchFields[i]);
}

anks::OscillatorLayout SwarmProcessor::getOscillatorLayout() const noexcept
{
    anks::OscillatorLayout layout;
    for (size_t bank = 0; bank < layout.size(); ++bank)
        for (size_t slot = 0; slot < layout[bank].size(); ++slot)
        {
            const auto& edit = oscillatorLayout[bank][slot];
            layout[bank][slot] = { edit.semitones.load (std::memory_order_relaxed),
                                   edit.pan.load (std::memory_order_relaxed),
                                   edit.gain.load (std::memory_order_relaxed) };
        }
    return layout;
}

void SwarmProcessor::setOscillator (size_t bank, size_t slot, anks::OscillatorEdit edit) noexcept
{
    if (bank >= oscillatorLayout.size() || slot >= oscillatorLayout[bank].size())
        return;
    auto& target = oscillatorLayout[bank][slot];
    const auto limit = [] (float value, float lo, float hi, float fallback)
    {
        return std::isfinite (value) ? std::clamp (value, lo, hi) : fallback;
    };
    target.semitones.store (limit (edit.semitones, -24.0f, 24.0f, 0.0f), std::memory_order_relaxed);
    target.pan.store (limit (edit.pan, -1.0f, 1.0f, 0.0f), std::memory_order_relaxed);
    target.gain.store (limit (edit.gain, 0.0f, 2.0f, 1.0f), std::memory_order_relaxed);
}

void SwarmProcessor::replaceOscillators (const anks::OscillatorLayout& layout) noexcept
{
    for (size_t bank = 0; bank < layout.size(); ++bank)
        for (size_t slot = 0; slot < layout[bank].size(); ++slot)
            setOscillator (bank, slot, layout[bank][slot]);
}

juce::StringArray SwarmProcessor::factoryPresetNames()
{
    juce::StringArray names;
    for (const auto& entry : presets::catalogue())
        names.add (juce::String::fromUTF8 (entry.name));
    return names;
}

size_t SwarmProcessor::fieldIndex (const char* id) noexcept
{
    const std::string_view wanted (id);
    for (size_t i = 0; i < patchIds.size(); ++i)
        if (wanted == patchIds[i])
            return i;
    jassertfalse;
    return 0;
}

juce::String SwarmProcessor::getCornerName (int corner) const
{
    return juce::isPositiveAndBelow (corner, 4) ? cornerNames[static_cast<size_t> (corner)] : juce::String();
}

void SwarmProcessor::rememberSound()
{
    juce::MemoryBlock state;
    getSoundState (state);
    if (! history.empty() && history.back() == state)
        return;
    if (history.size() == 24)
        history.erase (history.begin());
    history.push_back (std::move (state));
}

void SwarmProcessor::undoSound()
{
    if (history.empty())
        return;
    const auto state = history.back(); // the sound only: the song and the mixer stay as they are
    history.pop_back();
    mutator.forget();
    restoreSound (state);
}

void SwarmProcessor::restoreSound (const juce::MemoryBlock& state)
{
    // Voice budget, quality and tempo belong to the session, not to the sound.
    const float budget = voiceBudget->load(), quality = oscillatorQuality->load();
    const float tempo = motion.getTempo();
    const bool host = motion.followsHost();
    setSoundState (state.getData(), static_cast<int> (state.getSize()));
    motion.setTempo (tempo, host);
    setChoice ("voiceBudget", budget);
    setChoice ("oscQuality", quality);
}

void SwarmProcessor::setChoice (const char* id, float value)
{
    auto* parameter = parameters.getParameter (id);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

void SwarmProcessor::replaceSound (const Patch& live, const std::array<Patch, 4>& corners)
{
    applyLivePatch (live, false);
    const std::lock_guard<std::mutex> guard (sceneWriteMutex);
    for (size_t i = 0; i < scenes.size(); ++i)
        scenes[i].store (corners[i]);
}

void SwarmProcessor::scaleVolume (float factor)
{
    auto live = readLivePatch();
    std::array<Patch, 4> corners;
    for (int i = 0; i < 4; ++i)
        corners[static_cast<size_t> (i)] = getScene (i);
    const float change = 20.0f * std::log10 (factor);
    live.soundGain = std::clamp (live.soundGain + change, -18.0f, 24.0f);
    for (auto& corner : corners)
        corner.soundGain = std::clamp (corner.soundGain + change, -18.0f, 24.0f);
    replaceSound (live, corners);
}

bool SwarmProcessor::saveSound (const juce::File& file)
{
    const auto target = file.withFileExtension (".swarm");
    if (! target.getParentDirectory().createDirectory())
        return false;
    const auto previousName = soundName;
    const int previousIndex = factoryIndex;
    soundName = target.getFileNameWithoutExtension();
    factoryIndex = -1;
    juce::MemoryBlock state;
    getSoundState (state);
    if (target.replaceWithData (state.getData(), state.getSize()))
        return true;
    soundName = previousName;
    factoryIndex = previousIndex;
    return false;
}

bool SwarmProcessor::loadSound (const juce::File& file)
{
    juce::MemoryBlock state;
    if (file.getSize() <= 0 || file.getSize() > 1024 * 1024 || ! file.loadFileAsData (state))
        return false;
    const auto xml = getXmlFromBinary (state.getData(), static_cast<int> (state.getSize()));
    if (xml == nullptr || ! xml->hasTagName (parameters.state.getType().toString()))
        return false;
    rememberSound();
    mutator.forget();
    restoreSound (state);
    soundName = file.getFileNameWithoutExtension();
    factoryIndex = -1;
    return true;
}

void SwarmProcessor::loadFactoryPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, factoryPresetNames().size()))
        return;
    rememberSound();
    mutator.forget();
    const auto sound = presets::build (index);
    const auto cycleSeconds = sound.cycleSeconds;
    clearMorphTrims();
    replaceOscillators (sound.layout);
    applyLivePatch (sound.patch);
    {
        const std::lock_guard<std::mutex> guard (sceneWriteMutex);
        for (size_t i = 0; i < scenes.size(); ++i)
            scenes[i].store (sound.corners[i]);
    }
    cornerNames = sound.cornerNames;
    soundName = factoryPresetNames()[index];
    factoryIndex = index;
    const float tempo = motion.getTempo();
    const bool host = motion.followsHost();
    motion.restore ({});
    motion.setTempo (tempo, host);
    if (cycleSeconds > 0.0f)
    {
        unsigned revision = 0;
        auto lane = motion.getLane (0, revision);
        lane.playing = true;
        lane.seconds = cycleSeconds;
        if (index != 5)
        {
            lane.nodeCount = 5;
            lane.nodes[0] = { 0.0f, 0.18f, 0.7f };
            lane.nodes[1] = { index == 23 ? 0.12f : 0.37f, 0.96f, -0.43f };
            lane.nodes[2] = { 0.53f, 0.1f, 0.58f };
            lane.nodes[3] = { 0.71f, index == 24 ? 0.74f : 0.41f, -0.52f };
            lane.nodes[4] = { 1.0f, 0.18f, 0.0f };
        }
        motion.setLane (0, lane, true);
        if (index == 5)
        {
            lane.beatDivision = 5; // Two quarter-note beats.
            lane.nodeCount = 5;
            lane.nodes[0] = { 0.0f, 0.87f, 0.8f };
            lane.nodes[1] = { 0.16f, 0.15f, -0.5f };
            lane.nodes[2] = { 0.42f, 0.2f, 0.5f };
            lane.nodes[3] = { 0.72f, 0.75f, -0.65f };
            lane.nodes[4] = { 1.0f, 0.87f, 0.0f };
            const auto route = [] (const char* id, float depth)
            {
                const auto found = std::find_if (patchIds.begin(), patchIds.end(), [id] (const char* field)
                {
                    return juce::String (field) == id;
                });
                jassert (found != patchIds.end());
                return MotionSequencer::Route { static_cast<int> (found - patchIds.begin()), depth };
            };
            lane.routes = { route ("mix", 0.78f), route ("pulseB", 0.9f), route ("reverbMix", 0.55f) };
            motion.setLane (0, lane, true, 2);
            lane.playing = false;
            motion.setLane (0, lane, true, 3);
            lane.playing = true;
            lane.beatDivision = 7;
            lane.nodes[1] = { 0.31f, 0.92f, 0.28f };
            lane.nodes[2] = { 0.62f, 0.12f, -0.35f };
            lane.routes = { route ("drive", 0.75f), route ("chorusMix", 0.7f), route ("cutoff", 0.32f) };
            motion.setLane (0, lane, true, 4);
        }
    }
    setChoice ("voiceSource1", static_cast<float> (sound.sources[0]));
    setChoice ("voiceTarget1", static_cast<float> (sound.destinations[0]));
    setChoice ("voiceSource2", static_cast<float> (sound.sources[1]));
    setChoice ("voiceTarget2", static_cast<float> (sound.destinations[1]));
    setChoice ("voiceMode", static_cast<float> (sound.voiceMode));
    setChoice ("morphX", sound.morphX);
    setChoice ("morphY", sound.morphY);
    setChoice ("morphOn", sound.morphing ? 1.0f : 0.0f);
}

anks::VoiceRoutes SwarmProcessor::readVoiceRoutes() const noexcept
{
    anks::VoiceRoutes routes;
    for (size_t i = 0; i < routes.size(); ++i)
    {
        routes[i].source = static_cast<anks::VoiceRoute::Source> (
            std::clamp (juce::roundToInt (routeSources[i]->load (std::memory_order_relaxed)), 0, 4));
        routes[i].destination = static_cast<anks::VoiceRoute::Destination> (
            std::clamp (juce::roundToInt (routeDestinations[i]->load (std::memory_order_relaxed)), 0, 5));
    }
    return routes;
}

anks::Patch SwarmProcessor::readBlendedScenes() const noexcept
{
    std::array<Patch, 4> corners = factoryScenes();
    for (size_t i = 0; i < corners.size(); ++i)
        scenes[i].tryLoad (corners[i]);
    return anks::interpolateScenes (corners, morphX->load(), morphY->load());
}

void SwarmProcessor::setMorphParameter (size_t field, float value) noexcept
{
    if (field >= patchFields.size() || ! std::isfinite (value))
        return;
    const auto& range = knobRanges[field];
    const auto base = range.convertTo0to1 (readBlendedScenes().*patchFields[field]);
    const auto desired = range.convertTo0to1 (std::clamp (static_cast<double> (value), range.start, range.end));
    const auto delta = desired - base;
    const auto headroom = delta > 0.0 ? 1.0 - base : base;
    auto trim = 0.0;
    if (desired <= 0.0)
        trim = -1.0;
    else if (desired >= 1.0)
        trim = 1.0;
    else if (headroom > 0.0)
        trim = std::clamp (delta / headroom, -1.0, 1.0);
    morphTrims[field].store (static_cast<float> (trim), std::memory_order_relaxed);
}

void SwarmProcessor::clearMorphTrims() noexcept
{
    for (auto& trim : morphTrims)
        trim.store (0.0f, std::memory_order_relaxed);
}

void SwarmProcessor::applyMorphTrims (Patch& patch) const noexcept
{
    for (size_t i = 0; i < patchFields.size(); ++i)
    {
        const auto trim = morphTrims[i].load (std::memory_order_relaxed);
        if (std::abs (trim) < 0.000001f)
            continue;
        const auto& range = knobRanges[i];
        auto& value = patch.*patchFields[i];
        const auto position = range.convertTo0to1 (value);
        const auto retouched = position + trim * (trim > 0.0f ? 1.0 - position : position);
        value = static_cast<float> (range.convertFrom0to1 (retouched));
    }
}

anks::Patch SwarmProcessor::getEffectivePatch() const noexcept
{
    if (morphEnabled->load (std::memory_order_relaxed) < 0.5f)
        return readLivePatch();
    auto patch = readBlendedScenes();
    applyMorphTrims (patch);
    return patch;
}

void SwarmProcessor::setAuditionChord (bool playing) noexcept
{
    auditionChord.store (playing, std::memory_order_relaxed);
}

void SwarmProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) return;

    anks::Patch target;
    std::optional<std::array<float, 4>> motionWeights;
    const auto transport = studio.beginBlock (numSamples, engine);
    const float padX = morphX->load (std::memory_order_relaxed), padY = morphY->load (std::memory_order_relaxed);
    if (morphEnabled->load (std::memory_order_relaxed) >= 0.5f)
    {
        motionWeights = anks::sceneWeights (padX, padY);
        target = blendAudioScenes (padX, padY);
    }
    else
    {
        target = readLivePatch();
    }
    engine.setOscillatorLayout (getOscillatorLayout());
    engine.setVoiceRoutes (readVoiceRoutes());
    engine.setVoiceMode (static_cast<anks::VoiceMode> (std::clamp (juce::roundToInt (voiceMode->load (std::memory_order_relaxed)), 0, 2)));
    MotionSequencer::HostClock clock;
    if (motion.followsHost())
        if (auto* playHead = getPlayHead())
            if (const auto position = playHead->getPosition())
            {
                if (const auto bpm = position->getBpm())
                    clock.bpm = *bpm;
                if (const auto ppq = position->getPpqPosition())
                    clock.ppq = *ppq;
                clock.playing = position->getIsPlaying();
            }
    if (! motion.followsHost() && transport.beat)
    {
        // The curves counted in beats run in step with the sequencer.
        clock.bpm = transport.tempo;
        clock.ppq = transport.beat;
        clock.internal = true;
    }
    const bool animated = motion.beginBlock (clock, motionWeights);
    if (! animated)
        engine.setPatch (target);
    engine.setVoiceLimit (getVoiceBudget());
    engine.setQuality (oscillatorQuality->load (std::memory_order_relaxed) >= 0.5f ? anks::Quality::precise : anks::Quality::eco);
    if (wrapperType == wrapperType_Standalone)
    {
        for (size_t i = 0; i < keyboardVelocity.size(); ++i)
        {
            const float velocity = keyboardVelocity[i].load (std::memory_order_relaxed);
            if ((velocity > 0.0f) != keyboardPlaying[i])
            {
                keyboardPlaying[i] = velocity > 0.0f;
                engine.noteOn (firstKey + static_cast<int> (i), velocity);
            }
        }
        const bool requested = auditionChord.load (std::memory_order_relaxed);
        if (requested != chordPlaying)
        {
            chordPlaying = requested;
            for (const int note : {36, 40, 43, 47})
                if (chordPlaying)
                    engine.noteOn (note, 0.78f);
                else
                    engine.noteOff (note);
        }
    }

    if (const int wanted = previewNote.exchange (-1, std::memory_order_relaxed); wanted >= 0)
    {
        if (soundingPreview >= 0)
            engine.noteOff (soundingPreview);
        soundingPreview = wanted;
        previewRemaining = static_cast<int> (samplesPerMeterDecaySecond * 0.9);
        engine.noteOn (wanted, 0.82f);
    }
    if (soundingPreview >= 0 && (previewRemaining -= numSamples) <= 0)
    {
        engine.noteOff (soundingPreview);
        soundingPreview = -1;
    }

    float peak = 0.0f;
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    auto event = midi.begin();
    const auto end = midi.end();
    anks::Patch played = target;
    int nextMotionSample = 0;
    bool wasDriven = false;
    juce::Point<float> pad { padX, padY };
    const auto shapeSound = [&] (int sample)
    {
        played = target;
        const bool driven = studio.drivesSound();
        wasDriven = driven;
        pad = { padX, padY };
        if (driven)
        {
            if (const auto moved = studio.readPad(); moved.x || moved.y)
            {
                pad = { moved.x.value_or (padX), moved.y.value_or (padY) };
                played = blendAudioScenes (pad.x, pad.y);
            }
            studio.shape (played, knobRanges);
        }
        if (animated)
            motion.apply (played, knobRanges, sample);
        engine.setPatch (played);
        nextMotionSample = sample + motion.getUpdateInterval();
    };
    for (int sample = 0; sample < numSamples; ++sample)
    {
        bool reshape = (animated || studio.drivesSound()) && sample >= nextMotionSample;
        while (const auto* due = studio.nextEvent (sample))
        {
            // A step sets the sound first, then plays its note.
            if (reshape && due->kind == anks::kinetakt::Kind::On)
            {
                shapeSound (sample);
                reshape = false;
            }
            reshape |= studio.applyEvent (engine);
        }
        if (reshape || (wasDriven && ! studio.drivesSound()))
            shapeSound (sample);
        while (event != end && (*event).samplePosition <= sample)
        {
            const auto metadata = *event;
            ++event;
            // Events used here fit in three bytes. Ignore SysEx before constructing a MidiMessage.
            if (metadata.numBytes > 3)
                continue;
            const auto message = metadata.getMessage();
            studio.recordKeyboard (message, sample);
            if (studio.playKeyboard (message))
                continue;
            if (message.isNoteOn())
                engine.noteOn (message.getNoteNumber(), message.getFloatVelocity(), message.getChannel());
            else if (message.isNoteOff())
                engine.noteOff (message.getNoteNumber(), message.getChannel());
            else if (message.isPitchWheel())
                engine.setPitchBend (message.getPitchWheelValue(), message.getChannel());
            else if (message.isController() && message.getControllerNumber() == 64)
                engine.setSustainPedal (message.getControllerValue() >= 64, message.getChannel());
            else if (message.isController() && message.getControllerNumber() == 1)
                engine.setModWheel (message.getControllerValue());
            else if (message.isAllNotesOff() || message.isAllSoundOff())
                engine.allNotesOff (message.getChannel());
        }
        engine.renderSample (left[sample], right[sample]);
        studio.mix (left[sample], right[sample]);
        peak = std::max ({peak, std::abs (left[sample]), std::abs (right[sample])});
    }
    motion.endBlock (numSamples, played);
    studio.endBlock (numSamples);
    padDriven.store (pad.x != padX || pad.y != padY, std::memory_order_relaxed);
    playedPadX.store (pad.x, std::memory_order_relaxed);
    playedPadY.store (pad.y, std::memory_order_relaxed);
    const auto previousPeak = outputPeak.load (std::memory_order_relaxed);
    const auto decay = static_cast<float> (std::exp (-numSamples / (0.175 * samplesPerMeterDecaySecond)));
    outputPeak.store (std::max (peak, previousPeak * decay), std::memory_order_relaxed);
    appliedCutoff.store (engine.getFilterCutoff(), std::memory_order_relaxed);
    activeVoiceCount.store (engine.getActiveVoiceCount(), std::memory_order_relaxed);
}

anks::Patch SwarmProcessor::blendAudioScenes (float x, float y) noexcept
{
    bool changed = x != lastMorphX || y != lastMorphY;
    for (size_t i = 0; i < scenes.size(); ++i)
        if (scenes[i].tryLoad (audioScenes[i], &audioGenerations[i]))
            changed = true;
    if (changed)
    {
        lastMorphX = x;
        lastMorphY = y;
        cachedMorph = anks::interpolateScenes (audioScenes, x, y);
    }
    auto patch = cachedMorph;
    applyMorphTrims (patch);
    return patch;
}

namespace
{
constexpr char projectMark[] = "SWARMPRJ"; // eight letters, then a ValueTree in JUCE's binary form
constexpr int projectMarkSize = 8;
}

juce::File SwarmProcessor::projectFolder() { return presets::userFolder().getChildFile ("Projets"); }

bool SwarmProcessor::saveProject (const juce::File& file)
{
    const auto target = file.withFileExtension (".swarmprojet");
    juce::MemoryBlock state;
    getStateInformation (state);
    return target.getParentDirectory().createDirectory() && target.replaceWithData (state.getData(), state.getSize());
}

bool SwarmProcessor::loadProject (const juce::File& file)
{
    juce::MemoryBlock state;
    if (file.getSize() < projectMarkSize || file.getSize() > 1024ll * 1024ll * 1024ll || ! file.loadFileAsData (state)
        || std::memcmp (state.getData(), projectMark, static_cast<size_t> (projectMarkSize)) != 0)
        return false;
    history.clear();
    mutator.forget();
    setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    return true;
}

void SwarmProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    juce::ValueTree project { "SwarmProject" };
    juce::MemoryBlock sound;
    getSoundState (sound);
    project.setProperty ("sound", sound, nullptr);
    project.addChild (studio.save(), -1, nullptr);
    juce::MemoryOutputStream stream (destination, false);
    stream.write (projectMark, static_cast<size_t> (projectMarkSize));
    project.writeToStream (stream);
}

void SwarmProcessor::setStateInformation (const void* data, int size)
{
    if (size <= projectMarkSize || std::memcmp (data, projectMark, static_cast<size_t> (projectMarkSize)) != 0)
    {
        // A project made before 0.15.0 holds the sound alone.
        if (getXmlFromBinary (data, size) != nullptr)
        {
            studio.clear();
            setSoundState (data, size);
        }
        return;
    }
    const auto project = juce::ValueTree::readFromData (static_cast<const char*> (data) + projectMarkSize, static_cast<size_t> (size - projectMarkSize));
    if (! project.hasType ("SwarmProject"))
        return;
    const auto* sound = project["sound"].getBinaryData();
    studio.restore (project.getChildWithName ("Studio"));
    if (sound != nullptr)
        setSoundState (sound->getData(), static_cast<int> (sound->getSize()));
}

void SwarmProcessor::getSoundState (juce::MemoryBlock& destination)
{
    auto state = parameters.copyState();
    juce::ValueTree sceneState { "SwarmScenes" };
    for (int s = 0; s < 4; ++s)
    {
        juce::ValueTree child { "Scene" };
        child.setProperty ("index", s, nullptr);
        if (cornerNames[static_cast<size_t> (s)].isNotEmpty())
            child.setProperty ("name", cornerNames[static_cast<size_t> (s)], nullptr);
        const auto p = getScene (s);
        for (size_t i = 0; i < patchFields.size(); ++i)
            child.setProperty ("p" + juce::String (static_cast<int> (i)), p.*patchFields[i], nullptr);
        sceneState.addChild (child, -1, nullptr);
    }
    state.addChild (sceneState, -1, nullptr);
    juce::ValueTree identity { "Sound" };
    identity.setProperty ("name", soundName, nullptr);
    identity.setProperty ("factory", factoryIndex, nullptr);
    state.addChild (identity, -1, nullptr);
    juce::ValueTree trimState { "MorphTrims" };
    for (size_t i = 0; i < patchIds.size(); ++i)
    {
        const auto trim = morphTrims[i].load (std::memory_order_relaxed);
        if (std::abs (trim) >= 0.000001f)
            trimState.setProperty (patchIds[i], trim, nullptr);
    }
    state.addChild (trimState, -1, nullptr);
    juce::ValueTree oscillatorState { "Oscillators" };
    const auto layout = getOscillatorLayout();
    for (size_t bank = 0; bank < layout.size(); ++bank)
        for (size_t slot = 0; slot < layout[bank].size(); ++slot)
        {
            const auto& edit = layout[bank][slot];
            if (edit.semitones == 0.0f && edit.pan == 0.0f && edit.gain == 1.0f)
                continue;
            juce::ValueTree item { "Oscillator" };
            item.setProperty ("bank", static_cast<int> (bank), nullptr);
            item.setProperty ("slot", static_cast<int> (slot), nullptr);
            item.setProperty ("pitch", edit.semitones, nullptr);
            item.setProperty ("pan", edit.pan, nullptr);
            item.setProperty ("gain", edit.gain, nullptr);
            oscillatorState.addChild (item, -1, nullptr);
        }
    state.addChild (oscillatorState, -1, nullptr);
    state.addChild (motion.save(), -1, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destination);
}

void SwarmProcessor::setSoundState (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto restored = juce::ValueTree::fromXml (*xml);
        if (! restored.isValid() || ! restored.hasType (parameters.state.getType())) return;
        const auto identity = restored.getChildWithName ("Sound");
        soundName = identity.isValid() ? identity["name"].toString().substring (0, 60) : juce::String ("Son du projet");
        factoryIndex = static_cast<int> (identity.getProperty ("factory", -1));
        if (! juce::isPositiveAndBelow (factoryIndex, factoryPresetNames().size()))
            factoryIndex = -1;
        if (identity.isValid()) restored.removeChild (identity, nullptr);
        cornerNames = {};
        const auto scenesNode = restored.getChildWithName ("SwarmScenes");
        if (scenesNode.isValid())
        {
            const std::lock_guard<std::mutex> guard (sceneWriteMutex);
            for (int childIndex = 0; childIndex < scenesNode.getNumChildren(); ++childIndex)
            {
                const auto child = scenesNode.getChild (childIndex);
                const int slot = static_cast<int> (child.getProperty ("index", -1));
                if (slot < 0 || slot >= 4) continue;
                cornerNames[static_cast<size_t> (slot)] = child["name"].toString().substring (0, 16);
                Patch patch;
                for (size_t i = 0; i < patchFields.size(); ++i)
                {
                    const auto key = "p" + juce::String (static_cast<int> (i));
                    if (child.hasProperty (key))
                    {
                        const auto value = static_cast<float> (child.getProperty (key));
                        const auto& range = parameters.getParameter (patchIds[i])->getNormalisableRange();
                        if (std::isfinite (value))
                            patch.*patchFields[i] = std::clamp (value, range.start, range.end);
                    }
                }
                scenes[static_cast<size_t> (slot)].store (patch);
            }
        }
        // Keep only APVTS data in the parameter tree. Scene values are managed atomically.
        if (scenesNode.isValid()) restored.removeChild (scenesNode, nullptr);
        const auto trimNode = restored.getChildWithName ("MorphTrims");
        for (size_t i = 0; i < patchIds.size(); ++i)
        {
            const auto trim = static_cast<float> (trimNode.getProperty (patchIds[i], 0.0f));
            morphTrims[i].store (std::isfinite (trim) ? std::clamp (trim, -1.0f, 1.0f) : 0.0f,
                                 std::memory_order_relaxed);
        }
        if (trimNode.isValid()) restored.removeChild (trimNode, nullptr);
        auto oscillatorState = restored.getChildWithName ("Oscillators");
        anks::OscillatorLayout layout {};
        for (const auto& item : oscillatorState)
        {
            const int bank = static_cast<int> (item.getProperty ("bank", -1));
            const int slot = static_cast<int> (item.getProperty ("slot", -1));
            if (item.hasType ("Oscillator") && bank >= 0 && bank < 2 && slot >= 0 && slot < anks::oscillatorsPerSwarm)
                layout[static_cast<size_t> (bank)][static_cast<size_t> (slot)] = {
                    static_cast<float> (item.getProperty ("pitch", 0.0f)),
                    static_cast<float> (item.getProperty ("pan", 0.0f)),
                    static_cast<float> (item.getProperty ("gain", 1.0f))
                };
        }
        replaceOscillators (layout);
        if (oscillatorState.isValid()) restored.removeChild (oscillatorState, nullptr);
        const auto motionNode = restored.getChildWithName ("MotionSequencer");
        motion.restore (motionNode);
        if (motionNode.isValid()) restored.removeChild (motionNode, nullptr);
        const auto appendMissing = [&restored] (const char* id, float value)
        {
            if (restored.getChildWithProperty ("id", id).isValid())
                return;
            juce::ValueTree entry { "PARAM" };
            entry.setProperty ("id", id, nullptr);
            entry.setProperty ("value", value, nullptr);
            restored.addChild (entry, -1, nullptr);
        };
        const Patch previousDefaults;
        for (size_t i = originalPatchFieldCount; i < patchIds.size(); ++i)
            appendMissing (patchIds[i], previousDefaults.*patchFields[i]);
        // Old projects retain the original oscillator mode and eight-note limit.
        appendMissing ("voiceBudget", 3.0f);
        appendMissing ("oscQuality", 0.0f);
        appendMissing ("voiceMode", 0.0f);
        appendMissing ("voiceSource1", 0.0f);
        appendMissing ("voiceSource2", 1.0f);
        appendMissing ("voiceTarget1", 0.0f);
        appendMissing ("voiceTarget2", 2.0f);
        parameters.replaceState (restored);
    }
}

juce::AudioProcessorEditor* SwarmProcessor::createEditor()
{
    return new SwarmEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SwarmProcessor(); }
