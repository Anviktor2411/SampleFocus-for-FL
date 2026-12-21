#pragma once

#include "Html.h"

// Everything that knows what Sample Focus pages look like lives here, so if the
// site changes this is the file to fix.

struct SampleInfo
{
    juce::String url, slug, title, key, category, author, previewUrl;
    double bpm = 0.0, duration = 0.0;
    juce::StringArray tags;

    juce::String keyShort() const;   // "F# minor" -> "F#min"
    juce::String bpmText() const;    // 128 -> "128", 0 -> ""
};

struct DownloadControl
{
    juce::String method { "GET" };
    juce::String url;
    juce::StringPairArray form;      // POST fields
    juce::String foundVia;
    bool isValid() const noexcept { return url.isNotEmpty(); }
};

namespace sfparse
{
    juce::String hostOf (const juce::String& url);
    bool sameSite (const juce::String& url, const juce::String& base);
    juce::String canonical (const juce::String& url);
    juce::String resolve (const juce::String& pageUrl, const juce::String& href);
    juce::String sampleSlug (const juce::String& url, const juce::String& base);
    juce::String pathOf (const juce::String& url);

    juce::String parseKey (const juce::String& token);  // "" if not a key
    double parseBpm (const juce::String& token);        // 0 if not "128bpm"
    double parseDuration (const juce::String& token);   // 0 if not "3.8s"
    bool isStat (const juce::String& token);

    juce::Array<SampleInfo> parseListing (const HtmlDocument& doc, const juce::String& pageUrl, const juce::String& base);
    SampleInfo parseSamplePage (const HtmlDocument& doc, const juce::String& pageUrl, const juce::String& base);
    DownloadControl findDownloadControl (const HtmlDocument& doc, const juce::String& pageUrl,
                                         const juce::String& base, const juce::String& slug);
    // 1 logged in, 0 logged out, -1 can't tell
    int loginState (const HtmlDocument& doc);
    juce::String nextPageUrl (const HtmlDocument& doc, const juce::String& pageUrl);
}

// robots.txt rules for one user agent
class RobotsRules
{
public:
    RobotsRules() = default;
    RobotsRules (const juce::String& robotsTxt, const juce::StringArray& agents);

    static RobotsRules allowAll()   { RobotsRules r; r.everything = 1; return r; }
    static RobotsRules disallowAll(){ RobotsRules r; r.everything = 0; return r; }

    bool allows (const juce::String& path) const;
    double crawlDelay() const noexcept { return delay; }

private:
    struct Rule { juce::String pattern; bool allow; };
    std::vector<Rule> rules;
    double delay = 0.0;
    int everything = -1;
    static bool matches (const juce::String& pattern, const juce::String& path);
};
