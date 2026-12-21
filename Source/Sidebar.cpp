#include "Sidebar.h"

Sidebar::Sidebar()
{
    rebuild();
}

void Sidebar::setFolders (const juce::StringArray& names, int totalDownloads)
{
    if (names == folders && totalDownloads == downloads) return;
    folders = names;
    downloads = totalDownloads;
    rebuild();
    repaint();
}

void Sidebar::rebuild()
{
    items.clear();
    items.push_back ({ Item::header, "Browse" });
    items.push_back ({ Item::results, "Search results" });
    items.push_back ({ Item::header, "Downloads" });
    items.push_back ({ Item::allDownloads, "All downloads", downloads });
    for (auto& f : folders)
        items.push_back ({ Item::folder, f });
    items.push_back ({ Item::header, "Tags" });
    for (auto& t : tags)
        items.push_back ({ Item::tag, t });
}

int Sidebar::itemTop (int index) const
{
    int y = 4 - scroll;
    for (int i = 0; i < index; ++i)
        y += itemHeight (items[(size_t) i]);
    return y;
}

int Sidebar::contentHeight() const
{
    return itemTop ((int) items.size()) + scroll + 6;
}

int Sidebar::itemAt (juce::Point<int> p) const
{
    for (int i = 0; i < (int) items.size(); ++i)
    {
        auto top = itemTop (i);
        if (p.y >= top && p.y < top + itemHeight (items[(size_t) i]))
            return items[(size_t) i].kind == Item::header ? -1 : i;
    }
    return -1;
}

void Sidebar::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg1);
    g.setColour (colours::edgeDark);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());

    for (int i = 0; i < (int) items.size(); ++i)
    {
        auto& it = items[(size_t) i];
        juce::Rectangle<int> r (0, itemTop (i), getWidth() - 1, itemHeight (it));
        if (r.getBottom() < 0 || r.getY() > getHeight()) continue;

        if (it.kind == Item::header)
        {
            g.setFont (Theme::ui (10.5f, true));
            g.setColour (colours::dim);
            g.drawText (it.text, r.withTrimmedLeft (10).withTrimmedTop (8), juce::Justification::centredLeft);
            continue;
        }

        bool isCurrent = (it.kind == Item::results && current == "results")
                      || (it.kind == Item::allDownloads && current == "lib:")
                      || (it.kind == Item::folder && current == "lib:" + it.text)
                      || (it.kind == Item::tag && current == "results" && activeTag == it.text);
        if (isCurrent)
        {
            g.setColour (colours::selected);
            g.fillRect (r);
            g.setColour (colours::accent);
            g.fillRect (r.removeFromLeft (2));
        }
        else if (i == hover)
        {
            g.setColour (colours::bg2.withAlpha (0.6f));
            g.fillRect (r);
        }

        auto text = r.withTrimmedLeft (it.kind == Item::folder ? 44 : it.kind == Item::allDownloads ? 30 : 16).withTrimmedRight (8);
        if (it.kind == Item::folder || it.kind == Item::allDownloads)
        {
            auto icon = icons::folder();
            auto ib = juce::Rectangle<float> (11.0f, 11.0f).withCentre ({ (float) text.getX() - 9.0f, (float) r.getCentreY() });
            g.setColour (colours::faint);
            g.fillPath (icon, icon.getTransformToScaleToFit (ib, true));
            text.removeFromLeft (4);
        }

        g.setFont (Theme::ui (11.5f));
        g.setColour (isCurrent || i == hover ? colours::text : colours::text.withAlpha (0.78f));
        if (it.kind == Item::allDownloads && it.count > 0)
        {
            g.setFont (Theme::mono (10.5f));
            g.setColour (colours::faint);
            g.drawText (juce::String (it.count), text, juce::Justification::centredRight);
            g.setFont (Theme::ui (11.5f));
            g.setColour (isCurrent || i == hover ? colours::text : colours::text.withAlpha (0.78f));
        }
        g.drawText (it.text, text, juce::Justification::centredLeft, true);
    }
}

void Sidebar::resized() { scroll = juce::jlimit (0, juce::jmax (0, contentHeight() - getHeight()), scroll); }

void Sidebar::mouseMove (const juce::MouseEvent& e)
{
    auto h = itemAt (e.getPosition());
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void Sidebar::mouseExit (const juce::MouseEvent&)
{
    hover = -1;
    repaint();
}

void Sidebar::mouseDown (const juce::MouseEvent& e)
{
    auto i = itemAt (e.getPosition());
    if (i < 0) return;
    auto& it = items[(size_t) i];
    switch (it.kind)
    {
        case Item::results:      if (onResults) onResults(); break;
        case Item::tag:          if (onTag) onTag (it.text); break;
        case Item::allDownloads: if (onFolder) onFolder ({}); break;
        case Item::folder:       if (onFolder) onFolder (it.text); break;
        case Item::header:       break;
    }
}

void Sidebar::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    scroll = juce::jlimit (0, juce::jmax (0, contentHeight() - getHeight()), scroll - (int) (w.deltaY * 120.0f));
    repaint();
}
