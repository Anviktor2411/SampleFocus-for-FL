// sf_tests            parser / naming / robots / WAV checks, no network
// sf_tests --e2e BASE_URL OUT_DIR "query"    search + download everything found (local test site only)
// sf_tests --mp3 IN.mp3 OUT.wav              run the MP3 -> WAV conversion

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include "Importer.h"

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { ++failures; std::cout << "FAIL line " << __LINE__ << ": " #cond << std::endl; } } while (0)
#define CHECK_EQ(a, b) do { auto va = (a); auto vb = (b); if (! juce::exactlyEqual (va, vb)) { ++failures; \
    std::cout << "FAIL line " << __LINE__ << ": " #a " == " #b "  (got '" << juce::String (va) << "' vs '" << juce::String (vb) << "')" << std::endl; } } while (0)

static const char* listingHtml = R"(<html><body><a href="/users/sign_in">Log In</a>
<div class=grid>
<div class="sample-card"><a href="/samples/dark-techno-loop"><img alt="Dark Techno Loop - Rumble waveform"></a>
  <div><a href="/samples/dark-techno-loop">Dark Techno Loop - Rumble</a></div>
  <ul><li><a href="/tag/dark">Dark</a></li><li><a href="/tag/loop">Loop</a></li></ul>
  <ul><li>128bpm</li><li>F minor</li><li>3.8s</li></ul><span>12</span><span>By</span><a href="/users/bob">bob</a>
  <audio src="https://cdn.example.net/previews/dark.mp3"></audio></div>
<a href="/samples/wrap-one"><img alt="Wrapped One waveform"><div>Wrapped One</div><ul><li>Pad</li></ul><ul><li>140bpm</li><li>C&#9839; minor</li><li>8.0s</li></ul></a>
<a href="/samples/new">Upload</a>
<a rel="next" href="/search?search=x&amp;page=2">Next</a>
</div></body></html>)";

static const char* sampleHtml = R"(<!doctype html><html><head><meta name="csrf-token" content="tok123">
<meta property="og:title" content="Thumpy Kick - Slap | Sample Focus"><meta property="og:audio" content="https://cdn.example.net/p/thumpy.mp3">
<script>var x = "<a href='/samples/fake'>";</script></head><body>
<a href="/users/me">me</a><a data-method="delete" href="/users/sign_out">Log Out</a>
<a href="/categories">Samples</a> &gt; <a href="/categories/drums">Drums</a> &gt; <a href="/categories/kicks">Kicks</a>
<h1>Thumpy Kick - Slap</h1><span>By</span><a href="/users/srph">SRPHMSnds</a><!-- comment 99bpm -->
<div>4</div><div>0.4s</div><div>130bpm</div><div>F</div><div>194 plays</div><div>11 downloads</div>
<a class="btn" data-method="post" href="/samples/thumpy-kick-slap/download">Download</a>
<a href="/tag/aggressive">Aggressive</a><a href="/tag/kick">Kick</a>
<div class="related"><a href="/samples/thumpy-kick-chubby">Thumpy Kick - Chubby</a>
<a href="/samples/thumpy-kick-chubby/download">Download</a><div>140bpm</div><div>A minor</div></div></body></html>)";

static void unitTests()
{
   #ifdef SF_FIXTURES
    {   // real search page layout (React on Rails JSON), trimmed
        HtmlDocument doc (juce::File (SF_FIXTURES).getChildFile ("search-react.html").loadFileAsString());
        auto list = sfparse::parseListing (doc, "https://samplefocus.com/samples?search=DNB", "https://samplefocus.com");
        CHECK_EQ (list.size(), 4);
        if (list.size() == 4)
        {
            CHECK_EQ (list[0].slug, juce::String ("light-dnb-drums"));
            CHECK_EQ (list[0].title, juce::String ("Light DnB Drums"));
            CHECK_EQ (list[0].url, juce::String ("https://samplefocus.com/samples/light-dnb-drums"));
            CHECK_EQ (list[0].bpmText(), juce::String ("174"));
            CHECK_EQ (list[0].key, juce::String());
            CHECK_EQ (list[0].category, juce::String ("breakbeat"));
            CHECK (list[0].previewUrl.startsWith ("https://d9olupt5igjta.cloudfront.net/"));
            CHECK (list[0].duration > 11.0 && list[0].duration < 11.1);
            CHECK_EQ (list[3].keyShort(), juce::String ("Gmin"));
            CHECK_EQ (list[3].title, juce::String ("Liquid DnB Drums"));
        }
        CHECK_EQ (sfparse::nextPageUrl (doc, "https://samplefocus.com/samples?search=DNB"),
                  juce::String ("https://samplefocus.com/samples?page=2&search=DNB&search_id=231911046"));
    }
   #endif

    const juce::String base = "https://samplefocus.com";

    CHECK_EQ (sfparse::parseKey ("F# minor"), juce::String ("F# minor"));
    CHECK_EQ (sfparse::parseKey ("Bbm"), juce::String ("Bb minor"));
    CHECK_EQ (sfparse::parseKey ("Dmaj"), juce::String ("D major"));
    CHECK_EQ (sfparse::parseKey ("F"), juce::String ("F"));
    CHECK (sfparse::parseKey ("By").isEmpty());
    CHECK (sfparse::parseKey ("bob").isEmpty());
    CHECK_EQ (sfparse::parseBpm ("128bpm"), 128.0);
    CHECK_EQ (sfparse::parseDuration ("0.4s"), 0.4);
    CHECK_EQ (sfparse::resolve ("https://samplefocus.com/search?search=x", "/samples/a"), juce::String ("https://samplefocus.com/samples/a"));
    CHECK_EQ (sfparse::resolve ("https://samplefocus.com/a/b", "c"), juce::String ("https://samplefocus.com/a/c"));
    CHECK_EQ (sfparse::resolve ("https://samplefocus.com/a", "//cdn.x.net/f.mp3"), juce::String ("https://cdn.x.net/f.mp3"));
    CHECK_EQ (sfparse::canonical ("https://SampleFocus.com/samples/x/?a=1#b"), juce::String ("https://samplefocus.com/samples/x"));
    CHECK_EQ (sfparse::sampleSlug ("https://www.samplefocus.com/samples/kick-1", base), juce::String ("kick-1"));
    CHECK (sfparse::sampleSlug ("https://samplefocus.com/samples/new", base).isEmpty());
    CHECK (sfparse::sampleSlug ("https://evil.com/samples/kick", base).isEmpty());

    {
        HtmlDocument doc (listingHtml);
        auto list = sfparse::parseListing (doc, base + "/search?search=x", base);
        CHECK_EQ (list.size(), 2);
        if (list.size() == 2)
        {
            CHECK_EQ (list[0].title, juce::String ("Dark Techno Loop - Rumble"));
            CHECK_EQ (list[0].bpm, 128.0);
            CHECK_EQ (list[0].key, juce::String ("F minor"));
            CHECK_EQ (list[0].duration, 3.8);
            CHECK_EQ (list[0].tags.joinIntoString (","), juce::String ("Dark,Loop"));
            CHECK_EQ (list[0].author, juce::String ("bob"));
            CHECK_EQ (list[0].previewUrl, juce::String ("https://cdn.example.net/previews/dark.mp3"));
            CHECK_EQ (list[1].title, juce::String ("Wrapped One"));
            CHECK_EQ (list[1].key, juce::String ("C# minor"));
        }
        CHECK_EQ (sfparse::loginState (doc), 0);
        CHECK_EQ (sfparse::nextPageUrl (doc, base + "/search?search=x"), juce::String (base + "/search?search=x&page=2"));
    }

    {
        const juce::String url = base + "/samples/thumpy-kick-slap";
        HtmlDocument doc (sampleHtml);
        auto s = sfparse::parseSamplePage (doc, url, base);
        CHECK_EQ (s.title, juce::String ("Thumpy Kick - Slap"));
        CHECK_EQ (s.bpm, 130.0);
        CHECK_EQ (s.key, juce::String ("F"));
        CHECK_EQ (s.duration, 0.4);
        CHECK_EQ (s.category, juce::String ("Kicks"));
        CHECK_EQ (s.author, juce::String ("SRPHMSnds"));
        CHECK_EQ (s.tags.joinIntoString (","), juce::String ("Aggressive,Kick"));
        CHECK_EQ (s.previewUrl, juce::String ("https://cdn.example.net/p/thumpy.mp3"));
        CHECK_EQ (sfparse::loginState (doc), 1);

        auto c = sfparse::findDownloadControl (doc, url, base, s.slug);
        CHECK_EQ (c.url, juce::String (url + "/download"));
        CHECK_EQ (c.method, juce::String ("POST"));
        CHECK_EQ (c.form["authenticity_token"], juce::String ("tok123"));
    }

    {
        RobotsRules r ("User-agent: Claude-User\nDisallow: /\n\nUser-agent: *\nDisallow: /admin\nAllow: /admin/ok$\nCrawl-delay: 7\n",
                       { SampleFocusClient::agentToken });
        CHECK (r.allows ("/samples/x"));
        CHECK (! r.allows ("/admin/secret"));
        CHECK (r.allows ("/admin/ok"));
        CHECK_EQ (r.crawlDelay(), 7.0);
        RobotsRules block ("User-agent: *\nDisallow: /\n", { SampleFocusClient::agentToken });
        CHECK (! block.allows ("/search?search=x"));
        RobotsRules mine ("User-agent: samplefocusforfl\nDisallow: /search\nUser-agent: *\nDisallow:\n", { SampleFocusClient::agentToken });
        CHECK (! mine.allows ("/search?search=x"));
        CHECK (mine.allows ("/samples/a"));
    }

    {
        SampleInfo s;
        s.title = "Minimal Kick: Hit"; s.slug = "k"; s.bpm = 128; s.key = "F minor";
        CHECK_EQ (library::buildFileName (s, "{title} - {bpm}BPM - {key}"), juce::String ("Minimal Kick - Hit - 128BPM - Fmin"));
        s.bpm = 0;
        CHECK_EQ (library::buildFileName (s, "{title} - {bpm}BPM - {key}"), juce::String ("Minimal Kick - Hit - Fmin"));
        CHECK_EQ (library::safeName ("CON"), juce::String ("CON_"));
        CHECK_EQ (library::normaliseCookie ("Cookie: _sf_session=abc; remember=1"), juce::String ("_sf_session=abc; remember=1"));
        CHECK_EQ (library::normaliseCookie ("[{\"domain\":\".samplefocus.com\",\"name\":\"_sf_session\",\"value\":\"x%3D\"},"
                                            "{\"domain\":\".google.com\",\"name\":\"NID\",\"value\":\"no\"},"
                                            "{\"domain\":\"samplefocus.com\",\"name\":\"cf_clearance\",\"value\":\"y\"}]"),
                  juce::String ("_sf_session=x%3D; cf_clearance=y"));
        CHECK_EQ (library::normaliseCookie ("# Netscape HTTP Cookie File\n"
                                            "#HttpOnly_.samplefocus.com\tTRUE\t/\tTRUE\t1999999999\t_sf_session\tabc\n"
                                            ".youtube.com\tTRUE\t/\tTRUE\t1999999999\tYSC\tno\n"
                                            "samplefocus.com\tFALSE\t/\tFALSE\t0\tlang\ten\n"),
                  juce::String ("_sf_session=abc; lang=en"));
        CHECK_EQ (library::normaliseCookie ("{\"url\":\"https://samplefocus.com\",\"cookies\":[{\"name\":\"a\",\"value\":\"1\"}]}"),
                  juce::String ("a=1"));
        CHECK_EQ (library::normaliseCookie ("[{\"domain\":\".google.com\",\"name\":\"NID\",\"value\":\"no\"}]"), juce::String());
        CHECK_EQ (library::safeName ("  dots... "), juce::String ("dots"));

        SampleInfo loop; loop.bpm = 123; loop.tags = { "Drums" };
        CHECK_EQ (library::loopBeats (loop, 7.8), 16);
        loop.tags = { "One shot" };
        CHECK_EQ (library::loopBeats (loop, 7.8), 0);
        SampleInfo kick; kick.bpm = 130;
        CHECK_EQ (library::loopBeats (kick, 0.4), 0);
    }

    {
        // ACID chunk on a fresh WAV, also with odd data length
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sf_tests");
        dir.deleteRecursively();
        dir.createDirectory();
        for (int frames : { 1000, 1001 })
        {
            auto f = dir.getChildFile ("t" + juce::String (frames) + ".wav");
            {
                juce::WavAudioFormat wf;
                std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream> (f);
                auto w = wf.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (8000).withNumChannels (1).withBitsPerSample (8));
                juce::AudioBuffer<float> b (1, frames);
                b.clear();
                w->writeFromAudioSampleBuffer (b, 0, frames);
            }
            CHECK (library::writeAcidChunk (f, 120.0, 4));
            CHECK (! library::writeAcidChunk (f, 120.0, 4));
            CHECK_EQ (juce::roundToInt (library::wavDuration (f) * 8000), frames);
            juce::WavAudioFormat wf;
            std::unique_ptr<juce::AudioFormatReader> r (wf.createReaderFor (new juce::FileInputStream (f), true));
            CHECK (r != nullptr && r->lengthInSamples == frames);
            if (r != nullptr)
                CHECK_EQ (r->metadataValues.getValue (juce::WavAudioFormat::acidTempo, "0").getDoubleValue(), 120.0);
        }
        dir.deleteRecursively();
    }
}

static int e2e (const juce::String& baseUrl, const juce::File& out, const juce::String& query)
{
    SampleFocusClient::Options o;
    o.baseUrl = baseUrl;
    o.cookie = juce::SystemStats::getEnvironmentVariable ("SFFL_COOKIE", {});
    o.minDelay = 0.2;
    o.jitter = 0.0;
    SampleFocusClient client (o);
    client.onStatus = [] (const juce::String& s) { std::cout << "  .. " << s << std::endl; };

    Settings settings;
    settings.folder = out;

    juce::Array<SampleInfo> found;
    auto r = client.search (query, 20, found);
    std::cout << "search: " << (r.wasOk() ? "ok" : r.getErrorMessage()) << ", " << found.size() << " results" << std::endl;
    for (auto& s : found)
        std::cout << "  " << s.title << " | " << s.bpmText() << " | " << s.key << " | " << s.previewUrl << std::endl;

    int ok = 0;
    for (auto& s : found)
    {
        auto res = importSample (client, s, settings, query);
        std::cout << (res.result.wasOk() ? "OK   " : "FAIL ") << s.slug << " -> "
                  << (res.result.wasOk() ? res.file.getFullPathName() : res.result.getErrorMessage())
                  << (res.notes.isEmpty() ? "" : "  (" + res.notes.joinIntoString (", ") + ")") << std::endl;
        ok += res.result.wasOk() ? 1 : 0;

        auto previewUrl = s.previewUrl;
        if (previewUrl.isEmpty())
        {
            SampleInfo page;
            std::unique_ptr<HtmlDocument> doc;
            if (client.fetchSample (s.url, page, doc).wasOk())
                previewUrl = page.previewUrl;
        }
        if (previewUrl.isNotEmpty())
        {
            auto pf = out.getChildFile (".preview-" + s.slug);
            auto pr = client.fetchPreview (previewUrl, pf);
            double rate = 0;
            auto buf = pr.wasOk() ? library::loadForPreview (pf, rate) : nullptr;
            std::cout << "     preview: " << (buf ? juce::String (buf->getNumSamples()) + " samples @ " + juce::String (rate)
                                                 : pr.getErrorMessage()) << std::endl;
            pf.deleteFile();
        }
    }
    return ok;
}

int main (int argc, char* argv[])
{
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add (argv[i]);

    if (args[0] == "--e2e")
        return e2e (args[1], juce::File (args[2]), args[3]) > 0 ? 0 : 1;

    if (args[0] == "--listing")   // sf_tests --listing saved-page.html
    {
        HtmlDocument doc (juce::File (args[1]).loadFileAsString());
        auto list = sfparse::parseListing (doc, "https://samplefocus.com/samples?search=x", "https://samplefocus.com");
        for (auto& s : list)
            std::cout << s.slug << " | " << s.title << " | " << s.bpmText() << " | " << s.keyShort() << " | "
                      << s.duration << "s | " << s.category << " | " << s.author << " | " << s.tags.size() << " tags" << std::endl;
        std::cout << list.size() << " samples, next: " << sfparse::nextPageUrl (doc, "https://samplefocus.com/samples?search=x") << std::endl;
        return list.isEmpty() ? 1 : 0;
    }

    if (args[0] == "--mp3")
    {
        auto r = library::mp3ToWav (juce::File (args[1]), juce::File (args[2]));
        std::cout << (r.wasOk() ? "ok" : r.getErrorMessage()) << std::endl;
        return r.wasOk() ? 0 : 1;
    }

    unitTests();
    std::cout << (failures == 0 ? "ALL TESTS PASSED" : juce::String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
