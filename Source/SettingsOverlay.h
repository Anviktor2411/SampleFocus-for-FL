#pragma once

#include "PluginProcessor.h"
#include "Theme.h"

// Modal settings panel over the browser. Esc or a click outside closes it.
class SettingsOverlay : public juce::Component
{
public:
    explicit SettingsOverlay (SampleFocusProcessor&);

    void open();
    void close();
    std::function<void()> onClosed;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    juce::Rectangle<int> panel() const { return getLocalBounds().withSizeKeepingCentre (juce::jmin (560, getWidth() - 40), 316); }
    Settings collect() const;
    void label (juce::Label& l, const juce::String& text);

    SampleFocusProcessor& proc;
    juce::Label folderLabel, groupLabel, nameLabel, cookieLabel, help;
    juce::TextEditor folder, nameTemplate, cookie;
    juce::ComboBox groupBy;
    juce::ToggleButton convert { "Convert MP3 to WAV" }, tempo { "Write tempo into WAV loops" },
                       dragDownload { "Download when I drag a row that isn't downloaded yet (uses a credit)" };
    juce::TextButton browse { "Browse" }, showCookie { "Show" }, loadCookie { "Load file" }, checkLogin { "Check login" }, showLog { "Show log" },
                     save { "Save" }, cancel { "Cancel" };
    IconButton closeButton { "Close", juce::Path() };
    std::unique_ptr<juce::FileChooser> chooser;
};
