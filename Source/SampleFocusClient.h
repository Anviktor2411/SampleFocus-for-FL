#pragma once

#include "SampleFocusParser.h"
#include <functional>

// Talks to Sample Focus. Call only from a background thread: every request to
// the site waits its turn (4-6 s apart), checks robots.txt first and stops on
// bot checks instead of trying to get around them.
class SampleFocusClient
{
public:
    struct Options
    {
        juce::String baseUrl { "https://samplefocus.com" };
        juce::String cookie;
        double minDelay = 4.0;
        double jitter = 2.0;
        juce::StringArray searchTemplates { "{base}/samples?search={q}", "{base}/search?search={q}" };
        juce::String downloadFallback { "{sample_url}/download" };
    };

    static constexpr const char* agentToken = "SampleFocusForFL";

    explicit SampleFocusClient (Options);
    void setOptions (Options);
    const Options& options() const noexcept { return opts; }

    std::function<void (const juce::String&)> onStatus;   // progress text, called on the worker thread

    juce::Result search (const juce::String& query, int limit, juce::Array<SampleInfo>& out);
    juce::Result fetchSample (const juce::String& url, SampleInfo& info, std::unique_ptr<HtmlDocument>& page);
    juce::Result downloadAudio (const SampleInfo& info, const HtmlDocument& page, const juce::File& folder,
                                juce::File& partFile, juce::String& extension);
    juce::Result fetchPreview (const juce::String& previewUrl, const juce::File& target);
    juce::Result checkLogin (int& state);   // 1 logged in, 0 logged out, -1 unknown

    enum class Failure { none, network, robots, botCheck, rateLimited, loginNeeded, noCredits, notAudio, http };
    Failure lastFailure() const noexcept { return failure; }

private:
    struct Response
    {
        int status = 0;
        juce::StringPairArray headers;
        juce::String url;
        juce::MemoryBlock body;
        juce::File savedTo;
        juce::String error;

        juce::String contentType() const { return headers.getValue ("Content-Type", {}).toLowerCase(); }
        juce::String text() const        { return body.toString(); }
        bool isHtml() const              { auto c = contentType(); return c.contains ("html") || c.startsWith ("text/"); }
    };

    Response request (juce::String method, juce::String url, const juce::StringPairArray& form = {},
                      const juce::String& extraHeaders = {}, const juce::File& streamTo = {});
    Response requestOnce (const juce::String& method, const juce::String& url, const juce::StringPairArray& form,
                          const juce::String& extraHeaders, const juce::File& streamTo);
    juce::Result checkRobots (const juce::String& url);
    void waitTurn();
    void status (const juce::String& s) { if (onStatus) onStatus (s); }
    juce::Result fail (Failure f, const juce::String& msg) { failure = f; return juce::Result::fail (msg); }
    juce::Result classifyHtml (const Response& r, const juce::String& sampleUrl);
    static bool looksLikeBotCheck (const Response& r);

    Options opts;
    juce::CriticalSection optsLock;
    std::unique_ptr<RobotsRules> robots;
    double lastRequestMs = 0.0;
    juce::Random random;
    Failure failure = Failure::none;
};

juce::String sniffAudioExtension (const juce::File& f);
