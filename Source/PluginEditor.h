#pragma once

#include "PluginProcessor.h"
#include "AnksLook.h"
#include "StudioPages.h"
#include <functional>

class SequencerEditor;

class SwarmEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SwarmEditor (SwarmProcessor&);
    ~SwarmEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designWidth = 1280, designHeight = 720;
    enum class View { swarms, tone, playing, modulation, oscillators, mutator, library, curves, sequencer, mixer, song };
    void showView (View);

private:
    class Knob;
    class Choice;
    class Page;
    class SwarmsPage;
    class TonePage;
    class PlayingPage;
    class ModulationPage;
    class OscillatorsPage;
    class MutatorPage;
    class LibraryPage;
    class CurvesPage;
    class MorphPad;
    class Strip;
    class Surface;

    // Every control goes through here, so LIVE, MORPH and corner editing behave alike everywhere.
    void setField (size_t field, float value);
    float shownValue (size_t field) const { return editedPatch.*anks::patchFields[field]; }
    bool isMorphing() const { return processor.parameters.getRawParameterValue ("morphOn")->load() >= 0.5f; }
    void setParameter (const char* id, float value);
    void choosePresetFile (bool save);
    void refreshPresetMenu();
    void mutate();
    void showPlace (StudioPage::Place);
    void saveMenu();
    void openMenu();
    void chooseProjectFile (bool save);
    void timerCallback() override;

    SwarmProcessor& processor;
    look::Theme theme;
    std::unique_ptr<Surface> surface;
    std::unique_ptr<SequencerEditor> sequencer;
    std::vector<std::unique_ptr<Page>> pages;
    std::array<std::unique_ptr<StudioPage>, 3> studioPages; // sequencer, mixer, song
    View synthView = View::swarms;                           // the synth page to come back to
    bool isStudio (View v) const { return v == View::sequencer || v == View::mixer || v == View::song; }
    StudioPage* studioPage() { return isStudio (view) ? studioPages[static_cast<size_t> (view) - static_cast<size_t> (View::sequencer)].get() : nullptr; }
    std::unique_ptr<Strip> strip;
    std::vector<Knob*> knobs;
    std::vector<Choice*> choices;
    View view = View::swarms;

    struct Tab { juce::TextButton button; View view; };
    std::vector<std::unique_ptr<Tab>> tabs;
    juce::ComboBox presetMenu, voiceBudget, dspQuality;
    juce::TextButton previousPreset { "<" }, nextPreset { ">" }, savePreset { "ENREGISTRER" }, openPreset { "OUVRIR" },
                     mutateButton { "MUTER" }, undoButton { "ANNULER" },
                     playButton { "LECTURE" }, stopButton { "STOP" }, songButton { "MORCEAU" };
    std::array<juce::TextButton, 4> places;
    juce::Slider tempo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> voiceAttachment, qualityAttachment;
    std::unique_ptr<juce::FileChooser> presetChooser;
    juce::Array<juce::File> userSounds;
    juce::String shownSound;
    juce::String helpText;

    anks::Patch playedPatch, editedPatch;
    anks::OscillatorLayout shownOscillators {};
    bool editingCorner = false;
    int editedScene = 0;
    float animation = 0.0f;
    int meterSegments = 0, shownVoices = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SwarmEditor)
};
