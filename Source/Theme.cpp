#include "Theme.h"

// Icons are drawn on a 16x16 grid and scaled where they're used.
namespace icons
{
juce::Path play()
{
    juce::Path p;
    p.addTriangle (4.0f, 2.5f, 4.0f, 13.5f, 13.0f, 8.0f);
    return p;
}

juce::Path pause()
{
    juce::Path p;
    p.addRectangle (4.0f, 3.0f, 3.0f, 10.0f);
    p.addRectangle (9.0f, 3.0f, 3.0f, 10.0f);
    return p;
}

juce::Path stop()
{
    juce::Path p;
    p.addRectangle (4.0f, 4.0f, 8.0f, 8.0f);
    return p;
}

juce::Path loop()
{
    juce::Path s;
    s.startNewSubPath (3.0f, 9.0f);
    s.lineTo (3.0f, 5.5f);
    s.lineTo (11.5f, 5.5f);
    s.startNewSubPath (13.0f, 7.0f);
    s.lineTo (13.0f, 10.5f);
    s.lineTo (4.5f, 10.5f);
    juce::Path p;
    juce::PathStrokeType (1.4f).createStrokedPath (p, s);
    p.addTriangle (11.0f, 3.5f, 11.0f, 7.5f, 13.5f, 5.5f);
    p.addTriangle (5.0f, 8.5f, 5.0f, 12.5f, 2.5f, 10.5f);
    return p;
}

juce::Path autoPlay()
{
    juce::Path p;
    p.addTriangle (2.5f, 3.5f, 2.5f, 12.5f, 9.0f, 8.0f);
    juce::Path s;
    s.startNewSubPath (11.0f, 4.0f);
    s.lineTo (11.0f, 12.0f);
    s.startNewSubPath (13.5f, 4.0f);
    s.lineTo (13.5f, 12.0f);
    juce::Path bars;
    juce::PathStrokeType (1.3f).createStrokedPath (bars, s);
    p.addPath (bars);
    return p;
}

juce::Path gear()
{
    juce::Path p;
    const float cx = 8.0f, cy = 8.0f;
    for (int i = 0; i < 8; ++i)
    {
        auto a = juce::MathConstants<float>::twoPi * (float) i / 8.0f;
        juce::Path tooth;
        tooth.addRectangle (-1.3f, -7.0f, 2.6f, 3.0f);
        tooth.applyTransform (juce::AffineTransform::rotation (a).translated (cx, cy));
        p.addPath (tooth);
    }
    juce::Path ring;
    ring.addEllipse (2.5f, 2.5f, 11.0f, 11.0f);
    p.addPath (ring);
    juce::Path hole;
    hole.addEllipse (5.6f, 5.6f, 4.8f, 4.8f);
    p.addPath (hole);
    p.setUsingNonZeroWinding (false);
    return p;
}

juce::Path refresh()
{
    juce::Path s;
    s.addCentredArc (8.0f, 8.0f, 5.0f, 5.0f, 0.0f, 0.6f, 5.4f, true);
    juce::Path p;
    juce::PathStrokeType (1.4f).createStrokedPath (p, s);
    auto end = juce::Point<float> (8.0f, 8.0f).getPointOnCircumference (5.0f, 0.6f);
    p.addTriangle (end.x - 2.6f, end.y - 3.2f, end.x + 2.2f, end.y - 2.0f, end.x - 0.2f, end.y + 1.6f);
    return p;
}

juce::Path library()
{
    juce::Path p;
    p.addRectangle (2.5f, 3.0f, 2.0f, 10.0f);
    p.addRectangle (5.5f, 3.0f, 2.0f, 10.0f);
    juce::Path book;
    book.addRectangle (0.0f, 0.0f, 2.0f, 10.0f);
    book.applyTransform (juce::AffineTransform::rotation (-0.35f).translated (9.5f, 3.6f));
    p.addPath (book);
    p.addRectangle (2.0f, 13.0f, 12.0f, 1.0f);
    return p;
}

juce::Path download()
{
    juce::Path p;
    p.addRectangle (7.0f, 2.0f, 2.0f, 6.5f);
    p.addTriangle (4.0f, 7.5f, 12.0f, 7.5f, 8.0f, 11.5f);
    p.addRectangle (3.0f, 13.0f, 10.0f, 1.3f);
    return p;
}

juce::Path grip()
{
    juce::Path p;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 2; ++c)
            p.addEllipse (5.0f + c * 4.5f, 3.5f + r * 4.0f, 1.9f, 1.9f);
    return p;
}

juce::Path folder()
{
    juce::Path s;
    s.startNewSubPath (2.0f, 4.0f);
    s.lineTo (6.0f, 4.0f);
    s.lineTo (7.5f, 5.5f);
    s.lineTo (14.0f, 5.5f);
    s.lineTo (14.0f, 12.5f);
    s.lineTo (2.0f, 12.5f);
    s.closeSubPath();
    juce::Path p;
    juce::PathStrokeType (1.3f).createStrokedPath (p, s);
    return p;
}

juce::Path search()
{
    juce::Path s;
    s.addEllipse (2.5f, 2.5f, 8.0f, 8.0f);
    s.startNewSubPath (9.5f, 9.5f);
    s.lineTo (13.5f, 13.5f);
    juce::Path p;
    juce::PathStrokeType (1.5f).createStrokedPath (p, s);
    return p;
}

juce::Path sidebar()
{
    juce::Path s;
    s.addRectangle (2.0f, 3.0f, 12.0f, 10.0f);
    s.startNewSubPath (6.0f, 3.0f);
    s.lineTo (6.0f, 13.0f);
    juce::Path p;
    juce::PathStrokeType (1.2f).createStrokedPath (p, s);
    return p;
}

juce::Path speaker()
{
    juce::Path p;
    p.startNewSubPath (2.5f, 6.0f);
    p.lineTo (5.0f, 6.0f);
    p.lineTo (8.5f, 3.0f);
    p.lineTo (8.5f, 13.0f);
    p.lineTo (5.0f, 10.0f);
    p.lineTo (2.5f, 10.0f);
    p.closeSubPath();
    juce::Path w;
    w.addCentredArc (8.5f, 8.0f, 3.5f, 3.5f, 0.0f, 0.6f, 2.5f, true);
    juce::Path ws;
    juce::PathStrokeType (1.2f).createStrokedPath (ws, w);
    p.addPath (ws);
    return p;
}

juce::Path warning()
{
    juce::Path p;
    p.addRectangle (7.0f, 3.0f, 2.0f, 6.5f);
    p.addRectangle (7.0f, 11.0f, 2.0f, 2.0f);
    return p;
}
}

//==============================================================================
Theme::Theme()
{
   #if JUCE_WINDOWS
    setDefaultSansSerifTypefaceName ("Segoe UI");
   #endif

    using namespace colours;
    setColour (juce::ResizableWindow::backgroundColourId, bg0);
    setColour (juce::Label::textColourId, text);
    setColour (juce::TextButton::buttonColourId, bg2);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, text);
    setColour (juce::TextEditor::backgroundColourId, bg0);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.3f));
    setColour (juce::TextEditor::highlightedTextColourId, text);
    setColour (juce::TextEditor::outlineColourId, edgeDark);
    setColour (juce::TextEditor::focusedOutlineColourId, edgeDark);
    setColour (juce::CaretComponent::caretColourId, text);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, bg0);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, edgeDark);
    setColour (juce::ComboBox::arrowColourId, dim);
    setColour (juce::PopupMenu::backgroundColourId, bg1);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, bg2);
    setColour (juce::PopupMenu::highlightedTextColourId, text);
    setColour (juce::ListBox::backgroundColourId, bg0);
    setColour (juce::ListBox::outlineColourId, edgeDark);
    setColour (juce::ScrollBar::thumbColourId, edgeLight);
    setColour (juce::Slider::trackColourId, dim);
    setColour (juce::Slider::thumbColourId, text);
}

juce::Font Theme::ui (float size, bool bold)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font Theme::mono (float size)
{
   #if JUCE_WINDOWS
    return juce::Font (juce::FontOptions ("Consolas", size + 0.5f, juce::Font::plain));
   #else
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain));
   #endif
}

void Theme::drawWell (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill)
{
    g.setColour (fill);
    g.fillRect (r);
    g.setColour (colours::edgeDark);
    g.drawRect (r, 1.0f);
    g.setColour (colours::edgeLight.withAlpha (0.6f));
    g.drawLine (r.getX() + 1.0f, r.getBottom() - 0.5f, r.getRight() - 1.0f, r.getBottom() - 0.5f, 1.0f);
}

void Theme::drawRaised (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool down, bool on)
{
    auto fill = on ? juce::Colour (0xff323a42) : colours::bg2;
    if (down)       fill = fill.darker (0.2f);
    else if (over)  fill = fill.brighter (0.06f);
    g.setColour (fill);
    g.fillRect (r);
    g.setColour (colours::edgeDark);
    g.drawRect (r, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (down ? 0.0f : 0.05f));
    g.drawLine (r.getX() + 1.0f, r.getY() + 1.5f, r.getRight() - 1.0f, r.getY() + 1.5f, 1.0f);
}

void Theme::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    drawRaised (g, b.getLocalBounds().toFloat(), over && b.isEnabled(), down, b.getToggleState());
}

void Theme::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.isEnabled() ? colours::text : colours::faint);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 0), juce::Justification::centred, 1);
}

void Theme::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    drawWell (g, { 0.0f, 0.0f, (float) w, (float) h }, e.findColour (juce::TextEditor::backgroundColourId));
}

void Theme::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    if (e.hasKeyboardFocus (true) && ! e.isReadOnly())
    {
        g.setColour (colours::edgeLight);
        g.drawRect (0.0f, 0.0f, (float) w, (float) h, 1.0f);
    }
}

void Theme::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto box = juce::Rectangle<float> (0.0f, 0.0f, 12.0f, 12.0f).withCentre ({ 7.0f, b.getHeight() * 0.5f });
    drawWell (g, box);
    if (b.getToggleState())
    {
        juce::Path tick;
        tick.startNewSubPath (box.getX() + 2.5f, box.getCentreY());
        tick.lineTo (box.getX() + 5.0f, box.getBottom() - 3.0f);
        tick.lineTo (box.getRight() - 2.5f, box.getY() + 3.0f);
        g.setColour (colours::text);
        g.strokePath (tick, juce::PathStrokeType (1.6f));
    }
    g.setColour ((over ? colours::text : colours::text.withAlpha (0.9f)).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
    g.setFont (ui (11.5f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (19), juce::Justification::centredLeft, 1);
}

void Theme::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
    drawWell (g, r, c.isMouseOver (true) ? juce::Colour (0xff20252a) : colours::bg0);
    juce::Path arrow;
    auto cx = (float) w - 9.0f, cy = (float) h * 0.5f;
    arrow.addTriangle (cx - 3.0f, cy - 1.5f, cx + 3.0f, cy - 1.5f, cx, cy + 2.0f);
    g.setColour (colours::dim);
    g.fillPath (arrow);
}

void Theme::positionComboBoxText (juce::ComboBox& c, juce::Label& l)
{
    l.setBounds (3, 0, c.getWidth() - 16, c.getHeight());
    l.setFont (getComboBoxFont (c));
    l.setMinimumHorizontalScale (1.0f);
}

void Theme::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (colours::bg1);
    g.setColour (colours::edgeDark);
    g.drawRect (0, 0, w, h);
}

void Theme::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                               bool isHighlighted, bool isTicked, bool, const juce::String& text,
                               const juce::String&, const juce::Drawable*, const juce::Colour*)
{
    if (isSeparator)
    {
        g.setColour (colours::edgeLight);
        g.fillRect (area.reduced (6, 0).withHeight (1).withY (area.getCentreY()));
        return;
    }
    if (isHighlighted && isActive)
    {
        g.setColour (colours::bg2);
        g.fillRect (area);
    }
    if (isTicked)
    {
        g.setColour (colours::accent);
        g.fillRect (area.getX() + 6, area.getCentreY() - 2, 4, 4);
    }
    g.setColour (isActive ? colours::text : colours::faint);
    g.setFont (getPopupMenuFont());
    g.drawText (text, area.withTrimmedLeft (18), juce::Justification::centredLeft);
}

void Theme::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                              juce::Slider::SliderStyle, juce::Slider& s)
{
    auto track = juce::Rectangle<float> ((float) x, (float) y + h * 0.5f - 2.0f, (float) w, 4.0f);
    drawWell (g, track);
    g.setColour (colours::dim);
    g.fillRect (track.withRight (pos).reduced (0.0f, 1.0f).withTrimmedLeft (1.0f));
    auto thumb = juce::Rectangle<float> (6.0f, 12.0f).withCentre ({ pos, (float) y + h * 0.5f });
    drawRaised (g, thumb, s.isMouseOverOrDragging(), false, false);
}

void Theme::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                           int thumbStart, int thumbSize, bool over, bool down)
{
    g.setColour (colours::bg0);
    g.fillRect (x, y, w, h);
    juce::Rectangle<int> thumb = vertical ? juce::Rectangle<int> (x + 2, thumbStart + 1, w - 4, thumbSize - 2)
                                          : juce::Rectangle<int> (thumbStart + 1, y + 2, thumbSize - 2, h - 4);
    g.setColour (down || over ? colours::faint : colours::edgeLight);
    g.fillRect (thumb);
}

void Theme::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    g.fillAll (colours::bg2);
    g.setColour (colours::edgeDark);
    g.drawRect (0, 0, w, h);
    g.setColour (colours::text);
    g.setFont (ui (11.5f));
    g.drawFittedText (text, juce::Rectangle<int> (w, h).reduced (6, 3), juce::Justification::centredLeft, 3);
}

juce::Rectangle<int> Theme::getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (ui (11.5f), text, 0.0f, 0.0f);
    auto w = juce::jmin (320, (int) ga.getBoundingBox (0, -1, true).getWidth() + 14);
    auto h = w >= 320 ? 34 : 20;
    return juce::Rectangle<int> (pos.x - w / 2, pos.y + 14, w, h).constrainedWithin (parent);
}

//==============================================================================
IconButton::IconButton (const juce::String& name, juce::Path p, bool toggles)
    : juce::Button (name), path (std::move (p))
{
    setClickingTogglesState (toggles);
    setTooltip (name);
}

void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat();
    if (! flat)
        Theme::drawRaised (g, r, over && isEnabled(), down, getToggleState());
    else if (over && isEnabled())
    {
        g.setColour (colours::bg2);
        g.fillRect (r);
    }
    auto size = juce::jmin (r.getWidth(), r.getHeight()) - 8.0f;
    auto area = r.withSizeKeepingCentre (size, size);
    auto colour = ! isEnabled() ? colours::faint
                : getToggleState() ? colours::accent
                : over ? colours::text : colours::text.withAlpha (0.8f);
    g.setColour (colour);
    g.fillPath (path, path.getTransformToScaleToFit (area, true));
}
