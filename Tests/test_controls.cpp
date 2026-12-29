#include "../Source/PluginProcessor.h"
#include <cmath>
#include <iostream>
#include <numeric>
#include <vector>

namespace
{
constexpr int blockSize = 256;
constexpr double sampleRate = 48000.0;

template <typename ComponentType = juce::Slider>
ComponentType* findControl (juce::Component& parent, const juce::String& id)
{
    if (parent.getComponentID() == id)
        return dynamic_cast<ComponentType*> (&parent);

    for (auto* child : parent.getChildren())
        if (auto* slider = findControl<ComponentType> (*child, id))
            return slider;

    return nullptr;
}

// Open means that every parent up to the window is shown.
bool isOpen (const juce::Component& item, const juce::Component& window)
{
    for (const auto* c = &item; c != nullptr && c != &window; c = c->getParentComponent())
        if (! c->isVisible())
            return false;
    return true;
}

void setParameter (SwarmProcessor& processor, const char* id, float value)
{
    auto* parameter = processor.parameters.getParameter (id);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

std::vector<float> render (SwarmProcessor& processor, bool withModWheel = false, bool withBend = false)
{
    processor.prepareToPlay (sampleRate, blockSize);
    juce::AudioBuffer<float> audio (2, blockSize);
    juce::MidiBuffer midi;
    if (withModWheel)
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, 110), 0);
    if (withBend)
        midi.addEvent (juce::MidiMessage::pitchWheel (1, 14000), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 52, 0.85f), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 59, 0.8f), 0);
    std::vector<float> result;
    for (int block = 0; block < 180; ++block)
    {
        if (block == 100)
            for (const int note : {52, 59})
                midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
        processor.processBlock (audio, midi);
        midi.clear();
        for (int channel = 0; channel < 2; ++channel)
            result.insert (result.end(), audio.getReadPointer (channel),
                           audio.getReadPointer (channel) + blockSize);
    }
    return result;
}

double rms (const std::vector<float>& signal, const std::vector<float>* comparison = nullptr)
{
    double sum = 0.0;
    for (size_t i = 0; i < signal.size(); ++i)
    {
        const auto sample = signal[i] - (comparison != nullptr ? (*comparison)[i] : 0.0f);
        sum += static_cast<double> (sample) * sample;
    }
    return std::sqrt (sum / static_cast<double> (signal.size()));
}

bool checkControl (const char* id)
{
    SwarmProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* slider = findControl (*editor, id);
    const juce::String name (id);
    // These settings are played with buttons, or set by the presets themselves.
    const bool withoutKnob = name.startsWith ("life") || name == "voiceFilter" || name == "filterMode" || name == "filterCharacter"
                          || name == "driveShape" || name == "metalMode" || name == "soundGain";
    if (slider == nullptr && ! withoutKnob)
    {
        std::cout << "No knob for " << id << '\n';
        return false;
    }
    setParameter (processor, "voiceFilter", 0.0f);
    setParameter (processor, "filterCharacter", 0.0f);
    setParameter (processor, "lifeB", 0.0f);
    if (name.endsWith ("A") || name.endsWith ("B"))
        setParameter (processor, "mix", name.endsWith ("A") ? 0.0f : 1.0f);

    if (name == "lfoRate" || name == "lfoWave")
        setParameter (processor, "lfoDepth", 0.85f);
    if (name == "lfoPoly")
        setParameter (processor, "lfoShape", 0.7f);
    if (name == "delayTime" || name == "delayFeedback")
        setParameter (processor, "delayMix", 0.65f);

    if (name == "decay")
        setParameter (processor, "sustain", 0.18f);
    if (name == "voiceFilter")
        setParameter (processor, "filterEnv", 0.8f);
    if (name == "voiceFilter" || name == "filterDecay" || name == "filterEnv" || name == "filterMode"
        || name == "keyTrack" || name == "routeDepth1")
    {
        setParameter (processor, "cutoff", 680.0f);
        if (name != "voiceFilter")
            setParameter (processor, "voiceFilter", 1.0f);
        if (name == "filterDecay")
            setParameter (processor, "filterEnv", 0.8f);
    }

    if (name == "chorusRate" || name == "chorusDepth")
        setParameter (processor, "chorusMix", 0.65f);
    if (name == "reverbDecay" || name == "reverbDamping")
        setParameter (processor, "reverbMix", 0.75f);

    if (name == "filterPush")
        setParameter (processor, "filterCharacter", 1.0f);
    if (name.startsWith ("drive") && name != "drive")
        setParameter (processor, "drive", 0.8f);
    if (name == "bassSplit" || name == "bassLevel")
    {
        setParameter (processor, "drive", 0.8f);
        setParameter (processor, "bassSplit", 160.0f);
    }
    if (name.startsWith ("metal") && name != "metalMix")
        setParameter (processor, "metalMix", 0.7f);
    if (name.startsWith ("plate") && name != "plateMix")
        setParameter (processor, "plateMix", 0.7f);
    if (name.startsWith ("unison") && name != "unison")
        setParameter (processor, "unison", 2.0f);
    const auto& course = processor.parameters.getParameter (id)->getNormalisableRange();
    const auto turn = [&] (bool up)
    {
        if (slider != nullptr)
            slider->setValue (up ? slider->getMaximum() : slider->getMinimum(), juce::sendNotificationSync);
        else
            setParameter (processor, id, up ? course.end : course.start);
    };
    turn (false);
    const auto lowParam = processor.parameters.getRawParameterValue (id)->load();
    const auto low = render (processor, name == "wheelCutoff", name == "bendRange");
    turn (true);
    const auto highParam = processor.parameters.getRawParameterValue (id)->load();
    const auto high = render (processor, name == "wheelCutoff", name == "bendRange");

    const auto relativeDifference = rms (low, &high) / std::max (rms (low), rms (high));
    std::cout << "LIVE " << id << " " << lowParam << " -> "
              << highParam << ", relative signal difference " << relativeDifference << '\n';
    const bool response = lowParam < highParam && std::isfinite (relativeDifference)
                          && relativeDifference > 0.02;
    return response && (name != "output" || rms (low) < 0.0001);
}

bool checkFactorySounds()
{
    auto processor = std::make_unique<SwarmProcessor>();
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
    auto* menu = findControl<juce::ComboBox> (*editor, "factory-preset");
    if (menu == nullptr || menu->getNumItems() < 41)
        return false;
    for (int id = 1; id <= 41; ++id)
    {
        menu->setSelectedId (id, juce::sendNotificationSync);
        const auto audio = render (*processor);
        if (! std::isfinite (rms (audio)) || rms (audio) < 0.001)
            return false;
    }
    menu->setSelectedId (2, juce::sendNotificationSync);
    const auto bass = render (*processor);
    menu->setSelectedId (4, juce::sendNotificationSync);
    const auto pluck = render (*processor);
    const bool audible = rms (bass) > 0.005 && rms (pluck) > 0.003
                      && rms (bass, &pluck) / rms (bass) > 0.35;
    menu->setSelectedId (6, juce::sendNotificationSync);
    unsigned revision = 0;
    const auto lane = processor->motion.getLane (0, revision);
    return audible && processor->getEffectivePatch().voiceFilter > 0.99f
           && lane.playing && lane.routes[0].field >= 0;
}

bool checkOscillatorEditor()
{
    auto processor = std::make_unique<SwarmProcessor>();
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
    auto* view = findControl<juce::TextButton> (*editor, "show-oscillators");
    auto* pitch = findControl (*editor, "osc-pitch");
    auto* pan = findControl (*editor, "osc-pan");
    auto* gain = findControl (*editor, "osc-gain");
    if (view == nullptr || pitch == nullptr || pan == nullptr || gain == nullptr)
        return false;
    view->onClick();
    setParameter (*processor, "mix", 0.0f);
    setParameter (*processor, "densityA", 1.0f);
    const auto baseline = render (*processor);
    pitch->setValue (7.0, juce::sendNotificationSync);
    pan->setValue (60.0, juce::sendNotificationSync);
    gain->setValue (33.0, juce::sendNotificationSync);
    const auto changed = render (*processor);
    juce::MemoryBlock state;
    processor->getStateInformation (state);
    auto reopened = std::make_unique<SwarmProcessor>();
    reopened->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    const auto settings = reopened->getOscillatorLayout();
    const auto played = render (*reopened);
    return pitch->isVisible() && rms (baseline, &changed) / rms (baseline) > 0.3
           && std::abs (settings[0][3].semitones - 7.0f) < 0.001f
           && std::abs (settings[0][3].pan - 0.6f) < 0.001f
           && std::abs (settings[0][3].gain - 0.33f) < 0.001f
           && std::abs (settings[1][3].gain - 1.0f) < 0.001f
           && rms (played, &changed) < 0.0001;
}

bool checkSequencerClock()
{
    auto processor = std::make_unique<SwarmProcessor>();
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
    auto* view = findControl<juce::TextButton> (*editor, "show-sequencer");
    auto* select = findControl<juce::ComboBox> (*editor, "seq-beats");
    auto* bpm = findControl (*editor, "seq-bpm");
    auto* play = findControl<juce::TextButton> (*editor, "seq-play");
    if (view == nullptr || select == nullptr || bpm == nullptr || play == nullptr)
        return false;
    view->onClick();
    select->setSelectedId (5, juce::sendNotificationSync);
    bpm->setValue (90.0, juce::sendNotificationSync);
    play->onClick();
    auto& motion = processor->motion;
    motion.prepare (sampleRate);
    motion.beginBlock();
    motion.endBlock (10000, {});
    motion.beginBlock();
    motion.endBlock (6000, {});
    const auto internalPhase = motion.getPhase (0);

    motion.setTempo (90.0f, true);
    motion.beginBlock ({ 120.0, 7.0, true });
    motion.endBlock (6000, {});
    const auto hostPhase = motion.getPhase (0);
    motion.beginBlock ({ 120.0, 1.5, false });
    motion.endBlock (6000, {});
    const auto stoppedPhase = motion.getPhase (0);

    juce::MemoryBlock state;
    processor->getStateInformation (state);
    auto restored = std::make_unique<SwarmProcessor>();
    restored->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    unsigned revision = 0;
    const auto clockLane = restored->motion.getLane (0, revision);
    return std::abs (internalPhase - 0.25f) < 0.001f
           && std::abs (hostPhase - 0.625f) < 0.001f
           && std::abs (stoppedPhase - 0.75f) < 0.001f
           && std::abs (restored->motion.getTempo() - 90.0f) < 0.01f
           && restored->motion.followsHost() && clockLane.beatDivision == 4;
}

bool checkMorphMotion()
{
    auto processor = std::make_unique<SwarmProcessor>();
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
    auto* view = findControl<juce::TextButton> (*editor, "show-sequencer");
    auto* scope = findControl<juce::ComboBox> (*editor, "seq-scope");
    auto* rebound = findControl<juce::TextButton> (*editor, "seq-rebound");
    auto* undo = findControl<juce::TextButton> (*editor, "seq-undo");
    auto* shared = findControl<juce::TextButton> (*editor, "seq-shared");
    auto* pad = findControl<juce::Component> (*editor, "morph-pad");
    if (view == nullptr || scope == nullptr || rebound == nullptr || undo == nullptr
        || shared == nullptr || pad == nullptr)
        return false;
    view->onClick();
    auto& motion = processor->motion;
    scope->setSelectedId (2, juce::sendNotificationSync);
    const bool inherits = ! motion.hasCornerLane (0, 1);
    rebound->onClick();
    const bool forked = motion.hasCornerLane (0, 1) && shared->isVisible();
    undo->onClick();
    const bool reverted = ! motion.hasCornerLane (0, 1);
    rebound->onClick();
    shared->onClick();
    bool passed = inherits && forked && reverted && ! motion.hasCornerLane (0, 1);

    // Every corner has the same base sound here, so all audible differences
    // come from the selected sequencer routes.
    setParameter (*processor, "mix", 0.5f);
    setParameter (*processor, "drive", 0.5f);
    for (int corner = 0; corner < 4; ++corner)
        processor->captureScene (corner);
    unsigned revision = 0;
    auto lane = motion.getLane (0, revision);
    lane.curve.fill (1.0f);
    lane.routes = {{{ 6, 0.6f }, {}, {}}};
    lane.playing = true;
    motion.setLane (0, lane);
    lane.curve.fill (0.25f);
    lane.routes = {{{ 9, 0.8f }, {}, {}}};
    motion.setLane (0, lane, false, 2);
    lane.playing = false;
    motion.setLane (0, lane, false, 3);

    const auto at = [] (SwarmProcessor& instance, bool morph, float x, float y)
    {
        setParameter (instance, "morphOn", morph ? 1.0f : 0.0f);
        setParameter (instance, "morphX", x);
        setParameter (instance, "morphY", y);
        instance.prepareToPlay (sampleRate, blockSize);
        juce::AudioBuffer<float> audio (2, blockSize);
        juce::MidiBuffer midi;
        instance.processBlock (audio, midi);
        auto played = instance.getEffectivePatch();
        instance.motion.readPlayback (played);
        return played;
    };
    const auto driveRange = processor->getKnobRange (9);
    const auto baseDrive = driveRange.convertTo0to1 (0.5);
    const auto close = [] (double first, double second) { return std::abs (first - second) < 0.00015; };
    const auto cornerA = at (*processor, true, 0.0f, 0.0f);
    const auto cornerB = at (*processor, true, 1.0f, 0.0f);
    const auto cornerC = at (*processor, true, 0.0f, 1.0f);
    const auto middle = at (*processor, true, 0.5f, 0.0f);
    const auto live = at (*processor, false, 1.0f, 0.0f);
    passed = passed && close (cornerA.mix, 0.8) && close (cornerB.mix, 0.5)
        && close (driveRange.convertTo0to1 (cornerB.drive), baseDrive - 0.2)
        && close (cornerC.mix, 0.5) && close (middle.mix, 0.65)
        && close (driveRange.convertTo0to1 (middle.drive), baseDrive - 0.1) && close (live.mix, 0.8);

    // Two recorded gestures aimed at the same knob are blended by the two scene weights.
    lane.playing = lane.recorded = true;
    lane.routes = {{{ 6, 1.0f }, {}, {}}};
    lane.curve.fill (0.1f);
    motion.setLane (0, lane, false, 1);
    lane.curve.fill (0.9f);
    lane.beatDivision = 5;
    motion.setLane (0, lane, false, 2);
    const auto recorded = at (*processor, true, 0.25f, 0.0f);
    passed = passed && close (recorded.mix, 0.30);
    setParameter (*processor, "morphX", 0.0f);
    const auto soundA = render (*processor);
    setParameter (*processor, "morphX", 1.0f);
    const auto soundB = render (*processor);

    juce::MemoryBlock state;
    processor->getStateInformation (state);
    auto restored = std::make_unique<SwarmProcessor>();
    restored->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    const auto restoredB = restored->motion.getLane (0, revision, 2);
    const auto recalled = at (*restored, true, 0.25f, 0.0f);
    passed = passed && restored->motion.hasCornerLane (0, 3) && restoredB.beatDivision == 5
        && restoredB.recorded && close (recalled.mix, recorded.mix) && rms (soundA, &soundB) > 0.005;
    restored->motion.restore ({});
    passed = passed && ! restored->motion.hasCornerLane (0, 1) && ! restored->motion.hasCornerLane (0, 2);
    std::cout << "Morph motion: A " << cornerA.mix << ", B " << cornerB.mix << ", C " << cornerC.mix
              << ", halfway " << middle.mix << ", recorded blend " << recorded.mix
              << ", audible difference " << rms (soundA, &soundB) << '\n';
    return passed;
}

bool checkMotionSequencer()
{
    SwarmProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* view = findControl<juce::TextButton> (*editor, "show-sequencer");
    auto* play = findControl<juce::TextButton> (*editor, "seq-play");
    auto* record = findControl<juce::TextButton> (*editor, "seq-record");
    auto* learn = findControl<juce::TextButton> (*editor, "seq-learn");
    auto* secondTrack = findControl<juce::TextButton> (*editor, "seq-track-2");
    auto* curve = findControl<juce::Component> (*editor, "seq-curve");
    auto* time = findControl (*editor, "seq-time");
    auto* level = findControl (*editor, "seq-value");
    auto* duration = findControl (*editor, "seq-duration");
    auto* mix = findControl (*editor, "mix");
    if (view == nullptr || play == nullptr || record == nullptr || learn == nullptr || secondTrack == nullptr
        || curve == nullptr || time == nullptr || level == nullptr || duration == nullptr || mix == nullptr)
        return false;
    view->onClick();
    unsigned revision = 0;
    const auto example = processor.motion.getLane (0, revision);
    bool passed = curve->isShowing() || curve->getParentComponent()->isVisible();
    for (int repetition = 0; repetition < 3; ++repetition)
    {
        const auto levelAt = [&example, repetition] (double phase)
        {
            return MotionSequencer::evaluate (example.curve, (repetition + phase) / 3.0);
        };
        passed = passed && levelAt (0.32) > 0.94f && levelAt (0.61) < 0.09f
                 && std::abs (levelAt (0.73) - 0.34f) < 0.01f;
    }

    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const juce::Point<float> start { 41.0f, static_cast<float> (curve->getHeight()) - 36.0f };
    const juce::Point<float> end { static_cast<float> (curve->getWidth()) - 28.0f, 20.0f };
    const auto mouse = [&] (juce::Point<float> position, bool dragging)
    {
        return juce::MouseEvent (source, position, juce::ModifierKeys::leftButtonModifier,
                                 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, curve, curve, now, start, now, 1, dragging);
    };
    curve->mouseDown (mouse (start, false));
    curve->mouseDrag (mouse (end, true));
    curve->mouseUp (mouse (end, true));
    auto drawn = processor.motion.getLane (0, revision);
    passed = passed && MotionSequencer::evaluate (drawn.curve, 0.25) < 0.44f
             && MotionSequencer::evaluate (drawn.curve, 0.75) > 0.64f;

    time->setValue (50.0, juce::sendNotificationSync);
    level->setValue (91.25, juce::sendNotificationSync);
    learn->onClick();
    {
        const juce::Slider::ScopedDragNotification move (*mix);
        mix->setValue (0.56, juce::sendNotificationSync);
    }
    drawn = processor.motion.getLane (0, revision);
    passed = passed && std::abs (MotionSequencer::evaluate (drawn.curve, 0.5) - 0.9125f) < 0.0001f
             && drawn.routes[2].field >= 0
             && juce::String (SwarmProcessor::patchParameterIds[static_cast<size_t> (drawn.routes[2].field)]) == "mix";

    duration->setValue (0.6, juce::sendNotificationSync);
    const auto direct = render (processor);
    play->onClick();
    const auto animated = render (processor);
    const auto difference = rms (direct, &animated) / rms (direct);
    passed = passed && difference > 0.2 && std::abs (processor.getEffectivePatch().mix - 0.56f) < 0.0001f;
    play->onClick();

    auto* segments = findControl<juce::TextButton> (*editor, "seq-segments");
    auto* undo = findControl<juce::TextButton> (*editor, "seq-undo");
    auto* bend = findControl (*editor, "seq-bend");
    if (segments == nullptr || undo == nullptr || bend == nullptr)
        return false;
    segments->onClick();
    const juce::Point<float> nodePick { curve->getWidth() * 0.37f, curve->getHeight() * 0.42f };
    curve->mouseDown (mouse (nodePick, false));
    curve->mouseUp (mouse (nodePick, false));
    const auto straight = processor.motion.getLane (0, revision);
    bend->setValue (90.0, juce::sendNotificationSync);
    const auto bent = processor.motion.getLane (0, revision);
    const auto changedNode = std::find_if (bent.nodes.begin(), bent.nodes.end(),
                                           [] (const auto& node) { return node.bend > 0.85f; });
    passed = passed && bent.nodeCount >= 17 && changedNode != bent.nodes.end()
             && std::inner_product (straight.curve.begin(), straight.curve.end(), bent.curve.begin(), 0.0f,
                                    std::plus<float>(), [] (float a, float b) { return std::abs (a - b); }) > 0.1f;
    undo->onClick();
    const auto undone = processor.motion.getLane (0, revision);
    passed = passed && undone.curve == straight.curve;
    bend->setValue (80.0, juce::sendNotificationSync);
    const auto savedSegments = processor.motion.getLane (0, revision);
    auto* zoom = findControl<juce::ComboBox> (*editor, "seq-zoom");
    auto* copyShape = findControl<juce::TextButton> (*editor, "seq-copy");
    auto* pasteShape = findControl<juce::TextButton> (*editor, "seq-paste");
    if (zoom == nullptr || copyShape == nullptr || pasteShape == nullptr)
        return false;
    zoom->setSelectedId (3, juce::sendNotificationSync);
    copyShape->onClick();
    secondTrack->onClick();
    pasteShape->onClick();
    const auto copied = processor.motion.getLane (1, revision);
    passed = passed && copied.nodeCount == savedSegments.nodeCount && copied.curve == savedSegments.curve
             && copied.routes[0].field == -1;
    segments->onClick();

    secondTrack->onClick();
    record->onClick();
    {
        const juce::Slider::ScopedDragNotification move (*mix);
        juce::Thread::sleep (12);
        mix->setValue (0.89, juce::sendNotificationSync);
        juce::Thread::sleep (12);
        mix->setValue (0.22, juce::sendNotificationSync);
    }
    record->onClick();
    const auto take = processor.motion.getLane (1, revision);
    passed = passed && take.recorded && take.playing
             && std::abs (take.curve.front() - 0.56f) < 0.01f
             && *std::max_element (take.curve.begin(), take.curve.end()) > 0.85f
             && std::abs (take.curve.back() - 0.22f) < 0.01f
             && take.routes[0].field == drawn.routes[2].field && take.routes[0].depth > 0.999f;

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    SwarmProcessor reopened;
    reopened.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    const auto reloaded = reopened.motion.getLane (1, revision);
    const auto loadedSegments = reopened.motion.getLane (0, revision);
    passed = passed && loadedSegments.nodeCount == savedSegments.nodeCount
             && std::abs (loadedSegments.nodes[0].bend - 0.80f) < 0.001f
             && std::abs (MotionSequencer::evaluate (loadedSegments.curve, 0.025)
                         - MotionSequencer::evaluate (savedSegments.curve, 0.025)) < 0.0001f;
    const auto recorded = render (reopened);
    play->onClick();
    const auto stopped = render (processor);
    const auto recordedDifference = rms (recorded, &stopped) / rms (stopped);
    passed = passed && reloaded.playing && reloaded.recorded
             && std::abs (reloaded.curve.front() - take.curve.front()) < 0.00002f
             && std::abs (reloaded.seconds - take.seconds) < 0.0001f
             && recordedDifference > 0.2 && std::abs (reopened.getEffectivePatch().mix - 0.22f) < 0.0001f;
    std::cout << "Motion sequencer: linked LFO relative difference " << difference
              << ", recorded gesture difference " << recordedDifference
              << ", first and last positions " << take.curve.front() << " / " << take.curve.back() << '\n';
    return passed;
}
}

namespace
{
bool report (const char* name, bool passed)
{
    std::cout << (passed ? "ok     " : "ECHEC  ") << name << '\n';
    return passed;
}

bool checkMutator()
{
    auto processor = std::make_unique<SwarmProcessor>();
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
    processor->loadFactoryPreset (7);
    const auto start = processor->getLivePatch();
    const auto startScene = processor->getScene (3);
    auto& mutator = processor->mutator;
    mutator.locked[Mutator::swarmA] = mutator.locked[Mutator::envelopes] = mutator.locked[Mutator::filter] = true;
    bool lockedStill = true, moved = false;
    double quietest = 1.0e9, loudest = 0.0;
    for (int i = 0; i < 12; ++i)
    {
        mutator.mutate (0.8f);
        const auto now = processor->getLivePatch();
        const auto scene = processor->getScene (3);
        for (size_t field = 0; field < anks::patchFields.size(); ++field)
        {
            const auto member = anks::patchFields[field];
            const int block = Mutator::blockOf (field);
            const bool same = std::abs (now.*member - start.*member) < 0.002f * std::max (1.0f, std::abs (start.*member));
            const bool sceneSame = std::abs (scene.*member - startScene.*member) < 0.002f * std::max (1.0f, std::abs (startScene.*member));
            if (block == Mutator::swarmA || block == Mutator::envelopes || block == Mutator::filter)
                lockedStill = lockedStill && same && sceneSame;
            else if (block >= 0)
                moved = moved || ! same;
        }
        const auto level = rms (render (*processor));
        quietest = std::min (quietest, level);
        loudest = std::max (loudest, level);
    }
    bool passed = report ("Mutator : ce qui est verrouille ne bouge pas", lockedStill);
    passed = report ("Mutator : le reste bouge", moved) && passed;
    std::cout << "Mutator levels: " << quietest << " .. " << loudest << '\n';
    passed = report ("Mutator : aucun essai muet", quietest > 0.002) && passed;
    passed = report ("Mutator : historique limite a 8", mutator.getTrials().size() == Mutator::historySize && mutator.getTrials()[0].number == 0) && passed;

    mutator.keep();
    const auto kept = processor->getLivePatch();
    mutator.mutate (0.9f);
    mutator.discard();
    const auto back = processor->getLivePatch();
    passed = report ("Mutator : JETER revient au son garde", std::abs (back.drive - kept.drive) < 0.001f && std::abs (back.mix - kept.mix) < 0.001f
                     && std::abs (back.metalMix - kept.metalMix) < 0.001f) && passed;
    mutator.select (0);
    passed = report ("Mutator : le depart est retrouve", std::abs (processor->getLivePatch().drive - start.drive) < 0.001f
                     && std::abs (processor->getLivePatch().detuneB - start.detuneB) < 0.02f) && passed;

    processor->loadFactoryPreset (4);
    const auto before = processor->getLivePatch();
    setParameter (*processor, "voiceBudget", 1.0f);
    processor->loadFactoryPreset (30);
    processor->undoSound();
    passed = report ("ANNULER revient au preset d'avant", std::abs (processor->getLivePatch().cutoff - before.cutoff) < 1.0f
                     && processor->getSoundName() == "Train de scies" && processor->getVoiceBudget() == 2) && passed;
    return passed;
}

bool checkGestureAndFiles()
{
    const auto folder = juce::File::createTempFile ("swarm");
    folder.createDirectory();
    const auto wav = folder.getChildFile ("porte.wav");
    constexpr int rate = 22050, length = rate * 2;
    {
        juce::AudioBuffer<float> audio (1, length);
        double phase = 0.0;
        for (int i = 0; i < length; ++i)
        {
            // Two knocks. The pitch rises from beginning to end.
            const double t = static_cast<double> (i) / rate;
            const double knock = std::exp (-6.0 * t) + (t > 1.0 ? 0.7 * std::exp (-6.0 * (t - 1.0)) : 0.0);
            phase += juce::MathConstants<double>::twoPi * (200.0 + 2000.0 * t) / rate;
            audio.setSample (0, i, static_cast<float> (0.8 * knock * std::sin (phase)));
        }
        std::unique_ptr<juce::OutputStream> stream (wav.createOutputStream());
        const auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions{}.withSampleRate (rate).withNumChannels (1).withBitsPerSample (16));
        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (audio, 0, length))
            return false;
    }
    const auto reading = gesture::read (wav);
    if (! reading.has_value())
        return report ("Geste : lecture du WAV", false);
    const auto at = [&] (float seconds) { return reading->volume[static_cast<size_t> (seconds / reading->seconds * 2048.0f)]; };
    bool passed = report ("Geste : duree", reading->seconds > 1.6f && reading->seconds < 2.02f);
    passed = report ("Geste : volume suit les deux chocs", at (0.03f) > 0.75f && at (0.9f) < 0.3f && at (1.03f) > 0.6f && at (1.7f) < 0.35f) && passed;
    passed = report ("Geste : brillance monte", reading->brightness[60] < 0.35f && reading->brightness[1500] > 0.7f) && passed;
    passed = report ("Geste : un fichier faux est refuse", ! gesture::read (folder.getChildFile ("rien.wav")).has_value()) && passed;

    auto processor = std::make_unique<SwarmProcessor>();
    processor->loadFactoryPreset (33);
    unsigned revision = 0;
    auto lane = processor->motion.getLane (1, revision);
    lane.curve = reading->volume;
    lane.recorded = lane.playing = true;
    lane.routes[0] = { static_cast<int> (SwarmProcessor::fieldIndex ("plateMix")), 0.8f };
    processor->motion.setLane (1, lane, true);
    processor->motion.setSourceName (1, reading->name);
    const auto file = folder.getChildFile ("Mon frottement.swarm");
    passed = report ("Son : enregistrement", processor->saveSound (file)) && passed;
    auto other = std::make_unique<SwarmProcessor>();
    passed = report ("Son : ouverture", other->loadSound (file)) && passed;
    passed = report ("Son : nom, coins, geste et pad reviennent", other->getSoundName() == "Mon frottement" && other->getCornerName (0) == "IMPACT"
                     && other->motion.getSourceName (1) == "porte.wav" && other->motion.getLane (1, revision).routes[0].field == lane.routes[0].field
                     && std::abs (other->getEffectivePatch().metalMix - processor->getEffectivePatch().metalMix) < 0.0001f) && passed;
    const auto sound = render (*processor), again = render (*other);
    std::cout << "Reopened difference " << rms (sound, &again) / rms (sound) << '\n';
    passed = report ("Son : identique apres reouverture", rms (sound, &again) < 0.0001) && passed;
    folder.deleteRecursively();
    return passed;
}

bool checkButtons()
{
    auto processor = std::make_unique<SwarmProcessor>();
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
    const auto press = [&] (const char* id)
    {
        auto* button = findControl<juce::Button> (*editor, id);
        if (button == nullptr || ! button->onClick)
        {
            std::cout << "Missing button " << id << '\n';
            return false;
        }
        button->onClick();
        return true;
    };
    bool passed = press ("lifeA-2") && press ("filterCharacter-3") && press ("driveShape-3") && press ("metal-2") && press ("voiceMode-3");
    const auto p = processor->getLivePatch();
    passed = report ("Boutons : vivant, agressif, pliee, FM, lie", passed && p.lifeA > 0.5f && p.filterCharacter > 0.99f && p.driveShape > 0.99f
                     && p.metalMode > 0.99f && p.metalMix > 0.3f && processor->parameters.getRawParameterValue ("voiceMode")->load() > 1.5f);
    passed = press ("lifeA-1") && press ("metal-3") && passed;
    passed = report ("Boutons : stable, metal coupe", processor->getLivePatch().lifeA < 0.001f && processor->getLivePatch().metalMix < 0.001f) && passed;

    // The same buttons in MORPH, then on a single corner.
    setParameter (*processor, "morphOn", 1.0f);
    setParameter (*processor, "morphX", 0.5f);
    setParameter (*processor, "morphY", 0.5f);
    passed = press ("filterCharacter-3") && passed;
    passed = report ("Boutons : en MORPH", processor->getEffectivePatch().filterCharacter > 0.99f && processor->getScene (0).filterCharacter < 0.01f) && passed;
    passed = press ("reset-morph-trims") && press ("edit-corner") && press ("corner-C") && press ("filterCharacter-2") && passed;
    passed = report ("Boutons : sur un seul coin", std::abs (processor->getScene (2).filterCharacter - 0.5f) < 0.01f && processor->getScene (1).filterCharacter < 0.01f) && passed;

    // Every page opens at every size and keeps its controls inside.
    bool inside = true;
    for (const auto* page : { "show-morpher", "show-filter", "show-playing", "show-modulation", "show-oscillators", "show-mutator", "show-presets", "show-sequencer" })
    {
        passed = press (page) && passed;
        std::function<void (juce::Component&)> visit = [&] (juce::Component& c)
        {
            for (auto* child : c.getChildren())
                if (child->isVisible() && dynamic_cast<juce::Viewport*> (&c) == nullptr)
                {
                    if (dynamic_cast<juce::Button*> (child) != nullptr || dynamic_cast<juce::Slider*> (child) != nullptr || dynamic_cast<juce::ComboBox*> (child) != nullptr)
                        if (! c.getLocalBounds().contains (child->getBounds()) || child->getWidth() < 12)
                        {
                            inside = false;
                            std::cout << "Outside on " << page << ": " << child->getComponentID() << ' ' << child->getBounds().toString() << '\n';
                        }
                    visit (*child);
                }
        };
        visit (*editor);
    }
    return report ("Interface : rien ne deborde", inside) && passed;
}
}

int main()
{
    const juce::ScopedJuceInitialiser_GUI juce;
    const bool newFeatures = [] { const bool a = checkMutator(), b = checkGestureAndFiles(), c = checkButtons(); return a && b && c; }();
    bool passed = newFeatures;
    passed = report ("Courbes", checkMotionSequencer()) && report ("Sons d'usine", checkFactorySounds()) && report ("Oscillateurs", checkOscillatorEditor()) && report ("Tempo", checkSequencerClock()) && passed;
    passed = checkMorphMotion() && passed;
    for (const auto* id : SwarmProcessor::patchParameterIds)
    {
        const bool alive = checkControl (id);
        if (! alive)
            report (id, false);
        passed = alive && passed;
    }
    {
        SwarmProcessor controls;
        std::unique_ptr<juce::AudioProcessorEditor> editor (controls.createEditor());
        const auto* hostRate = controls.parameters.getParameter ("lfoRate");
        auto* rateDial = findControl (*editor, "lfoRate");
        auto* voices = findControl<juce::ComboBox> (*editor, "voiceBudget");
        auto* delay = findControl<juce::TextButton> (*editor, "show-delay");
        auto* delayTime = findControl (*editor, "delayTime");
        if (rateDial == nullptr || voices == nullptr || delay == nullptr || delayTime == nullptr)
            return 1;
        const double potMidpoint = rateDial->proportionOfLengthToValue (0.5);
        passed = passed && std::abs (potMidpoint - std::sqrt (0.05 * 12.0)) < 0.001
                 && std::abs (hostRate->convertFrom0to1 (0.5f) - 6.025f) < 0.001f
                 && std::abs (rateDial->getDoubleClickReturnValue() - 0.4) < 0.001
                 && ! isOpen (*rateDial, *editor) && ! isOpen (*delayTime, *editor);
        delay->onClick();
        passed = passed && isOpen (*delayTime, *editor) && ! isOpen (*rateDial, *editor);

        voices->setSelectedId (6, juce::sendNotificationSync);
        controls.prepareToPlay (sampleRate, blockSize);
        juce::AudioBuffer<float> audio (2, blockSize);
        juce::MidiBuffer midi;
        for (int note = 48; note < 64; ++note)
            midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
        controls.processBlock (audio, midi);
        passed = passed && controls.getActiveVoiceCount() == 16;
        voices->setSelectedId (3, juce::sendNotificationSync);
        midi.clear();
        controls.processBlock (audio, midi);
        passed = passed && controls.getActiveVoiceCount() == 4;
        std::cout << "Visual / automation LFO midpoint: " << potMidpoint << " / "
                  << hostRate->convertFrom0to1 (0.5f) << " Hz. Voice count after reduction: "
                  << controls.getActiveVoiceCount() << '\n';
    }

    {
        SwarmProcessor playing;
        setParameter (playing, "morphOn", 1.0f);
        setParameter (playing, "morphX", 0.0f);
        setParameter (playing, "morphY", 1.0f);
        std::unique_ptr<juce::AudioProcessorEditor> editor (playing.createEditor());
        auto* cutoff = findControl (*editor, "scene-cutoff");
        auto* reset = findControl<juce::TextButton> (*editor, "reset-morph-trims");
        if (cutoff == nullptr || reset == nullptr || ! cutoff->isVisible())
            return 1;
        const auto cornerA = playing.getScene (0).cutoff;
        const auto cornerC = playing.getScene (2).cutoff;
        const auto base = render (playing);
        cutoff->setValue (320.0, juce::sendNotificationSync);
        const auto changed = render (playing);
        const auto retouchedC = playing.getEffectivePatch().cutoff;
        setParameter (playing, "morphX", 1.0f);
        const auto retouchedD = playing.getEffectivePatch().cutoff;
        juce::MemoryBlock state;
        playing.getStateInformation (state);
        SwarmProcessor restored;
        restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        reset->onClick();
        const auto difference = rms (base, &changed) / rms (base);
        passed = passed && difference > 0.2 && std::abs (retouchedC - 320.0f) < 0.1f
                 && retouchedD > retouchedC + 10.0f
                 && std::abs (restored.getEffectivePatch().cutoff - retouchedD) < 0.1f
                 && std::abs (playing.getEffectivePatch().cutoff - playing.getScene (3).cutoff) < 0.1f
                 && std::abs (playing.getScene (0).cutoff - cornerA) < 0.1f
                 && std::abs (playing.getScene (2).cutoff - cornerC) < 0.1f;
        std::cout << "Direct MORPH cutoff at corner C: " << cornerC << " -> " << retouchedC
                  << " Hz, relative signal difference " << difference << '\n';
    }

    {
        SwarmProcessor editing;
        setParameter (editing, "morphOn", 1.0f);
        setParameter (editing, "morphX", 0.25f);
        setParameter (editing, "morphY", 0.0f);
        std::unique_ptr<juce::AudioProcessorEditor> editor (editing.createEditor());
        auto* cornerB = findControl<juce::TextButton> (*editor, "corner-B");
        auto* editCorner = findControl<juce::TextButton> (*editor, "edit-corner");
        auto* cutoff = findControl (*editor, "scene-cutoff");
        if (cornerB == nullptr || editCorner == nullptr || cutoff == nullptr || ! cutoff->isVisible())
            return 1;

        const auto liveCutoff = editing.parameters.getRawParameterValue ("cutoff")->load();
        const auto cutoffA = editing.getScene (0).cutoff;
        const auto initial = editing.getEffectivePatch().cutoff;
        const auto before = render (editing);
        editCorner->onClick();
        cornerB->onClick();
        passed = passed && std::abs (cutoff->getValue() - editing.getScene (1).cutoff) < 0.1f
                 && std::abs (editing.getEffectivePatch().cutoff - initial) < 0.1f;

        cutoff->setValue (100.0, juce::sendNotificationSync);
        const auto effective = editing.getEffectivePatch().cutoff;
        const auto expected = std::pow (cutoffA, 0.75f) * std::pow (100.0f, 0.25f);
        const auto after = render (editing);
        juce::MemoryBlock saved;
        editing.getStateInformation (saved);
        SwarmProcessor restoredEdit;
        restoredEdit.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
        passed = passed && std::abs (effective - expected) < 0.1f && rms (before, &after) > 0.001
                 && std::abs (editing.getScene (0).cutoff - cutoffA) < 0.1f
                 && std::abs (editing.getScene (1).cutoff - 100.0f) < 0.1f
                 && std::abs (editing.parameters.getRawParameterValue ("cutoff")->load() - liveCutoff) < 0.1f
                 && editing.parameters.getRawParameterValue ("morphOn")->load() > 0.5f
                 && std::abs (editing.parameters.getRawParameterValue ("morphX")->load() - 0.25f) < 0.0001f
                 && std::abs (editing.parameters.getRawParameterValue ("morphY")->load()) < 0.0001f
                 && std::abs (restoredEdit.getEffectivePatch().cutoff - effective) < 0.1f;
        std::cout << "Scene B edit at fixed XY: " << initial << " -> " << effective << " Hz\n";
    }

    SwarmProcessor morph;
    setParameter (morph, "morphOn", 1.0f);
    setParameter (morph, "morphX", 0.0f);
    setParameter (morph, "morphY", 0.0f);
    const auto top = render (morph);
    setParameter (morph, "morphY", 1.0f);
    const auto bottom = render (morph);
    const auto scene = morph.getEffectivePatch();
    passed = passed && rms (top, &bottom) > 0.02 && std::abs (scene.cutoff - morph.getScene (2).cutoff) < 0.1f;
    morph.recallScene (2);
    passed = passed && morph.parameters.getRawParameterValue ("morphOn")->load() < 0.5f
             && std::abs (morph.getEffectivePatch().cutoff - scene.cutoff) < 0.1f;
    juce::MemoryBlock state;
    setParameter (morph, "delayMix", 0.5f);
    morph.captureScene (2);
    setParameter (morph, "voiceBudget", 5.0f);
    setParameter (morph, "oscQuality", 1.0f);
    morph.getStateInformation (state);
    SwarmProcessor reopened;
    reopened.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    passed = passed && reopened.getVoiceBudget() == 16
             && reopened.parameters.getRawParameterValue ("oscQuality")->load() > 0.5f
             && std::abs (reopened.getEffectivePatch().cutoff - scene.cutoff) < 0.1f
             && std::abs (reopened.getScene (2).delayMix - 0.5f) < 0.001f;

    // Before 0.15.0 the state was this XML alone.
    state.reset();
    morph.getSoundState (state);
    const auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), static_cast<int> (state.getSize()));
    auto oldState = juce::ValueTree::fromXml (*xml);
    oldState.removeChild (oldState.getChildWithName ("MotionSequencer"), nullptr);
    for (const auto* id : {"delayMix", "voiceBudget", "oscQuality", "lfoShape"})
        oldState.removeChild (oldState.getChildWithProperty ("id", id), nullptr);
    for (auto sceneNode : oldState.getChildWithName ("SwarmScenes"))
    {
        sceneNode.removeProperty ("p21", nullptr);
        sceneNode.removeProperty ("p25", nullptr); // lfoShape did not exist in v0.7.
    }
    juce::MemoryBlock oldBinary;
    const auto oldXml = oldState.createXml();
    juce::AudioProcessor::copyXmlToBinary (*oldXml, oldBinary);
    reopened.setStateInformation (oldBinary.getData(), static_cast<int> (oldBinary.getSize()));
    unsigned motionRevision = 0;
    passed = passed && reopened.getVoiceBudget() == 8
             && reopened.parameters.getRawParameterValue ("oscQuality")->load() < 0.5f
             && std::abs (reopened.getEffectivePatch().lfoShape) < 0.001f
             && std::abs (reopened.getScene (2).lfoShape) < 0.001f
             && reopened.getEffectivePatch().delayMix < 0.001f
             && reopened.getScene (2).delayMix < 0.001f
             && ! reopened.motion.getLane (0, motionRevision).playing;

    juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Standalone);
    SwarmProcessor standalone;
    juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
    std::unique_ptr<juce::AudioProcessorEditor> standaloneEditor (standalone.createEditor());
    standalone.prepareToPlay (sampleRate, blockSize);
    auto* piano = findControl<juce::TextButton> (*standaloneEditor, "show-piano");
    auto* keys = findControl<juce::MidiKeyboardComponent> (*standaloneEditor, "keyboard");
    if (piano == nullptr || keys == nullptr)
        return 1;
    piano->setToggleState (true, juce::dontSendNotification);
    piano->onClick();
    const bool keyboardVisible = isOpen (*keys, *standaloneEditor) && ! keys->getBounds().isEmpty();

    juce::AudioBuffer<float> audio (2, blockSize);
    juce::MidiBuffer midi;
    standalone.processBlock (audio, midi);
    const bool silentWithoutInput = audio.getMagnitude (0, blockSize) == 0.0f;
    standalone.auditionKeyboard.noteOn (1, 60, 0.85f);
    for (int block = 0; block < 16; ++block)
    {
        midi.clear();
        standalone.processBlock (audio, midi);
    }
    const auto keyboardPeak = audio.getMagnitude (0, blockSize);
    std::cout << "Standalone keyboard signal peak: " << keyboardPeak << '\n';
    standalone.prepareToPlay (sampleRate, blockSize);
    auto* audition = findControl<juce::TextButton> (*standaloneEditor, "audition-chord");
    if (audition == nullptr)
        return 1;
    audition->setToggleState (true, juce::dontSendNotification);
    audition->onClick();
    for (int block = 0; block < 16; ++block)
        standalone.processBlock (audio, midi);
    const auto chordPeak = audio.getMagnitude (0, blockSize);
    std::cout << "Standalone chord signal peak: " << chordPeak << '\n';
    report ("Reglages et memoire", passed);
    report ("Standalone : piano visible", keyboardVisible);
    report ("Standalone : silence sans note", silentWithoutInput);
    return passed && keyboardVisible && silentWithoutInput && keyboardPeak > 0.01f
           && chordPeak > 0.01f ? 0 : 1;
}
