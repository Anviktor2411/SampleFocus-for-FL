#pragma once

#include "SampleFocusClient.h"
#include "Library.h"

// The whole "get this sample into my folder" step: page, download, rename,
// log, MP3 -> WAV, tempo tag. Runs on a background thread.
struct ImportResult
{
    juce::Result result = juce::Result::ok();
    juce::File file;
    juce::StringArray notes;
};

ImportResult importSample (SampleFocusClient& client, const SampleInfo& fromList,
                           const Settings& settings, const juce::String& query);
