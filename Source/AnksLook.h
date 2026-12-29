#pragma once

#include <JuceHeader.h>

// The ANKS Labs look shared with MORPHOR and MODULAR: near black, red, gold, amber screens.
namespace look
{
inline const juce::Colour back { 0xff111114 }, panel { 0xff17161a }, raised { 0xff1b1b20 }, line { 0xff2a2328 },
                          edge { 0xff44353a }, text { 0xffded6c7 }, dim { 0xffa59992 }, red { 0xffe33d49 },
                          gold { 0xffd7b75d }, amber { 0xffffb347 }, amberLight { 0xffffd08a }, active { 0xff51252b },
                          screen { 0xff14100a }, screenEdge { 0xff3a2c14 }, screenGrid { 0xff241b0d };

juce::Font font (float size, bool bold = false);
juce::Font mono (float size);
void write (juce::Graphics&, const juce::String&, juce::Rectangle<int>, float size, juce::Colour,
            juce::Justification = juce::Justification::centredLeft, bool bold = false);
void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title, juce::Colour, const juce::String& note = {});
void drawScreen (juce::Graphics&, juce::Rectangle<int>, const juce::String& caption = {});
void drawLogo (juce::Graphics&, juce::Rectangle<float>);
inline juce::String utf (const char* value) { return juce::String::fromUTF8 (value); }

class Theme final : public juce::LookAndFeel_V4
{
public:
    Theme();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (11.0f); }
    juce::Font getPopupMenuFont() override { return font (13.0f); }
    juce::Font getLabelFont (juce::Label& label) override { return label.getFont(); }
    juce::Label* createSliderTextBox (juce::Slider&) override;
};
}
