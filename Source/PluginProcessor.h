#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <deque>
#include <set>
#include "SampleFocusClient.h"
#include "Library.h"

// Runs jobs one at a time, off the audio and UI threads.
class JobThread : public juce::Thread
{
public:
    explicit JobThread (const juce::String& name) : juce::Thread (name) {}
    ~JobThread() override { stopThread (30000); }

    void add (std::function<void()> job)
    {
        { const juce::ScopedLock sl (lock); jobs.push_back (std::move (job)); }
        wake.signal();
    }

    void clearPending() { const juce::ScopedLock sl (lock); jobs.clear(); }

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            std::function<void()> job;
            {
                const juce::ScopedLock sl (lock);
                if (! jobs.empty()) { job = std::move (jobs.front()); jobs.pop_front(); }
            }
            if (job) job();
            else     wake.wait (250);
        }
    }

    juce::CriticalSection lock;
    std::deque<std::function<void()>> jobs;
    juce::WaitableEvent wake;
};

using Peaks = std::shared_ptr<const std::vector<float>>;

struct Row
{
    juce::String id;                 // sample URL for search results, "file:<path>" for downloads
    SampleInfo info;
    enum class State { none, working, done, failed } state = State::none;
    juce::File file;                 // the downloaded file
    Peaks peaks;
    bool previewLoading = false;
    bool peaksRequested = false;
};

enum class View { results, library };

class SampleFocusProcessor : public juce::AudioProcessor,
                             public juce::ChangeBroadcaster
{
public:
    explicit SampleFocusProcessor (bool isInstrument);
    ~SampleFocusProcessor() override;

    // ---- message thread only ----
    const std::vector<Row>& rows (View v) const noexcept { return v == View::library ? library : results; }
    const Row* find (View v, const juce::String& id) const;
    juce::String statusText() const                 { return status; }
    bool statusIsError() const noexcept             { return statusError; }
    bool isSearching() const noexcept               { return searching; }
    juce::String lastQuery() const                  { return query; }
    const Settings& settings() const noexcept       { return currentSettings; }
    juce::StringArray librarySubfolders() const     { return subfolders; }

    void search (const juce::String& text);
    void refreshLibrary();
    void download (View v, const juce::String& id);
    void requestPeaks (View v, const juce::String& id);
    void checkLogin();
    void applySettings (const Settings&);

    // preview transport
    void load (View v, const juce::String& id, bool startPlaying);
    void play();
    void pause();
    void stop();
    void seek (double fraction);
    void setLooping (bool);
    bool isLooping() const noexcept                 { return looping; }
    bool isPlaying() const                          { return transport.isPlaying(); }
    double position() const;                        // 0..1
    double lengthSeconds() const                    { return transport.getLengthInSeconds(); }
    juce::String loadedId() const                   { return loaded; }
    bool isLoading() const noexcept                 { return loadingId.isNotEmpty(); }
    Peaks loadedPeaks() const                       { return loadedWave; }
    void setVolumeDb (float db)                     { gain = juce::Decibels::decibelsToGain (db, -60.0f); volumeDb = db; }
    float getVolumeDb() const noexcept              { return volumeDb; }
    float takeMeterPeak()                           { return meter.exchange (0.0f); }
    bool autoPreview = true;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }
    const juce::String getName() const override         { return JucePlugin_Name; }
    bool acceptsMidi() const override                   { return instrument; }
    bool producesMidi() const override                  { return false; }
    bool isMidiEffect() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 0.0; }
    int getNumPrograms() override                       { return 1; }
    int getCurrentProgram() override                    { return 0; }
    void setCurrentProgram (int) override               {}
    const juce::String getProgramName (int) override    { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    void setStatus (const juce::String& text, bool error = false);
    void post (std::function<void (SampleFocusProcessor&)> fn);
    SampleFocusClient::Options clientOptions() const;
    Row* findMutable (const juce::String& id);
    void decodeAndPost (const juce::String& id, const juce::File& file, bool startPlaying, bool forPeaksOnly);
    void installPreview (const juce::String& id, std::shared_ptr<juce::AudioBuffer<float>>, double rate, bool startPlaying);

    const bool instrument;
    Settings currentSettings;
    SampleFocusClient client, mediaClient;   // site requests / CDN previews
    JobThread jobs { "SampleFocus jobs" }, media { "SampleFocus previews" };

    std::vector<Row> results, library;
    juce::StringArray subfolders;
    juce::String status, query, loaded, loadingId;
    bool statusError = false, searching = false, looping = false;
    int searchId = 0;
    Peaks loadedWave;

    juce::AudioTransportSource transport;
    std::unique_ptr<juce::MemoryAudioSource> previewSource;
    juce::AudioBuffer<float> scratch;
    std::atomic<bool> prepared { false };
    std::atomic<float> gain { 0.7f }, meter { 0.0f };
    float volumeDb = -3.0f;

    JUCE_DECLARE_WEAK_REFERENCEABLE (SampleFocusProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleFocusProcessor)
};
