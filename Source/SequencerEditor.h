#pragma once

#include "PluginProcessor.h"
#include <optional>

class SequencerEditor final : public juce::Component, private juce::Timer
{
public:
    SequencerEditor (SwarmProcessor&, const char* const* knobNames);
    ~SequencerEditor() override;

    void refresh();
    void startKnobGesture (size_t field, float position);
    void moveKnob (size_t field, float position);
    void resized() override;
    juce::Rectangle<int> getMorphPreviewBounds() const noexcept { return morphPreviewBounds; }
    void visibilityChanged() override;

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
    void toggleRecord();
    void stopRecord();
    void capturePoint (double elapsed);
    void timerCallback() override;
    double recordingTime() const noexcept;
    MotionSequencer::Curve recordedCurve (double seconds) const;

    SwarmProcessor& processor;
    std::array<juce::String, MotionSequencer::fieldCount> names;
    std::array<juce::TextButton, MotionSequencer::laneCount> lanes;
    juce::TextButton play { "Lecture" }, record { "REC" }, rebound { "Rebond" }, learn { "Lier" };
    juce::TextButton segments { "Segments" }, removeNode { "Retirer" }, undo { "Annuler" };
    juce::ToggleButton grid { "Grille x16" }, hostClock { "Tempo hote" };
    juce::ComboBox beatDivision, zoom, scopeMenu;
    juce::TextButton useShared { "Revenir au commun" };
    juce::TextButton copyShape { "Copier" }, pasteShape { "Coller" };
    juce::Slider bpm;
    std::optional<MotionSequencer::Lane> clipboard;
    juce::Slider duration, pointTime, pointLevel, bend;
    juce::Label durationLabel, pointTimeLabel, pointLevelLabel, status;
    std::array<juce::ComboBox, MotionSequencer::routeCount> targets;
    std::array<juce::Slider, MotionSequencer::routeCount> depths;
    MotionSequencer::Lane lane;
    std::unique_ptr<CurveView> plot;
    juce::Rectangle<int> morphPreviewBounds;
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
