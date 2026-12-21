#include "WaveformView.h"

static juce::String clock (double seconds)
{
    auto t = juce::jmax (0.0, seconds);
    auto m = (int) t / 60;
    auto s = t - m * 60;
    return juce::String (m) + ":" + juce::String (s, 2).paddedLeft ('0', 5);
}

void WaveformView::paint (juce::Graphics& g)
{
    Theme::drawWell (g, getLocalBounds().toFloat());

    auto top = getLocalBounds().reduced (6, 1).removeFromTop (16);
    auto len = proc.lengthSeconds();
    auto pos = proc.position();

    g.setFont (Theme::mono (11.0f));
    g.setColour (colours::dim);
    auto times = len > 0 ? clock (pos * len) + " / " + clock (len) : juce::String ("-:--.-- / -:--.--");
    g.drawText (times, top, juce::Justification::centredRight);

    g.setFont (Theme::ui (11.5f));
    g.setColour (colours::text);
    auto timesW = 120;
    auto capArea = top.withTrimmedRight (timesW);
    g.drawText (caption, capArea, juce::Justification::centredLeft, true);
    if (info.isNotEmpty())
    {
        auto w = juce::GlyphArrangement::getStringWidthInt (Theme::ui (11.5f), caption) + 12;
        g.setFont (Theme::mono (11.0f));
        g.setColour (colours::dim);
        g.drawText (info, capArea.withTrimmedLeft (w), juce::Justification::centredLeft, true);
    }

    auto area = waveArea().toFloat().reduced (4.0f, 3.0f);
    g.setColour (colours::edgeLight.withAlpha (0.35f));
    g.fillRect (area.getX(), area.getCentreY(), area.getWidth(), 1.0f);

    auto peaks = proc.loadedPeaks();
    if (proc.isLoading())
    {
        g.setColour (colours::faint);
        g.setFont (Theme::ui (11.5f));
        g.drawText ("Loading preview...", area, juce::Justification::centred);
        return;
    }
    if (peaks == nullptr || peaks->empty())
    {
        g.setColour (colours::faint);
        g.setFont (Theme::ui (11.5f));
        g.drawText ("Select a sample to see it here", area, juce::Justification::centred);
        return;
    }

    const auto& p = *peaks;
    const int cols = (int) area.getWidth();
    const float playX = area.getX() + (float) pos * area.getWidth();
    for (int i = 0; i < cols; ++i)
    {
        const size_t a = p.size() * (size_t) i / (size_t) cols;
        const size_t b = juce::jmax (a + 1, p.size() * (size_t) (i + 1) / (size_t) cols);
        float m = 0.0f;
        for (size_t k = a; k < b && k < p.size(); ++k) m = juce::jmax (m, p[k]);
        auto h = juce::jmax (1.0f, m * area.getHeight());
        auto x = area.getX() + (float) i;
        g.setColour (x < playX ? colours::accent : juce::Colour (0xff7a8895));
        g.fillRect (x, area.getCentreY() - h * 0.5f, 1.0f, h);
    }

    if (proc.isLooping())
    {
        g.setColour (colours::accent.withAlpha (0.5f));
        g.fillRect (area.getX(), area.getY() - 2.0f, area.getWidth(), 2.0f);
    }

    g.setColour (colours::text);
    g.fillRect (playX, area.getY(), 1.0f, area.getHeight());
}

void WaveformView::seekTo (int x)
{
    auto area = waveArea().toFloat().reduced (4.0f, 3.0f);
    if (area.getWidth() > 0 && proc.loadedPeaks() != nullptr)
    {
        proc.seek (((float) x - area.getX()) / area.getWidth());
        repaint();
    }
}
