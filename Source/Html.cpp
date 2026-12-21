#include "Html.h"
#include <string>

namespace
{
    bool isVoid (const juce::String& t)
    {
        static const juce::StringArray voids { "area", "base", "br", "col", "embed", "hr", "img", "input",
                                               "link", "meta", "param", "source", "track", "wbr" };
        return voids.contains (t);
    }

    bool isRawText (const juce::String& t)
    {
        return t == "script" || t == "style" || t == "textarea" || t == "noscript" || t == "template";
    }

    void addToOrder (const HtmlNode& n, std::vector<const HtmlNode*>& out)
    {
        for (auto& c : n.children)
        {
            out.push_back (c.get());
            addToOrder (*c, out);
        }
    }
}

void HtmlNode::collectText (juce::StringArray& out) const
{
    if (isText())
    {
        auto t = text.trim();
        if (t.isNotEmpty())
            out.add (t);
        return;
    }

    if (isRawText (tag))
        return;

    for (auto& c : children)
        c->collectText (out);
}

juce::String HtmlNode::innerText() const
{
    juce::StringArray parts;
    collectText (parts);
    return parts.joinIntoString (" ");
}

bool HtmlNode::isInside (const HtmlNode* ancestor) const
{
    for (auto* p = parent; p != nullptr; p = p->parent)
        if (p == ancestor)
            return true;
    return false;
}

namespace
{
    // juce::String indexing is O(n) on UTF-8, so the parser works on UTF-32.
    using U32 = std::u32string;

    juce::String slice (const U32& s, size_t a, size_t b)
    {
        b = std::min (b, s.size());
        if (a >= b) return {};
        return juce::String (juce::CharPointer_UTF32 ((const juce::CharPointer_UTF32::CharType*) s.data() + a),
                             juce::CharPointer_UTF32 ((const juce::CharPointer_UTF32::CharType*) s.data() + b));
    }

    size_t find (const U32& s, size_t from, const char* needle)
    {
        U32 nd;
        for (auto* c = needle; *c; ++c) nd += (char32_t) *c;
        auto r = s.find (nd, from);
        return r == U32::npos ? s.size() : r;
    }

    size_t findChar (const U32& s, size_t from, char32_t c)
    {
        auto r = s.find (c, from);
        return r == U32::npos ? s.size() : r;
    }

    size_t findCloseTag (const U32& s, size_t from, const juce::String& tag)
    {
        for (size_t i = from; i + 1 < s.size(); ++i)
        {
            if (s[i] != '<' || s[i + 1] != '/') continue;
            bool ok = true;
            for (int k = 0; k < tag.length(); ++k)
            {
                auto c = i + 2 + (size_t) k;
                if (c >= s.size() || juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) s[c]) != tag[k]) { ok = false; break; }
            }
            if (ok) return i;
        }
        return s.size();
    }

    bool isSpace (char32_t c)  { return juce::CharacterFunctions::isWhitespace ((juce::juce_wchar) c); }
}

juce::String HtmlDocument::decodeEntities (const juce::String& in)
{
    if (! in.containsChar ('&'))
        return in;

    auto s = in.toUTF32();
    U32 u (s.getAddress(), s.getAddress() + s.length());
    juce::String out;
    size_t i = 0;

    while (i < u.size())
    {
        if (u[i] == '&')
        {
            auto semi = findChar (u, i, ';');
            if (semi < u.size() && semi - i <= 10)
            {
                auto name = slice (u, i + 1, semi);
                juce::juce_wchar decoded = 0;

                if (name.startsWithChar ('#'))
                    decoded = (juce::juce_wchar) (name[1] == 'x' || name[1] == 'X'
                                                      ? name.substring (2).getHexValue32()
                                                      : name.substring (1).getIntValue());
                else if (name == "amp")  decoded = '&';
                else if (name == "lt")   decoded = '<';
                else if (name == "gt")   decoded = '>';
                else if (name == "quot") decoded = '"';
                else if (name == "apos") decoded = '\'';
                else if (name == "nbsp") decoded = ' ';

                if (decoded != 0)
                {
                    out += juce::String::charToString (decoded);
                    i = semi + 1;
                    continue;
                }
            }
        }
        out += juce::String::charToString ((juce::juce_wchar) u[i]);
        ++i;
    }
    return out;
}

HtmlDocument::HtmlDocument (const juce::String& html)
{
    auto utf32 = html.toUTF32();
    const U32 s (utf32.getAddress(), utf32.getAddress() + utf32.length());
    const size_t n = s.size();
    HtmlNode* current = &rootNode;
    size_t i = 0;

    auto addText = [&] (size_t a, size_t b)
    {
        if (a >= b) return;
        auto node = std::make_unique<HtmlNode>();
        node->text = decodeEntities (slice (s, a, b));
        node->parent = current;
        current->children.push_back (std::move (node));
    };

    auto isNameChar = [] (char32_t c)
    {
        return juce::CharacterFunctions::isLetterOrDigit ((juce::juce_wchar) c) || c == '-' || c == ':';
    };

    while (i < n)
    {
        auto lt = findChar (s, i, '<');
        addText (i, lt);
        if (lt >= n) break;

        if (s.compare (lt, 4, U"<!--") == 0)
        {
            auto end = find (s, lt + 4, "-->");
            i = end >= n ? n : end + 3;
            continue;
        }

        if (lt + 1 < n && (s[lt + 1] == '!' || s[lt + 1] == '?'))
        {
            auto end = findChar (s, lt, '>');
            i = end >= n ? n : end + 1;
            continue;
        }

        if (lt + 1 < n && s[lt + 1] == '/')
        {
            auto end = findChar (s, lt, '>');
            auto name = slice (s, lt + 2, end).trim().toLowerCase();
            for (auto* p = current; p != &rootNode; p = p->parent)
            {
                if (p->tag == name)
                {
                    current = p->parent;
                    break;
                }
            }
            i = end >= n ? n : end + 1;
            continue;
        }

        if (lt + 1 >= n || ! juce::CharacterFunctions::isLetter ((juce::juce_wchar) s[lt + 1]))
        {
            addText (lt, lt + 1);
            i = lt + 1;
            continue;
        }

        size_t p = lt + 1;
        while (p < n && isNameChar (s[p])) ++p;

        auto node = std::make_unique<HtmlNode>();
        node->tag = slice (s, lt + 1, p).toLowerCase();

        bool selfClosing = false;
        while (p < n)
        {
            while (p < n && isSpace (s[p])) ++p;
            if (p >= n) break;
            if (s[p] == '>') { ++p; break; }
            if (s[p] == '/') { selfClosing = true; ++p; continue; }

            auto nameStart = p;
            while (p < n && ! isSpace (s[p]) && s[p] != '=' && s[p] != '>' && s[p] != '/') ++p;
            auto attrName = slice (s, nameStart, p).toLowerCase();
            juce::String value;

            while (p < n && isSpace (s[p])) ++p;
            if (p < n && s[p] == '=')
            {
                ++p;
                while (p < n && isSpace (s[p])) ++p;
                if (p < n && (s[p] == '"' || s[p] == '\''))
                {
                    auto end = findChar (s, p + 1, s[p]);
                    value = slice (s, p + 1, end);
                    p = end >= n ? n : end + 1;
                }
                else
                {
                    auto vs = p;
                    while (p < n && ! isSpace (s[p]) && s[p] != '>') ++p;
                    value = slice (s, vs, p);
                }
            }
            if (attrName.isNotEmpty() && ! node->attrs.containsKey (attrName))
                node->attrs.set (attrName, decodeEntities (value));
            if (nameStart == p) ++p; // stray character, don't loop forever
        }
        i = p;

        auto tag = node->tag;
        node->parent = current;
        auto* raw = node.get();
        current->children.push_back (std::move (node));

        if (isRawText (tag) && ! selfClosing)
        {
            auto closeAt = findCloseTag (s, i, tag);
            if (closeAt > i)
            {
                auto t = std::make_unique<HtmlNode>();
                t->text = slice (s, i, closeAt);
                t->parent = raw;
                raw->children.push_back (std::move (t));
            }
            auto end = findChar (s, closeAt, '>');
            i = end >= n ? n : end + 1;
            continue;
        }

        if (! selfClosing && ! isVoid (tag))
            current = raw;
    }

    addToOrder (rootNode, order);
}

int HtmlDocument::indexOf (const HtmlNode* node) const
{
    for (size_t i = 0; i < order.size(); ++i)
        if (order[i] == node)
            return (int) i;
    return -1;
}

std::vector<const HtmlNode*> HtmlDocument::findAll (const juce::String& tag) const
{
    std::vector<const HtmlNode*> out;
    for (auto* n : order)
        if (n->tag == tag)
            out.push_back (n);
    return out;
}

const HtmlNode* HtmlDocument::findFirst (const juce::String& tag) const
{
    for (auto* n : order)
        if (n->tag == tag)
            return n;
    return nullptr;
}

const HtmlNode* HtmlDocument::findMeta (const juce::String& attrName, const juce::String& value) const
{
    for (auto* n : order)
        if (n->tag == "meta" && n->attr (attrName).equalsIgnoreCase (value))
            return n;
    return nullptr;
}
