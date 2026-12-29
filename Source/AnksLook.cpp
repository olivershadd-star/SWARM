#include "AnksLook.h"

namespace look
{
juce::Font font (float size, bool bold)
{
    auto result = juce::Font (juce::FontOptions ("Arial", 12.0f, bold ? juce::Font::bold : juce::Font::plain).withPointHeight (size));
    return result;
}

juce::Font mono (float size)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain).withPointHeight (size));
}

void write (juce::Graphics& g, const juce::String& value, juce::Rectangle<int> box, float size, juce::Colour colour,
            juce::Justification justification, bool bold)
{
    g.setColour (colour);
    g.setFont (font (size, bold));
    g.drawFittedText (value, box, justification, 1, 0.75f);
}

void drawPanel (juce::Graphics& g, juce::Rectangle<int> box, const juce::String& title, juce::Colour colour, const juce::String& note)
{
    g.setColour (panel);
    g.fillRect (box);
    g.setColour (line);
    g.drawRect (box.expanded (1), 2);
    if (title.isEmpty())
        return;
    const auto head = box.reduced (11, 0).withTrimmedTop (9).withHeight (16);
    write (g, title, head, 11.0f, colour, juce::Justification::centredLeft, true);
    if (note.isNotEmpty())
        write (g, note, head.withTrimmedLeft (head.getWidth() * 2 / 5), 11.0f, dim, juce::Justification::centredRight);
}

void drawScreen (juce::Graphics& g, juce::Rectangle<int> box, const juce::String& caption)
{
    g.setColour (screen);
    g.fillRect (box);
    g.setColour (screenGrid);
    for (int x = box.getX() + 22; x < box.getRight(); x += 22)
        g.drawVerticalLine (x, static_cast<float> (box.getY()), static_cast<float> (box.getBottom()));
    for (int y = box.getY() + 22; y < box.getBottom(); y += 22)
        g.drawHorizontalLine (y, static_cast<float> (box.getX()), static_cast<float> (box.getRight()));
    g.setColour (screenEdge);
    g.drawRect (box, 1);
    if (caption.isNotEmpty())
    {
        g.setColour (juce::Colour (0xffc98f3d));
        g.setFont (mono (10.5f));
        g.drawText (caption, box.reduced (7, 4), juce::Justification::bottomLeft, true);
    }
}

void drawLogo (juce::Graphics& g, juce::Rectangle<float> area)
{
    // The red ANKS mark, point for point the one of MODULAR and MORPHOR.
    juce::Path mark;
    mark.startNewSubPath (12, 38); mark.lineTo (26, 6);  mark.lineTo (36, 6);  mark.lineTo (23, 38); mark.closeSubPath();
    mark.startNewSubPath (32, 38); mark.lineTo (44, 12); mark.lineTo (58, 38); mark.lineTo (49, 38);
    mark.lineTo (44, 27);          mark.lineTo (40, 38); mark.closeSubPath();
    const float scale = area.getHeight() / 44.0f;
    g.setColour (red);
    g.fillPath (mark, juce::AffineTransform::translation (-12.0f, 0.0f).scaled (scale).translated (area.getX(), area.getY()));
}

Theme::Theme()
{
    setColour (juce::ResizableWindow::backgroundColourId, back);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, text);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, raised);
    setColour (juce::ComboBox::outlineColourId, edge);
    setColour (juce::ComboBox::arrowColourId, red);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ToggleButton::tickColourId, red);
    setColour (juce::Label::textColourId, text);
    setColour (juce::PopupMenu::backgroundColourId, back);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::headerTextColourId, gold);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, active);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::ScrollBar::thumbColourId, red.withAlpha (0.6f));
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0d0d0f));
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, edge);
    setColour (juce::TextEditor::focusedOutlineColourId, red);
    setColour (juce::TextEditor::highlightColourId, red.withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
    setColour (juce::CaretComponent::caretColourId, red);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, red);
}

void Theme::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position, float start, float end, juce::Slider& dial)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto centre = bounds.getCentre();
    const float r = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f - 6.5f;
    if (r < 6.0f)
        return;
    const float alpha = dial.isEnabled() && ! dial.getProperties().contains ("asleep") ? 1.0f : 0.35f;
    const auto accent = dial.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedAlpha (alpha);
    const float angle = start + position * (end - start), face = r - 5.0f;
    g.setColour (juce::Colour (0xff0d0d0f));
    g.fillEllipse (centre.x - face, centre.y - face, face * 2.0f, face * 2.0f);
    g.setColour (line);
    g.drawEllipse (centre.x - face, centre.y - face, face * 2.0f, face * 2.0f, 1.0f);
    g.setColour (juce::Colour (0xff55464a));
    for (int i = 0; i <= 10; ++i)
    {
        const float at = start + (end - start) * static_cast<float> (i) / 10.0f;
        g.drawLine ({ centre.getPointOnCircumference (r + 2.5f, at), centre.getPointOnCircumference (r + (i % 5 == 0 ? 5.5f : 4.2f), at) }, 0.8f);
    }
    juce::Path track, level;
    track.addCentredArc (centre.x, centre.y, r, r, 0.0f, start, end, true);
    g.setColour (juce::Colour (0xff494047));
    g.strokePath (track, juce::PathStrokeType (1.4f));
    float from = start;
    if (dial.getMinimum() < 0.0 && dial.getMaximum() > 0.0)
        from = start + static_cast<float> (dial.valueToProportionOfLength (0.0)) * (end - start);
    if (std::abs (angle - from) > 0.01f)
    {
        level.addCentredArc (centre.x, centre.y, r, r, 0.0f, std::min (from, angle), std::max (from, angle), true);
        g.setColour (accent);
        g.strokePath (level, juce::PathStrokeType (2.6f));
    }
    g.setColour (text.withMultipliedAlpha (alpha));
    g.drawLine ({ centre.getPointOnCircumference (face * 0.35f, angle), centre.getPointOnCircumference (face * 0.88f, angle) }, 1.9f);
    const auto& played = dial.getProperties()["playedPosition"];
    if (! played.isVoid())
    {
        const auto marker = centre.getPointOnCircumference (r, start + static_cast<float> (played) * (end - start));
        g.setColour (amberLight);
        g.fillEllipse (marker.x - 3.0f, marker.y - 3.0f, 6.0f, 6.0f);
    }
}

void Theme::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float position, float, float,
                              juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedAlpha (slider.isEnabled() ? 1.0f : 0.3f);
    if (style == juce::Slider::LinearBar)
    {
        const auto box = slider.getLocalBounds();
        g.setColour (raised);
        g.fillRect (box);
        g.setColour (accent.withMultipliedAlpha (0.28f));
        g.fillRect (box.withWidth (juce::roundToInt (position)));
        g.setColour (edge);
        g.drawRect (box, 1);
        return;
    }
    const float middle = static_cast<float> (y) + static_cast<float> (height) * 0.5f, left = static_cast<float> (x);
    g.setColour (line);
    g.fillRect (left, middle - 2.0f, static_cast<float> (width), 4.0f);
    float from = left;
    if (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0)
        from = left + static_cast<float> (slider.valueToProportionOfLength (0.0)) * static_cast<float> (width);
    g.setColour (accent);
    g.fillRect (std::min (from, position), middle - 2.0f, std::abs (position - from), 4.0f);
    g.setColour (text.withMultipliedAlpha (slider.isEnabled() ? 1.0f : 0.4f));
    g.fillRect (position - 1.5f, middle - 6.0f, 3.0f, 12.0f);
}

void Theme::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&, bool over, bool down)
{
    const auto box = button.getLocalBounds();
    const float alpha = button.isEnabled() ? 1.0f : 0.4f;
    const bool on = button.getToggleState();
    const bool strong = button.getProperties().contains ("strong");
    auto fill = strong ? red : (on ? active : raised);
    if (down) fill = fill.brighter (0.18f);
    else if (over) fill = fill.brighter (0.08f);
    g.setColour (fill.withMultipliedAlpha (alpha));
    g.fillRect (box);
    if (strong)
        return;
    g.setColour ((on || over ? red : edge).withMultipliedAlpha (alpha));
    g.drawRect (box, 1);
    if (button.getProperties().contains ("tab"))
    {
        g.setColour (juce::Colour (static_cast<juce::uint32> (static_cast<juce::int64> (button.getProperties()["tab"]))));
        g.fillRect (box.reduced (1).withHeight (3));
    }
}

void Theme::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const bool strong = button.getProperties().contains ("strong");
    const bool left = button.getProperties().contains ("left");
    write (g, button.getButtonText(), button.getLocalBounds().reduced (left ? 11 : 4, 0), strong ? 15.0f : 11.0f,
           (strong ? back : button.findColour (juce::TextButton::textColourOffId)).withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.45f),
           left ? juce::Justification::centredLeft : juce::Justification::centred, strong);
    if (const auto& note = button.getProperties()["right"]; ! note.isVoid())
        write (g, note.toString(), button.getLocalBounds().reduced (11, 0), 10.5f, button.getToggleState() ? juce::Colour (0xfff2cfd2) : dim,
               juce::Justification::centredRight);
}

void Theme::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool over, bool down)
{
    drawButtonBackground (g, button, {}, over, down);
    write (g, button.getButtonText(), button.getLocalBounds().reduced (4, 0), 11.0f, text.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.45f),
           juce::Justification::centred);
}

void Theme::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const juce::Rectangle<int> area (0, 0, width, height);
    g.setColour (raised);
    g.fillRect (area);
    g.setColour (box.isMouseOver (true) ? red : edge);
    g.drawRect (area, 1);
    const float x = static_cast<float> (width) - 13.0f, y = static_cast<float> (height) * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath (x - 3.5f, y - 1.75f);
    chevron.lineTo (x, y + 1.75f);
    chevron.lineTo (x + 3.5f, y - 1.75f);
    g.setColour (red.withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.strokePath (chevron, juce::PathStrokeType (1.5f));
}

void Theme::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setMinimumHorizontalScale (0.75f);
}

juce::Label* Theme::createSliderTextBox (juce::Slider& slider)
{
    auto* label = juce::LookAndFeel_V4::createSliderTextBox (slider);
    label->setFont (font (11.0f));
    label->setMinimumHorizontalScale (0.75f);
    return label;
}
}
