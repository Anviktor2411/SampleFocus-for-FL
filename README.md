# SampleFocus for FL

A VST3 plugin (and Audio Unit on Mac) that opens inside FL Studio. Search Sample Focus, listen to the results, download the ones you want and drag them straight into the Playlist or Channel Rack.

Two plugins come out of one build:

- **SampleFocus for FL**: a generator, for the Channel Rack. Previews play through its channel.
- **SampleFocus for FL FX**: an effect, for a Mixer insert slot. Passes the audio through and adds the preview on top.

Same window, same settings, use whichever fits.

Unofficial, not made by Sample Focus. Downloads go through your own account: each one uses a credit, same as in the browser. The plugin reads robots.txt, waits 4-6 seconds between requests to the site and stops if it shows a bot check or keeps answering "too many requests".

## Getting the plugin (no compiler needed)

GitHub builds it for you: one push builds Windows, macOS and Linux side by side, each with its own installer.

### Windows

1. Make a new repository on github.com (private is fine) and upload everything in this folder. With GitHub Desktop: File > Add local repository, pick this folder, Publish.
2. Open the repo's **Actions** tab. The "Build" run starts by itself. The first one takes 10-15 minutes because it downloads JUCE.
3. When it's green, click the run and download **SampleFocus-for-FL-Setup** under Artifacts. GitHub hands it out as a zip, the installer is inside.
4. Close FL Studio and run `SampleFocus-for-FL-Setup-1.0.0.exe`. Windows will probably say "Windows protected your PC" since it isn't code-signed: More info > Run anyway.
5. FL Studio: Options > Manage plugins > Find plugins. Then add it like any other plugin: Channel Rack `+` > SampleFocus for FL, or a Mixer slot > SampleFocus for FL FX.

The installer puts the plugins in `C:\Program Files\Common Files\VST3` (you can pick another folder), the standalone app in `C:\Program Files\SampleFocus for FL`, finds your FL Studio and shows up in Windows' Apps list for uninstalling. Your settings and samples stay when you uninstall.

### macOS

Download **SampleFocus-for-FL-macOS** and open `SampleFocus-for-FL-1.0.0.pkg` (Apple Silicon and Intel, macOS 10.15+). It installs the VST3 and Audio Unit plugins into `/Library/Audio/Plug-Ins` and the app into Applications; "Customize" in the installer lets you skip parts.

The package isn't signed with an Apple developer certificate, so the first time macOS blocks it: right-click the .pkg > Open > Open, or System Settings > Privacy & Security > Open Anyway. Then in FL Studio: Options > Manage plugins > Find plugins.

### Linux

FL Studio has no Linux version, so on Linux this is for other DAWs with VST3 support (Bitwig, Reaper, Ardour...) and for the standalone app. If you run FL Studio under Wine, use the Windows installer inside Wine instead.

Download **SampleFocus-for-FL-Linux**, then either

- Debian/Ubuntu/Mint: `sudo apt install ./samplefocus-for-fl_1.0.0_amd64.deb` (plugins to `/usr/lib/vst3`, app as `samplefocus-for-fl`), or
- any distro: unpack the `.tar.gz` and run `./install.sh` (just for you: `~/.vst3` and `~/.local/bin`, `./uninstall.sh` removes it).

### No installer

Windows without the installer: download **SampleFocus-for-FL-windows** and run `install.cmd`.

To make a release with download links: set the version in `CMakeLists.txt` (`project (SampleFocusForFL VERSION ...)`) and push to the `release` branch (or push a `v1.2.3` tag). The Windows installer, the Mac .pkg and the Linux packages show up under Releases.

## Using it

![window](docs/window.png)

- **Top bar**: search (Enter, or Ctrl+F to jump there). Pasting a Sample Focus link works too. Next to it: type (loops / one-shots), BPM range, key and sort. On the right: Downloads, Refresh, Settings.
- **Left side**: Search results, your downloads by folder, and quick tags that run a search. The sidebar button top left hides it.
- **List**: click a row to select it, Up/Down to move, Space to play/pause. With auto-preview on (the play-with-bars button in the dock) a selected row plays right away. The small waveforms fill in as previews load.
- **Arrow at the end of a row**: download (one credit). When it's done the arrow turns into a green grip: drag from there, or from the row, into the Playlist or Channel Rack.
- **Dock at the bottom**: waveform of the selected sample, click it to jump. Play/pause, stop, loop, auto-preview, preview volume with a level meter. Download, Reveal (opens Explorer) and Drag to FL work on the selected sample.

**Drag and drop**

- Drag a downloaded row (or the green grip) into the Playlist or Channel Rack.
- Settings has "Download when I drag a row that isn't downloaded yet". With it on you can drag a new sample straight away: keep holding the mouse, it downloads (one credit) and then the drag into FL continues.
- Drag a Sample Focus link from your browser's address bar onto the plugin to open it.

First time: Settings (gear) > Cookie. Log in on samplefocus.com in your browser. Easiest: with a cookie export extension, pick Current Site > Download and press Load file in the plugin (or Copy and paste it into the field). JSON exports, cookies.txt and a plain `name=value; ...` header all work, and cookies for other sites are ignored. Without an extension: F12 > Network, reload, click the first samplefocus.com request and copy `cookie` under Request Headers. That value is your login, keep it to yourself. It's saved only on your computer, in `%APPDATA%\SampleFocus for FL`. Check login tells you if it works.

## What happens to a download

- Saved to `Documents\Image-Line\FL Studio\Audio\SampleFocus_Imports` (change it in Settings), in a subfolder named after the search, the category, or none.
- Named like `Dark Techno Loop - Rumble - 128BPM - Fmin.wav`. The pattern is in Settings.
- MP3s become 16-bit WAV. The silence an MP3 encoder adds at the start is cut off, so loops stay on the grid.
- WAV loops get their tempo written inside the file (an ACID chunk, the same thing FL saves). With F10 > General > Read sample tempo information on, FL can sync them. One-shots are left alone.
- A log (`.samplefocus-log.json` in the samples folder) remembers what you downloaded so you don't pay twice. The sfimport command line tool uses the same log.

## When something goes wrong

The status bar at the bottom says what happened.

- "wants you logged in": copy a fresh cookie into Settings.
- "out of download credits": they refill weekly.
- "bot check": download that one in the browser, try the plugin again later.
- "robots.txt doesn't allow": Sample Focus doesn't want tools on that page. Use the browser.
- "Couldn't find the Download button" or "Got a web page instead of audio": the site changed. Everything that reads their pages is in `Source/SampleFocusParser.cpp`.

## Building locally (optional)

Windows: CMake 3.22+ and Visual Studio 2022 with C++. Mac: Xcode command line tools and CMake. Linux: see the packages the workflow installs.

```
cmake -B build -A x64 -DSF_STANDALONE=ON
cmake --build build --config Release
build\sf_tests_artefacts\Release\sf_tests.exe
```

The installer needs NSIS (`winget install NSIS.NSIS`) and the built files collected the way the workflow's Package step does, then:

```
makensis "/DSTAGE=%CD%\dist\SampleFocus for FL" "/DOUTDIR=%CD%\dist" installer\setup.nsi
```

Mac and Linux packages, after a Release build in `build/`:

```
installer/mac/package.sh build 1.0.0 dist
installer/linux/package.sh build 1.0.0 dist
```

## Code

```
Source/Html.cpp               small HTML tree builder
Source/SampleFocusParser.cpp  everything that knows Sample Focus' page layout, robots.txt
Source/SampleFocusClient.cpp  requests, pacing, login cookie, downloads, previews
Source/Library.cpp            settings, log, file names, MP3 to WAV, tempo tag
Source/Importer.cpp           one download start to finish
Source/PluginProcessor.cpp    background jobs, preview playback
Source/PluginEditor.cpp       the window: top bar, dock, wiring
Source/SampleList.cpp         result / download list with mini waveforms
Source/Sidebar.cpp            folders and quick tags
Source/WaveformView.cpp       big waveform in the dock
Source/SettingsOverlay.cpp    settings panel
Source/Theme.cpp              colours, icons and control drawing
Tests/Tests.cpp               sf_tests
```

Built with JUCE 8, which is free under AGPLv3 (or a JUCE licence). Fine for your own use; if you publish the source, publish it under AGPLv3 too.
