#include "SampleList.h"

namespace
{
    constexpr int rowHeight = 34;
    constexpr int headerHeight = 20;

    juce::String lengthText (double s)
    {
        if (s <= 0) return "-";
        if (s < 60) return juce::String (s, s < 10 ? 2 : 1) + "s";
        return juce::String ((int) s / 60) + ":" + juce::String ((int) s % 60).paddedLeft ('0', 2);
    }

    juce::String sharpNote (const juce::String& key)
    {
        auto n = key.upToFirstOccurrenceOf (" ", false, false);
        static const juce::StringPairArray flats = []
        {
            juce::StringPairArray m;
            m.set ("Db", "C#"); m.set ("Eb", "D#"); m.set ("Gb", "F#"); m.set ("Ab", "G#"); m.set ("Bb", "A#");
            m.set ("Cb", "B"); m.set ("Fb", "E");
            return m;
        }();
        return flats.containsKey (n) ? flats[n] : n;
    }

    bool isLoop (const SampleInfo& s)
    {
        for (auto& t : s.tags)
        {
            if (t.containsIgnoreCase ("one shot") || t.containsIgnoreCase ("one-shot")) return false;
            if (t.containsIgnoreCase ("loop")) return true;
        }
        return s.bpm > 0 && s.duration >= 1.5;
    }

    void drawMiniWave (juce::Graphics& g, juce::Rectangle<float> r, const Peaks& peaks,
                       juce::Colour played, juce::Colour rest, float progress)
    {
        if (peaks == nullptr || peaks->empty())
        {
            g.setColour (colours::faint.withAlpha (0.6f));
            for (float x = r.getX(); x < r.getRight(); x += 4.0f)
                g.fillRect (x, r.getCentreY(), 2.0f, 1.0f);
            return;
        }
        const int cols = juce::jmax (1, (int) r.getWidth() / 2);
        const auto& p = *peaks;
        for (int i = 0; i < cols; ++i)
        {
            const size_t a = p.size() * (size_t) i / (size_t) cols;
            const size_t b = juce::jmax (a + 1, p.size() * (size_t) (i + 1) / (size_t) cols);
            float m = 0.0f;
            for (size_t k = a; k < b && k < p.size(); ++k) m = juce::jmax (m, p[k]);
            auto h = juce::jmax (1.0f, m * r.getHeight());
            g.setColour ((float) i / (float) cols < progress ? played : rest);
            g.fillRect (r.getX() + (float) i * 2.0f, r.getCentreY() - h * 0.5f, 1.0f, h);
        }
    }
}

Columns Columns::forWidth (int width, int height)
{
    Columns c;
    juce::Rectangle<int> r (0, 0, width, height);
    c.play = r.removeFromLeft (28);
    c.action = r.removeFromRight (34);
    c.length = r.removeFromRight (52);
    c.key = r.removeFromRight (50);
    c.bpm = r.removeFromRight (44);
    r.removeFromRight (10);
    c.wave = r.removeFromRight (juce::jlimit (80, 220, r.getWidth() / 3));
    r.removeFromRight (12);
    c.name = r;
    return c;
}

//==============================================================================
class SampleList::Header : public juce::Component
{
public:
    explicit Header (SampleList& o) : owner (o) {}

    void paint (juce::Graphics& g) override
    {
        g.fillAll (colours::bg1);
        g.setColour (colours::edgeDark);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);

        auto c = Columns::forWidth (getWidth() - owner.list.getViewport()->getScrollBarThickness(), getHeight());
        g.setFont (Theme::ui (10.5f));
        auto label = [&] (const juce::String& t, juce::Rectangle<int> r, juce::Justification j, int sortKey)
        {
            bool active = owner.filters.sort == sortKey;
            g.setColour (active ? colours::text : colours::dim);
            g.drawText (t, r.reduced (2, 0), j);
            if (active && sortKey != Filters::relevance)
            {
                auto w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t);
                auto x = j == juce::Justification::centredRight ? (float) r.getRight() - 2.0f - w - 7.0f
                                                                : (float) r.getX() + 2.0f + w + 3.0f;
                juce::Path tri;
                tri.addTriangle (x, (float) r.getCentreY() - 1.5f, x + 5.0f, (float) r.getCentreY() - 1.5f,
                                 x + 2.5f, (float) r.getCentreY() + 1.5f);
                g.fillPath (tri);
            }
        };
        label ("Name", c.name, juce::Justification::centredLeft, Filters::name);
        label ("Waveform", c.wave, juce::Justification::centredLeft, -1);
        label ("BPM", c.bpm, juce::Justification::centredRight, Filters::bpm);
        label ("Key", c.key.withTrimmedLeft (10), juce::Justification::centredLeft, -1);
        label ("Length", c.length, juce::Justification::centredRight, Filters::length);
    }

private:
    SampleList& owner;
};

//==============================================================================
class SampleList::Row : public juce::Component, public juce::TooltipClient
{
public:
    explicit Row (SampleList& o) : owner (o) {}

    void update (int rowNumber, bool isSelected)
    {
        index = rowNumber;
        selected = isSelected;
        repaint();

        // a download started by dragging finished while the mouse is still held: carry on into FL
        if (waitingToDrag)
            if (auto* r = row())
            {
                bool held = juce::ModifierKeys::getCurrentModifiersRealtime().isLeftButtonDown();
                if (r->state == ::Row::State::done && r->file.existsAsFile() && held)
                {
                    waitingToDrag = false;
                    dragged = true;
                    auto path = r->file.getFullPathName();
                    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Row> (this), path]
                    {
                        if (safe != nullptr)
                            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ path }, false, safe.getComponent());
                    });
                }
                else if (r->state != ::Row::State::working || ! held)
                    waitingToDrag = r->state == ::Row::State::working && held;
            }
    }

    const ::Row* row() const
    {
        if (! juce::isPositiveAndBelow (index, (int) owner.ids.size())) return nullptr;
        return owner.proc.find (owner.currentView, owner.ids[(size_t) index]);
    }

    juce::String getTooltip() override
    {
        auto* r = row();
        if (r == nullptr) return {};
        auto pos = getMouseXYRelative();
        auto c = Columns::forWidth (getWidth(), getHeight());
        if (c.action.contains (pos))
        {
            switch (r->state)
            {
                case ::Row::State::done:    return "Drag into FL Studio";
                case ::Row::State::working: return "Downloading";
                case ::Row::State::failed:  return "Failed, click to try again";
                case ::Row::State::none:    break;
            }
            return owner.proc.settings().downloadOnDrag ? "Download, or drag to download and drop into FL (uses one credit)"
                                                        : "Download (uses one Sample Focus credit)";
        }
        if (c.name.contains (pos) && r->info.tags.size() > 0)
            return r->info.tags.joinIntoString (", ");
        return {};
    }

    void paint (juce::Graphics& g) override
    {
        auto* r = row();
        if (r == nullptr) return;

        auto& proc = owner.proc;
        const bool isLoaded = proc.loadedId() == r->id;
        const bool playing = isLoaded && proc.isPlaying();
        const bool over = isMouseOver (true);

        g.fillAll (selected ? colours::selected : over ? juce::Colour (0xff20252a)
                                                       : (index % 2 ? juce::Colour (0xff1d2125) : colours::bg0));
        if (selected)
        {
            g.setColour (colours::accent);
            g.fillRect (0, 0, 2, getHeight());
        }

        auto c = Columns::forWidth (getWidth(), getHeight());

        // play state
        auto pa = c.play.toFloat().withSizeKeepingCentre (11.0f, 11.0f).translated (2.0f, 0.0f);
        if (r->previewLoading)
        {
            g.setColour (colours::dim);
            for (int i = 0; i < 3; ++i)
                g.fillRect (pa.getX() + (float) i * 4.0f, pa.getCentreY() - 1.0f, 2.0f, 2.0f);
        }
        else
        {
            auto icon = playing ? icons::pause() : icons::play();
            g.setColour (playing ? colours::accent : (over || selected ? colours::text : colours::faint));
            g.fillPath (icon, icon.getTransformToScaleToFit (pa, true));
        }

        // name + tags
        auto nameArea = c.name.withTrimmedLeft (2);
        g.setFont (Theme::ui (12.0f));
        g.setColour (colours::text);
        g.drawText (r->info.title, nameArea.withHeight (getHeight() / 2 + 2).withTrimmedTop (3), juce::Justification::bottomLeft, true);

        juce::String sub = r->info.tags.joinIntoString ("  ").toLowerCase();
        if (owner.currentView == View::library)
            sub = r->file.getParentDirectory().getFileName() + "  " + r->file.getFileExtension().substring (1).toUpperCase();
        g.setFont (Theme::ui (10.5f));
        g.setColour (r->state == ::Row::State::failed ? colours::error.withAlpha (0.8f) : colours::faint);
        g.drawText (sub, nameArea.withTrimmedTop (getHeight() / 2 + 3).withHeight (13), juce::Justification::topLeft, true);

        // mini waveform
        if (r->peaks == nullptr)
            owner.proc.requestPeaks (owner.currentView, r->id);
        auto wave = c.wave.toFloat().reduced (0.0f, 7.0f);
        auto progress = isLoaded ? (float) proc.position() : 0.0f;
        drawMiniWave (g, wave, r->peaks, colours::accent,
                      selected || isLoaded ? colours::accent.withAlpha (0.45f) : colours::wave, progress);

        // numbers
        g.setFont (Theme::mono (11.5f));
        g.setColour (colours::text.withAlpha (0.9f));
        g.drawText (r->info.bpm > 0 ? r->info.bpmText() : "-", c.bpm.withTrimmedRight (2), juce::Justification::centredRight);
        g.drawText (r->info.key.isNotEmpty() ? r->info.keyShort() : "-", c.key.withTrimmedLeft (10), juce::Justification::centredLeft);
        g.setColour (colours::dim);
        g.drawText (lengthText (r->info.duration), c.length.withTrimmedRight (2), juce::Justification::centredRight);

        // action
        auto aa = c.action.toFloat().withSizeKeepingCentre (14.0f, 14.0f);
        juce::Path icon;
        juce::Colour ic = over ? colours::text : colours::dim;
        switch (r->state)
        {
            case ::Row::State::none:    icon = icons::download(); break;
            case ::Row::State::done:    icon = icons::grip(); ic = colours::ok.withAlpha (0.9f); break;
            case ::Row::State::failed:  icon = icons::warning(); ic = colours::error; break;
            case ::Row::State::working:
                g.setColour (colours::accent);
                for (int i = 0; i < 3; ++i)
                    g.fillRect (aa.getX() + 1.0f + (float) i * 5.0f, aa.getCentreY() - 1.0f, 2.0f, 2.0f);
                break;
        }
        if (! icon.isEmpty())
        {
            g.setColour (ic);
            g.fillPath (icon, icon.getTransformToScaleToFit (aa, true));
        }

        g.setColour (colours::edgeDark.withAlpha (0.7f));
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    void mouseMove (const juce::MouseEvent& e) override
    {
        auto* r = row();
        auto c = Columns::forWidth (getWidth(), getHeight());
        bool canDrag = r != nullptr && r->state == ::Row::State::done;
        setMouseCursor (canDrag && c.action.contains (e.getPosition()) ? juce::MouseCursor::DraggingHandCursor
                                                                         : juce::MouseCursor::NormalCursor);
    }

    void mouseUp (const juce::MouseEvent&) override { waitingToDrag = false; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragged = false;
        waitingToDrag = false;
        auto* r = row();
        if (r == nullptr) return;
        auto id = r->id;
        owner.list.selectRow (index);
        owner.grabListFocus();

        auto c = Columns::forWidth (getWidth(), getHeight());
        if (c.play.contains (e.getPosition()) && owner.onPlay)
            owner.onPlay (id);
        else if (c.action.contains (e.getPosition()) && r->state != ::Row::State::done
                 && r->state != ::Row::State::working && owner.onDownload)
            owner.onDownload (id);
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        auto c = Columns::forWidth (getWidth(), getHeight());
        if (! c.play.contains (e.getPosition()) && ! c.action.contains (e.getPosition()))
            if (auto* r = row(); r != nullptr && owner.onPlay)
                owner.onPlay (r->id);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* r = row();
        if (dragged || r == nullptr || e.getDistanceFromDragStart() < 5)
            return;
        if (r->state == ::Row::State::none && owner.currentView == View::results
            && owner.proc.settings().downloadOnDrag && owner.onDownload)
        {
            dragged = true;
            waitingToDrag = true;
            owner.onDownload (r->id);
            return;
        }
        if (r->state != ::Row::State::done || ! r->file.existsAsFile())
            return;
        dragged = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ r->file.getFullPathName() }, false, this);
    }

private:
    SampleList& owner;
    int index = -1;
    bool selected = false, dragged = false, waitingToDrag = false;
};

//==============================================================================
SampleList::SampleList (SampleFocusProcessor& p) : proc (p)
{
    header = std::make_unique<Header> (*this);
    addAndMakeVisible (*header);

    list.setModel (this);
    list.setRowHeight (rowHeight);
    list.setOutlineThickness (0);
    list.setColour (juce::ListBox::backgroundColourId, colours::bg0);
    list.getViewport()->setScrollBarThickness (9);
    list.setWantsKeyboardFocus (true);
    addAndMakeVisible (list);

    emptyText.setFont (Theme::ui (12.0f));
    emptyText.setColour (juce::Label::textColourId, colours::faint);
    emptyText.setJustificationType (juce::Justification::centred);
    emptyText.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (emptyText);
}

SampleList::~SampleList() = default;

void SampleList::setView (View v)
{
    if (currentView == v) return;
    currentView = v;
    list.deselectAllRows();
    refresh();
}

bool SampleList::passes (const ::Row& r) const
{
    auto& s = r.info;
    if (filters.type == Filters::loops && ! isLoop (s))    return false;
    if (filters.type == Filters::oneShots && isLoop (s))   return false;
    if (filters.bpmMin > 0 && (s.bpm <= 0 || s.bpm < filters.bpmMin)) return false;
    if (filters.bpmMax > 0 && (s.bpm <= 0 || s.bpm >= filters.bpmMax)) return false;
    if (filters.keyNote.isNotEmpty() && sharpNote (s.key) != filters.keyNote) return false;
    if (currentView == View::library && filters.folder.isNotEmpty()
        && r.file.getParentDirectory().getFileName() != filters.folder) return false;
    return true;
}

void SampleList::refresh()
{
    auto keep = selectedId();
    auto& rows = proc.rows (currentView);

    std::vector<const ::Row*> visible;
    for (auto& r : rows)
        if (passes (r)) visible.push_back (&r);

    auto byText = [] (const ::Row* a, const ::Row* b) { return a->info.title.compareNatural (b->info.title) < 0; };
    switch (filters.sort)
    {
        case Filters::name:   std::stable_sort (visible.begin(), visible.end(), byText); break;
        case Filters::bpm:    std::stable_sort (visible.begin(), visible.end(), [] (auto* a, auto* b) { return a->info.bpm < b->info.bpm; }); break;
        case Filters::length: std::stable_sort (visible.begin(), visible.end(), [] (auto* a, auto* b) { return a->info.duration < b->info.duration; }); break;
        default: break;
    }

    ids.clear();
    for (auto* r : visible) ids.push_back (r->id);

    list.updateContent();
    notifySelection = false;
    if (keep.isNotEmpty())
        selectId (keep, false);
    notifySelection = true;
    list.repaint();
    header->repaint();

    if (! ids.empty())
        emptyText.setText ({}, juce::dontSendNotification);
    else if (currentView == View::library)
        emptyText.setText (rows.empty() ? "Nothing downloaded yet. Search, listen, and press the arrow on a row to download."
                                        : "No downloads match these filters.", juce::dontSendNotification);
    else
        emptyText.setText (rows.empty() ? (proc.isSearching() ? "Searching..." : "Search Sample Focus above, or pick a tag on the left.")
                                        : "No results match these filters.", juce::dontSendNotification);
}

juce::String SampleList::selectedId() const
{
    auto row = list.getSelectedRow();
    return juce::isPositiveAndBelow (row, (int) ids.size()) ? ids[(size_t) row] : juce::String();
}

void SampleList::selectId (const juce::String& id, bool notify)
{
    auto prev = notifySelection;
    notifySelection = notify;
    for (size_t i = 0; i < ids.size(); ++i)
        if (ids[i] == id)
        {
            list.selectRow ((int) i);
            notifySelection = prev;
            return;
        }
    list.deselectAllRows();
    notifySelection = prev;
}

juce::Component* SampleList::refreshComponentForRow (int rowNumber, bool isSelected, juce::Component* existing)
{
    if (rowNumber >= getNumRows())
    {
        delete existing;
        return nullptr;
    }
    auto* row = dynamic_cast<Row*> (existing);
    if (row == nullptr)
    {
        delete existing;
        row = new Row (*this);
    }
    row->update (rowNumber, isSelected);
    return row;
}

void SampleList::selectedRowsChanged (int lastRowSelected)
{
    if (notifySelection && onSelect && juce::isPositiveAndBelow (lastRowSelected, (int) ids.size()))
        onSelect (ids[(size_t) lastRowSelected]);
}

void SampleList::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg0);
}

void SampleList::resized()
{
    auto r = getLocalBounds();
    header->setBounds (r.removeFromTop (headerHeight));
    list.setBounds (r);
    emptyText.setBounds (r.withTrimmedTop (30).withHeight (40).reduced (20, 0));
}
