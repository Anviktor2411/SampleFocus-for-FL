#include "SampleFocusClient.h"
#include "Library.h"
#include <regex>
#include <cstring>

namespace
{
    const juce::String userAgent = juce::String (SampleFocusClient::agentToken) + "/1.0 (FL Studio plugin)";
    constexpr juce::int64 maxFileBytes = 400 * 1024 * 1024;

    juce::String encodeForm (const juce::StringPairArray& form)
    {
        juce::StringArray parts;
        for (int i = 0; i < form.size(); ++i)
            parts.add (juce::URL::addEscapeChars (form.getAllKeys()[i], true)
                       + "=" + juce::URL::addEscapeChars (form.getAllValues()[i], true));
        return parts.joinIntoString ("&");
    }

    double retryAfterSeconds (const juce::StringPairArray& headers, double fallback)
    {
        auto v = headers.getValue ("Retry-After", {}).trim();
        if (v.containsOnly ("0123456789") && v.isNotEmpty())
            return v.getDoubleValue();
        return fallback;
    }
}

juce::String sniffAudioExtension (const juce::File& f)
{
    juce::FileInputStream in (f);
    if (! in.openedOk()) return {};
    uint8_t h[12] {};
    in.read (h, 12);
    auto is = [&] (int at, const char* s) { return std::memcmp (h + at, s, std::strlen (s)) == 0; };
    if ((is (0, "RIFF") && is (8, "WAVE")) || is (0, "RF64")) return ".wav";
    if (is (0, "ID3") || (h[0] == 0xFF && (h[1] & 0xE0) == 0xE0)) return ".mp3";
    if (is (0, "fLaC")) return ".flac";
    if (is (0, "OggS")) return ".ogg";
    if (is (0, "FORM") && (is (8, "AIFF") || is (8, "AIFC"))) return ".aif";
    return {};
}

SampleFocusClient::SampleFocusClient (Options o) : opts (std::move (o)) {}

void SampleFocusClient::setOptions (Options o)
{
    const juce::ScopedLock sl (optsLock);
    if (o.baseUrl != opts.baseUrl)
        robots.reset();
    opts = std::move (o);
}

void SampleFocusClient::waitTurn()
{
    const juce::ScopedLock sl (optsLock);
    auto now = juce::Time::getMillisecondCounterHiRes();
    if (lastRequestMs > 0.0)
    {
        auto delay = juce::jmax (opts.minDelay, robots ? robots->crawlDelay() : 0.0);
        auto target = lastRequestMs + 1000.0 * (delay + random.nextDouble() * opts.jitter);
        while (now < target)
        {
            if (auto* t = juce::Thread::getCurrentThread(); t != nullptr && t->threadShouldExit())
                return;
            juce::Thread::sleep ((int) juce::jmin (100.0, target - now));
            now = juce::Time::getMillisecondCounterHiRes();
        }
    }
    lastRequestMs = juce::Time::getMillisecondCounterHiRes();
}

juce::Result SampleFocusClient::checkRobots (const juce::String& url)
{
    if (! sfparse::sameSite (url, opts.baseUrl))
        return juce::Result::ok();

    if (robots == nullptr)
    {
        auto r = requestOnce ("GET", opts.baseUrl + "/robots.txt", {}, {}, {});
        if (r.error.isNotEmpty())
            return fail (Failure::network, "Couldn't read robots.txt: " + r.error);
        if (looksLikeBotCheck (r))
            return fail (Failure::botCheck, "Sample Focus showed a bot check. Open it in your browser instead.");
        if (r.status == 401 || r.status == 403)       robots = std::make_unique<RobotsRules> (RobotsRules::disallowAll());
        else if (r.status >= 400 && r.status < 500)    robots = std::make_unique<RobotsRules> (RobotsRules::allowAll());
        else if (r.status >= 500)                      return fail (Failure::network, "robots.txt answered " + juce::String (r.status) + ", try again later.");
        else robots = std::make_unique<RobotsRules> (r.text(), juce::StringArray { agentToken });
    }

    auto path = sfparse::pathOf (url);
    auto query = url.fromFirstOccurrenceOf ("?", true, false).upToFirstOccurrenceOf ("#", false, false);
    if (! robots->allows (path + query))
        return fail (Failure::robots, "Sample Focus' robots.txt doesn't allow this tool to open " + path + ".");
    return juce::Result::ok();
}

bool SampleFocusClient::looksLikeBotCheck (const Response& r)
{
    if (r.headers.getValue ("cf-mitigated", {}).equalsIgnoreCase ("challenge"))
        return true;
    if (! r.isHtml())
        return false;
    auto low = r.body.toString().substring (0, 30000).toLowerCase();
    if (low.contains ("<title>just a moment") || low.contains ("<title>attention required"))
        return true;
    if (r.status == 403 || r.status == 429 || r.status == 503)
        for (auto m : { "cf-chl", "challenge-platform", "captcha", "px-captcha", "datadome", "verify you are human" })
            if (low.contains (m)) return true;
    return false;
}

SampleFocusClient::Response SampleFocusClient::requestOnce (const juce::String& method, const juce::String& url,
                                                            const juce::StringPairArray& form,
                                                            const juce::String& extraHeaders, const juce::File& streamTo)
{
    Response res;
    res.url = url;
    const bool site = sfparse::sameSite (url, opts.baseUrl);
    if (site)
        waitTurn();

    const bool post = method == "POST";
    juce::URL u (url);
    if (post)
        u = u.withPOSTData (encodeForm (form));

    juce::String headers;
    headers << "User-Agent: " << userAgent << "\r\n"
            << "Accept-Language: en-US,en;q=0.8\r\n" << extraHeaders;
    if (site && opts.cookie.isNotEmpty())
        headers << "Cookie: " << opts.cookie << "\r\n";
    if (post)
        headers << "Content-Type: application/x-www-form-urlencoded\r\n";

    juce::WebInputStream in (u, post);
    in.withExtraHeaders (headers).withConnectionTimeout (20000).withNumRedirectsToFollow (0);
    if (! in.connect (nullptr))
    {
        res.error = "couldn't connect to " + sfparse::hostOf (url);
        return res;
    }
    res.status = in.getStatusCode();
    res.headers = in.getResponseHeaders();

    {   // diagnostics: host + path only (no query, no cookies)
        juce::String line;
        line << method << " " << sfparse::hostOf (url) << sfparse::pathOf (url) << "  -> " << res.status
             << "  type=" << res.contentType();
        for (auto h : { "Server", "X-Cache", "CF-Ray", "CF-Mitigated", "Location" })
        {
            auto v = res.headers.getValue (h, {});
            if (v.isNotEmpty())
                line << "  " << juce::String (h).toLowerCase() << "=" << (juce::String (h) == "Location" ? sfparse::pathOf (v) : v);
        }
        line << (site ? "  [site, cookie " + juce::String (opts.cookie.isNotEmpty() ? "sent" : "none") + "]" : "  [cdn]");
        library::logLine (line);
    }

    if (res.status >= 300 && res.status < 400)
        return res;

    const bool toFile = streamTo != juce::File() && res.status < 300 && ! res.isHtml()
                        && ! res.contentType().contains ("json");
    if (toFile)
    {
        streamTo.deleteFile();
        juce::FileOutputStream out (streamTo);
        if (! out.openedOk())
        {
            res.error = "can't write " + streamTo.getFullPathName();
            return res;
        }
        juce::HeapBlock<char> buf (64 * 1024);
        juce::int64 total = 0;
        while (! in.isExhausted())
        {
            if (auto* t = juce::Thread::getCurrentThread(); t != nullptr && t->threadShouldExit())
            {
                res.error = "cancelled";
                break;
            }
            auto got = in.read (buf, 64 * 1024);
            if (got <= 0) break;
            total += got;
            if (total > maxFileBytes) { res.error = "file is bigger than 400 MB"; break; }
            out.write (buf, (size_t) got);
        }
        out.flush();
        if (res.error.isNotEmpty())
            streamTo.deleteFile();
        else
            res.savedTo = streamTo;
    }
    else
    {
        juce::HeapBlock<char> buf (64 * 1024);
        while (! in.isExhausted() && res.body.getSize() < 4 * 1024 * 1024)
        {
            auto got = in.read (buf, 64 * 1024);
            if (got <= 0) break;
            res.body.append (buf, (size_t) got);
        }
    }
    return res;
}

SampleFocusClient::Response SampleFocusClient::request (juce::String method, juce::String url,
                                                        const juce::StringPairArray& form,
                                                        const juce::String& extraHeaders, const juce::File& streamTo)
{
    failure = Failure::none;
    for (int attempt = 0; attempt < 3; ++attempt)
    {
        auto m = method;
        auto u = url;
        Response r;

        for (int hop = 0; hop < 6; ++hop)
        {
            if (auto rr = checkRobots (u); rr.failed())
            {
                r.error = rr.getErrorMessage();
                return r;
            }
            r = requestOnce (m, u, form, extraHeaders, streamTo);
            if (r.error.isNotEmpty() || r.status < 300 || r.status >= 400)
                break;
            auto next = sfparse::resolve (u, r.headers.getValue ("Location", {}));
            if (! sfparse::sameSite (next, opts.baseUrl) && ! next.startsWithIgnoreCase ("https://")
                && ! opts.baseUrl.startsWithIgnoreCase ("http://"))
            {
                r.error = "refusing a plain-http redirect";
                return r;
            }
            if (r.status == 301 || r.status == 302 || r.status == 303)
                m = "GET";
            u = next;
        }

        if (r.error.isNotEmpty())
        {
            failure = Failure::network;
            return r;
        }

        if (looksLikeBotCheck (r))
        {
            failure = Failure::botCheck;
            r.error = "Sample Focus showed a bot check. This plugin won't try to get past it, open the page in your browser.";
            return r;
        }

        if (r.status == 429)
        {
            auto wait = juce::jmin (120.0, retryAfterSeconds (r.headers, 30.0 * (attempt + 1)));
            if (attempt == 2)
            {
                failure = Failure::rateLimited;
                r.error = "Sample Focus keeps saying too many requests. Try again later.";
                return r;
            }
            status ("Sample Focus asked to slow down, waiting " + juce::String ((int) wait) + " s");
            for (int i = 0; i < (int) (wait * 10); ++i)
            {
                if (auto* t = juce::Thread::getCurrentThread(); t != nullptr && t->threadShouldExit())
                    return r;
                juce::Thread::sleep (100);
            }
            continue;
        }

        if (r.status == 403)
        {
            failure = Failure::http;
            auto host = sfparse::hostOf (r.url);
            r.error = sfparse::sameSite (r.url, opts.baseUrl)
                        ? "Sample Focus refused the request (403)."
                        : host + " refused the request (403).";
            library::logLine ("   403 body: " + r.body.toString().substring (0, 300).replaceCharacters ("\r\n\t", "   "));
        }
        return r;
    }
    return {};
}

//==============================================================================
juce::Result SampleFocusClient::search (const juce::String& queryIn, int limit, juce::Array<SampleInfo>& out)
{
    out.clear();
    auto query = queryIn.trim();
    auto base = opts.baseUrl;
    juce::StringArray pages;

    if (query.startsWithIgnoreCase ("http://") || query.startsWithIgnoreCase ("https://"))
    {
        if (! sfparse::sameSite (query, base))
            return fail (Failure::http, "That link isn't a Sample Focus link.");
        if (sfparse::sampleSlug (query, base).isNotEmpty())
        {
            SampleInfo s;
            std::unique_ptr<HtmlDocument> page;
            auto r = fetchSample (query, s, page);
            if (r.wasOk()) out.add (s);
            return r;
        }
        pages.add (query);
    }
    else
    {
        auto q = juce::URL::addEscapeChars (query, true).replace ("%20", "+");
        for (auto t : opts.searchTemplates)
            pages.add (t.replace ("{base}", base).replace ("{q}", q));
    }

    for (auto& page : pages)
    {
        status ("Searching...");
        auto r = request ("GET", page);
        if (r.error.isNotEmpty())
            return juce::Result::fail (r.error);
        if (r.status == 404 && &page != &pages.getReference (pages.size() - 1))
            continue;
        if (r.status >= 400)
            return fail (Failure::http, "Search answered HTTP " + juce::String (r.status));

        HtmlDocument doc (r.text());
        out = sfparse::parseListing (doc, page, base);
        if (out.isEmpty())
            continue;

        auto next = sfparse::nextPageUrl (doc, page);
        for (int i = 0; i < 2 && out.size() < limit && next.isNotEmpty(); ++i)
        {
            auto r2 = request ("GET", next);
            if (r2.error.isNotEmpty() || r2.status >= 400) break;
            HtmlDocument d2 (r2.text());
            for (auto& s : sfparse::parseListing (d2, next, base))
            {
                bool dup = false;
                for (auto& e : out) dup = dup || e.slug == s.slug;
                if (! dup) out.add (s);
            }
            next = sfparse::nextPageUrl (d2, next);
        }
        break;
    }

    while (out.size() > limit)
        out.removeLast();
    return juce::Result::ok();
}

juce::Result SampleFocusClient::fetchSample (const juce::String& url, SampleInfo& info, std::unique_ptr<HtmlDocument>& page)
{
    auto r = request ("GET", url);
    if (r.error.isNotEmpty())  return juce::Result::fail (r.error);
    if (r.status == 404)       return fail (Failure::http, "Sample not found.");
    if (r.status >= 400)       return fail (Failure::http, "Sample page answered HTTP " + juce::String (r.status));
    page = std::make_unique<HtmlDocument> (r.text());
    info = sfparse::parseSamplePage (*page, sfparse::canonical (url), opts.baseUrl);
    return juce::Result::ok();
}

juce::Result SampleFocusClient::classifyHtml (const Response& r, const juce::String& sampleUrl)
{
    HtmlDocument doc (r.text());
    auto visible = doc.root().innerText();
    static const std::regex credits (R"(((out of|no|not enough|0)\s+(download\s+)?credits)|(credits?\s+(left|remaining)\s*:?\s*0\b)|upgrade)",
                                     std::regex::icase);
    auto state = sfparse::loginState (doc);
    if (state == 0 || r.url.contains ("/users/sign_in"))
        return fail (Failure::loginNeeded, "Sample Focus wants you logged in. Paste a fresh cookie in Settings.");
    if (std::regex_search (visible.toStdString(), credits))
        return fail (Failure::noCredits, "You're out of Sample Focus download credits (they refill weekly).");
    juce::ignoreUnused (sampleUrl);
    return fail (Failure::notAudio, "Got a web page instead of audio. The site may have changed.");
}

juce::Result SampleFocusClient::downloadAudio (const SampleInfo& info, const HtmlDocument& page, const juce::File& folder,
                                               juce::File& partFile, juce::String& extension)
{
    auto ctrl = sfparse::findDownloadControl (page, info.url, opts.baseUrl, info.slug);
    if (! ctrl.isValid() && opts.downloadFallback.isNotEmpty())
    {
        ctrl.url = opts.downloadFallback.replace ("{sample_url}", info.url).replace ("{slug}", info.slug).replace ("{base}", opts.baseUrl);
        ctrl.foundVia = "fallback";
    }
    if (! ctrl.isValid())
        return fail (Failure::notAudio, sfparse::loginState (page) == 0
                                          ? "No Download button, you don't look logged in. Check the cookie in Settings."
                                          : "Couldn't find the Download button on this sample's page.");

    if (! folder.createDirectory())
        return fail (Failure::network, "Can't create " + folder.getFullPathName());

    partFile = folder.getChildFile ("." + info.slug + ".part");
    juce::String headers = "Referer: " + info.url + "\r\nAccept: audio/*,application/octet-stream,application/json;q=0.9,*/*;q=0.5\r\n";
    if (ctrl.method == "POST")
    {
        headers << "Origin: " << opts.baseUrl << "\r\n";
        if (ctrl.form.containsKey ("authenticity_token"))
            headers << "X-CSRF-Token: " << ctrl.form["authenticity_token"] << "\r\n";
    }

    status ("Downloading " + info.title + "...");
    auto r = request (ctrl.method, ctrl.url, ctrl.form, headers, partFile);

    if (r.error.isEmpty() && r.contentType().contains ("json"))
    {
        auto json = juce::JSON::parse (r.text());
        juce::String link;
        for (auto k : { "url", "download_url", "file_url", "location", "link" })
            if (json.getProperty (k, {}).isString()) { link = json.getProperty (k, {}).toString(); break; }
        if (link.isEmpty())
            return fail (Failure::notAudio, "Download answered with data this plugin doesn't understand.");
        link = sfparse::resolve (ctrl.url, link);
        if (! link.startsWithIgnoreCase ("https://") && ! opts.baseUrl.startsWithIgnoreCase ("http://"))
            return fail (Failure::notAudio, "Refusing a plain-http download link.");
        r = request ("GET", link, {}, "Referer: " + info.url + "\r\n", partFile);
    }

    if (r.error.isNotEmpty())  { partFile.deleteFile(); return juce::Result::fail (r.error); }
    if (r.status == 404)       return fail (Failure::http, "Download link not found (404). The site may have changed.");
    if (r.status >= 400)       return fail (Failure::http, "Download failed with HTTP " + juce::String (r.status));
    if (r.isHtml() || ! r.savedTo.existsAsFile())
    {
        partFile.deleteFile();
        return classifyHtml (r, info.url);
    }

    extension = sniffAudioExtension (partFile);
    if (extension.isEmpty())
    {
        partFile.deleteFile();
        return fail (Failure::notAudio, "What came back isn't audio. Nothing was saved.");
    }
    return juce::Result::ok();
}

juce::Result SampleFocusClient::fetchPreview (const juce::String& previewUrl, const juce::File& target)
{
    if (previewUrl.isEmpty())
        return fail (Failure::notAudio, "This sample has no preview.");
    auto r = request ("GET", previewUrl, {}, "Accept: audio/*,*/*;q=0.5\r\n", target);
    if (r.error.isNotEmpty())  return juce::Result::fail (r.error);
    if (r.status >= 400)       return fail (Failure::http, "Preview answered HTTP " + juce::String (r.status));
    if (! target.existsAsFile() || sniffAudioExtension (target).isEmpty())
    {
        target.deleteFile();
        return fail (Failure::notAudio, "Preview isn't playable audio.");
    }
    return juce::Result::ok();
}

juce::Result SampleFocusClient::checkLogin (int& state)
{
    state = -1;
    auto r = request ("GET", opts.baseUrl + "/");
    if (r.error.isNotEmpty())  return juce::Result::fail (r.error);
    if (r.status >= 400)       return fail (Failure::http, "Sample Focus answered HTTP " + juce::String (r.status));
    HtmlDocument doc (r.text());
    state = sfparse::loginState (doc);
    return juce::Result::ok();
}
