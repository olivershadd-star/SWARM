#include "PluginEditor.h"
#include "SequencerEditor.h"

namespace
{
const auto background = juce::Colour (0xff17191d);
const auto ink = juce::Colour (0xfff8f5ff);
const auto subdued = juce::Colour (0xffb5b1c7);
const auto pink = juce::Colour (0xffff74b6);
const auto lime = juce::Colour (0xffc4f469);
const auto lilac = juce::Colour (0xffc4bbff);
const auto panel = juce::Colour (0xff202328);

void text (juce::Graphics& g, const juce::String& value, juce::Rectangle<int> box,
           float size, juce::Colour colour, bool bold = false)
{
    g.setColour (colour);
    g.setFont (juce::Font (juce::FontOptions (size).withStyle (bold ? "Bold" : "Regular")));
    g.drawFittedText (value, box, juce::Justification::centredLeft, 1);
}

void tile (juce::Graphics& g, juce::Rectangle<int> box, juce::Colour fill)
{
    g.setColour (fill);
    g.fillRoundedRectangle (box.toFloat(), 12.0f);
}

void spectrum (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour colour,
               float detune, float width, float density, float tune, float center, float spread, bool mirrored,
               const anks::OscillatorBank& edits)
{
    g.setColour (background.withAlpha (0.75f));
    g.fillRoundedRectangle (area.toFloat(), 8.0f);
    const auto data = area.reduced (14, 10).toFloat();
    float range = std::max (90.0f, std::abs (tune) * 2.0f + detune);
    for (const auto& edit : edits)
        range = std::max (range, std::abs (edit.semitones) * 100.0f + detune);
    const auto mid = data.getCentreX() + data.getWidth() * tune / 96.0f;
    const auto scale = data.getWidth() * 0.43f / range;
    const auto baseline = data.getCentreY();
    g.setColour (colour.withAlpha (0.22f));
    g.drawHorizontalLine (juce::roundToInt (baseline), data.getX(), data.getRight());
    const auto middleGain = anks::swarmCenterGain (center);
    const auto sideGain = 2.0f - middleGain;
    for (int i = -3; i <= 3; ++i)
    {
        const auto pos = static_cast<float> (i) / 3.0f;
        const auto& edit = edits[static_cast<size_t> (i + 3)];
        const auto cents = detune * (pos + spread * pos * (1.0f - std::abs (pos))) + 100.0f * edit.semitones;
        const auto x = std::clamp (mid + scale * cents, data.getX(), data.getRight());
        const auto pan = std::clamp ((mirrored ? -1.0f : 1.0f) * pos * width * 0.9f + edit.pan, -1.0f, 1.0f);
        const auto y = baseline - pan * data.getHeight() * 0.45f;
        const auto gain = i == 0 ? middleGain : sideGain * anks::clamp01 ((density + 1.0f) * 0.5f - static_cast<float> (std::abs (i)));
        const auto weight = std::min (1.0f, gain * edit.gain / std::max (middleGain, sideGain));
        const auto radius = 2.0f + 4.0f * std::sqrt (weight);
        g.setColour (colour.withAlpha (weight));
        g.fillEllipse (x - radius, y - radius, 2.0f * radius, 2.0f * radius);
    }
}

void waveform (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour colour, float shape, float pulse)
{
    if (area.isEmpty())
        return;
    tile (g, area, background.withAlpha (0.75f));
    const auto plot = area.reduced (12, 8).toFloat();
    const auto scale = 1.0f / (1.0f - shape + 2.0f * shape * std::max (pulse, 1.0f - pulse));
    const auto point = [&plot, scale] (float phase, float level)
    {
        return juce::Point<float> (plot.getX() + phase * plot.getWidth(),
                                   plot.getCentreY() - level * scale * plot.getHeight() * 0.48f);
    };
    juce::Path cycle;
    const auto edge = 1.0f - pulse;
    const auto slope = (1.0f - shape) * (2.0f * edge - 1.0f);
    cycle.startNewSubPath (point (0.0f, -(1.0f - shape) - 2.0f * pulse * shape));
    cycle.lineTo (point (edge, slope - 2.0f * pulse * shape));
    cycle.lineTo (point (edge, slope + 2.0f * edge * shape));
    cycle.lineTo (point (1.0f, 1.0f - shape + 2.0f * edge * shape));
    g.setColour (colour.withAlpha (0.22f));
    g.drawHorizontalLine (juce::roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());
    g.setColour (colour);
    g.strokePath (cycle, juce::PathStrokeType (1.8f));
}

void envelope (juce::Graphics& g, juce::Rectangle<int> area, const anks::Patch& patch)
{
    if (area.isEmpty())
        return;
    auto plot = area.reduced (4, 3).toFloat();
    constexpr float hold = 0.18f;
    const auto total = patch.attack + patch.decay + hold + patch.release;
    const auto point = [&plot, total] (float time, float level)
    {
        return juce::Point<float> { plot.getX() + time / total * plot.getWidth(),
                                    plot.getBottom() - level * plot.getHeight() };
    };
    juce::Path shape;
    shape.startNewSubPath (point (0.0f, 0.0f));
    shape.lineTo (point (patch.attack, 1.0f));
    const auto sustainAt = patch.attack + patch.decay;
    shape.lineTo (point (sustainAt, patch.sustain));
    shape.lineTo (point (sustainAt + hold, patch.sustain));
    shape.lineTo (point (total, 0.0f));
    g.setColour (lilac);
    g.strokePath (shape, juce::PathStrokeType (1.5f));
}

void setParameter (SwarmProcessor& processor, const char* id, float normalized)
{
    auto* parameter = processor.parameters.getParameter (id);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (normalized);
    parameter->endChangeGesture();
}
}

void SwarmEditor::Theme::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                          float position, float start, float end, juce::Slider& dial)
{
    const juce::Rectangle<float> bounds (static_cast<float> (x), static_cast<float> (y),
                                         static_cast<float> (width), static_cast<float> (height));
    const auto centre = bounds.getCentre();
    const float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f - 4.0f;
    if (radius < 4.0f)
        return;

    const auto accent = dial.findColour (juce::Slider::rotarySliderFillColourId);
    const float angle = start + position * (end - start);
    const juce::PathStrokeType stroke (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, start, end, true);
    g.setColour (background);
    g.strokePath (track, stroke);
    if (position > 0.0f)
    {
        juce::Path level;
        level.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, start, angle, true);
        g.setColour (accent);
        g.strokePath (level, stroke);
    }

    const auto face = bounds.withSizeKeepingCentre (radius * 1.5f, radius * 1.5f);
    g.setColour (background.brighter (0.16f));
    g.fillEllipse (face);
    g.setColour (ink.withAlpha (0.18f));
    g.drawEllipse (face, 1.0f);
    g.setColour (accent);
    g.drawLine ({centre.getPointOnCircumference (radius * 0.39f, angle),
                 centre.getPointOnCircumference (radius * 0.64f, angle)}, 2.7f);
    const auto& played = dial.getProperties()["playedPosition"];
    if (! played.isVoid())
    {
        const auto marker = centre.getPointOnCircumference (radius + 0.5f,
            start + static_cast<float> (played) * (end - start));
        g.setColour (ink);
        g.fillEllipse (marker.x - 2.5f, marker.y - 2.5f, 5.0f, 5.0f);
    }
}

class SwarmEditor::Control final : public juce::Component
{
public:
    Control (SwarmProcessor& processor, size_t field, const juce::String& name, juce::Colour colour)
        : key (SwarmProcessor::patchParameterIds[field])
    {
        label.setText (name, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setColour (juce::Label::textColourId, ink);
        addAndMakeVisible (label);

        const auto& parameter = *processor.parameters.getParameter (key);
        const auto defaultValue = parameter.convertFrom0to1 (parameter.getDefaultValue());
        const auto configure = [this, &name, colour, defaultValue, field] (juce::Slider& dial, const juce::String& componentId)
        {
            dial.setComponentID (componentId);
            dial.setTitle (name);
            dial.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            dial.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
            dial.setDoubleClickReturnValue (true, defaultValue);
            dial.setMouseDragSensitivity (240);
            dial.setVelocityModeParameters (0.32, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
            dial.setColour (juce::Slider::rotarySliderFillColourId, colour);
            dial.setColour (juce::Slider::rotarySliderOutlineColourId, background);
            dial.setColour (juce::Slider::thumbColourId, ink);
            dial.onDragStart = [this, &dial, field]
            {
                dragged = &dial;
                if (auto* editor = findParentComponentOfClass<SwarmEditor>())
                    if (editor->showingSequencer)
                        editor->sequencer->startKnobGesture (
                            field, static_cast<float> (dial.valueToProportionOfLength (dial.getValue())));
            };
            dial.onDragEnd = [this]
            {
                dragged = nullptr;
                if (auto* editor = findParentComponentOfClass<SwarmEditor>())
                    editor->processor.motion.touchKnob (-1);
            };
            addChildComponent (dial);
        };
        configure (slider, key);
        configure (sceneSlider, "scene-" + key);
        slider.setVisible (true);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, key, slider);

        // The sequencer uses the same range as the visual controls.
        const auto& displayRange = processor.getKnobRange (field);
        slider.setNormalisableRange (displayRange);
        sceneSlider.setNormalisableRange (displayRange);
        const auto record = [this, field] (juce::Slider& dial)
        {
            if (dragged != &dial)
                return;
            if (auto* editor = findParentComponentOfClass<SwarmEditor>())
            {
                const auto position = static_cast<float> (dial.valueToProportionOfLength (dial.getValue()));
                if (! editingCorner)
                    editor->processor.motion.touchKnob (static_cast<int> (field), position);
                if (editor->showingSequencer)
                    editor->sequencer->moveKnob (field, position);
            }
        };
        slider.onValueChange = [this, record] { record (slider); };
        sceneSlider.onValueChange = [this, &processor, field, record]
        {
            const auto value = static_cast<float> (sceneSlider.getValue());
            if (editingCorner)
                processor.setSceneParameter (currentScene, key, value);
            else
                processor.setMorphParameter (field, value);
            record (sceneSlider);
            if (auto* editor = findParentComponentOfClass<SwarmEditor>())
                editor->timerCallback();
        };
        addAndMakeVisible (readout);
        readout.setJustificationType (juce::Justification::centred);
        readout.setColour (juce::Label::textColourId, subdued);
        readout.setInterceptsMouseClicks (false, false);
    }

    void update (bool morphing, bool editing, int scene, float edited, float effective, bool animated)
    {
        slider.setVisible (! morphing);
        sceneSlider.setVisible (morphing);
        editingCorner = editing;
        currentScene = scene;
        if (morphing && dragged != &sceneSlider)
            sceneSlider.setValue (edited, juce::dontSendNotification);
        auto& dial = morphing ? sceneSlider : slider;
        if (editing || animated)
        {
            const auto marker = dial.valueToProportionOfLength (effective);
            if (dial.getProperties().set ("playedPosition", marker))
                dial.repaint();
            dial.setTooltip ((editing ? "Coin " : "Base ") + format (dial.getValue())
                             + "  /  Jeu " + format (effective));
        }
        else if (dial.getProperties().remove ("playedPosition"))
        {
            dial.setTooltip ({});
            dial.repaint();
        }
        readout.setText (format (animated && ! editing && dragged == nullptr ? effective : dial.getValue()),
                         juce::dontSendNotification);
    }

    juce::String format (double value) const
    {
        juce::String formatted;
        if (key.startsWith ("detune"))
            formatted = juce::String (value, 1) + " ct";
        else if (key.startsWith ("tune"))
            formatted = juce::String (value, 1) + " st";
        else if (key.startsWith ("density"))
            formatted = juce::String (value, 1) + " / 7";
        else if (key == "lfoRate" || key == "chorusRate")
            formatted = juce::String (value, 2) + " Hz";
        else if (key == "reverbDecay")
            formatted = juce::String (value, 2) + " s";
        else if (key == "delayTime")
            formatted = juce::String (value * 1000.0, 0) + " ms";
        else if (key == "cutoff")
            formatted = value < 1000.0 ? juce::String (value, 0) + " Hz"
                                       : juce::String (value / 1000.0, 2) + " kHz";
        else if (key == "attack" || key == "release" || key == "decay" || key == "filterDecay")
            formatted = juce::String (value * 1000.0, 0) + " ms";
        else if (key == "filterMode")
            formatted = value < 0.02 ? "LP" : (value > 0.98 ? "HP" : (std::abs (value - 0.5) < 0.02 ? "BP"
                        : juce::String (value * 100.0, 0) + " %"));
        else if (key == "lfoWave")
            formatted = value <= 0.0 ? "Triangle" : (value >= 1.0 ? "Sinus" : juce::String (value * 100.0, 0) + " %");
        else if (key == "lfoPoly")
            formatted = value <= 0.0 ? "Global" : (value >= 1.0 ? "Par voix" : juce::String (value * 100.0, 0) + " %");
        else
        {
            const bool bipolar = key == "lfoMix" || key == "lfoShape" || key == "lfoDetune"
                                 || key == "velocityShape" || key == "wheelCutoff";
            const juce::String sign = bipolar && value >= 0.005 ? "+" : "";
            formatted = sign + juce::String (value * 100.0, 0) + " %";
        }
        return formatted;
    }

    void resized() override
    {
        auto box = getLocalBounds();
        label.setBounds (box.removeFromTop (24));
        readout.setBounds (box.removeFromBottom (20));
        slider.setBounds (box.reduced (8, 0));
        sceneSlider.setBounds (slider.getBounds());
    }

private:
    juce::String key;
    juce::Label label, readout;
    juce::Slider slider, sceneSlider;
    juce::Slider* dragged = nullptr;
    int currentScene = 0;
    bool editingCorner = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class SwarmEditor::MorphPad final : public juce::Component
{
public:
    explicit MorphPad (SwarmProcessor& p) : processor (p)
    {
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
        setTitle ("Morph X/Y");
        setComponentID ("morph-pad");
    }

    void refresh()
    {
        const juce::Point<float> coords (x()->getValue(), y()->getValue());
        if (coords != displayedPosition)
        {
            displayedPosition = coords;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat();
        juce::ColourGradient gradient (pink.darker (0.9f), box.getTopLeft(),
                                       lime.darker (1.35f), box.getBottomRight(), false);
        g.setGradientFill (gradient);
        g.fillRoundedRectangle (box, 9.0f);
        const auto plot = area();
        g.setColour (ink.withAlpha (0.5f));
        g.drawRect (plot, 1.0f);
        g.drawHorizontalLine (juce::roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());
        g.drawVerticalLine (juce::roundToInt (plot.getCentreX()), plot.getY(), plot.getBottom());
        const auto morphX = x()->getValue();
        const auto morphY = y()->getValue();
        const auto px = plot.getX() + morphX * plot.getWidth();
        const auto py = plot.getY() + morphY * plot.getHeight();
        g.setColour (isEnabled() ? ink : subdued);
        g.fillEllipse (px - 6.0f, py - 6.0f, 12.0f, 12.0f);
        constexpr const char* names[] { "A", "B", "C", "D" };
        const auto weights = anks::sceneWeights (morphX, morphY);
        const bool compact = isCompact();
        const int labelWidth = compact ? 12 : 51;
        const int labelHeight = compact ? 13 : 17;
        for (size_t i = 0; i < weights.size(); ++i)
        {
            const auto vx = i % 2 == 0 ? plot.getX() + 2.0f : plot.getRight() - labelWidth;
            const auto vy = i < 2 ? plot.getY() + 2.0f : plot.getBottom() - labelHeight;
            auto label = juce::String (names[i]);
            if (isEnabled() && ! compact)
                label += " " + juce::String (juce::roundToInt (weights[i] * 100.0f)) + "%";
            text (g, label, {juce::roundToInt (vx), juce::roundToInt (vy), labelWidth, labelHeight},
                  compact ? 10.0f : 11.0f, ink, true);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        x()->beginChangeGesture();
        y()->beginChangeGesture();
        move (e.position);
    }

    void mouseDrag (const juce::MouseEvent& e) override { move (e.position); }
    void mouseUp (const juce::MouseEvent&) override
    {
        x()->endChangeGesture();
        y()->endChangeGesture();
    }

private:
    SwarmProcessor& processor;
    juce::Point<float> displayedPosition;
    bool isCompact() const noexcept { return getWidth() < 100; }
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (isCompact() ? 7.0f : 14.0f); }
    juce::RangedAudioParameter* x() const { return processor.parameters.getParameter ("morphX"); }
    juce::RangedAudioParameter* y() const { return processor.parameters.getParameter ("morphY"); }
    void move (juce::Point<float> point)
    {
        const auto bounds = area();
        if (bounds.isEmpty())
            return;
        x()->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (point.x - bounds.getX()) / bounds.getWidth()));
        y()->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (point.y - bounds.getY()) / bounds.getHeight()));
        refresh();
    }
};

SwarmEditor::SwarmEditor (SwarmProcessor& p) : juce::AudioProcessorEditor (&p), processor (p)
{
    theme.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff30343b));
    theme.setColour (juce::TextButton::textColourOffId, ink);
    theme.setColour (juce::ToggleButton::textColourId, ink);
    theme.setColour (juce::ToggleButton::tickColourId, lime);
    setLookAndFeel (&theme);

    const char* names[] { "Detune", "Largeur", "Motion", "Detune", "Largeur", "Motion",
                          "Mix A/B", "Cutoff", "Résonance", "Drive", "Attaque", "Relâchement", "Sortie",
                          "Accord", "Densité", "Saw / Pulse", "Accord", "Densité", "Saw / Pulse",
                          "Vitesse LFO", "LFO → Filtre", "Dosage", "Temps", "Feedback",
                          "LFO → Mix", "LFO → Onde", "LFO → Detune", "Forme LFO", "LFO par voix",
                          "Vélocité → Onde", "Molette → Filtre", "Centre", "Pulse %", "Centre", "Pulse %",
                          "Déclin", "Sustain", "Filtre par note", "Déclin timbre", "Env. filtre", "Type filtre", "Suivi clavier",
                          "A Courbe", "A Pan", "A Niveau", "B Courbe", "B Pan", "B Niveau",  "Profondeur 1", "Profondeur 2",
                          "Chorus mix", "Chorus Hz", "Chorus prof.", "Reverb mix", "Reverb temps", "Amortissement" };
    static_assert (std::size (names) == SwarmProcessor::patchParameterIds.size());
    for (size_t i = 0; i < controls.size(); ++i)
    {
        const bool inA = i < 3 || (i >= 13 && i < 16) || (i >= 31 && i < 33) || (i >= 42 && i < 45);
        const bool inB = (i >= 3 && i < 6) || (i >= 16 && i < 19) || (i >= 33 && i < 35) || (i >= 45 && i < 48);
        controls[i] = std::make_unique<Control> (p, i, juce::String::fromUTF8 (names[i]),
                                                 inA ? pink : (inB ? lime : lilac));
        addAndMakeVisible (*controls[i]);
    }

    voiceBudget.setComponentID ("voiceBudget");
    voiceBudget.setTitle ("Plafond de voix");
    voiceBudget.setTooltip ("Nombre maximal de notes calculees, relachements compris");
    voiceBudget.addItemList (SwarmProcessor::voiceBudgetChoices(), 1);
    dspQuality.setComponentID ("dspQuality");
    dspQuality.setTitle ("Qualite DSP");
    dspQuality.setTooltip ("Eco : PolyBLEP / Precis : aigus en bande limitee et drive antialias");
    dspQuality.addItemList ({juce::String::fromUTF8 ("Éco"), juce::String::fromUTF8 ("Précis")}, 1);
    voiceCount.setColour (juce::Label::textColourId, subdued);
    voiceCount.setFont (juce::Font (juce::FontOptions (12.0f).withStyle ("Bold")));
    addAndMakeVisible (voiceCount);
    addAndMakeVisible (voiceBudget);
    addAndMakeVisible (dspQuality);
    voiceAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        p.parameters, "voiceBudget", voiceBudget);
    qualityAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        p.parameters, "oscQuality", dspQuality);

    modulationTab.setComponentID ("show-modulation");
    effectsTab.setComponentID ("show-delay");
    effectsTab.setButtonText ("Espace");
    modulationTab.onClick = [this] { selectLowerPanel (LowerPanel::modulation); };
    effectsTab.onClick = [this] { selectLowerPanel (LowerPanel::delay); };
    voicesTab.onClick = [this] { selectLowerPanel (LowerPanel::voices); };
    spreadsTab.onClick = [this] { selectLowerPanel (LowerPanel::spreads); };
    routesTab.onClick = [this] { selectLowerPanel (LowerPanel::routing); };
    oscillatorsTab.setComponentID ("show-oscillators");
    oscillatorsTab.onClick = [this] { selectLowerPanel (LowerPanel::oscillators); };
    for (auto* tab : { &modulationTab, &effectsTab, &voicesTab, &spreadsTab, &routesTab, &oscillatorsTab })
        addAndMakeVisible (*tab);

    presetMenu.setComponentID ("factory-preset");
    presetMenu.setTextWhenNothingSelected ("Presets");
    const auto programs = SwarmProcessor::factoryPresetNames();
    presetMenu.addItem (programs[0], 1);
    const auto family = [&] (const char* title, std::array<int, 4> items)
    {
        presetMenu.addSectionHeading (title);
        for (const int index : items)
            presetMenu.addItem (programs[index], index + 1);
    };
    family ("Basses", { 1, 7, 8, 9 });
    family ("Leads", { 4, 10, 11, 12 });
    family ("Plucks", { 3, 13, 14, 15 });
    family ("Nappes", { 2, 16, 17, 18 });
    family ("Accords", { 6, 19, 20, 21 });
    family ("Mouvements", { 5, 22, 23, 24 });
    presetMenu.onChange = [this] { processor.loadFactoryPreset (presetMenu.getSelectedId() - 1); timerCallback(); };
    openPreset.onClick = [this] { choosePresetFile (false); };
    savePreset.onClick = [this] { choosePresetFile (true); };
    addAndMakeVisible (presetMenu);
    addAndMakeVisible (openPreset);
    addAndMakeVisible (savePreset);

    for (size_t i = 0; i < routeSources.size(); ++i)
    {
        const auto n = juce::String (static_cast<int> (i) + 1);
        routeSources[i].addItemList ({ "Env. timbre", "Velocite", "LFO par note", "Molette CC1", "Variation" }, 1);
        routeTargets[i].addItemList ({ "Filtre par note", "Onde A", "Onde B", "Mix A/B", "Detune A/B", "Pulse A/B" }, 1);
        addChildComponent (routeSources[i]);
        addChildComponent (routeTargets[i]);
        sourceLinks[i] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            p.parameters, "voiceSource" + n, routeSources[i]);
        targetLinks[i] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            p.parameters, "voiceTarget" + n, routeTargets[i]);
    }
    oscillatorBank.setComponentID ("osc-bank");
    oscillatorBank.addItemList ({ "Essaim A", "Essaim B" }, 1);
    oscillatorBank.setSelectedId (1, juce::dontSendNotification);
    oscillatorSlot.setComponentID ("osc-slot");
    for (int i = 1; i <= anks::oscillatorsPerSwarm; ++i)
        oscillatorSlot.addItem (i == 4 ? "4 - Centre" : "Oscillateur " + juce::String (i), i);
    oscillatorSlot.setSelectedId (4, juce::dontSendNotification);
    oscillatorBank.onChange = [this] { refreshOscillatorEditor(); };
    oscillatorSlot.onChange = [this] { refreshOscillatorEditor(); };
    addChildComponent (oscillatorBank);
    addChildComponent (oscillatorSlot);
    addChildComponent (resetOscillator);
    resetOscillator.onClick = [this]
    {
        processor.setOscillator (static_cast<size_t> (oscillatorBank.getSelectedId() - 1),
                                 static_cast<size_t> (oscillatorSlot.getSelectedId() - 1), {});
        refreshOscillatorEditor();
        timerCallback();
    };
    constexpr const char* editIds[] { "osc-pitch", "osc-pan", "osc-gain" };
    constexpr const char* suffixes[] { " st", " % pan", " % niveau" };
    for (size_t i = 0; i < oscillatorFields.size(); ++i)
    {
        auto& control = oscillatorFields[i];
        control.setComponentID (editIds[i]);
        control.setSliderStyle (juce::Slider::LinearHorizontal);
        control.setTextBoxStyle (juce::Slider::TextBoxRight, false, 84, 23);
        control.setTextValueSuffix (suffixes[i]);
        control.setRange (i == 0 ? -24.0 : (i == 1 ? -100.0 : 0.0), i == 0 ? 24.0 : (i == 1 ? 100.0 : 200.0), 0.1);
        control.setDoubleClickReturnValue (true, i == 2 ? 100.0 : 0.0);
        control.onValueChange = [this]
        {
            processor.setOscillator (static_cast<size_t> (oscillatorBank.getSelectedId() - 1),
                                     static_cast<size_t> (oscillatorSlot.getSelectedId() - 1),
                                     { static_cast<float> (oscillatorFields[0].getValue()),
                                       static_cast<float> (oscillatorFields[1].getValue() / 100.0),
                                       static_cast<float> (oscillatorFields[2].getValue() / 100.0) });
            timerCallback();
        };
        addChildComponent (control);
    }
    refreshOscillatorEditor();
    selectLowerPanel (LowerPanel::modulation);

    pad = std::make_unique<MorphPad> (p);
    addAndMakeVisible (*pad);
    sequencer = std::make_unique<SequencerEditor> (p, names);
    addChildComponent (*sequencer);
    morpherView.setComponentID ("show-morpher");
    morpherView.setToggleState (true, juce::dontSendNotification);
    morpherView.onClick = [this] { showSequencer (false); };
    sequencerView.setButtonText (juce::String::fromUTF8 ("Séquenceur"));
    sequencerView.setComponentID ("show-sequencer");
    sequencerView.onClick = [this] { showSequencer (true); };
    addAndMakeVisible (morpherView);
    addAndMakeVisible (sequencerView);
    for (size_t i = 0; i < recallButtons.size(); ++i)
    {
        const juce::String letter = juce::String::charToString (static_cast<juce::juce_wchar> ('A' + i));
        auto& recall = recallButtons[i];
        recall.setButtonText (letter);
        recall.setComponentID ("corner-" + letter);
        recall.onClick = [this, i]
        {
            if (processor.parameters.getRawParameterValue ("morphOn")->load() >= 0.5f)
            {
                if (editingCorner)
                    editedScene = static_cast<int> (i);
                else
                {
                    setParameter (processor, "morphX", static_cast<float> (i % 2));
                    setParameter (processor, "morphY", static_cast<float> (i / 2));
                }
            }
            else
                processor.recallScene (static_cast<int> (i));
            timerCallback();
        };
        addAndMakeVisible (recall);
        auto& save = saveButtons[i];
        save.setButtonText ("CAP " + letter);
        save.onClick = [this, i] { processor.captureScene (static_cast<int> (i)); };
        addAndMakeVisible (save);
    }

    addAndMakeVisible (morph);
    editCorner.setComponentID ("edit-corner");
    editCorner.onClick = [this]
    {
        editingCorner = ! editingCorner;
        timerCallback();
    };
    resetTrims.setComponentID ("reset-morph-trims");
    resetTrims.onClick = [this]
    {
        processor.clearMorphTrims();
        timerCallback();
    };
    addChildComponent (editCorner);
    addChildComponent (resetTrims);
    morphAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        p.parameters, "morphOn", morph);
    modeLabel.setColour (juce::Label::textColourId, subdued);
    addAndMakeVisible (modeLabel);

    const auto solo = [this] (float mix)
    {
        if (processor.parameters.getRawParameterValue ("morphOn")->load() >= 0.5f)
        {
            const auto field = std::find (anks::patchFields.begin(), anks::patchFields.end(), &anks::Patch::mix);
            processor.setMorphParameter (static_cast<size_t> (field - anks::patchFields.begin()), mix);
            timerCallback();
        }
        else
        {
            setParameter (processor, "mix", mix);
        }
    };
    hearA.onClick = [solo] { solo (0.0f); };
    hearB.onClick = [solo] { solo (1.0f); };
    addAndMakeVisible (hearA);
    addAndMakeVisible (hearB);

    if (p.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        keyboard = std::make_unique<juce::MidiKeyboardComponent> (
            p.auditionKeyboard, juce::MidiKeyboardComponent::horizontalKeyboard);
        keyboard->setAvailableRange (48, 83);
        keyboard->setLowestVisibleKey (48);
        addAndMakeVisible (*keyboard);
        audition.setComponentID ("audition-chord");
        audition.setClickingTogglesState (true);
        audition.onClick = [this]
        {
            processor.setAuditionChord (audition.getToggleState());
            audition.setButtonText (audition.getToggleState() ? "Couper l'accord" : "Jouer un accord");
        };
        addAndMakeVisible (audition);
    }

    setResizable (true, true);
    setResizeLimits (920, keyboard ? 740 : 665, 1480, 940);
    setSize (1060, keyboard ? 770 : 700);
    timerCallback();
    startTimerHz (24);
}

SwarmEditor::~SwarmEditor()
{
    stopTimer();
    if (keyboard != nullptr)
        processor.setAuditionChord (false);
    setLookAndFeel (nullptr);
}

void SwarmEditor::choosePresetFile (bool save)
{
    presetChooser = std::make_unique<juce::FileChooser> (
        save ? "Enregistrer le son SWARM" : "Ouvrir un son SWARM",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.swarm");
    const auto flags = juce::FileBrowserComponent::canSelectFiles
                     | (save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                             : juce::FileBrowserComponent::openMode);
    juce::Component::SafePointer<SwarmEditor> safe (this);
    presetChooser->launchAsync (flags, [safe, save] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr || chooser.getResults().isEmpty())
            return;
        auto file = chooser.getResult();
        juce::MemoryBlock state;
        if (save)
        {
            safe->processor.getStateInformation (state);
            if (! file.withFileExtension (".swarm").replaceWithData (state.getData(), state.getSize()))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "SWARM", "Enregistrement impossible.");
        }
        else if (file.getSize() > 0 && file.getSize() <= 1024 * 1024 && file.loadFileAsData (state))
        {
            const auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), static_cast<int> (state.getSize()));
            if (xml == nullptr || ! xml->hasTagName (safe->processor.parameters.state.getType().toString()))
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "SWARM", "Fichier de preset invalide.");
                return;
            }
            safe->processor.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
            safe->presetMenu.setSelectedId (0, juce::dontSendNotification);
            safe->timerCallback();
        }
    });
}

void SwarmEditor::refreshOscillatorEditor()
{
    const auto bank = static_cast<size_t> (oscillatorBank.getSelectedId() - 1);
    const auto slot = static_cast<size_t> (oscillatorSlot.getSelectedId() - 1);
    if (bank >= 2 || slot >= anks::oscillatorsPerSwarm)
        return;
    const auto edit = processor.getOscillatorLayout()[bank][slot];
    const std::array<float, 3> values { edit.semitones, edit.pan * 100.0f, edit.gain * 100.0f };
    for (size_t i = 0; i < values.size(); ++i)
        if (! oscillatorFields[i].isMouseButtonDown())
            oscillatorFields[i].setValue (values[i], juce::dontSendNotification);
}

void SwarmEditor::selectLowerPanel (LowerPanel selection)
{
    lowerPanel = selection;
    modulationTab.setToggleState (selection == LowerPanel::modulation, juce::dontSendNotification);
    effectsTab.setToggleState (selection == LowerPanel::delay, juce::dontSendNotification);
    voicesTab.setToggleState (selection == LowerPanel::voices, juce::dontSendNotification);
    spreadsTab.setToggleState (selection == LowerPanel::spreads, juce::dontSendNotification);
    routesTab.setToggleState (selection == LowerPanel::routing, juce::dontSendNotification);
    const bool oscillators = selection == LowerPanel::oscillators;
    oscillatorsTab.setToggleState (oscillators, juce::dontSendNotification);
    oscillatorBank.setVisible (oscillators);
    oscillatorSlot.setVisible (oscillators);
    resetOscillator.setVisible (oscillators);
    for (auto& control : oscillatorFields)
        control.setVisible (oscillators);
    if (oscillators)
        refreshOscillatorEditor();
    for (size_t i = 19; i < 31; ++i)
        controls[i]->setVisible ((i >= 21 && i <= 23) ? selection == LowerPanel::delay : selection == LowerPanel::modulation);
    for (size_t i = 35; i < controls.size(); ++i)
    {
        const auto view = i >= 50 ? LowerPanel::delay
                        : (i < 42 ? LowerPanel::voices : (i < 48 ? LowerPanel::spreads : LowerPanel::routing));
        controls[i]->setVisible (selection == view);
    }
    for (size_t i = 0; i < routeSources.size(); ++i)
    {
        routeSources[i].setVisible (selection == LowerPanel::routing);
        routeTargets[i].setVisible (selection == LowerPanel::routing);
    }
    if (pad != nullptr)
        timerCallback();
    repaint (master);
}

void SwarmEditor::showSequencer (bool show)
{
    showingSequencer = show;
    if (show)
        editingCorner = false;
    sequencer->setVisible (show);
    if (show)
    {
        morph.toFront (false);
        pad->toFront (false);
    }
    modeLabel.setVisible (! show);
    for (auto& button : recallButtons) button.setVisible (! show);
    morpherView.setToggleState (! show, juce::dontSendNotification);
    sequencerView.setToggleState (show, juce::dontSendNotification);
    resized();
    timerCallback();
    repaint();
}

void SwarmEditor::timerCallback()
{
    viewingMorph = processor.parameters.getRawParameterValue ("morphOn")->load() >= 0.5f;
    if (! viewingMorph)
        editingCorner = false;
    const auto layout = processor.getOscillatorLayout();
    for (size_t bank = 0; bank < layout.size(); ++bank)
        for (size_t slot = 0; slot < layout[bank].size(); ++slot)
        {
            const auto& before = displayedOscillators[bank][slot];
            const auto& after = layout[bank][slot];
            if (before.semitones != after.semitones || before.pan != after.pan || before.gain != after.gain)
            {
                repaint ((bank == 0 ? bankA : bankB).reduced (16, 0).withTrimmedTop (55).withTrimmedBottom (188));
                break;
            }
        }
    displayedOscillators = layout;
    if (lowerPanel == LowerPanel::oscillators)
        refreshOscillatorEditor();
    const auto previous = displayedPatch;
    const auto base = processor.getEffectivePatch();
    displayedPatch = base;
    const auto moving = processor.motion.readPlayback (displayedPatch);
    const auto edited = editingCorner ? processor.getScene (editedScene) : base;
    for (size_t i = 0; i < controls.size(); ++i)
    {
        const auto field = anks::patchFields[i];
        if (controls[i]->isVisible())
            controls[i]->update (viewingMorph, editingCorner, editedScene, edited.*field, displayedPatch.*field,
                                 (moving & MotionSequencer::fieldBit (i)) != 0);
    }

    voiceCount.setText ("Voix " + juce::String (processor.getActiveVoiceCount()) + " / "
                        + juce::String (processor.getVoiceBudget()), juce::dontSendNotification);

    for (size_t i = 0; i < recallButtons.size(); ++i)
    {
        auto& button = recallButtons[i];
        button.setToggleState (editingCorner && i == static_cast<size_t> (editedScene), juce::dontSendNotification);
        button.setTooltip (editingCorner ? "Choisir le coin a modifier"
                                         : (viewingMorph ? "Jouer ce coin sur le pad" : "Rappeler ce coin en LIVE"));
    }
    for (auto& save : saveButtons)
        save.setVisible (! showingSequencer && ! viewingMorph);
    editCorner.setVisible (viewingMorph && ! showingSequencer);
    resetTrims.setVisible (viewingMorph && ! showingSequencer);
    editCorner.setButtonText (juce::String::fromUTF8 (editingCorner ? "Retour au jeu" : "Éditer un coin"));
    editCorner.setToggleState (editingCorner, juce::dontSendNotification);
    // Let JUCE deliver mouse-up to close an in-progress XY gesture.
    if (! pad->isMouseButtonDown())
        pad->setEnabled (viewingMorph);
    const auto corner = juce::String::charToString (static_cast<juce::juce_wchar> ('A' + editedScene));
    modeLabel.setText (editingCorner ? "Coin " + corner + "  /  point blanc = XY"
                                     : (viewingMorph ? "MORPH / commandes directes" : "LIVE / commandes directes"),
                       juce::dontSendNotification);
    if (showingSequencer)
        sequencer->refresh();
    pad->refresh();
    const auto& p = displayedPatch;
    if (std::array<float, 9> {p.detuneA, p.widthA, p.motionA, p.densityA, p.tuneA, p.shapeA, p.centerA, p.pulseA, p.spreadA}
        != std::array<float, 9> {previous.detuneA, previous.widthA, previous.motionA,
                                 previous.densityA, previous.tuneA, previous.shapeA, previous.centerA, previous.pulseA, previous.spreadA})
        repaint (bankA.reduced (16, 0).withTrimmedTop (55).withTrimmedBottom (188));
    if (std::array<float, 9> {p.detuneB, p.widthB, p.motionB, p.densityB, p.tuneB, p.shapeB, p.centerB, p.pulseB, p.spreadB}
        != std::array<float, 9> {previous.detuneB, previous.widthB, previous.motionB,
                                 previous.densityB, previous.tuneB, previous.shapeB, previous.centerB, previous.pulseB, previous.spreadB})
        repaint (bankB.reduced (16, 0).withTrimmedTop (55).withTrimmedBottom (188));
    if (std::array<float, 4> {p.attack, p.decay, p.sustain, p.release}
        != std::array<float, 4> {previous.attack, previous.decay, previous.sustain, previous.release})
        repaint (envelopePlot);

    const int level = juce::roundToInt (115.0f * std::sqrt (juce::jlimit (0.0f, 1.0f, processor.getOutputPeak())));
    if (level != meterPixels)
    {
        meterPixels = level;
        repaint (meterBox);
    }
    const int cutoff = juce::roundToInt (processor.getFilterCutoff() / 10.0f) * 10;
    if (cutoff != displayedCutoff)
    {
        displayedCutoff = cutoff;
        if (lowerPanel == LowerPanel::modulation)
            repaint (cutoffReadout);
    }
}

void SwarmEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    text (g, "SWARM / 01", header.withWidth (213).withHeight (37), 31.0f, ink, true);
    text (g, "ANKS LABS", header.withWidth (200).withTrimmedTop (37).withHeight (16), 10.0f, subdued, true);

    tile (g, meterBox, panel);
    tile (g, meterBox.withWidth (meterPixels), lime);
    envelope (g, envelopePlot, displayedPatch);

    tile (g, bankA, juce::Colour (0xff202328));
    tile (g, bankB, juce::Colour (0xff202328));
    tile (g, morphPanel, panel);
    tile (g, master, panel);
    text (g, "SWARM A", bankA.reduced (16, 12).withHeight (32), 23.0f, pink, true);
    text (g, "SWARM B", bankB.reduced (16, 12).withHeight (32), 23.0f, lime, true);
    if (! showingSequencer)
        text (g, "MORPHER", morphPanel.reduced (14, 10).withHeight (28), 18.0f, lilac, true);
    text (g, "MIX     /     FILTRE     /     AMPLITUDE", master.reduced (14, 7).withHeight (24),
          14.0f, lilac, true);
    const auto& p = displayedPatch;
    if (lowerPanel == LowerPanel::modulation)
    {
        const auto cutoffText = displayedCutoff < 1000 ? juce::String (displayedCutoff) + " Hz"
                                                       : juce::String (displayedCutoff / 1000.0, 2) + " kHz";
        text (g, "Cutoff " + cutoffText + "  /  LFO filtre global", cutoffReadout, 12.0f, subdued);
    }

    auto a = bankA.reduced (16, 0).withTrimmedTop (55).withTrimmedBottom (188);
    auto b = bankB.reduced (16, 0).withTrimmedTop (55).withTrimmedBottom (188);
    waveform (g, a.removeFromBottom (a.getHeight() / 3), pink, p.shapeA, p.pulseA);
    waveform (g, b.removeFromBottom (b.getHeight() / 3), lime, p.shapeB, p.pulseB);
    spectrum (g, a.withTrimmedBottom (4), pink, p.detuneA, p.widthA, p.densityA, p.tuneA, p.centerA, p.spreadA, false, displayedOscillators[0]);
    spectrum (g, b.withTrimmedBottom (4), lime, p.detuneB, p.widthB, p.densityB, p.tuneB, p.centerB, p.spreadB, true, displayedOscillators[1]);
}

void SwarmEditor::resized()
{
    auto layout = getLocalBounds().reduced (16, 12);
    header = layout.removeFromTop (57);
    auto settings = header.withTrimmedLeft (218).withWidth (204).reduced (2, 5);
    voiceCount.setBounds (settings.removeFromTop (16));
    auto choices = settings.removeFromTop (25);
    voiceBudget.setBounds (choices.removeFromLeft (68));
    choices.removeFromLeft (8);
    dspQuality.setBounds (choices.removeFromLeft (100));
    auto views = header.withTrimmedLeft (414).withWidth (181).withSizeKeepingCentre (181, 26);
    morpherView.setBounds (views.removeFromLeft (79).reduced (2, 1));
    sequencerView.setBounds (views.reduced (2, 1));
    auto library = header.withTrimmedLeft (605).reduced (4, 4);
    meterBox = library.removeFromTop (10).withWidth (115);
    library.removeFromTop (7);
    auto presetRow = library.removeFromTop (25);
    savePreset.setBounds (presetRow.removeFromRight (58).reduced (2, 0));
    openPreset.setBounds (presetRow.removeFromRight (58).reduced (2, 0));
    presetMenu.setBounds (presetRow.reduced (2, 0));
    if (keyboard != nullptr)
    {
        keyboardRow = layout.removeFromBottom (65);
        auto keys = keyboardRow;
        audition.setBounds (keys.removeFromLeft (135).reduced (0, 12));
        keys.removeFromLeft (12);
        keyboard->setKeyWidth (static_cast<float> (keys.getWidth()) / 21.0f);
        keyboard->setBounds (keys);
        layout.removeFromBottom (10);
    }
    master = layout.removeFromBottom (213);

    layout.removeFromBottom (10);

    const int middleWidth = layout.getWidth() * (showingSequencer ? 54 : 31) / 100;
    bankA = layout.removeFromLeft ((layout.getWidth() - middleWidth - 20) / 2);
    layout.removeFromLeft (10);
    morphPanel = layout.removeFromLeft (middleWidth);
    layout.removeFromLeft (10);
    bankB = layout;
    hearA.setBounds (bankA.getRight() - 72, bankA.getY() + 15, 56, 24);
    hearB.setBounds (bankB.getRight() - 72, bankB.getY() + 15, 56, 24);

    const auto row = [this] (juce::Rectangle<int> box, size_t first, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
            controls[first + i]->setBounds (box.removeFromLeft (box.getWidth() / static_cast<int> (count - i)));
    };
    auto a = bankA.reduced (10, 5);
    auto b = bankB.reduced (10, 5);
    const auto bankRow = [this, &row] (juce::Rectangle<int> area, size_t first, size_t timbre)
    {
        controls[timbre]->setBounds (area.removeFromRight (area.getWidth() / 4));
        row (area, first, 3);
    };
    bankRow (a.removeFromBottom (88), 13, 32);
    bankRow (b.removeFromBottom (88), 16, 34);
    bankRow (a.removeFromBottom (88), 0, 31);
    bankRow (b.removeFromBottom (88), 3, 33);

    envelopePlot = master.reduced (14, 4).withHeight (23).withTrimmedLeft (340).withWidth (235);
    auto sound = master.reduced (10, 4);
    sound.removeFromTop (23);
    row (sound.removeFromTop (78), 6, 7);
    auto tabs = sound.removeFromTop (25);
    modulationTab.setBounds (tabs.removeFromLeft (124).reduced (2, 1));
    effectsTab.setBounds (tabs.removeFromLeft (124).reduced (2, 1));
    voicesTab.setBounds (tabs.removeFromLeft (100).reduced (2, 1));
    spreadsTab.setBounds (tabs.removeFromLeft (100).reduced (2, 1));
    routesTab.setBounds (tabs.removeFromLeft (100).reduced (2, 1));
    oscillatorsTab.setBounds (tabs.removeFromLeft (108).reduced (2, 1));
    cutoffReadout = tabs.withTrimmedLeft (12);
    constexpr std::array<size_t, 9> modulation {19, 20, 24, 25, 26, 27, 28, 29, 30};
    auto slots = sound;
    for (size_t i = 0; i < modulation.size(); ++i)
        controls[modulation[i]]->setBounds (slots.removeFromLeft (slots.getWidth() / static_cast<int> (modulation.size() - i)));
    constexpr std::array<size_t, 9> effects {50, 51, 52, 21, 22, 23, 53, 54, 55};
    auto fx = sound;
    for (size_t i = 0; i < effects.size(); ++i)
        controls[effects[i]]->setBounds (fx.removeFromLeft (
            fx.getWidth() / static_cast<int> (effects.size() - i)));
    row (sound, 35, 7);
    row (sound, 42, 6);
    auto individual = sound.reduced (5, 1);
    auto pick = individual.removeFromLeft (178).reduced (4, 1);
    oscillatorBank.setBounds (pick.removeFromTop (23));
    oscillatorSlot.setBounds (pick.removeFromTop (23));
    resetOscillator.setBounds (pick);
    for (size_t i = 0; i < oscillatorFields.size(); ++i)
        oscillatorFields[i].setBounds (individual.removeFromTop (
            individual.getHeight() / static_cast<int> (oscillatorFields.size() - i)).reduced (2, 0));
    auto routing = sound;
    for (size_t i = 0; i < routeSources.size(); ++i)
    {
        auto slot = routing.removeFromLeft (routing.getWidth() / static_cast<int> (routeSources.size() - i)).reduced (8, 2);
        controls[48 + i]->setBounds (slot.removeFromRight (116));
        routeSources[i].setBounds (slot.removeFromTop (34).reduced (2, 3));
        routeTargets[i].setBounds (slot.removeFromTop (34).reduced (2, 3));
    }

    auto m = morphPanel.reduced (13, 8);
    auto morphButton = m.removeFromTop (31).removeFromRight (90);
    if (showingSequencer)
        morphButton = morphPanel.reduced (14, 11).withTrimmedTop (30).withHeight (23).removeFromRight (90);
    morph.setBounds (morphButton);
    modeLabel.setBounds (m.removeFromBottom (25));
    auto saves = m.removeFromBottom (27);
    auto edits = saves;
    editCorner.setBounds (edits.removeFromLeft (edits.getWidth() / 2).reduced (2, 2));
    resetTrims.setBounds (edits.reduced (2, 2));
    auto recalls = m.removeFromBottom (27);
    for (size_t i = 0; i < recallButtons.size(); ++i)
    {
        const auto remaining = static_cast<int> (recallButtons.size() - i);
        recallButtons[i].setBounds (recalls.removeFromLeft (recalls.getWidth() / remaining).reduced (2, 2));
        saveButtons[i].setBounds (saves.removeFromLeft (saves.getWidth() / remaining).reduced (2, 2));
    }
    sequencer->setBounds (morphPanel);
    pad->setBounds (showingSequencer
        ? sequencer->getMorphPreviewBounds().translated (morphPanel.getX(), morphPanel.getY())
        : m.reduced (2, 5));
}
