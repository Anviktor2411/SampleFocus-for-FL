#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include "SampleFocusParser.h"
#include <tuple>
#include <vector>

struct Settings
{
    juce::File folder;
    juce::String cookie;
    bool convertToWav = true;
    bool tempoTag = true;
    bool downloadOnDrag = false;                 // dragging a row that isn't downloaded yet downloads it
    juce::String groupBy { "query" };            // query | category | none
    juce::String nameTemplate { "{title} - {bpm}BPM - {key}" };

    static juce::File defaultFolder();
    static Settings load();
    void save() const;
};

// Same log file the sfimport command line tool uses, so both skip each other's downloads.
class DownloadLog
{
public:
    explicit DownloadLog (const juce::File& folder);
    juce::File pathFor (const juce::String& url) const;     // {} if not downloaded
    bool contains (const juce::String& url) const;
    void add (const juce::String& url, const SampleInfo& info, const juce::File& file, const juce::String& query);
    // every entry as (url, info, file)
    std::vector<std::tuple<juce::String, SampleInfo, juce::File>> entries() const;

private:
    juce::File logFile;
    juce::var data;
    void save() const;
};

namespace library
{
    /** requests.log next to the settings file: what the plugin asked Sample Focus and what came back.
        Never holds cookies. Kept small (last ~200 KB). */
    juce::File logFile();
    void logLine (const juce::String& line);

    /** Turns whatever the user pasted or exported into a Cookie header value for samplefocus.com:
        a raw header ("a=1; b=2", "Cookie: ..."), a Netscape cookies.txt, or a JSON export
        (array of {name, value, domain} or {"cookies": [...]}) from a browser extension.
        Cookies for other sites are dropped. Returns an empty string when nothing usable is found. */
    juce::String normaliseCookie (const juce::String& input, const juce::String& siteHost = "samplefocus.com");

    juce::String safeName (const juce::String& text, int maxLength = 100);
    juce::String buildFileName (const SampleInfo& info, const juce::String& nameTemplate);
    juce::File uniqueFile (const juce::File& folder, const juce::String& stem, const juce::String& ext);
    juce::File subfolder (const Settings& s, const SampleInfo& info, const juce::String& query);

    // MP3 -> 16-bit WAV, with the encoder's padding at the start trimmed so loops stay on the grid
    juce::Result mp3ToWav (const juce::File& mp3, const juce::File& wav);
    double wavDuration (const juce::File& wav);
    int loopBeats (const SampleInfo& info, double duration);     // 0 = not a loop
    bool writeAcidChunk (const juce::File& wav, double bpm, int beats);

    // whole file into memory for preview, at most maxSeconds
    // loudest absolute value per bucket, scaled so the loudest bucket is 1
    std::vector<float> computePeaks (const juce::AudioBuffer<float>& buffer, int buckets);
    // best guess from a file name like "Name - 128BPM - Fmin.wav"
    SampleInfo infoFromFileName (const juce::File& f);
    bool isAudioFile (const juce::File& f);

    std::unique_ptr<juce::AudioBuffer<float>> loadForPreview (const juce::File& f, double& sampleRate, double maxSeconds = 90.0);
}
