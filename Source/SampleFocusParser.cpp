#include "SampleFocusParser.h"
#include <regex>
#include <functional>
#include <cmath>
#include <map>

namespace
{
    std::string utf8 (const juce::String& s)    { return s.toStdString(); }

    bool rx (const juce::String& s, const std::regex& re, std::smatch* m = nullptr)
    {
        static thread_local std::string buf;
        buf = utf8 (s);
        if (m != nullptr)
            return std::regex_match (buf, *m, re);
        return std::regex_match (buf, re);
    }

    const juce::StringArray& nonSampleSlugs()
    {
        static const juce::StringArray s { "new", "search", "popular", "recent", "trending",
                                           "random", "upload", "edit", "favorites" };
        return s;
    }

    void collectAnchors (const HtmlNode& n, std::vector<const HtmlNode*>& out)
    {
        for (auto& c : n.children)
        {
            if (c->tag == "a" && c->hasAttr ("href"))
                out.push_back (c.get());
            collectAnchors (*c, out);
        }
    }

    void collectTag (const HtmlNode& n, const juce::StringArray& tags, std::vector<const HtmlNode*>& out)
    {
        for (auto& c : n.children)
        {
            if (tags.contains (c->tag))
                out.push_back (c.get());
            collectTag (*c, tags, out);
        }
    }

    juce::String cleanTitle (juce::String t)
    {
        t = t.trim();
        if (t.endsWithIgnoreCase (" waveform"))
            t = t.dropLastCharacters (9).trim();
        if (t.contains (" | "))
            t = t.upToFirstOccurrenceOf (" | ", false, false).trim();
        while (t.contains ("  "))
            t = t.replace ("  ", " ");
        return t;
    }

    bool isNumber (const juce::String& t)
    {
        static const std::regex re (R"(^\s*[\d,.]+\s*[kKmM]?\s*$)");
        return rx (t, re);
    }

    juce::String findPreviewIn (const HtmlNode& scope, const juce::String& pageUrl)
    {
        std::vector<const HtmlNode*> media;
        collectTag (scope, { "audio", "source" }, media);
        for (auto* m : media)
            if (m->attr ("src").isNotEmpty())
                return sfparse::resolve (pageUrl, m->attr ("src"));

        juce::String found;
        std::function<void (const HtmlNode&)> walk = [&] (const HtmlNode& n)
        {
            if (found.isNotEmpty()) return;
            auto& keys = n.attrs.getAllKeys();
            for (int i = 0; i < keys.size(); ++i)
            {
                auto v = n.attrs.getAllValues()[i];
                auto low = v.toLowerCase();
                if ((low.startsWith ("http") || low.startsWith ("//"))
                     && (low.contains (".mp3") || low.contains (".ogg") || low.contains (".wav")))
                {
                    found = sfparse::resolve (pageUrl, v);
                    return;
                }
            }
            for (auto& c : n.children)
                walk (*c);
        };
        walk (scope);
        return found;
    }

    juce::String authorFrom (const juce::StringArray& tokens)
    {
        auto i = tokens.indexOf ("By");
        return (i >= 0 && i + 1 < tokens.size()) ? tokens[i + 1] : juce::String();
    }

    void statsFromTokens (SampleInfo& s, const juce::StringArray& tokens, int limit)
    {
        for (int i = 0; i < juce::jmin (limit, tokens.size()); ++i)
        {
            auto& t = tokens[i];
            if (s.bpm <= 0)            { auto b = sfparse::parseBpm (t);      if (b > 0) { s.bpm = b; continue; } }
            if (s.duration <= 0)       { auto d = sfparse::parseDuration (t); if (d > 0) { s.duration = d; continue; } }
            if (s.key.isEmpty())       { auto k = sfparse::parseKey (t);      if (k.isNotEmpty()) s.key = k; }
        }
    }

    juce::StringArray uniqueNonStat (const juce::StringArray& in)
    {
        juce::StringArray out;
        for (auto& t : in)
            if (t.isNotEmpty() && ! sfparse::isStat (t) && ! out.contains (t))
                out.add (t);
        return out;
    }
}

//==============================================================================
juce::String SampleInfo::keyShort() const
{
    auto note = key.upToFirstOccurrenceOf (" ", false, false);
    auto mode = key.fromFirstOccurrenceOf (" ", false, false);
    return note + (mode == "minor" ? "min" : mode == "major" ? "maj" : "");
}

juce::String SampleInfo::bpmText() const
{
    if (bpm <= 0) return {};
    if (std::abs (bpm - std::round (bpm)) < 1e-6) return juce::String ((int) std::round (bpm));
    return juce::String (bpm, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
}

//==============================================================================
namespace sfparse
{
juce::String hostOf (const juce::String& url)
{
    auto rest = url.fromFirstOccurrenceOf ("://", false, false);
    auto end = rest.indexOfAnyOf ("/?#");
    auto host = (end < 0 ? rest : rest.substring (0, end)).upToFirstOccurrenceOf (":", false, false).toLowerCase();
    return host.startsWith ("www.") ? host.substring (4) : host;
}

bool sameSite (const juce::String& url, const juce::String& base)
{
    auto h = hostOf (url), b = hostOf (base);
    return h.isNotEmpty() && (h == b || h.endsWith ("." + b));
}

juce::String pathOf (const juce::String& url)
{
    auto rest = url.fromFirstOccurrenceOf ("://", false, false);
    auto slash = rest.indexOfChar ('/');
    if (slash < 0) return "/";
    auto path = rest.substring (slash);
    auto cut = path.indexOfAnyOf ("?#");
    return cut < 0 ? path : path.substring (0, cut);
}

juce::String canonical (const juce::String& url)
{
    auto scheme = url.upToFirstOccurrenceOf ("://", false, false).toLowerCase();
    auto rest = url.fromFirstOccurrenceOf ("://", false, false);
    auto end = rest.indexOfAnyOf ("/?#");
    auto host = (end < 0 ? rest : rest.substring (0, end)).toLowerCase();
    auto path = pathOf (url);
    while (path.endsWithChar ('/'))
        path = path.dropLastCharacters (1);
    return (scheme.isEmpty() ? "https" : scheme) + "://" + host + path;
}

juce::String resolve (const juce::String& pageUrl, const juce::String& hrefIn)
{
    auto href = hrefIn.trim();
    if (href.startsWithIgnoreCase ("http://") || href.startsWithIgnoreCase ("https://"))
        return href;
    auto scheme = pageUrl.upToFirstOccurrenceOf ("://", false, false);
    if (href.startsWith ("//"))
        return scheme + ":" + href;
    auto rest = pageUrl.fromFirstOccurrenceOf ("://", false, false);
    auto end = rest.indexOfAnyOf ("/?#");
    auto origin = scheme + "://" + (end < 0 ? rest : rest.substring (0, end));
    if (href.startsWithChar ('/'))
        return origin + href;
    if (href.isEmpty() || href.startsWithChar ('#'))
        return pageUrl;
    auto path = pathOf (pageUrl);
    if (href.startsWithChar ('?'))
        return origin + path + href;
    return origin + path.upToLastOccurrenceOf ("/", true, false) + href;
}

juce::String sampleSlug (const juce::String& url, const juce::String& base)
{
    if (! sameSite (url, base))
        return {};
    auto parts = juce::StringArray::fromTokens (pathOf (url), "/", "");
    parts.removeEmptyStrings();
    if (parts.size() == 2 && parts[0] == "samples" && ! nonSampleSlugs().contains (parts[1].toLowerCase()))
        return parts[1];
    return {};
}

juce::String parseKey (const juce::String& tokenIn)
{
    auto token = tokenIn.replace (juce::CharPointer_UTF8 ("\xe2\x99\xaf"), "#")
                        .replace (juce::CharPointer_UTF8 ("\xe2\x99\xad"), "b");
    static const std::regex re (R"(^\s*([A-G])\s*([#b])?\s*(major|minor|maj|min|m)?\s*$)");
    std::smatch m;
    if (! rx (token, re, &m))
        return {};
    juce::String note (m[1].str()), acc (m[2].str()), mode (m[3].str());
    if (mode == "m" || mode == "min") mode = "minor";
    if (mode == "maj") mode = "major";
    return (note + acc + " " + mode).trim();
}

double parseBpm (const juce::String& token)
{
    static const std::regex re (R"(^\s*(\d{2,3}(?:\.\d+)?)\s*bpm\s*$)", std::regex::icase);
    std::smatch m;
    return rx (token, re, &m) ? std::stod (m[1].str()) : 0.0;
}

double parseDuration (const juce::String& token)
{
    static const std::regex re (R"(^\s*(\d+(?:\.\d+)?)\s*s(?:ec)?\s*$)", std::regex::icase);
    std::smatch m;
    return rx (token, re, &m) ? std::stod (m[1].str()) : 0.0;
}

bool isStat (const juce::String& t)
{
    return parseBpm (t) > 0 || parseDuration (t) > 0 || parseKey (t).isNotEmpty() || isNumber (t);
}

//==============================================================================
static const HtmlNode* cardFor (const HtmlNode* anchor, const juce::String& base, const juce::String& pageUrl)
{
    auto* node = anchor;
    while (node->parent != nullptr && node->parent->parent != nullptr
           && node->parent->tag != "body" && node->parent->tag != "html")
    {
        std::vector<const HtmlNode*> links;
        collectAnchors (*node->parent, links);
        juce::StringArray slugs;
        for (auto* a : links)
        {
            auto s = sampleSlug (resolve (pageUrl, a->attr ("href")), base);
            if (s.isNotEmpty()) slugs.addIfNotAlreadyThere (s);
        }
        if (slugs.size() > 1)
            break;
        node = node->parent;
    }
    return node;
}


static juce::Array<SampleInfo> parseListingHtml (const HtmlDocument&, const juce::String&, const juce::String&);
static SampleInfo parseSamplePageHtml (const HtmlDocument&, const juce::String&, const juce::String&);

// Sample Focus renders its pages with React on Rails: the data for each component
// sits in <script type="application/json" class="js-react-on-rails-component">.
// Reading that is far more reliable than guessing from markup.
static std::vector<juce::var> reactProps (const HtmlDocument& doc)
{
    std::vector<juce::var> out;
    for (auto* sc : doc.findAll ("script"))
    {
        if (! sc->attr ("type").equalsIgnoreCase ("application/json"))
            continue;
        juce::String text;
        for (auto& c : sc->children)
            if (c->isText()) text << c->text;
        text = text.trim();
        if (! (text.startsWithChar ('{') || text.startsWithChar ('[')))
            continue;
        juce::var v;
        if (juce::JSON::parse (text, v).wasOk())
            out.push_back (v);
    }
    return out;
}

static void walkJson (const juce::var& v, const std::function<void (const juce::var&)>& fn, int depth = 0)
{
    if (depth > 12) return;
    fn (v);
    if (auto* arr = v.getArray())
        for (auto& x : *arr) walkJson (x, fn, depth + 1);
    else if (auto* o = v.getDynamicObject())
        for (auto& p : o->getProperties()) walkJson (p.value, fn, depth + 1);
}

static juce::String jstr (const juce::var& o, const char* name)
{
    auto v = o.getProperty (name, {});
    if (v.isVoid() || v.isUndefined()) return {};
    auto s = v.toString().trim();
    return s == "null" ? juce::String() : s;
}

static bool looksLikeSample (const juce::var& v)
{
    auto* o = v.getDynamicObject();
    return o != nullptr && o->hasProperty ("slug") && o->hasProperty ("name")
        && (o->hasProperty ("sample_mp3_url") || o->hasProperty ("sample_url"));
}

// "Categories" from the page's tag filter options, so a sample's tag list can name its category
static juce::StringArray categoryNames (const std::vector<juce::var>& props)
{
    juce::StringArray cats;
    for (auto& p : props)
        walkJson (p, [&] (const juce::var& v)
        {
            if (jstr (v, "label") == "Categories")
                if (auto* opts = v.getProperty ("options", {}).getArray())
                    for (auto& o : *opts)
                        cats.addIfNotAlreadyThere (jstr (o, "value").toLowerCase());
        });
    return cats;
}

static SampleInfo sampleFromJson (const juce::var& j, const juce::String& pageUrl, const juce::String& base,
                                  const juce::StringArray& categories)
{
    SampleInfo s;
    s.slug = jstr (j, "slug");
    auto url = jstr (j, "sample_url");
    s.url = canonical (url.isNotEmpty() ? resolve (pageUrl, url) : resolve (base + "/", "samples/" + s.slug));
    s.title = jstr (j, "name").trim().trimCharactersAtEnd (" -").trim();
    s.previewUrl = jstr (j, "sample_mp3_url");
    s.bpm = jstr (j, "tempo").getDoubleValue();
    s.duration = jstr (j, "duration").getDoubleValue();
    if (s.duration <= 0) s.duration = jstr (j, "approximate_duration").getDoubleValue();

    auto key = jstr (j, "key");
    if (key.isNotEmpty())
    {
        auto mode = jstr (j, "mode").toLowerCase();
        s.key = parseKey (key + (mode.isNotEmpty() ? " " + mode : juce::String()));
        if (s.key.isEmpty()) s.key = key + (mode.isNotEmpty() ? " " + mode : juce::String());
    }

    s.author = jstr (j, "user_display_name");
    if (s.author.isEmpty())
    {
        // user_display_name_truncated ends in "..." for long names, the slug may end in a UUID
        auto shown = jstr (j, "user_display_name_truncated");
        auto slugName = jstr (j, "user_slug");
        static const std::regex uuid (R"(-[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$)");
        slugName = juce::String (std::regex_replace (slugName.toStdString(), uuid, ""));
        s.author = shown.isNotEmpty() && ! shown.endsWith ("...") ? shown : slugName;
    }
    if (auto* user = j.getProperty ("user", {}).getDynamicObject())
        if (s.author.isEmpty()) s.author = user->getProperty ("display_name").toString();

    if (auto* tags = j.getProperty ("tag_list", {}).getArray())
        for (auto& t : *tags) s.tags.addIfNotAlreadyThere (t.toString());
    if (auto* tags = j.getProperty ("sample_tags", {}).getArray())
        for (auto& t : *tags) s.tags.addIfNotAlreadyThere (jstr (t, "name"));
    s.tags.removeEmptyStrings();

    s.category = jstr (j, "category_name");
    if (s.category.isEmpty())
        if (auto* c = j.getProperty ("category", {}).getDynamicObject())
            s.category = c->getProperty ("name").toString();
    if (s.category.isEmpty())
        for (auto& t : s.tags)
            if (categories.contains (t.toLowerCase())) { s.category = t; break; }
    return s;
}

juce::Array<SampleInfo> parseListing (const HtmlDocument& doc, const juce::String& pageUrl, const juce::String& base)
{
    auto props = reactProps (doc);
    juce::Array<SampleInfo> results;
    if (! props.empty())
    {
        auto cats = categoryNames (props);
        juce::StringArray seen;
        for (auto& p : props)
        {
            // The listing is the "samples" array; collection previews etc. are skipped
            walkJson (p, [&] (const juce::var& v)
            {
                auto* o = v.getDynamicObject();
                if (o == nullptr || ! o->hasProperty ("samples")) return;
                if (auto* arr = o->getProperty ("samples").getArray())
                    for (auto& item : *arr)
                        if (looksLikeSample (item))
                        {
                            auto s = sampleFromJson (item, pageUrl, base, cats);
                            if (s.slug.isNotEmpty() && ! seen.contains (s.slug))
                            {
                                seen.add (s.slug);
                                results.add (s);
                            }
                        }
            });
        }
    }
    if (results.isEmpty())
        results = parseListingHtml (doc, pageUrl, base);
    return results;
}

SampleInfo parseSamplePage (const HtmlDocument& doc, const juce::String& pageUrl, const juce::String& base)
{
    auto s = parseSamplePageHtml (doc, pageUrl, base);
    auto props = reactProps (doc);
    if (props.empty() || s.slug.isEmpty())
        return s;

    auto cats = categoryNames (props);
    juce::var match;
    for (auto& p : props)
        walkJson (p, [&] (const juce::var& v)
        {
            if (match.isVoid() && looksLikeSample (v) && jstr (v, "slug") == s.slug)
                match = v;
        });
    if (match.isVoid())
        return s;

    auto j = sampleFromJson (match, pageUrl, base, cats);
    // The JSON is the site's own data, so it wins over what was scraped from markup
    if (j.title.isNotEmpty())      s.title = j.title;
    if (j.bpm > 0)                 s.bpm = j.bpm;
    if (j.key.isNotEmpty())        s.key = j.key;
    if (j.duration > 0)            s.duration = j.duration;
    if (j.author.isNotEmpty())     s.author = j.author;
    if (j.category.isNotEmpty())   s.category = j.category;
    if (j.previewUrl.isNotEmpty()) s.previewUrl = j.previewUrl;
    if (! j.tags.isEmpty())        s.tags = j.tags;
    return s;
}

static juce::Array<SampleInfo> parseListingHtml (const HtmlDocument& doc, const juce::String& pageUrl, const juce::String& base)
{
    juce::StringArray order;
    std::map<juce::String, std::vector<const HtmlNode*>> anchors;

    for (auto* n : doc.nodes())
    {
        if (n->tag != "a" || ! n->hasAttr ("href")) continue;
        auto slug = sampleSlug (resolve (pageUrl, n->attr ("href")), base);
        if (slug.isEmpty()) continue;
        if (! anchors.count (slug)) order.add (slug);
        anchors[slug].push_back (n);
    }

    juce::Array<SampleInfo> results;
    for (auto& slug : order)
    {
        auto* first = anchors[slug].front();
        auto* card = cardFor (first, base, pageUrl);
        SampleInfo s;
        s.slug = slug;
        s.url = canonical (resolve (pageUrl, first->attr ("href")));

        juce::StringArray candidates;
        std::vector<const HtmlNode*> heads;
        collectTag (*card, { "h2", "h3", "h4", "h5", "h6", "strong" }, heads);
        for (auto* h : heads) candidates.add (h->innerText());
        for (auto* a : anchors[slug])
        {
            juce::StringArray parts;
            a->collectText (parts);
            if (parts.size() == 1) candidates.add (parts[0]);
        }
        std::vector<const HtmlNode*> imgs;
        collectTag (*card, { "img" }, imgs);
        for (auto* im : imgs) if (im->hasAttr ("alt")) candidates.add (im->attr ("alt"));

        for (auto& c : candidates)
        {
            auto t = cleanTitle (c);
            if (t.isNotEmpty() && ! isStat (t) && ! t.equalsIgnoreCase ("download"))
            {
                s.title = t;
                break;
            }
        }
        if (s.title.isEmpty())
            s.title = slug.replaceCharacter ('-', ' ');

        juce::StringArray tokens;
        card->collectText (tokens);
        statsFromTokens (s, tokens, tokens.size());

        juce::StringArray tags;
        std::vector<const HtmlNode*> links;
        collectAnchors (*card, links);
        for (auto* a : links)
            if (a->attr ("href").contains ("/tag/"))
                tags.add (a->innerText());
        if (tags.isEmpty())
        {
            std::vector<const HtmlNode*> lis;
            collectTag (*card, { "li" }, lis);
            for (auto* li : lis) tags.add (li->innerText());
        }
        s.tags = uniqueNonStat (tags);
        s.author = authorFrom (tokens);
        s.previewUrl = findPreviewIn (*card, pageUrl);
        results.add (s);
    }
    return results;
}

static SampleInfo parseSamplePageHtml (const HtmlDocument& doc, const juce::String& pageUrl, const juce::String& base)
{
    SampleInfo s;
    s.url = canonical (pageUrl);
    s.slug = sampleSlug (pageUrl, base);
    if (s.slug.isEmpty())
        s.slug = pathOf (pageUrl).fromLastOccurrenceOf ("/", false, false);

    juce::String ogTitle;
    if (auto* og = doc.findMeta ("property", "og:title"))
        ogTitle = cleanTitle (og->attr ("content"));

    const HtmlNode* h1 = nullptr;
    for (auto* h : doc.findAll ("h1"))
    {
        auto t = h->innerText();
        if (t.isEmpty()) continue;
        if (h1 == nullptr) h1 = h;
        if (ogTitle.isNotEmpty() && ogTitle.containsIgnoreCase (t)) { h1 = h; break; }
    }
    s.title = h1 != nullptr ? cleanTitle (h1->innerText()) : ogTitle;
    if (s.title.isEmpty())
        s.title = s.slug.replaceCharacter ('-', ' ');

    for (auto* script : doc.findAll ("script"))
    {
        if (! script->attr ("type").equalsIgnoreCase ("application/ld+json") || script->children.empty())
            continue;
        auto v = juce::JSON::parse (script->children.front()->text);
        auto kw = v.getProperty ("keywords", {});
        if (kw.isString())
            s.tags = uniqueNonStat (juce::StringArray::fromTokens (kw.toString(), ",", ""));
    }

    const int start = h1 != nullptr ? doc.indexOf (h1) : 0;
    const auto& nodes = doc.nodes();

    for (int i = 0; i < start; ++i)
        if (nodes[(size_t) i]->tag == "a" && nodes[(size_t) i]->attr ("href").contains ("/categories/"))
            s.category = nodes[(size_t) i]->innerText();

    juce::StringArray tokens, tagLinks;
    for (size_t i = (size_t) (h1 != nullptr ? start + 1 : 0); i < nodes.size(); ++i)
    {
        auto* n = nodes[i];
        if (h1 != nullptr && n->isInside (h1))
            continue;
        if (n->tag == "a" && n->hasAttr ("href"))
        {
            auto href = n->attr ("href");
            auto other = sampleSlug (resolve (pageUrl, href), base);
            if (other.isNotEmpty() && other != s.slug)
                break;   // related samples start here
            if (href.contains ("/tag/"))
                tagLinks.add (n->innerText());
            if (s.category.isEmpty() && href.contains ("/categories/"))
                s.category = n->innerText();
        }
        else if (n->isText())
        {
            auto* p = n->parent;
            if (p != nullptr && (p->tag == "script" || p->tag == "style" || p->tag == "noscript" || p->tag == "template"))
                continue;
            auto t = n->text.trim();
            if (t.isNotEmpty()) tokens.add (t);
        }
        if (tokens.size() > 400) break;
    }

    static const std::regex counter (R"(^[\d,.]+\s*[kK]?\s*(plays?|downloads?)\b.*)", std::regex::icase);
    int cut = 60;
    for (int i = 0; i < tokens.size(); ++i)
        if (rx (tokens[i], counter)) { cut = i; break; }
    statsFromTokens (s, tokens, cut);

    s.author = authorFrom (tokens);
    if (! tagLinks.isEmpty())
        s.tags = uniqueNonStat (tagLinks);

    for (auto prop : { "og:audio", "og:audio:secure_url", "og:audio:url" })
        if (auto* m = doc.findMeta ("property", prop))
            if (m->attr ("content").isNotEmpty()) { s.previewUrl = resolve (pageUrl, m->attr ("content")); break; }
    if (s.previewUrl.isEmpty())
        s.previewUrl = findPreviewIn (doc.root(), pageUrl);
    return s;
}

DownloadControl findDownloadControl (const HtmlDocument& doc, const juce::String& pageUrl,
                                     const juce::String& base, const juce::String& slug)
{
    juce::String csrf;
    if (auto* m = doc.findMeta ("name", "csrf-token"))
        csrf = m->attr ("content");

    std::vector<std::pair<int, DownloadControl>> found;
    auto consider = [&] (DownloadControl c, int score)
    {
        if (! sameSite (c.url, base)) return;    // never start from a CDN / preview URL
        auto parts = juce::StringArray::fromTokens (pathOf (c.url), "/", "");
        parts.removeEmptyStrings();
        if (parts.size() >= 2 && parts[0] == "samples" && parts[1] != slug)
            return;                               // a related sample's button
        for (auto p : { "users", "sign_in", "sign_up", "login", "pricing", "plans" })
            if (parts.contains (p)) return;
        if (c.method == "GET" && ! c.url.containsChar ('?') && canonical (c.url) == canonical (pageUrl))
            return;                               // just links back to the page
        if (slug.isNotEmpty() && parts.contains (slug))
            score += 10;
        found.push_back ({ score, c });
    };

    for (auto* form : doc.findAll ("form"))
    {
        auto action = resolve (pageUrl, form->attr ("action").isNotEmpty() ? form->attr ("action") : pageUrl);
        if (! pathOf (action).containsIgnoreCase ("download")) continue;
        DownloadControl c;
        c.url = action;
        c.method = form->attr ("method").isNotEmpty() ? form->attr ("method").toUpperCase() : "GET";
        std::vector<const HtmlNode*> inputs;
        collectTag (*form, { "input" }, inputs);
        for (auto* in : inputs)
            if (in->hasAttr ("name")) c.form.set (in->attr ("name"), in->attr ("value"));
        if (c.method == "POST" && csrf.isNotEmpty() && ! c.form.containsKey ("authenticity_token"))
            c.form.set ("authenticity_token", csrf);
        c.foundVia = "form";
        consider (c, 5);
    }

    for (auto* n : doc.nodes())
    {
        if (n->tag != "a" && n->tag != "button") continue;
        juce::String href;
        for (auto k : { "href", "data-url", "data-href", "data-download-url", "formaction" })
            if (n->attr (k).isNotEmpty()) { href = n->attr (k); break; }
        if (href.isEmpty() || href.startsWith ("#") || href.startsWithIgnoreCase ("javascript:") || href.startsWithIgnoreCase ("mailto:"))
            continue;
        auto full = resolve (pageUrl, href);
        auto label = (n->innerText() + " " + n->attr ("class") + " " + n->attr ("id")).toLowerCase();
        auto path = pathOf (full).toLowerCase();
        if (! path.contains ("download") && ! label.contains ("download")) continue;
        if (! path.contains ("download") && sampleSlug (full, base) != slug) continue;

        DownloadControl c;
        c.url = full;
        auto dm = n->attr ("data-method").toUpperCase();
        if (dm.isNotEmpty() && dm != "GET")
        {
            c.method = "POST";
            c.form.set ("_method", dm.toLowerCase());
            c.form.set ("authenticity_token", csrf);
        }
        c.foundVia = "<" + n->tag + "> " + label.substring (0, 40).trim();
        consider (c, path.contains ("download") ? 4 : 2);
    }

    if (found.empty()) return {};
    std::stable_sort (found.begin(), found.end(), [] (auto& a, auto& b) { return a.first > b.first; });
    return found.front().second;
}

int loginState (const HtmlDocument& doc)
{
    bool signIn = false;
    for (auto* a : doc.findAll ("a"))
    {
        auto h = a->attr ("href").toLowerCase();
        if (h.contains ("sign_out") || h.contains ("logout") || h.contains ("log_out")) return 1;
        if (h.contains ("sign_in") || h.contains ("/login")) signIn = true;
    }
    return signIn ? 0 : -1;
}

juce::String nextPageUrl (const HtmlDocument& doc, const juce::String& pageUrl)
{
    // React on Rails pages: {"pagyMetadata": {"next_url": "/samples?page=2&..."}}
    for (auto& props : reactProps (doc))
    {
        juce::String found;
        walkJson (props, [&] (const juce::var& v)
        {
            if (found.isEmpty())
                if (auto* o = v.getDynamicObject())
                    if (o->hasProperty ("pagyMetadata"))
                    {
                        auto next = o->getProperty ("pagyMetadata").getProperty ("next_url", {}).toString();
                        if (next.isNotEmpty() && next != "null")
                            found = resolve (pageUrl, next);
                    }
        });
        if (found.isNotEmpty())
            return found;
    }
    for (auto* a : doc.findAll ("a"))
        if (a->attr ("rel").equalsIgnoreCase ("next") && a->attr ("href").isNotEmpty())
            return resolve (pageUrl, a->attr ("href"));
    return {};
}
} // namespace sfparse

//==============================================================================
RobotsRules::RobotsRules (const juce::String& txt, const juce::StringArray& agents)
{
    struct Group { juce::StringArray agents; std::vector<Rule> rules; double delay = 0; };
    std::vector<Group> groups;
    bool lastWasAgent = false;

    for (auto line : juce::StringArray::fromLines (txt))
    {
        line = line.upToFirstOccurrenceOf ("#", false, false).trim();
        if (! line.containsChar (':')) continue;
        auto key = line.upToFirstOccurrenceOf (":", false, false).trim().toLowerCase();
        auto value = line.fromFirstOccurrenceOf (":", false, false).trim();

        if (key == "user-agent")
        {
            if (! lastWasAgent || groups.empty()) groups.push_back ({});
            groups.back().agents.add (value.toLowerCase());
            lastWasAgent = true;
            continue;
        }
        lastWasAgent = false;
        if (groups.empty()) continue;
        if (key == "allow" || key == "disallow")
        {
            if (value.isEmpty())
            {
                if (key == "disallow") continue;   // "Disallow:" with nothing = allow all
            }
            groups.back().rules.push_back ({ value, key == "allow" });
        }
        else if (key == "crawl-delay")
            groups.back().delay = value.getDoubleValue();
    }

    const Group* chosen = nullptr;
    for (auto& g : groups)
        for (auto& a : g.agents)
            for (auto& mine : agents)
                if (a != "*" && mine.toLowerCase().contains (a))
                    chosen = chosen != nullptr ? chosen : &g;
    if (chosen == nullptr)
        for (auto& g : groups)
            if (g.agents.contains ("*")) { chosen = &g; break; }

    if (chosen != nullptr)
    {
        rules = chosen->rules;
        delay = chosen->delay;
    }
}

bool RobotsRules::matches (const juce::String& pattern, const juce::String& path)
{
    // '*' matches anything, '$' at the end anchors
    auto anchored = pattern.endsWithChar ('$');
    auto pat = anchored ? pattern.dropLastCharacters (1) : pattern;
    auto pieces = juce::StringArray::fromTokens (pat, "*", "");
    int pos = 0;
    for (int i = 0; i < pieces.size(); ++i)
    {
        auto& piece = pieces[i];
        if (i == 0)
        {
            if (! path.startsWith (piece)) return false;
            pos = piece.length();
            continue;
        }
        if (piece.isEmpty()) continue;
        auto at = path.indexOf (pos, piece);
        if (at < 0) return false;
        pos = at + piece.length();
    }
    if (anchored)
        return pat.endsWithChar ('*') || pos == path.length();
    return true;
}

bool RobotsRules::allows (const juce::String& path) const
{
    if (everything >= 0) return everything == 1;
    int bestLen = -1;
    bool allowed = true;
    for (auto& r : rules)
    {
        if (! matches (r.pattern, path)) continue;
        if (r.pattern.length() > bestLen || (r.pattern.length() == bestLen && r.allow))
        {
            bestLen = r.pattern.length();
            allowed = r.allow;
        }
    }
    return allowed;
}
