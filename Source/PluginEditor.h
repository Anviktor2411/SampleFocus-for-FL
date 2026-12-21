#pragma once

#include "PluginProcessor.h"
#include "Theme.h"
#include "SampleList.h"
#include "Sidebar.h"
#include "WaveformView.h"
#include "SettingsOverlay.h"

// Drag source for the selected downloaded file.
class DragChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<juce::File()> fileToDrag;
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override    { dragging = false; }
    void setActive (bool a) { if (a != active) { active = a; setMouseCursor (a ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); repaint(); } }

private:
    bool active = false, dragging = false;
};

class LevelMeter : public juce::Component
{
public:
    void push (float peak) { level = juce::jmax (peak, level * 0.82f); repaint(); }
    void paint (juce::Graphics&) override;
private:
    float level = 0.0f;
};

class SampleFocusEditor : public juce::AudioProcessorEditor,
                          public juce::FileDragAndDropTarget,
                          public juce::TextDragAndDropTarget,
                          private juce::ChangeListener,
                          private juce::Timer
{
public:
    explicit SampleFocusEditor (SampleFocusProcessor&);
    ~SampleFocusEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void paintOverChildren (juce::Graphics&) override;

    // drop a Sample Focus link (from the browser's address bar, or a .url shortcut) onto the window
    bool isInterestedInTextDrag (const juce::String& text) override;
    void textDropped (const juce::String& text, int, int) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void textDragEnter (const juce::String&, int, int) override   { dropHover = true; repaint(); }
    void textDragExit (const juce::String&) override              { dropHover = false; repaint(); }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override         { dropHover = false; repaint(); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void runSearch (const juce::String& text);
    void select (const juce::String& id);
    void togglePlay (const juce::String& id);
    void showResults();
    void showLibrary (const juce::String& folder);
    void applyFilters();
    void updateDock();
    const Row* selectedRow() const;

    SampleFocusProcessor& proc;
    Theme theme;

    // top bar
    IconButton sidebarButton { "Show or hide the sidebar", icons::sidebar(), true };
    IconButton searchIcon { "Search", icons::search() };
    juce::TextEditor searchBox;
    juce::ComboBox typeBox, bpmBox, keyBox, sortBox;
    IconButton libraryButton { "Downloads", icons::library(), true },
               refreshButton { "Refresh", icons::refresh() },
               settingsButton { "Settings", icons::gear() };

    Sidebar sidebar;
    SampleList list;

    // dock
    WaveformView waveform;
    IconButton playButton { "Play / pause (Space)", icons::play() },
               stopButton { "Stop", icons::stop() },
               loopButton { "Loop", icons::loop(), true },
               autoButton { "Auto-preview: play when a row is selected", icons::autoPlay(), true };
    juce::Slider volume;
    LevelMeter meter;
    juce::Label statusLabel;
    juce::TextButton downloadButton { "Download" }, revealButton { "Reveal" };
    DragChip dragChip;

    SettingsOverlay settingsOverlay;
    juce::TooltipWindow tooltips { this, 500 };

    juce::String selected;
    bool showSidebar = true;
    int frame = 0;
    bool dropHover = false;
};
