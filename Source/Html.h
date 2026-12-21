#pragma once

#include <juce_core/juce_core.h>
#include <memory>
#include <vector>

// Small forgiving HTML tree builder. Good enough for pulling links, text and
// attributes out of a web page; not a browser.
struct HtmlNode
{
    juce::String tag;        // lower case, empty for text nodes
    juce::String text;       // text nodes only, entities decoded
    juce::StringPairArray attrs { false };
    HtmlNode* parent = nullptr;
    std::vector<std::unique_ptr<HtmlNode>> children;

    bool isText() const noexcept               { return tag.isEmpty(); }
    juce::String attr (const juce::String& name) const { return attrs.getValue (name, {}); }
    bool hasAttr (const juce::String& name) const      { return attrs.containsKey (name); }

    // all non-empty text pieces under this node, in order (skips script/style)
    void collectText (juce::StringArray& out) const;
    juce::String innerText() const;
    bool isInside (const HtmlNode* ancestor) const;
};

class HtmlDocument
{
public:
    explicit HtmlDocument (const juce::String& html);

    const HtmlNode& root() const noexcept           { return rootNode; }
    // every node in document order (pre-order), root excluded
    const std::vector<const HtmlNode*>& nodes() const noexcept { return order; }
    int indexOf (const HtmlNode* n) const;

    std::vector<const HtmlNode*> findAll (const juce::String& tag) const;
    const HtmlNode* findFirst (const juce::String& tag) const;
    const HtmlNode* findMeta (const juce::String& attrName, const juce::String& value) const;

    static juce::String decodeEntities (const juce::String& s);

private:
    HtmlNode rootNode;
    std::vector<const HtmlNode*> order;
};
