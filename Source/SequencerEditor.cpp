#include "SequencerEditor.h"

namespace
{
const auto plotBackground = juce::Colour (0xff171522);
const auto bright = juce::Colour (0xfff8f5ff);
const auto muted = juce::Colour (0xffbbb6ce);
const auto accent = juce::Colour (0xffc7baff);
const auto recordingColour = juce::Colour (0xffff81b5);
constexpr auto intervals = MotionSequencer::intervals;
}

class SequencerEditor::CurveView final : public juce::Component
{
public:
    explicit CurveView (SequencerEditor& owner) : editor (owner)
    {
        setComponentID ("seq-curve");
        setTitle (juce::String::fromUTF8 ("Courbe de la piste"));
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
    }

    void setCurve (const MotionSequencer::Curve& source)
    {
        curve = source;
        resized();
        repaint();
    }

    void setHead (float phase, bool playing)
    {
        const auto bounds = area();
        const int nextHead = playing ? juce::roundToInt (bounds.getX() + phase * bounds.getWidth()) : -1;
        if (head != nextHead)
        {
            if (head >= 0)
                repaint (head - 2, 0, 5, getHeight());
            head = nextHead;
            if (head >= 0)
                repaint (head - 2, 0, 5, getHeight());
        }
    }

    void resized() override
    {
        path.clear();
        const auto bounds = area();
        if (bounds.isEmpty())
            return;
        for (size_t i = 0; i <= intervals; ++i)
        {
            const auto point = pointFor (i, curve[i]);
            if (i == 0)
                path.startNewSubPath (point);
            else
                path.lineTo (point);
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (plotBackground);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
        const auto bounds = area();
        g.setFont (juce::FontOptions (10.0f));
        for (int i = 0; i <= 8; ++i)
        {
            const int x = juce::roundToInt (bounds.getX() + static_cast<float> (i) * bounds.getWidth() / 8.0f);
            g.setColour (bright.withAlpha (i % 2 == 0 ? 0.16f : 0.08f));
            g.drawVerticalLine (x, bounds.getY(), bounds.getBottom());
            if (i % 2 == 0)
            {
                g.setColour (muted);
                g.drawText (juce::String (i * 25 / 2) + "%", x - 19, getHeight() - 17, 38, 15,
                            juce::Justification::centred, false);
            }
        }
        for (int i = 0; i <= 4; ++i)
        {
            const int y = juce::roundToInt (bounds.getY() + static_cast<float> (i) * bounds.getHeight() / 4.0f);
            g.setColour (bright.withAlpha (i == 2 ? 0.25f : 0.11f));
            g.drawHorizontalLine (y, bounds.getX(), bounds.getRight());
            if (i % 2 == 0)
            {
                g.setColour (muted);
                g.drawText (juce::String (100 - i * 25), 3, y - 7, 24, 14,
                            juce::Justification::centredRight, false);
            }
        }
        const bool capturing = editor.recordingField >= 0;
        g.setColour (capturing ? recordingColour : accent);
        g.strokePath (path, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
        if (head >= 0)
        {
            g.setColour (bright.withAlpha (0.65f));
            g.drawVerticalLine (head, bounds.getY(), bounds.getBottom());
        }
        if (! capturing)
        {
            const auto index = editor.selectedPoint;
            const auto point = pointFor (index, curve[index]);
            g.setColour (bright);
            g.fillEllipse (point.x - 3.0f, point.y - 3.0f, 6.0f, 6.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (editor.armed || editor.recordingField >= 0 || ! area().contains (event.position))
            return;
        dragging = true;
        previous = indexAt (event.position.x);
        previousY = event.position.y;
        previousValue = editor.lane.curve[previous];
        if (event.mods.isShiftDown())
        {
            editor.selectPoint (previous);
            repaint();
        }
        else
        {
            previousValue = valueAt (event.position.y);
            editor.stroke (previous, previousValue, previous, previousValue);
        }
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (! dragging)
            return;
        const auto next = indexAt (event.position.x);
        const auto value = event.mods.isShiftDown()
            ? std::clamp (previousValue - (event.position.y - previousY) / (6.0f * area().getHeight()), 0.0f, 1.0f)
            : valueAt (event.position.y);
        editor.stroke (previous, previousValue, next, value);
        previous = next;
        previousValue = value;
        previousY = event.position.y;
    }

    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    juce::Rectangle<float> area() const
    {
        return getLocalBounds().toFloat().withTrimmedLeft (33.0f).withTrimmedRight (20.0f)
                                            .withTrimmedTop (12.0f).withTrimmedBottom (22.0f);
    }

    juce::Point<float> pointFor (size_t index, float value) const
    {
        const auto bounds = area();
        return { bounds.getX() + static_cast<float> (index) * bounds.getWidth() / static_cast<float> (intervals),
                 bounds.getBottom() - value * bounds.getHeight() };
    }

    size_t indexAt (float x) const
    {
        const auto bounds = area();
        const auto position = std::clamp ((x - bounds.getX()) / bounds.getWidth(), 0.0f, 1.0f);
        return static_cast<size_t> (juce::roundToInt (position * static_cast<float> (intervals)));
    }

    float valueAt (float y) const
    {
        const auto bounds = area();
        return std::clamp ((bounds.getBottom() - y) / bounds.getHeight(), 0.0f, 1.0f);
    }

    SequencerEditor& editor;
    MotionSequencer::Curve curve {};
    juce::Path path;
    bool dragging = false;
    size_t previous = 0;
    float previousValue = 0.0f, previousY = 0.0f;
    int head = -1;
};

SequencerEditor::SequencerEditor (SwarmProcessor& p, const char* const* knobNames)
    : processor (p), plot (std::make_unique<CurveView> (*this))
{
    setComponentID ("sequencer");
    recording.reserve (4096);
    for (size_t i = 0; i < names.size(); ++i)
    {
        const bool inA = i < 3 || (i >= 13 && i < 16) || (i >= 31 && i < 33);
        const bool inB = (i >= 3 && i < 6) || (i >= 16 && i < 19) || (i >= 33 && i < 35);
        names[i] = juce::String (inA ? "A " : (inB ? "B " : "")) + juce::String::fromUTF8 (knobNames[i]);
    }
    for (size_t i = 0; i < lanes.size(); ++i)
    {
        const juce::String number (static_cast<int> (i + 1));
        lanes[i].setButtonText ("Piste " + number);
        lanes[i].setComponentID ("seq-track-" + number);
        lanes[i].onClick = [this, i]
        {
            stopRecord();
            learning = false;
            selectedLane = i;
            selectedPoint = 0;
            readLane();
        };
        addAndMakeVisible (lanes[i]);
    }
    play.setComponentID ("seq-play");
    play.onClick = [this]
    {
        lane.playing = ! lane.playing;
        writeLane (lane.playing);
        refreshStatus();
    };
    record.setComponentID ("seq-record");
    record.setColour (juce::TextButton::buttonOnColourId, recordingColour.darker (0.58f));
    record.onClick = [this] { toggleRecord(); };
    rebound.setComponentID ("seq-rebound");
    rebound.setTooltip (juce::String::fromUTF8 ("Remplace la courbe par trois montées avec rebond"));
    rebound.onClick = [this]
    {
        lane.curve = MotionSequencer::reboundCurve();
        lane.recorded = false;
        writeLane (true);
        refreshControls();
    };
    learn.setComponentID ("seq-learn");
    learn.setTooltip ("Clique puis tourne le potard que tu veux lier");
    learn.onClick = [this]
    {
        learning = ! learning;
        refreshStatus();
    };
    for (auto* button : { &play, &record, &rebound, &learn })
        addAndMakeVisible (*button);

    const auto setupLabel = [this] (juce::Label& label, const char* name)
    {
        label.setText (juce::String::fromUTF8 (name), juce::dontSendNotification);
        label.setColour (juce::Label::textColourId, muted);
        label.setFont (juce::FontOptions (12.0f));
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);
    };
    setupLabel (durationLabel, "Boucle");
    setupLabel (pointTimeLabel, "Point");
    setupLabel (pointLevelLabel, "Niveau");
    setupLabel (status, "");
    const auto setupSlider = [this] (juce::Slider& slider, const char* id, const char* suffix, int digits, int width)
    {
        slider.setComponentID (id);
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, width, 20);
        slider.setTextValueSuffix (suffix);
        slider.setNumDecimalPlacesToDisplay (digits);
        slider.setColour (juce::Slider::trackColourId, accent.withAlpha (0.45f));
        slider.setColour (juce::Slider::thumbColourId, accent);
        addAndMakeVisible (slider);
    };
    setupSlider (duration, "seq-duration", " s", 3, 70);
    duration.setRange (MotionSequencer::minimumSeconds, MotionSequencer::maximumSeconds, 0.001);
    duration.setSkewFactorFromMidPoint (3.0);
    duration.onValueChange = [this]
    {
        lane.seconds = static_cast<float> (duration.getValue());
        writeLane();
    };
    setupSlider (pointTime, "seq-time", " %", 2, 65);
    pointTime.setRange (0.0, 100.0, 0.01);
    pointTime.setTooltip ("Choisir un point sur l'axe du temps");
    pointTime.onValueChange = [this]
    {
        selectPoint (static_cast<size_t> (juce::roundToInt (pointTime.getValue() * intervals / 100.0)));
        plot->repaint();
    };
    setupSlider (pointLevel, "seq-value", " %", 2, 65);
    pointLevel.setRange (0.0, 100.0, 0.01);
    pointLevel.onValueChange = [this]
    {
        const auto level = static_cast<float> (pointLevel.getValue() / 100.0);
        stroke (selectedPoint, level, selectedPoint, level);
    };
    for (size_t i = 0; i < targets.size(); ++i)
    {
        auto& target = targets[i];
        const auto suffix = juce::String (static_cast<int> (i + 1));
        target.setComponentID ("seq-target-" + suffix);
        target.setTitle ("Destination " + suffix);
        target.addItem ("Aucune destination", 1);
        for (size_t field = 0; field < names.size(); ++field)
            target.addItem (names[field], static_cast<int> (field + 2));
        target.onChange = [this, i] { setRoute (i, targets[i].getSelectedId() - 2); };
        addAndMakeVisible (target);

        auto& depth = depths[i];
        setupSlider (depth, "seq-depth", " %", 0, 53);
        depth.setComponentID ("seq-depth-" + suffix);
        depth.setTitle ("Profondeur " + suffix);
        depth.setRange (-100.0, 100.0, 1.0);
        depth.setTooltip (juce::String::fromUTF8 ("Profondeur signée. Une valeur négative inverse le mouvement."));
        depth.onValueChange = [this, i]
        {
            lane.routes[i].depth = static_cast<float> (depths[i].getValue() / 100.0);
            writeLane();
        };
    }
    addAndMakeVisible (*plot);
    readLane();
}

SequencerEditor::~SequencerEditor()
{
    stopRecord();
}

void SequencerEditor::readLane()
{
    lane = processor.motion.getLane (selectedLane, revision);
    refreshControls();
}

void SequencerEditor::writeLane (bool restart)
{
    revision = processor.motion.setLane (selectedLane, lane, restart);
}

void SequencerEditor::refreshControls()
{
    for (size_t i = 0; i < lanes.size(); ++i)
        lanes[i].setToggleState (i == selectedLane, juce::dontSendNotification);
    duration.setValue (lane.seconds, juce::dontSendNotification);
    for (size_t i = 0; i < targets.size(); ++i)
    {
        targets[i].setSelectedId (lane.routes[i].field + 2, juce::dontSendNotification);
        depths[i].setValue (lane.routes[i].depth * 100.0, juce::dontSendNotification);
    }
    selectPoint (selectedPoint);
    plot->setCurve (lane.curve);
    refreshStatus();
}

void SequencerEditor::refreshStatus()
{
    const bool capturing = armed || recordingField >= 0;
    play.setButtonText (lane.playing ? "Stop" : "Lecture");
    play.setToggleState (lane.playing, juce::dontSendNotification);
    record.setToggleState (capturing, juce::dontSendNotification);
    learn.setToggleState (learning, juce::dontSendNotification);
    play.setEnabled (! capturing);
    learn.setEnabled (! capturing);
    rebound.setEnabled (! capturing);
    duration.setEnabled (! capturing);
    pointTime.setEnabled (! capturing);
    pointLevel.setEnabled (! capturing);
    bool freeRoute = false;
    for (size_t i = 0; i < targets.size(); ++i)
    {
        const bool linked = lane.routes[i].field >= 0;
        targets[i].setEnabled (! capturing);
        depths[i].setEnabled (! capturing && linked);
        freeRoute = freeRoute || ! linked;
    }
    juce::String message = lane.recorded ? "Geste" : "LFO";
    if (recordingField >= 0)
        message = "REC " + names[static_cast<size_t> (recordingField)] + "  "
                  + juce::String (recordingTime(), 1) + " s";
    else if (armed)
        message = juce::String::fromUTF8 ("REC · tourne un potard");
    else if (learning)
        message = freeRoute ? "Tourne un potard" : "Choisis une destination";
    status.setText (message, juce::dontSendNotification);
    status.setColour (juce::Label::textColourId, capturing ? recordingColour : muted);
}

void SequencerEditor::refresh()
{
    if (! isVisible())
        return;
    const auto updated = processor.motion.getRevision (selectedLane);
    if (updated != revision && (updated & 1u) == 0 && recordingField < 0)
        readLane();
    if (recordingField >= 0)
    {
        plot->setCurve (recordedCurve (std::max (0.001, recordingTime())));
        refreshStatus();
    }
    plot->setHead (processor.motion.getPhase (selectedLane), lane.playing && recordingField < 0);
}

void SequencerEditor::selectPoint (size_t index)
{
    selectedPoint = index;
    pointTime.setValue (100.0 * static_cast<double> (index) / intervals, juce::dontSendNotification);
    pointLevel.setValue (100.0 * lane.curve[index], juce::dontSendNotification);
}

void SequencerEditor::stroke (size_t from, float start, size_t to, float end)
{
    if (from != to)
    {
        const auto first = std::min (from, to);
        const auto last = std::max (from, to);
        for (size_t i = first; i <= last; ++i)
        {
            const auto progress = static_cast<float> (static_cast<double> (i) - static_cast<double> (from))
                                  / static_cast<float> (static_cast<double> (to) - static_cast<double> (from));
            lane.curve[i] = anks::lerp (start, end, progress);
        }
    }
    else
    {
        lane.curve[to] = end;
    }
    if (! lane.recorded)
    {
        if (to == intervals)
            lane.curve.front() = lane.curve.back();
        else
            lane.curve.back() = lane.curve.front();
    }
    selectPoint (to);
    writeLane();
    plot->setCurve (lane.curve);
}

void SequencerEditor::setRoute (size_t slot, int field)
{
    if (field >= 0)
        for (size_t i = 0; i < lane.routes.size(); ++i)
            if (i != slot && lane.routes[i].field == field)
                lane.routes[i].field = -1;
    lane.routes[slot].field = field;
    learning = false;
    writeLane();
    refreshControls();
}

void SequencerEditor::startKnobGesture (size_t field, float position)
{
    if (learning)
    {
        const int index = static_cast<int> (field);
        const auto existing = std::find_if (lane.routes.begin(), lane.routes.end(),
                                            [index] (const auto& route) { return route.field == index; });
        const auto free = std::find_if (lane.routes.begin(), lane.routes.end(),
                                        [] (const auto& route) { return route.field < 0; });
        if (existing != lane.routes.end())
        {
            learning = false;
            refreshStatus();
        }
        else if (free != lane.routes.end())
        {
            setRoute (static_cast<size_t> (free - lane.routes.begin()), index);
        }
    }
    if (! armed)
        return;
    armed = false;
    recordingField = static_cast<int> (field);
    recordedPosition = position;
    recordedMovement = false;
    recordingStart = juce::Time::getMillisecondCounterHiRes();
    recording.clear();
    recording.push_back ({ 0.0, position });
    processor.motion.monitorKnob (recordingField, position);
    startTimerHz (120);
    refreshStatus();
}

void SequencerEditor::moveKnob (size_t field, float position)
{
    if (static_cast<int> (field) != recordingField)
        return;
    recordedMovement = recordedMovement || std::abs (recordedPosition - position) > 0.000001f;
    recordedPosition = position;
    capturePoint (recordingTime());
    processor.motion.monitorKnob (recordingField, position);
}

void SequencerEditor::toggleRecord()
{
    if (armed || recordingField >= 0)
    {
        stopRecord();
        return;
    }
    learning = false;
    armed = true;
    refreshStatus();
}

void SequencerEditor::stopRecord()
{
    armed = false;
    stopTimer();
    if (recordingField >= 0)
    {
        if (recordedMovement)
        {
            const auto elapsed = std::min (static_cast<double> (MotionSequencer::maximumSeconds), recordingTime());
            capturePoint (elapsed);
            lane.curve = recordedCurve (elapsed);
            lane.seconds = std::max (MotionSequencer::minimumSeconds, static_cast<float> (elapsed));
            auto route = std::find_if (lane.routes.begin(), lane.routes.end(),
                                       [this] (const auto& link) { return link.field == recordingField; });
            if (route == lane.routes.end())
                route = std::find_if (lane.routes.begin(), lane.routes.end(),
                                      [] (const auto& link) { return link.field < 0; });
            if (route == lane.routes.end())
                route = lane.routes.begin();
            *route = { recordingField, 1.0f };
            lane.recorded = lane.playing = true;
            writeLane (true);
        }
        recordingField = -1;
        processor.motion.monitorKnob (-1);
    }
    refreshControls();
}

double SequencerEditor::recordingTime() const noexcept
{
    return (juce::Time::getMillisecondCounterHiRes() - recordingStart) * 0.001;
}

void SequencerEditor::capturePoint (double elapsed)
{
    if (elapsed > MotionSequencer::maximumSeconds)
        return;
    if (elapsed > recording.back().time)
        recording.push_back ({ elapsed, recordedPosition });
    else
        recording.back().value = recordedPosition;
}

void SequencerEditor::timerCallback()
{
    const auto now = recordingTime();
    if (now >= MotionSequencer::maximumSeconds)
        stopRecord();
    else
        capturePoint (now);
}

MotionSequencer::Curve SequencerEditor::recordedCurve (double seconds) const
{
    MotionSequencer::Curve values;
    size_t next = 1;
    for (size_t i = 0; i <= intervals; ++i)
    {
        const double at = seconds * static_cast<double> (i) / intervals;
        while (next < recording.size() && recording[next].time < at)
            ++next;
        const auto earlier = recording[next - 1];
        if (next == recording.size())
        {
            values[i] = earlier.value;
        }
        else
        {
            const auto later = recording[next];
            const auto progress = static_cast<float> ((at - earlier.time) / (later.time - earlier.time));
            values[i] = anks::lerp (earlier.value, later.value, progress);
        }
    }
    return values;
}

void SequencerEditor::visibilityChanged()
{
    if (! isVisible() && (armed || recordingField >= 0))
        stopRecord();
    if (! isVisible() && learning)
    {
        learning = false;
        refreshStatus();
    }
}

void SequencerEditor::resized()
{
    auto content = getLocalBounds().reduced (12, 10);
    auto transport = content.removeFromTop (27);
    for (auto& tab : lanes)
        tab.setBounds (transport.removeFromLeft (64).reduced (2, 1));
    record.setBounds (transport.removeFromRight (53).reduced (2, 1));
    play.setBounds (transport.removeFromRight (72).reduced (2, 1));

    content.removeFromTop (4);
    auto timing = content.removeFromTop (26);
    learn.setBounds (timing.removeFromRight (57).reduced (2, 1));
    rebound.setBounds (timing.removeFromRight (75).reduced (2, 1));
    durationLabel.setBounds (timing.removeFromLeft (52));
    duration.setBounds (timing.reduced (3, 0));
    content.removeFromTop (5);

    auto routing = content.removeFromBottom (57);
    auto inspector = content.removeFromBottom (28);
    pointTimeLabel.setBounds (inspector.removeFromLeft (41));
    pointTime.setBounds (inspector.removeFromLeft (88));
    inspector.removeFromLeft (6);
    pointLevelLabel.setBounds (inspector.removeFromLeft (46));
    pointLevel.setBounds (inspector.removeFromLeft (88));
    status.setBounds (inspector.withTrimmedLeft (8));
    plot->setBounds (content);

    for (size_t i = 0; i < targets.size(); ++i)
    {
        auto slot = routing.removeFromLeft (routing.getWidth() / static_cast<int> (targets.size() - i)).reduced (2, 2);
        targets[i].setBounds (slot.removeFromTop (25));
        depths[i].setBounds (slot);
    }
}
