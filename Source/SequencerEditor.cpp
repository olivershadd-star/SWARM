#include "SequencerEditor.h"
#include "AnksLook.h"

namespace
{
const auto plotBackground = look::screen;
const auto bright = look::text;
const auto muted = look::dim;
const auto accent = look::amber;
const auto recordingColour = look::red;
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

    void setZoom (float scale, float center)
    {
        viewSpan = 1.0f / scale;
        viewStart = std::clamp (center - 0.5f * viewSpan, 0.0f, 1.0f - viewSpan);
        head = -1;
        resized();
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        if (viewSpan < 1.0f)
            setZoom (1.0f / viewSpan, viewStart + viewSpan * (0.5f - wheel.deltaY * 0.75f));
    }

    void setHead (float phase, bool playing)
    {
        const auto bounds = area();
        const bool visible = playing && phase >= viewStart && phase <= viewStart + viewSpan;
        const int nextHead = visible ? juce::roundToInt (bounds.getX() + (phase - viewStart) * bounds.getWidth() / viewSpan) : -1;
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
        const auto first = static_cast<size_t> (std::floor (viewStart * intervals));
        const auto last = std::min (intervals, static_cast<size_t> (std::ceil ((viewStart + viewSpan) * intervals)));
        for (size_t i = first; i <= last; ++i)
        {
            const auto point = pointFor (i, curve[i]);
            if (i == first)
                path.startNewSubPath (point);
            else
                path.lineTo (point);
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (plotBackground);
        g.fillRect (getLocalBounds());
        g.setColour (look::screenEdge);
        g.drawRect (getLocalBounds(), 1);
        const auto bounds = area();
        g.setFont (look::font (10.0f));
        for (int i = 0; i <= 8; ++i)
        {
            const int x = juce::roundToInt (bounds.getX() + static_cast<float> (i) * bounds.getWidth() / 8.0f);
            g.setColour (bright.withAlpha (i % 2 == 0 ? 0.16f : 0.08f));
            g.drawVerticalLine (x, bounds.getY(), bounds.getBottom());
            if (i % 2 == 0)
            {
                g.setColour (muted);
                g.drawText (juce::String (100.0f * (viewStart + viewSpan * static_cast<float> (i) / 8.0f), viewSpan < 1.0f ? 1 : 0) + "%", x - 19, getHeight() - 17, 38, 15,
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
        {
            const juce::Graphics::ScopedSaveState guard (g);
            g.reduceClipRegion (bounds.toNearestInt());
            g.strokePath (path, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved));
        }
        if (head >= 0)
        {
            g.setColour (bright.withAlpha (0.65f));
            g.drawVerticalLine (head, bounds.getY(), bounds.getBottom());
        }
        if (! capturing && editor.segmentMode)
        {
            for (size_t i = 0; i < editor.lane.nodeCount; ++i)
            {
                const auto& node = editor.lane.nodes[i];
                if (node.time < viewStart || node.time > viewStart + viewSpan)
                    continue;
                const auto point = pointFor (static_cast<size_t> (std::lround (node.time * intervals)), node.level);
                g.setColour (i == editor.selectedNode ? bright : accent);
                g.fillEllipse (point.x - 4.0f, point.y - 4.0f, 8.0f, 8.0f);
            }
        }
        else if (! capturing)
        {
            const auto index = editor.selectedPoint;
            const auto point = pointFor (index, curve[index]);
            g.setColour (bright);
            if (bounds.contains (point.x, bounds.getCentreY()))
                g.fillEllipse (point.x - 3.0f, point.y - 3.0f, 6.0f, 6.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (editor.armed || editor.recordingField >= 0 || ! area().contains (event.position))
            return;
        dragging = true;
        if (editor.segmentMode)
        {
            int hit = -1;
            float best = 11.0f;
            for (size_t i = 0; i < editor.lane.nodeCount; ++i)
            {
                const auto& node = editor.lane.nodes[i];
                if (node.time < viewStart || node.time > viewStart + viewSpan)
                    continue;
                const auto point = pointFor (static_cast<size_t> (std::lround (node.time * intervals)), node.level);
                const auto distance = point.getDistanceFrom (event.position);
                if (distance < best)
                {
                    best = distance;
                    hit = static_cast<int> (i);
                }
            }
            editor.beginNodeEdit (indexAt (event.position.x), valueAt (event.position.y), hit);
            return;
        }
        editor.rememberLane();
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
        if (editor.segmentMode)
        {
            editor.moveNode (next, valueAt (event.position.y));
            return;
        }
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
        return { bounds.getX() + (static_cast<float> (index) / static_cast<float> (intervals) - viewStart)
                                        * bounds.getWidth() / viewSpan,
                 bounds.getBottom() - value * bounds.getHeight() };
    }

    size_t indexAt (float x) const
    {
        const auto bounds = area();
        const auto position = std::clamp ((x - bounds.getX()) / bounds.getWidth(), 0.0f, 1.0f);
        return static_cast<size_t> (juce::roundToInt ((viewStart + position * viewSpan) * static_cast<float> (intervals)));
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
    float viewStart = 0.0f, viewSpan = 1.0f;
};

SequencerEditor::SequencerEditor (SwarmProcessor& p, const std::array<juce::String, MotionSequencer::fieldCount>& knobNames)
    : processor (p), names (knobNames), plot (std::make_unique<CurveView> (*this))
{
    setComponentID ("sequencer");
    recording.reserve (4096);
    for (size_t i = 0; i < lanes.size(); ++i)
    {
        const juce::String number (static_cast<int> (i + 1));
        lanes[i].setButtonText ("PISTE " + number);
        lanes[i].setComponentID ("seq-track-" + number);
        lanes[i].onClick = [this, i] { selectLane (i); };
        addAndMakeVisible (lanes[i]);
    }
    scopeMenu.setComponentID ("seq-scope");
    scopeMenu.addItemList ({ "Commun (LIVE)", "Coin A", "Coin B", "Coin C", "Coin D" }, 1);
    scopeMenu.setSelectedId (1, juce::dontSendNotification);
    scopeMenu.setTooltip (juce::String::fromUTF8 ("En MORPH, une piste de coin remplace la piste commune à cet endroit. Modifier cette piste crée sa variante."));
    scopeMenu.onChange = [this] { selectScope (static_cast<size_t> (std::max (0, scopeMenu.getSelectedId() - 1))); };
    addAndMakeVisible (scopeMenu);
    useShared.setComponentID ("seq-shared");
    useShared.setTooltip (juce::String::fromUTF8 ("Retire la variante de ce coin pour cette piste."));
    useShared.onClick = [this]
    {
        rememberLane();
        processor.motion.useSharedLane (selectedLane, selectedScope);
        readLane();
    };
    addChildComponent (useShared);
    play.setComponentID ("seq-play");
    play.onClick = [this] { togglePlay(); };
    record.setComponentID ("seq-record");
    record.setColour (juce::TextButton::buttonOnColourId, recordingColour.darker (0.58f));
    record.onClick = [this] { toggleRecord(); };
    rebound.setComponentID ("seq-rebound");
    rebound.setTooltip (juce::String::fromUTF8 ("Remplace la courbe par trois montées avec rebond"));
    rebound.onClick = [this]
    {
        rememberLane();
        lane.nodeCount = 0;
        lane.curve = MotionSequencer::reboundCurve();
        lane.recorded = false;
        writeLane (true);
        refreshControls();
    };
    learn.setComponentID ("seq-learn");
    learn.setTooltip ("Clique puis tourne le potard que tu veux lier");
    learn.onClick = [this] { toggleLearn(); };
    segments.setComponentID ("seq-segments");
    segments.setTooltip ("Ajoute et deplace des points. La courbure s'applique au segment suivant.");
    segments.onClick = [this]
    {
        segmentMode = ! segmentMode;
        if (! segmentMode)
        {
            zoom.setSelectedId (1, juce::dontSendNotification);
            plot->setZoom (1.0f, 0.5f);
        }
        refreshControls();
        resized();
    };
    undo.setComponentID ("seq-undo");
    undo.onClick = [this]
    {
        if (auto& previous = undoLanes[selectedScope][selectedLane]; previous.has_value())
        {
            if (previous->inherited)
                processor.motion.useSharedLane (selectedLane, selectedScope);
            else
                processor.motion.setLane (selectedLane, previous->settings, false, selectedScope);
            previous.reset();
            selectedNode = 0;
            readLane();
        }
    };
    removeNode.onClick = [this]
    {
        if (selectedNode == 0 || selectedNode + 1 >= lane.nodeCount)
            return;
        rememberLane();
        for (auto i = selectedNode; i + 1 < lane.nodeCount; ++i)
            lane.nodes[i] = lane.nodes[i + 1];
        --lane.nodeCount;
        --selectedNode;
        MotionSequencer::bakeSegments (lane);
        writeLane();
        refreshControls();
    };
    zoom.addItemList ({ "100 %", "200 %", "400 %" }, 1);
    zoom.setComponentID ("seq-zoom");
    zoom.setSelectedId (1, juce::dontSendNotification);
    zoom.setTooltip ("Zoom autour du point. La molette fait defiler la courbe.");
    zoom.onChange = [this]
    {
        const auto factor = zoom.getSelectedId() == 3 ? 4.0f : (zoom.getSelectedId() == 2 ? 2.0f : 1.0f);
        const auto center = lane.nodeCount > 0 ? lane.nodes[selectedNode].time
                          : static_cast<float> (selectedPoint) / static_cast<float> (intervals);
        plot->setZoom (factor, center);
    };
    copyShape.setComponentID ("seq-copy");
    pasteShape.setComponentID ("seq-paste");
    copyShape.onClick = [this]
    {
        clipboard = lane;
        refreshStatus();
    };
    pasteShape.onClick = [this]
    {
        if (! clipboard.has_value())
            return;
        rememberLane();
        lane.curve = clipboard->curve;
        lane.nodes = clipboard->nodes;
        lane.nodeCount = clipboard->nodeCount;
        lane.recorded = clipboard->recorded;
        selectedNode = 0;
        writeLane();
        refreshControls();
    };
    for (auto* control : { static_cast<juce::Component*> (&grid), static_cast<juce::Component*> (&zoom),
                           static_cast<juce::Component*> (&copyShape), static_cast<juce::Component*> (&pasteShape) })
        addAndMakeVisible (*control);
    for (auto* button : { &play, &record, &rebound, &learn, &segments, &undo, &removeNode })
        addAndMakeVisible (*button);

    const auto setupLabel = [this] (juce::Label& label, const char* name)
    {
        label.setText (juce::String::fromUTF8 (name), juce::dontSendNotification);
        label.setColour (juce::Label::textColourId, muted);
        label.setFont (look::font (11.0f));
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);
    };
    setupLabel (durationLabel, "Boucle");
    setupLabel (pointTimeLabel, "Point");
    setupLabel (pointLevelLabel, "Niveau");
    setupLabel (targetLabel, "Destinations et profondeur");
    setupLabel (status, "");
    const auto setupSlider = [this] (juce::Slider& slider, const char* id, const char* suffix, int digits, int width)
    {
        slider.setComponentID (id);
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, width, 20);
        slider.setTextValueSuffix (suffix);
        slider.setNumDecimalPlacesToDisplay (digits);
        slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        addAndMakeVisible (slider);
    };
    setupSlider (bpm, "seq-bpm", " BPM", 1, 84);
    bpm.setRange (30.0, 300.0, 0.1);
    bpm.setTooltip ("Tempo interne et valeur de secours si l'hote ne fournit pas son tempo.");
    bpm.onValueChange = [this]
    {
        processor.motion.setTempo (static_cast<float> (bpm.getValue()), hostClock.getToggleState());
    };
    hostClock.setComponentID ("seq-host-clock");
    hostClock.onClick = [this]
    {
        processor.motion.setTempo (static_cast<float> (bpm.getValue()), hostClock.getToggleState());
    };
    addAndMakeVisible (hostClock);
    beatDivision.setComponentID ("seq-beats");
    beatDivision.addItemList ({ "Secondes", "1/4 temps", "1/2 temps", "1 temps", "2 temps", "3 temps",
                                "4 temps", "8 temps", "16 temps" }, 1);
    beatDivision.onChange = [this]
    {
        lane.beatDivision = std::max (0, beatDivision.getSelectedId() - 1);
        writeLane (true);
        refreshStatus();
    };
    addAndMakeVisible (beatDivision);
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
        const auto index = static_cast<size_t> (juce::roundToInt (pointTime.getValue() * intervals / 100.0));
        if (segmentMode && lane.nodeCount > 0)
        {
            rememberLane();
            moveNode (index, lane.nodes[selectedNode].level);
        }
        else
        {
            selectPoint (index);
            plot->repaint();
        }
    };
    setupSlider (pointLevel, "seq-value", " %", 2, 65);
    pointLevel.setRange (0.0, 100.0, 0.01);
    pointLevel.onValueChange = [this]
    {
        const auto level = static_cast<float> (pointLevel.getValue() / 100.0);
        rememberLane();
        if (segmentMode && lane.nodeCount > 0)
            moveNode (static_cast<size_t> (std::lround (lane.nodes[selectedNode].time * intervals)), level);
        else
            stroke (selectedPoint, level, selectedPoint, level);
    };
    setupSlider (bend, "seq-bend", " % courbe", 0, 100);
    bend.setRange (-100.0, 100.0, 1.0);
    bend.onValueChange = [this]
    {
        if (selectedNode + 1 >= lane.nodeCount)
            return;
        rememberLane();
        lane.nodes[selectedNode].bend = static_cast<float> (bend.getValue() / 100.0);
        MotionSequencer::bakeSegments (lane);
        writeLane();
        plot->setCurve (lane.curve);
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
    lane = processor.motion.getLane (selectedLane, revision, selectedScope);
    refreshControls();
}

void SequencerEditor::writeLane (bool restart)
{
    revision = processor.motion.setLane (selectedLane, lane, restart, selectedScope);
    if (selectedScope != 0)
        refreshStatus();
}

void SequencerEditor::refreshControls()
{
    for (size_t i = 0; i < lanes.size(); ++i)
        lanes[i].setToggleState (i == selectedLane, juce::dontSendNotification);
    duration.setValue (lane.seconds, juce::dontSendNotification);
    beatDivision.setSelectedId (lane.beatDivision + 1, juce::dontSendNotification);
    bpm.setValue (processor.motion.getTempo(), juce::dontSendNotification);
    hostClock.setToggleState (processor.motion.followsHost(), juce::dontSendNotification);
    for (size_t i = 0; i < targets.size(); ++i)
    {
        targets[i].setSelectedId (lane.routes[i].field + 2, juce::dontSendNotification);
        depths[i].setValue (lane.routes[i].depth * 100.0, juce::dontSendNotification);
    }
    if (segmentMode && lane.nodeCount > 0)
        selectNode (std::min (selectedNode, lane.nodeCount - 1));
    else
        selectPoint (selectedPoint);
    plot->setCurve (lane.curve);
    refreshStatus();
}

void SequencerEditor::refreshStatus()
{
    const bool capturing = armed || recordingField >= 0;
    const bool ownLane = processor.motion.hasCornerLane (selectedLane, selectedScope);
    scopeMenu.setEnabled (! capturing);
    useShared.setVisible (selectedScope != 0 && ownLane);
    useShared.setEnabled (! capturing);
    segments.setToggleState (segmentMode, juce::dontSendNotification);
    segments.setEnabled (! capturing);
    undo.setEnabled (! capturing && undoLanes[selectedScope][selectedLane].has_value());
    removeNode.setVisible (segmentMode);
    grid.setVisible (segmentMode);
    bend.setVisible (segmentMode);
    zoom.setVisible (segmentMode);
    zoom.setEnabled (! capturing);
    copyShape.setEnabled (! capturing);
    pasteShape.setEnabled (! capturing && clipboard.has_value());
    removeNode.setEnabled (! capturing && selectedNode > 0 && selectedNode + 1 < lane.nodeCount);
    bend.setEnabled (! capturing && selectedNode + 1 < lane.nodeCount);
    grid.setEnabled (! capturing);
    play.setButtonText (lane.playing ? "STOP" : "LECTURE");
    play.setToggleState (lane.playing, juce::dontSendNotification);
    record.setToggleState (capturing, juce::dontSendNotification);
    learn.setToggleState (learning, juce::dontSendNotification);
    play.setEnabled (! capturing);
    learn.setEnabled (! capturing);
    rebound.setEnabled (! capturing);
    duration.setEnabled (! capturing && lane.beatDivision == 0);
    duration.setVisible (lane.beatDivision == 0);
    durationLabel.setVisible (lane.beatDivision == 0);
    beatDivision.setEnabled (! capturing);
    bpm.setEnabled (! capturing);
    hostClock.setEnabled (! capturing);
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
    juce::String message = selectedScope != 0 && ! ownLane ? "Piste commune" : (lane.recorded ? "Geste" : "LFO");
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
    const auto updated = processor.motion.getRevision (selectedLane, selectedScope);
    if (updated != revision && (updated & 1u) == 0 && recordingField < 0)
        readLane();
    if (recordingField >= 0)
    {
        plot->setCurve (recordedCurve (std::max (0.001, recordingTime())));
        refreshStatus();
    }
    plot->setHead (processor.motion.getPhase (selectedLane, selectedScope), lane.playing && recordingField < 0);
}

void SequencerEditor::selectPoint (size_t index)
{
    selectedPoint = index;
    pointTime.setValue (100.0 * static_cast<double> (index) / intervals, juce::dontSendNotification);
    pointLevel.setValue (100.0 * lane.curve[index], juce::dontSendNotification);
}

void SequencerEditor::rememberLane()
{
    undoLanes[selectedScope][selectedLane] = LaneEdit { lane, selectedScope != 0
        && ! processor.motion.hasCornerLane (selectedLane, selectedScope) };
    undo.setEnabled (true);
}

void SequencerEditor::selectNode (size_t node)
{
    selectedNode = node;
    const auto& point = lane.nodes[node];
    pointTime.setValue (100.0 * point.time, juce::dontSendNotification);
    pointLevel.setValue (100.0 * point.level, juce::dontSendNotification);
    bend.setValue (100.0 * point.bend, juce::dontSendNotification);
    refreshStatus();
}

void SequencerEditor::beginNodeEdit (size_t index, float level, int hit)
{
    rememberLane();
    if (hit >= 0)
    {
        selectNode (static_cast<size_t> (hit));
        plot->repaint();
        return;
    }
    if (lane.nodeCount == 0)
    {
        // Start from the current contour. The previous freehand take is available through Undo.
        lane.nodeCount = 17;
        for (size_t i = 0; i < lane.nodeCount; ++i)
        {
            const auto time = static_cast<float> (i) / 16.0f;
            lane.nodes[i] = { time, MotionSequencer::evaluate (lane.curve, time), 0.0f };
        }
    }
    if (grid.getToggleState())
        index = std::min (intervals, ((index + intervals / 32) / (intervals / 16)) * (intervals / 16));
    const auto time = static_cast<float> (index) / static_cast<float> (intervals);
    const auto first = lane.nodes.begin();
    const auto last = first + static_cast<std::ptrdiff_t> (lane.nodeCount);
    const auto next = std::lower_bound (first, last, time, [] (const auto& node, float at) { return node.time < at; });
    selectedNode = static_cast<size_t> (next - first);
    if (next != last && std::abs (next->time - time) < 0.5f / static_cast<float> (intervals))
    {
        moveNode (index, level);
    }
    else if (lane.nodeCount < MotionSequencer::maxNodes)
    {
        std::move_backward (next, last, last + 1);
        *next = { time, level, 0.0f };
        ++lane.nodeCount;
        moveNode (index, level);
    }
    else
    {
        selectNode (std::min (selectedNode, lane.nodeCount - 1));
    }
}

void SequencerEditor::moveNode (size_t index, float level)
{
    if (lane.nodeCount < 2 || selectedNode >= lane.nodeCount)
        return;
    if (grid.getToggleState())
        index = std::min (intervals, ((index + intervals / 32) / (intervals / 16)) * (intervals / 16));
    auto& node = lane.nodes[selectedNode];
    node.level = std::clamp (level, 0.0f, 1.0f);
    if (selectedNode > 0 && selectedNode + 1 < lane.nodeCount)
    {
        constexpr float spacing = 0.5f / static_cast<float> (intervals);
        node.time = std::clamp (static_cast<float> (index) / static_cast<float> (intervals),
                                lane.nodes[selectedNode - 1].time + spacing,
                                lane.nodes[selectedNode + 1].time - spacing);
    }
    if (! lane.recorded && selectedNode + 1 == lane.nodeCount)
        lane.nodes[0].level = node.level;
    MotionSequencer::bakeSegments (lane);
    writeLane();
    refreshControls();
}

void SequencerEditor::stroke (size_t from, float start, size_t to, float end)
{
    processor.motion.setSourceName (selectedLane, {}, selectedScope);
    lane.nodeCount = 0;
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
            rememberLane();
            lane.nodeCount = 0;
            lane.beatDivision = 0;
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

void SequencerEditor::selectLane (size_t index)
{
    if (index >= lanes.size() || index == selectedLane)
        return;
    stopRecord();
    learning = false;
    selectedLane = index;
    selectedPoint = selectedNode = 0;
    readLane();
}

void SequencerEditor::selectScope (size_t scope)
{
    if (scope >= MotionSequencer::scopeCount || scope == selectedScope)
        return;
    stopRecord();
    learning = false;
    selectedScope = scope;
    scopeMenu.setSelectedId (static_cast<int> (scope) + 1, juce::dontSendNotification);
    selectedPoint = selectedNode = 0;
    readLane();
}

void SequencerEditor::togglePlay()
{
    if (isRecording())
        return;
    lane.playing = ! lane.playing;
    writeLane (lane.playing);
    refreshStatus();
}

void SequencerEditor::toggleLearn()
{
    if (isRecording())
        return;
    learning = ! learning;
    refreshStatus();
}

void SequencerEditor::drawOn (size_t index, size_t from, float start, size_t to, float end, bool begins)
{
    if (isRecording())
        return;
    selectLane (index);
    if (begins)
        rememberLane();
    stroke (from, start, to, end);
}

void SequencerEditor::linkField (size_t index, size_t field)
{
    selectLane (index);
    learning = true;
    startKnobGesture (field, 0.0f);
    learning = false;
    refreshStatus();
}

void SequencerEditor::applyGesture (size_t index, const MotionSequencer::Curve& curve, float seconds, const juce::String& name)
{
    selectLane (index);
    stopRecord();
    rememberLane();
    lane.nodeCount = 0;
    lane.beatDivision = 0;
    lane.curve = curve;
    lane.seconds = seconds;
    lane.recorded = lane.playing = true;
    // A lane that drives nothing would be silent: open the filter with it.
    if (std::none_of (lane.routes.begin(), lane.routes.end(), [] (const auto& route) { return route.field >= 0; }))
        lane.routes[0] = { static_cast<int> (SwarmProcessor::fieldIndex ("cutoff")), 0.7f };
    writeLane (true);
    processor.motion.setSourceName (selectedLane, name, selectedScope);
    refreshControls();
}

void SequencerEditor::resized()
{
    auto content = getLocalBounds().reduced (11, 0).withTrimmedTop (33).withTrimmedBottom (11);
    const auto put = [] (juce::Rectangle<int>& row, juce::Component& item, int width) { item.setBounds (row.removeFromLeft (width)); row.removeFromLeft (6); };

    auto transport = content.removeFromTop (26);
    for (auto& tab : lanes)
        put (transport, tab, 64);
    transport.removeFromLeft (8);
    put (transport, scopeMenu, 118);
    put (transport, useShared, 128);
    record.setBounds (transport.removeFromRight (56));
    transport.removeFromRight (6);
    play.setBounds (transport.removeFromRight (72));
    transport.removeFromRight (6);
    learn.setBounds (transport.removeFromRight (56));
    status.setBounds (transport.reduced (6, 0));
    content.removeFromTop (7);

    auto timing = content.removeFromTop (26);
    put (timing, beatDivision, 104);
    durationLabel.setBounds (timing.removeFromLeft (46));
    put (timing, duration, 224);
    put (timing, hostClock, 96);
    bpm.setBounds (timing.removeFromLeft (190));
    undo.setBounds (timing.removeFromRight (72));
    content.removeFromTop (8);

    auto routing = content.removeFromBottom (54);
    targetLabel.setBounds (content.removeFromBottom (18));
    auto tools = content.removeFromBottom (26);
    content.removeFromBottom (8);
    put (tools, segments, 84);
    put (tools, rebound, 76);
    put (tools, copyShape, 60);
    put (tools, pasteShape, 60);
    pointTimeLabel.setBounds (tools.removeFromLeft (36));
    put (tools, pointTime, 126);
    pointLevelLabel.setBounds (tools.removeFromLeft (44));
    put (tools, pointLevel, 126);
    plot->setBounds (content);
    if (segmentMode)
    {
        auto extra = content.removeFromTop (26);
        plot->setBounds (content.withTrimmedTop (4));
        put (extra, grid, 90);
        put (extra, zoom, 80);
        put (extra, removeNode, 80);
        bend.setBounds (extra.removeFromLeft (300));
    }
    for (size_t i = 0; i < targets.size(); ++i)
    {
        auto slot = routing.removeFromLeft (routing.getWidth() / static_cast<int> (targets.size() - i)).withTrimmedRight (i == 2 ? 0 : 10);
        targets[i].setBounds (slot.removeFromTop (26));
        depths[i].setBounds (slot.withTrimmedTop (4));
    }
}
