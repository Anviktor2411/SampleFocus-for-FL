#include "Importer.h"

ImportResult importSample (SampleFocusClient& client, const SampleInfo& fromList,
                           const Settings& settings, const juce::String& query)
{
    ImportResult out;

    SampleInfo info;
    std::unique_ptr<HtmlDocument> page;
    if (auto r = client.fetchSample (fromList.url, info, page); r.failed())
    {
        out.result = r;
        return out;
    }

    // the sample page wins, the list fills gaps
    if (info.tags.isEmpty())     info.tags = fromList.tags;
    if (info.bpm <= 0)           info.bpm = fromList.bpm;
    if (info.key.isEmpty())      info.key = fromList.key;
    if (info.duration <= 0)      info.duration = fromList.duration;

    auto folder = library::subfolder (settings, info, query);
    juce::File part;
    juce::String ext;
    if (auto r = client.downloadAudio (info, *page, folder, part, ext); r.failed())
    {
        out.result = r;
        return out;
    }

    // a credit is spent now, so the file gets logged before anything else can fail
    auto stem = library::buildFileName (info, settings.nameTemplate);
    auto file = library::uniqueFile (folder, stem, ext);
    if (! part.moveFileTo (file))
    {
        out.result = juce::Result::fail ("Downloaded, but couldn't rename " + part.getFileName());
        return out;
    }
    DownloadLog log (settings.folder);
    log.add (info.url, info, file, query);

    if (ext == ".mp3" && settings.convertToWav)
    {
        auto wav = library::uniqueFile (folder, stem, ".wav");
        auto r = library::mp3ToWav (file, wav);
        if (r.wasOk())
        {
            file.deleteFile();
            file = wav;
            log.add (info.url, info, file, query);
        }
        else
            out.notes.add ("kept MP3, " + r.getErrorMessage());
    }

    if (file.hasFileExtension ("wav") && settings.tempoTag)
        if (auto beats = library::loopBeats (info, library::wavDuration (file)); beats > 0)
            if (library::writeAcidChunk (file, info.bpm, beats))
                out.notes.add ("tempo " + info.bpmText() + " BPM");

    out.file = file;
    return out;
}
