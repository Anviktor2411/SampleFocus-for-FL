#include "Library.h"
#include <juce_data_structures/juce_data_structures.h>
#include <cmath>
#include <algorithm>
#include <cstring>

//==============================================================================
static juce::PropertiesFile::Options settingsOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "SampleFocus for FL";
    o.folderName = "SampleFocus for FL";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    return o;
}

juce::File Settings::defaultFolder()
{
    // userDocumentsDirectory follows OneDrive redirection on Windows
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("Image-Line").getChildFile ("FL Studio").getChildFile ("Audio")
               .getChildFile ("SampleFocus_Imports");
}

Settings Settings::load()
{
    juce::PropertiesFile pf (settingsOptions());
    Settings s;
    auto folder = pf.getValue ("folder");
    s.folder = folder.isNotEmpty() && juce::File::isAbsolutePath (folder) ? juce::File (folder) : defaultFolder();
    s.cookie = pf.getValue ("cookie");
    s.convertToWav = pf.getBoolValue ("convertToWav", true);
    s.tempoTag = pf.getBoolValue ("tempoTag", true);
    s.downloadOnDrag = pf.getBoolValue ("downloadOnDrag", false);
    s.groupBy = pf.getValue ("groupBy", "query");
    s.nameTemplate = pf.getValue ("nameTemplate", s.nameTemplate);
    return s;
}

void Settings::save() const
{
    juce::PropertiesFile pf (settingsOptions());
    pf.setValue ("folder", folder.getFullPathName());
    pf.setValue ("cookie", cookie);
    pf.setValue ("convertToWav", convertToWav);
    pf.setValue ("tempoTag", tempoTag);
    pf.setValue ("downloadOnDrag", downloadOnDrag);
    pf.setValue ("groupBy", groupBy);
    pf.setValue ("nameTemplate", nameTemplate);
    pf.saveIfNeeded();
}

//==============================================================================
DownloadLog::DownloadLog (const juce::File& folder)
    : logFile (folder.getChildFile (".samplefocus-log.json"))
{
    if (logFile.existsAsFile())
        data = juce::JSON::parse (logFile);
    if (! data.isObject())
        data = new juce::DynamicObject();
    if (! data.getProperty ("downloads", {}).isObject())
        data.getDynamicObject()->setProperty ("downloads", new juce::DynamicObject());
    data.getDynamicObject()->setProperty ("version", 1);
}

juce::File DownloadLog::pathFor (const juce::String& url) const
{
    auto entry = data["downloads"][juce::Identifier (sfparse::canonical (url))];
    auto path = entry.getProperty ("path", {}).toString();
    return path.isNotEmpty() && juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
}

bool DownloadLog::contains (const juce::String& url) const
{
    return data["downloads"].getDynamicObject()->hasProperty (sfparse::canonical (url));
}

void DownloadLog::add (const juce::String& url, const SampleInfo& info, const juce::File& file, const juce::String& query)
{
    auto* e = new juce::DynamicObject();
    e->setProperty ("path", file.getFullPathName());
    e->setProperty ("title", info.title);
    e->setProperty ("bpm", info.bpm > 0 ? juce::var (info.bpm) : juce::var());
    e->setProperty ("key", info.key.isNotEmpty() ? juce::var (info.key) : juce::var());
    juce::Array<juce::var> tags;
    for (auto& t : info.tags) tags.add (t);
    e->setProperty ("tags", tags);
    e->setProperty ("category", info.category.isNotEmpty() ? juce::var (info.category) : juce::var());
    e->setProperty ("query", query.isNotEmpty() ? juce::var (query) : juce::var());
    e->setProperty ("downloaded_at", juce::Time::getCurrentTime().toISO8601 (true));
    data["downloads"].getDynamicObject()->setProperty (sfparse::canonical (url), juce::var (e));
    save();
}

std::vector<std::tuple<juce::String, SampleInfo, juce::File>> DownloadLog::entries() const
{
    std::vector<std::tuple<juce::String, SampleInfo, juce::File>> out;
    auto* obj = data["downloads"].getDynamicObject();
    if (obj == nullptr) return out;
    for (auto& p : obj->getProperties())
    {
        auto& e = p.value;
        SampleInfo s;
        s.url = p.name.toString();
        s.slug = sfparse::pathOf (s.url).fromLastOccurrenceOf ("/", false, false);
        s.title = e.getProperty ("title", {}).toString();
        s.bpm = (double) e.getProperty ("bpm", 0.0);
        s.key = e.getProperty ("key", {}).toString();
        s.category = e.getProperty ("category", {}).toString();
        if (auto* tags = e.getProperty ("tags", {}).getArray())
            for (auto& t : *tags) s.tags.add (t.toString());
        auto path = e.getProperty ("path", {}).toString();
        out.emplace_back (s.url, s, juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File());
    }
    return out;
}

void DownloadLog::save() const
{
    logFile.getParentDirectory().createDirectory();
    auto tmp = logFile.getSiblingFile (".samplefocus-log.tmp");
    if (tmp.replaceWithText (juce::JSON::toString (data, false)))
        tmp.moveFileTo (logFile);
}

//==============================================================================
namespace library
{
juce::String safeName (const juce::String& text, int maxLength)
{
    auto s = text.replace (":", " -").replaceCharacters ("/\\\"", "--'")
                 .removeCharacters ("<>|?*");
    juce::String clean;
    for (auto c : s)
        if (c >= 32) clean += juce::String::charToString (c);
    while (clean.contains ("  ")) clean = clean.replace ("  ", " ");
    clean = clean.trim().trimCharactersAtStart (".").trimCharactersAtEnd (" .");
    if (clean.length() > maxLength)
        clean = clean.substring (0, maxLength).trimCharactersAtEnd (" .-");

    static const juce::StringArray reserved { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5",
                                              "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4",
                                              "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" };
    if (reserved.contains (clean.toUpperCase()))
        clean << "_";
    return clean.isEmpty() ? juce::String ("sample") : clean;
}

juce::String buildFileName (const SampleInfo& info, const juce::String& nameTemplate)
{
    juce::StringPairArray v;
    v.set ("title", info.title.isNotEmpty() ? info.title : info.slug);
    v.set ("bpm", info.bpmText());
    v.set ("key", info.keyShort());
    v.set ("author", info.author);
    v.set ("category", info.category);
    v.set ("slug", info.slug);

    juce::StringArray parts;
    for (auto seg : juce::StringArray::fromTokens (nameTemplate.replace (" - ", "\x01"), "\x01", ""))
    {
        bool missing = false;
        auto out = seg;
        for (auto& k : v.getAllKeys())
        {
            auto field = "{" + k + "}";
            if (! seg.contains (field)) continue;
            if (v[k].isEmpty()) missing = true;
            out = out.replace (field, v[k]);
        }
        if (! missing && out.isNotEmpty())
            parts.add (out);
    }
    return safeName (parts.isEmpty() ? info.slug : parts.joinIntoString (" - "));
}

juce::File uniqueFile (const juce::File& folder, const juce::String& stem, const juce::String& ext)
{
    auto f = folder.getChildFile (stem + ext);
    for (int n = 2; f.exists(); ++n)
        f = folder.getChildFile (stem + " (" + juce::String (n) + ")" + ext);
    return f;
}

juce::File subfolder (const Settings& s, const SampleInfo& info, const juce::String& query)
{
    if (s.groupBy == "none")
        return s.folder;
    juce::String name;
    if (s.groupBy == "query" && query.isNotEmpty() && ! query.startsWithIgnoreCase ("http"))
        name = query;
    if (name.isEmpty()) name = info.category;
    if (name.isEmpty() && ! info.tags.isEmpty()) name = info.tags[0];
    if (name.isEmpty()) name = "_direct";
    return s.folder.getChildFile (safeName (name, 60));
}

//==============================================================================
// LAME writes encoder delay and padding into the first (silent) frame. Without
// trimming them a decoded loop starts ~1100 samples late.
struct LameGap { int delay = -1, padding = -1; };

static LameGap readLameGap (const juce::File& mp3)
{
    juce::MemoryBlock mb;
    {
        juce::FileInputStream in (mp3);
        if (! in.openedOk()) return {};
        in.readIntoMemoryBlock (mb, 64 * 1024);
    }
    auto* d = static_cast<const uint8_t*> (mb.getData());
    auto size = (int) mb.getSize();
    int pos = 0;
    if (size > 10 && std::memcmp (d, "ID3", 3) == 0)
        pos = 10 + ((d[6] & 0x7f) << 21 | (d[7] & 0x7f) << 14 | (d[8] & 0x7f) << 7 | (d[9] & 0x7f));
    while (pos + 4 < size && ! (d[pos] == 0xFF && (d[pos + 1] & 0xE0) == 0xE0))
        ++pos;

    for (int i = pos; i < juce::jmin (size - 8, pos + 64); ++i)
    {
        if (std::memcmp (d + i, "Xing", 4) != 0 && std::memcmp (d + i, "Info", 4) != 0)
            continue;
        uint32_t flags = (uint32_t) d[i + 4] << 24 | (uint32_t) d[i + 5] << 16 | (uint32_t) d[i + 6] << 8 | d[i + 7];
        int lame = i + 8;
        if (flags & 1) lame += 4;
        if (flags & 2) lame += 4;
        if (flags & 4) lame += 100;
        if (flags & 8) lame += 4;
        if (lame + 24 > size) return {};
        auto* p = d + lame + 21;
        LameGap g;
        g.delay = (p[0] << 4) | (p[1] >> 4);
        g.padding = ((p[1] & 0x0f) << 8) | p[2];
        return g;
    }
    return {};
}

juce::Result mp3ToWav (const juce::File& mp3, const juce::File& wav)
{
    juce::AudioFormatManager fm;
    fm.registerFormat (new juce::MP3AudioFormat(), true);
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (mp3));
    if (reader == nullptr)
        return juce::Result::fail ("couldn't decode the MP3");

    auto total = reader->lengthInSamples;
    juce::int64 start = 0, end = total;
    auto gap = readLameGap (mp3);
    if (gap.delay >= 0)
    {
        start = gap.delay + 529;     // + the decoder's own delay
        end = juce::jmax (start, total - gap.padding + 529);
        end = juce::jmin (end, total);
    }

    const int channels = (int) juce::jmin (2u, reader->numChannels);
    juce::AudioBuffer<float> buf (channels, (int) (end - start));
    reader->read (&buf, 0, buf.getNumSamples(), start, true, channels > 1);

    auto tmp = wav.getSiblingFile (wav.getFileNameWithoutExtension() + ".converting.wav");
    tmp.deleteFile();
    {
        juce::WavAudioFormat wf;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (tmp);
        if (! static_cast<juce::FileOutputStream*> (stream.get())->openedOk())
            return juce::Result::fail ("can't write " + tmp.getFullPathName());
        auto writer = wf.createWriterFor (stream, juce::AudioFormatWriterOptions{}
                                                      .withSampleRate (reader->sampleRate)
                                                      .withNumChannels (channels)
                                                      .withBitsPerSample (16));
        if (writer == nullptr)
            return juce::Result::fail ("couldn't create the WAV file");
        writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
    }
    if (! tmp.moveFileTo (wav))
        return juce::Result::fail ("couldn't move the WAV into place");
    return juce::Result::ok();
}

struct WavLayout { int rate = 0, blockAlign = 0; juce::int64 dataBytes = 0, riffSize = 0, fileSize = 0; bool hasAcid = false; };

static WavLayout readLayout (const juce::File& f)
{
    WavLayout w;
    juce::FileInputStream in (f);
    if (! in.openedOk()) return w;
    w.fileSize = in.getTotalLength();
    char head[12];
    if (in.read (head, 12) != 12 || std::memcmp (head, "RIFF", 4) != 0 || std::memcmp (head + 8, "WAVE", 4) != 0)
        return {};
    w.riffSize = (juce::int64) juce::ByteOrder::littleEndianInt (head + 4);
    while (! in.isExhausted())
    {
        char id[4];
        if (in.read (id, 4) != 4) break;
        auto len = (juce::int64) (uint32_t) in.readInt();
        auto next = in.getPosition() + len + (len & 1);
        if (std::memcmp (id, "fmt ", 4) == 0)
        {
            in.readShort();                       // format
            in.readShort();                       // channels
            w.rate = in.readInt();
            in.readInt();                         // byte rate
            w.blockAlign = (uint16_t) in.readShort();
        }
        else if (std::memcmp (id, "data", 4) == 0)
            w.dataBytes = juce::jmin (len, w.fileSize - in.getPosition());
        else if (std::memcmp (id, "acid", 4) == 0)
            w.hasAcid = true;
        in.setPosition (next);
    }
    return w;
}

double wavDuration (const juce::File& wav)
{
    auto w = readLayout (wav);
    return w.rate > 0 && w.blockAlign > 0 ? (double) w.dataBytes / (w.rate * w.blockAlign) : 0.0;
}

int loopBeats (const SampleInfo& info, double duration)
{
    for (auto& t : info.tags)
    {
        auto low = t.toLowerCase();
        if (low.contains ("one shot") || low.contains ("one-shot") || low.contains ("oneshot"))
            return 0;
    }
    if (info.bpm <= 0 || duration <= 0)
        return 0;
    auto beats = duration * info.bpm / 60.0;
    auto n = (int) std::round (beats);
    if (n < 2)
        return 0;
    bool taggedLoop = false;
    for (auto& t : info.tags) taggedLoop = taggedLoop || t.containsIgnoreCase ("loop");
    return (taggedLoop || std::abs (beats - n) / n <= 0.04) ? n : 0;
}

bool writeAcidChunk (const juce::File& wav, double bpm, int beats)
{
    auto w = readLayout (wav);
    if (w.rate == 0 || w.hasAcid || (w.riffSize + 8 != w.fileSize && w.riffSize + 8 != w.fileSize - 1))
        return false;

    juce::FileOutputStream out (wav);   // opens at the end
    if (! out.openedOk()) return false;
    if (out.getPosition() & 1) out.writeByte (0);
    out.write ("acid", 4);
    out.writeInt (24);
    out.writeInt (0x04);                 // flags: stretch (a loop that follows tempo)
    out.writeShort (60);                 // root note, not set
    out.writeShort ((short) 0x8000);
    out.writeFloat (0.0f);
    out.writeInt (beats);
    out.writeShort (4);                  // meter 4/4
    out.writeShort (4);
    out.writeFloat ((float) bpm);
    auto end = out.getPosition();
    out.setPosition (4);
    out.writeInt ((int) (end - 8));
    return true;
}

std::vector<float> computePeaks (const juce::AudioBuffer<float>& b, int buckets)
{
    std::vector<float> peaks ((size_t) buckets, 0.0f);
    const int n = b.getNumSamples();
    if (n == 0 || buckets <= 0) return peaks;
    for (int i = 0; i < buckets; ++i)
    {
        const int a = (int) ((juce::int64) n * i / buckets);
        const int e = juce::jmax (a + 1, (int) ((juce::int64) n * (i + 1) / buckets));
        float m = 0.0f;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            m = juce::jmax (m, b.getMagnitude (ch, a, juce::jmin (e, n) - a));
        peaks[(size_t) i] = juce::jmin (1.0f, m);
    }
    // shown normalised, like a sample browser does
    auto top = *std::max_element (peaks.begin(), peaks.end());
    if (top > 0.0001f)
        for (auto& v : peaks) v /= top;
    return peaks;
}

bool isAudioFile (const juce::File& f)
{
    return f.hasFileExtension ("wav;mp3;flac;aif;aiff;ogg");
}

SampleInfo infoFromFileName (const juce::File& f)
{
    SampleInfo s;
    s.url = f.getFullPathName();
    s.slug = f.getFileNameWithoutExtension();
    auto parts = juce::StringArray::fromTokens (f.getFileNameWithoutExtension().replace (" - ", "\x01"), "\x01", "");
    juce::StringArray titleParts;
    for (auto& p : parts)
    {
        auto t = p.trim();
        if (t.endsWithIgnoreCase ("bpm") && t.dropLastCharacters (3).trim().containsOnly ("0123456789."))
            s.bpm = t.dropLastCharacters (3).getDoubleValue();
        else if (auto k = sfparse::parseKey (t); k.isNotEmpty() && titleParts.size() > 0)
            s.key = k;
        else
            titleParts.add (t);
    }
    s.title = titleParts.joinIntoString (" - ");
    return s;
}

std::unique_ptr<juce::AudioBuffer<float>> loadForPreview (const juce::File& f, double& sampleRate, double maxSeconds)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();   // includes MP3 (JUCE_USE_MP3AUDIOFORMAT=1)
    // by content, not extension: preview cache files have none
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (std::make_unique<juce::FileInputStream> (f)));
    if (reader == nullptr || reader->sampleRate <= 0)
        return nullptr;
    sampleRate = reader->sampleRate;
    auto len = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (maxSeconds * reader->sampleRate));
    auto buf = std::make_unique<juce::AudioBuffer<float>> (2, len);
    reader->read (buf.get(), 0, len, 0, true, true);
    if (reader->numChannels == 1)
        buf->copyFrom (1, 0, *buf, 0, 0, len);
    return buf;
}
}

namespace
{
    bool domainMatches (juce::String domain, const juce::String& site)
    {
        domain = domain.trim().trimCharactersAtStart (".").toLowerCase();
        if (domain.startsWith ("#httponly_"))
            domain = domain.substring (10).trimCharactersAtStart (".");
        return domain.isEmpty() || domain == site || domain.endsWith ("." + site) || site.endsWith ("." + domain);
    }

    void addPair (juce::StringArray& names, juce::StringArray& values, const juce::String& n, const juce::String& v)
    {
        auto name = n.trim();
        if (name.isEmpty() || name.containsAnyOf (";=, \t\r\n"))
            return;
        auto value = v.trim().removeCharacters ("\r\n;");
        auto i = names.indexOf (name);
        if (i >= 0) values.set (i, value);
        else { names.add (name); values.add (value); }
    }

    void addJsonCookies (const juce::var& v, const juce::String& site, juce::StringArray& names, juce::StringArray& values)
    {
        if (auto* arr = v.getArray())
        {
            for (auto& item : *arr)
                addJsonCookies (item, site, names, values);
            return;
        }
        if (auto* obj = v.getDynamicObject())
        {
            if (obj->hasProperty ("cookies"))
            {
                addJsonCookies (obj->getProperty ("cookies"), site, names, values);
                return;
            }
            if (obj->hasProperty ("name") && obj->hasProperty ("value"))
            {
                auto domain = obj->getProperty ("domain").toString();
                if (domain.isEmpty()) domain = obj->getProperty ("host").toString();
                if (domainMatches (domain, site))
                    addPair (names, values, obj->getProperty ("name").toString(), obj->getProperty ("value").toString());
            }
        }
    }
}

juce::String library::normaliseCookie (const juce::String& input, const juce::String& siteHost)
{
    auto text = input.trim().trimCharactersAtStart ("\"'").trimCharactersAtEnd ("\"'").trim();
    if (text.isEmpty())
        return {};

    const auto site = siteHost.toLowerCase().trimCharactersAtStart (".").replace ("www.", "");
    juce::StringArray names, values;
    auto join = [&]
    {
        juce::StringArray parts;
        for (int i = 0; i < names.size(); ++i)
            parts.add (names[i] + "=" + values[i]);
        return parts.joinIntoString ("; ");
    };

    // JSON export from a browser extension
    if (text.startsWithChar ('[') || text.startsWithChar ('{'))
    {
        juce::var parsed;
        if (juce::JSON::parse (text, parsed).wasOk())
        {
            addJsonCookies (parsed, site, names, values);
            return join();
        }
    }

    // Netscape cookies.txt: domain, flag, path, secure, expiry, name, value (tab separated)
    auto lines = juce::StringArray::fromLines (text);
    bool netscape = text.contains ("Netscape HTTP Cookie File");
    for (auto& l : lines)
        if (juce::StringArray::fromTokens (l, "\t", "").size() >= 7)
            netscape = true;
    if (netscape)
    {
        for (auto& l : lines)
        {
            auto line = l.trim();
            if (line.isEmpty() || (line.startsWithChar ('#') && ! line.startsWithIgnoreCase ("#HttpOnly_")))
                continue;
            auto f = juce::StringArray::fromTokens (l.trimCharactersAtEnd ("\r"), "\t", "");
            if (f.size() >= 7 && domainMatches (f[0], site))
                addPair (names, values, f[5], f[6]);
        }
        return join();
    }

    // Plain header value, maybe with "Cookie:" in front, maybe across several lines
    for (auto& l : lines)
    {
        auto line = l.trim();
        if (line.startsWithIgnoreCase ("cookie:"))
            line = line.substring (7).trim();
        for (auto& part : juce::StringArray::fromTokens (line, ";", ""))
            if (part.containsChar ('='))
                addPair (names, values, part.upToFirstOccurrenceOf ("=", false, false),
                         part.fromFirstOccurrenceOf ("=", false, false));
    }
    return join();
}

juce::File library::logFile()
{
    return settingsOptions().getDefaultFile().getSiblingFile ("requests.log");
}

void library::logLine (const juce::String& line)
{
    static juce::CriticalSection lock;
    const juce::ScopedLock sl (lock);
    auto f = logFile();
    f.getParentDirectory().createDirectory();
    if (f.getSize() > 400 * 1024)
    {
        auto keep = f.loadFileAsString();
        f.replaceWithText (keep.substring (keep.length() - 200 * 1024).fromFirstOccurrenceOf ("\n", false, false));
    }
    f.appendText (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S  ") + line + "\n", false, false, "\n");
}
