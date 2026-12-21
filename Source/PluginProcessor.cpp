#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Importer.h"

static constexpr int waveBuckets = 1024;

static juce::File previewCacheFolder()
{
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SampleFocus for FL previews");
}

SampleFocusProcessor::SampleFocusProcessor (bool isInstrument)
    : AudioProcessor (isInstrument
                        ? BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                        : BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      instrument (isInstrument),
      currentSettings (Settings::load()),
      client (clientOptions()),
      mediaClient (clientOptions())
{
    juce::WeakReference<SampleFocusProcessor> warmUp (this);   // creates the weak-ref master on this thread
    juce::ignoreUnused (warmUp);

    client.onStatus = [this] (const juce::String& s)
    {
        post ([s] (SampleFocusProcessor& p) { p.setStatus (s); });
    };

    auto cache = previewCacheFolder();
    cache.createDirectory();
    for (auto& f : cache.findChildFiles (juce::File::findFiles, false))
        if (f.getLastModificationTime() < juce::Time::getCurrentTime() - juce::RelativeTime::days (2))
            f.deleteFile();

    setVolumeDb (volumeDb);
    status = currentSettings.cookie.isEmpty() ? "Add your Sample Focus cookie in Settings to download"
                                              : "Ready";
    jobs.startThread();
    media.startThread();
    refreshLibrary();
}

SampleFocusProcessor::~SampleFocusProcessor()
{
    media.signalThreadShouldExit();
    jobs.signalThreadShouldExit();
    media.stopThread (30000);
    jobs.stopThread (30000);
    transport.setSource (nullptr);
}

SampleFocusClient::Options SampleFocusProcessor::clientOptions() const
{
    SampleFocusClient::Options o;
    o.cookie = currentSettings.cookie;
    if (auto base = juce::SystemStats::getEnvironmentVariable ("SFFL_BASE_URL", {}); base.isNotEmpty())
        o.baseUrl = base.trimCharactersAtEnd ("/");   // only for testing against a local copy of the site
    return o;
}

void SampleFocusProcessor::post (std::function<void (SampleFocusProcessor&)> fn)
{
    juce::WeakReference<SampleFocusProcessor> weak (this);
    juce::MessageManager::callAsync ([weak, fn = std::move (fn)]
    {
        if (auto* p = weak.get())
            fn (*p);
    });
}

void SampleFocusProcessor::setStatus (const juce::String& text, bool error)
{
    status = text;
    statusError = error;
    sendChangeMessage();
}

const Row* SampleFocusProcessor::find (View v, const juce::String& id) const
{
    for (auto& r : rows (v))
        if (r.id == id) return &r;
    return nullptr;
}

Row* SampleFocusProcessor::findMutable (const juce::String& id)
{
    for (auto* list : { &results, &library })
        for (auto& r : *list)
            if (r.id == id) return &r;
    return nullptr;
}

//==============================================================================
void SampleFocusProcessor::search (const juce::String& text)
{
    auto q = text.trim();
    if (q.isEmpty())
        return;

    query = q;
    searching = true;
    const int id = ++searchId;
    setStatus ("Searching \"" + q + "\"");
    auto folder = currentSettings.folder;

    jobs.add ([this, q, id, folder]
    {
        juce::Array<SampleInfo> found;
        auto r = client.search (q, 50, found);

        std::vector<Row> rows;
        DownloadLog log (folder);
        for (auto& s : found)
        {
            Row row;
            row.id = s.url;
            row.info = s;
            auto f = log.pathFor (s.url);
            if (f.existsAsFile()) { row.state = Row::State::done; row.file = f; }
            rows.push_back (row);
        }

        post ([r, rows, id] (SampleFocusProcessor& p)
        {
            if (id != p.searchId) return;
            p.searching = false;
            p.results = rows;
            if (r.failed())          p.setStatus (r.getErrorMessage(), true);
            else if (rows.empty())   p.setStatus ("No results. Try other words, or paste a Sample Focus link");
            else                     p.setStatus ("Ready, " + juce::String ((int) rows.size()) + (rows.size() == 1 ? " result" : " results"));
        });
    });
}

void SampleFocusProcessor::refreshLibrary()
{
    auto folder = currentSettings.folder;
    media.add ([this, folder]
    {
        std::vector<Row> rows;
        juce::StringArray subs;
        std::set<juce::String> seen;

        DownloadLog log (folder);
        for (auto& [url, info, file] : log.entries())
        {
            if (! file.existsAsFile()) continue;
            Row r;
            r.id = "file:" + file.getFullPathName();   // separate from the search result row with the same URL
            r.info = info;
            r.info.duration = file.hasFileExtension ("wav") ? library::wavDuration (file) : 0.0;
            r.state = Row::State::done;
            r.file = file;
            seen.insert (file.getFullPathName());
            rows.push_back (r);
        }

        if (folder.isDirectory())
        {
            for (auto& d : folder.findChildFiles (juce::File::findDirectories, false))
                subs.add (d.getFileName());
            for (auto& f : folder.findChildFiles (juce::File::findFiles, true))
            {
                if (! library::isAudioFile (f) || f.getFileName().startsWithChar ('.') || seen.count (f.getFullPathName()))
                    continue;
                Row r;
                r.id = "file:" + f.getFullPathName();
                r.info = library::infoFromFileName (f);
                r.info.category = f.getParentDirectory() == folder ? juce::String() : f.getParentDirectory().getFileName();
                r.info.duration = f.hasFileExtension ("wav") ? library::wavDuration (f) : 0.0;
                r.state = Row::State::done;
                r.file = f;
                rows.push_back (r);
            }
        }
        subs.sortNatural();
        std::sort (rows.begin(), rows.end(), [] (const Row& a, const Row& b)
                   { return a.file.getLastModificationTime() > b.file.getLastModificationTime(); });

        post ([rows, subs] (SampleFocusProcessor& p)
        {
            p.library = rows;
            p.subfolders = subs;
            p.sendChangeMessage();
        });
    });
}

void SampleFocusProcessor::download (View v, const juce::String& id)
{
    auto* row = findMutable (id);
    if (row == nullptr || v == View::library || row->state == Row::State::working || row->state == Row::State::done)
        return;

    row->state = Row::State::working;
    sendChangeMessage();
    auto info = row->info;
    auto settingsCopy = currentSettings;
    auto q = query;

    jobs.add ([this, info, settingsCopy, q, id]
    {
        auto res = importSample (client, info, settingsCopy, q);
        post ([res, id] (SampleFocusProcessor& p)
        {
            if (auto* r = p.findMutable (id))
            {
                r->state = res.result.wasOk() ? Row::State::done : Row::State::failed;
                if (res.result.wasOk()) r->file = res.file;
            }
            if (res.result.failed())
                p.setStatus (res.result.getErrorMessage(), true);
            else
                p.setStatus ("Saved " + res.file.getFileName()
                             + (res.notes.isEmpty() ? "" : "  (" + res.notes.joinIntoString (", ") + ")"));
            if (res.result.wasOk())
                p.refreshLibrary();
        });
    });
}

//==============================================================================
// Decoding happens on the media thread; the buffer is handed to the message thread.
void SampleFocusProcessor::decodeAndPost (const juce::String& id, const juce::File& file, bool startPlaying, bool forPeaksOnly)
{
    double rate = 0.0;
    std::shared_ptr<juce::AudioBuffer<float>> buffer (library::loadForPreview (file, rate).release());
    Peaks peaks;
    if (buffer != nullptr)
        peaks = std::make_shared<const std::vector<float>> (library::computePeaks (*buffer, waveBuckets));

    post ([id, buffer, rate, peaks, startPlaying, forPeaksOnly] (SampleFocusProcessor& p)
    {
        if (auto* r = p.findMutable (id))
        {
            r->previewLoading = false;
            if (peaks) r->peaks = peaks;
        }
        if (forPeaksOnly)
        {
            p.sendChangeMessage();
            return;
        }
        if (p.loadingId == id) p.loadingId = {};
        if (buffer == nullptr)
        {
            p.setStatus ("Couldn't play that preview", true);
            return;
        }
        p.loadedWave = peaks;
        p.installPreview (id, buffer, rate, startPlaying);
    });
}

void SampleFocusProcessor::installPreview (const juce::String& id, std::shared_ptr<juce::AudioBuffer<float>> buffer,
                                           double rate, bool startPlaying)
{
    transport.stop();
    transport.setSource (nullptr);
    previewSource = std::make_unique<juce::MemoryAudioSource> (*buffer, true, looping);
    transport.setSource (previewSource.get(), 0, nullptr, rate);
    transport.setPosition (0.0);
    loaded = id;
    if (startPlaying)
        transport.start();
    sendChangeMessage();
}

void SampleFocusProcessor::load (View v, const juce::String& id, bool startPlaying)
{
    auto* row = findMutable (id);
    if (row == nullptr)
        return;

    if (loaded == id && previewSource != nullptr)
    {
        if (startPlaying) { transport.setPosition (0.0); transport.start(); }
        sendChangeMessage();
        return;
    }

    transport.stop();
    loadingId = id;
    row->previewLoading = true;
    sendChangeMessage();

    auto info = row->info;
    auto local = row->state == Row::State::done ? row->file : juce::File();
    auto cacheFile = previewCacheFolder().getChildFile (library::safeName (info.slug.isNotEmpty() ? info.slug : "x") + ".preview");
    juce::ignoreUnused (v);

    auto fetchAndDecode = [this, id, startPlaying, cacheFile] (juce::String previewUrl)
    {
        media.add ([this, id, startPlaying, cacheFile, previewUrl]
        {
            if (! cacheFile.existsAsFile())
                if (auto r = mediaClient.fetchPreview (previewUrl, cacheFile); r.failed())
                {
                    post ([id, r] (SampleFocusProcessor& p)
                    {
                        if (auto* failedRow = p.findMutable (id)) failedRow->previewLoading = false;
                        if (p.loadingId == id) p.loadingId = {};
                        p.setStatus (r.getErrorMessage(), true);
                    });
                    return;
                }
            decodeAndPost (id, cacheFile, startPlaying, false);
        });
    };

    if (local.existsAsFile())
        media.add ([this, id, local, startPlaying] { decodeAndPost (id, local, startPlaying, false); });
    else if (cacheFile.existsAsFile() || info.previewUrl.isNotEmpty())
        fetchAndDecode (info.previewUrl);
    else
        jobs.add ([this, info, id, fetchAndDecode]
        {
            SampleInfo page;
            std::unique_ptr<HtmlDocument> doc;
            auto r = client.fetchSample (info.url, page, doc);
            post ([r, page, id, fetchAndDecode] (SampleFocusProcessor& p)
            {
                if (auto* target = p.findMutable (id))
                {
                    if (r.wasOk() && page.previewUrl.isNotEmpty())
                    {
                        target->info.previewUrl = page.previewUrl;
                        fetchAndDecode (page.previewUrl);
                        return;
                    }
                    target->previewLoading = false;
                }
                if (p.loadingId == id) p.loadingId = {};
                p.setStatus (r.failed() ? r.getErrorMessage() : "This sample has no preview", true);
            });
        });
}

void SampleFocusProcessor::requestPeaks (View, const juce::String& id)
{
    auto* row = findMutable (id);
    if (row == nullptr || row->peaks != nullptr || row->peaksRequested)
        return;
    auto local = row->state == Row::State::done ? row->file : juce::File();
    auto previewUrl = row->info.previewUrl;
    if (! local.existsAsFile() && previewUrl.isEmpty())
        return;   // would need a page request to the site; only done when you press play
    row->peaksRequested = true;

    auto cacheFile = previewCacheFolder().getChildFile (library::safeName (row->info.slug.isNotEmpty() ? row->info.slug : "x") + ".preview");
    media.add ([this, id, local, previewUrl, cacheFile]
    {
        auto file = local;
        if (! file.existsAsFile())
        {
            if (! cacheFile.existsAsFile() && mediaClient.fetchPreview (previewUrl, cacheFile).failed())
                return;
            file = cacheFile;
            juce::Thread::sleep (150);   // be gentle with the CDN
        }
        decodeAndPost (id, file, false, true);
    });
}

void SampleFocusProcessor::play()
{
    if (previewSource == nullptr) return;
    if (! looping && transport.hasStreamFinished())
        transport.setPosition (0.0);
    transport.start();
    sendChangeMessage();
}

void SampleFocusProcessor::pause()
{
    transport.stop();
    sendChangeMessage();
}

void SampleFocusProcessor::stop()
{
    transport.stop();
    transport.setPosition (0.0);
    sendChangeMessage();
}

void SampleFocusProcessor::seek (double fraction)
{
    if (previewSource == nullptr) return;
    transport.setPosition (juce::jlimit (0.0, 1.0, fraction) * transport.getLengthInSeconds());
}

void SampleFocusProcessor::setLooping (bool shouldLoop)
{
    looping = shouldLoop;
    if (previewSource != nullptr)
        previewSource->setLooping (shouldLoop);
    sendChangeMessage();
}

double SampleFocusProcessor::position() const
{
    auto len = transport.getLengthInSeconds();
    return len > 0.0 ? std::fmod (transport.getCurrentPosition(), len) / len : 0.0;
}

void SampleFocusProcessor::checkLogin()
{
    setStatus ("Checking login");
    jobs.add ([this]
    {
        int state = -1;
        auto r = client.checkLogin (state);
        post ([r, state] (SampleFocusProcessor& p)
        {
            if (r.failed())          p.setStatus (r.getErrorMessage(), true);
            else if (state == 1)     p.setStatus ("Logged in, downloads use your account");
            else if (state == 0)     p.setStatus ("Sample Focus sees you as logged out, copy a fresh cookie", true);
            else                     p.setStatus ("Couldn't tell if you're logged in, try a download");
        });
    });
}

void SampleFocusProcessor::applySettings (const Settings& s)
{
    auto folderChanged = s.folder != currentSettings.folder;
    currentSettings = s;
    currentSettings.save();
    auto opts = clientOptions();
    jobs.add ([this, opts] { client.setOptions (opts); });
    media.add ([this, opts] { mediaClient.setOptions (opts); });
    if (folderChanged)
        refreshLibrary();
    setStatus ("Settings saved");
}

//==============================================================================
void SampleFocusProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    scratch.setSize (2, juce::jmax (512, samplesPerBlock));
    transport.prepareToPlay (samplesPerBlock, sampleRate);
    prepared = true;
}

void SampleFocusProcessor::releaseResources()
{
    prepared = false;
    transport.releaseResources();
}

bool SampleFocusProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return instrument || layouts.getMainInputChannelSet() == out;
}

void SampleFocusProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    if (instrument)
        buffer.clear();
    if (! prepared)
        return;

    const float g = gain.load();
    float peak = 0.0f;
    const int total = buffer.getNumSamples();
    for (int pos = 0; pos < total;)
    {
        const int n = juce::jmin (total - pos, scratch.getNumSamples());
        scratch.clear (0, n);
        juce::AudioSourceChannelInfo info (&scratch, 0, n);
        transport.getNextAudioBlock (info);
        scratch.applyGain (0, n, g);
        peak = juce::jmax (peak, scratch.getMagnitude (0, n));
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.addFrom (ch, pos, scratch, juce::jmin (ch, 1), 0, n);
        pos += n;
    }
    if (peak > meter.load())
        meter = peak;
}

juce::AudioProcessorEditor* SampleFocusProcessor::createEditor()
{
    return new SampleFocusEditor (*this);
}

void SampleFocusProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree state ("SampleFocusForFL");
    state.setProperty ("query", query, nullptr);
    state.setProperty ("autoPreview", autoPreview, nullptr);
    state.setProperty ("loop", looping, nullptr);
    state.setProperty ("volume", volumeDb, nullptr);
    juce::MemoryOutputStream out (dest, false);
    state.writeToStream (out);
}

void SampleFocusProcessor::setStateInformation (const void* data, int size)
{
    auto state = juce::ValueTree::readFromData (data, (size_t) size);
    if (! state.isValid()) return;
    query = state.getProperty ("query").toString();
    autoPreview = state.getProperty ("autoPreview", true);
    looping = state.getProperty ("loop", false);
    setVolumeDb ((float) state.getProperty ("volume", -3.0));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SampleFocusProcessor (JucePlugin_IsSynth != 0);
}
