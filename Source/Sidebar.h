#pragma once

#include "Theme.h"

// Left column: quick tags that run a search, and the download folder's subfolders.
class Sidebar : public juce::Component
{
public:
    Sidebar();

    void setFolders (const juce::StringArray& names, int totalDownloads);
    // what's highlighted: "results", "lib:" (all downloads) or "lib:<folder>"
    void setCurrent (const juce::String& key)   { current = key; repaint(); }
    void setActiveTag (const juce::String& tag) { activeTag = tag; repaint(); }

    std::function<void (const juce::String& tag)> onTag;
    std::function<void()> onResults;
    std::function<void (const juce::String& folder)> onFolder;   // "" = all downloads

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    struct Item { enum Kind { header, results, tag, allDownloads, folder } kind; juce::String text; int count = 0; };
    std::vector<Item> items;
    void rebuild();
    int itemAt (juce::Point<int>) const;
    int itemTop (int index) const;
    int itemHeight (const Item& i) const { return i.kind == Item::header ? 26 : 20; }
    int contentHeight() const;

    juce::StringArray tags { "Kick", "Snare", "Clap", "Hi-Hat", "Percussion", "808", "Bass", "Synth",
                             "Lead", "Pad", "Chords", "Pluck", "FX", "Riser", "Vocals", "Drum Loop", "Melody" };
    juce::StringArray folders;
    int downloads = 0;
    juce::String current { "results" }, activeTag;
    int hover = -1, scroll = 0;
};
