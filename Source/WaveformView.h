#pragma once

#include "PluginProcessor.h"
#include "Theme.h"

// Big waveform of whatever is loaded in the preview player. Click or drag to seek.
class WaveformView : public juce::Component
{
public:
    explicit WaveformView (SampleFocusProcessor& p) : proc (p) {}

    void setCaption (const juce::String& title, const juce::String& details) { caption = title; info = details; repaint(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { seekTo (e.x); }
    void mouseDrag (const juce::MouseEvent& e) override { seekTo (e.x); }

private:
    void seekTo (int x);
    juce::Rectangle<int> waveArea() const { return getLocalBounds().reduced (1).withTrimmedTop (16); }

    SampleFocusProcessor& proc;
    juce::String caption, info;
};
