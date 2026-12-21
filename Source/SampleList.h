#pragma once

#include "PluginProcessor.h"
#include "Theme.h"

struct Filters
{
    enum Type { allTypes, loops, oneShots };
    enum Sort { relevance, name, bpm, length, newest };
    int type = allTypes;
    double bpmMin = 0.0, bpmMax = 0.0;      // 0 = no limit
    juce::String keyNote;                   // "F#", empty = any
    int sort = relevance;
    juce::String folder;                    // library only: subfolder, empty = all
};

struct Columns
{
    juce::Rectangle<int> play, name, wave, bpm, key, length, action;
    static Columns forWidth (int width, int height);
};

class SampleList : public juce::Component,
                   private juce::ListBoxModel
{
public:
    explicit SampleList (SampleFocusProcessor&);
    ~SampleList() override;

    void setView (View v);
    View view() const noexcept                  { return currentView; }
    void setFilters (const Filters& f)          { filters = f; refresh(); }
    const Filters& getFilters() const noexcept  { return filters; }
    void refresh();
    void repaintRows()                          { list.repaint(); }

    juce::String selectedId() const;
    void selectId (const juce::String& id, bool notify);
    void grabListFocus()                        { list.grabKeyboardFocus(); }
    int count() const noexcept                  { return (int) ids.size(); }

    std::function<void (const juce::String&)> onSelect, onPlay, onDownload;

    void paint (juce::Graphics&) override;
    void resized() override;

    SampleFocusProcessor& proc;

private:
    class Row;
    class Header;

    int getNumRows() override                   { return (int) ids.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}
    juce::Component* refreshComponentForRow (int row, bool selected, juce::Component* existing) override;
    void selectedRowsChanged (int lastRowSelected) override;
    bool passes (const ::Row& r) const;

    View currentView = View::results;
    Filters filters;
    std::vector<juce::String> ids;
    juce::ListBox list;
    std::unique_ptr<Header> header;
    juce::Label emptyText;
    bool notifySelection = true;
};
