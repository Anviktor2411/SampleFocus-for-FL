#include "SettingsOverlay.h"

static juce::Path crossIcon()
{
    juce::Path s;
    s.startNewSubPath (4.0f, 4.0f); s.lineTo (12.0f, 12.0f);
    s.startNewSubPath (12.0f, 4.0f); s.lineTo (4.0f, 12.0f);
    juce::Path p;
    juce::PathStrokeType (1.5f).createStrokedPath (p, s);
    return p;
}

SettingsOverlay::SettingsOverlay (SampleFocusProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);

    label (folderLabel, "Folder");
    label (groupLabel, "Subfolders");
    label (nameLabel, "File names");
    label (cookieLabel, "Cookie");

    help.setText ("Log in on samplefocus.com. With a cookie export extension: Current Site > Download, then Load file "
                  "(or Copy and paste here). JSON, cookies.txt and plain values all work. Stored only on this computer.",
                  juce::dontSendNotification);
    help.setFont (Theme::ui (11.0f));
    help.setColour (juce::Label::textColourId, colours::faint);
    help.setJustificationType (juce::Justification::topLeft);
    help.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (help);

    for (auto* t : { &folder, &nameTemplate, &cookie })
    {
        t->setFont (Theme::ui (11.5f));
        t->setIndents (5, 4);
        addAndMakeVisible (t);
    }
    cookie.setPasswordCharacter ((juce::juce_wchar) 0x2022);
    nameTemplate.setTooltip ("{title} {bpm} {key} {author} {category} {slug}  - parts with an empty field are left out");

    groupBy.addItem ("By search text", 1);
    groupBy.addItem ("By category", 2);
    groupBy.addItem ("None", 3);
    addAndMakeVisible (groupBy);

    for (auto* b : { &browse, &showCookie, &loadCookie, &checkLogin, &showLog, &save, &cancel })
        addAndMakeVisible (b);
    addAndMakeVisible (convert);
    addAndMakeVisible (tempo);
    addAndMakeVisible (dragDownload);
    dragDownload.setTooltip ("Hold the mouse after dragging: the row downloads, then the drag into FL starts. Each one costs a credit.");
    closeButton.setIcon (crossIcon());
    closeButton.flat = true;
    addAndMakeVisible (closeButton);

    browse.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Download folder", juce::File (folder.getText()));
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult() != juce::File())
                                      folder.setText (fc.getResult().getFullPathName());
                              });
    };
    showCookie.setClickingTogglesState (true);
    showCookie.onClick = [this]
    {
        cookie.setPasswordCharacter (showCookie.getToggleState() ? 0 : (juce::juce_wchar) 0x2022);
        cookie.setText (cookie.getText(), false);
        showCookie.setButtonText (showCookie.getToggleState() ? "Hide" : "Show");
    };
    loadCookie.setTooltip ("Pick the file your cookie extension saved (.json or .txt)");
    loadCookie.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Cookie file from your browser extension",
                                                       juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads"),
                                                       "*.json;*.txt;*.cookies");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (! f.existsAsFile())
                                      return;
                                  auto value = library::normaliseCookie (f.loadFileAsString());
                                  if (value.isEmpty())
                                  {
                                      help.setText ("No samplefocus.com cookies in " + f.getFileName()
                                                    + ". Export them while you're on samplefocus.com (Current Site).",
                                                    juce::dontSendNotification);
                                      return;
                                  }
                                  cookie.setText (value, false);
                                  help.setText ("Loaded " + juce::String (juce::StringArray::fromTokens (value, ";", "").size())
                                                + " cookies from " + f.getFileName() + ". You can delete that file now.",
                                                juce::dontSendNotification);
                              });
    };
    showLog.setTooltip ("requests.log: which addresses the plugin asked and what they answered. No cookies in it.");
    showLog.onClick = [] { auto f = library::logFile(); if (! f.existsAsFile()) library::logLine ("log opened"); f.revealToUser(); };
    checkLogin.onClick = [this] { proc.applySettings (collect()); proc.checkLogin(); };
    save.onClick = [this] { proc.applySettings (collect()); close(); };
    cancel.onClick = [this] { close(); };
    closeButton.onClick = [this] { close(); };
}

void SettingsOverlay::label (juce::Label& l, const juce::String& text)
{
    l.setText (text, juce::dontSendNotification);
    l.setFont (Theme::ui (11.5f));
    l.setColour (juce::Label::textColourId, colours::dim);
    addAndMakeVisible (l);
}

void SettingsOverlay::open()
{
    auto& s = proc.settings();
    folder.setText (s.folder.getFullPathName(), false);
    cookie.setText (s.cookie, false);
    nameTemplate.setText (s.nameTemplate, false);
    convert.setToggleState (s.convertToWav, juce::dontSendNotification);
    tempo.setToggleState (s.tempoTag, juce::dontSendNotification);
    dragDownload.setToggleState (s.downloadOnDrag, juce::dontSendNotification);
    groupBy.setSelectedId (s.groupBy == "category" ? 2 : s.groupBy == "none" ? 3 : 1, juce::dontSendNotification);
    setVisible (true);
    toFront (true);
    grabKeyboardFocus();
}

void SettingsOverlay::close()
{
    setVisible (false);
    if (onClosed) onClosed();
}

Settings SettingsOverlay::collect() const
{
    Settings s = proc.settings();
    auto path = folder.getText().trim();
    s.folder = juce::File::isAbsolutePath (path) ? juce::File (path) : Settings::defaultFolder();
    s.cookie = library::normaliseCookie (cookie.getText());
    s.nameTemplate = nameTemplate.getText().trim().isNotEmpty() ? nameTemplate.getText().trim() : Settings().nameTemplate;
    s.convertToWav = convert.getToggleState();
    s.tempoTag = tempo.getToggleState();
    s.downloadOnDrag = dragDownload.getToggleState();
    s.groupBy = groupBy.getSelectedId() == 2 ? "category" : groupBy.getSelectedId() == 3 ? "none" : "query";
    return s;
}

void SettingsOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.55f));

    auto p = panel();
    g.setColour (colours::bg1);
    g.fillRect (p);
    g.setColour (colours::edgeDark);
    g.drawRect (p);

    auto title = p.removeFromTop (30);
    g.setColour (colours::bg2);
    g.fillRect (title.reduced (1, 1).withTrimmedBottom (0));
    g.setColour (colours::edgeDark);
    g.fillRect (title.getX(), title.getBottom() - 1, title.getWidth(), 1);
    g.setFont (Theme::ui (12.0f, true));
    g.setColour (colours::text);
    g.drawText ("Settings", title.withTrimmedLeft (12), juce::Justification::centredLeft);

    auto body = p.reduced (12, 0);
    g.setFont (Theme::ui (10.5f, true));
    g.setColour (colours::dim);
    g.drawText ("Downloads", body.getX(), body.getY() + 8, 200, 14, juce::Justification::centredLeft);
    g.drawText ("Sample Focus account", body.getX(), body.getY() + 154, 200, 14, juce::Justification::centredLeft);
    g.setColour (colours::edgeLight.withAlpha (0.5f));
    g.fillRect (body.getX(), body.getY() + 146, body.getWidth(), 1);

    auto footer = panel().removeFromBottom (40);
    g.setColour (colours::edgeDark);
    g.fillRect (footer.getX(), footer.getY(), footer.getWidth(), 1);
}

void SettingsOverlay::resized()
{
    auto p = panel();
    closeButton.setBounds (p.getRight() - 25, p.getY() + 6, 18, 18);

    auto body = p.withTrimmedTop (30).reduced (12, 0);
    const int labelW = 78, rowH = 22, gap = 6;
    int y = body.getY() + 28;

    auto row = [&] (juce::Label& l) { auto r = juce::Rectangle<int> (body.getX(), y, body.getWidth(), rowH); l.setBounds (r.removeFromLeft (labelW)); y += rowH + gap; return r; };

    auto f = row (folderLabel);
    browse.setBounds (f.removeFromRight (70));
    f.removeFromRight (4);
    folder.setBounds (f);

    auto gb = row (groupLabel);
    groupBy.setBounds (gb.removeFromLeft (150));
    gb.removeFromLeft (20);
    nameLabel.setBounds (gb.removeFromLeft (66));
    nameTemplate.setBounds (gb);

    auto t = juce::Rectangle<int> (body.getX() + labelW - 2, y, body.getWidth() - labelW, rowH);
    convert.setBounds (t.removeFromLeft (170));
    tempo.setBounds (t.removeFromLeft (220));
    dragDownload.setBounds (body.getX() + labelW - 2, y + rowH + 6, body.getWidth() - labelW, rowH);

    y = body.getY() + 174;
    auto c = row (cookieLabel);
    loadCookie.setBounds (c.removeFromRight (76));
    c.removeFromRight (4);
    showCookie.setBounds (c.removeFromRight (56));
    c.removeFromRight (4);
    cookie.setBounds (c);
    help.setBounds (body.getX() + labelW - 3, y - 4, body.getWidth() - labelW, 30);

    auto footer = p.removeFromBottom (40).reduced (12, 8);
    checkLogin.setBounds (footer.removeFromLeft (96));
    footer.removeFromLeft (6);
    showLog.setBounds (footer.removeFromLeft (80));
    save.setBounds (footer.removeFromRight (76));
    footer.removeFromRight (6);
    cancel.setBounds (footer.removeFromRight (76));
}

void SettingsOverlay::mouseDown (const juce::MouseEvent& e)
{
    if (! panel().contains (e.getPosition()))
        close();
}

bool SettingsOverlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    return false;
}
