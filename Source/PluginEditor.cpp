#include "PluginEditor.h"

namespace
{
    constexpr int topH = 36, dockH = 122, sidebarW = 168;

    const char* keyNotes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    struct BpmRange { const char* label; double lo, hi; };
    const BpmRange bpmRanges[] = { { "Any BPM", 0, 0 }, { "Under 90", 0, 90 }, { "90-110", 90, 110 }, { "110-125", 110, 125 },
                                   { "125-135", 125, 135 }, { "135-150", 135, 150 }, { "150+", 150, 0 } };
}

//==============================================================================
void DragChip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    Theme::drawRaised (g, r, active && isMouseOver(), dragging, false);
    auto icon = icons::grip();
    auto ib = r.removeFromLeft (20.0f).withSizeKeepingCentre (10.0f, 12.0f).translated (4.0f, 0.0f);
    g.setColour (active ? colours::ok : colours::faint);
    g.fillPath (icon, icon.getTransformToScaleToFit (ib, true));
    g.setColour (active ? colours::text : colours::faint);
    g.setFont (Theme::ui (11.5f));
    g.drawText ("Drag to FL", r.withTrimmedRight (6), juce::Justification::centred);
}

void DragChip::mouseDrag (const juce::MouseEvent& e)
{
    if (! active || dragging || e.getDistanceFromDragStart() < 4 || ! fileToDrag)
        return;
    auto f = fileToDrag();
    if (! f.existsAsFile()) return;
    dragging = true;
    repaint();
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this,
                                                                [this] { dragging = false; repaint(); });
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    Theme::drawWell (g, r);
    auto db = juce::Decibels::gainToDecibels (level, -48.0f);
    auto frac = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
    auto inner = r.reduced (1.0f);
    auto filled = inner.withTrimmedTop (inner.getHeight() * (1.0f - frac));
    g.setColour (db > -3.0f ? colours::accent : colours::dim);
    g.fillRect (filled);
}

//==============================================================================
SampleFocusEditor::SampleFocusEditor (SampleFocusProcessor& p)
    : AudioProcessorEditor (p), proc (p), list (p), waveform (p), settingsOverlay (p)
{
    setLookAndFeel (&theme);
    setWantsKeyboardFocus (true);

    // top bar
    sidebarButton.setToggleState (true, juce::dontSendNotification);
    sidebarButton.flat = true;
    sidebarButton.onClick = [this] { showSidebar = sidebarButton.getToggleState(); resized(); };

    searchBox.setFont (Theme::ui (12.0f));
    searchBox.setIndents (24, 5);
    searchBox.setTextToShowWhenEmpty ("Search sounds, tags, BPM, key... or paste a Sample Focus link", colours::faint);
    searchBox.setText (proc.lastQuery(), false);
    searchBox.onReturnKey = [this] { runSearch (searchBox.getText()); };
    searchBox.onEscapeKey = [this] { list.grabListFocus(); };
    searchIcon.flat = true;
    searchIcon.onClick = [this] { runSearch (searchBox.getText()); };

    typeBox.addItemList ({ "All types", "Loops", "One-shots" }, 1);
    for (int i = 0; i < (int) std::size (bpmRanges); ++i) bpmBox.addItem (bpmRanges[i].label, i + 1);
    keyBox.addItem ("Any key", 1);
    for (int i = 0; i < 12; ++i) keyBox.addItem (keyNotes[i], i + 2);
    sortBox.addItemList ({ "Relevance", "Name", "BPM", "Length" }, 1);
    for (auto* c : { &typeBox, &bpmBox, &keyBox, &sortBox })
    {
        c->setSelectedId (1, juce::dontSendNotification);
        c->onChange = [this] { applyFilters(); };
    }
    typeBox.setTooltip ("Loops or one-shots");
    bpmBox.setTooltip ("Tempo range");
    keyBox.setTooltip ("Key (major and minor)");
    sortBox.setTooltip ("Sort order");

    libraryButton.onClick = [this] { libraryButton.getToggleState() ? showLibrary ({}) : showResults(); };
    refreshButton.onClick = [this]
    {
        if (list.view() == View::library) proc.refreshLibrary();
        else if (proc.lastQuery().isNotEmpty()) runSearch (proc.lastQuery());
    };
    settingsButton.onClick = [this] { settingsOverlay.open(); };

    for (juce::Component* c : { (juce::Component*) &sidebarButton, (juce::Component*) &searchBox, (juce::Component*) &searchIcon,
                                (juce::Component*) &typeBox, (juce::Component*) &bpmBox, (juce::Component*) &keyBox,
                                (juce::Component*) &sortBox, (juce::Component*) &libraryButton, (juce::Component*) &refreshButton,
                                (juce::Component*) &settingsButton })
        addAndMakeVisible (c);

    // sidebar + list
    sidebar.onTag = [this] (const juce::String& tag) { searchBox.setText (tag, false); runSearch (tag); sidebar.setActiveTag (tag); };
    sidebar.onResults = [this] { showResults(); };
    sidebar.onFolder = [this] (const juce::String& f) { showLibrary (f); };
    addAndMakeVisible (sidebar);

    list.onSelect = [this] (const juce::String& id) { select (id); };
    list.onPlay = [this] (const juce::String& id) { select (id); togglePlay (id); };
    list.onDownload = [this] (const juce::String& id) { proc.download (list.view(), id); };
    addAndMakeVisible (list);

    // dock
    addAndMakeVisible (waveform);
    playButton.onClick = [this] { if (selected.isNotEmpty()) togglePlay (selected); };
    stopButton.onClick = [this] { proc.stop(); };
    loopButton.setToggleState (proc.isLooping(), juce::dontSendNotification);
    loopButton.onClick = [this] { proc.setLooping (loopButton.getToggleState()); };
    autoButton.setToggleState (proc.autoPreview, juce::dontSendNotification);
    autoButton.onClick = [this] { proc.autoPreview = autoButton.getToggleState(); };
    for (auto* b : { &playButton, &stopButton, &loopButton, &autoButton })
        addAndMakeVisible (b);

    volume.setSliderStyle (juce::Slider::LinearHorizontal);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volume.setRange (-48.0, 6.0, 0.1);
    volume.setDoubleClickReturnValue (true, -3.0);
    volume.setValue (proc.getVolumeDb(), juce::dontSendNotification);
    volume.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " dB"; };
    volume.setPopupDisplayEnabled (true, true, this);
    volume.onValueChange = [this] { proc.setVolumeDb ((float) volume.getValue()); };
    volume.setTooltip ("Preview volume");
    addAndMakeVisible (volume);
    addAndMakeVisible (meter);

    statusLabel.setFont (Theme::ui (11.5f));
    statusLabel.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (statusLabel);

    downloadButton.setTooltip ("Download the selected sample (uses one Sample Focus credit)");
    downloadButton.onClick = [this] { if (selected.isNotEmpty()) proc.download (list.view(), selected); };
    revealButton.setTooltip ("Show the file in Explorer");
    revealButton.onClick = [this] { if (auto* r = selectedRow()) if (r->file.existsAsFile()) r->file.revealToUser(); };
    dragChip.setTooltip ("Drag the downloaded file into FL Studio's Playlist or Channel Rack");
    dragChip.fileToDrag = [this] { auto* r = selectedRow(); return r != nullptr ? r->file : juce::File(); };
    addAndMakeVisible (downloadButton);
    addAndMakeVisible (revealButton);
    addAndMakeVisible (dragChip);

    addChildComponent (settingsOverlay);
    settingsOverlay.onClosed = [this] { list.grabListFocus(); };

    proc.addChangeListener (this);
    changeListenerCallback (nullptr);

    setResizable (true, true);
    setResizeLimits (720, 440, 1800, 1200);
    setSize (920, 580);
    startTimerHz (30);
}

SampleFocusEditor::~SampleFocusEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

const Row* SampleFocusEditor::selectedRow() const
{
    return selected.isNotEmpty() ? proc.find (list.view(), selected) : nullptr;
}

//==============================================================================
void SampleFocusEditor::runSearch (const juce::String& text)
{
    if (text.trim().isEmpty()) return;
    showResults();
    sidebar.setActiveTag (text.trim());
    proc.search (text);
    list.refresh();
}

void SampleFocusEditor::showResults()
{
    list.setView (View::results);
    libraryButton.setToggleState (false, juce::dontSendNotification);
    sidebar.setCurrent ("results");
    sortBox.changeItemText (1, "Relevance");
    applyFilters();
}

void SampleFocusEditor::showLibrary (const juce::String& folder)
{
    list.setView (View::library);
    libraryButton.setToggleState (true, juce::dontSendNotification);
    sidebar.setCurrent ("lib:" + folder);
    sortBox.changeItemText (1, "Newest");
    auto f = list.getFilters();
    f.folder = folder;
    list.setFilters (f);
}

void SampleFocusEditor::applyFilters()
{
    Filters f = list.getFilters();
    f.type = typeBox.getSelectedId() - 1;
    auto& range = bpmRanges[juce::jlimit (0, (int) std::size (bpmRanges) - 1, bpmBox.getSelectedId() - 1)];
    f.bpmMin = range.lo;
    f.bpmMax = range.hi;
    f.keyNote = keyBox.getSelectedId() > 1 ? juce::String (keyNotes[keyBox.getSelectedId() - 2]) : juce::String();
    f.sort = sortBox.getSelectedId() - 1;
    list.setFilters (f);
}

void SampleFocusEditor::select (const juce::String& id)
{
    selected = id;
    auto* r = selectedRow();
    if (r == nullptr) return;
    bool cheap = r->state == Row::State::done || r->info.previewUrl.isNotEmpty();
    if (proc.autoPreview)
        proc.load (list.view(), id, true);
    else if (cheap && proc.loadedId() != id)
        proc.load (list.view(), id, false);
    updateDock();
}

void SampleFocusEditor::togglePlay (const juce::String& id)
{
    if (proc.loadedId() == id)
    {
        if (proc.isPlaying()) proc.pause();
        else                  proc.play();
    }
    else
        proc.load (list.view(), id, true);
}

void SampleFocusEditor::updateDock()
{
    auto* r = selectedRow();
    if (r == nullptr)
    {
        if (proc.loadedId().isEmpty())
            waveform.setCaption ({}, {});   // otherwise keep showing what's loaded
        downloadButton.setEnabled (false);
        revealButton.setEnabled (false);
        dragChip.setActive (false);
        return;
    }

    juce::StringArray details;
    if (r->info.bpm > 0)          details.add (r->info.bpmText() + " BPM");
    if (r->info.key.isNotEmpty()) details.add (r->info.key);
    if (r->state == Row::State::done) details.add (r->file.getFileExtension().substring (1).toUpperCase());
    waveform.setCaption (r->info.title, details.joinIntoString ("  "));

    const bool done = r->state == Row::State::done && r->file.existsAsFile();
    downloadButton.setEnabled (list.view() == View::results && (r->state == Row::State::none || r->state == Row::State::failed));
    downloadButton.setButtonText (r->state == Row::State::working ? "Downloading" : r->state == Row::State::failed ? "Retry" : "Download");
    revealButton.setEnabled (done);
    dragChip.setActive (done);
}

//==============================================================================
void SampleFocusEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    list.refresh();
    sidebar.setFolders (proc.librarySubfolders(), (int) proc.rows (View::library).size());
    statusLabel.setText (proc.statusText(), juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, proc.statusIsError() ? colours::error : colours::dim);
    playButton.setIcon (proc.isPlaying() ? icons::pause() : icons::play());
    playButton.setToggleState (proc.isPlaying(), juce::dontSendNotification);
    loopButton.setToggleState (proc.isLooping(), juce::dontSendNotification);
    updateDock();
    waveform.repaint();
}

void SampleFocusEditor::timerCallback()
{
    meter.push (proc.takeMeterPeak());
    const bool playing = proc.isPlaying();
    if (playing || proc.isLoading())
        waveform.repaint();
    if (playing != playButton.getToggleState())
    {
        playButton.setIcon (playing ? icons::pause() : icons::play());
        playButton.setToggleState (playing, juce::dontSendNotification);
        list.repaintRows();
    }
    if (playing && ++frame % 3 == 0)
        list.repaintRows();
}

bool SampleFocusEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey && ! searchBox.hasKeyboardFocus (false))
    {
        if (selected.isNotEmpty()) togglePlay (selected);
        return true;
    }
    if (k == juce::KeyPress ('f', juce::ModifierKeys::commandModifier, 0))
    {
        searchBox.grabKeyboardFocus();
        searchBox.selectAll();
        return true;
    }
    return false;
}

//==============================================================================
static juce::String linkIn (const juce::String& text)
{
    for (auto& word : juce::StringArray::fromTokens (text, " \t\r\n", "\"<>"))
        if (word.startsWithIgnoreCase ("http") && word.containsIgnoreCase ("samplefocus"))
            return word.trim();
    // SFFL_BASE_URL test site
    auto base = juce::SystemStats::getEnvironmentVariable ("SFFL_BASE_URL", {});
    if (base.isNotEmpty() && text.trim().startsWith (base))
        return text.trim();
    return {};
}

static juce::String linkInShortcut (const juce::File& f)
{
    if (! f.hasFileExtension ("url")) return {};
    for (auto line : juce::StringArray::fromLines (f.loadFileAsString()))
        if (line.startsWithIgnoreCase ("URL="))
            return linkIn (line.substring (4));
    return {};
}

bool SampleFocusEditor::isInterestedInTextDrag (const juce::String& text)
{
    return linkIn (text).isNotEmpty();
}

void SampleFocusEditor::textDropped (const juce::String& text, int, int)
{
    dropHover = false;
    repaint();
    auto link = linkIn (text);
    if (link.isEmpty()) return;
    searchBox.setText (link, false);
    runSearch (link);
}

bool SampleFocusEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("url")) return true;
    return false;
}

void SampleFocusEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    repaint();
    for (auto& f : files)
        if (auto link = linkInShortcut (juce::File (f)); link.isNotEmpty())
        {
            searchBox.setText (link, false);
            runSearch (link);
            return;
        }
}

void SampleFocusEditor::paintOverChildren (juce::Graphics& g)
{
    if (! dropHover) return;
    auto r = list.getBounds().toFloat().reduced (6.0f);
    g.setColour (colours::bg0.withAlpha (0.85f));
    g.fillRect (r);
    g.setColour (colours::accent);
    g.drawRect (r, 1.0f);
    g.setFont (Theme::ui (12.5f));
    g.setColour (colours::text);
    g.drawText ("Drop a Sample Focus link to open it here", r, juce::Justification::centred);
}

void SampleFocusEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg0);

    auto top = getLocalBounds().removeFromTop (topH);
    g.setColour (colours::bg1);
    g.fillRect (top);
    g.setColour (colours::edgeDark);
    g.fillRect (top.getX(), top.getBottom() - 1, top.getWidth(), 1);

    // thin separator between filters and the icons on the right
    g.setColour (colours::edgeLight.withAlpha (0.5f));
    g.fillRect (libraryButton.getX() - 7, top.getY() + 9, 1, top.getHeight() - 18);

    auto dock = getLocalBounds().removeFromBottom (dockH);
    g.setColour (colours::bg1);
    g.fillRect (dock);
    g.setColour (colours::edgeDark);
    g.fillRect (dock.getX(), dock.getY(), dock.getWidth(), 1);
    g.setColour (colours::edgeLight.withAlpha (0.35f));
    g.fillRect (dock.getX(), dock.getY() + 1, dock.getWidth(), 1);

    auto icon = icons::speaker();
    auto sb = juce::Rectangle<float> ((float) volume.getX() - 18.0f, (float) volume.getY() + 3.0f, 14.0f, 14.0f);
    g.setColour (colours::dim);
    g.fillPath (icon, icon.getTransformToScaleToFit (sb, true));
}

void SampleFocusEditor::resized()
{
    auto r = getLocalBounds();
    settingsOverlay.setBounds (r);

    // top bar
    auto top = r.removeFromTop (topH).reduced (6, 6);
    sidebarButton.setBounds (top.removeFromLeft (24));
    top.removeFromLeft (6);
    settingsButton.setBounds (top.removeFromRight (26));
    top.removeFromRight (3);
    refreshButton.setBounds (top.removeFromRight (26));
    top.removeFromRight (3);
    libraryButton.setBounds (top.removeFromRight (26));
    top.removeFromRight (14);
    sortBox.setBounds (top.removeFromRight (92));
    top.removeFromRight (4);
    keyBox.setBounds (top.removeFromRight (74));
    top.removeFromRight (4);
    bpmBox.setBounds (top.removeFromRight (84));
    top.removeFromRight (4);
    typeBox.setBounds (top.removeFromRight (86));
    top.removeFromRight (8);
    searchBox.setBounds (top);
    searchIcon.setBounds (top.removeFromLeft (22).reduced (1));

    // dock
    auto dock = r.removeFromBottom (dockH).reduced (8, 0);
    dock.removeFromTop (8);
    auto controls = dock.removeFromBottom (34).withTrimmedBottom (6).withTrimmedTop (4);
    waveform.setBounds (dock);

    playButton.setBounds (controls.removeFromLeft (30));
    controls.removeFromLeft (2);
    stopButton.setBounds (controls.removeFromLeft (26));
    controls.removeFromLeft (8);
    loopButton.setBounds (controls.removeFromLeft (26));
    controls.removeFromLeft (2);
    autoButton.setBounds (controls.removeFromLeft (26));
    controls.removeFromLeft (30);
    volume.setBounds (controls.removeFromLeft (92));
    controls.removeFromLeft (5);
    meter.setBounds (controls.removeFromLeft (6).reduced (0, 1));

    dragChip.setBounds (controls.removeFromRight (92));
    controls.removeFromRight (4);
    revealButton.setBounds (controls.removeFromRight (64));
    controls.removeFromRight (4);
    downloadButton.setBounds (controls.removeFromRight (84));
    controls.removeFromRight (10);
    statusLabel.setBounds (controls.withTrimmedLeft (10));

    // body
    if (showSidebar)
        sidebar.setBounds (r.removeFromLeft (sidebarW));
    sidebar.setVisible (showSidebar);
    list.setBounds (r);
}
