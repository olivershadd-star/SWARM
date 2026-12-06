#pragma once

#include "PluginProcessor.h"

class SequencerEditor;

class SwarmEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SwarmEditor (SwarmProcessor&);
    ~SwarmEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Theme final : public juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    };
    class Control;
    class MorphPad;
    SwarmProcessor& processor;
    Theme theme;
    std::array<std::unique_ptr<Control>, anks::patchFields.size()> controls;
    std::unique_ptr<MorphPad> pad;
    std::unique_ptr<SequencerEditor> sequencer;
    std::array<juce::TextButton, 4> recallButtons, saveButtons;
    juce::TextButton hearA { "A seul" }, hearB { "B seul" };
    juce::ToggleButton morph { "MORPH" };
    juce::TextButton editCorner, resetTrims { "RAZ retouches" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> morphAttachment;
    juce::TextButton audition { "Jouer un accord" };
    std::unique_ptr<juce::MidiKeyboardComponent> keyboard;
    juce::Label modeLabel, voiceCount;
    juce::ComboBox voiceBudget, dspQuality;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> voiceAttachment, qualityAttachment;
    juce::TextButton modulationTab { "Modulation" }, effectsTab { "Delay" };
    juce::TextButton voicesTab { "Voix" }, spreadsTab { "Essaims" }, routesTab { "Routage" };
    juce::TextButton oscillatorsTab { "Oscillateurs" }, resetOscillator { "Reinitialiser" };
    juce::ComboBox oscillatorBank, oscillatorSlot;
    std::array<juce::Slider, 3> oscillatorFields;
    anks::OscillatorLayout displayedOscillators {};
    void refreshOscillatorEditor();
    juce::ComboBox presetMenu;
    juce::TextButton openPreset { "Ouvrir" }, savePreset { "Sauver" };
    std::array<juce::ComboBox, 2> routeSources, routeTargets;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, 2> sourceLinks, targetLinks;
    std::unique_ptr<juce::FileChooser> presetChooser;
    juce::TextButton morpherView { "Morpher" }, sequencerView;
    enum class LowerPanel { modulation, delay, voices, spreads, routing, oscillators };
    LowerPanel lowerPanel = LowerPanel::modulation;
    bool showingSequencer = false;
    void selectLowerPanel (LowerPanel);
    void choosePresetFile (bool save);
    void showSequencer (bool);
    juce::Rectangle<int> header, bankA, bankB, morphPanel, master, keyboardRow;
    bool viewingMorph = false;
    bool editingCorner = false;
    int editedScene = 0;
    anks::Patch displayedPatch;
    juce::Rectangle<int> envelopePlot, meterBox, cutoffReadout;
    int meterPixels = 0;
    int displayedCutoff = 9500;

    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SwarmEditor)
};
