#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace colours
{
    const juce::Colour bg0       { 0xff1b1f23 };   // lists, wells
    const juce::Colour bg1       { 0xff22272c };   // bars and panels
    const juce::Colour bg2       { 0xff2a3036 };   // controls, hover
    const juce::Colour edgeDark  { 0xff14171a };
    const juce::Colour edgeLight { 0xff343b42 };
    const juce::Colour text      { 0xffcfd5db };
    const juce::Colour dim       { 0xff7f8992 };
    const juce::Colour faint     { 0xff525b64 };
    const juce::Colour accent    { 0xffe0973a };
    const juce::Colour wave      { 0xff5c6a77 };
    const juce::Colour selected  { 0xff28313a };
    const juce::Colour error     { 0xffd46a5e };
    const juce::Colour ok        { 0xff8fb573 };
}

namespace icons
{
    juce::Path play();
    juce::Path pause();
    juce::Path stop();
    juce::Path loop();
    juce::Path autoPlay();
    juce::Path gear();
    juce::Path refresh();
    juce::Path library();
    juce::Path download();
    juce::Path grip();
    juce::Path folder();
    juce::Path search();
    juce::Path sidebar();
    juce::Path speaker();
    juce::Path warning();
}

class Theme : public juce::LookAndFeel_V4
{
public:
    Theme();

    static juce::Font ui (float size = 12.0f, bool bold = false);
    static juce::Font mono (float size = 11.5f);

    // a sunken well: dark top/left edge, light bottom edge
    static void drawWell (juce::Graphics&, juce::Rectangle<float>, juce::Colour fill = colours::bg0);
    // a raised control
    static void drawRaised (juce::Graphics&, juce::Rectangle<float>, bool over, bool down, bool on);

    juce::Font getTextButtonFont (juce::TextButton&, int) override       { return ui (11.5f); }
    juce::Font getLabelFont (juce::Label& l) override                    { return l.getFont(); }
    juce::Font getComboBoxFont (juce::ComboBox&) override                { return ui (11.5f); }
    juce::Font getPopupMenuFont() override                               { return ui (12.0f); }
    int getPopupMenuBorderSize() override                                { return 2; }

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcut, const juce::Drawable* icon, const juce::Colour* textColour) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 9; }
    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override;
};

// Small square button that draws a path. Toggle-able.
class IconButton : public juce::Button
{
public:
    IconButton (const juce::String& name, juce::Path p, bool toggles = false);
    void setIcon (juce::Path p) { path = std::move (p); repaint(); }
    bool flat = false;   // no frame, just the icon

private:
    void paintButton (juce::Graphics&, bool over, bool down) override;
    juce::Path path;
};
