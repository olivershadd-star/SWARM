#include "PluginEditor.h"
#include "PresetLibrary.h"
#include "SequencerEditor.h"

using look::utf;

namespace
{
constexpr size_t fieldCount = anks::patchFields.size();

struct KnobText { const char* id; const char* name; const char* help; };

// Short names for the knobs, and one plain sentence for the help line.
constexpr std::array<KnobText, fieldCount> knobTexts {{
    { "detuneA", "DÉSACCORD", "Écarte les 7 oscillateurs de l'essaim A. Peu : son serré. Beaucoup : son large et flou." },
    { "widthA", "LARGEUR", "Étale l'essaim A entre la gauche et la droite." },
    { "motionA", "MOUVEMENT", "Fait bouger lentement la hauteur, la place et le niveau de chaque oscillateur." },
    { "detuneB", "DÉSACCORD", "Écarte les 7 oscillateurs de l'essaim B. Peu : son serré. Beaucoup : son large et flou." },
    { "widthB", "LARGEUR", "Étale l'essaim B entre la gauche et la droite." },
    { "motionB", "MOUVEMENT", "Fait bouger lentement la hauteur, la place et le niveau de chaque oscillateur." },
    { "mix", "MÉLANGE A/B", "Dose l'essaim A à gauche et l'essaim B à droite." },
    { "cutoff", "COUPURE", "Ferme ou ouvre le filtre. À gauche : sombre. À droite : brillant." },
    { "resonance", "RÉSONANCE", "Fait ressortir le son à l'endroit où le filtre coupe." },
    { "drive", "SATURATION", "Salit le son. Le volume est rattrapé : seule la matière change." },
    { "attack", "ATTAQUE", "Temps que met le son à monter." },
    { "release", "RELÂCHE", "Temps que met le son à s'éteindre après la note." },
    { "output", "VOLUME", "Niveau de sortie. Les crêtes trop fortes sont arrondies au lieu de craquer." },
    { "tuneA", "ACCORD", "Transpose l'essaim A, en demi-tons." },
    { "densityA", "DENSITÉ", "Nombre d'oscillateurs de l'essaim A, à volume égal." },
    { "shapeA", "FORME", "Passe de la dent de scie à l'impulsion." },
    { "tuneB", "ACCORD", "Transpose l'essaim B, en demi-tons." },
    { "densityB", "DENSITÉ", "Nombre d'oscillateurs de l'essaim B, à volume égal." },
    { "shapeB", "FORME", "Passe de la dent de scie à l'impulsion." },
    { "lfoRate", "VITESSE", "Vitesse du LFO." },
    { "lfoDepth", "VERS FILTRE", "Quantité de LFO envoyée à la coupure du filtre." },
    { "delayMix", "DOSAGE", "Quantité de délai." },
    { "delayTime", "TEMPS", "Temps entre deux répétitions." },
    { "delayFeedback", "RETOUR", "Nombre de répétitions." },
    { "lfoMix", "VERS MÉLANGE", "Le LFO passe d'un essaim à l'autre." },
    { "lfoShape", "VERS FORME", "Le LFO change la forme d'onde des deux essaims, en sens opposé." },
    { "lfoDetune", "VERS DÉSACCORD", "Le LFO écarte et resserre les oscillateurs." },
    { "lfoWave", "ONDE", "De la pointe du triangle à la rondeur du sinus." },
    { "lfoPoly", "PAR NOTE", "À droite, chaque note a son propre LFO." },
    { "velocityShape", "FORCE > FORME", "La force de frappe change la forme d'onde." },
    { "wheelCutoff", "MOLETTE > FILTRE", "La molette de modulation ouvre ou ferme le filtre." },
    { "centerA", "CENTRE", "Niveau de l'oscillateur central face aux six autres." },
    { "pulseA", "IMPULSION", "Largeur de l'impulsion. Agit quand FORME est monté." },
    { "centerB", "CENTRE", "Niveau de l'oscillateur central face aux six autres." },
    { "pulseB", "IMPULSION", "Largeur de l'impulsion. Agit quand FORME est monté." },
    { "decay", "DÉCLIN", "Temps pour descendre de la crête à la tenue." },
    { "sustain", "TENUE", "Niveau gardé tant que la note est tenue." },
    { "voiceFilter", "PAR NOTE", "Chaque note a son propre filtre. Nécessaire pour l'enveloppe, le clavier et le type." },
    { "filterDecay", "DÉCLIN FILTRE", "Temps que met l'enveloppe du filtre à retomber." },
    { "filterEnv", "VERS FILTRE", "Ouvre (à droite) ou ferme (à gauche) le filtre au début de la note." },
    { "filterMode", "TYPE", "Passe-bas, passe-bande ou passe-haut." },
    { "keyTrack", "CLAVIER", "Les notes aiguës ouvrent davantage le filtre." },
    { "spreadA", "COURBE", "Change la répartition des oscillateurs désaccordés." },
    { "panMotionA", "PLACE", "Mouvement gauche-droite de chaque oscillateur." },
    { "ampMotionA", "NIVEAU", "Mouvement de niveau de chaque oscillateur." },
    { "spreadB", "COURBE", "Change la répartition des oscillateurs désaccordés." },
    { "panMotionB", "PLACE", "Mouvement gauche-droite de chaque oscillateur." },
    { "ampMotionB", "NIVEAU", "Mouvement de niveau de chaque oscillateur." },
    { "routeDepth1", "PROFONDEUR", "Force du lien 1. À gauche, il agit à l'envers." },
    { "routeDepth2", "PROFONDEUR", "Force du lien 2. À gauche, il agit à l'envers." },
    { "chorusMix", "DOSAGE", "Quantité de chorus." },
    { "chorusRate", "VITESSE", "Vitesse du chorus." },
    { "chorusDepth", "PROFONDEUR", "Ampleur du chorus." },
    { "reverbMix", "DOSAGE", "Quantité de réverbération." },
    { "reverbDecay", "TEMPS", "Longueur de la réverbération." },
    { "reverbDamping", "AMORTI", "Assombrit la queue de la réverbération." },
    { "lifeA", "VIE", "Stable : chaque note est identique, idéal pour une basse. Vivant : chaque oscillateur dérive et chaque note est différente." },
    { "lifeB", "VIE", "Stable : chaque note est identique, idéal pour une basse. Vivant : chaque oscillateur dérive et chaque note est différente." },
    { "filterCharacter", "CARACTÈRE", "Propre : neutre. Crémeux : épais et rond. Agressif : la résonance crie." },
    { "filterPush", "POUSSER", "Envoie le son plus fort dans le filtre, qui sature de l'intérieur." },
    { "bassSplit", "GRAVE PROPRE", "Tout ce qui est sous cette frontière échappe à la saleté. À gauche : coupé." },
    { "bassLevel", "GRAVE", "Niveau du grave propre." },
    { "driveShape", "FORME", "Douce : chaude. Dure : coupante. Pliée : métallique et déchirée." },
    { "driveBite", "MORDANT", "Salit davantage les aigus avant la saturation." },
    { "driveMix", "SALE / NET", "Mélange le son sale et le son d'origine." },
    { "driveTone", "LISSAGE", "Adoucit le haut du son sale. À droite : coupé." },
    { "metalMix", "DOSAGE", "Les deux essaims se modulent l'un l'autre. Le son sort de la gamme et devient métallique." },
    { "metalMode", "MÉTAL", "Anneau : grinçant. FM : cloche et choc." },
    { "metalRatio", "RAPPORT", "Écart entre les deux essaims. Loin d'un nombre rond, le son devient dissonant." },
    { "metalDecay", "DÉCLIN", "Durée du métal après l'attaque. À fond : il reste." },
    { "plateMix", "TÔLE", "Fait résonner une plaque de tôle derrière le synthé." },
    { "plateSize", "TAILLE", "Petite plaque aiguë ou grande plaque grave." },
    { "plateDecay", "RÉSONNE", "Temps pendant lequel la tôle continue de vibrer." },
    { "glide", "GLISSÉ", "Temps pour glisser d'une note à l'autre." },
    { "unison", "UNISSON", "Empile chaque note jusqu'à 4 fois. Demande autant de voix et de calcul en plus." },
    { "unisonDetune", "ÉCART", "Désaccord entre les copies de l'unisson." },
    { "unisonWidth", "LARGEUR", "Écarte les copies de l'unisson entre gauche et droite." },
    { "bendRange", "MOLETTE", "Amplitude de la molette de hauteur, en demi-tons." },
    { "velocityLevel", "VÉLOCITÉ", "Influence de la force de frappe sur le volume." },
    { "soundGain", "NIVEAU DU SON", "Met ce son au même niveau que les autres. Les presets et le Mutator le règlent seuls." }
}};

size_t field (const char* id) noexcept { return SwarmProcessor::fieldIndex (id); }

// Capitals keep their accents on every system.
juce::String capitals (const juce::String& value)
{
    return value.toUpperCase().replaceCharacters (utf ("éèêàâîôûç"), utf ("ÉÈÊÀÂÎÔÛÇ"));
}

juce::String curveName (size_t index)
{
    const juce::String id (knobTexts[index].id), name (utf (knobTexts[index].name));
    if (id == "filterDecay" || id == "driveShape" || id == "metalMix" || id == "metalDecay")
        return id == "filterDecay" ? utf ("DÉCLIN FILTRE") : id == "driveShape" ? utf ("FORME SALETÉ") : id == "metalMix" ? utf ("MÉTAL") : utf ("DÉCLIN MÉTAL");
    if (id.endsWith ("A") || id.endsWith ("B"))
        return name + " " + id.getLastCharacters (1);
    if (id.startsWith ("lfo")) return "LFO " + name.toLowerCase();
    if (id.startsWith ("delay")) return utf ("DÉLAI ") + name.toLowerCase();
    if (id.startsWith ("chorus")) return "CHORUS " + name.toLowerCase();
    if (id.startsWith ("reverb")) return utf ("RÉVERB ") + name.toLowerCase();
    if (id.startsWith ("routeDepth")) return "LIEN " + id.getLastCharacters (1);
    if (id == "unisonDetune" || id == "unisonWidth") return "UNISSON " + name.toLowerCase();
    if (id == "metalMode") return utf ("ANNEAU / FM");
    return name;
}

juce::String formatValue (size_t index, double value)
{
    const juce::String key (knobTexts[index].id);
    const auto whole = [] (double v) { return juce::String (juce::roundToInt (v)); };
    const auto hertz = [&] (double v) { return v < 1000.0 ? whole (v) + " Hz" : juce::String (v / 1000.0, 2) + " kHz"; };
    const auto time = [&] (double v) { return v < 1.0 ? whole (v * 1000.0) + " ms" : juce::String (v, 2) + " s"; };
    if (key.startsWith ("detune") || key == "unisonDetune") return juce::String (value, 1) + " ct";
    if (key.startsWith ("tune")) return (value > 0.04 ? "+" : "") + juce::String (value, std::abs (value - std::round (value)) < 0.04 ? 0 : 1) + " st";
    if (key.startsWith ("density")) return juce::String (value, std::abs (value - std::round (value)) < 0.04 ? 0 : 1) + " / 7";
    if (key == "lfoRate" || key == "chorusRate") return juce::String (value, 2) + " Hz";
    if (key == "cutoff") return hertz (value);
    if (key == "bassSplit") return value <= 20.5 ? utf ("COUPÉ") : hertz (value);
    if (key == "driveTone") return value >= 17900.0 ? utf ("COUPÉ") : hertz (value);
    const auto decibels = [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (std::abs (v) < 0.05 ? 0.0 : v, 1) + " dB"; };
    if (key == "bassLevel" || key == "soundGain") return decibels (value);
    if (key == "output") return value < 0.001 ? "SILENCE" : decibels (juce::Decibels::gainToDecibels (value / 0.78));
    if (key == "metalDecay" && value >= 7.9) return "TENU";
    if (key == "glide" && value < 0.001) return utf ("COUPÉ");
    if (key == "metalRatio") return juce::String (value, 2);
    if (key == "unison") return whole (value) + " voix";
    if (key == "bendRange") return whole (value) + " st";
    if (key == "attack" || key == "release" || key == "decay" || key == "filterDecay" || key == "delayTime" || key == "reverbDecay"
        || key == "metalDecay" || key == "plateDecay" || key == "glide")
        return time (value);
    const bool signedValue = key == "lfoMix" || key == "lfoShape" || key == "lfoDetune" || key == "velocityShape" || key == "wheelCutoff"
                          || key == "filterEnv" || key.startsWith ("spread") || key.startsWith ("panMotion") || key.startsWith ("ampMotion")
                          || key.startsWith ("routeDepth");
    return (signedValue && value >= 0.005 ? "+" : "") + whole (value * 100.0) + " %";
}
}

//==============================================================================
class SwarmEditor::Knob final : public juce::Component
{
public:
    Knob (SwarmEditor& e, const char* id, juce::Colour colour = look::red, int dialSize = 66, bool linear = false)
        : editor (e), index (field (id)), size (dialSize), flat (linear)
    {
        const auto& parameter = *editor.processor.parameters.getParameter (id);
        const auto defaultValue = parameter.convertFrom0to1 (parameter.getDefaultValue());
        const auto setup = [&] (juce::Slider& dial, const juce::String& componentId)
        {
            dial.setComponentID (componentId);
            dial.setTitle (curveName (index));
            dial.setSliderStyle (flat ? juce::Slider::LinearHorizontal : juce::Slider::RotaryHorizontalVerticalDrag);
            dial.setRotaryParameters (juce::degreesToRadians (216.0f), juce::degreesToRadians (504.0f), true);
            dial.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
            dial.setDoubleClickReturnValue (true, defaultValue);
            dial.setMouseDragSensitivity (220);
            dial.setVelocityModeParameters (0.32, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
            dial.setColour (juce::Slider::rotarySliderFillColourId, colour);
            dial.setTooltip (utf (knobTexts[index].help));
            dial.setPopupMenuEnabled (false);
            dial.addMouseListener (this, false);
            dial.onDragStart = [this, &dial]
            {
                dragged = &dial;
                editor.sequencer->startKnobGesture (index, static_cast<float> (dial.valueToProportionOfLength (dial.getValue())));
            };
            dial.onDragEnd = [this]
            {
                dragged = nullptr;
                editor.processor.motion.touchKnob (-1);
            };
            addChildComponent (dial);
        };
        setup (live, id);
        setup (scene, "scene-" + juce::String (id));
        live.setVisible (true);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (editor.processor.parameters, id, live);
        const auto& range = editor.processor.getKnobRange (index);
        live.setNormalisableRange (range);
        scene.setNormalisableRange (range);
        live.onValueChange = [this] { played (live); repaint(); };
        scene.onValueChange = [this]
        {
            editor.setField (index, static_cast<float> (scene.getValue()));
            played (scene);
            editor.timerCallback();
        };
        editor.knobs.push_back (this);
    }

    void refresh (bool morphing, bool animated, float edited, float effective)
    {
        live.setVisible (! morphing);
        scene.setVisible (morphing);
        if (morphing && dragged != &scene)
            scene.setValue (edited, juce::dontSendNotification);
        auto& dial = morphing ? scene : live;
        if (editor.editingCorner || animated)
        {
            const auto marker = dial.valueToProportionOfLength (effective);
            if (dial.getProperties().set ("playedPosition", marker))
                dial.repaint();
        }
        else if (dial.getProperties().remove ("playedPosition"))
            dial.repaint();
        const auto text = formatValue (index, animated && ! editor.editingCorner && dragged == nullptr ? effective : dial.getValue());
        if (text != shown)
        {
            shown = text;
            repaint();
        }
    }

    void setAsleep (bool asleep)
    {
        for (auto* dial : { &live, &scene })
            if (asleep ? dial->getProperties().set ("asleep", true) : dial->getProperties().remove ("asleep"))
                dial->repaint();
    }

    size_t getField() const noexcept { return index; }

    void paint (juce::Graphics& g) override
    {
        if (flat)
            return;
        look::write (g, utf (knobTexts[index].name), getLocalBounds().withHeight (14), 11.0f, look::dim, juce::Justification::centred);
        look::write (g, shown, getLocalBounds().withTop (14 + size).withHeight (16), 12.0f, look::text, juce::Justification::centred);
    }

    void resized() override
    {
        auto box = getLocalBounds();
        if (! flat)
            box = box.withTop (14).withHeight (size);
        live.setBounds (box);
        scene.setBounds (box);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (! event.mods.isPopupMenu())
            return;
        juce::PopupMenu menu;
        menu.addSectionHeader (curveName (index));
        for (int lane = 1; lane <= 3; ++lane)
            menu.addItem (lane, utf ("Lier à la piste ") + juce::String (lane));
        menu.addSeparator();
        menu.addItem (4, utf ("Valeur de départ"));
        juce::Component::SafePointer<Knob> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int result)
        {
            if (safe == nullptr || result == 0)
                return;
            auto& dial = safe->scene.isVisible() ? safe->scene : safe->live;
            if (result == 4)
                dial.setValue (dial.getDoubleClickReturnValue(), juce::sendNotificationSync);
            else
                safe->editor.sequencer->linkField (static_cast<size_t> (result - 1), safe->index);
        });
    }

private:
    void played (juce::Slider& dial)
    {
        if (dragged != &dial)
            return;
        const auto position = static_cast<float> (dial.valueToProportionOfLength (dial.getValue()));
        if (! editor.editingCorner)
            editor.processor.motion.touchKnob (static_cast<int> (index), position);
        editor.sequencer->moveKnob (index, position);
    }

    SwarmEditor& editor;
    size_t index;
    int size;
    bool flat;
    juce::String shown;
    juce::Slider live, scene;
    juce::Slider* dragged = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
// A row of buttons that share one setting.
class SwarmEditor::Choice final : public juce::Component
{
public:
    struct Option { const char* label; float value; const char* help; };

    Choice (SwarmEditor& e, const juce::String& name, std::initializer_list<Option> list, std::function<int()> selected, std::function<void (float)> choose)
        : getSelected (std::move (selected))
    {
        for (const auto& option : list)
        {
            auto* button = buttons.add (new juce::TextButton (utf (option.label)));
            button->setComponentID (name + "-" + juce::String (buttons.size()));
            button->setTooltip (utf (option.help));
            button->onClick = [this, choose, value = option.value, editor = &e]
            {
                choose (value);
                editor->timerCallback();
            };
            addAndMakeVisible (button);
        }
        e.choices.push_back (this);
    }

    // The usual case: the buttons are three places on the course of a field.
    static std::unique_ptr<Choice> forField (SwarmEditor& e, const char* id, std::initializer_list<Option> list)
    {
        const auto index = field (id);
        std::vector<float> values;
        for (const auto& option : list)
            values.push_back (option.value);
        return std::make_unique<Choice> (e, id, list,
            [&e, index, values]
            {
                const float now = e.shownValue (index);
                int best = 0;
                for (size_t i = 1; i < values.size(); ++i)
                    if (std::abs (values[i] - now) < std::abs (values[static_cast<size_t> (best)] - now))
                        best = static_cast<int> (i);
                return best;
            },
            [&e, index] (float value) { e.setField (index, value); });
    }

    void refresh()
    {
        const int chosen = getSelected();
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setToggleState (i == chosen, juce::dontSendNotification);
    }

    void setAsleep (bool asleep) { setAlpha (asleep ? 0.45f : 1.0f); }

    void resized() override
    {
        auto box = getLocalBounds();
        const int count = buttons.size();
        for (int i = 0; i < count; ++i)
        {
            const int width = (box.getWidth() - 5 * (count - 1 - i)) / (count - i);
            buttons[i]->setBounds (box.removeFromLeft (width));
            box.removeFromLeft (5);
        }
    }

private:
    juce::OwnedArray<juce::TextButton> buttons;
    std::function<int()> getSelected;
};

//==============================================================================
class SwarmEditor::Page : public juce::Component
{
public:
    explicit Page (SwarmEditor& e) : editor (e) { setInterceptsMouseClicks (true, true); }
    virtual void refresh() {}
    virtual void opened() {}

    void paint (juce::Graphics& g) override
    {
        for (const auto& item : panels)
            look::drawPanel (g, item.box, item.title, item.colour, item.note);
        paintScreens (g);
    }

protected:
    struct Panel { juce::Rectangle<int> box; juce::String title; juce::Colour colour = look::red; juce::String note; };
    virtual void paintScreens (juce::Graphics&) {}

    Knob& knob (const char* id, juce::Rectangle<int> box, juce::Colour colour = look::red, int size = 66)
    {
        auto item = std::make_unique<Knob> (editor, id, colour, size);
        item->setBounds (box);
        addAndMakeVisible (*item);
        auto& result = *item;
        owned.push_back (std::move (item));
        return result;
    }

    // Places knobs side by side at equal distances.
    void row (juce::Rectangle<int> area, std::initializer_list<const char*> ids, juce::Colour colour = look::red, int size = 66)
    {
        int left = static_cast<int> (ids.size());
        for (const auto* id : ids)
            knob (id, area.removeFromLeft (area.getWidth() / left--), colour, size);
    }

    Choice& choice (std::unique_ptr<Choice> item, juce::Rectangle<int> box)
    {
        item->setBounds (box);
        addAndMakeVisible (*item);
        auto& result = *item;
        owned.push_back (std::move (item));
        return result;
    }

    void place (juce::Component& item, juce::Rectangle<int> box)
    {
        item.setBounds (box);
        addAndMakeVisible (item);
    }

    SwarmEditor& editor;
    std::vector<Panel> panels;
    std::vector<std::unique_ptr<juce::Component>> owned;
};

//==============================================================================
class SwarmEditor::MorphPad final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MorphPad (SwarmEditor& e) : editor (e)
    {
        setComponentID ("morph-pad");
        setTitle ("Pad des quatre coins");
        setTooltip (utf ("Glisse pour mélanger les quatre coins. Un clic sur un nom de coin y va directement."));
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
    }

    void refresh()
    {
        const bool driven = editor.processor.isPadDriven();
        const auto now = driven ? editor.processor.getPlayedPad() : juce::Point<float> (x()->getValue(), y()->getValue());
        const bool active = editor.isMorphing() || driven;
        if (now != shown || active != awake)
        {
            if (active && now != shown)
            {
                trail.push_back (shown);
                if (trail.size() > 28)
                    trail.erase (trail.begin());
            }
            shown = now;
            awake = active;
            repaint();
        }
        else if (! trail.empty() && ++idle % 3 == 0)
        {
            trail.erase (trail.begin());
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds();
        look::drawScreen (g, box);
        const auto area = plot();
        g.setColour (juce::Colour (0xff5a4320));
        g.drawVerticalLine (box.getCentreX(), 0.0f, static_cast<float> (getHeight()));
        g.drawHorizontalLine (box.getCentreY(), 0.0f, static_cast<float> (getWidth()));
        const float strength = awake ? 1.0f : 0.45f;
        const auto spot = [&area] (juce::Point<float> p) { return juce::Point<float> (area.getX() + p.x * area.getWidth(), area.getY() + p.y * area.getHeight()); };
        for (size_t i = 0; i < trail.size(); ++i)
        {
            const auto p = spot (trail[i]);
            g.setColour (look::amber.withAlpha (0.8f * static_cast<float> (i + 1) / static_cast<float> (trail.size())));
            g.fillEllipse (p.x - 1.5f, p.y - 1.5f, 3.0f, 3.0f);
        }
        const auto at = spot (shown);
        g.setColour (look::red.withMultipliedAlpha (strength));
        g.drawEllipse (at.x - 16.0f, at.y - 16.0f, 32.0f, 32.0f, 1.5f);
        g.setColour (look::text.withMultipliedAlpha (strength));
        g.fillEllipse (at.x - 7.0f, at.y - 7.0f, 14.0f, 14.0f);
        const auto weights = anks::sceneWeights (shown.x, shown.y);
        for (int i = 0; i < 4; ++i)
        {
            const auto corner = cornerBox (i);
            const auto side = i % 2 == 0 ? juce::Justification::centredLeft : juce::Justification::centredRight;
            const auto letter = juce::String::charToString (static_cast<juce::juce_wchar> ('A' + i));
            const auto name = editor.processor.getCornerName (i);
            const bool chosen = editor.editingCorner && editor.editedScene == i;
            look::write (g, name.isEmpty() ? letter : (i % 2 == 0 ? letter + "  " + name : name + "  " + letter),
                         corner.withHeight (15), 11.5f, (chosen ? look::red.brighter (0.4f) : look::text).withMultipliedAlpha (std::max (0.7f, strength)), side, true);
            look::write (g, juce::String (juce::roundToInt (weights[static_cast<size_t> (i)] * 100.0f)) + " %",
                         corner.withTrimmedTop (15), 11.0f, look::amberLight.withMultipliedAlpha (std::max (0.6f, strength)), side);
        }
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        for (int i = 0; i < 4; ++i)
            if (cornerBox (i).contains (event.getPosition()))
            {
                if (editor.isMorphing())
                {
                    editor.setParameter ("morphX", static_cast<float> (i % 2));
                    editor.setParameter ("morphY", static_cast<float> (i / 2));
                }
                else
                {
                    editor.processor.rememberSound();
                    editor.processor.recallScene (i);
                }
                return;
            }
        if (! editor.isMorphing())
            editor.setParameter ("morphOn", 1.0f);
        moving = true;
        x()->beginChangeGesture();
        y()->beginChangeGesture();
        move (event.position);
    }

    void mouseDrag (const juce::MouseEvent& event) override { if (moving) move (event.position); }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (! moving)
            return;
        moving = false;
        x()->endChangeGesture();
        y()->endChangeGesture();
    }

private:
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (18.0f, 18.0f); }
    juce::Rectangle<int> cornerBox (int i) const
    {
        return { i % 2 == 0 ? 9 : getWidth() - 134, i < 2 ? 7 : getHeight() - 37, 125, 30 };
    }
    juce::RangedAudioParameter* x() const { return editor.processor.parameters.getParameter ("morphX"); }
    juce::RangedAudioParameter* y() const { return editor.processor.parameters.getParameter ("morphY"); }
    void move (juce::Point<float> position)
    {
        const auto area = plot();
        x()->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (position.x - area.getX()) / area.getWidth()));
        y()->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (position.y - area.getY()) / area.getHeight()));
        refresh();
    }

    SwarmEditor& editor;
    juce::Point<float> shown { -1.0f, -1.0f };
    std::vector<juce::Point<float>> trail;
    bool awake = false, moving = false;
    int idle = 0;
};

//==============================================================================
class SwarmEditor::SwarmsPage final : public Page
{
public:
    explicit SwarmsPage (SwarmEditor& e) : Page (e), pad (e), mix (e, "mix", look::amber, 20, true)
    {
        const juce::Rectangle<int> a (0, 0, 261, 420), middle (269, 0, 290, 420), b (567, 0, 261, 420);
        panels = { { a, "ESSAIM A", look::red, "7 oscillateurs" }, { middle, "PAD DES 4 COINS" }, { b, "ESSAIM B", look::amber, "7 oscillateurs" } };
        for (int bank = 0; bank < 2; ++bank)
        {
            const auto box = (bank == 0 ? a : b).reduced (11, 0);
            const auto colour = bank == 0 ? look::red : look::amber;
            const char* life = bank == 0 ? "lifeA" : "lifeB";
            const auto index = field (life);
            screens[static_cast<size_t> (bank)] = box.withTop (33).withHeight (124).withWidth (239);
            const auto buttons = box.withTop (166).withHeight (26);
            choice (std::make_unique<Choice> (e, life, std::initializer_list<Choice::Option> { { "STABLE", 0.0f, knobTexts[index].help }, { "VIVANT", 0.6f, knobTexts[index].help } },
                        [&e, index] { return e.shownValue (index) > 0.015f ? 1 : 0; },
                        [&e, index] (float value) { if (value <= 0.0f || e.shownValue (index) <= 0.015f) e.setField (index, value); }),
                    buttons.withWidth (156));
            auto& solo = solos[static_cast<size_t> (bank)];
            solo.setButtonText ("SEUL");
            solo.setTooltip (utf ("Écoute cet essaim seul. Un second clic remet le mélange."));
            solo.onClick = [this, bank]
            {
                const auto mixField = field ("mix");
                const float wanted = static_cast<float> (bank), now = editor.shownValue (mixField);
                if (std::abs (now - wanted) < 0.001f)
                    editor.setField (mixField, beforeSolo);
                else
                {
                    if (now > 0.001f && now < 0.999f)
                        beforeSolo = now;
                    editor.setField (mixField, wanted);
                }
                editor.timerCallback();
            };
            place (solo, buttons.withTrimmedLeft (161));
            const auto knobs = (bank == 0 ? a : b).reduced (7, 0);
            if (bank == 0)
            {
                row (knobs.withTop (203).withHeight (98), { "detuneA", "densityA", "widthA" }, colour);
                row (knobs.withTop (310).withHeight (98), { "shapeA", "tuneA", "motionA" }, colour);
            }
            else
            {
                row (knobs.withTop (203).withHeight (98), { "detuneB", "densityB", "widthB" }, colour);
                row (knobs.withTop (310).withHeight (98), { "shapeB", "tuneB", "motionB" }, colour);
            }
        }

        const auto inner = middle.reduced (11, 0);
        place (pad, inner.withTop (33).withHeight (246));
        cornerRow = inner.withTop (290).withHeight (26);
        auto letters = cornerRow.withTrimmedLeft (cornerRow.getWidth() - 151);
        for (int i = 0; i < 4; ++i)
        {
            const auto letter = juce::String::charToString (static_cast<juce::juce_wchar> ('A' + i));
            auto& button = corners[static_cast<size_t> (i)];
            button.setButtonText (letter);
            button.setComponentID ("corner-" + letter);
            button.onClick = [this, i]
            {
                if (editor.editingCorner)
                    editor.editedScene = i;
                else if (editor.isMorphing())
                {
                    editor.setParameter ("morphX", static_cast<float> (i % 2));
                    editor.setParameter ("morphY", static_cast<float> (i / 2));
                }
                else
                    editor.processor.captureScene (i);
                editor.timerCallback();
            };
            place (button, letters.removeFromLeft (34));
            letters.removeFromLeft (5);
        }
        place (mix, inner.withTop (330).withHeight (20).reduced (62, 0));
        mixRow = inner.withTop (330).withHeight (20);
        auto bottom = inner.withTop (366).withHeight (26);
        morph.setComponentID ("morph-on");
        morph.setButtonText ("PAD ACTIF");
        morph.setTooltip (utf ("Allumé : le son suit le pad. Éteint : les potards commandent directement."));
        morph.onClick = [this] { editor.setParameter ("morphOn", editor.isMorphing() ? 0.0f : 1.0f); editor.timerCallback(); };
        place (morph, bottom.removeFromLeft (82));
        bottom.removeFromLeft (5);
        edit.setComponentID ("edit-corner");
        edit.setTooltip (utf ("Les potards règlent alors un seul coin, sans déplacer le pad."));
        edit.onClick = [this] { editor.editingCorner = ! editor.editingCorner && editor.isMorphing(); editor.timerCallback(); };
        place (edit, bottom.removeFromLeft (118));
        bottom.removeFromLeft (5);
        reset.setComponentID ("reset-morph-trims");
        reset.setButtonText ("RAZ");
        reset.setTooltip (utf ("Efface les retouches faites aux potards pendant que le pad est actif."));
        reset.onClick = [this] { editor.processor.clearMorphTrims(); editor.timerCallback(); };
        place (reset, bottom);
    }

    void refresh() override
    {
        const bool morphing = editor.isMorphing();
        morph.setToggleState (morphing, juce::dontSendNotification);
        edit.setEnabled (morphing);
        edit.setToggleState (editor.editingCorner, juce::dontSendNotification);
        edit.setButtonText (editor.editingCorner ? "RETOUR AU JEU" : "MODIFIER UN COIN");
        reset.setEnabled (morphing);
        const auto label = editor.editingCorner ? utf ("COIN MODIFIÉ") : (morphing ? utf ("ALLER AU COIN") : utf ("CAPTURER DANS"));
        if (label != cornerLabel)
        {
            cornerLabel = label;
            repaint (cornerRow);
        }
        for (int i = 0; i < 4; ++i)
        {
            auto& button = corners[static_cast<size_t> (i)];
            button.setToggleState (editor.editingCorner && editor.editedScene == i, juce::dontSendNotification);
            button.setTooltip (editor.editingCorner ? utf ("Choisit le coin que les potards règlent.")
                               : (morphing ? utf ("Place le pad sur ce coin.") : utf ("Range le son actuel dans ce coin.")));
        }
        const float balance = editor.shownValue (field ("mix"));
        solos[0].setToggleState (balance < 0.001f, juce::dontSendNotification);
        solos[1].setToggleState (balance > 0.999f, juce::dontSendNotification);
        pad.refresh();
        for (const auto& screen : screens)
            repaint (screen);
    }

private:
    void paintScreens (juce::Graphics& g) override
    {
        drawSwarm (g, 0);
        drawSwarm (g, 1);
        look::write (g, cornerLabel, cornerRow, 11.0f, look::dim);
        look::write (g, "ESSAIM A", mixRow, 10.5f, look::red.brighter (0.2f));
        look::write (g, "ESSAIM B", mixRow, 10.5f, look::amber, juce::Justification::centredRight);
    }

    void drawSwarm (juce::Graphics& g, size_t bank)
    {
        const auto box = screens[bank];
        const auto& p = editor.playedPatch;
        const auto colour = bank == 0 ? look::red : look::amber;
        look::drawScreen (g, box);
        const float detune = bank == 0 ? p.detuneA : p.detuneB, density = bank == 0 ? p.densityA : p.densityB,
                    motion = bank == 0 ? p.motionA : p.motionB, life = bank == 0 ? p.lifeA : p.lifeB,
                    centre = anks::swarmCenterGain (bank == 0 ? p.centerA : p.centerB), spread = bank == 0 ? p.spreadA : p.spreadB;
        const float middle = static_cast<float> (box.getCentreX()), reach = 10.0f + detune * 1.55f;
        const auto area = box.toFloat().reduced (5.0f, 6.0f);
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (box.reduced (1));
        for (int i = 0; i < anks::oscillatorsPerSwarm; ++i)
        {
            const float place = static_cast<float> (i - 3) / 3.0f, curved = place + spread * place * (1.0f - std::abs (place));
            const float pair = std::abs (static_cast<float> (i - 3));
            const float weight = i == 3 ? centre : (2.0f - centre) * anks::clamp01 ((density + 1.0f) * 0.5f - pair);
            const auto& edit = editor.shownOscillators[bank][static_cast<size_t> (i)];
            const float shown = std::min (1.0f, weight * edit.gain);
            if (shown < 0.02f)
                continue;
            const float sway = (motion * 5.0f + life * 7.0f), seed = static_cast<float> (i) * 1.7f + static_cast<float> (bank) * 2.3f;
            juce::Path path;
            juce::Point<float> last;
            for (float y = 0.0f; y <= area.getHeight() - 14.0f; y += 4.0f)
            {
                const float t = editor.animation + y * 0.045f;
                last = { middle + curved * reach + edit.semitones * 1.6f + sway * (0.6f * std::sin (t + seed) + 0.4f * std::sin (t * 2.31f + seed * 2.0f)), area.getY() + y };
                if (y == 0.0f) path.startNewSubPath (last); else path.lineTo (last);
            }
            g.setColour (colour.withAlpha (i == 3 ? 1.0f : 0.25f + 0.55f * shown));
            g.strokePath (path, juce::PathStrokeType (i == 3 ? 3.0f : 1.8f));
            const float radius = (i == 3 ? 4.5f : 3.2f) * (0.6f + 0.4f * shown);
            if (i == 3) g.setColour (look::amberLight);
            g.fillEllipse (last.x - radius, last.y - radius + 3.0f, radius * 2.0f, radius * 2.0f);
        }
    }

    MorphPad pad;
    Knob mix;
    std::array<juce::Rectangle<int>, 2> screens;
    std::array<juce::TextButton, 2> solos;
    std::array<juce::TextButton, 4> corners;
    juce::TextButton morph, edit, reset;
    juce::Rectangle<int> cornerRow, mixRow;
    juce::String cornerLabel;
    float beforeSolo = 0.42f;
};

//==============================================================================
class SwarmEditor::TonePage final : public Page
{
public:
    explicit TonePage (SwarmEditor& e) : Page (e)
    {
        const juce::Rectangle<int> a (0, 0, 266, 420), b (274, 0, 290, 420), c (572, 0, 256, 420);
        panels = { { a, "FILTRE", look::red, utf ("sature de l'intérieur") }, { b, utf ("GRAVE ET SALETÉ"), look::red, "le grave reste intact" },
                   { c, utf ("MÉTAL / A CONTRE B"), look::amber } };
        filterScreen = a.reduced (11, 0).withTop (33).withHeight (92);
        choice (Choice::forField (e, "filterCharacter", { { "PROPRE", 0.0f, "Filtre neutre, sans couleur." }, { "CRÉMEUX", 0.5f, "Épais et rond, quatre étages qui saturent doucement." },
                                                          { "AGRESSIF", 1.0f, "La résonance se cogne et crie." } }), a.reduced (11, 0).withTop (134).withHeight (26));
        const auto types = a.reduced (11, 0).withTop (165).withHeight (26);
        typeChoice = &choice (Choice::forField (e, "filterMode", { { "BAS", 0.0f, "Passe-bas : garde le grave." }, { "BANDE", 0.5f, "Passe-bande : garde le milieu." },
                                                      { "HAUT", 1.0f, "Passe-haut : garde l'aigu." } }), types.withWidth (160));
        const auto perNote = field ("voiceFilter");
        note.setButtonText ("PAR NOTE");
        note.setComponentID ("voiceFilter-toggle");
        note.setTooltip (utf (knobTexts[perNote].help));
        note.onClick = [this, perNote] { editor.setField (perNote, editor.shownValue (perNote) > 0.5f ? 0.0f : 1.0f); editor.timerCallback(); };
        place (note, types.withTrimmedLeft (165));
        const auto inA = a.reduced (7, 0), inB = b.reduced (7, 0), inC = c.reduced (5, 0);
        row (inA.withTop (203).withHeight (98), { "cutoff", "resonance", "filterPush" });
        knob ("filterEnv", inA.withTop (310).withHeight (98).withWidth (84));
        asleep.push_back (dynamic_cast<Knob*> (owned.back().get()));
        knob ("filterDecay", inA.withTop (310).withHeight (98).withTrimmedLeft (84).withWidth (84));
        asleep.push_back (dynamic_cast<Knob*> (owned.back().get()));
        knob ("keyTrack", inA.withTop (310).withHeight (98).withTrimmedLeft (168));
        asleep.push_back (dynamic_cast<Knob*> (owned.back().get()));

        dirtScreen = b.reduced (11, 0).withTop (33).withHeight (124);
        choice (Choice::forField (e, "driveShape", { { "DOUCE", 0.0f, "Saturation chaude." }, { "DURE", 0.5f, "Saturation coupante." },
                                                     { "PLIÉE", 1.0f, "L'onde se replie : métallique et déchirée." } }), b.reduced (11, 0).withTop (166).withHeight (26));
        knob ("bassSplit", inB.withTop (203).withHeight (98).withWidth (92), look::gold);
        knob ("bassLevel", inB.withTop (203).withHeight (98).withTrimmedLeft (92).withWidth (92), look::gold);
        knob ("drive", inB.withTop (203).withHeight (98).withTrimmedLeft (184));
        row (inB.withTop (310).withHeight (98), { "driveBite", "driveMix", "driveTone" });

        metalScreen = c.reduced (11, 0).withTop (33).withHeight (124);
        const auto dose = field ("metalMix"), mode = field ("metalMode");
        choice (std::make_unique<Choice> (e, "metal", std::initializer_list<Choice::Option> { { "ANNEAU", 0.0f, "Les essaims se multiplient : grinçant et dissonant." },
                    { "FM", 1.0f, "Les essaims font vibrer leurs hauteurs : cloche et choc." }, { "COUPÉ", 2.0f, "Retire le métal." } },
                    [&e, dose, mode] { return e.shownValue (dose) < 0.005f ? 2 : (e.shownValue (mode) > 0.5f ? 1 : 0); },
                    [&e, dose, mode] (float value)
                    {
                        if (value > 1.5f) { e.setField (dose, 0.0f); return; }
                        e.setField (mode, value);
                        if (e.shownValue (dose) < 0.005f) e.setField (dose, 0.4f);
                    }), c.reduced (11, 0).withTop (166).withHeight (26));
        row (inC.withTop (203).withHeight (98), { "metalMix", "metalRatio", "metalDecay" }, look::amber);
        row (inC.withTop (310).withHeight (98), { "plateMix", "plateSize", "plateDecay" }, look::gold);
    }

    void refresh() override
    {
        const bool perNote = editor.shownValue (field ("voiceFilter")) > 0.01f;
        note.setToggleState (perNote, juce::dontSendNotification);
        typeChoice->setAsleep (! perNote);
        for (auto* item : asleep)
            item->setAsleep (! perNote);
        repaint (filterScreen);
        repaint (dirtScreen);
        repaint (metalScreen);
    }

private:
    void paintScreens (juce::Graphics& g) override
    {
        const auto& p = editor.playedPatch;
        const float cutoff = editor.processor.getFilterCutoff();
        look::drawScreen (g, filterScreen, "coupure " + formatValue (field ("cutoff"), cutoff));
        {
            const auto box = filterScreen.toFloat().reduced (1.0f);
            const float q = 0.55f + p.resonance * 7.5f, creamy = 1.0f - std::abs (2.0f * p.filterCharacter - 1.0f), mode = p.voiceFilter > 0.01f ? p.filterMode : 0.0f;
            juce::Path curve;
            for (float x = 0.0f; x <= box.getWidth(); x += 2.0f)
            {
                const float f = 30.0f * std::pow (600.0f, x / box.getWidth()), r = f / std::max (cutoff, 40.0f);
                const float below = std::sqrt ((1.0f - r * r) * (1.0f - r * r) + r * r / (q * q));
                const float low = 1.0f / below / (1.0f + creamy * r * r), band = r / below, high = r * r / below;
                const float level = mode < 0.5f ? anks::lerp (low, band, mode * 2.0f) : anks::lerp (band, high, mode * 2.0f - 1.0f);
                const float y = box.getY() + box.getHeight() * juce::jlimit (0.03f, 1.0f, 0.42f - juce::Decibels::gainToDecibels (level) / 58.0f);
                if (x == 0.0f) curve.startNewSubPath (box.getX(), y); else curve.lineTo (box.getX() + x, y);
            }
            fillUnder (g, curve, box, look::amber);
        }
        look::drawScreen (g, dirtScreen);
        {
            const auto box = dirtScreen.toFloat();
            const bool split = p.bassSplit > 21.0f;
            const float border = split ? 36.0f + 100.0f * std::log2 (p.bassSplit / 20.0f) / 4.4f : 0.0f, middle = box.getCentreY() + 4.0f;
            if (split)
            {
                g.setColour (look::gold.withAlpha (0.10f));
                g.fillRect (box.withWidth (border));
                g.setColour (look::text.withAlpha (0.7f));
                const float dashes[] { 3.0f, 4.0f };
                g.drawDashedLine ({ box.getX() + border, box.getY(), box.getX() + border, box.getBottom() }, dashes, 2);
                juce::Path clean;
                const float height = 30.0f * std::min (1.5f, juce::Decibels::decibelsToGain (p.bassLevel));
                for (float x = 0.0f; x <= border - 3.0f; x += 2.0f)
                {
                    const float y = middle - height * std::sin (x * 0.055f);
                    if (x == 0.0f) clean.startNewSubPath (box.getX() + 1.0f, y); else clean.lineTo (box.getX() + x, y);
                }
                g.setColour (look::gold);
                g.strokePath (clean, juce::PathStrokeType (2.6f));
                look::write (g, "PROPRE", dirtScreen.reduced (7, 5).withHeight (12).withWidth (juce::roundToInt (border) - 9), 10.0f, look::gold);
            }
            juce::Path dirty;
            bool begun = false;
            const float push = 1.0f + 2.0f * p.drive + 14.0f * p.drive * p.drive, soft = std::max (0.0f, 1.0f - 2.0f * p.driveShape),
                        fold = std::max (0.0f, 2.0f * p.driveShape - 1.0f), hard = 1.0f - soft - fold;
            for (float x = border + 4.0f; x <= box.getWidth() - 2.0f; x += 1.0f)
            {
                const float in = (0.42f * std::sin (x * 0.15f) + p.driveBite * 0.24f * std::sin (x * 0.71f)) * push * 1.4f;
                float out = soft * std::tanh (in) + hard * juce::jlimit (-1.0f, 0.86f, in * 1.15f) + fold * std::sin (in * 1.3f);
                out = anks::lerp (0.42f * std::sin (x * 0.15f), out, p.driveMix);
                const float y = middle - 38.0f * out;
                if (! begun) dirty.startNewSubPath (box.getX() + x, y); else dirty.lineTo (box.getX() + x, y);
                begun = true;
            }
            g.setColour (look::red);
            g.strokePath (dirty, juce::PathStrokeType (2.0f));
            look::write (g, "SALE", dirtScreen.withTrimmedLeft (juce::roundToInt (border) + 8).withTrimmedTop (5).withHeight (12), 10.0f, look::red.brighter (0.35f));
        }
        const bool off = p.metalMix < 0.005f && p.plateMix < 0.005f;
        look::drawScreen (g, metalScreen, off ? utf ("métal coupé") : utf ("partiels hors de la gamme"));
        {
            const auto box = metalScreen.toFloat().reduced (10.0f, 8.0f).withTrimmedBottom (14.0f);
            const auto bar = [&] (float ratio, float height, juce::Colour colour, float decay)
            {
                const float x = box.getX() + box.getWidth() * std::log2 (std::max (0.12f, ratio) / 0.12f) / 7.2f;
                if (x > box.getRight() || height < 0.02f)
                    return;
                const float top = box.getBottom() - box.getHeight() * height;
                g.setColour (colour.withAlpha (0.35f));
                g.drawLine (x, top, std::min (box.getRight(), x + 5.0f + 16.0f * decay), anks::lerp (top, box.getBottom(), 0.75f), 1.0f);
                g.setColour (colour);
                g.fillRect (x - 1.3f, top, 2.6f, box.getHeight() * height);
            };
            const float tail = std::min (1.0f, p.metalDecay / 4.0f);
            for (int h = 1; h < 7; ++h)
                bar (static_cast<float> (h), 0.42f * (1.0f - 0.8f * p.metalMix) / std::sqrt (static_cast<float> (h)), look::dim.withAlpha (0.55f), 0.0f);
            for (int h = 1; h < 5; ++h)
            {
                const float level = p.metalMix * 0.95f / std::sqrt (static_cast<float> (h));
                bar (static_cast<float> (h) + p.metalRatio, level, look::amber, tail);
                bar (std::abs (static_cast<float> (h) - p.metalRatio), level * 0.8f, look::amber, tail);
            }
            int n = 0;
            for (const float ratio : { 1.0f, 1.71f, 2.77f, 4.17f, 5.95f, 8.11f })
                bar (0.5f * std::exp2 (2.4f - 3.2f * p.plateSize) * ratio, p.plateMix * (0.8f - 0.1f * static_cast<float> (n++)), look::red, std::min (1.0f, p.plateDecay / 5.0f));
        }
    }

    static void fillUnder (juce::Graphics& g, juce::Path curve, juce::Rectangle<float> box, juce::Colour colour)
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (box.toNearestInt());
        auto area = curve;
        area.lineTo (box.getBottomRight());
        area.lineTo (box.getBottomLeft());
        area.closeSubPath();
        g.setColour (colour.withAlpha (0.16f));
        g.fillPath (area);
        g.setColour (colour);
        g.strokePath (curve, juce::PathStrokeType (2.4f));
    }

    juce::Rectangle<int> filterScreen, dirtScreen, metalScreen;
    juce::TextButton note;
    Choice* typeChoice = nullptr;
    std::vector<Knob*> asleep;
};

//==============================================================================
class SwarmEditor::PlayingPage final : public Page
{
public:
    explicit PlayingPage (SwarmEditor& e) : Page (e)
    {
        const juce::Rectangle<int> a (0, 0, 266, 420), b (274, 0, 290, 420), c (572, 0, 256, 420);
        panels = { { a, "JEU" }, { b, "ENVELOPPES" }, { c, "ESPACE", look::amber } };
        glideScreen = a.reduced (11, 0).withTop (33).withHeight (100);
        const auto* mode = e.processor.parameters.getRawParameterValue ("voiceMode");
        choice (std::make_unique<Choice> (e, "voiceMode", std::initializer_list<Choice::Option> { { "POLY", 0.0f, "Plusieurs notes à la fois." }, { "MONO", 1.0f, "Une seule note, chaque frappe relance le son." },
                    { "LIÉ", 2.0f, "Une seule note. Elle glisse quand les notes se chevauchent." } },
                    [mode] { return juce::roundToInt (mode->load()); }, [&e] (float value) { e.setParameter ("voiceMode", value); }), a.reduced (11, 0).withTop (143).withHeight (26));
        const auto inA = a.reduced (7, 0), inB = b.reduced (7, 0), inC = c.reduced (5, 0);
        row (inA.withTop (184).withHeight (98), { "glide", "unison", "unisonDetune" });
        row (inA.withTop (296).withHeight (98), { "unisonWidth", "bendRange", "velocityLevel" }, look::gold);
        envelopeScreen = b.reduced (11, 0).withTop (33).withHeight (136);
        row (inB.withTop (184).withHeight (98), { "attack", "decay", "sustain" });
        knob ("release", inB.withTop (296).withHeight (98).withWidth (92));
        knob ("filterDecay", inB.withTop (296).withHeight (98).withTrimmedLeft (92).withWidth (92), look::gold);
        knob ("filterEnv", inB.withTop (296).withHeight (98).withTrimmedLeft (184), look::gold);
        const std::array<std::array<const char*, 3>, 3> groups {{ { "chorusMix", "chorusRate", "chorusDepth" }, { "delayMix", "delayTime", "delayFeedback" },
                                                                  { "reverbMix", "reverbDecay", "reverbDamping" } }};
        for (int i = 0; i < 3; ++i)
        {
            const auto& group = groups[static_cast<size_t> (i)];
            row (inC.withTop (52 + i * 124).withHeight (90), { group[0], group[1], group[2] }, look::amber, 56);
        }
    }

    void refresh() override
    {
        repaint (glideScreen);
        repaint (envelopeScreen);
    }

private:
    void paintScreens (juce::Graphics& g) override
    {
        const auto& p = editor.playedPatch;
        const int mode = juce::roundToInt (editor.processor.parameters.getRawParameterValue ("voiceMode")->load());
        look::drawScreen (g, glideScreen, mode == 2 ? utf ("glisse si les notes se touchent") : (p.glide < 0.001f ? utf ("sans glissé") : utf ("glisse à chaque note")));
        {
            const auto box = glideScreen.toFloat().reduced (1.0f, 0.0f);
            const float start = box.getX() + 66.0f, end = start + std::min (150.0f, 4.0f + 105.0f * std::sqrt (p.glide)), low = box.getBottom() - 34.0f, high = box.getY() + 20.0f;
            const int copies = juce::roundToInt (p.unison);
            for (int i = 0; i < copies; ++i)
            {
                const float offset = copies == 1 ? 0.0f : (2.0f * static_cast<float> (i) / static_cast<float> (copies - 1) - 1.0f) * (1.5f + p.unisonDetune * 0.22f);
                juce::Path path;
                path.startNewSubPath (box.getX(), low + offset);
                path.lineTo (start, low + offset);
                path.cubicTo ((start + end) * 0.5f, low + offset, (start + end) * 0.5f, high + offset, end, high + offset);
                path.lineTo (box.getRight(), high + offset);
                g.setColour (look::red.withAlpha (copies == 1 ? 1.0f : 0.75f));
                g.strokePath (path, juce::PathStrokeType (copies == 1 ? 2.6f : 1.8f));
            }
        }
        look::drawScreen (g, envelopeScreen);
        {
            const auto box = envelopeScreen.toFloat().reduced (8.0f, 12.0f);
            const auto wide = [] (float seconds) { return 6.0f + 62.0f * std::sqrt (std::min (seconds, 4.0f) / 2.0f); };
            const float a = wide (p.attack), d = wide (p.decay), r = wide (p.release), hold = std::max (24.0f, box.getWidth() - a - d - r);
            const float scale = box.getWidth() / (a + d + r + hold);
            const auto at = [&] (float x, float level) { return juce::Point<float> (box.getX() + x * scale, box.getBottom() - level * box.getHeight()); };
            juce::Path volume, tone;
            volume.startNewSubPath (at (0.0f, 0.0f));
            volume.lineTo (at (a, 1.0f));
            volume.quadraticTo (at (a + d * 0.25f, p.sustain), at (a + d, p.sustain));
            volume.lineTo (at (a + d + hold, p.sustain));
            volume.quadraticTo (at (a + d + hold + r * 0.25f, 0.02f), at (a + d + hold + r, 0.0f));
            const float middle = 0.5f, peak = juce::jlimit (0.0f, 1.0f, middle + 0.46f * p.filterEnv), f = wide (p.filterDecay);
            tone.startNewSubPath (at (0.0f, peak));
            tone.quadraticTo (at (f * 0.3f, middle), at (f * 1.6f, middle));
            tone.lineTo (at (a + d + hold + r, middle));
            g.setColour (look::gold);
            g.strokePath (tone, juce::PathStrokeType (1.8f));
            g.setColour (look::red);
            g.strokePath (volume, juce::PathStrokeType (2.4f));
            look::write (g, "VOLUME", envelopeScreen.reduced (8, 5).withHeight (12), 10.0f, look::red.brighter (0.35f), juce::Justification::centredRight);
            look::write (g, "FILTRE", envelopeScreen.reduced (8, 5).withTrimmedTop (13).withHeight (12), 10.0f, look::gold, juce::Justification::centredRight);
        }
        int y = 34;
        for (const auto* title : { "CHORUS", "DÉLAI", "RÉVERB" })
        {
            look::write (g, utf (title), { 583, y, 120, 14 }, 11.0f, look::amber, juce::Justification::centredLeft, true);
            y += 124;
        }
    }

    juce::Rectangle<int> glideScreen, envelopeScreen;
};

//==============================================================================
class SwarmEditor::ModulationPage final : public Page
{
public:
    explicit ModulationPage (SwarmEditor& e) : Page (e)
    {
        const juce::Rectangle<int> a (0, 0, 530, 420), b (538, 0, 290, 420);
        panels = { { a, "LFO", look::gold }, { b, "LIENS PAR NOTE" } };
        screen = a.reduced (11, 0).withTop (33).withHeight (140);
        row (a.reduced (7, 0).withTop (186).withHeight (98), { "lfoRate", "lfoWave", "lfoPoly" }, look::gold);
        row (a.reduced (7, 0).withTop (300).withHeight (98), { "lfoDepth", "lfoMix", "lfoShape", "lfoDetune" }, look::gold);
        for (size_t i = 0; i < 2; ++i)
        {
            const auto n = juce::String (static_cast<int> (i) + 1);
            const int y = 50 + static_cast<int> (i) * 118;
            sources[i].addItemList ({ "Enveloppe", utf ("Force de frappe"), "LFO par note", "Molette", "Hasard par note" }, 1);
            targets[i].addItemList ({ "Filtre", "Forme A", "Forme B", utf ("Mélange A/B"), utf ("Désaccord"), "Impulsion" }, 1);
            place (sources[i], { 549, y + 18, 170, 26 });
            place (targets[i], { 549, y + 58, 170, 26 });
            sourceLinks[i] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (e.processor.parameters, "voiceSource" + n, sources[i]);
            targetLinks[i] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (e.processor.parameters, "voiceTarget" + n, targets[i]);
            knob (i == 0 ? "routeDepth1" : "routeDepth2", { 727, y - 4, 96, 98 });
        }
        row (b.reduced (7, 0).withTop (300).withHeight (98), { "velocityShape", "wheelCutoff" });
    }

    void refresh() override { repaint (screen); }

private:
    void paintScreens (juce::Graphics& g) override
    {
        const auto& p = editor.playedPatch;
        look::drawScreen (g, screen, formatValue (field ("lfoRate"), p.lfoRate));
        const auto box = screen.toFloat().reduced (6.0f, 16.0f);
        const float turns = juce::jlimit (0.6f, 14.0f, 1.2f + p.lfoRate * 1.1f);
        const int copies = p.lfoPoly > 0.05f ? 3 : 1;
        for (int c = copies - 1; c >= 0; --c)
        {
            juce::Path path;
            for (float x = 0.0f; x <= box.getWidth(); x += 1.5f)
            {
                float phase = x / box.getWidth() * turns + 0.31f * p.lfoPoly * static_cast<float> (c);
                phase -= std::floor (phase);
                const float triangle = 1.0f - 4.0f * std::abs (phase - 0.5f);
                const float value = anks::lerp (triangle, -std::cos (phase * juce::MathConstants<float>::twoPi), p.lfoWave);
                const float y = box.getCentreY() - 0.5f * value * box.getHeight();
                if (x == 0.0f) path.startNewSubPath (box.getX(), y); else path.lineTo (box.getX() + x, y);
            }
            g.setColour (look::amber.withAlpha (c == 0 ? 1.0f : 0.3f));
            g.strokePath (path, juce::PathStrokeType (c == 0 ? 2.4f : 1.5f));
        }
        for (int i = 0; i < 2; ++i)
        {
            const int y = 50 + i * 118;
            look::write (g, "LIEN " + juce::String (i + 1) + utf (" : ce qui commande"), { 549, y, 180, 14 }, 11.0f, look::dim);
            look::write (g, "agit sur", { 549, y + 44, 180, 14 }, 11.0f, look::dim);
        }
    }

    juce::Rectangle<int> screen;
    std::array<juce::ComboBox, 2> sources, targets;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, 2> sourceLinks, targetLinks;
};

//==============================================================================
class SwarmEditor::OscillatorsPage final : public Page
{
public:
    explicit OscillatorsPage (SwarmEditor& e) : Page (e)
    {
        const juce::Rectangle<int> a (0, 0, 261, 420), middle (269, 0, 290, 420), b (567, 0, 261, 420);
        panels = { { a, utf ("ESSAIM A / DÉTAIL") }, { middle, "OSCILLATEUR", look::gold, utf ("un par un") }, { b, utf ("ESSAIM B / DÉTAIL"), look::amber } };
        screens = { a.reduced (11, 0).withTop (33).withHeight (156), b.reduced (11, 0).withTop (33).withHeight (156) };
        row (a.reduced (7, 0).withTop (203).withHeight (98).withSizeKeepingCentre (170, 98), { "centerA", "pulseA" });
        row (a.reduced (7, 0).withTop (310).withHeight (98), { "spreadA", "panMotionA", "ampMotionA" });
        row (b.reduced (7, 0).withTop (203).withHeight (98).withSizeKeepingCentre (170, 98), { "centerB", "pulseB" }, look::amber);
        row (b.reduced (7, 0).withTop (310).withHeight (98), { "spreadB", "panMotionB", "ampMotionB" }, look::amber);

        const auto inner = middle.reduced (11, 0);
        choice (std::make_unique<Choice> (e, "osc-bank", std::initializer_list<Choice::Option> { { "ESSAIM A", 0.0f, "Règle les oscillateurs de l'essaim A." },
                    { "ESSAIM B", 1.0f, "Règle les oscillateurs de l'essaim B." } }, [this] { return static_cast<int> (bank); },
                    [this] (float value) { bank = static_cast<size_t> (value); read(); }), inner.withTop (40).withHeight (28));
        choice (std::make_unique<Choice> (e, "osc-slot", std::initializer_list<Choice::Option> { { "1", 0.0f, "" }, { "2", 1.0f, "" }, { "3", 2.0f, "" }, { "4", 3.0f, "Oscillateur central" },
                    { "5", 4.0f, "" }, { "6", 5.0f, "" }, { "7", 6.0f, "" } }, [this] { return static_cast<int> (slot); },
                    [this] (float value) { slot = static_cast<size_t> (value); read(); }), inner.withTop (80).withHeight (28));
        constexpr const char* ids[] { "osc-pitch", "osc-pan", "osc-gain" };
        constexpr const char* units[] { " st", " %", " %" };
        for (size_t i = 0; i < 3; ++i)
        {
            auto& control = values[i];
            control.setComponentID (ids[i]);
            control.setSliderStyle (juce::Slider::LinearHorizontal);
            control.setTextBoxStyle (juce::Slider::TextBoxRight, false, 66, 22);
            control.setRange (i == 0 ? -24.0 : (i == 1 ? -100.0 : 0.0), i == 0 ? 24.0 : (i == 1 ? 100.0 : 200.0), 0.1);
            control.setTextValueSuffix (units[i]);
            control.setNumDecimalPlacesToDisplay (1);
            control.setDoubleClickReturnValue (true, i == 2 ? 100.0 : 0.0);
            control.setColour (juce::Slider::rotarySliderFillColourId, look::gold);
            control.onValueChange = [this]
            {
                editor.processor.setOscillator (bank, slot, { static_cast<float> (values[0].getValue()), static_cast<float> (values[1].getValue() / 100.0),
                                                              static_cast<float> (values[2].getValue() / 100.0) });
                editor.timerCallback();
            };
            place (control, inner.withTop (152 + static_cast<int> (i) * 62).withHeight (26));
        }
        reset.setButtonText (utf ("REMETTRE À ZÉRO"));
        reset.onClick = [this] { editor.processor.setOscillator (bank, slot, {}); read(); editor.timerCallback(); };
        place (reset, inner.withTop (352).withHeight (28));
        read();
    }

    void refresh() override
    {
        read();
        for (const auto& screen : screens)
            repaint (screen);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        for (size_t b = 0; b < 2; ++b)
            if (screens[b].contains (event.getPosition()))
            {
                bank = b;
                float best = 1.0e9f;
                for (size_t i = 0; i < anks::oscillatorsPerSwarm; ++i)
                    if (const float d = spot (b, i).getDistanceFrom (event.position); d < best) { best = d; slot = i; }
                read();
                editor.timerCallback();
            }
    }

private:
    void read()
    {
        const auto edit = editor.processor.getOscillatorLayout()[bank][slot];
        const std::array<float, 3> now { edit.semitones, edit.pan * 100.0f, edit.gain * 100.0f };
        for (size_t i = 0; i < now.size(); ++i)
            if (! values[i].isMouseButtonDown())
                values[i].setValue (now[i], juce::dontSendNotification);
    }

    juce::Point<float> spot (size_t b, size_t i) const
    {
        const auto& p = editor.playedPatch;
        const auto box = screens[b].toFloat().reduced (16.0f, 16.0f);
        const float place = static_cast<float> (static_cast<int> (i) - 3) / 3.0f, spread = b == 0 ? p.spreadA : p.spreadB;
        const auto& edit = editor.shownOscillators[b][i];
        const float cents = (b == 0 ? p.detuneA : p.detuneB) * (place + spread * place * (1.0f - std::abs (place)));
        const float x = juce::jlimit (-1.0f, 1.0f, cents / 75.0f + edit.semitones / 30.0f);
        const float pan = juce::jlimit (-1.0f, 1.0f, (b == 1 ? -1.0f : 1.0f) * place * (b == 0 ? p.widthA : p.widthB) * 0.9f + edit.pan);
        return { box.getCentreX() + x * box.getWidth() * 0.5f, box.getCentreY() - pan * box.getHeight() * 0.42f };
    }

    void paintScreens (juce::Graphics& g) override
    {
        const auto& p = editor.playedPatch;
        for (size_t b = 0; b < 2; ++b)
        {
            const auto colour = b == 0 ? look::red : look::amber;
            look::drawScreen (g, screens[b], utf ("clique un point"));
            const float centre = anks::swarmCenterGain (b == 0 ? p.centerA : p.centerB), density = b == 0 ? p.densityA : p.densityB;
            for (size_t i = 0; i < anks::oscillatorsPerSwarm; ++i)
            {
                const float pair = std::abs (static_cast<float> (static_cast<int> (i) - 3));
                const float weight = (i == 3 ? centre : (2.0f - centre) * anks::clamp01 ((density + 1.0f) * 0.5f - pair)) * editor.shownOscillators[b][i].gain;
                const auto at = spot (b, i);
                const float radius = 2.5f + 4.5f * std::sqrt (std::min (2.0f, weight));
                g.setColour (colour.withAlpha (0.25f + 0.75f * std::min (1.0f, weight)));
                g.fillEllipse (at.x - radius, at.y - radius, radius * 2.0f, radius * 2.0f);
                if (b == bank && i == slot)
                {
                    g.setColour (look::text);
                    g.drawEllipse (at.x - radius - 4.0f, at.y - radius - 4.0f, radius * 2.0f + 8.0f, radius * 2.0f + 8.0f, 1.5f);
                }
            }
        }
        int y = 134;
        for (const auto* label : { "HAUTEUR", "PLACE GAUCHE / DROITE", "NIVEAU" })
        {
            look::write (g, label, { 280, y, 260, 14 }, 11.0f, look::dim);
            y += 62;
        }
    }

    std::array<juce::Rectangle<int>, 2> screens;
    std::array<juce::Slider, 3> values;
    juce::TextButton reset;
    size_t bank = 0, slot = 3;
};

//==============================================================================
class SwarmEditor::MutatorPage final : public Page, public juce::FileDragAndDropTarget
{
public:
    explicit MutatorPage (SwarmEditor& e) : Page (e), mutator (e.processor.mutator)
    {
        const juce::Rectangle<int> a (0, 0, 226, 420), b (234, 0, 294, 420), c (536, 0, 292, 420);
        panels = { { a, "CE QUE JE GARDE" }, { b, "MUTATOR" }, { c, "CAPTER UN GESTE", look::red, "le geste, pas le son" } };
        constexpr const char* names[] { "Essaim A", "Essaim B", "Filtre", "Grave et saleté", "Métal", "Courbes et LFO", "Enveloppes", "Espace" };
        for (size_t i = 0; i < locks.size(); ++i)
        {
            auto& lock = locks[i];
            lock.setButtonText (utf (names[i]));
            lock.setComponentID ("lock-" + juce::String (static_cast<int> (i) + 1));
            lock.getProperties().set ("left", true);
            lock.setTooltip (utf ("Verrouillé, ce bloc ne bouge pas quand tu mutes."));
            lock.onClick = [this, i] { mutator.locked[i] = ! mutator.locked[i]; refresh(); repaint(); };
            place (lock, a.reduced (11, 0).withTop (34 + static_cast<int> (i) * 40).withHeight (33));
        }
        force.setComponentID ("mutator-force");
        force.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        force.setRotaryParameters (juce::degreesToRadians (216.0f), juce::degreesToRadians (504.0f), true);
        force.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        force.setRange (0.02, 1.0, 0.01);
        force.setValue (mutator.force, juce::dontSendNotification);
        force.setDoubleClickReturnValue (true, 0.35);
        force.setTooltip (utf ("Peu : petites variations autour du son. Beaucoup : sons inattendus."));
        force.onValueChange = [this] { mutator.force = static_cast<float> (force.getValue()); repaint(); };
        place (force, { 252, 44, 76, 76 });
        go.setButtonText ("MUTER");
        go.setComponentID ("mutator-go");
        go.getProperties().set ("strong", true);
        go.setTooltip (utf ("Change au hasard tout ce qui n'est pas verrouillé, à volume égal."));
        go.onClick = [this] { editor.mutate(); };
        place (go, { 349, 40, 168, 44 });
        keep.setButtonText ("GARDER");
        keep.setComponentID ("mutator-keep");
        keep.setTooltip (utf ("Les prochaines mutations partiront de ce son."));
        keep.onClick = [this] { mutator.keep(); refresh(); repaint(); };
        place (keep, { 349, 91, 81, 32 });
        discard.setButtonText ("JETER");
        discard.setComponentID ("mutator-discard");
        discard.setTooltip (utf ("Supprime cet essai et revient au dernier son gardé."));
        discard.onClick = [this] { mutator.discard(); editor.timerCallback(); editor.processor.auditionSound (40); repaint(); };
        place (discard, { 436, 91, 81, 32 });

        browse.setButtonText ("CHOISIR UN SON");
        browse.setComponentID ("gesture-browse");
        browse.setTooltip (utf ("WAV, AIFF, FLAC ou OGG, 32 secondes au plus. Tu peux aussi déposer le fichier ici."));
        browse.onClick = [this] { chooseFile(); };
        const auto inner = c.reduced (11, 0);
        place (browse, inner.withTop (158).withHeight (26));
        choice (std::make_unique<Choice> (e, "gesture-kind", std::initializer_list<Choice::Option> { { "VOLUME", 0.0f, "Suit la force du son : chocs, souffles, rebonds." },
                    { "BRILLANCE", 1.0f, "Suit la couleur du son, du sombre au brillant." } }, [this] { return bright ? 1 : 0; },
                    [this] (float value) { bright = value > 0.5f; repaint(); }), inner.withTop (190).withHeight (26));
        auto lanes = inner.withTop (356).withHeight (26).withTrimmedLeft (78);
        for (size_t i = 0; i < drop.size(); ++i)
        {
            drop[i].setButtonText ("PISTE " + juce::String (static_cast<int> (i) + 1));
            drop[i].setComponentID ("gesture-lane-" + juce::String (static_cast<int> (i) + 1));
            drop[i].setTooltip (utf ("Pose ce mouvement sur la piste et la met en lecture."));
            drop[i].onClick = [this, i]
            {
                if (reading.has_value())
                    editor.sequencer->applyGesture (i, bright ? reading->brightness : reading->volume, reading->seconds, reading->name);
            };
            place (drop[i], lanes.removeFromLeft (60));
            lanes.removeFromLeft (6);
        }
        refresh();
    }

    void refresh() override
    {
        for (size_t i = 0; i < locks.size(); ++i)
        {
            locks[i].setToggleState (mutator.locked[i], juce::dontSendNotification);
            if (locks[i].getProperties().set ("right", mutator.locked[i] ? utf ("VERROUILLÉ") : juce::String ("libre")))
                locks[i].repaint();
        }
        keep.setEnabled (! mutator.getTrials().empty());
        discard.setEnabled (mutator.getTrials().size() > 1 && ! mutator.getTrials()[mutator.getActive()].kept);
        for (auto& button : drop)
            button.setEnabled (reading.has_value());
        if (seenTrials != mutator.getTrials().size() || seenActive != mutator.getActive())
        {
            seenTrials = mutator.getTrials().size();
            seenActive = mutator.getActive();
            repaint();
        }
    }

    bool load (const juce::File& file)
    {
        reading = gesture::read (file);
        failed = ! reading.has_value();
        refresh();
        repaint();
        return reading.has_value();
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        for (size_t i = 0; i < mutator.getTrials().size(); ++i)
            if (tile (i).contains (event.getPosition()))
            {
                mutator.select (i);
                editor.timerCallback();
                editor.processor.auditionSound (40);
                repaint();
                return;
            }
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return files.size() == 1; }
    void filesDropped (const juce::StringArray& files, int, int) override { load (juce::File (files[0])); }

private:
    static juce::Rectangle<int> tile (size_t i)
    {
        return { 245 + static_cast<int> (i % 2) * 139, 158 + static_cast<int> (i / 2) * 63, 133, 57 };
    }

    void chooseFile()
    {
        chooser = std::make_unique<juce::FileChooser> (utf ("Choisir un son dont prendre le geste"), juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        juce::Component::SafePointer<MutatorPage> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& result)
        {
            if (safe != nullptr && ! result.getResults().isEmpty())
                safe->load (result.getResult());
        });
    }

    void paintScreens (juce::Graphics& g) override
    {
        look::write (g, utf ("Un bloc verrouillé ne bouge pas. Le reste change."), { 11, 358, 204, 34 }, 10.5f, look::dim);
        look::write (g, "FORCE", { 252, 32, 76, 14 }, 11.0f, look::dim, juce::Justification::centred);
        look::write (g, juce::String (juce::roundToInt (mutator.force * 100.0f)) + " %", { 252, 118, 76, 16 }, 12.0f, look::text, juce::Justification::centred);
        const auto& trials = mutator.getTrials();
        look::write (g, trials.empty() ? utf ("HISTORIQUE : clique MUTER pour commencer") : utf ("HISTORIQUE : clique un essai pour le réentendre"), { 245, 138, 272, 16 }, 10.5f, look::dim);
        for (size_t i = 0; i < Mutator::historySize; ++i)
        {
            const auto box = tile (i);
            const bool used = i < trials.size(), on = used && i == mutator.getActive();
            g.setColour (on ? look::active : look::raised.withMultipliedAlpha (used ? 1.0f : 0.5f));
            g.fillRect (box);
            g.setColour (on ? look::red : look::edge.withMultipliedAlpha (used ? 1.0f : 0.5f));
            g.drawRect (box, 1);
            if (! used)
                continue;
            const auto window = box.reduced (7, 6).withHeight (28);
            g.setColour (look::screen);
            g.fillRect (window);
            juce::Path wave;
            for (size_t s = 0; s < trials[i].wave.size(); ++s)
            {
                const juce::Point<float> p (static_cast<float> (window.getX()) + static_cast<float> (window.getWidth()) * static_cast<float> (s) / static_cast<float> (Mutator::waveSize - 1),
                                            static_cast<float> (window.getCentreY()) - 12.0f * trials[i].wave[s]);
                if (s == 0) wave.startNewSubPath (p); else wave.lineTo (p);
            }
            g.setColour (look::amber);
            g.strokePath (wave, juce::PathStrokeType (1.4f));
            look::write (g, (i == 0 && trials[i].number == 0 ? utf ("Départ") : "Essai " + juce::String (trials[i].number)) + (trials[i].kept && trials[i].number != 0 ? utf (" · gardé") : juce::String()),
                         box.reduced (7, 0).withTop (box.getBottom() - 20).withHeight (16), 11.0f, look::text);
        }
        const auto inner = juce::Rectangle<int> (547, 33, 270, 118);
        look::drawScreen (g, inner, reading.has_value() ? reading->name + "  " + juce::String (reading->seconds, 2) + " s"
                                                        : (failed ? utf ("ce fichier ne se lit pas") : utf ("dépose un son ici")));
        const juce::Rectangle<int> curveBox (547, 224, 270, 124);
        look::drawScreen (g, curveBox, reading.has_value() ? (bright ? utf ("du sombre au brillant") : utf ("la force du son")) : utf ("le mouvement apparaîtra ici"));
        if (reading.has_value())
        {
            g.setColour (juce::Colour (0xff9a7030));
            for (size_t i = 0; i < reading->peaks.size(); ++i)
            {
                const float x = 549.0f + 266.0f * static_cast<float> (i) / static_cast<float> (reading->peaks.size()), h = std::max (1.0f, reading->peaks[i] * 44.0f);
                g.fillRect (x, 86.0f - h, 1.1f, h * 2.0f);
            }
            const auto& curve = bright ? reading->brightness : reading->volume;
            juce::Path path;
            for (size_t i = 0; i < curve.size(); i += 8)
            {
                const juce::Point<float> p (548.0f + 268.0f * static_cast<float> (i) / static_cast<float> (curve.size() - 1), 340.0f - 106.0f * curve[i]);
                if (i == 0) path.startNewSubPath (p); else path.lineTo (p);
            }
            g.setColour (look::red);
            g.strokePath (path, juce::PathStrokeType (2.2f));
        }
        look::write (g, "POSER SUR", { 547, 356, 76, 26 }, 11.0f, look::dim);
        look::write (g, utf ("La piste garde ses destinations. Sinon : la coupure."), { 547, 388, 270, 16 }, 10.5f, look::dim);
    }

    Mutator& mutator;
    std::array<juce::TextButton, Mutator::blockCount> locks;
    juce::Slider force;
    juce::TextButton go, keep, discard, browse;
    std::array<juce::TextButton, 3> drop;
    std::optional<gesture::Reading> reading;
    std::unique_ptr<juce::FileChooser> chooser;
    bool bright = false, failed = false;
    size_t seenTrials = 0, seenActive = 0;
};

//==============================================================================
class SwarmEditor::LibraryPage final : public Page
{
public:
    explicit LibraryPage (SwarmEditor& e) : Page (e), grid (*this)
    {
        const juce::Rectangle<int> a (0, 0, 150, 420), b (158, 0, 670, 420);
        panels = { { a, "RAYONS" }, { b, "PRESETS", look::red, utf ("un clic charge et joue · flèches : son suivant") } };
        auto names = presets::families();
        names.insert (0, "TOUS");
        names.add ("MES SONS");
        for (int i = 0; i < names.size(); ++i)
        {
            auto* button = shelves.add (new juce::TextButton (capitals (names[i])));
            button->getProperties().set ("left", true);
            button->setComponentID ("shelf-" + juce::String (i));
            button->onClick = [this, i] { shelf = i; rebuild(); };
            place (*button, a.reduced (11, 0).withTop (34 + i * 37).withHeight (31));
        }
        search.setComponentID ("preset-search");
        search.setFont (look::font (12.0f));
        search.setTextToShowWhenEmpty (utf ("chercher un nom ou une famille"), look::dim);
        search.setIndents (9, 7);
        search.onTextChange = [this] { rebuild(); };
        search.onEscapeKey = [this] { search.clear(); rebuild(); grid.grabKeyboardFocus(); };
        search.onReturnKey = [this] { grid.grabKeyboardFocus(); };
        place (search, { 169, 34, 316, 30 });
        constexpr const char* labels[] { "SOMBRE", "SALE", "LENT", "FAVORIS" };
        int x = 493;
        for (size_t i = 0; i < filters.size(); ++i)
        {
            filters[i].setButtonText (labels[i]);
            filters[i].setComponentID ("preset-filter-" + juce::String (static_cast<int> (i) + 1));
            filters[i].setClickingTogglesState (true);
            filters[i].onClick = [this] { rebuild(); };
            const int width = i == 1 ? 58 : (i == 2 ? 62 : 86);
            place (filters[i], { x, 34, width, 30 });
            x += width + 6;
        }
        view.setViewedComponent (&grid, false);
        view.setScrollBarsShown (true, false);
        view.setScrollBarThickness (9);
        place (view, { 169, 74, 654, 336 });
        favourites = presets::loadFavourites();
        rebuild();
    }

    void opened() override
    {
        editor.refreshPresetMenu();
        rebuild();
        grid.grabKeyboardFocus();
    }

    void refresh() override
    {
        if (current() != shownCurrent)
        {
            shownCurrent = current();
            grid.repaint();
        }
    }

    int countShown() const { return static_cast<int> (cells.size()); }

    void step (int amount)
    {
        if (cells.empty())
            return;
        int at = 0;
        for (size_t i = 0; i < cells.size(); ++i)
            if (cells[i].key == current())
                at = static_cast<int> (i) + amount;
        at = (at + static_cast<int> (cells.size())) % static_cast<int> (cells.size());
        choose (static_cast<size_t> (at));
    }

private:
    struct Cell { juce::String name, key; int factory = -1; juce::File file; juce::Rectangle<int> box; };
    struct Heading { juce::String name; juce::Rectangle<int> box; };

    class Grid final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Grid (LibraryPage& p) : page (p)
        {
            setWantsKeyboardFocus (true);
            setComponentID ("preset-grid");
            setTooltip (utf ("Un clic charge le son et joue une note. L'étoile le range dans les favoris. ANNULER revient au son d'avant."));
        }
        void paint (juce::Graphics& g) override
        {
            for (const auto& heading : page.headings)
                look::write (g, heading.name, heading.box, 11.0f, look::amber, juce::Justification::centredLeft, true);
            const auto now = page.current();
            for (const auto& cell : page.cells)
            {
                const bool on = cell.key == now;
                g.setColour (on ? look::active : look::raised);
                g.fillRect (cell.box);
                g.setColour (on || cell.box.contains (getMouseXYRelative()) ? look::red : look::edge);
                g.drawRect (cell.box, 1);
                look::write (g, cell.name, cell.box.reduced (11, 0).withTrimmedRight (16), 11.5f, look::text);
                const bool loved = page.favourites.contains (cell.key);
                juce::Path star;
                star.addStar (cell.box.toFloat().removeFromRight (24.0f).getCentre(), 5, 2.6f, 6.0f);
                g.setColour (loved ? look::gold : look::edge);
                if (loved) g.fillPath (star); else g.strokePath (star, juce::PathStrokeType (1.0f));
            }
            if (page.cells.empty())
                look::write (g, page.shelf == page.shelves.size() - 1 ? utf ("Aucun son enregistré pour l'instant. ENREGISTRER, en haut, les range ici.") : utf ("Rien ne correspond."),
                             { 0, 10, getWidth(), 24 }, 12.0f, look::dim);
        }
        void mouseMove (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent& event) override
        {
            grabKeyboardFocus();
            for (size_t i = 0; i < page.cells.size(); ++i)
                if (page.cells[i].box.contains (event.getPosition()))
                {
                    if (event.x > page.cells[i].box.getRight() - 24)
                        page.toggleFavourite (page.cells[i].key);
                    else
                        page.choose (i);
                    return;
                }
        }
        bool keyPressed (const juce::KeyPress& key) override
        {
            if (key == juce::KeyPress::downKey || key == juce::KeyPress::rightKey) { page.step (1); return true; }
            if (key == juce::KeyPress::upKey || key == juce::KeyPress::leftKey) { page.step (-1); return true; }
            return false;
        }
    private:
        LibraryPage& page;
    };

    juce::String current() const
    {
        return editor.processor.getFactoryIndex() >= 0 ? SwarmProcessor::factoryPresetNames()[editor.processor.getFactoryIndex()] : "*" + editor.processor.getSoundName();
    }

    void toggleFavourite (const juce::String& key)
    {
        if (favourites.contains (key)) favourites.removeString (key); else favourites.add (key);
        presets::saveFavourites (favourites);
        if (filters[3].getToggleState()) rebuild(); else grid.repaint();
    }

    void choose (size_t index)
    {
        const auto cell = cells[index];
        int note = 45;
        if (cell.factory >= 0)
        {
            editor.processor.loadFactoryPreset (cell.factory);
            note = presets::auditionNote (cell.factory);
        }
        else if (! editor.processor.loadSound (cell.file))
            return;
        editor.processor.auditionSound (note);
        editor.timerCallback();
        view.setViewPosition (0, juce::jlimit (0, std::max (0, grid.getHeight() - view.getHeight()), cell.box.getCentreY() - view.getHeight() / 2));
        grid.repaint();
    }

    void rebuild()
    {
        for (int i = 0; i < shelves.size(); ++i)
            shelves[i]->setToggleState (i == shelf, juce::dontSendNotification);
        const auto wanted = search.getText().trim();
        const auto simple = [] (juce::String text)
        {
            return text.toLowerCase().replaceCharacters (juce::String::fromUTF8 ("éèêàâôîûùç"), "eeeaaoiuuc");
        };
        int traits = 0;
        for (size_t i = 0; i < 3; ++i)
            if (filters[i].getToggleState())
                traits |= 1 << i;
        const bool onlyFavourites = filters[3].getToggleState();
        const auto families = presets::families();
        std::vector<std::pair<juce::String, std::vector<Cell>>> groups;
        for (int f = 0; f <= families.size(); ++f)
        {
            if (shelf != 0 && shelf != f + 1)
                continue;
            const bool mine = f == families.size();
            const auto family = mine ? juce::String ("Mes sons") : families[f];
            std::vector<Cell> found;
            const auto consider = [&] (Cell cell, int has)
            {
                if ((traits & has) != traits || (onlyFavourites && ! favourites.contains (cell.key)))
                    return;
                if (wanted.isNotEmpty() && ! simple (cell.name + " " + family).contains (simple (wanted)))
                    return;
                found.push_back (std::move (cell));
            };
            if (mine)
            {
                for (const auto& file : editor.userSounds)
                    consider ({ file.getFileNameWithoutExtension(), "*" + file.getFileNameWithoutExtension(), -1, file, {} }, 0);
            }
            else
            {
                const auto& entries = presets::catalogue();
                for (size_t i = 0; i < entries.size(); ++i)
                    if (utf (entries[i].family) == family)
                        consider ({ utf (entries[i].name), utf (entries[i].name), static_cast<int> (i), {}, {} }, entries[i].traits);
            }
            if (! found.empty())
                groups.emplace_back (capitals (family), std::move (found));
        }

        cells.clear();
        headings.clear();
        constexpr int width = 206, gap = 10, height = 28, stride = 33;
        int y = 0;
        if (groups.size() == 1)
        {
            headings.push_back ({ groups[0].first, { 0, 0, width, 18 } });
            for (size_t i = 0; i < groups[0].second.size(); ++i)
            {
                auto cell = groups[0].second[i];
                cell.box = { static_cast<int> (i % 3) * (width + gap), 22 + static_cast<int> (i / 3) * stride, width, height };
                cells.push_back (cell);
                y = std::max (y, cell.box.getBottom());
            }
        }
        else
            for (size_t first = 0; first < groups.size(); first += 3)
            {
                int bottom = y;
                for (size_t c = first; c < std::min (groups.size(), first + 3); ++c)
                {
                    const int x = static_cast<int> (c - first) * (width + gap);
                    headings.push_back ({ groups[c].first, { x, y, width, 18 } });
                    for (size_t i = 0; i < groups[c].second.size(); ++i)
                    {
                        auto cell = groups[c].second[i];
                        cell.box = { x, y + 22 + static_cast<int> (i) * stride, width, height };
                        bottom = std::max (bottom, cell.box.getBottom());
                        cells.push_back (cell);
                    }
                }
                y = bottom + 14;
            }
        grid.setSize (640, std::max (view.getHeight(), y));
        grid.repaint();
    }

    juce::OwnedArray<juce::TextButton> shelves;
    std::array<juce::TextButton, 4> filters;
    juce::TextEditor search;
    std::vector<Cell> cells;
    std::vector<Heading> headings;
    juce::StringArray favourites;
    juce::String shownCurrent;
    int shelf = 0;
    Grid grid;
    juce::Viewport view;
};

//==============================================================================
class SwarmEditor::CurvesPage final : public Page
{
public:
    CurvesPage (SwarmEditor& e, SequencerEditor& s) : Page (e)
    {
        panels = { { { 0, 0, 828, 420 }, utf ("COURBES / DÉTAIL"), look::red, utf ("dessine dans l'écran, ou SEGMENTS pour poser des points") } };
        place (s, { 0, 0, 828, 420 });
    }
};

//==============================================================================
// The three lanes stay in sight on every page.
class SwarmEditor::Strip final : public juce::Component
{
public:
    Strip (SwarmEditor& e, SequencerEditor& s) : editor (e), sequencer (s)
    {
        constexpr const char* scopes[] { "COMMUN", "COIN A", "COIN B", "COIN C", "COIN D" };
        int x = 175;
        const auto put = [this, &x] (juce::TextButton& button, const juce::String& label, int width, const char* help)
        {
            button.setButtonText (label);
            button.setTooltip (utf (help));
            button.setBounds (x, 9, width, 26);
            addAndMakeVisible (button);
            x += width + 6;
        };
        for (size_t i = 0; i < scope.size(); ++i)
        {
            put (scope[i], scopes[i], i == 0 ? 72 : 60, i == 0 ? "Les courbes jouées partout." : "Une courbe propre à ce coin du pad. Elle remplace la courbe commune quand le pad s'en approche.");
            scope[i].onClick = [this, i] { sequencer.selectScope (i); editor.timerCallback(); };
        }
        x += 12;
        put (play, "MARCHE", 72, "Démarre ou arrête la piste choisie.");
        play.onClick = [this] { sequencer.togglePlay(); editor.timerCallback(); };
        put (detail, utf ("DÉTAIL"), 66, "Ouvre tous les réglages de la piste : destinations, durée, segments, points.");
        detail.setComponentID ("show-sequencer");
        detail.onClick = [this] { editor.showView (editor.view == View::curves ? View::swarms : View::curves); };
        put (copy, "COPIER", 64, "Copie la courbe de la piste choisie.");
        copy.onClick = [this] { sequencer.copyLane(); };
        put (paste, "COLLER", 64, "Colle la courbe sur la piste choisie, en gardant ses destinations.");
        paste.onClick = [this] { sequencer.pasteLane(); };
        if (editor.processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        {
            x += 12;
            put (piano, "PIANO", 60, "Affiche un clavier à la place des courbes.");
            piano.setClickingTogglesState (true);
            piano.setComponentID ("show-piano");
            piano.onClick = [this] { keys->setVisible (piano.getToggleState()); repaint(); arrange(); };
            put (chord, "ACCORD TEST", 92, "Tient un accord pour écouter pendant que tu règles.");
            chord.setComponentID ("audition-chord");
            chord.setClickingTogglesState (true);
            chord.onClick = [this]
            {
                editor.processor.setAuditionChord (chord.getToggleState());
            };
            keys = std::make_unique<juce::MidiKeyboardComponent> (editor.processor.auditionKeyboard, juce::MidiKeyboardComponent::horizontalKeyboard);
            keys->setComponentID ("keyboard");
            keys->setAvailableRange (48, 83);
            keys->setLowestVisibleKey (48);
            keys->setKeyWidth (1242.0f / 21.0f);
            keys->setBounds (11, 44, 1242, 152);
            keys->setColour (juce::MidiKeyboardComponent::whiteNoteColourId, look::text);
            keys->setColour (juce::MidiKeyboardComponent::blackNoteColourId, look::back);
            keys->setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, look::red.withAlpha (0.7f));
            keys->setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, look::red.withAlpha (0.25f));
            addChildComponent (*keys);
        }
        take.setButtonText ("CAPTER UN GESTE");
        take.setTooltip (utf ("Prend le mouvement d'un son enregistré et le pose sur une piste."));
        take.setBounds (1127, 9, 126, 26);
        take.onClick = [this] { editor.showView (View::mutator); };
        addAndMakeVisible (take);
        for (size_t i = 0; i < rows.size(); ++i)
        {
            auto& item = rows[i];
            item.record.setButtonText ("REC");
            item.record.setTooltip (utf ("Clique puis tourne un potard : ton geste est rejoué en boucle."));
            item.record.onClick = [this, i] { sequencer.selectLane (i); sequencer.toggleRecord(); editor.timerCallback(); };
            item.link.setButtonText ("LIER");
            item.link.setTooltip (utf ("Clique puis tourne le potard que cette piste doit animer."));
            item.link.onClick = [this, i] { sequencer.selectLane (i); sequencer.toggleLearn(); editor.timerCallback(); };
            item.record.setBounds (1154, 47 + static_cast<int> (i) * 52, 46, 26);
            item.link.setBounds (1206, 47 + static_cast<int> (i) * 52, 47, 26);
            addAndMakeVisible (item.record);
            addAndMakeVisible (item.link);
        }
    }

    void refresh()
    {
        const auto chosenScope = sequencer.getSelectedScope(), chosenLane = sequencer.getSelectedLane();
        for (size_t i = 0; i < scope.size(); ++i)
            scope[i].setToggleState (i == chosenScope, juce::dontSendNotification);
        play.setToggleState (sequencer.isPlaying(), juce::dontSendNotification);
        play.setButtonText (sequencer.isPlaying() ? "STOP" : "MARCHE");
        detail.setToggleState (editor.view == View::curves, juce::dontSendNotification);
        paste.setEnabled (sequencer.canPaste());
        for (size_t i = 0; i < rows.size(); ++i)
        {
            auto& item = rows[i];
            item.record.setToggleState (i == chosenLane && sequencer.isRecording(), juce::dontSendNotification);
            item.link.setToggleState (i == chosenLane && sequencer.isLearning(), juce::dontSendNotification);
            const auto message = i == chosenLane && (sequencer.isRecording() || sequencer.isLearning()) ? sequencer.getMessage() : juce::String();
            const auto revision = editor.processor.motion.getRevision (i, chosenScope);
            const bool chosen = i == chosenLane;
            if (revision != item.revision || chosenScope != item.scope || chosen != item.chosen || message != item.message)
            {
                unsigned ignored = 0;
                item.lane = editor.processor.motion.getLane (i, ignored, chosenScope);
                item.revision = revision;
                item.scope = chosenScope;
                item.chosen = chosen;
                item.message = message;
                item.source = editor.processor.motion.getSourceName (i, chosenScope);
                repaint (0, 40, getWidth(), getHeight() - 40);
            }
            const float phase = editor.processor.motion.getPhase (i, chosenScope);
            if (item.lane.playing && std::abs (phase - item.phase) > 0.0008f)
            {
                const auto box = curveBox (i);
                const auto column = [&box] (float p) { return box.getX() + juce::roundToInt (p * static_cast<float> (box.getWidth())); };
                repaint (column (item.phase) - 2, box.getY(), 5, box.getHeight());
                item.phase = phase;
                repaint (column (item.phase) - 2, box.getY(), 5, box.getHeight());
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        look::drawPanel (g, getLocalBounds().reduced (1), "COURBES", look::red);
        if (keys != nullptr && keys->isVisible())
            return;
        constexpr std::array<juce::uint32, 3> colours { 0xffe33d49, 0xffffb347, 0xffd7b75d };
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto& item = rows[i];
            const juce::Colour colour (colours[i]);
            const auto head = headBox (i);
            g.setColour (item.chosen ? look::active : look::raised);
            g.fillRect (head);
            g.setColour (item.chosen ? look::red : look::edge);
            g.drawRect (head, 1);
            look::write (g, "PISTE " + juce::String (static_cast<int> (i) + 1), head.reduced (10, 0).withTrimmedTop (6).withHeight (16), 11.0f, look::text);
            juce::StringArray targets;
            for (const auto& route : item.lane.routes)
                if (route.field >= 0)
                    targets.add (sequencer.getFieldName (static_cast<size_t> (route.field)));
            look::write (g, item.message.isNotEmpty() ? item.message : (targets.isEmpty() ? juce::String ("sans destination") : targets.joinIntoString (" + ")),
                         head.reduced (10, 0).withTrimmedTop (23).withHeight (16), 10.0f, item.message.isNotEmpty() ? look::amberLight : (item.chosen ? juce::Colour (0xffd9c6c8) : look::dim));

            const auto box = curveBox (i);
            g.setColour (look::screen);
            g.fillRect (box);
            const float strength = item.lane.playing ? 1.0f : 0.42f;
            juce::Path curve;
            for (int x = 0; x <= box.getWidth(); x += 2)
            {
                const float level = MotionSequencer::evaluate (item.lane.curve, static_cast<double> (x) / box.getWidth());
                const juce::Point<float> p (static_cast<float> (box.getX() + x), static_cast<float> (box.getBottom()) - 4.0f - level * static_cast<float> (box.getHeight() - 8));
                if (x == 0) curve.startNewSubPath (p); else curve.lineTo (p);
            }
            auto area = curve;
            area.lineTo (box.toFloat().getBottomRight());
            area.lineTo (box.toFloat().getBottomLeft());
            area.closeSubPath();
            g.setColour (colour.withAlpha (0.17f * strength));
            g.fillPath (area);
            g.setColour (colour.withMultipliedAlpha (strength));
            g.strokePath (curve, juce::PathStrokeType (2.0f));
            if (item.lane.playing)
            {
                g.setColour (look::text.withAlpha (0.85f));
                g.fillRect (static_cast<float> (box.getX()) + item.phase * static_cast<float> (box.getWidth()) - 0.5f, static_cast<float> (box.getY()), 1.4f, static_cast<float> (box.getHeight()));
            }
            g.setColour (look::screenEdge);
            g.drawRect (box, 1);
            constexpr const char* beats[] { "", "1/4 temps", "1/2 temps", "1 temps", "2 temps", "3 temps", "4 temps", "8 temps", "16 temps" };
            const auto time = item.lane.beatDivision > 0 ? juce::String (beats[static_cast<size_t> (item.lane.beatDivision)]) : juce::String (item.lane.seconds, 2) + " s";
            const juce::Rectangle<int> note (1062, box.getY() + 6, 86, 16);
            look::write (g, item.source.isNotEmpty() ? item.source : (item.lane.recorded ? "geste" : (item.lane.playing ? "en lecture" : utf ("arrêtée"))), note, 10.5f, look::dim);
            look::write (g, time, note.translated (0, 17), 10.5f, look::text);
        }
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        dragging = -1;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            if (headBox (i).contains (event.getPosition()))
            {
                sequencer.selectLane (i);
                if (event.getNumberOfClicks() > 1)
                    editor.showView (View::curves);
            }
            else if (curveBox (i).contains (event.getPosition()))
            {
                dragging = static_cast<int> (i);
                last = spot (event.position);
                sequencer.drawOn (i, last.first, last.second, last.first, last.second, true);
            }
        }
        editor.timerCallback();
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (dragging < 0)
            return;
        const auto next = spot (event.position);
        sequencer.drawOn (static_cast<size_t> (dragging), last.first, last.second, next.first, next.second, false);
        last = next;
        refresh();
    }

    void silence()
    {
        if (chord.getToggleState())
            editor.processor.setAuditionChord (false);
    }

private:
    struct Row
    {
        juce::TextButton record, link;
        MotionSequencer::Lane lane;
        juce::String source, message;
        unsigned revision = 0xffffffffu;
        size_t scope = 99;
        bool chosen = false;
        float phase = 0.0f;
    };

    static juce::Rectangle<int> headBox (size_t i) { return { 11, 44 + static_cast<int> (i) * 52, 156, 46 }; }
    static juce::Rectangle<int> curveBox (size_t i) { return { 176, 44 + static_cast<int> (i) * 52, 876, 46 }; }
    std::pair<size_t, float> spot (juce::Point<float> p) const
    {
        const auto box = curveBox (static_cast<size_t> (std::max (0, dragging))).toFloat();
        const float x = juce::jlimit (0.0f, 1.0f, (p.x - box.getX()) / box.getWidth());
        return { static_cast<size_t> (std::lround (x * static_cast<float> (MotionSequencer::intervals))),
                 juce::jlimit (0.0f, 1.0f, (box.getBottom() - 4.0f - p.y) / (box.getHeight() - 8.0f)) };
    }
    void arrange()
    {
        for (auto& item : rows)
        {
            item.record.setVisible (! keys->isVisible());
            item.link.setVisible (! keys->isVisible());
        }
    }

    SwarmEditor& editor;
    SequencerEditor& sequencer;
    std::array<juce::TextButton, 5> scope;
    juce::TextButton play, detail, copy, paste, piano, chord, take;
    std::array<Row, 3> rows;
    std::unique_ptr<juce::MidiKeyboardComponent> keys;
    int dragging = -1;
    std::pair<size_t, float> last;
};

//==============================================================================
// Fixed drawing of 1280 x 720, scaled as a whole: nothing can overflow at any size.
class SwarmEditor::Surface final : public juce::Component
{
public:
    explicit Surface (SwarmEditor& e) : editor (e)
    {
        setSize (designWidth, designHeight);
        const auto add = [this] (const char* id, juce::Rectangle<int> box, juce::Colour colour)
        {
            auto* item = knobs.add (new Knob (editor, id, colour, 62));
            item->setBounds (box);
            addAndMakeVisible (item);
        };
        add ("cutoff", { 1034, 88, 104, 94 }, look::red);
        add ("resonance", { 1154, 88, 104, 94 }, look::red);
        add ("drive", { 1034, 194, 104, 94 }, look::amber);
        add ("bassSplit", { 1154, 194, 104, 94 }, look::gold);
        add ("output", { 1028, 338, 92, 98 }, look::red);
    }

    static juce::Rectangle<int> meter() { return { 1130, 350, 128, 62 }; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (look::back);
        g.setColour (look::panel);
        g.fillRect (0, 0, designWidth, 53);
        g.setColour (look::line);
        g.fillRect (0, 53, designWidth, 1);
        look::drawLogo (g, { 12.0f, 5.0f, 46.0f, 42.0f });
        look::write (g, "SWARM", { 66, 8, 110, 22 }, 19.0f, look::text, juce::Justification::centredLeft, true);
        look::write (g, "ANKS LABS  /  v" + juce::String (JucePlugin_VersionString), { 66, 30, 112, 14 }, 9.5f, look::dim);
        if (editor.isStudio (editor.view))
        {
            paintHelp (g);
            return;
        }
        look::drawPanel (g, { 8, 58, 168, 420 }, "FAMILLES", look::red);
        const auto& p = editor.playedPatch;
        look::drawPanel (g, { 1020, 58, 252, 240 }, "FILTRE", look::red, p.filterCharacter < 0.25f ? "propre" : (p.filterCharacter < 0.75f ? utf ("crémeux") : juce::String ("agressif")));
        look::drawPanel (g, { 1020, 306, 252, 172 }, "SORTIE", look::red, utf ("volume compensé"));
        look::write (g, "VOIX MAX", { 1030, 448, 52, 22 }, 10.5f, look::dim);
        look::write (g, utf ("QUALITÉ"), { 1140, 448, 48, 22 }, 10.5f, look::dim);
        const auto box = meter();
        const float peak = editor.processor.getOutputPeak();
        look::write (g, "NIVEAU", box.withHeight (14), 11.0f, look::dim);
        look::write (g, peak < 0.0005f ? juce::String ("silence") : juce::String (juce::roundToInt (juce::Decibels::gainToDecibels (peak))) + " dB", box.withHeight (14), 11.0f, look::text, juce::Justification::centredRight);
        for (int i = 0; i < 20; ++i)
        {
            g.setColour (i < editor.meterSegments ? (i > 17 ? look::red : look::gold) : look::line);
            g.fillRect (box.getX() + i * 6, box.getY() + 16, 4, 12);
        }
        const int voices = editor.processor.getActiveVoiceCount(), budget = editor.processor.getVoiceBudget();
        look::write (g, "VOIX " + juce::String (voices) + " / " + juce::String (budget), box.withTrimmedTop (36).withHeight (13), 11.0f, look::dim);
        const int step = budget > 8 ? 7 : 14;
        for (int i = 0; i < budget; ++i)
        {
            g.setColour (i < voices ? look::red : look::line);
            g.fillRect (box.getX() + i * step, box.getY() + 51, step - 3, 11);
        }
        paintHelp (g);
    }

    void showSynth (bool shown)
    {
        for (auto* item : knobs)
            item->setVisible (shown);
    }

private:
    void paintHelp (juce::Graphics& g)
    {
        look::write (g, editor.helpText.isEmpty() ? utf (editor.view == View::song ? "Glisse un pattern sur la ligne du temps. Tire le bord d'un bloc pour l'allonger. Clic droit sur un bloc : nom, longueur, couper en deux. Ctrl + molette : zoom."
                          : editor.view == View::mixer ? "Clique un nom pour choisir la piste. Glisse des WAV sur les pistes. Double-clic sur un réglage : valeur de départ."
                          : "Survole un réglage pour lire ce qu'il fait. Maj : réglage fin. Double-clic : valeur de départ. Clic droit : lier à une piste.") : editor.helpText,
                     { 20, 697, 1236, 16 }, 11.0f, editor.helpText.isEmpty() ? look::dim : look::text);
    }

    SwarmEditor& editor;
    juce::OwnedArray<Knob> knobs;
};

//==============================================================================
SwarmEditor::SwarmEditor (SwarmProcessor& p) : juce::AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&theme);
    std::array<juce::String, fieldCount> names;
    for (size_t i = 0; i < fieldCount; ++i)
    {
        jassert (juce::String (knobTexts[i].id) == SwarmProcessor::patchParameterIds[i]);
        names[i] = curveName (i);
    }
    editedPatch = playedPatch = processor.getEffectivePatch();
    sequencer = std::make_unique<SequencerEditor> (p, names);
    surface = std::make_unique<Surface> (*this);
    addAndMakeVisible (*surface);

    pages.push_back (std::make_unique<SwarmsPage> (*this));
    pages.push_back (std::make_unique<TonePage> (*this));
    pages.push_back (std::make_unique<PlayingPage> (*this));
    pages.push_back (std::make_unique<ModulationPage> (*this));
    pages.push_back (std::make_unique<OscillatorsPage> (*this));
    pages.push_back (std::make_unique<MutatorPage> (*this));
    userSounds = presets::userSounds();
    pages.push_back (std::make_unique<LibraryPage> (*this));
    pages.push_back (std::make_unique<CurvesPage> (*this, *sequencer));
    for (auto& page : pages)
    {
        page->setBounds (184, 58, 830, 422);
        surface->addChildComponent (*page);
    }
    for (size_t i = 0; i < fieldCount; ++i)
        processor.studio.fieldNames[i] = names[i];
    studioPages = { createSequencerPage (p), createMixerPage (p), createSongPage (p) };
    for (auto& page : studioPages)
    {
        page->go = [this] (StudioPage::Place place) { showPlace (place); };
        surface->addChildComponent (*page);
    }
    studioPages[0]->setBounds (0, 54, designWidth, designHeight - 54);
    studioPages[1]->setBounds (0, 54, designWidth, 640);
    studioPages[2]->setBounds (0, 54, designWidth, 640);
    onWave (*studioPages[1], [this] (int track) { showView (View::sequencer); openWave (*studioPages[0], track); });
    strip = std::make_unique<Strip> (*this, *sequencer);
    strip->setBounds (7, 485, 1266, 208);
    surface->addAndMakeVisible (*strip);

    struct Item { const char* label; View view; const char* id; };
    constexpr std::array<Item, 12> items {{ { "ESSAIMS", View::swarms, "show-morpher" }, { "FILTRE", View::tone, "show-filter" }, { "MÉTAL", View::tone, "show-metal" },
        { "ENV", View::playing, "show-envelopes" }, { "LFO", View::modulation, "show-modulation" }, { "LIENS", View::modulation, "show-links" },
        { "JEU", View::playing, "show-playing" }, { "ESPACE", View::playing, "show-delay" }, { "MUTATOR", View::mutator, "show-mutator" },
        { "GESTES", View::mutator, "show-gestures" }, { "PRESETS", View::library, "show-presets" }, { "OSCILLOS", View::oscillators, "show-oscillators" } }};
    for (size_t i = 0; i < items.size(); ++i)
    {
        auto tab = std::make_unique<Tab>();
        tab->view = items[i].view;
        tab->button.setButtonText (utf (items[i].label));
        tab->button.setComponentID (items[i].id);
        tab->button.getProperties().set ("tab", static_cast<juce::int64> ((i % 3 == 1 ? look::gold : look::red).getARGB()));
        tab->button.setBounds (19 + static_cast<int> (i % 2) * 75, 91 + static_cast<int> (i / 2) * 64, 70, 57);
        tab->button.onClick = [this, wanted = items[i].view] { showView (wanted); };
        surface->addAndMakeVisible (tab->button);
        tabs.push_back (std::move (tab));
    }

    const auto put = [this] (juce::Component& item, juce::Rectangle<int> box) { item.setBounds (box); surface->addAndMakeVisible (item); };
    put (previousPreset, { 182, 13, 24, 26 });
    put (presetMenu, { 210, 13, 140, 26 });
    put (nextPreset, { 354, 13, 24, 26 });
    put (savePreset, { 384, 13, 94, 26 });
    put (openPreset, { 482, 13, 60, 26 });
    put (mutateButton, { 546, 13, 54, 26 });
    put (undoButton, { 604, 13, 66, 26 });
    put (voiceBudget, { 1084, 448, 50, 22 });
    put (dspQuality, { 1190, 448, 72, 22 });

    // The four places of the instrument.
    struct PlaceItem { const char* label; const char* id; const char* help; int x, width; };
    constexpr std::array<PlaceItem, 4> placeItems {{ { "SYNTHÉ", "place-synth", "Le son de SWARM : essaims, pad, filtre, courbes.", 684, 62 },
        { "KINÉTAKT", "place-sequencer", "Le séquenceur : 15 pistes de sons, et la piste 16 joue SWARM.", 750, 74 },
        { "MIXAGE", "place-mixer", "La table de mix, le bounce de SWARM et les boucles.", 828, 62 },
        { "ARRANGER", "place-song", "Le morceau entier : des blocs, leurs variations et les longues courbes.", 894, 76 } }};
    for (size_t i = 0; i < places.size(); ++i)
    {
        places[i].setButtonText (utf (placeItems[i].label));
        places[i].setComponentID (placeItems[i].id);
        places[i].setTooltip (utf (placeItems[i].help));
        places[i].onClick = [this, i] { showView (i == 0 ? synthView : static_cast<View> (static_cast<size_t> (View::sequencer) + i - 1)); };
        put (places[i], { placeItems[i].x, 13, placeItems[i].width, 26 });
    }
    put (playButton, { 984, 13, 66, 26 });
    put (stopButton, { 1054, 13, 46, 26 });
    put (songButton, { 1104, 13, 72, 26 });
    put (tempo, { 1184, 13, 84, 26 });
    playButton.setComponentID ("transport-play");
    playButton.setTooltip (utf ("Lance le séquenceur : le pattern de Kinétakt, ou le morceau si MORCEAU est allumé."));
    playButton.onClick = [this] { processor.studio.play (! processor.studio.isPlaying()); };
    stopButton.setComponentID ("transport-stop");
    stopButton.setTooltip (utf ("Arrête et revient au départ."));
    stopButton.onClick = [this] { processor.studio.play (false); };
    songButton.setComponentID ("transport-song");
    songButton.setTooltip (utf ("Allumé : LECTURE joue l'arrangement. Éteint : elle joue en boucle le pattern ouvert dans Kinétakt."));
    songButton.onClick = [this]
    {
        auto& studio = processor.studio;
        if (! studio.isArranging() && studio.song().count == 0)
            showView (View::song); // nothing to play yet: go and place the first block
        else
            studio.setArranging (! studio.isArranging());
    };
    tempo.setComponentID ("strip-tempo");
    tempo.setSliderStyle (juce::Slider::LinearBar);
    tempo.setRange (30.0, 300.0, 0.1);
    tempo.setNumDecimalPlacesToDisplay (1);
    tempo.setTextValueSuffix (" BPM");
    tempo.setMouseDragSensitivity (500);
    tempo.setSliderSnapsToMousePosition (false);
    tempo.setTooltip (utf ("Tempo du morceau, des boucles et des courbes réglées en temps. Double-clic pour taper une valeur."));
    tempo.onValueChange = [this] { processor.motion.setTempo (static_cast<float> (tempo.getValue()), processor.motion.followsHost()); };

    presetMenu.setComponentID ("factory-preset");
    presetMenu.setTextWhenNothingSelected ("Presets");
    presetMenu.onChange = [this]
    {
        const int id = presetMenu.getSelectedId();
        if (id >= 1000)
            processor.loadSound (userSounds[id - 1000]);
        else if (id > 0)
            processor.loadFactoryPreset (id - 1);
        timerCallback();
    };
    const auto step = [this] (int amount)
    {
        const int count = presetMenu.getNumItems();
        if (count > 0)
            presetMenu.setSelectedItemIndex ((std::max (0, presetMenu.getSelectedItemIndex()) + amount + count) % count, juce::sendNotificationSync);
        processor.auditionSound (presets::auditionNote (processor.getFactoryIndex()));
    };
    previousPreset.onClick = [step] { step (-1); };
    nextPreset.onClick = [step] { step (1); };
    savePreset.setComponentID ("save-menu");
    openPreset.setComponentID ("open-menu");
    savePreset.onClick = [this] { saveMenu(); };
    openPreset.onClick = [this] { openMenu(); };
    mutateButton.onClick = [this] { mutate(); };
    mutateButton.setComponentID ("mutate");
    mutateButton.setTooltip (utf ("Change au hasard tout ce qui n'est pas verrouillé dans MUTATOR."));
    undoButton.setComponentID ("undo-sound");
    undoButton.setTooltip (utf ("Revient au son d'avant le dernier preset ou la dernière mutation."));
    undoButton.onClick = [this]
    {
        if (auto* page = studioPage(); page != nullptr && view == View::song)
            page->undo();
        else
            processor.undoSound();
        timerCallback();
    };
    savePreset.setTooltip (utf ("Enregistre le son seul, ou tout le projet : son, pas, boucles, mixage et morceau."));
    openPreset.setTooltip (utf ("Ouvre un son ou un projet."));
    voiceBudget.setComponentID ("voiceBudget");
    voiceBudget.setTooltip (utf ("Nombre maximal de voix. Baisse-le si l'ordinateur peine. L'unisson en utilise plusieurs par note."));
    voiceBudget.addItemList (SwarmProcessor::voiceBudgetChoices(), 1);
    dspQuality.setComponentID ("dspQuality");
    dspQuality.setTooltip (utf ("Précis : aigus et saturation plus propres. Éco : moins de calcul."));
    dspQuality.addItemList ({ utf ("Éco"), utf ("Précis") }, 1);
    voiceAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.parameters, "voiceBudget", voiceBudget);
    qualityAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.parameters, "oscQuality", dspQuality);
    refreshPresetMenu();

    surface->sendLookAndFeelChange(); // The pages were built before they had a parent.
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (static_cast<double> (designWidth) / designHeight);
    setResizeLimits (896, 504, 2560, 1440);
    // Small laptop screens and enlarged Windows displays: open at a size that fits.
    float fit = 1.0f;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        fit = juce::jlimit (0.7f, 1.0f, std::min (static_cast<float> (display->userArea.getWidth() - 24) / designWidth,
                                                 static_cast<float> (display->userArea.getHeight() - 64) / designHeight));
    setSize (juce::roundToInt (fit * designWidth), juce::roundToInt (fit * designHeight));
    showView (View::swarms);
    startTimerHz (30);
}

SwarmEditor::~SwarmEditor()
{
    stopTimer();
    strip->silence();
    setLookAndFeel (nullptr);
}

void SwarmEditor::paint (juce::Graphics& g) { g.fillAll (look::back); }

void SwarmEditor::resized()
{
    const float scale = std::min (static_cast<float> (getWidth()) / designWidth, static_cast<float> (getHeight()) / designHeight);
    surface->setTransform (juce::AffineTransform::scale (scale));
}

void SwarmEditor::showView (View wanted)
{
    if (auto* page = studioPage(); page != nullptr && wanted != view)
        page->closed();
    view = wanted;
    const bool synth = ! isStudio (wanted);
    if (synth)
        synthView = wanted == View::curves ? View::swarms : wanted;
    for (size_t i = 0; i < pages.size(); ++i)
        pages[i]->setVisible (static_cast<size_t> (wanted) == i);
    for (size_t i = 0; i < studioPages.size(); ++i)
        studioPages[i]->setVisible (static_cast<size_t> (wanted) == static_cast<size_t> (View::sequencer) + i);
    for (auto& tab : tabs)
    {
        tab->button.setVisible (synth);
        tab->button.setToggleState (tab->view == wanted, juce::dontSendNotification);
    }
    for (auto* item : std::initializer_list<juce::Component*> { &voiceBudget, &dspQuality, strip.get() })
        item->setVisible (synth);
    surface->showSynth (synth);
    for (size_t i = 0; i < places.size(); ++i)
        places[i].setToggleState (i == 0 ? synth : static_cast<size_t> (wanted) == static_cast<size_t> (View::sequencer) + i - 1, juce::dontSendNotification);
    if (auto* page = studioPage())
        page->opened();
    else
        pages[static_cast<size_t> (wanted)]->opened();
    helpText.clear();
    timerCallback();
    surface->repaint();
}

void SwarmEditor::showPlace (StudioPage::Place place)
{
    using Place = StudioPage::Place;
    showView (place == Place::synth ? synthView : place == Place::sequencer ? View::sequencer : place == Place::song ? View::song : View::mixer);
    if (place == Place::loops)
        openLoopList (*studioPages[1]);
}

void SwarmEditor::saveMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&theme);
    menu.addItem (1, "Enregistrer le projet entier...");
    menu.addItem (2, "Enregistrer le son seul...");
    juce::Component::SafePointer<SwarmEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (savePreset), [safe] (int choice)
    {
        if (safe != nullptr && choice > 0)
            choice == 1 ? safe->chooseProjectFile (true) : safe->choosePresetFile (true);
    });
}

void SwarmEditor::openMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&theme);
    menu.addItem (1, "Ouvrir un projet...");
    menu.addItem (2, "Ouvrir un son...");
    menu.addSeparator();
    menu.addItem (3, "Nouveau projet vide...");
    juce::Component::SafePointer<SwarmEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (openPreset), [safe] (int choice)
    {
        if (safe == nullptr || choice == 0)
            return;
        if (choice == 1)
            safe->chooseProjectFile (false);
        else if (choice == 2)
            safe->choosePresetFile (false);
        else
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "SWARM",
                utf ("Vider les pas, les pistes, le mixage et l'arrangement ? Le son de SWARM reste. Ce qui n'est pas enregistré sera perdu."),
                "Vider", "Annuler", nullptr, juce::ModalCallbackFunction::create ([safe] (int answer)
                {
                    if (safe != nullptr && answer == 1)
                        safe->processor.studio.clear();
                }));
    });
}

void SwarmEditor::chooseProjectFile (bool save)
{
    const auto folder = SwarmProcessor::projectFolder();
    folder.createDirectory();
    presetChooser = std::make_unique<juce::FileChooser> (save ? "Enregistrer le projet SWARM" : "Ouvrir un projet SWARM",
        save ? folder.getChildFile ("projet.swarmprojet") : folder, "*.swarmprojet");
    const auto mode = juce::FileBrowserComponent::canSelectFiles
                    | (save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode);
    juce::Component::SafePointer<SwarmEditor> safe (this);
    presetChooser->launchAsync (mode, [safe, save] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr || chooser.getResults().isEmpty())
            return;
        const bool done = save ? safe->processor.saveProject (chooser.getResult()) : safe->processor.loadProject (chooser.getResult());
        if (! done)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "SWARM", save ? "Enregistrement impossible." : "Ce fichier n'est pas un projet SWARM.");
        safe->shownSound.clear();
        safe->timerCallback();
    });
}

void SwarmEditor::setParameter (const char* id, float value)
{
    auto* parameter = processor.parameters.getParameter (id);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    parameter->endChangeGesture();
}

void SwarmEditor::setField (size_t index, float value)
{
    if (editingCorner)
        processor.setSceneParameter (editedScene, knobTexts[index].id, value);
    else if (isMorphing())
        processor.setMorphParameter (index, value);
    else
        setParameter (knobTexts[index].id, value);
    editedPatch.*anks::patchFields[index] = value;
}

void SwarmEditor::mutate()
{
    processor.rememberSound();
    processor.mutator.mutate (processor.mutator.force);
    if (processor.getActiveVoiceCount() == 0)
        processor.auditionSound (40);
    timerCallback();
    for (auto& page : pages)
        page->repaint();
}

void SwarmEditor::refreshPresetMenu()
{
    userSounds = presets::userSounds();
    presetMenu.clear (juce::dontSendNotification);
    const auto& entries = presets::catalogue();
    for (const auto& family : presets::families())
    {
        presetMenu.addSectionHeading (capitals (family));
        for (size_t i = 0; i < entries.size(); ++i)
            if (utf (entries[i].family) == family)
                presetMenu.addItem (utf (entries[i].name), static_cast<int> (i) + 1);
    }
    if (! userSounds.isEmpty())
        presetMenu.addSectionHeading ("MES SONS");
    for (int i = 0; i < userSounds.size(); ++i)
        presetMenu.addItem (userSounds[i].getFileNameWithoutExtension(), 1000 + i);
    shownSound.clear();
}

void SwarmEditor::choosePresetFile (bool save)
{
    const auto folder = presets::userFolder();
    folder.createDirectory();
    presetChooser = std::make_unique<juce::FileChooser> (save ? "Enregistrer le son SWARM" : "Ouvrir un son SWARM",
        save ? folder.getChildFile (juce::File::createLegalFileName (processor.getSoundName()) + ".swarm") : folder, "*.swarm");
    const auto mode = juce::FileBrowserComponent::canSelectFiles
                    | (save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode);
    juce::Component::SafePointer<SwarmEditor> safe (this);
    presetChooser->launchAsync (mode, [safe, save] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr || chooser.getResults().isEmpty())
            return;
        const bool done = save ? safe->processor.saveSound (chooser.getResult()) : safe->processor.loadSound (chooser.getResult());
        if (! done)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "SWARM", save ? "Enregistrement impossible." : "Fichier de preset invalide.");
        safe->refreshPresetMenu();
        safe->timerCallback();
    });
}

void SwarmEditor::timerCallback()
{
    const bool morphing = isMorphing();
    editingCorner = editingCorner && morphing;
    const auto base = processor.getEffectivePatch();
    playedPatch = base;
    const auto moving = processor.motion.readPlayback (playedPatch);
    editedPatch = editingCorner ? processor.getScene (editedScene) : base;
    shownOscillators = processor.getOscillatorLayout();
    for (auto* item : knobs)
        if (item->getParentComponent() != nullptr && item->getParentComponent()->isVisible())
        {
            const auto index = item->getField();
            item->refresh (morphing, static_cast<bool> (moving & MotionSequencer::fieldBit (index)), editedPatch.*anks::patchFields[index], playedPatch.*anks::patchFields[index]);
        }
    for (auto* item : choices)
        item->refresh();
    sequencer->refresh();
    strip->refresh();
    animation += 0.03f;
    if (auto* page = studioPage())
        page->refresh();
    else
        pages[static_cast<size_t> (view)]->refresh();
    undoButton.setEnabled (view == View::song ? studioPage()->canUndo() : processor.canUndoSound());
    const auto& studio = processor.studio;
    const bool follows = processor.motion.followsHost();
    playButton.setToggleState (studio.isPlaying(), juce::dontSendNotification);
    playButton.setEnabled (! follows || processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone);
    songButton.setToggleState (studio.isArranging(), juce::dontSendNotification);
    tempo.setEnabled (! follows);
    if (! tempo.isMouseButtonDown())
        tempo.setValue (follows ? studio.getTempo() : processor.motion.getTempo(), juce::dontSendNotification);

    if (const auto name = processor.getSoundName(); name != shownSound)
    {
        shownSound = name;
        int id = processor.getFactoryIndex() + 1;
        for (int i = 0; id == 0 && i < userSounds.size(); ++i)
            if (userSounds[i].getFileNameWithoutExtension() == name)
                id = 1000 + i;
        presetMenu.setSelectedId (id, juce::dontSendNotification);
        if (id == 0)
            presetMenu.setText (name, juce::dontSendNotification);
    }

    const float peak = processor.getOutputPeak();
    const int segments = peak < 0.001f ? 0 : juce::jlimit (0, 20, juce::roundToInt ((juce::Decibels::gainToDecibels (peak) + 48.0f) * 20.0f / 48.0f));
    if (segments != meterSegments || processor.getActiveVoiceCount() != shownVoices)
    {
        meterSegments = segments;
        shownVoices = processor.getActiveVoiceCount();
        surface->repaint (Surface::meter());
    }

    juce::String help;
    for (auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse(); under != nullptr; under = under->getParentComponent())
        if (auto* client = dynamic_cast<juce::TooltipClient*> (under); client != nullptr && isParentOf (under))
        {
            help = client->getTooltip();
            if (help.isNotEmpty())
                break;
        }
    if (help != helpText)
    {
        helpText = help;
        surface->repaint (0, 694, designWidth, 26);
    }
}
