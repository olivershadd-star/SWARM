#include "StudioPages.h"
#include "../third_party/kinetakt/JucePainter.h"
#include <set>

using look::utf;

namespace
{
constexpr int pageWidth = 1280, pageHeight = 640;

juce::Colour trackColour (int track) { return track == Studio::synthTrack ? look::red : (track % 2 == 0 ? look::gold : look::amber); }

struct Button final : public juce::TextButton
{
    Button (const char* label, const char* help, const char* id = nullptr) : juce::TextButton (utf (label))
    {
        setTooltip (utf (help));
        if (id != nullptr)
            setComponentID (id);
    }
};
}

void addTargets (juce::PopupMenu& menu, const Studio& studio, int current, bool withVolumes)
{
    using namespace anks::kinetakt;
    const auto add = [&] (juce::PopupMenu& list, int target) { list.addItem (target + 1, studio.targetName (target), true, target == current); };
    add (menu, targetPadX);
    add (menu, targetPadY);
    menu.addSeparator();
    struct Group { const char* title; std::initializer_list<const char*> ids; };
    static const std::initializer_list<Group> groups {
        { "Filtre", { "cutoff", "resonance", "filterCharacter", "filterPush", "voiceFilter", "filterEnv", "filterDecay", "filterMode", "keyTrack" } },
        { "Saleté", { "drive", "driveShape", "driveBite", "driveMix", "driveTone", "bassSplit", "bassLevel" } },
        { "Métal et tôle", { "metalMix", "metalMode", "metalRatio", "metalDecay", "plateMix", "plateSize", "plateDecay" } },
        { "Essaim A", { "detuneA", "widthA", "motionA", "tuneA", "densityA", "shapeA", "centerA", "pulseA", "spreadA", "panMotionA", "ampMotionA", "lifeA" } },
        { "Essaim B", { "mix", "detuneB", "widthB", "motionB", "tuneB", "densityB", "shapeB", "centerB", "pulseB", "spreadB", "panMotionB", "ampMotionB", "lifeB" } },
        { "Enveloppe et jeu", { "output", "attack", "decay", "sustain", "release", "glide", "unison", "unisonDetune", "unisonWidth" } },
        { "LFO", { "lfoRate", "lfoDepth", "lfoMix", "lfoShape", "lfoDetune", "lfoWave", "lfoPoly" } },
        { "Espace", { "delayMix", "delayTime", "delayFeedback", "chorusMix", "chorusRate", "chorusDepth", "reverbMix", "reverbDecay", "reverbDamping" } } };
    for (const auto& group : groups)
    {
        juce::PopupMenu list;
        bool holds = false;
        for (const auto* id : group.ids)
        {
            const int target = static_cast<int> (SwarmProcessor::fieldIndex (id));
            holds |= target == current;
            add (list, target);
        }
        menu.addSubMenu (utf (group.title), list, true, nullptr, holds);
    }
    if (withVolumes)
    {
        juce::PopupMenu list;
        for (int strip = 0; strip <= Studio::masterStrip; ++strip)
            add (list, targetLevel + strip);
        menu.addSubMenu ("Volumes", list, true, nullptr, current >= targetLevel);
    }
}

//============================================================================== sequencer
namespace
{
class SequencerPage final : public StudioPage, public juce::FileDragAndDropTarget
{
    class Host final : public trig::Host
    {
    public:
        explicit Host (SequencerPage& p) : page (p) {}
        int popup (const std::vector<trig::MenuItem>& items) override
        {
            juce::PopupMenu menu;
            menu.setLookAndFeel (&page.getLookAndFeel());
            for (size_t i = 0; i < items.size(); ++i)
                if (items[i].separator)
                    menu.addSeparator();
                else
                    menu.addItem (static_cast<int> (i) + 1, juce::String::fromUTF8 (items[i].label.c_str()), items[i].enabled, items[i].checked);
            return menu.show() - 1;
        }
        std::string openPath (const std::string& title, const std::string& kind) override
        {
            const bool sound = kind == "wav";
            juce::FileChooser chooser (juce::String::fromUTF8 (title.c_str()), sound ? juce::File() : SwarmProcessor::projectFolder(), sound ? "*.wav;*.aif;*.aiff;*.flac" : "*.swarmprojet");
            return chooser.browseForFileToOpen() ? chooser.getResult().getFullPathName().toStdString() : std::string();
        }
        std::string savePath (const std::string& title, const std::string&, const std::string&) override
        {
            SwarmProcessor::projectFolder().createDirectory();
            juce::FileChooser chooser (juce::String::fromUTF8 (title.c_str()), SwarmProcessor::projectFolder(), "*.swarmprojet");
            return chooser.browseForFileToSave (true) ? chooser.getResult().getFullPathName().toStdString() : std::string();
        }
        bool confirm (const std::string& question) override
        {
            return juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "SWARM", juce::String::fromUTF8 (question.c_str()));
        }
        void setTitle (const std::string&) override {}
        std::vector<std::string> audioOutputs() override { return {}; }
        int audioOutput() override { return 0; }
        void selectAudioOutput (int) override {}
        std::vector<std::string> midiInputs() override { return {}; }
        int midiInput() override { return 0; }
        void selectMidiInput (int) override {}
        std::vector<std::string> midiOutputs() override { return {}; }
        int midiOutput() override { return -1; }
        void selectMidiOutput (int) override {}
        void stopAudio() override {}
        void startAudio() override {}
        void quit() override {}
        void showPage (Page wanted) override
        {
            if (page.go)
                page.go (wanted == Synth ? Place::synth : wanted == Loops ? Place::loops : Place::song);
        }
        void chooseMacro (int knob) override
        {
            juce::PopupMenu menu;
            menu.setLookAndFeel (&page.getLookAndFeel());
            addTargets (menu, page.studio, page.studio.project().knobTargets[static_cast<size_t> (knob)], false);
            if (const int choice = menu.show(); choice > 0)
                page.studio.setKnobTarget (knob, choice - 1);
        }
        int playMode (int track) override { return track < Studio::trackCount ? page.studio.getPlayMode (track) : 0; }
        void setPlayMode (int track, int mode) override { page.studio.setPlayMode (track, mode); }
        std::string soundName() override { return page.processor.getSoundName().toStdString(); }

    private:
        SequencerPage& page;
    };

public:
    explicit SequencerPage (SwarmProcessor& p)
        : processor (p), studio (p.studio), host (*this), ui (p.studio.sequence, host, settingsFolder())
    {
        setComponentID ("sequencer-page");
        setWantsKeyboardFocus (true);
        ui.selectedTrack = Studio::synthTrack;
        studio.sequence.selectTrack (Studio::synthTrack);
        ui.status = "Clic sur une touche : pose un pas. Clic droit : tient le pas, et les potards y écrivent leur valeur. Clic droit sur un potard : choisir ce qu'il pilote.";
    }
    ~SequencerPage() override { closed(); }

    void opened() override
    {
        if (studio.isArranging() && ! studio.isPlaying())
            studio.setArranging (false);
        grabKeyboardFocus();
    }
    void closed() override
    {
        // Elsewhere, the keyboard always plays SWARM.
        studio.keyboardTrack.store (Studio::synthTrack);
        studio.padMode.store (false);
        studio.liveRecord.store (false);
        studio.takesControllers.store (false);
    }
    void openTrack (int track) { ui.openSample (track); }
    bool canUndo() const override { return true; }
    void undo() override { ui.key ('Z', true, trig::ModControl); ui.key ('Z', false, trig::ModControl); repaint(); }

    void refresh() override
    {
        unsigned packed = 0;
        while (studio.nextController (packed))
            ui.midiIn (packed);
        if (studio.recorded.exchange (false))
            ui.liveRecorded.store (true);
        studio.takesControllers.store (true);
        studio.keyboardTrack.store (ui.selectedTrack);
        studio.padMode.store (ui.livePads.load());
        studio.liveRecord.store (ui.liveRecord.load());
        if (ui.tick())
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (look::back);
        const juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::scale (scale).translated (left, 0.0f));
        JucePainter painter (g);
        ui.paint (painter);
    }
    void resized() override
    {
        scale = std::min (static_cast<float> (getWidth()) / trig::DesignWidth, static_cast<float> (getHeight()) / trig::DesignHeight);
        left = (static_cast<float> (getWidth()) - scale * trig::DesignWidth) * 0.5f;
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        grabKeyboardFocus();
        const auto p = local (event.position);
        ui.mouseDown (p.x, p.y, event.mods.isRightButtonDown() ? 1 : 0, modifiers (event.mods));
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& event) override { mouseMove (event); }
    void mouseMove (const juce::MouseEvent& event) override
    {
        const auto p = local (event.position);
        ui.mouseMove (p.x, p.y, modifiers (event.mods));
        if (ui.tick())
            repaint();
    }
    void mouseUp (const juce::MouseEvent& event) override
    {
        const auto p = local (event.position);
        ui.mouseUp (p.x, p.y, event.mods.isRightButtonDown() ? 1 : 0);
        repaint();
    }
    void mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override
    {
        const auto p = local (event.position);
        ui.wheel (p.x, p.y, wheel.deltaY > 0.0f ? 1 : -1, modifiers (event.mods));
        repaint();
    }
    bool keyPressed (const juce::KeyPress& key) override
    {
        int code = key.getKeyCode();
        const std::array<std::pair<int, int>, 5> codes {{ { juce::KeyPress::leftKey, trig::KeyLeft }, { juce::KeyPress::rightKey, trig::KeyRight }, { juce::KeyPress::upKey, trig::KeyUp },
                                                          { juce::KeyPress::downKey, trig::KeyDown }, { juce::KeyPress::deleteKey, trig::KeyDelete } }};
        for (const auto& [from, to] : codes)
            if (code == from)
            {
                code = to;
                break;
            }
        ui.key (code, true, modifiers (key.getModifiers()));
        ui.key (code, false, modifiers (key.getModifiers()));
        repaint();
        return true;
    }
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return files.size() == 1; }
    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        const auto p = local ({ static_cast<float> (x), static_cast<float> (y) });
        ui.dropFile (p.x, p.y, files[0].toStdString());
        repaint();
    }

private:
    static std::string settingsFolder()
    {
        const auto folder = SwarmProcessor::projectFolder().getParentDirectory();
        folder.createDirectory();
        return folder.getFullPathName().toStdString();
    }
    static int modifiers (const juce::ModifierKeys& keys) { return (keys.isShiftDown() ? static_cast<int> (trig::ModShift) : 0) | (keys.isCtrlDown() ? static_cast<int> (trig::ModControl) : 0); }
    juce::Point<int> local (juce::Point<float> p) const { return { static_cast<int> ((p.x - left) / scale), static_cast<int> (p.y / scale) }; }

    SwarmProcessor& processor;
    Studio& studio;
    Host host;
    trig::TrigUI ui;
    float scale = 1.0f, left = 0.0f;
};

//============================================================================== mixer
class FaderLook final : public juce::LookAndFeel_V4
{
public:
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float position, float, float, juce::Slider::SliderStyle, juce::Slider& slider) override
    {
        const auto cx = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const float alpha = slider.isEnabled() ? 1.0f : 0.35f;
        g.setColour (juce::Colour (0xff0b0b0d));
        g.fillRect (cx - 2.5f, static_cast<float> (y), 5.0f, static_cast<float> (height));
        // 0 dB
        const auto zero = static_cast<float> (y) + static_cast<float> (height) * (1.0f - static_cast<float> (slider.valueToProportionOfLength (0.0)));
        g.setColour (look::edge);
        g.fillRect (cx - 11.0f, zero, 22.0f, 1.0f);
        const juce::Rectangle<float> handle (cx - 13.0f, position - 9.0f, 26.0f, 18.0f);
        g.setColour (juce::Colour (0xff3a3137).withMultipliedAlpha (alpha));
        g.fillRect (handle);
        g.setColour (look::edge.brighter (0.1f).withMultipliedAlpha (alpha));
        g.drawRect (handle, 1.0f);
        g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedAlpha (alpha));
        g.fillRect (handle.getX() + 1.0f, position - 1.0f, 24.0f, 2.0f);
    }
    int getSliderThumbRadius (juce::Slider&) override { return 9; }
};

class Meter final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Meter() { setTooltip (utf ("Niveau gauche et droite. Rouge en haut : trop fort. Clique pour effacer l'alerte.")); }
    void update (float left, float right)
    {
        bool changed = false;
        for (size_t side = 0; side < 2; ++side)
        {
            const float value = side == 0 ? left : right;
            level[side] = std::max (level[side] * 0.86f, value);
            const int now = level[side] < 0.001f ? 0 : juce::jlimit (0, rows, juce::roundToInt ((juce::Decibels::gainToDecibels (level[side]) + 54.0f) * rows / 60.0f));
            changed |= now != shown[side] || (value >= 1.0f && ! clipped);
            shown[side] = now;
            clipped |= value >= 1.0f;
        }
        if (changed)
            repaint();
    }
    void mouseDown (const juce::MouseEvent&) override { clipped = false; repaint(); }
    void paint (juce::Graphics& g) override
    {
        const float step = static_cast<float> (getHeight()) / rows;
        for (int side = 0; side < 2; ++side)
            for (int row = 0; row < rows; ++row)
            {
                const bool lit = row < shown[static_cast<size_t> (side)];
                const bool hot = row >= rows - 6;
                g.setColour (clipped && row == rows - 1 ? look::red : lit ? (hot ? look::red : row >= rows - 11 ? look::amber : look::gold) : look::line.withAlpha (0.75f));
                g.fillRect (static_cast<float> (side) * 9.5f, static_cast<float> (getHeight()) - static_cast<float> (row + 1) * step + 1.0f, 8.0f, step - 1.6f);
            }
    }

private:
    static constexpr int rows = 32;
    std::array<float, 2> level {};
    std::array<int, 2> shown {};
    bool clipped = false;
};

class ChannelStrip final : public juce::Component
{
public:
    ChannelStrip (SwarmProcessor& p, int index) : processor (p), studio (p.studio), strip (index)
    {
        const auto colour = strip == 0 || strip == Studio::masterStrip ? look::red : trackColour (strip - 1);
        setComponentID ("strip-" + juce::String (strip));
        const auto attach = [this] (juce::Slider& slider, const char* field, const char* help)
        {
            slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
            slider.setTooltip (utf (help));
            slider.setComponentID (Studio::stripId (strip, field));
            slider.setPopupMenuEnabled (false);
            sliders.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (studio.parameters, Studio::stripId (strip, field), slider));
            slider.setDoubleClickReturnValue (true, 0.0);
            slider.onValueChange = [this] { repaint(); };
            addAndMakeVisible (slider);
        };
        constexpr const char* fields[] { "trim", "bass", "mid", "high", "pan" };
        constexpr const char* helps[] { "Gain avant l'égaliseur. Double-clic : 0 dB.", "Grave, autour de 120 Hz.", "Médium, autour de 1 kHz.", "Aigu, au-dessus de 6 kHz.", "Place entre la gauche et la droite. Double-clic : au centre." };
        for (int i = 0; i < (strip == Studio::masterStrip ? 4 : 5); ++i)
        {
            auto& knob = knobs[static_cast<size_t> (i)];
            knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setRotaryParameters (juce::degreesToRadians (216.0f), juce::degreesToRadians (504.0f), true);
            knob.setColour (juce::Slider::rotarySliderFillColourId, colour);
            attach (knob, fields[i], helps[i]);
        }
        fader.setSliderStyle (juce::Slider::LinearVertical);
        fader.setColour (juce::Slider::rotarySliderFillColourId, colour);
        fader.setLookAndFeel (&faderLook);
        attach (fader, "level", "Volume. Double-clic : 0 dB.");
        addAndMakeVisible (meter);
        const auto button = [this] (juce::TextButton& item, const juce::String& id, const juce::String& label, const char* help)
        {
            item.setButtonText (label);
            item.setTooltip (utf (help));
            item.setComponentID (id);
            item.setClickingTogglesState (true);
            buttons.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (studio.parameters, id, item));
            addAndMakeVisible (item);
        };
        if (strip == Studio::masterStrip)
        {
            button (mute, "master_comp", "COMP", "Compresseur du mix : resserre les écarts de volume.");
            button (solo, "master_limit", "LIMIT", "Limiteur : empêche le mix de dépasser le plafond.");
            settings.setButtonText (utf ("RÉGLER"));
            settings.setComponentID ("master-settings");
            settings.setTooltip (utf ("Ouvre les réglages du compresseur et du limiteur."));
            settings.onClick = [this] { if (onSettings) onSettings(); };
            addAndMakeVisible (settings);
        }
        else
        {
            button (mute, Studio::stripId (strip, "mute"), "M", "Coupe la piste.");
            button (solo, Studio::stripId (strip, "solo"), "S", "Écoute cette piste seule.");
        }
    }
    ~ChannelStrip() override { fader.setLookAndFeel (nullptr); }

    std::function<void()> onSettings, onSelect, onOpen;
    bool selected = false, target = false;

    void refresh()
    {
        auto& levels = studio.peaks[static_cast<size_t> (strip)];
        meter.update (levels[0].exchange (0.0f), levels[1].exchange (0.0f));
        const auto title = name();
        const bool awake = strip == 0 || strip == Studio::masterStrip || studio.hasLoop (strip - 1);
        if (title != shownName || awake != active)
        {
            shownName = title;
            active = awake;
            for (auto* child : getChildren())
                child->setAlpha (active ? 1.0f : 0.4f);
            repaint();
        }
    }
    void resized() override
    {
        const int w = getWidth();
        for (int i = 0; i < 5; ++i)
            knobs[static_cast<size_t> (i)].setBounds ((w - 48) / 2, 53 + i * 60, 48, 48);
        if (strip == Studio::masterStrip)
        {
            mute.setBounds (6, 283, w - 12, 22);
            solo.setBounds (6, 309, w - 12, 22);
            settings.setBounds (6, 335, w - 12, 22);
        }
        else
        {
            mute.setBounds (6, 347, (w - 15) / 2, 20);
            solo.setBounds (9 + (w - 15) / 2, 347, (w - 15) / 2, 20);
        }
        const int top = 377, bottom = getHeight() - 24;
        fader.setBounds (4, top - 6, 32, bottom - top + 12);
        meter.setBounds (w - 24, top, 18, bottom - top);
    }
    void paint (juce::Graphics& g) override
    {
        const bool special = strip == 0 || strip == Studio::masterStrip;
        const auto colour = special ? look::red : trackColour (strip - 1);
        g.setColour (special ? juce::Colour (0xff22161b) : look::panel);
        g.fillRect (getLocalBounds());
        g.setColour (target ? look::amberLight : selected || special ? look::red : look::line);
        g.drawRect (getLocalBounds(), target ? 2 : 1);
        g.setColour (colour.withMultipliedAlpha (active ? 1.0f : 0.45f));
        g.fillRect (0, 0, getWidth(), 3);
        const auto ink = active ? look::text : look::dim.withAlpha (0.6f);
        look::write (g, strip == 0 ? juce::String ("SWARM") : strip == Studio::masterStrip ? juce::String ("MASTER") : juce::String (strip), { 2, 6, getWidth() - 4, 16 }, 12.0f, ink, juce::Justification::centred, true);
        look::write (g, shownName, { 3, 22, getWidth() - 6, 14 }, 10.0f, active ? look::dim : look::dim.withAlpha (0.6f), juce::Justification::centred);
        constexpr const char* labels[] { "ENTRÉE", "GRAVE", "MÉDIUM", "AIGU", "PLACE" };
        for (int i = 0; i < (strip == Studio::masterStrip ? 4 : 5); ++i)
            look::write (g, utf (labels[i]), { 0, 40 + i * 60, getWidth(), 13 }, 10.0f, active ? look::dim : look::dim.withAlpha (0.5f), juce::Justification::centred);
        const double value = fader.getValue();
        look::write (g, value <= -59.9 ? utf ("COUPÉ") : (value > 0.04 ? "+" : "") + juce::String (std::abs (value) < 0.05 ? 0.0 : value, 1) + " dB",
                     { 0, getHeight() - 21, getWidth(), 16 }, 11.0f, ink, juce::Justification::centred);
    }
    void mouseDown (const juce::MouseEvent& event) override
    {
        if (onSelect && strip != Studio::masterStrip)
            onSelect();
        if (event.getNumberOfClicks() > 1 && event.y < 38)
        {
            if (strip == Studio::masterStrip) { if (onSettings) onSettings(); }
            else if (onOpen) onOpen();
        }
    }

private:
    juce::String name() const
    {
        if (strip == 0)
            return studio.getRecalledTrack() >= 0 ? "reprise " + juce::String (studio.getRecalledTrack() + 1) : juce::String ("en direct");
        if (strip == Studio::masterStrip)
            return "le mix";
        return studio.getTrackName (strip - 1);
    }
    SwarmProcessor& processor;
    Studio& studio;
    int strip;
    FaderLook faderLook;
    std::array<juce::Slider, 5> knobs;
    juce::Slider fader;
    Meter meter;
    juce::TextButton mute, solo, settings;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliders;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttons;
    juce::String shownName;
    bool active = true;
};

// Compressor and limiter of the mix.
class MasterPanel final : public juce::Component
{
public:
    explicit MasterPanel (Studio& s) : studio (s)
    {
        setComponentID ("master-panel");
        struct Item { const char* id; const char* name; const char* help; };
        constexpr std::array<Item, 11> items {{ { "master_threshold", "SEUIL", "Le compresseur agit au-dessus de ce niveau." },
            { "master_ratio", "RAPPORT", "Force du compresseur." }, { "master_attack", "ATTAQUE", "Temps avant que le compresseur serre. Long : il laisse passer le claquement du kick." },
            { "master_release", "RETOUR", "Temps pour relâcher. C'est lui qui fait pomper le mix." }, { "master_makeup", "RATTRAPAGE", "Remonte le volume perdu." },
            { "master_mix", "DOSAGE", "Mélange le mix d'origine et le mix compressé." }, { "master_sidechain", "GRAVE IGNORÉ", "Le compresseur n'écoute pas ce qui est plus grave : le kick ne fait plus tout baisser." },
            { "master_push", "POUSSER", "Pousse le mix dans le limiteur : plus fort, plus dense." }, { "master_ceiling", "PLAFOND", "Niveau que le mix ne dépasse jamais." },
            { "master_recovery", "RETOUR", "Temps que met le limiteur à relâcher." }, { "", "", "" } }};
        for (size_t i = 0; i + 1 < items.size(); ++i)
        {
            auto& knob = knobs[i];
            knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setRotaryParameters (juce::degreesToRadians (216.0f), juce::degreesToRadians (504.0f), true);
            knob.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
            knob.setColour (juce::Slider::rotarySliderFillColourId, i < 7 ? look::amber : look::red);
            knob.setTooltip (utf (items[i].help));
            attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (studio.parameters, items[i].id, knob));
            const auto* parameter = studio.parameters.getParameter (items[i].id);
            knob.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
            knob.onValueChange = [this] { repaint(); };
            names[i] = utf (items[i].name);
            const int row = i < 4 ? 0 : i < 7 ? 1 : 2, column = i < 4 ? static_cast<int> (i) : i < 7 ? static_cast<int> (i) - 4 : static_cast<int> (i) - 7;
            knob.setBounds (22 + column * 92, 58 + row * 112, 60, 60);
            addAndMakeVisible (knob);
        }
        close.setBounds (width - 78, 8, 68, 22);
        close.onClick = [this] { setVisible (false); };
        addAndMakeVisible (close);
        setSize (width, 404);
    }
    static constexpr int width = 396;
    void refresh()
    {
        compression = std::max (compression * 0.9f, studio.compression.exchange (0.0f));
        limiting = std::max (limiting * 0.9f, studio.limiting.exchange (0.0f));
        repaint (0, 372, getWidth(), 32);
    }
    void paint (juce::Graphics& g) override
    {
        look::drawPanel (g, getLocalBounds(), "MASTER", look::red);
        look::write (g, "COMPRESSEUR", { 22, 38, 200, 12 }, 10.0f, look::amber);
        look::write (g, "LIMITEUR", { 22, 266, 200, 12 }, 10.0f, look::red);
        for (size_t i = 0; i < 10; ++i)
        {
            const auto box = knobs[i].getBounds();
            look::write (g, names[i], box.expanded (15, 0).withY (box.getBottom() - 2).withHeight (13), 10.0f, look::dim, juce::Justification::centred);
            const double v = knobs[i].getValue();
            const juce::String text = i == 0 || i == 4 || i == 7 || i == 8 ? juce::String (v, 1) + " dB" : i == 1 ? juce::String (v, 1) + " : 1" : i == 5 ? juce::String (juce::roundToInt (v * 100.0)) + " %"
                                    : i == 6 ? (v < 1.0 ? utf ("COUPÉ") : juce::String (juce::roundToInt (v)) + " Hz") : juce::String (v, v < 10.0 ? 1 : 0) + " ms";
            look::write (g, text, box.expanded (15, 0).withY (box.getBottom() + 11).withHeight (13), 11.0f, look::text, juce::Justification::centred);
        }
        look::write (g, "Serre de " + juce::String (compression, 1) + " dB", { 22, 378, 160, 16 }, 11.0f, compression > 0.1f ? look::amberLight : look::dim);
        look::write (g, "Limite de " + juce::String (limiting, 1) + " dB", { 206, 378, 160, 16 }, 11.0f, limiting > 0.1f ? look::red : look::dim);
    }

private:
    Studio& studio;
    std::array<juce::Slider, 10> knobs;
    std::array<juce::String, 10> names;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    juce::TextButton close { "FERMER" };
    float compression = 0.0f, limiting = 0.0f;
};

// Folders and sounds of the computer, heard in tempo with one click.
class LoopBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit LoopBrowser (Studio& s) : studio (s)
    {
        setComponentID ("loop-browser");
        const auto place = [this] (juce::Component& item, juce::Rectangle<int> box) { item.setBounds (box); addAndMakeVisible (item); };
        setSize (width, 564);
        place (choose, { 12, 38, 100, 24 });
        place (up, { 118, 38, 74, 24 });
        place (close, { width - 78, 8, 68, 22 });
        list.setModel (this);
        list.setRowHeight (22);
        list.setComponentID ("loop-list");
        list.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0d0d0f));
        place (list, { 12, 70, width - 24, 384 });
        place (half, { 12, 490, 72, 24 });
        place (twice, { 90, 490, 72, 24 });
        place (bars, { 168, 490, 106, 24 });
        place (stop, { 280, 490, 76, 24 });
        place (put, { 12, 526, width - 24, 26 });
        for (const int count : { 1, 2, 3, 4, 6, 8, 16, 32 })
            bars.addItem (juce::String (count) + (count == 1 ? " mesure" : " mesures"), count);
        bars.setTextWhenNothingSelected ("MESURES");
        bars.onChange = [this] { if (bars.getSelectedId() > 0) studio.setPreviewBeats (bars.getSelectedId() * 4.0); };
        half.onClick = [this] { if (const auto* loop = studio.getPreview()) studio.setPreviewBeats (loop->fit.beats * 0.5); };
        twice.onClick = [this] { if (const auto* loop = studio.getPreview()) studio.setPreviewBeats (loop->fit.beats * 2.0); };
        stop.onClick = [this] { studio.stopPreview(); list.deselectAllRows(); };
        put.onClick = [this] { placeNow(); };
        put.setComponentID ("loop-place");
        close.onClick = [this] { setVisible (false); };
        up.onClick = [this] { open (folder.getParentDirectory()); };
        choose.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> (utf ("Dossier de boucles"), folder);
            juce::Component::SafePointer<LoopBrowser> safe (this);
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [safe] (const juce::FileChooser& c)
            {
                if (safe != nullptr && c.getResult().isDirectory())
                    safe->open (c.getResult());
            });
        };
    }
    static constexpr int width = 516;
    std::function<void (int)> onPlaced;
    int track = -1; // where the sound goes; -1: the first free track

    void visibilityChanged() override
    {
        if (isVisible() && folder == juce::File())
        {
            const juce::File saved (memory().loadFileAsString().trim());
            open (saved.isDirectory() ? saved : juce::File::getSpecialLocation (juce::File::userMusicDirectory));
        }
        else if (! isVisible())
            studio.stopPreview();
    }
    void open (const juce::File& wanted)
    {
        if (! wanted.isDirectory())
            return;
        folder = wanted;
        folders = folder.findChildFiles (juce::File::findDirectories | juce::File::ignoreHiddenFiles, false);
        files = folder.findChildFiles (juce::File::findFiles | juce::File::ignoreHiddenFiles, false, "*.wav;*.aif;*.aiff;*.flac");
        folders.sort();
        files.sort();
        memory().getParentDirectory().createDirectory();
        memory().replaceWithText (folder.getFullPathName());
        message.clear();
        list.deselectAllRows();
        list.updateContent();
        list.scrollToEnsureRowIsOnscreen (0);
        repaint();
    }
    void refresh()
    {
        const auto* loop = studio.getPreview();
        const int free = target();
        put.setEnabled (loop != nullptr && free >= 0);
        put.setButtonText (free < 0 ? juce::String ("PLUS DE PISTE LIBRE") : "POSER SUR LA PISTE " + juce::String (free + 1));
        for (auto* item : std::initializer_list<juce::Component*> { &half, &twice, &bars, &stop })
            item->setEnabled (loop != nullptr);
        juce::String text = message;
        if (loop != nullptr)
            text = describe (loop->fit);
        if (text != info)
        {
            info = text;
            repaint (0, 456, getWidth(), 32);
        }
        const int count = loop == nullptr || std::fmod (loop->fit.beats, 4.0) != 0.0 ? 0 : juce::roundToInt (loop->fit.beats / 4.0);
        bars.setSelectedId (bars.indexOfItemId (count) >= 0 ? count : 0, juce::dontSendNotification);
    }
    static juce::String describe (const Studio::Fit& fit)
    {
        if (fit.oneShot)
            return utf ("Son court : joué tel quel, par les pas de Kinétakt");
        const double count = fit.beats / 4.0;
        const auto length = count >= 1.0 && count == std::floor (count) ? juce::String (juce::roundToInt (count)) + (count == 1.0 ? " mesure" : " mesures")
                                                                      : juce::String (fit.beats, fit.beats == std::floor (fit.beats) ? 0 : 2) + " temps";
        return juce::String (fit.tempo, std::abs (fit.tempo - std::round (fit.tempo)) < 0.05 ? 0 : 1) + " BPM (" + fit.source + "), " + length;
    }
    void paint (juce::Graphics& g) override
    {
        look::drawPanel (g, getLocalBounds(), "BOUCLES D'ACCOMPAGNEMENT", look::amber);
        look::write (g, folder.getFullPathName(), { 202, 38, width - 214, 24 }, 11.0f, look::dim);
        g.setColour (look::edge);
        g.drawRect (list.getBounds().expanded (1), 1);
        look::write (g, info.isEmpty() ? utf ("Un clic écoute la boucle calée au tempo. Un double-clic la pose.") : info, { 14, 460, width - 28, 22 }, 12.0f, info.isEmpty() ? look::dim : look::amberLight);
    }

private:
    static juce::File memory() { return SwarmProcessor::projectFolder().getParentDirectory().getChildFile ("boucles.txt"); }
    int target() const { return track >= 0 && ! studio.hasLoop (track) ? track : studio.firstFreeTrack(); }
    void placeNow()
    {
        const int where = target();
        if (where < 0)
            return;
        const auto problem = studio.placePreview (where);
        message = problem.isEmpty() ? utf ("Posée sur la piste ") + juce::String (where + 1) + "." : problem;
        list.deselectAllRows();
        if (problem.isEmpty() && onPlaced)
            onPlaced (where);
    }
    int getNumRows() override { return folders.size() + files.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool chosen) override
    {
        if (! juce::isPositiveAndBelow (row, getNumRows()))
            return;
        if (chosen)
            g.fillAll (look::active);
        const bool isFolder = row < folders.size();
        const auto file = isFolder ? folders[row] : files[row - folders.size()];
        look::write (g, isFolder ? "> " + file.getFileName() : file.getFileNameWithoutExtension(), { 10, 0, w - 90, h }, 11.5f, isFolder ? look::gold : look::text);
        bool certain = false;
        if (const double tempo = isFolder ? 0.0 : Studio::tempoInName (file.getFileNameWithoutExtension(), certain); tempo > 0.0 && certain)
            look::write (g, juce::String (tempo, tempo == std::floor (tempo) ? 0 : 1) + " BPM", { w - 84, 0, 74, h }, 11.0f, look::dim, juce::Justification::centredRight);
    }
    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row < folders.size())
            return;
        message = studio.startPreview (files[row - folders.size()]);
    }
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
    {
        if (row < folders.size())
            open (juce::File (folders[row]));
        else if (studio.getPreview() != nullptr)
            placeNow();
    }

    Studio& studio;
    juce::File folder;
    juce::Array<juce::File> folders, files;
    juce::ListBox list;
    Button choose { "DOSSIER...", "Choisit le dossier où sont tes boucles." }, up { "REMONTER", "Va au dossier du dessus." }, close { "FERMER", "Ferme la liste et arrête l'écoute." },
           half { "MOITIÉ", "La boucle dure deux fois moins de temps : elle joue plus vite." }, twice { "DOUBLE", "La boucle dure deux fois plus de temps : elle joue plus lentement." },
           stop { "ARRÊTER", "Arrête l'écoute." }, put { "POSER", "Place la boucle écoutée sur la piste." };
    juce::ComboBox bars;
    juce::String message, info;
    std::unique_ptr<juce::FileChooser> chooser;
};

class MixerPage final : public StudioPage, public juce::FileDragAndDropTarget
{
public:
    explicit MixerPage (SwarmProcessor& p) : processor (p), studio (p.studio), master (p.studio), browser (p.studio)
    {
        setComponentID ("mixer-page");
        const auto place = [this] (juce::Component& item, juce::Rectangle<int> box) { item.setBounds (box); addAndMakeVisible (item); };
        for (int i = 0; i < Studio::stripCount; ++i)
        {
            auto& strip = strips[static_cast<size_t> (i)];
            strip = std::make_unique<ChannelStrip> (p, i);
            place (*strip, { i == Studio::masterStrip ? 1191 : 16 + i * 73, 70, 69, 564 });
            strip->onSelect = [this, i] { select (i); };
            strip->onSettings = [this] { browser.setVisible (false); master.setVisible (! master.isVisible()); };
            strip->onOpen = [this, i] { openWave (i - 1); };
        }
        for (const int count : { 1, 2, 4, 8 })
            bars.addItem (juce::String (count) + (count == 1 ? " mesure" : " mesures"), count);
        bars.setSelectedId (4, juce::dontSendNotification);
        bars.setTooltip (utf ("Longueur du bounce."));
        place (bars, { 188, 7, 104, 24 });
        place (bounce, { 298, 7, 166, 24 });
        place (silence, { 470, 7, 148, 24 });
        place (neutral, { 1146, 7, 114, 24 });
        place (run, { 236, 38, 72, 24 });
        place (fitted, { 314, 38, 54, 24 });
        place (half, { 374, 38, 62, 24 });
        place (twice, { 442, 38, 62, 24 });
        place (length, { 510, 38, 104, 24 });
        place (recall, { 838, 38, 88, 24 });
        place (again, { 932, 38, 92, 24 });
        place (wave, { 1030, 38, 88, 24 });
        place (remove, { 1124, 38, 64, 24 });
        place (loops, { 1194, 38, 66, 24 });
        bounce.getProperties().set ("tab", static_cast<juce::int64> (look::amber.getARGB()));
        for (const int count : { 1, 2, 3, 4, 6, 8, 16, 32 })
            length.addItem (juce::String (count) + (count == 1 ? " mesure" : " mesures"), count);
        length.setTextWhenNothingSelected ("MESURES");
        length.setTooltip (utf ("Nombre de mesures que dure cette boucle."));

        bounce.onClick = [this]
        {
            if (studio.isBouncing())
                studio.cancelBounce();
            else
                say (studio.startBounce (bars.getSelectedId(), destination(), false));
        };
        silence.onClick = [this] { studio.muteAfterBounce.store (! studio.muteAfterBounce.load()); };
        recall.onClick = [this]
        {
            if (studio.getRecalledTrack() >= 0)
            {
                studio.leaveRecall();
                say (utf ("Reprise quittée : ton son d'avant est revenu."));
                return;
            }
            const auto problem = studio.recall (track());
            say (problem.isEmpty() ? utf ("Le synthé est revenu comme au moment du bounce. Règle-le, puis REBOUNCER.") : problem);
        };
        again.onClick = [this]
        {
            const int number = studio.getRecalledTrack();
            if (const auto* loop = number < 0 ? nullptr : studio.getLoop (number))
                say (studio.startBounce (juce::jlimit (1, 8, static_cast<int> (loop->recipe["bars"])), number, true));
        };
        run.onClick = [this] { setFlag ("run", ! flag ("run")); };
        fitted.onClick = [this] { studio.setLoopFitted (track(), ! studio.isLoopFitted (track())); };
        half.onClick = [this] { if (const auto* loop = chosen()) studio.setLoopBeats (track(), loop->fit.beats * 0.5, false); };
        twice.onClick = [this] { if (const auto* loop = chosen()) studio.setLoopBeats (track(), loop->fit.beats * 2.0, false); };
        length.onChange = [this] { if (chosen() != nullptr && length.getSelectedId() > 0) studio.setLoopBeats (track(), length.getSelectedId() * 4.0, true); };
        wave.onClick = [this] { openWave (track()); };
        remove.onClick = [this] { studio.clearLoop (track()); };
        loops.onClick = [this] { master.setVisible (false); browser.setVisible (! browser.isVisible()); };
        neutral.onClick = [this]
        {
            for (const char* field : { "trim", "bass", "mid", "high", "level", "pan" })
                if (auto* parameter = studio.parameters.getParameter (Studio::stripId (selected, field)))
                    parameter->setValueNotifyingHost (parameter->getDefaultValue());
        };
        addChildComponent (master);
        master.setTopLeftPosition (1191 - MasterPanel::width - 6, 70);
        addChildComponent (browser);
        browser.setTopLeftPosition (1264 - LoopBrowser::width, 70);
        browser.onPlaced = [this] (int number) { select (number + 1); };
        select (0);
    }

    void openLoops() { browser.setVisible (true); master.setVisible (false); }
    void closed() override { browser.setVisible (false); }
    std::function<void (int)> onWave;

    void refresh() override
    {
        for (auto& strip : strips)
            strip->refresh();
        if (master.isVisible())
            master.refresh();
        browser.track = selected - 1;
        if (browser.isVisible())
            browser.refresh();
        const int free = destination();
        const bool busy = studio.isBouncing();
        bounce.setButtonText (busy ? juce::String ("ANNULER LE BOUNCE") : free < 0 ? juce::String ("PLUS DE PISTE LIBRE") : "BOUNCE VERS PISTE " + juce::String (free + 1));
        bounce.setToggleState (busy, juce::dontSendNotification);
        bounce.setEnabled (busy || (free >= 0 && studio.getRecalledTrack() < 0));
        silence.setToggleState (studio.muteAfterBounce.load(), juce::dontSendNotification);
        const auto* loop = chosen();
        for (auto* item : std::initializer_list<juce::Component*> { &run, &fitted, &half, &twice, &length, &wave, &remove })
            item->setEnabled (loop != nullptr);
        const bool recalling = studio.getRecalledTrack() >= 0;
        recall.setEnabled (recalling || (loop != nullptr && loop->recipe.isValid() && ! busy));
        recall.setButtonText (recalling ? "QUITTER" : "REPRENDRE");
        recall.setToggleState (recalling, juce::dontSendNotification);
        again.setEnabled (recalling && ! busy);
        run.setToggleState (loop != nullptr && flag ("run"), juce::dontSendNotification);
        fitted.setToggleState (loop != nullptr && studio.isLoopFitted (track()), juce::dontSendNotification);
        const int count = loop == nullptr || std::fmod (loop->fit.beats, 4.0) != 0.0 ? 0 : juce::roundToInt (loop->fit.beats / 4.0);
        length.setSelectedId (length.indexOfItemId (count) >= 0 ? count : 0, juce::dontSendNotification);
        loops.setToggleState (browser.isVisible(), juce::dontSendNotification);

        const auto live = studio.getBounceMessage();
        if (live != lastBounce)
        {
            lastBounce = live;
            if (live.isNotEmpty())
                message = live;
        }
        const auto heading = selected == 0 ? juce::String() : "PISTE " + juce::String (selected) + ", " + studio.getTrackName (selected - 1);
        const auto about = loop == nullptr ? juce::String() : LoopBrowser::describe (loop->fit);
        if (heading != shownHeading || about != shownAbout || message != shownMessage)
        {
            shownHeading = selected == 0 ? utf ("SWARM, le synthé en direct") : heading;
            shownAbout = about;
            shownMessage = message;
            repaint (0, 0, getWidth(), 70);
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (look::back);
        look::write (g, "MIXAGE", { 12, 7, 80, 24 }, 11.5f, look::red, juce::Justification::centredLeft, true);
        look::write (g, "BOUNCE DE SWARM", { 80, 7, 102, 24 }, 11.0f, look::dim, juce::Justification::centredRight);
        look::write (g, shownMessage, { 628, 7, 510, 24 }, 11.5f, look::amberLight);
        look::write (g, shownHeading, { 16, 38, 214, 24 }, 12.0f, look::text, juce::Justification::centredLeft, true);
        look::write (g, shownAbout, { 622, 38, 210, 24 }, 11.0f, look::dim);
    }

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragMove (const juce::StringArray&, int x, int y) override { highlight (stripAt (x, y)); }
    void fileDragExit (const juce::StringArray&) override { highlight (-1); }
    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        highlight (-1);
        const int first = stripAt (x, y);
        int next = first > 0 ? first - 1 : studio.firstFreeTrack(), done = 0;
        juce::String problem;
        for (const auto& path : files)
        {
            if (next < 0 || next >= Studio::trackCount)
            {
                problem = "Plus de piste libre.";
                break;
            }
            const auto failure = studio.loadLoop (next, juce::File (path));
            if (failure.isNotEmpty())
            {
                problem = failure;
                continue;
            }
            select (next + 1);
            ++done;
            do ++next; while (next < Studio::trackCount && studio.hasLoop (next)); // the others go to free tracks
        }
        say (problem.isNotEmpty() ? problem : juce::String (done) + (done > 1 ? utf (" sons chargés.") : utf (" son chargé.")));
    }

private:
    int track() const { return selected - 1; }
    const Studio::Loop* chosen() const { return selected > 0 ? studio.getLoop (track()) : nullptr; }
    int destination() const { return selected > 0 && ! studio.hasLoop (track()) ? track() : studio.firstFreeTrack(); }
    bool flag (const char* field) const { const auto* v = selected > 0 ? studio.parameters.getRawParameterValue (Studio::stripId (selected, field)) : nullptr; return v != nullptr && v->load() > 0.5f; }
    void setFlag (const char* field, bool on) { if (auto* parameter = studio.parameters.getParameter (Studio::stripId (selected, field))) parameter->setValueNotifyingHost (on ? 1.0f : 0.0f); }
    void say (const juce::String& text) { message = text; }
    void select (int strip)
    {
        selected = strip;
        for (size_t i = 0; i < strips.size(); ++i)
        {
            strips[i]->selected = static_cast<int> (i) == strip;
            strips[i]->repaint();
        }
    }
    void openWave (int number)
    {
        if (juce::isPositiveAndBelow (number, Studio::trackCount) && studio.hasLoop (number) && onWave)
            onWave (number);
    }
    int stripAt (int x, int y) const
    {
        for (int i = 1; i <= Studio::trackCount; ++i)
            if (strips[static_cast<size_t> (i)]->getBounds().contains (x, y))
                return i;
        return -1;
    }
    void highlight (int strip)
    {
        for (size_t i = 0; i < strips.size(); ++i)
            if (const bool now = static_cast<int> (i) == strip; strips[i]->target != now)
            {
                strips[i]->target = now;
                strips[i]->repaint();
            }
    }

    SwarmProcessor& processor;
    Studio& studio;
    std::array<std::unique_ptr<ChannelStrip>, Studio::stripCount> strips;
    MasterPanel master;
    LoopBrowser browser;
    juce::ComboBox bars, length;
    Button bounce { "BOUNCE", "Enregistre SWARM sur une piste libre, calé sur la mesure. Le synthé est ensuite prêt pour un autre son.", "bounce" },
           silence { "COUPER SWARM APRÈS", "Allumé : SWARM se tait après le bounce, pour ne pas entendre deux fois le même son." },
           neutral { "REMETTRE À ZÉRO", "Remet au neutre les réglages de la piste choisie." },
           run { "LECTURE", "Lance ou arrête cette piste. Elle repart au début de son cycle." },
           fitted { "CALÉ", "Allumé : la boucle suit le tempo sans changer de hauteur. Éteint : le son joue à sa vitesse, lancé par les pas de Kinétakt." },
           half { "MOITIÉ", "La boucle dure deux fois moins de temps : elle joue plus vite." }, twice { "DOUBLE", "La boucle dure deux fois plus de temps : elle joue plus lentement." },
           recall { "REPRENDRE", "Rouvre le synthé et ses pas comme au moment du bounce de cette piste.", "recall" }, again { "REBOUNCER", "Remplace le son de la piste par la nouvelle version.", "rebounce" },
           wave { "ÉDITER L'ONDE", "Ouvre le son dans Kinétakt : début, fin, découpe par pas." }, remove { "RETIRER", "Enlève le son de la piste." },
           loops { "BOUCLES", "Ouvre la liste des boucles de l'ordinateur, écoutées au tempo.", "show-loops" };
    int selected = 0;
    juce::String message, lastBounce, shownHeading, shownAbout, shownMessage;
};
}

//============================================================================== song
namespace
{
using namespace anks::kinetakt;

class SongPage final : public StudioPage
{
public:
    explicit SongPage (SwarmProcessor& p) : processor (p), studio (p.studio)
    {
        setComponentID ("song-page");
        const auto place = [this] (juce::Component& item, juce::Rectangle<int> box) { item.setBounds (box); addAndMakeVisible (item); };
        place (blocksView, { 188, 8, 58, 26 });
        place (tracksView, { 252, 8, 62, 26 });
        place (reuse, { 336, 8, 88, 26 });
        place (vary, { 430, 8, 80, 26 });
        place (cut, { 516, 8, 70, 26 });
        place (remove, { 592, 8, 86, 26 });
        place (loop, { 699, 8, 126, 26 });
        place (open, { 831, 8, 156, 26 });
        place (grid, { 1136, 8, 132, 26 });
        for (const int count : { 1, 2, 4, 8, 16 })
            grid.addItem ("Grille : " + juce::String (count) + (count == 1 ? " mesure" : " mesures"), count);
        grid.setSelectedId (4, juce::dontSendNotification);
        grid.setTooltip (utf ("Pas de la grille quand tu poses ou étires un bloc."));
        place (curveMenu, { 12, 546, 118, 24 });
        place (curveOn, { 136, 546, 44, 24 });
        place (curveTarget, { 12, 576, 168, 24 });
        curveMenu.setTooltip (utf ("Huit courbes peuvent courir sur tout le morceau."));
        curveMenu.onChange = [this] { curve = std::max (0, curveMenu.getSelectedId() - 1); repaint(); };
        place (render, { 1075, 612, 193, 26 });
        render.getProperties().set ("tab", static_cast<juce::int64> (look::amber.getARGB()));

        blocksView.onClick = [this] { detailed = false; repaint(); };
        tracksView.onClick = [this] { detailed = true; repaint(); };
        reuse.onClick = [this] { if (const int at = studio.repeatBlock (block, false); at >= 0) block = at; };
        vary.onClick = [this]
        {
            const int at = studio.repeatBlock (block, true);
            say (at >= 0 ? utf ("Variation ") + studio.patternLabel (studio.song().blocks[static_cast<size_t> (at)].pattern) + utf (" : modifie-la, l'original ne bouge pas.") : utf ("Choisis d'abord un bloc."));
            if (at >= 0) block = at;
        };
        cut.onClick = [this] { studio.toggleCut (block, track); };
        remove.onClick = [this] { studio.removeBlock (block); block = std::min (block, studio.song().count - 1); };
        loop.onClick = [this] { studio.setLoopBlock (studio.getLoopBlock() == block ? -1 : block); if (studio.getLoopBlock() >= 0) goTo (studio.song().start (block)); };
        open.onClick = [this] { openBlock (block); };
        curveOn.onClick = [this] { auto shape = current(); shape.active = ! shape.active; studio.setLongCurve (curve, shape, true); };
        curveTarget.onClick = [this]
        {
            juce::PopupMenu menu;
            menu.setLookAndFeel (&getLookAndFeel());
            addTargets (menu, studio, current().target, true);
            menu.addSeparator();
            menu.addItem (9000, "Effacer cette courbe", current().count > 0);
            juce::Component::SafePointer<SongPage> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (curveTarget), [safe] (int choice)
            {
                if (safe == nullptr || choice == 0)
                    return;
                auto shape = safe->current();
                if (choice == 9000)
                    shape = {};
                else
                    shape.target = static_cast<int16_t> (choice - 1);
                if (choice != 9000 && shape.count == 0)
                {
                    // Starts flat, from one end of the song to the other.
                    shape.active = true;
                    shape.count = 2;
                    shape.points[0] = { 0.0f, 0.5f };
                    shape.points[1] = { static_cast<float> (std::max (16.0, safe->studio.song().length())), 0.5f };
                }
                safe->studio.setLongCurve (safe->curve, shape, true);
            });
        };
        render.onClick = [this]
        {
            if (studio.isExporting())
            {
                studio.cancelExport();
                return;
            }
            const auto folder = SwarmProcessor::projectFolder().getParentDirectory().getChildFile ("Morceaux");
            folder.createDirectory();
            chooser = std::make_unique<juce::FileChooser> ("Bounce du morceau en WAV", folder.getChildFile ("morceau.wav"), "*.wav");
            juce::Component::SafePointer<SongPage> safe (this);
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe] (const juce::FileChooser& c)
            {
                if (safe != nullptr && c.getResult() != juce::File())
                    safe->say (safe->studio.startExport (c.getResult()));
            });
        };
        naming.setComponentID ("block-name");
        naming.setFont (look::font (12.0f));
        naming.setInputRestrictions (22);
        naming.onReturnKey = [this] { finishNaming (true); };
        naming.onEscapeKey = [this] { finishNaming (false); };
        naming.onFocusLost = [this] { finishNaming (true); };
        addChildComponent (naming);
    }

    bool canUndo() const override { return studio.canUndoSong(); }
    void undo() override { studio.undoSong(); block = std::min (block, studio.song().count - 1); }
    void opened() override
    {
        if (! studio.isPlaying() && studio.song().count > 0)
            studio.setArranging (true);
        fit();
    }
    // Used by the page captures as well.
    void selectCell (int blockIndex, int trackIndex) { block = blockIndex; track = trackIndex; repaint(); }

    void refresh() override
    {
        const auto& song = studio.song();
        const bool chosen = juce::isPositiveAndBelow (block, song.count);
        for (auto* item : std::initializer_list<juce::Component*> { &reuse, &vary, &cut, &remove, &loop, &open })
            item->setEnabled (chosen);
        blocksView.setToggleState (! detailed, juce::dontSendNotification);
        tracksView.setToggleState (detailed, juce::dontSendNotification);
        loop.setToggleState (studio.getLoopBlock() >= 0, juce::dontSendNotification);
        const bool isCut = chosen && (song.blocks[static_cast<size_t> (block)].cuts >> track & 1u) != 0;
        cut.setButtonText (isCut ? "REMETTRE" : "COUPER");
        const auto& shape = current();
        curveOn.setToggleState (shape.active && shape.count > 0, juce::dontSendNotification);
        curveOn.setEnabled (shape.count > 0);
        curveTarget.setButtonText (shape.target < 0 ? utf ("CHOISIR LE RÉGLAGE") : studio.targetName (shape.target));
        if (curveRevision != studio.getSongRevision())
        {
            curveRevision = studio.getSongRevision();
            curveMenu.clear (juce::dontSendNotification);
            for (int i = 0; i < longCurves; ++i)
                curveMenu.addItem ("COURBE " + juce::String (i + 1) + (song.curves[static_cast<size_t> (i)].count > 0 ? " *" : ""), i + 1);
            curveMenu.setSelectedId (curve + 1, juce::dontSendNotification);
            if (! zoomed)
                fit();
            repaint();
        }
        if (loopRevision != studio.getLoopRevision() || sequenceRevision != studio.project().revision)
        {
            loopRevision = studio.getLoopRevision();
            sequenceRevision = studio.project().revision;
            readWaves();
            repaint();
        }
        if (const auto text = studio.takeExportMessage(); text.isNotEmpty())
            say (text);
        const auto label = studio.isExporting() ? "ANNULER  " + juce::String (juce::roundToInt (studio.getExportProgress() * 100.0f)) + " %" : juce::String ("BOUNCE DU MORCEAU EN WAV");
        if (render.getButtonText() != label)
            render.setButtonText (label);
        render.setEnabled (song.count > 0);

        const double now = studio.isArranging() ? studio.getSongSteps() : studio.project().startAt;
        const bool turning = studio.isArranging() && studio.isPlaying();
        if (turning && zoomed && (now < first || now > first + shown))
        {
            first = std::floor (now / barSteps) * barSteps;
            repaint();
        }
        if (std::abs (now - head) > 0.01)
        {
            repaint (juce::roundToInt (xOf (head)) - 8, 40, 16, 566);
            head = now;
            repaint (juce::roundToInt (xOf (head)) - 8, 40, 16, 566);
            repaint (992, 8, 140, 26);
        }
        for (int t = 0; t < 16; ++t)
        {
            const auto bits = (flag (t, "mute") ? 1 : 0) | (flag (t, "solo") ? 2 : 0);
            if (std::exchange (switches[static_cast<size_t> (t)], bits) != bits)
                repaint (0, 104, 184, 440);
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (look::back);
        look::write (g, "ARRANGEMENT", { 12, 8, 160, 26 }, 11.5f, look::red, juce::Justification::centredLeft, true);
        const auto& song = studio.song();
        const double tempo = std::max (20.0, studio.getTempo());
        const int seconds = static_cast<int> (head * 15.0 / tempo), total = static_cast<int> (song.length() * 15.0 / tempo);
        const auto clock = [] (int s) { return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2); };
        look::write (g, "mesure " + juce::String (static_cast<int> (head / barSteps + 1e-6) + 1) + " / " + juce::String (juce::roundToInt (song.length() / barSteps)) + ", " + clock (seconds) + " / " + clock (total),
                     { 992, 8, 138, 26 }, 10.5f, look::amberLight, juce::Justification::centredRight);
        paintGrid (g);
        paintBlocks (g);
        if (detailed)
            paintTracks (g);
        else
            paintCards (g);
        paintCurve (g);
        paintKeys (g);
        paintHead (g);
        if (song.count == 0)
        {
            const juce::Rectangle<int> note (left, 220, width, 70);
            look::write (g, utf ("Glisse un pattern du bas vers la ligne du temps, ou clique dessus."), note.withHeight (26), 15.0f, look::text, juce::Justification::centred);
            look::write (g, utf ("Chaque pattern devient un bloc. Tu les prépares dans Kinétakt."), note.withTrimmedTop (28).withHeight (22), 12.0f, look::dim, juce::Justification::centred);
        }
        if (message.isNotEmpty())
            look::write (g, message, { 700, 612, 366, 26 }, 11.0f, look::amberLight, juce::Justification::centredRight);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        message.clear();
        action = Action::none;
        start = event.getPosition();
        moved = false;
        const auto p = event.getPosition();
        const auto& song = studio.song();
        // Track heads
        if (p.x < 184 && p.y >= rowsTop && p.y < rowsTop + 16 * rowStep)
        {
            const int row = (p.y - rowsTop) / rowStep;
            track = trackOf (row);
            if (soloBox (row).contains (p))
                toggle (track, "solo");
            else if (muteBox (row).contains (p))
                toggle (track, "mute");
            repaint();
            return;
        }
        // Patterns to place
        if (const int key = keyAt (p); key >= 0)
        {
            if (event.mods.isPopupMenu())
            {
                studio.sequence.selectSequence (key);
                if (go) go (Place::sequencer);
                return;
            }
            pattern = key;
            action = Action::place;
            repaint();
            return;
        }
        if (p.x < left || p.x >= left + width)
            return;
        // Ruler: where playback begins
        if (p.y >= 40 && p.y < blockTop)
        {
            if (event.getNumberOfClicks() > 1) { zoomed = false; fit(); repaint(); return; }
            action = Action::seek;
            seekTo (p.x);
            return;
        }
        if (p.y >= curveTop && p.y < curveTop + curveHeight)
        {
            pressCurve (event);
            return;
        }
        double from = 0.0;
        const int found = song.blockAt (stepsAt (p.x), from);
        if (p.y >= blockTop && p.y < curveTop - 4)
        {
            // The right edge of a block changes its length.
            if (const int edge = edgeAt (p.x); edge >= 0 && p.y < rowsTop && ! event.mods.isPopupMenu())
            {
                block = edge;
                action = Action::resize;
                studio.rememberSong();
                repaint();
                return;
            }
            if (found < 0)
                return;
            block = found;
            if (p.y >= rowsTop && detailed)
            {
                track = trackOf (std::min (15, (p.y - rowsTop) / rowStep));
                if (event.mods.isPopupMenu())
                    studio.toggleCut (block, track);
                else if (event.getNumberOfClicks() > 1)
                    openBlock (block);
            }
            else if (event.mods.isPopupMenu())
                blockMenu (p, stepsAt (p.x) - from);
            else if (event.getNumberOfClicks() > 1)
                openBlock (block);
            else
                action = Action::move;
            repaint();
        }
    }
    void mouseDrag (const juce::MouseEvent& event) override
    {
        const auto p = event.getPosition();
        moved |= p.getDistanceFrom (start) > 5;
        if (! moved || action == Action::none)
            return;
        switch (action)
        {
            case Action::seek: seekTo (p.x); break;
            case Action::point: dragPoint (event); break;
            case Action::resize:
            {
                const double length = (stepsAt (p.x) - studio.song().start (block)) / barSteps;
                const int unit = event.mods.isShiftDown() ? 1 : std::max (1, grid.getSelectedId());
                studio.setBlockBars (block, std::max (unit, juce::roundToInt (length / unit) * unit));
                break;
            }
            case Action::place:
            case Action::move:
                drop = p.y >= 40 && p.y < curveTop && p.x >= left - 30 ? boundaryAt (p.x) : -1;
                setMouseCursor (juce::MouseCursor::DraggingHandCursor);
                repaint();
                break;
            case Action::none: break;
        }
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        const auto done = std::exchange (action, Action::none);
        const int where = std::exchange (drop, -1);
        setMouseCursor (juce::MouseCursor::NormalCursor);
        if (done == Action::place)
        {
            const int at = moved ? where : studio.song().count;
            if (at >= 0)
            {
                const bool first_ = studio.song().count == 0;
                const int bars = std::max (studio.naturalBars (pattern), grid.getSelectedId());
                if (studio.insertBlock (pattern, at, bars))
                    block = at;
                else
                    say ("Le morceau est plein : 256 blocs au plus.");
                if (first_ && ! studio.isPlaying())
                    studio.setArranging (true);
            }
        }
        else if (done == Action::move && moved && where >= 0)
            block = studio.moveBlock (block, where);
        if (done != Action::none)
            repaint();
    }
    void mouseMove (const juce::MouseEvent& event) override
    {
        const auto p = event.getPosition();
        const bool edge = p.y >= blockTop && p.y < rowsTop && p.x >= left && edgeAt (p.x) >= 0;
        setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override
    {
        if (event.x < left)
            return;
        const double length = std::max (64.0, studio.song().length());
        if (event.mods.isCtrlDown())
        {
            const double at = stepsAt (event.x), factor = wheel.deltaY > 0.0f ? 0.8 : 1.25;
            shown = juce::jlimit (32.0, length * 1.1, shown * factor);
            first = at - (event.x - left) * shown / width;
            zoomed = shown < length;
        }
        else
            first -= wheel.deltaY * shown * 0.4;
        first = juce::jlimit (0.0, std::max (0.0, length * 1.1 - shown), first);
        if (! zoomed)
            fit();
        repaint();
    }

private:
    enum class Action { none, seek, place, move, resize, point };
    static constexpr int left = 188, width = 1080, blockTop = 61, rowsTop = 108, rowStep = 27, rowHeight = 23, curveTop = 545, curveHeight = 57, keysTop = 612;

    static int trackOf (int row) { return row == 0 ? Studio::synthTrack : row - 1; }
    static juce::Rectangle<int> muteBox (int row) { return { 138, rowsTop + 3 + row * rowStep, 17, 17 }; }
    static juce::Rectangle<int> soloBox (int row) { return { 159, rowsTop + 3 + row * rowStep, 17, 17 }; }
    static juce::Rectangle<int> keyBox (int key) { return { left + key * 31, keysTop, 27, 26 }; }
    static int keyAt (juce::Point<int> p)
    {
        for (int i = 0; i < lab::MainSequences; ++i)
            if (keyBox (i).contains (p))
                return i;
        return -1;
    }
    double xOf (double steps) const { return left + (steps - first) * width / shown; }
    double stepsAt (int x) const { return std::max (0.0, first + (x - left) * shown / width); }
    void fit()
    {
        first = 0.0;
        shown = std::max (128.0, studio.song().length() * 1.02 + 8.0);
    }
    bool flag (int t, const char* field) const { return studio.parameters.getRawParameterValue (Studio::stripId (t == Studio::synthTrack ? 0 : t + 1, field))->load() > 0.5f; }
    void toggle (int t, const char* field)
    {
        auto* parameter = studio.parameters.getParameter (Studio::stripId (t == Studio::synthTrack ? 0 : t + 1, field));
        parameter->setValueNotifyingHost (parameter->getValue() > 0.5f ? 0.0f : 1.0f);
    }
    void say (const juce::String& text) { message = text; repaint (690, 606, 380, 34); }
    void goTo (double steps)
    {
        studio.seekSong (steps);
        head = -1.0;
    }
    void seekTo (int x) { goTo (std::floor (stepsAt (x) / barSteps + 0.25) * barSteps); }
    int edgeAt (int x) const
    {
        const auto& song = studio.song();
        double at = 0.0;
        for (int i = 0; i < song.count; ++i)
        {
            at += song.blocks[static_cast<size_t> (i)].bars * barSteps;
            if (std::abs (xOf (at) - x) < 5.0)
                return i;
        }
        return -1;
    }
    int boundaryAt (int x) const
    {
        const auto& song = studio.song();
        double at = 0.0;
        for (int i = 0; i < song.count; ++i)
        {
            const double next = at + song.blocks[static_cast<size_t> (i)].bars * barSteps;
            if (x < (xOf (at) + xOf (next)) * 0.5)
                return i;
            at = next;
        }
        return song.count;
    }
    void openBlock (int index)
    {
        if (! juce::isPositiveAndBelow (index, studio.song().count))
            return;
        if (! studio.isPlaying())
            studio.setArranging (false);
        studio.sequence.selectSequence (studio.song().blocks[static_cast<size_t> (index)].pattern);
        if (go)
            go (Place::sequencer);
    }
    void blockMenu (juce::Point<int> p, double offset)
    {
        juce::PopupMenu menu, lengths;
        menu.setLookAndFeel (&getLookAndFeel());
        const auto& chosen = studio.song().blocks[static_cast<size_t> (block)];
        const int cutBar = juce::roundToInt (offset / barSteps);
        menu.addSectionHeader ("BLOC " + studio.patternLabel (chosen.pattern));
        menu.addItem (1, "Donner un nom...");
        for (const int bars : { 1, 2, 4, 8, 12, 16, 24, 32, 64 })
            lengths.addItem (100 + bars, juce::String (bars) + (bars == 1 ? " mesure" : " mesures"), true, chosen.bars == bars);
        menu.addSubMenu ("Longueur", lengths);
        menu.addItem (2, utf ("Couper en deux à la mesure ") + juce::String (cutBar + 1), cutBar > 0 && cutBar < chosen.bars);
        menu.addItem (3, utf ("Rendre ce bloc indépendant"));
        menu.addSeparator();
        menu.addItem (4, "Supprimer");
        juce::Component::SafePointer<SongPage> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (p.x, p.y, 1, 1))), [safe, cutBar] (int choice)
        {
            if (safe == nullptr || choice == 0 || ! juce::isPositiveAndBelow (safe->block, safe->studio.song().count))
                return;
            auto& page = *safe;
            if (choice == 1) page.startNaming();
            else if (choice == 2) page.studio.splitBlock (page.block, cutBar);
            else if (choice == 3) page.studio.makeIndependent (page.block);
            else if (choice == 4) page.remove.onClick();
            else if (choice > 100)
            {
                page.studio.rememberSong();
                page.studio.setBlockBars (page.block, choice - 100);
            }
        });
    }
    void startNaming()
    {
        const double at = xOf (studio.song().start (block));
        const int number = studio.song().blocks[static_cast<size_t> (block)].pattern;
        named = number;
        naming.setText (studio.patternTitle (number), false);
        naming.setBounds (juce::jlimit (left, left + width - 150, juce::roundToInt (at)), blockTop + 8, 150, 24);
        naming.setVisible (true);
        naming.grabKeyboardFocus();
        naming.selectAll();
    }
    void finishNaming (bool keep)
    {
        if (! naming.isVisible())
            return;
        naming.setVisible (false);
        if (keep && named >= 0)
            studio.renamePattern (named, naming.getText());
        named = -1;
    }

    //-------------------------------------------------------------- long curve
    const LongCurve& current() const { return studio.song().curves[static_cast<size_t> (curve)]; }
    juce::Point<float> spot (const CurvePoint& point) const
    {
        return { static_cast<float> (xOf (point.at)), static_cast<float> (curveTop + curveHeight - 6) - point.value * static_cast<float> (curveHeight - 12) };
    }
    CurvePoint pointAt (const juce::MouseEvent& event) const
    {
        const double unit = event.mods.isShiftDown() ? 1.0 : shown > 1200.0 ? barSteps : 4.0;
        return { static_cast<float> (std::round (stepsAt (event.x) / unit) * unit), juce::jlimit (0.0f, 1.0f, static_cast<float> (curveTop + curveHeight - 6 - event.y) / static_cast<float> (curveHeight - 12)) };
    }
    void pressCurve (const juce::MouseEvent& event)
    {
        auto shape = current();
        if (shape.target < 0)
        {
            curveTarget.onClick();
            return;
        }
        held = -1;
        for (int i = 0; i < shape.count; ++i)
            if (spot (shape.points[static_cast<size_t> (i)]).getDistanceFrom (event.position) < 9.0f)
                held = i;
        if (held >= 0 && (event.mods.isPopupMenu() || event.getNumberOfClicks() > 1))
        {
            for (int i = held + 1; i < shape.count; ++i)
                shape.points[static_cast<size_t> (i - 1)] = shape.points[static_cast<size_t> (i)];
            --shape.count;
            studio.setLongCurve (curve, shape, true);
            held = -1;
            return;
        }
        if (held < 0)
        {
            if (shape.count >= curvePoints || event.mods.isPopupMenu())
                return;
            const auto added = pointAt (event);
            int at = 0;
            while (at < shape.count && shape.points[static_cast<size_t> (at)].at <= added.at)
                ++at;
            for (int i = shape.count; i > at; --i)
                shape.points[static_cast<size_t> (i)] = shape.points[static_cast<size_t> (i - 1)];
            shape.points[static_cast<size_t> (at)] = added;
            ++shape.count;
            shape.active = true;
            held = at;
            studio.setLongCurve (curve, shape, true);
        }
        else
            studio.rememberSong();
        action = Action::point;
    }
    void dragPoint (const juce::MouseEvent& event)
    {
        auto shape = current();
        if (held < 0 || held >= shape.count)
            return;
        auto wanted = pointAt (event);
        const auto index = static_cast<size_t> (held);
        if (held > 0) wanted.at = std::max (wanted.at, shape.points[index - 1].at);
        if (held + 1 < shape.count) wanted.at = std::min (wanted.at, shape.points[index + 1].at);
        shape.points[index] = wanted;
        studio.setLongCurve (curve, shape, false);
    }

    //-------------------------------------------------------------- drawing
    void readWaves()
    {
        for (int t = 0; t < Studio::trackCount; ++t)
        {
            auto& wave = waves[static_cast<size_t> (t)];
            const auto* held_ = studio.getLoop (t);
            const auto* sample = held_ == nullptr ? nullptr : held_->sample();
            if (wave.source == sample)
                continue;
            wave.source = sample;
            wave.peaks.fill (0.0f);
            if (sample == nullptr || sample->mono.empty())
                continue;
            float top = 1.0e-5f;
            for (size_t i = 0; i < wave.peaks.size(); ++i)
            {
                const size_t count = sample->mono.size(), a = i * count / wave.peaks.size(), b = std::max (a + 1, (i + 1) * count / wave.peaks.size());
                for (size_t k = a; k < std::min (b, count); ++k)
                    wave.peaks[i] = std::max (wave.peaks[i], std::abs (sample->mono[k]));
                top = std::max (top, wave.peaks[i]);
            }
            for (auto& peak : wave.peaks)
                peak /= top;
        }
    }
    template <typename Draw> void eachBlock (Draw draw) const
    {
        const auto& song = studio.song();
        double at = 0.0;
        for (int i = 0; i < song.count; ++i)
        {
            const auto& item = song.blocks[static_cast<size_t> (i)];
            const double next = at + item.bars * barSteps;
            const int a = std::max (left, juce::roundToInt (xOf (at))), b = std::min (left + width, juce::roundToInt (xOf (next)) - 2);
            if (b > a)
                draw (i, item, at, juce::Rectangle<int> (a, 0, b - a, 0));
            at = next;
        }
    }
    static juce::Colour patternColour (int pattern)
    {
        constexpr juce::uint32 colours[] { 0xffd7b75d, 0xffe33d49, 0xffffb347, 0xffb8457a, 0xffc9a86a, 0xffd2653a, 0xff9a8f63, 0xffa8493f };
        return juce::Colour (colours[pattern % 8]);
    }
    int rootOf (int number) const { return number < lab::MainSequences ? number : std::max (0, static_cast<int> (studio.project().names[static_cast<size_t> (number)].parent)); }

    void paintGrid (juce::Graphics& g) const
    {
        g.setColour (juce::Colour (0xff0d0d0f));
        g.fillRect (left, rowsTop, width, 16 * rowStep - 4);
        double unit = barSteps;
        while (unit * width / shown < 40.0)
            unit *= 2.0;
        const auto label = [] (double steps) { return juce::String (juce::roundToInt (steps / barSteps) + 1); };
        for (double at = std::ceil (first / unit) * unit; at <= first + shown; at += unit)
        {
            const auto x = static_cast<float> (xOf (at));
            g.setColour (look::line.withAlpha (0.8f));
            g.fillRect (x, 44.0f, 1.0f, static_cast<float> (curveTop + curveHeight - 44));
            look::write (g, label (at), { static_cast<int> (x) + 4, 42, 50, 16 }, 10.5f, look::dim);
        }
    }
    void paintBlocks (juce::Graphics& g) const
    {
        eachBlock ([&] (int index, const Block& item, double, juce::Rectangle<int> column)
        {
            const auto box = column.withY (blockTop).withHeight (39);
            const auto colour = patternColour (rootOf (item.pattern));
            const bool chosen = index == block, playing = index == studio.getPlayingBlock();
            g.setColour (colour.withAlpha (playing ? 0.5f : 0.26f));
            g.fillRect (box);
            g.setColour (chosen ? look::text : colour);
            g.drawRect (box, chosen ? 2 : 1);
            if (box.getWidth() < 14)
                return;
            const juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (box.reduced (3, 0));
            look::write (g, studio.patternLabel (item.pattern), { box.getX() + 7, blockTop + 4, 60, 16 }, 13.0f, look::text, juce::Justification::centredLeft, true);
            if (box.getWidth() > 74)
                look::write (g, juce::String (item.bars) + " mes.", { box.getRight() - 60, blockTop + 4, 54, 16 }, 10.0f, look::dim, juce::Justification::centredRight);
            look::write (g, studio.patternTitle (item.pattern), { box.getX() + 7, blockTop + 21, std::max (0, box.getWidth() - 12), 14 }, 11.0f, look::text);
            if (index == studio.getLoopBlock())
            {
                g.setColour (look::amberLight);
                g.fillRect (box.withHeight (3));
            }
        });
    }
    // What a track plays inside a block, as small marks along the time.
    void paintCell (juce::Graphics& g, const Block& item, int t, double from, juce::Rectangle<int> cell, juce::Colour colour) const
    {
        const auto& steps = studio.project().patterns[static_cast<size_t> (item.pattern)].tracks[static_cast<size_t> (t)];
        const double end = from + item.bars * barSteps, pixel = width / shown;
        const auto middle = static_cast<float> (cell.getCentreY());
        const auto mark = [&] (double at, float strength)
        {
            const double x = xOf (at);
            if (x >= cell.getX() && x < cell.getRight() - 1)
                g.fillRect (static_cast<float> (x), middle - 8.0f * strength, 1.4f, 16.0f * strength);
        };
        g.setColour (colour);
        if (studio.patternUses (item.pattern, t) && ! (t < Studio::trackCount && studio.getPlayMode (t) == 1))
        {
            const double speed = lab::trigSpeedFactor (steps.speed), step = 1.0 / speed;
            const int skip = std::max (1, static_cast<int> (std::ceil (2.0 / std::max (0.01, step * pixel))));
            for (int64_t k = 0; k * step < end - from; k += 1)
            {
                const auto& s = steps.steps[static_cast<size_t> (k % std::max<int64_t> (1, steps.length))];
                if (s.trig && (skip == 1 || k % skip < 1 || s.velocity > 110 || k % 4 == 0))
                    mark (from + static_cast<double> (k) * step, 0.35f + 0.65f * static_cast<float> (s.velocity) / 127.0f);
            }
            return;
        }
        const auto* sound = t < Studio::trackCount ? studio.getLoop (t) : nullptr;
        if (sound == nullptr)
            return;
        const auto& peaks = waves[static_cast<size_t> (t)].peaks;
        const double cycle = std::max (1.0, sound->fit.beats * 4.0);
        for (int x = cell.getX() + 1; x < cell.getRight() - 1; x += 3)
        {
            const double phase = std::fmod (stepsAt (x) / cycle, 1.0);
            const float level = peaks[std::min (peaks.size() - 1, static_cast<size_t> (phase * static_cast<double> (peaks.size())))];
            g.fillRect (static_cast<float> (x), middle - 8.0f * std::max (0.08f, level), 1.6f, 16.0f * std::max (0.08f, level));
        }
    }
    bool sounds (const Block& item, int t) const
    {
        if (studio.patternUses (item.pattern, t))
            return t == Studio::synthTrack || studio.hasLoop (t);
        return t < Studio::trackCount && studio.hasLoop (t) && (studio.isLoopFitted (t) || studio.getPlayMode (t) == 1) && studio.getPlayMode (t) < 2;
    }
    void paintTracks (juce::Graphics& g) const
    {
        for (int row = 0; row < 16; ++row)
        {
            const int t = trackOf (row), y = rowsTop + row * rowStep;
            const bool used = t == Studio::synthTrack || studio.hasLoop (t);
            const auto colour = trackColour (t);
            const juce::Rectangle<int> headBox (12, y, 168, rowHeight);
            g.setColour (t == track ? look::active : look::panel);
            g.fillRect (headBox);
            g.setColour (t == track ? look::red : look::line);
            g.drawRect (headBox, 1);
            look::write (g, t == Studio::synthTrack ? juce::String ("SWARM") : juce::String (t + 1), headBox.withTrimmedLeft (8).withWidth (50), 11.0f, used ? look::text : look::dim.withAlpha (0.6f), juce::Justification::centredLeft, true);
            if (t != Studio::synthTrack)
                look::write (g, studio.getTrackName (t), headBox.withTrimmedLeft (30).withWidth (94), 10.5f, used ? look::text : look::dim.withAlpha (0.6f));
            const auto key = [&] (juce::Rectangle<int> box, const char* letter, bool on)
            {
                g.setColour (on ? look::red.withAlpha (0.7f) : look::raised);
                g.fillRect (box);
                g.setColour (on ? look::red : look::edge);
                g.drawRect (box, 1);
                look::write (g, letter, box, 9.5f, on ? look::text : look::dim, juce::Justification::centred);
            };
            key (muteBox (row), "M", flag (t, "mute"));
            key (soloBox (row), "S", flag (t, "solo"));
            eachBlock ([&] (int index, const Block& item, double from, juce::Rectangle<int> column)
            {
                const auto cell = column.withY (y).withHeight (rowHeight);
                if (! g.clipRegionIntersects (cell))
                    return;
                const bool isCut = (item.cuts >> t & 1u) != 0, plays = sounds (item, t);
                if (plays && ! isCut)
                {
                    g.setColour (colour.withAlpha (0.18f));
                    g.fillRect (cell);
                    g.setColour (colour.withAlpha (0.75f));
                    g.drawRect (cell, 1);
                    paintCell (g, item, t, from, cell, colour.withAlpha (flag (t, "mute") ? 0.35f : 0.9f));
                }
                else if (plays)
                {
                    g.setColour (look::edge.withAlpha (0.6f));
                    g.drawRect (cell, 1);
                    look::write (g, utf ("coupé"), cell, 9.5f, look::dim.withAlpha (0.7f), juce::Justification::centred);
                }
                if (index == block && t == track)
                {
                    g.setColour (look::text);
                    g.drawRect (cell, 1);
                }
            });
        }
    }
    void paintCards (juce::Graphics& g) const
    {
        const double tempo = std::max (20.0, studio.getTempo());
        look::write (g, "Vue des blocs :", { 12, rowsTop + 4, 168, 18 }, 11.0f, look::text);
        look::write (g, utf ("la forme du morceau."), { 12, rowsTop + 22, 168, 18 }, 11.0f, look::dim);
        eachBlock ([&] (int index, const Block& item, double from, juce::Rectangle<int> column)
        {
            const auto box = column.withY (rowsTop).withHeight (16 * rowStep - 4);
            const auto colour = patternColour (rootOf (item.pattern));
            g.setColour (colour.withAlpha (index == block ? 0.24f : 0.12f));
            g.fillRect (box);
            g.setColour (index == block ? look::text : colour.withAlpha (0.8f));
            g.drawRect (box, 1);
            const juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (box.reduced (2));
            look::write (g, studio.patternLabel (item.pattern), { box.getX() + 10, rowsTop + 8, 120, 46 }, 34.0f, colour.brighter (0.3f), juce::Justification::centredLeft, true);
            look::write (g, studio.patternTitle (item.pattern), { box.getX() + 10, rowsTop + 56, 200, 18 }, 13.0f, look::text);
            const int seconds = juce::roundToInt (item.bars * barSteps * 15.0 / tempo);
            look::write (g, juce::String (item.bars) + " mesures, " + juce::String (seconds) + " s", { box.getX() + 10, rowsTop + 76, 200, 16 }, 11.0f, look::dim);
            int line = 0;
            for (int row = 0; row < 16; ++row)
            {
                const int t = trackOf (row);
                if (! sounds (item, t) || (item.cuts >> t & 1u) != 0)
                    continue;
                const auto cell = box.withY (rowsTop + 108 + line++ * 19).withHeight (15).reduced (6, 0);
                g.setColour (trackColour (t).withAlpha (0.14f));
                g.fillRect (cell);
                paintCell (g, item, t, from, cell.reduced (0, 1), trackColour (t).withAlpha (0.8f));
                g.setColour (juce::Colour (0xcc111114));
                g.fillRect (cell.withWidth (std::min (cell.getWidth(), 76)));
                look::write (g, t == Studio::synthTrack ? juce::String ("SWARM") : studio.getTrackName (t), cell.withTrimmedLeft (4).withWidth (70), 9.5f, look::text);
            }
        });
    }
    void paintCurve (juce::Graphics& g) const
    {
        const juce::Rectangle<int> area (left, curveTop, width, curveHeight);
        look::drawScreen (g, area);
        const auto& shape = current();
        if (shape.count == 0)
        {
            look::write (g, utf ("COURBE LONGUE : choisis à gauche le réglage à faire évoluer sur tout le morceau, puis clique ici pour poser des points."), area, 11.0f, look::dim, juce::Justification::centred);
            return;
        }
        const juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (area.reduced (1));
        const auto colour = shape.active ? look::red : look::dim;
        juce::Path line, fill;
        line.startNewSubPath (static_cast<float> (left), spot (shape.points[0]).y);
        for (int i = 0; i < shape.count; ++i)
            line.lineTo (spot (shape.points[static_cast<size_t> (i)]));
        line.lineTo (static_cast<float> (left + width), spot (shape.points[static_cast<size_t> (shape.count - 1)]).y);
        fill = line;
        fill.lineTo (static_cast<float> (left + width), static_cast<float> (area.getBottom()));
        fill.lineTo (static_cast<float> (left), static_cast<float> (area.getBottom()));
        fill.closeSubPath();
        g.setColour (colour.withAlpha (0.18f));
        g.fillPath (fill);
        g.setColour (colour);
        g.strokePath (line, juce::PathStrokeType (1.8f));
        g.setColour (look::text);
        for (int i = 0; i < shape.count; ++i)
        {
            const auto p = spot (shape.points[static_cast<size_t> (i)]);
            g.fillEllipse (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f);
        }
    }
    void paintKeys (juce::Graphics& g) const
    {
        look::write (g, utf ("PATTERNS À POSER"), { 12, keysTop, 168, 26 }, 11.0f, look::dim);
        for (int i = 0; i < lab::MainSequences; ++i)
        {
            const auto box = keyBox (i);
            bool used = false;
            for (int t = 0; t < 16 && ! used; ++t)
                used = studio.patternUses (i, t);
            const bool chosen = action == Action::place && pattern == i;
            g.setColour (chosen ? look::active : look::raised);
            g.fillRect (box);
            g.setColour (chosen ? look::red : used ? patternColour (i).withAlpha (0.8f) : look::edge);
            g.drawRect (box, 1);
            look::write (g, studio.patternLabel (i), box, 11.5f, used ? look::text : look::dim.withAlpha (0.7f), juce::Justification::centred, used);
        }
    }
    void paintHead (juce::Graphics& g) const
    {
        const auto x = static_cast<float> (xOf (head));
        if (x >= left - 1 && x <= left + width)
        {
            g.setColour (look::text);
            g.fillRect (x - 0.7f, 50.0f, 1.4f, static_cast<float> (curveTop + curveHeight - 50));
            juce::Path mark;
            mark.addTriangle (x - 6.0f, 42.0f, x + 6.0f, 42.0f, x, 51.0f);
            g.fillPath (mark);
        }
        if (drop >= 0)
        {
            const auto at = static_cast<float> (xOf (studio.song().start (drop)));
            g.setColour (look::amberLight);
            g.fillRect (at - 2.0f, static_cast<float> (blockTop - 4), 4.0f, 48.0f);
        }
    }

    SwarmProcessor& processor;
    Studio& studio;
    Button blocksView { "BLOCS", "Montre la forme du morceau." }, tracksView { "PISTES", "Montre ce que joue chaque piste dans chaque bloc." },
           reuse { "RÉUTILISER", "Répète le bloc choisi juste après. Les deux restent liés : modifier l'un modifie l'autre.", "reuse-block" },
           vary { "VARIATION", "Répète le bloc choisi avec une copie du pattern, que tu peux changer sans toucher à l'original.", "vary-block" },
           cut { "COUPER", "Coupe la piste choisie dans ce bloc seulement. Un clic droit sur la case fait pareil.", "cut-cell" }, remove { "SUPPRIMER", "Enlève le bloc choisi." },
           loop { "BOUCLER LE BLOC", "Reste sur ce bloc tant que c'est allumé." }, open { "OUVRIR DANS KINÉTAKT", "Ouvre les pas de ce bloc. Un double-clic fait pareil." },
           curveOn { "ACTIVE", "Allume ou éteint cette courbe." }, curveTarget { "CHOISIR LE RÉGLAGE", "Ce que la courbe fait bouger : un potard de SWARM, le pad ou un volume.", "curve-target" },
           render { "BOUNCE DU MORCEAU EN WAV", "Fabrique le WAV de tout l'arrangement, sans attendre la durée du morceau.", "render-song" };
    juce::ComboBox grid, curveMenu;
    juce::TextEditor naming;
    std::unique_ptr<juce::FileChooser> chooser;
    struct Wave { const anks::Sample* source = nullptr; std::array<float, 256> peaks {}; };
    std::array<Wave, Studio::trackCount> waves;
    std::array<int, 16> switches {};
    double first = 0.0, shown = 256.0, head = 0.0;
    bool zoomed = false, detailed = true, moved = false;
    int block = 0, track = Studio::synthTrack, pattern = 0, curve = 0, held = -1, drop = -1, named = -1;
    Action action = Action::none;
    juce::Point<int> start;
    unsigned curveRevision = ~0u, loopRevision = ~0u;
    uint64_t sequenceRevision = ~uint64_t { 0 };
    juce::String message;
};
}

std::unique_ptr<StudioPage> createSequencerPage (SwarmProcessor& p) { return std::make_unique<SequencerPage> (p); }
std::unique_ptr<StudioPage> createMixerPage (SwarmProcessor& p) { return std::make_unique<MixerPage> (p); }
std::unique_ptr<StudioPage> createSongPage (SwarmProcessor& p) { return std::make_unique<SongPage> (p); }
void openLoopList (StudioPage& page) { if (auto* mixer = dynamic_cast<MixerPage*> (&page)) mixer->openLoops(); }
void openWave (StudioPage& page, int track) { if (auto* sequencer = dynamic_cast<SequencerPage*> (&page)) sequencer->openTrack (track); }
void onWave (StudioPage& page, std::function<void (int)> open) { if (auto* mixer = dynamic_cast<MixerPage*> (&page)) mixer->onWave = std::move (open); }
