#pragma once

#include "PluginProcessor.h"
#include <optional>

class SequencerEditor final : public juce::Component, private juce::Timer
{
public:
    SequencerEditor (SwarmProcessor&, const std::array<juce::String, MotionSequencer::fieldCount>& knobNames);
    ~SequencerEditor() override;

    void refresh();
    void startKnobGesture (size_t field, float position);
    void moveKnob (size_t field, float position);
    void resized() override;

    // Used by the strip that keeps the three lanes in sight on every page.
    size_t getSelectedLane() const noexcept { return selectedLane; }
    size_t getSelectedScope() const noexcept { return selectedScope; }
    void selectLane (size_t);
    void selectScope (size_t);
    void togglePlay();
    void toggleRecord();
    void toggleLearn();
    void copyLane() { copyShape.onClick(); }
    void pasteLane() { pasteShape.onClick(); }
    bool canPaste() const noexcept { return clipboard.has_value(); }
    bool isPlaying() const noexcept { return lane.playing; }
    bool isLearning() const noexcept { return learning; }
    bool isRecording() const noexcept { return armed || recordingField >= 0; }
    juce::String getMessage() const { return status.getText(); }
    void drawOn (size_t lane, size_t from, float start, size_t to, float end, bool begins);
    void linkField (size_t lane, size_t field);
    void applyGesture (size_t lane, const MotionSequencer::Curve&, float seconds, const juce::String& name);
    const juce::String& getFieldName (size_t field) const { return names[field]; }

private:
    class CurveView;
    struct LaneEdit { MotionSequencer::Lane settings; bool inherited; };
    struct GesturePoint { double time; float value; };

    void readLane();
    void writeLane (bool restart = false);
    void refreshControls();
    void refreshStatus();
    void stroke (size_t from, float start, size_t to, float end);
    void selectPoint (size_t point);
    void setRoute (size_t slot, int field);
    void rememberLane();
    void beginNodeEdit (size_t index, float level, int hit);
    void moveNode (size_t index, float level);
    void selectNode (size_t node);
    void stopRecord();
    void capturePoint (double elapsed);
    void timerCallback() override;
    double recordingTime() const noexcept;
    MotionSequencer::Curve recordedCurve (double seconds) const;

    SwarmProcessor& processor;
    std::array<juce::String, MotionSequencer::fieldCount> names;
    std::array<juce::TextButton, MotionSequencer::laneCount> lanes;
    juce::TextButton play { "LECTURE" }, record { "REC" }, rebound { "REBOND" }, learn { "LIER" };
    juce::TextButton segments { "SEGMENTS" }, removeNode { "RETIRER" }, undo { "ANNULER" };
    juce::ToggleButton grid { "GRILLE x16" }, hostClock { "TEMPO LIVE" };
    juce::ComboBox beatDivision, zoom, scopeMenu;
    juce::TextButton useShared { "REVENIR AU COMMUN" };
    juce::TextButton copyShape { "COPIER" }, pasteShape { "COLLER" };
    juce::Slider bpm;
    std::optional<MotionSequencer::Lane> clipboard;
    juce::Slider duration, pointTime, pointLevel, bend;
    juce::Label durationLabel, pointTimeLabel, pointLevelLabel, targetLabel, status;
    std::array<juce::ComboBox, MotionSequencer::routeCount> targets;
    std::array<juce::Slider, MotionSequencer::routeCount> depths;
    MotionSequencer::Lane lane;
    std::unique_ptr<CurveView> plot;
    std::array<std::array<std::optional<LaneEdit>, MotionSequencer::laneCount>, MotionSequencer::scopeCount> undoLanes;
    size_t selectedScope = 0, selectedLane = 0, selectedPoint = 0, selectedNode = 0;
    bool segmentMode = false;
    unsigned revision = 0;
    bool learning = false, armed = false;
    int recordingField = -1;
    double recordingStart = 0.0;
    float recordedPosition = 0.0f;
    bool recordedMovement = false;
    std::vector<GesturePoint> recording;
};
